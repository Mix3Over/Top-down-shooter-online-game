using NetworkMessageSerialization;

namespace MasterServer.Outgoing
{
    public enum OutgoingMessageType
    {
        StartGame,
        CreateAccount,
        Login,
        LoginWithToken,
        Logout,
        ChangeName,
        DeleteAccount,
        CreateParty,
        JoinParty,
        LeaveParty,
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

    [NetworkMessage((int)OutgoingMessageType.CreateParty)]
    public partial class CreatePartyMessage
    {
    }

    [NetworkMessage((int)OutgoingMessageType.JoinParty)]
    public partial class JoinPartyMessage
    {
        public int JoinCode;
    }

    [NetworkMessage((int)OutgoingMessageType.LeaveParty)]
    public partial class LeavePartyMessage
    {
    }
}