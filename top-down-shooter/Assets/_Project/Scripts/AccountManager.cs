
using System;
using MasterServer;
using MasterServer.Incoming;
using MasterServer.Outgoing;
using UnityEngine;

public class AccountManager : Singleton<AccountManager>
{
    public static event Action NameChanged;
    public static event Action LoggedIn;
    public static event Action LoggedOut;

    public const int MinInputLength = 5;
    public static readonly char[] ForbiddenChars = { '!', ';', '~' };

    private const string DefaultPlayerName = "Player";
    private const string LoginPrefKey = "Account_Login";
    private const string SessionTokenPrefKey = "Account_SessionToken";

    public bool IsLoggedIn { get; private set; }
    public bool IsAutoLoggingIn { get; private set; }
    public string PlayerName { get; private set; } = DefaultPlayerName;
    public string LoginName { get; private set; }

    public bool HasSavedSession =>
        !string.IsNullOrEmpty(PlayerPrefs.GetString(LoginPrefKey, string.Empty)) &&
        !string.IsNullOrEmpty(PlayerPrefs.GetString(SessionTokenPrefKey, string.Empty));

    private string _sessionToken;
    private string _pendingLogin;

    private void OnEnable()
    {
        ConnectionManager.MasterConnected += OnMasterConnected;
        ConnectionManager.MasterDisconnected += OnMasterDisconnected;

        if (ConnectionManager.Instance != null &&
            ConnectionManager.Instance.IsConnectedToMasterServer &&
            !IsLoggedIn &&
            !IsAutoLoggingIn)
        {
            OnMasterConnected();
        }
    }

    private void OnDisable()
    {
        ConnectionManager.MasterConnected -= OnMasterConnected;
        ConnectionManager.MasterDisconnected -= OnMasterDisconnected;
    }

    public static bool ValidateInput(string value, string fieldName, out string errorMessage)
    {
        if (string.IsNullOrWhiteSpace(value) || value.Length < MinInputLength)
        {
            errorMessage = $"{fieldName} must be at least {MinInputLength} characters long.";
            return false;
        }

        if (value.IndexOfAny(ForbiddenChars) >= 0)
        {
            errorMessage = $"{fieldName} cannot contain characters: ! ; ~";
            return false;
        }

        errorMessage = null;
        return true;
    }

    public void CreateAccount(string login, string password)
    {
        if (!EnsureConnectedToMaster())
            return;

        _pendingLogin = login;
        IsAutoLoggingIn = false;

        UIManager.Instance?.InfoUI?.Open("Creating account...", "", null, false);

        CreateAccountMessage message = new(login, password);
        ConnectionManager.Instance.SendMessageToMasterServer(message.ToString());
    }

    public void Login(string login, string password)
    {
        if (!EnsureConnectedToMaster())
            return;

        _pendingLogin = login;
        IsAutoLoggingIn = false;

        UIManager.Instance?.InfoUI?.Open("Logging in...", "", null, false);

        LoginMessage message = new(login, password);
        ConnectionManager.Instance.SendMessageToMasterServer(message.ToString());
    }

    public bool TryLoginWithSavedToken()
    {
        if (!HasSavedSession)
            return false;

        if (ConnectionManager.Instance == null || !ConnectionManager.Instance.IsConnectedToMasterServer)
            return false;

        string savedLogin = PlayerPrefs.GetString(LoginPrefKey, string.Empty);
        string savedToken = PlayerPrefs.GetString(SessionTokenPrefKey, string.Empty);

        _pendingLogin = savedLogin;
        IsAutoLoggingIn = true;

        UIManager.Instance?.InfoUI?.Open("Logging in...", "", null, false);

        LoginWithTokenMessage message = new(savedLogin, savedToken);
        ConnectionManager.Instance.SendMessageToMasterServer(message.ToString());

        return true;
    }

    public void Logout()
    {
        if (!IsLoggedIn || !EnsureConnectedToMaster())
            return;

        UIManager.Instance?.InfoUI?.Open("Logging out...", "", null, false);

        LogoutMessage message = new(_sessionToken ?? string.Empty);
        ConnectionManager.Instance.SendMessageToMasterServer(message.ToString());
    }

    public void DeleteAccount(string password)
    {
        if (!IsLoggedIn || !EnsureConnectedToMaster())
            return;

        UIManager.Instance?.InfoUI?.Open("Deleting account...", "", null, false);

        DeleteAccountMessage message = new(
            PlayerPrefs.GetString(LoginPrefKey, string.Empty),
            _sessionToken ?? string.Empty,
            password);

        ConnectionManager.Instance.SendMessageToMasterServer(message.ToString());
    }

    public void ChangeName(string newName)
    {
        if (!IsLoggedIn || !EnsureConnectedToMaster())
            return;

        UIManager.Instance?.InfoUI?.Open("Changing name...", "", null, false);

        ChangeNameMessage message = new(newName);
        ConnectionManager.Instance.SendMessageToMasterServer(message.ToString());
    }

    public void OnCreateAccountResponse(AccountErrorCode errorCode, string sessionToken, string playerName)
    {
        if (errorCode != AccountErrorCode.None)
        {
            _pendingLogin = null;
            ShowError(errorCode, "Failed to create account.");
            return;
        }

        CompleteLogin(_pendingLogin, sessionToken, playerName);
    }

