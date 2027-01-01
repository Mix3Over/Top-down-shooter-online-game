using NetworkMessageSerialization;

namespace MasterServer.Incoming
{
    public enum AccountErrorCode
    {
        None = 0,
        UnknownError = 1,
        UsernameTaken = 2,
        InvalidCredentials = 3,
        InvalidSessionToken = 4,
        AlreadyLoggedIn = 5,
        NotLoggedIn = 6,
        InvalidFormat = 7
    }

    public enum MessageType
    {
        Heartbeat,
        PlayerInfo,
        PlayerCount,
        GameServerInfo,
        CreateAccountResponse,
        LoginResponse,
        LogoutResponse,
        ChangeNameResponse,
        DeleteAccountResponse,
        PartyInfo,
        PartyJoin,
        PartyLeave
    }

    public enum  PartyErrorCode
    {
        None = 0,
        NotInParty = 1,
        AlreadyInParty = 2,
        PartyNotFound = 3,
        PartyFull = 4,
    };

    [NetworkMessage((int)(Incoming.MessageType.Heartbeat))]
    public partial class HeartbeatMessage { }

    [NetworkMessage((int)Incoming.MessageType.PlayerInfo)]
    public partial class PlayerInfoMessage
    {
        public int PlayerId;
    }

    [NetworkMessage((int)Incoming.MessageType.PlayerCount)]
    public partial class PlayersCountMessage
    {
        public int PlayersCount;
    }

    [NetworkMessage((int)Incoming.MessageType.GameServerInfo)]
    public partial class GameServerInfo
    {
        public int Port;
    }

    [NetworkMessage((int)Incoming.MessageType.CreateAccountResponse)]
    public partial class CreateAccountResponseMessage
    {
        public int ErrorCode;
        public string SessionToken;
        public string PlayerName;
    }

    [NetworkMessage((int)Incoming.MessageType.LoginResponse)]
    public partial class LoginResponseMessage
    {
        public int ErrorCode;
        public string SessionToken;
        public string PlayerName;
    }

    [NetworkMessage((int)Incoming.MessageType.LogoutResponse)]
    public partial class LogoutResponseMessage
    {
        public int ErrorCode;
    }

    [NetworkMessage((int)Incoming.MessageType.ChangeNameResponse)]
    public partial class ChangeNameResponseMessage
    {
        public int ErrorCode;
        public string NewName;
    }

    [NetworkMessage((int)Incoming.MessageType.DeleteAccountResponse)]
    public partial class DeleteAccountResponseMessage
    {
        public int ErrorCode;
    }

    [NetworkMessage((int)Incoming.MessageType.PartyInfo)]
    public partial class PartyInfoMessage
    {
        public int ErrorCode;
        public int JoinCode;
        public int LeaderId;
        public string PlayerIds;
        public string PlayerNames;
    }

    [NetworkMessage((int)Incoming.MessageType.PartyJoin)]
    public partial class PartyJoinMessage
    {
        public int PlayerId;
        public string PlayerName;
    }

    [NetworkMessage((int)Incoming.MessageType.PartyLeave)]
    public partial class PartyLeaveMessage
    {
        public int PlayerId;
        public int PartyLeaderId;
    }
}
