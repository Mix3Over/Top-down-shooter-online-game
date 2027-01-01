using NetworkMessageSerialization;

namespace GameServer
{
    public enum IncomingMessageType
    {
        GameServerInfo,
        InitLocalPlayer,
        InitPlayers,
        AddRemotePlayer,
        RemoveRemotePlayer,
        BulletSpawn,
        PlayerHit,
        RemoveBullet,
        PlayersScores,
        UpdUpdate,
        MatchStateUpdate,
        PlayerTeams,
        MatchProgress,
        LocalPlayerDied,
        MatchResults,
        PlayerProgress
    }

    [NetworkMessage((int)IncomingMessageType.GameServerInfo)]
    public partial class GameServerInfoMessage
    {
        public int UdpPort;
        public int PlayerId;
    }

    [NetworkMessage((int)IncomingMessageType.InitLocalPlayer)]
    public partial class InitLocalPlayerMessage
    {
        public int PositionX;
        public int PositionY;
    }

    [NetworkMessage((int)IncomingMessageType.InitPlayers, true)]
    public partial class InitPlayerMessage
    {
        public int PlayerId;
        public string PlayerName;
        public int PlayerType;
        public int PositionX;
        public int PositionY;
        public int Rotation;
        public int Health;
    }

    [NetworkMessage((int)IncomingMessageType.AddRemotePlayer)]
    public partial class AddRemotePlayerMessage
    {
        public int PlayerId;
        public string PlayerName;
        public int PlayerType;
        public int PositionX;
        public int PositionY;
        public int Rotation;
        public int Health;
    }

    [NetworkMessage((int)IncomingMessageType.RemoveRemotePlayer)]
    public partial class RemoveRemotePlayerMessage
    {
        public int PlayerId;
    }

    [NetworkMessage((int)IncomingMessageType.BulletSpawn)]
    public partial class BulletSpawnMessage
    {
        public int BulletId;
        public int ShooterId;
        public int PositionX;
        public int PositionY;
        public int Rotation;
    }

    [NetworkMessage((int)IncomingMessageType.PlayerHit)]
    public partial class PlayerHitMessage
    {
        public int PlayerId;
        public int BulletId;
        public int Health;
        public int IsAlive;
    }

    [NetworkMessage((int)IncomingMessageType.RemoveBullet)]
    public partial class RemoveBulletMessage
    {
        public int BulletId;
    }

    [NetworkMessage((int)IncomingMessageType.PlayersScores, true)]
    public partial class PlayersScoresMessage
    {
        public int PlayerId;
        public int Score;
    }

    [NetworkMessage((int)IncomingMessageType.UpdUpdate, true)]
    public partial class IncomingUpdUpdateMessage
    {
        public int PlayerId;
        public int PositionX;
        public int PositionY;
        public int Rotation;
    }

    [NetworkMessage((int)IncomingMessageType.PlayerTeams, true)]
    public partial class PlayerTeamMessage
    {
        public int PlayerId;
        public int Team;
    }

    [NetworkMessage((int)IncomingMessageType.MatchProgress)]
    public partial class MatchProgressMessage
    {
        public int SecondsLeft; // -1: no time limit
        public int KillLimit; // 0: no kill limit
        public int Team0Kills;
        public int Team1Kills;
        public int ZoneRadius; // -1: no zone
    }

    [NetworkMessage((int)IncomingMessageType.LocalPlayerDied)]
    public partial class LocalPlayerDiedMessage
    {
        public int RespawnSeconds; // -1: no respawn, the player becomes a spectator
    }

    [NetworkMessage((int)IncomingMessageType.MatchResults, true)]
    public partial class MatchResultMessage
    {
        public int PlayerId;
        public string PlayerName;
        public int Team;
        public int Kills;
        public int Deaths;
        public int IsWinner;
    }

    [NetworkMessage((int)IncomingMessageType.PlayerProgress)]
    public partial class PlayerProgressMessage
    {
        public int Level;
        public int Xp;
        public int XpToNextLevel;
        public int UpgradePoints;
        public int Damage;
        public int MaxHealth;
        public int ShootingCooldown;
    }

    public enum OutgoingMessageType
    {
        Init,
        Shoot,
        UpdUpdate,
        Upgrade
    }

    [NetworkMessage((int)OutgoingMessageType.Init)]
    public partial class InitMessage
    {
        public int LocalUdpPort;
        public string PlayerName;
        public int PlayerType;
    }

    [NetworkMessage((int)OutgoingMessageType.Shoot)]
    public partial class ShootMessage
    {
    }

    [NetworkMessage((int)OutgoingMessageType.UpdUpdate)]
    public partial class OutgoingUpdUpdateMessage
    {
        public int PlayerID;
        public int MoveX;
        public int MoveY;
        public int Rotation;
        public int IsShooting;
    }

    [NetworkMessage((int)OutgoingMessageType.Upgrade)]
    public partial class UpgradeMessage
    {
        public int Stat;
    }
}
