using System;
using System.Collections.Generic;
using System.Text;
using Valve.Sockets;

public struct GnsMessage
{
    public string Text;
    public bool Reliable;   // true = former TCP message, false = former UDP message
}

// One client connection to a GNS server (master server or game server).
// Usage: Connect() -> call Poll() every frame -> SendReliable/SendUnreliable -> Close().
// Events are raised from Poll(), so on the thread that calls it (Unity's main thread).
//
// No UnityEngine code here on purpose, so it can also be tested outside Unity.
public sealed class GnsConnection
{
    public enum ConnectionState { NotConnected, Connecting, Connected, Disconnected }

    public event Action Connected;
    public event Action<string> Disconnected;   // argument: reason

    public ConnectionState State { get; private set; } = ConnectionState.NotConnected;
    public string EndReason { get; private set; }
    public bool IsConnected => State == ConnectionState.Connected;

    private uint _handle;
    private bool _usesLibrary;
    private readonly NetworkingMessage[] _messages = new NetworkingMessage[64];

    // Used by NetworkService: Update() receives messages and keeps them here until TryReceive() takes them
    private readonly List<GnsMessage> _pollBuffer = new List<GnsMessage>();
    private readonly Queue<GnsMessage> _reliableMessages = new Queue<GnsMessage>();
    private readonly Queue<GnsMessage> _unreliableMessages = new Queue<GnsMessage>();

    public void Update()
    {
        _pollBuffer.Clear();
        Poll(_pollBuffer);
        foreach (GnsMessage message in _pollBuffer)
            (message.Reliable ? _reliableMessages : _unreliableMessages).Enqueue(message);
    }

    public bool TryReceive(bool reliable, out GnsMessage message)
    {
        return (reliable ? _reliableMessages : _unreliableMessages).TryDequeue(out message);
    }

    public bool Connect(string ip, ushort port, out string error)
    {
        error = null;
        if (State == ConnectionState.Connecting || State == ConnectionState.Connected)
        {
            error = "Already connected";
            return false;
        }

        ip = ip?.Trim();
        if (!System.Net.IPAddress.TryParse(ip, out _))
        {
            error = $"Invalid IP address: '{ip}'";
            return false;
        }

        if (!_usesLibrary)
        {
            if (!GnsLibrary.Acquire(out error))
                return false;
            _usesLibrary = true;
        }

        var address = new Address();
        address.SetAddress(ip, port);
        _handle = GnsLibrary.Sockets.Connect(ref address);

        if (_handle == 0)
        {
            error = "GNS Connect failed";
            ReleaseLibrary();
            return false;
        }

        GnsLibrary.Register(_handle, this);
        State = ConnectionState.Connecting;
        EndReason = null;
        return true;
    }

    // Runs GNS callbacks (may raise Connected / Disconnected) and appends received messages to 'received'.
    public void Poll(List<GnsMessage> received)
    {
        if (!_usesLibrary)
            return;

        GnsLibrary.RunCallbacks();

        // A callback above may have closed this connection
        while (_handle != 0)
        {
            int count = GnsLibrary.Sockets.ReceiveMessagesOnConnection(_handle, _messages, _messages.Length);
            if (count <= 0)
                break;

            for (int i = 0; i < count; i++)
            {
                byte[] buffer = new byte[_messages[i].length];
                _messages[i].CopyTo(buffer);
                bool reliable = (_messages[i].flags & (int)SendFlags.Reliable) != 0;
                _messages[i].Destroy(); // always free the message

                // Server messages still end with '~' (same format as the TCP version)
                received?.Add(new GnsMessage { Text = Encoding.UTF8.GetString(buffer).TrimEnd('~'), Reliable = reliable });
            }
        }
    }

    public bool SendReliable(string text) => Send(text, SendFlags.Reliable | SendFlags.NoNagle);

    public bool SendUnreliable(string text) => Send(text, SendFlags.Unreliable | SendFlags.NoNagle);

    private bool Send(string text, SendFlags flags)
    {
        if (!IsConnected)
            return false;

        Result result = GnsLibrary.Sockets.SendMessageToConnection(_handle, Encoding.UTF8.GetBytes(text), flags);
        return result == Result.OK;
    }

    // Closes the connection (queued reliable messages are still delivered) and releases the library.
    // Safe to call more than once, also from inside a Disconnected handler.
    public void Close(string reason = null)
    {
        if (_handle != 0)
        {
            GnsLibrary.Unregister(_handle);
            GnsLibrary.Sockets?.CloseConnection(_handle, 0, reason ?? "Closed", true);
            _handle = 0;
        }

        if (State == ConnectionState.Connecting || State == ConnectionState.Connected)
            State = ConnectionState.Disconnected;

        ReleaseLibrary();
    }

    // Called by GnsLibrary from RunCallbacks()
    internal void HandleStatus(Valve.Sockets.ConnectionState state, string endDebug)
    {
        switch (state)
        {
            case Valve.Sockets.ConnectionState.Connected:
                State = ConnectionState.Connected;
                Connected?.Invoke();
                break;

            case Valve.Sockets.ConnectionState.ClosedByPeer:
            case Valve.Sockets.ConnectionState.ProblemDetectedLocally:
                EndReason = string.IsNullOrEmpty(endDebug) ? state.ToString() : endDebug;
                State = ConnectionState.Disconnected;

                if (_handle != 0)
                {
                    GnsLibrary.Unregister(_handle);
                    GnsLibrary.Sockets.CloseConnection(_handle);
                    _handle = 0;
                }

                Disconnected?.Invoke(EndReason);
                break;
        }
    }

    private void ReleaseLibrary()
    {
        if (!_usesLibrary)
            return;
        _usesLibrary = false;
        GnsLibrary.Release();
    }
}
