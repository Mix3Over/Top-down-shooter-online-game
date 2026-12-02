using NetworkMessageSerialization;

namespace GameServer
{
    public enum IncomingMessageType
    {
        ServerInfo,
        InitLocalPlayer,
        InitPlayers,
        AddRemotePlayer,
        RemoveRemotePlayer,
        BulletSpawn,
        PlayerHit,
        RemoveBullet,
        PlayerScores,
        UpdUpdate
    }

    public enum OutgoingMessageType
    {
        Init,
        Shoot,
        UpdUpdate
    }

    [NetworkMessage((int)IncomingMessageType.ServerInfo)]
    public partial class GameServerInfoMessage
    {
        public int UdpPort;
        public int PlayerID;
    }
}
