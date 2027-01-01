using System;
using System.Collections.Generic;
using MasterServer.Incoming;
using UnityEngine;

public class MasterServerManager : Singleton<MasterServerManager>
{
    public static event Action OnlinePlayersCountChanged;
    public static event Action PartyUpdated;
    public static event Action<PartyErrorCode> PartyError;

    public int? PlayerAccountId { get; private set; }
    public int? GameServerPort { get; private set; }

    public int PlayersCount { get; private set; }

    public PartyView PartyView { get; } = new PartyView();

    private Dictionary<MessageType, Action<string>> _incomingMessagesHandlers;

    protected override void Awake()
    {
        base.Awake();

        _incomingMessagesHandlers = new Dictionary<MessageType, Action<string>>()
        {
            { MessageType.PlayerInfo, HandlePlayerInfoMessage },
            { MessageType.Heartbeat, null },
            { MessageType.PlayerCount, HandlePlayerCountMessage },
            { MessageType.GameServerInfo, HandleGameServerInfoMessage },
            { MessageType.CreateAccountResponse, HandleCreateAccountResponseMessage },
            { MessageType.LoginResponse, HandleLoginResponseMessage },
            { MessageType.LogoutResponse, HandleLogoutResponseMessage },
            { MessageType.ChangeNameResponse, HandleChangeNameResponseMessage },
            { MessageType.DeleteAccountResponse, HandleDeleteAccountResponseMessage },
            { MessageType.PartyInfo, HandlePartyInfoMessage },
            { MessageType.PartyJoin, HandlePartyJoinMessage },
            { MessageType.PartyLeave, HandlePartyLeaveMessage },
        };
    }

    private void OnEnable()
    {
        ConnectionManager.GameDisconnected += OnGameDisconnected;
        ConnectionManager.MasterDisconnected += OnMasterDisconnected;
        ConnectionManager.MasterMessageReceived += OnMessageReceived;
    }

    private void OnDisable()
    {
        ConnectionManager.GameDisconnected -= OnGameDisconnected;
        ConnectionManager.MasterDisconnected -= OnMasterDisconnected;
        ConnectionManager.MasterMessageReceived -= OnMessageReceived;
    }

    private void OnGameDisconnected()
    {
        GameServerPort = null;
    }

    private void OnMasterDisconnected()
    {
        GameServerPort = null;
        PlayerAccountId = null;
        PartyView.Clear();
        PartyUpdated?.Invoke();
    }

    private void OnMessageReceived(string message)
    {
        string[] parts = message.Split("!");

        if (parts.Length < 1 || !int.TryParse(parts[0], out int messageType)) {
            Debug.LogWarning("Incorrect message format: " + message);
            return;
        }

        if (_incomingMessagesHandlers.ContainsKey((MessageType)messageType))
        {
            _incomingMessagesHandlers[(MessageType)messageType]?.Invoke(message);
        }
        else
        {
            Debug.LogWarning("Received unhandled message type:  " + message);
        }
    }

    private void HandlePlayerInfoMessage(string message)
    {
        Debug.Log($"Received init message: {message}");

        if (!PlayerInfoMessage.TryParse(message, out PlayerInfoMessage playerInfoMessage))
        {
            Debug.LogError("Failed to parse PlayerAccountId: " + message);
            return;
        }

        if (PlayerAccountId != null)
        {
            Debug.LogWarning("PlayerAccountId is already set to: " + PlayerAccountId);
        }

        PlayerAccountId = playerInfoMessage.PlayerId;
    }

    private void HandlePlayerCountMessage(string message)
    {
        Debug.Log($"Received init message: {message}");

        if (!PlayersCountMessage.TryParse(message, out PlayersCountMessage playersCountMessage))
        {
            Debug.LogError("Failed to parse PlayersCountMessage: " + message);
            return;
        }

        PlayersCount = playersCountMessage.PlayersCount;
        OnlinePlayersCountChanged?.Invoke();
    }

    private void HandleGameServerInfoMessage(string message)
    {
        if (!GameServerInfo.TryParse(message, out GameServerInfo gameServerInfo))
        {
            Debug.Log($"Incorrect GameServerInfo message format. Message: {message}");
            ConnectionManager.Instance.DisconnectGameServer();
            return;
        }

        Debug.Log($"GameServer port: {gameServerInfo.Port}");
        GameServerPort = gameServerInfo.Port;
    }

