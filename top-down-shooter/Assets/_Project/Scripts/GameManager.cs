using System;
using System.Collections.Generic;
using Cysharp.Threading.Tasks;
using GameServer;
using Unity.Cinemachine;
using UnityEditor.Rendering;
using UnityEngine;

public enum GameType
{
    FFA = 0,
    Solo_Deathmatch = 1,
    Solo_LastManStanding = 2,
    Team_Deathmatch = 3,
    Team_LastManStanding = 4
}

public class GameManager : Singleton<GameManager>
{
    public static event Action PlayerScoresUpdated;
    public static GameType SelectedGameType {get; private set;} = GameType.FFA;

    [SerializeField] private List<PlayerTypeData> _playerTypes;
    [SerializeField] private CinemachineCamera _playerCamera;
    [SerializeField] private GameObject _playerPrefab;
    [SerializeField] private GameObject _bulletPrefab;
    [SerializeField] private Transform _playersParent;

    public Player LocalPlayer { get; private set; }
    public IReadOnlyDictionary<int, Player> Players => _players;

    private readonly Dictionary<int, Player> _players = new ();
    private readonly Dictionary<int, Bullet> _bullets = new ();

    private Dictionary<IncomingMessageType, Action<string>> _incomingMessagesHandlers;
    private MatchModeController _matchMode;
    private PlayerProgression _progression;

    protected override void Awake()
    {
        base.Awake();

        _matchMode = gameObject.AddComponent<MatchModeController>();
        _progression = gameObject.AddComponent<PlayerProgression>();

        _incomingMessagesHandlers = new Dictionary<IncomingMessageType, Action<string>>
        {
            { IncomingMessageType.InitLocalPlayer, InitLocalPlayer },
            { IncomingMessageType.InitPlayers, InitPlayers },
            { IncomingMessageType.AddRemotePlayer, AddRemotePlayer },
            { IncomingMessageType.RemoveRemotePlayer, RemovePlayer },
            { IncomingMessageType.BulletSpawn, SpawnBullet },
            { IncomingMessageType.PlayerHit, PlayerHit },
            { IncomingMessageType.RemoveBullet, RemoveBullet },
            { IncomingMessageType.PlayersScores, UpdatePlayerScores },
            { IncomingMessageType.UpdUpdate, OnUdpMessageReceived },
            { IncomingMessageType.MatchStateUpdate, HandleMatchStateUpdate },
            { IncomingMessageType.PlayerTeams, _matchMode.HandlePlayerTeams },
            { IncomingMessageType.MatchProgress, _matchMode.HandleMatchProgress },
            { IncomingMessageType.LocalPlayerDied, _matchMode.HandleLocalPlayerDied },
            { IncomingMessageType.MatchResults, _matchMode.HandleMatchResults },
            { IncomingMessageType.PlayerProgress, _progression.HandlePlayerProgress }
        };
    }

    private async void Start()
    {
        Application.targetFrameRate = 60;

        await UniTask.WaitUntil(() => SceneLoader.IsUILoaded);

        UIManager.Instance.GameModeSelectionWidget.Open();
    }

    private void OnEnable()
    {
        ConnectionManager.GameMessageReceived += OnMessageReceived;
    }

    private void OnDisable()
    {
        ConnectionManager.GameMessageReceived -= OnMessageReceived;
    }

    public static void SetGameType(int gameTypeIndex)
    {
        SelectedGameType = (GameType)gameTypeIndex;
        Debug.Log("Selected game type: " + SelectedGameType);
    }

    public static void SpawnLocalPlayer(int playerTypeIndex)
    {
        UIManager.Instance.LeaderboardUI.Open();

        InitMessage initMessage = new(
            localUdpPort: ConnectionManager.Instance.LocalUdpPort,
            playerName: AccountManager.Instance.PlayerName,
            playerType: playerTypeIndex);

        ConnectionManager.Instance.SendMessageToGameServer(initMessage.ToString(), reliable: true);
    }

    private void OnMessageReceived(string message)
    {
        string[] parts = message.Split("!");

        if (parts.Length < 1 || !int.TryParse(parts[0], out int messageType)) {
            Debug.LogWarning("Incorrect message format: " + message);

            return;
        }

        if (_incomingMessagesHandlers.ContainsKey((IncomingMessageType)messageType))
        {
            _incomingMessagesHandlers[(IncomingMessageType)messageType]?.Invoke(message);
        }
        else
        {
            Debug.LogWarning("Received unhandled message type:  " + message);
        }
    }