    public void OnLoginResponse(AccountErrorCode errorCode, string sessionToken, string playerName)
    {
        bool wasAutoLogin = IsAutoLoggingIn;
        IsAutoLoggingIn = false;

        if (errorCode != AccountErrorCode.None)
        {
            _pendingLogin = null;
            IsLoggedIn = false;

            if (wasAutoLogin)
            {
                ClearSavedSession();
                UIManager.Instance?.MainMenuUI?.LoginUI?.Open();
            }

            ShowError(errorCode, "Failed to log in.");
            return;
        }

        string effectiveToken = string.IsNullOrEmpty(sessionToken)
            ? PlayerPrefs.GetString(SessionTokenPrefKey, string.Empty)
            : sessionToken;

        CompleteLogin(_pendingLogin, effectiveToken, playerName);
    }

    public void OnLogoutResponse(AccountErrorCode errorCode)
    {
        if (errorCode != AccountErrorCode.None)
        {
            ShowError(errorCode, "Failed to log out.");
            return;
        }

        ClearSessionState(clearSavedPrefs: true);
        UIManager.Instance?.InfoUI?.Close();
        NameChanged?.Invoke();
        LoggedOut?.Invoke();
    }

    public void OnDeleteAccountResponse(AccountErrorCode errorCode)
    {
        if (errorCode != AccountErrorCode.None)
        {
            ShowError(errorCode, "Failed to delete account.");
            return;
        }

        ClearSessionState(clearSavedPrefs: true);
        NameChanged?.Invoke();
        LoggedOut?.Invoke();
        UIManager.Instance?.InfoUI?.Open("Account has been deleted.", "OK", null);
    }

    public void OnNameChangedResponse(AccountErrorCode errorCode, string newName)
    {
        if (errorCode != AccountErrorCode.None)
        {
            ShowError(errorCode, "Failed to change name.");
            return;
        }

        if (!string.IsNullOrEmpty(newName))
        {
            PlayerName = newName;
        }

        UIManager.Instance?.InfoUI?.Close();
        NameChanged?.Invoke();
    }

    private void OnMasterConnected()
    {
        if (IsLoggedIn)
            return;

        if (!TryLoginWithSavedToken())
        {
            UIManager.Instance?.MainMenuUI?.LoginUI?.Open();
        }
    }

    private void OnMasterDisconnected()
    {
        bool wasLoggedIn = IsLoggedIn;
        ClearSessionState(clearSavedPrefs: false);

        if (!wasLoggedIn)
            return;

        NameChanged?.Invoke();
        UIManager.Instance?.MainMenuUI?.AccountUI?.Close();
    }

    private static bool EnsureConnectedToMaster()
    {
        if (ConnectionManager.Instance != null && ConnectionManager.Instance.IsConnectedToMasterServer)
            return true;

        UIManager.Instance?.InfoUI?.Open("Not connected to master server.", "OK", null);
        return false;
    }

    private void CompleteLogin(string login, string sessionToken, string playerName)
    {
        IsLoggedIn = true;
        IsAutoLoggingIn = false;
        LoginName = login;
        _sessionToken = sessionToken;
        string fallbackName = string.IsNullOrEmpty(login) ? DefaultPlayerName : login;
        PlayerName = string.IsNullOrEmpty(playerName) ? fallbackName : playerName;
        _pendingLogin = null;

        if (!string.IsNullOrEmpty(LoginName) && !string.IsNullOrEmpty(_sessionToken))
        {
            SaveSession(LoginName, _sessionToken);
        }

        UIManager.Instance?.InfoUI?.Close();
        LoggedIn?.Invoke();
        NameChanged?.Invoke();
    }

    private void ClearSessionState(bool clearSavedPrefs)
    {
        IsLoggedIn = false;
        IsAutoLoggingIn = false;
        LoginName = null;
        _sessionToken = null;
        _pendingLogin = null;
        PlayerName = DefaultPlayerName;

        if (clearSavedPrefs)
        {
            ClearSavedSession();
        }
    }

    private static void SaveSession(string login, string sessionToken)
    {
        PlayerPrefs.SetString(LoginPrefKey, login);
        PlayerPrefs.SetString(SessionTokenPrefKey, sessionToken);
        PlayerPrefs.Save();
    }

    private static void ClearSavedSession()
    {
        PlayerPrefs.DeleteKey(LoginPrefKey);
        PlayerPrefs.DeleteKey(SessionTokenPrefKey);
        PlayerPrefs.Save();
    }

    private static void ShowError(AccountErrorCode errorCode, string fallbackMessage)
    {
        string message = GetErrorMessage(errorCode, fallbackMessage);
        Debug.LogWarning($"[AccountManager] Error ({errorCode}): {message}");
        UIManager.Instance?.InfoUI?.Open(message, "OK", null);
    }

    private static string GetErrorMessage(AccountErrorCode errorCode, string fallbackMessage)
    {
        return errorCode switch
        {
            AccountErrorCode.UsernameTaken => "This username is already taken.",
            AccountErrorCode.InvalidCredentials => "Invalid login or password.",
            AccountErrorCode.InvalidSessionToken => "Session expired. Please log in again.",
            AccountErrorCode.AlreadyLoggedIn => "This account is already logged in.",
            AccountErrorCode.NotLoggedIn => "You are not logged in.",
            AccountErrorCode.InvalidFormat => "Invalid input format.",
            _ => fallbackMessage
        };
    }
}
