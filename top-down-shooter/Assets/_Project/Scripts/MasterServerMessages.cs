using NetworkMessageSerialization;

namespace MasterServer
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

    public enum IncomingMessageType
    {
        Heartbeat,
        PlayerInfo,
        PlayerCount,
        GameServerInfo,
        CreateAccountResponse,
        LoginResponse,
        LogoutResponse,
        ChangeNameResponse,
        DeleteAccountResponse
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

    [NetworkMessage((int)IncomingMessageType.CreateAccountResponse)]
    public partial class CreateAccountResponseMessage
    {
        public int ErrorCode;
        public string SessionToken;
        public string PlayerName;
    }

    [NetworkMessage((int)IncomingMessageType.LoginResponse)]
    public partial class LoginResponseMessage
    {
        public int ErrorCode;
        public string SessionToken;
        public string PlayerName;
    }

    [NetworkMessage((int)IncomingMessageType.LogoutResponse)]
    public partial class LogoutResponseMessage
    {
        public int ErrorCode;
    }

    [NetworkMessage((int)IncomingMessageType.ChangeNameResponse)]
    public partial class ChangeNameResponseMessage
    {
        public int ErrorCode;
        public string NewName;
    }

    [NetworkMessage((int)IncomingMessageType.DeleteAccountResponse)]
    public partial class DeleteAccountResponseMessage
    {
        public int ErrorCode;
    }

    public enum OutgoingMessageType
    {
        StartGame,
        CreateAccount,
        Login,
        LoginWithToken,
        Logout,
        ChangeName,
        DeleteAccount
    }

    [NetworkMessage((int)OutgoingMessageType.StartGame)]
    public partial class StartGameMessage
    {
        public int GameType;
    }

    [NetworkMessage((int)OutgoingMessageType.CreateAccount)]
    public partial class CreateAccountMessage
    {
        public string Login;
        public string Password;
    }

    [NetworkMessage((int)OutgoingMessageType.Login)]
    public partial class LoginMessage
    {
        public string Login;
        public string Password;
    }

    [NetworkMessage((int)OutgoingMessageType.LoginWithToken)]
    public partial class LoginWithTokenMessage
    {
        public string Login;
        public string SessionToken;
    }

    [NetworkMessage((int)OutgoingMessageType.Logout)]
    public partial class LogoutMessage
    {
        public string SessionToken;
    }

    [NetworkMessage((int)OutgoingMessageType.ChangeName)]
    public partial class ChangeNameMessage
    {
        public string NewName;
    }

    [NetworkMessage((int)OutgoingMessageType.DeleteAccount)]
    public partial class DeleteAccountMessage
    {
        public string Login;
        public string SessionToken;
        public string Password;
    }
}
