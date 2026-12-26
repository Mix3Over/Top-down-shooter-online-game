using System.Collections.Generic;
using System.Linq;
using System.Text;
using GameServer;
using TMPro;
using UnityEngine;
using UnityEngine.InputSystem;
using UnityEngine.UI;

/// <summary>
/// Client side of the game modes: match HUD, team colors, safe zone, spectating and match results.
/// All rules are decided by the game server. Everything here is created from code and lives in GameScene.
/// </summary>
public class MatchModeController : MonoBehaviour
{
    private const int ZoneSegments = 128;
    private const float ZoneLineWidth = 0.3f;
    private const int MaxResultsShown = 8;

    private static readonly string[] TeamNames = { "Blue", "Red" };
    private static readonly Color[] TeamColors = { new(0.35f, 0.65f, 1f), new(1f, 0.4f, 0.35f) };

    private readonly Dictionary<int, int> _teams = new();

    private GameManager _gameManager;
    private MatchProgressMessage _progress;
    private TMP_Text _hudText;

    private LineRenderer _zone;
    private float _zoneRadius = -1f;
    private float _zoneTargetRadius;
    private float _zoneSpeed;

    private float _respawnTime = -1f;
    private bool _isSpectating;
    private bool _isFinished;
    private Player _spectatedPlayer;

    public static string ColorizeForTeam(string text, int team)
    {
        return team < 0 ? text : $"<color=#{ColorUtility.ToHtmlStringRGB(GetTeamColor(team))}>{text}</color>";
    }

    public static Color GetTeamColor(int team) => TeamColors[team % TeamColors.Length];

    private void Awake()
    {
        _gameManager = GetComponent<GameManager>();
    }

    private void Update()
    {
        UpdateZone();
        UpdateSpectating();
        UpdateHud();
    }

    public void OnPlayerSpawned(int playerId, Player player)
    {
        if (_teams.TryGetValue(playerId, out int team))
            player.SetTeam(team);

        if (playerId == ConnectionManager.Instance.PlayerID)
            _respawnTime = -1f;
    }

    public void HandlePlayerTeams(string message)
    {
        if (!PlayerTeamMessage.TryParseMultiline(message, out List<PlayerTeamMessage> teams))
        {
            Debug.LogError("Failed to parse PlayerTeams message: " + message);
            return;
        }

        foreach (PlayerTeamMessage playerTeam in teams)
        {
            _teams[playerTeam.PlayerId] = playerTeam.Team;

            if (_gameManager.Players.TryGetValue(playerTeam.PlayerId, out Player player))
                player.SetTeam(playerTeam.Team);
        }
    }

    public void HandleMatchProgress(string message)
    {
        if (!MatchProgressMessage.TryParse(message, out MatchProgressMessage progress))
        {
            Debug.LogError("Failed to parse MatchProgress message: " + message);
            return;
        }

        _progress = progress;

        if (progress.ZoneRadius < 0)
            return;

        // The server sends the radius once per second, the line moves smoothly in between
        _zoneTargetRadius = progress.ZoneRadius / 100f;
        if (_zoneRadius < 0f)
            _zoneRadius = _zoneTargetRadius;
        _zoneSpeed = Mathf.Abs(_zoneRadius - _zoneTargetRadius);
    }

    public void HandleLocalPlayerDied(string message)
    {
        if (!LocalPlayerDiedMessage.TryParse(message, out LocalPlayerDiedMessage died))
        {
            Debug.LogError("Failed to parse LocalPlayerDied message: " + message);
            return;
        }

        if (died.RespawnSeconds >= 0)
            _respawnTime = Time.time + died.RespawnSeconds;
        else
            _isSpectating = true;
    }

    public void HandleMatchResults(string message)
    {
        if (!MatchResultMessage.TryParseMultiline(message, out List<MatchResultMessage> results))
        {
            Debug.LogError("Failed to parse MatchResults message: " + message);
            return;
        }

        _isFinished = true;
        _respawnTime = -1f;

        UIManager.Instance.PlayerTypeSelectionUI.Close();
        UIManager.Instance.InfoUI.Open(BuildResultsText(results), "Main menu", () => ConnectionManager.Instance.DisconnectGameServer());
    }

    private static string BuildResultsText(List<MatchResultMessage> results)
    {
        MatchResultMessage winner = results.Find(result => result.IsWinner != 0);
        MatchResultMessage local = results.Find(result => result.PlayerId == ConnectionManager.Instance.PlayerID);

        StringBuilder text = new();

        if (winner == null)
            text.AppendLine("Draw");
        else if (local != null)
            text.AppendLine(local.IsWinner != 0 ? "Victory!" : "Defeat");
        else
            text.AppendLine("Match finished");

        text.Append("<size=60%>");

        if (winner != null)
        {
            string winnerName = winner.Team >= 0 ? $"{TeamNames[winner.Team]} team" : winner.PlayerName;
            text.AppendLine("Winner: " + ColorizeForTeam(winnerName, winner.Team));
        }

        IEnumerable<MatchResultMessage> sorted = results
            .OrderByDescending(result => result.IsWinner)
            .ThenByDescending(result => result.Kills)
            .ThenBy(result => result.Deaths)
            .Take(MaxResultsShown);

        foreach (MatchResultMessage result in sorted)
            text.AppendLine($"{ColorizeForTeam(result.PlayerName, result.Team)}  {result.Kills} / {result.Deaths}");

        text.Append("(kills / deaths)</size>");
        return text.ToString();
    }

