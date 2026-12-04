using System;
using System.Collections.Generic;
using MasterServer;
using UnityEngine;

public class MasterServerManager : Singleton<MasterServerManager>
{
    public static event Action PlayerCountChanged;

    public int? PlayerAccountId { get; private set; }
    public int? GameServerPort { get; private set; }

    public int PlayersCount { get; private set; }

    private Dictionary<IncomingMessageType, Action<string>> _incomingMessagesHandlers;

    protected override void Awake()
    {
        base.Awake();

        _incomingMessagesHandlers = new Dictionary<IncomingMessageType, Action<string>>()
        {
            { IncomingMessageType.PlayerInfo, HandlePlayerInfoMessage },
            { IncomingMessageType.Heartbeat, null },
            { IncomingMessageType.PlayerCount, HandlePlayerCountMessage },
            { IncomingMessageType.GameServerInfo, HandleGameServerInfoMessage },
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
        PlayerCountChanged?.Invoke();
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
}