    private void UpdatePlayerScores(string message)
    {
        if (!PlayersScoresMessage.TryParseMultiline(message, out List<PlayersScoresMessage> playersData))
        {
            Debug.LogError("Failed to parse UpdatePlayerScores message: " + message);
        }

        Debug.Log("Received UpdatePlayerScores message: " + playersData.Count);
        foreach (PlayersScoresMessage playerData in playersData) {
            Debug.Log($"{playerData.PlayerId} {playerData.Score}");

            if (!_players.TryGetValue(playerData.PlayerId, out Player player)) {
                Debug.LogWarning($"Player with ID:{playerData.PlayerId} doesn't exist");
                continue;
            }

            player.SetScore(playerData.Score);
        }

        PlayerScoresUpdated?.Invoke();
    }

    private void RemoveBullet(string message)
    {
        if (!RemoveBulletMessage.TryParse(message, out RemoveBulletMessage removeBulletMessage))
        {
            Debug.LogWarning("[GM] Incorrect RemoveBullet message format! " + message);
            return;
        }

        if (_bullets.TryGetValue(removeBulletMessage.BulletId, out Bullet bullet)) {
            Destroy(bullet.gameObject);
            _bullets.Remove(removeBulletMessage.BulletId);
        }
    }

    private void PlayerHit(string message)
    {
        if (!PlayerHitMessage.TryParse(message, out PlayerHitMessage hitMessage))
        {
            Debug.LogWarning("[GM] Incorrect SpawnBullet message format! " + message);
            return;
        }

        // BulletId is negative when the damage comes from the zone
        if (hitMessage.BulletId >= 0)
        {
            if(!_bullets.TryGetValue(hitMessage.BulletId, out Bullet bullet)) {
                Debug.LogWarning($"Bullet with ID:{hitMessage.BulletId} doesn't exist");
                return;
            }

            Destroy(bullet.gameObject);
        }

        if (!_players.TryGetValue(hitMessage.PlayerId, out Player player)) {
            Debug.LogWarning($"Player with ID:{hitMessage.PlayerId} doesn't exist");
            return;
        }

        player.SetHealth(hitMessage.Health);

        if (hitMessage.IsAlive == 0)
            PlayerDeath(hitMessage.PlayerId);
    }

    private void PlayerDeath(int playerId)
    {
        if(!_players.TryGetValue(playerId, out Player player)) {
            Debug.LogWarning($"Player with ID:{playerId} doesn't exist");
            return;
        }

        // In the other modes points are kept and the server decides about respawning
        bool isFreeForAll = SelectedGameType == GameType.FFA;

        if (isFreeForAll)
            player.SetScore(0);
        PlayerScoresUpdated?.Invoke();

        Destroy(player.gameObject);

        if(playerId == ConnectionManager.Instance.PlayerID) {
            if (isFreeForAll)
                UIManager.Instance.InfoUI.Open("You died", "Play again", UIManager.Instance.PlayerTypeSelectionUI.Open);
        } else {
            _players.Remove(playerId);
        }
    }

    private void SpawnBullet(string message)
    {
        if (!BulletSpawnMessage.TryParse(message, out BulletSpawnMessage bulletMessage))
        {
            Debug.LogWarning("[GM] Incorrect SpawnBullet message format! " + message);
            return;
        }

        GameObject bulletObject = Instantiate(_bulletPrefab);
        Bullet bullet = bulletObject.GetComponent<Bullet>();
        _bullets[bulletMessage.BulletId] = bullet;

        Vector2Int position = new(bulletMessage.PositionX, bulletMessage.PositionY);

        if(!_players.TryGetValue(bulletMessage.ShooterId, out Player player)) {
            Debug.LogWarning($"Player with ID:{bulletMessage.ShooterId} doesn't exist");
            return;
        }

        float speed = player.PlayerTypeData.BulletSpeed;
        bullet.Init(position.ToLocal(), bulletMessage.Rotation, speed);
    }

    private void RemovePlayer(string message)
    {
        if (!RemoveRemotePlayerMessage.TryParse(message, out RemoveRemotePlayerMessage messageData))
        {
            Debug.LogError("[GM] Incorrect RemovePlayer message format!");

            return;
        }

        if (!_players.TryGetValue(messageData.PlayerId, out Player player)) {
            Debug.LogWarning($"Player with ID:{messageData.PlayerId} doesn't exist");

            return;
        }

        Destroy(player.gameObject);
        _players.Remove(messageData.PlayerId);
    }