    private static void HandleCreateAccountResponseMessage(string message)
    {
        if (!CreateAccountResponseMessage.TryParse(message, out CreateAccountResponseMessage response))
        {
            Debug.LogError("Failed to parse CreateAccountResponseMessage: " + message);
            AccountManager.Instance.OnCreateAccountResponse(AccountErrorCode.UnknownError, string.Empty, string.Empty);
            return;
        }

        AccountManager.Instance.OnCreateAccountResponse((AccountErrorCode)response.ErrorCode, response.SessionToken, response.PlayerName);
    }

    private static void HandleLoginResponseMessage(string message)
    {
        if (!LoginResponseMessage.TryParse(message, out LoginResponseMessage response))
        {
            Debug.LogError("Failed to parse LoginResponseMessage: " + message);
            AccountManager.Instance.OnLoginResponse(AccountErrorCode.UnknownError, string.Empty, string.Empty);
            return;
        }

        AccountManager.Instance.OnLoginResponse((AccountErrorCode)response.ErrorCode, response.SessionToken, response.PlayerName);
    }

    private static void HandleLogoutResponseMessage(string message)
    {
        if (!LogoutResponseMessage.TryParse(message, out LogoutResponseMessage response))
        {
            Debug.LogError("Failed to parse LogoutResponseMessage: " + message);
            AccountManager.Instance.OnLogoutResponse(AccountErrorCode.UnknownError);
            return;
        }

        AccountManager.Instance.OnLogoutResponse((AccountErrorCode)response.ErrorCode);
    }

    private static void HandleChangeNameResponseMessage(string message)
    {
        if (!ChangeNameResponseMessage.TryParse(message, out ChangeNameResponseMessage response))
        {
            Debug.LogError("Failed to parse ChangeNameResponseMessage: " + message);
            AccountManager.Instance.OnNameChangedResponse(AccountErrorCode.UnknownError, string.Empty);
            return;
        }

        AccountManager.Instance.OnNameChangedResponse((AccountErrorCode)response.ErrorCode, response.NewName);
    }

    private static void HandleDeleteAccountResponseMessage(string message)
    {
        if (!DeleteAccountResponseMessage.TryParse(message, out DeleteAccountResponseMessage response))
        {
            Debug.LogError("Failed to parse DeleteAccountResponseMessage: " + message);
            AccountManager.Instance.OnDeleteAccountResponse(AccountErrorCode.UnknownError);
            return;
        }

        AccountManager.Instance.OnDeleteAccountResponse((AccountErrorCode)response.ErrorCode);
    }

    private void HandlePartyInfoMessage(string rawMessage)
    {
        if (!PartyInfoMessage.TryParse(rawMessage, out PartyInfoMessage message))
        {
            Debug.LogError("Failed to parse PartyInfoMessage: " + rawMessage);

            return;
        }

        PartyErrorCode errorCode = (PartyErrorCode)message.ErrorCode;
        if (errorCode != PartyErrorCode.None)
        {
            Debug.LogWarning($"PartyInfo error: {errorCode}");
            PartyError?.Invoke(errorCode);
            return;
        }

        PartyView.Init(message);
        PartyUpdated?.Invoke();
    }

    private void HandlePartyJoinMessage(string rawMessage)
    {
        if (!PartyJoinMessage.TryParse(rawMessage, out PartyJoinMessage message))
        {
            Debug.LogError("Failed to parse PartyJoinMessage: " + rawMessage);

            return;
        }

        PartyView.AddPlayer(message);
        PartyUpdated?.Invoke();
    }

    private void HandlePartyLeaveMessage(string rawMessage)
    {
        if (!PartyLeaveMessage.TryParse(rawMessage, out PartyLeaveMessage leaveMessage))
        {
            Debug.LogError("Failed to parse PartyLeaveMessage: " + rawMessage);

            return;
        }

        PartyView.RemovePlayer(leaveMessage);
        PartyUpdated?.Invoke();
    }
}
