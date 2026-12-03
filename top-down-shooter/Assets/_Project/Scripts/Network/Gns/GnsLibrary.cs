using System;
using System.Collections.Generic;
using System.Text;
using Valve.Sockets;

// Shared access to the native GameNetworkingSockets library.
//
// - The library is initialized by the first user and shut down when the last one releases it.
//   (Shutting it down while a connection still uses it crashes Unity.)
// - GNS has ONE global status callback, so events are routed to the GnsConnection that owns the handle.
//
// No UnityEngine code here on purpose, so it can also be tested outside Unity.
public static class GnsLibrary
{
    public static NetworkingSockets Sockets { get; private set; }

    private static int _users;
    private static NetworkingUtils _utils;
    private static StatusCallback _statusCallback; // static field: the GC must never collect it while native code can call it
    private static readonly Dictionary<uint, GnsConnection> _connections = new Dictionary<uint, GnsConnection>();

    public static bool Acquire(out string error)
    {
        error = null;

        if (_users == 0)
        {
            var errorMessage = new StringBuilder(Library.maxErrorMessageLength);
            if (!Library.Initialize(errorMessage))
            {
                error = errorMessage.ToString();
                return false;
            }

            Sockets = new NetworkingSockets();
            _utils = new NetworkingUtils();
            _statusCallback = OnStatusChanged;
            _utils.SetStatusCallback(_statusCallback);
        }

        _users++;
        return true;
    }

    public static void Release()
    {
        if (_users <= 0)
            return;

        _users--;
        if (_users > 0)
            return;

        // Last user is gone: now it's safe to shut the native library down.
        _utils?.Dispose();
        _utils = null;
        Library.Deinitialize();
        Sockets = null;
        _statusCallback = null;
        _connections.Clear();
    }

    // Call before ReceiveMessages: dispatches queued status changes (Connected / Disconnected).
    public static void RunCallbacks()
    {
        Sockets?.RunCallbacks();
    }

    internal static void Register(uint handle, GnsConnection connection) => _connections[handle] = connection;
    internal static void Unregister(uint handle) => _connections.Remove(handle);

    // Needed for IL2CPP builds: native code may only call static methods marked like this.
#if UNITY_5_3_OR_NEWER
    [AOT.MonoPInvokeCallback(typeof(StatusCallback))]
#endif
    private static void OnStatusChanged(ref StatusInfo info)
    {
        if (_connections.TryGetValue(info.connection, out GnsConnection connection))
            connection.HandleStatus(info.connectionInfo.state, info.connectionInfo.endDebug);
    }

    // Resets static state when "Enter Play Mode without domain reload" is used.
#if UNITY_5_3_OR_NEWER
    [UnityEngine.RuntimeInitializeOnLoadMethod(UnityEngine.RuntimeInitializeLoadType.SubsystemRegistration)]
#endif
    private static void ResetStatics()
    {
        _users = 0;
        _utils = null;
        Sockets = null;
        _statusCallback = null;
        _connections.Clear();
    }
}
