using System;
using System.Collections.Generic;
using UnityEngine;

// Test client for GameNetworkingSockets (used by GnsTestUI in TestNetworkScene).
// Connects to the server on Start and raises events for status changes and received messages.
// The connection itself is GnsConnection - the same class ConnectionManager uses in the game.
public class GnsTestClient : MonoBehaviour
{
    [SerializeField] private string serverIp = "127.0.0.1";
    [SerializeField] private ushort serverPort = 7777; // 7777 = gnsEcho (default), 27020 = Valve's example_chat server

    // Both events are raised on Unity's main thread (from Update), so UI code can use them directly.
    public event Action<string> StatusChanged;
    public event Action<string> MessageReceived;

    public bool IsConnected => _connection != null && _connection.IsConnected;
    public string Status { get; private set; } = "Not started";

    private GnsConnection _connection;
    private readonly List<GnsMessage> _inbox = new();

    private void Start()
    {
        _connection = new GnsConnection();
        _connection.Connected += () => SetStatus("Connected");
        _connection.Disconnected += reason => SetStatus("Disconnected: " + reason);

        if (!_connection.Connect(serverIp, serverPort, out string error))
        {
            SetStatus("Can't connect: " + error);
            return;
        }

        SetStatus("Connecting to " + serverIp.Trim() + ":" + serverPort + "...");
    }

    private void Update()
    {
        if (_connection == null)
            return;

        _inbox.Clear();
        _connection.Poll(_inbox);

        foreach (GnsMessage message in _inbox)
        {
            Debug.Log("[GNS] Received: " + message.Text);
            MessageReceived?.Invoke(message.Text);
        }
    }

    // Sends a reliable text message. Returns false if we are not connected.
    public bool Send(string text)
    {
        if (_connection == null || !_connection.SendReliable(text))
            return false;

        Debug.Log("[GNS] Sent: " + text);
        return true;
    }

    private void SetStatus(string status)
    {
        Status = status;
        Debug.Log("[GNS] " + status);
        StatusChanged?.Invoke(status);
    }

    // Runs when Play mode stops: close the connection (this also releases the shared native library).
    private void OnDestroy()
    {
        _connection?.Close("Test client closed");
        _connection = null;
    }
}
