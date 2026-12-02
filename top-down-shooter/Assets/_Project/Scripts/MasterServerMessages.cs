using NetworkMessageSerialization;

namespace MasterServer
{
    public enum IncomingMessageType
    {
        Heartbeat,
        PlayerInfo,
        PlayerCount,
        GameServerInfo
    }

    [NetworkMessage((int)IncomingMessageType.Heartbeat)]
    public partial class HeartbeatMessage { }

    [NetworkMessage((int)IncomingMessageType.PlayerInfo)]
    public partial class PlayerInfoMessage
    {
        public int PlayerId;
    }

    [NetworkMessage((int)IncomingMessageType.PlayerCount)]
    public partial class PlayersCountMessage
    {
        public int PlayersCount;
    }

    [NetworkMessage((int)IncomingMessageType.GameServerInfo)]
    public partial class GameServerInfo
    {
        public int Port;
    }

    public enum OutgoingMessageType
    {
        StartGame
    }

    [NetworkMessage((int)IncomingMessageType.GameServerInfo)]
    public partial class StartGameMessage
    {
        public int GameType;
    }
}


