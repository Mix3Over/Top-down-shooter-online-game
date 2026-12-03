using System;
using System.Diagnostics;
using System.Net;
using System.Threading;
using System.Threading.Tasks;
using Debug = UnityEngine.Debug;

// All messages go through GameNetworkingSockets (GNS):
//   "Tcp" functions -> reliable GNS messages
//   "Udp" functions -> unreliable GNS messages on the same game server connection
// Function names are the same as in the TCP/UDP version, so ConnectionManager barely changes.
public static class NetworkService
{
    public enum FailReason
    {
        Unknown,
        Timeout,
        Canceled
    }

    public struct CreateSocketResult
    {
        public readonly bool Success;
        public readonly GnsConnection Socket;
        public readonly FailReason FailReason;
        public readonly string ErrorMessage;

        public CreateSocketResult(FailReason failReason, string errorMessage = null)
        {
            Success = false;
            Socket = null;
            FailReason = failReason;
            ErrorMessage = errorMessage;
        }

        public CreateSocketResult(GnsConnection socket)
        {
            Success = true;
            Socket = socket;
            FailReason = default;
            ErrorMessage = null;
        }
    }

    public static async Task<CreateSocketResult> CreateTcpSocket(IPAddress ipAddr, int port, float timeout, CancellationToken cancellationToken)
    {
        GnsConnection socket = new();

        if (!socket.Connect(ipAddr.ToString(), (ushort)port, out string error))
            return new CreateSocketResult(FailReason.Unknown, error);

        Stopwatch stopwatch = Stopwatch.StartNew();

        while (!socket.IsConnected)
        {
            socket.Update();

            if (socket.State == GnsConnection.ConnectionState.Disconnected)
            {
                socket.Close();
                return new CreateSocketResult(FailReason.Unknown, socket.EndReason);
            }
            if (cancellationToken.IsCancellationRequested)
            {
                socket.Close();
                return new CreateSocketResult(FailReason.Canceled);
            }
            if (stopwatch.Elapsed.TotalSeconds > timeout)
            {
                socket.Close();
                return new CreateSocketResult(FailReason.Timeout);
            }

            await Task.Yield();
        }

        return new CreateSocketResult(socket);
    }

    // No separate UDP socket any more: unreliable messages use the game server connection
    public static void CreateUdpClient(GnsConnection gameConnection, out GnsConnection udpClient, out int localUdpPort)
    {
        udpClient = gameConnection;
        localUdpPort = 0;
    }

    public static async void StartUdpLoopAsync(GnsConnection udpClient, Action<string> onMessageReceived, CancellationToken cancellationToken)
    {
        Debug.Log("[UDP] Start read");

        while (!cancellationToken.IsCancellationRequested && udpClient.State == GnsConnection.ConnectionState.Connected)
        {
            udpClient.Update();

            while (udpClient.TryReceive(false, out GnsMessage message))
                onMessageReceived?.Invoke(message.Text.TrimEnd('~'));

            await Task.Yield();
        }
        Debug.Log("[UDP] End read");
    }

    public static async void StartTcpLoopAsync(GnsConnection socket, Action<string> onMessageReceived, Action onDisconnected, CancellationToken cancellationToken)
    {
        Debug.Log("[TCP] Started read loop...");

        while (!cancellationToken.IsCancellationRequested)
        {
            socket.Update();

            while (socket.TryReceive(true, out GnsMessage message))
            {
                foreach (string messageToProcess in message.Text.Split('~', StringSplitOptions.RemoveEmptyEntries))
                {
                    Debug.Log("[TCP] Received: " + messageToProcess);
                    onMessageReceived?.Invoke(messageToProcess);
                }
            }

            if (socket.State == GnsConnection.ConnectionState.Disconnected)
            {
                Debug.Log("[TCP] Disconnected: " + socket.EndReason);
                onDisconnected?.Invoke();
                return;
            }

            await Task.Yield();
        }
    }

    public static Task SendMessageAsync(GnsConnection socket, string message)
    {
        message += '~';
        socket?.SendReliable(message);
        Debug.Log($"[TCP] Sent message: \"{message}\"");
        return Task.CompletedTask;
    }

    public static Task SendUdpMessageAsync(GnsConnection udpClient, string message)
    {
        udpClient?.SendUnreliable(message);
        return Task.CompletedTask;
    }

    public static async Task<string> WaitForMessageAsync(GnsConnection socket, CancellationToken token)
    {
        while (!token.IsCancellationRequested && socket.State == GnsConnection.ConnectionState.Connected)
        {
            socket.Update();

            if (socket.TryReceive(true, out GnsMessage message))
                return message.Text;

            await Task.Yield();
        }
        return string.Empty;
    }

    public static void CloseSocket(GnsConnection socket)
    {
        socket?.Close();
    }
}