    private void OnUdpMessageReceived(string message)
    {
        if (!IncomingUpdUpdateMessage.TryParseMultiline(message, out List<IncomingUpdUpdateMessage> playersData))
        {
            Debug.LogError("[GM] Incorrect IncomingUpdUpdateMessage message format: " + message);

            return;
        }

        foreach (IncomingUpdUpdateMessage playerData in playersData) {
            if (!_players.TryGetValue(playerData.PlayerId, out Player player)) {
                Debug.LogWarning($"Player with ID:{playerData.PlayerId} doesn't exist");
                continue;
            }

            Vector2Int position = new(playerData.PositionX, playerData.PositionY);
            player.SetPositionAndRotation(position.ToLocal(), playerData.Rotation);
        }
    }

    private void InitLocalPlayer(string message)
    {
        if (!InitLocalPlayerMessage.TryParse(message, out InitLocalPlayerMessage initMessage))
        {
            Debug.LogWarning("[GM] Incorrect local player init message format!");
            return;
        }

        Vector2Int position = new(initMessage.PositionX, initMessage.PositionY);
        SpawnLocalPlayer(position.ToLocal(), UIManager.Instance.PlayerTypeSelectionUI.SelectedPlayerType);
    }

    private void AddRemotePlayer(string message)
    {
        Debug.Log("Spawn remote player from message: " + message);

        if (!AddRemotePlayerMessage.TryParse(message, out AddRemotePlayerMessage playerData))
        {
            Debug.LogError("[GM] Incorrect AddRemotePlayer message format!");

            return;
        }

        Vector2Int position = new(playerData.PositionX, playerData.PositionY);
        SpawnRemotePlayer(position.ToLocal(), playerData.PlayerType, playerData.PlayerId, playerData.PlayerName, playerData.Health);
    }

    private void InitPlayers(string message)
    {
        if (!InitPlayerMessage.TryParseMultiline(message, out List<InitPlayerMessage> initMessages))
        {
            Debug.LogError("[GM] Incorrect InitPlayerMessage message format! " + message);

            return;
        }

        foreach (InitPlayerMessage playerData in initMessages)
        {
            SpawnRemotePlayer(new Vector2Int(playerData.PositionX, playerData.PositionY).ToLocal(),
                playerData.PlayerType, playerData.PlayerId, playerData.PlayerName, playerData.Health);
        }
    }

    private void SpawnRemotePlayer(Vector3 position, int playerTypeIndex, int playerId, string playerName, int health)
    {
        if (ConnectionManager.Instance.PlayerID == playerId)
            return;

        if (_players.ContainsKey(playerId)) {
            Debug.LogWarning($"Player with ID:{playerId} already exist");
            return;
        }

        GameObject playerObject = Instantiate(_playerPrefab, _playersParent);

        Player player = playerObject.GetComponent<Player>();
        player.Init(_playerTypes[playerTypeIndex], playerName, health);
        player.SetPositionAndRotation(position, 0f);
        _players[playerId] = player;
        _matchMode.OnPlayerSpawned(playerId, player);
    }

    public void SetCameraTarget(Transform target)
    {
        _playerCamera.Target.TrackingTarget = target;
    }

    private void SpawnLocalPlayer(Vector3 position, int playerTypeIndex)
    {
        GameObject playerObject = Instantiate(_playerPrefab, _playersParent);
        playerObject.AddComponent<PlayerController>();

        LocalPlayer = playerObject.GetComponent<Player>();
        LocalPlayer.Init(_playerTypes[playerTypeIndex], AccountManager.Instance.PlayerName, -1);

        LocalPlayer.SetPositionAndRotation(position, 0f);
        _players[ConnectionManager.Instance.PlayerID] = LocalPlayer;
        SetCameraTarget(LocalPlayer.transform);
        _matchMode.OnPlayerSpawned(ConnectionManager.Instance.PlayerID, LocalPlayer);
    }

    private void HandleMatchStateUpdate(string message)
    {
        string[] topParts = message.Split('!');
        if (topParts.Length < 2)
            return;

        string[] fields = topParts[1].Split(';');
        if (fields.Length < 4 ||
            !int.TryParse(fields[0], out int state) ||
            !int.TryParse(fields[1], out int secondsLeft) ||
            !int.TryParse(fields[2], out int currentPlayers) ||
            !int.TryParse(fields[3], out int requiredPlayers))
        {
            Debug.LogWarning("Received unhandled message type: " + message);
            return;
        }

        switch (state)
        {
            case 0:
                UIManager.Instance.InfoUI.Open(
                    $"Waiting for players ({currentPlayers}/{requiredPlayers})...",
                    "", null, false);
                break;

            case 1:
                UIManager.Instance.InfoUI.Open(
                    $"Match starting in {secondsLeft}s\nPlayers: {currentPlayers}",
                    "", null, false);
                break;

            case 2:
                UIManager.Instance.InfoUI.Close();
                Debug.Log("Match started!");
                break;
        }
    }
}
