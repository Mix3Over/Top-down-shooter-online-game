
public class AccountManager : Singleton<AccountManager>
{
    public bool IsLoggedIn { get; private set; }
    public string PlayerName { get; private set; } = "Player";


    public void CreateAccount(string login, string password)
    {

    }

    public void Login(string login, string password)
    {

    }

    public void Logout()
    {

    }

    public void ChangeName(string newName)
    {

    }
}