    private void UpdateSpectating()
    {
        if (!_isSpectating)
            return;

        bool isNextRequested = !_isFinished && Mouse.current != null && Mouse.current.leftButton.wasPressedThisFrame;

        if (_spectatedPlayer != null && !isNextRequested)
            return;

        // Destroyed (dead) players compare equal to null
        List<Player> alivePlayers = _gameManager.Players
            .Where(entry => entry.Value != null && entry.Key != ConnectionManager.Instance.PlayerID)
            .OrderBy(entry => entry.Key)
            .Select(entry => entry.Value)
            .ToList();

        if (alivePlayers.Count == 0)
            return;

        if (_spectatedPlayer == null)
        {
            Player ally = _teams.TryGetValue(ConnectionManager.Instance.PlayerID, out int localTeam)
                ? alivePlayers.Find(player => player.Team == localTeam)
                : null;
            _spectatedPlayer = ally != null ? ally : alivePlayers[0];
        }
        else
        {
            _spectatedPlayer = alivePlayers[(alivePlayers.IndexOf(_spectatedPlayer) + 1) % alivePlayers.Count];
        }

        _gameManager.SetCameraTarget(_spectatedPlayer.transform);
    }

    private void UpdateZone()
    {
        if (_zoneRadius < 0f)
            return;

        if (_zone == null)
            _zone = CreateZone();

        _zoneRadius = Mathf.MoveTowards(_zoneRadius, _zoneTargetRadius, _zoneSpeed * Time.deltaTime);

        for (int i = 0; i < ZoneSegments; i++)
        {
            float angle = 2f * Mathf.PI * i / ZoneSegments;
            _zone.SetPosition(i, new Vector3(Mathf.Cos(angle), Mathf.Sin(angle)) * _zoneRadius);
        }
    }

    private void UpdateHud()
    {
        if (_progress == null)
            return;

        if (_hudText == null)
            _hudText = CreateHud();

        StringBuilder text = new();

        if (_progress.SecondsLeft >= 0)
            text.AppendLine($"{_progress.SecondsLeft / 60}:{_progress.SecondsLeft % 60:00}");

        if (_teams.Count > 0 && _progress.KillLimit > 0)
            text.AppendLine($"{ColorizeForTeam($"{TeamNames[0]} {_progress.Team0Kills}", 0)} : {ColorizeForTeam($"{_progress.Team1Kills} {TeamNames[1]}", 1)}");

        if (_progress.KillLimit > 0)
            text.AppendLine($"<size=60%>First to {_progress.KillLimit} kills</size>");

        if (_zoneRadius >= 0f && !_isFinished && _gameManager.LocalPlayer != null &&
            _gameManager.LocalPlayer.transform.position.magnitude > _zoneRadius)
            text.AppendLine($"<color=#FF5555>Return to the safe zone!</color>");

        if (_respawnTime >= 0f)
            text.AppendLine($"You died. Respawn in {Mathf.Max(0, Mathf.CeilToInt(_respawnTime - Time.time))}");

        if (_isSpectating && !_isFinished && _spectatedPlayer != null)
            text.AppendLine($"Spectating: {ColorizeForTeam(_spectatedPlayer.PlayerName, _spectatedPlayer.Team)}\n<size=60%>Click to switch player</size>");

        _hudText.text = text.ToString();
    }

    private LineRenderer CreateZone()
    {
        GameObject zoneObject = new("SafeZone");
        zoneObject.transform.SetParent(transform, false);

        LineRenderer line = zoneObject.AddComponent<LineRenderer>();
        line.useWorldSpace = true;
        line.loop = true;
        line.positionCount = ZoneSegments;
        line.widthMultiplier = ZoneLineWidth;
        line.material = new Material(Shader.Find("Sprites/Default"));
        line.startColor = line.endColor = new Color(1f, 0.25f, 0.25f, 0.8f);
        line.sortingOrder = 2;
        return line;
    }

    private TMP_Text CreateHud()
    {
        GameObject canvasObject = new("MatchHud", typeof(Canvas), typeof(CanvasScaler));
        canvasObject.transform.SetParent(transform, false);

        Canvas canvas = canvasObject.GetComponent<Canvas>();
        canvas.renderMode = RenderMode.ScreenSpaceOverlay;
        canvas.sortingOrder = -1; // below the regular UI windows

        CanvasScaler scaler = canvasObject.GetComponent<CanvasScaler>();
        scaler.uiScaleMode = CanvasScaler.ScaleMode.ScaleWithScreenSize;
        scaler.referenceResolution = new Vector2(1920, 1080);

        GameObject textObject = new("Text", typeof(RectTransform));
        textObject.transform.SetParent(canvasObject.transform, false);

        TextMeshProUGUI text = textObject.AddComponent<TextMeshProUGUI>();
        text.font = UIManager.Instance.InfoUI.GetComponentInChildren<TMP_Text>(true).font;
        text.fontSize = 40;
        text.alignment = TextAlignmentOptions.Top;
        text.raycastTarget = false;

        RectTransform rect = text.rectTransform;
        rect.anchorMin = rect.anchorMax = rect.pivot = new Vector2(0.5f, 1f);
        rect.anchoredPosition = new Vector2(0f, -20f);
        rect.sizeDelta = new Vector2(900f, 300f);
        return text;
    }
}
