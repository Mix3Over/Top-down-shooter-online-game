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
        UDP_Update
    }

    public enum OutgoingMessageType
    {
        Init,
        Shoot,
        UpdUpdate
    }


    [NetworkMessage((int)IncomingMessageType.ServerInfo)]
    public partial class ServerInfoMessage
    {
        public int udpPort;
        public int playerID;
    }
}
