using TMPro;
using UnityEngine;
using UnityEngine.UI;

public class MainMenuUI : UIWindow
{
    [field: SerializeField] public GameModeSelectionWidget GameModeSelectionWidget { get; private set; }
    [field: SerializeField] public PartyWidget PartyWidget { get; private set; }
    [field: SerializeField] public LoginUI LoginUI { get; private set; }
    [field: SerializeField] public AccountUI AccountUI { get; private set; }

    [SerializeField] private TMP_Text _activePlayersCountText;
    [SerializeField] private TMP_Text _playerNameText;
    [SerializeField] private Button _accountButton;

    protected override void Awake()
    {
        base.Awake();
        _accountButton.onClick.AddListener(OnAccountButton);
    }

    private void OnEnable()
    {
        MasterServerManager.OnlinePlayersCountChanged += UpdateOnlinePlayersesCount;
        AccountManager.NameChanged += UpdatePlayerName;
        AccountManager.LoggedIn += OnLoggedIn;
        AccountManager.LoggedOut += OnLoggedOut;
    }

    private void OnDisable()
    {
        MasterServerManager.OnlinePlayersCountChanged -= UpdateOnlinePlayersesCount;
        AccountManager.NameChanged -= UpdatePlayerName;
        AccountManager.LoggedIn -= OnLoggedIn;
        AccountManager.LoggedOut -= OnLoggedOut;
    }

    public override void Open()
    {
        base.Open();
        GameModeSelectionWidget.Open();
        UpdateOnlinePlayersesCount();
        UpdatePlayerName();

        if (AccountManager.Instance == null || AccountManager.Instance.IsLoggedIn)
            return;

        bool waitingForAutoLogin = AccountManager.Instance.HasSavedSession &&
            (AccountManager.Instance.IsAutoLoggingIn ||
             ConnectionManager.Instance == null ||
             !ConnectionManager.Instance.IsConnectedToMasterServer);

        if (!waitingForAutoLogin)
        {
            LoginUI.Open();
        }
    }

    private void OnAccountButton()
    {
        if (AccountManager.Instance != null && AccountManager.Instance.IsLoggedIn)
        {
            AccountUI?.Open();
        }
        else
        {
            LoginUI?.Open();
        }
    }

    private void OnLoggedIn()
    {
        LoginUI?.Close();
        UpdatePlayerName();
    }

    private void OnLoggedOut()
    {
        AccountUI?.Close();
        UpdatePlayerName();
        LoginUI?.Open();
    }

    private void UpdateOnlinePlayersesCount()
    {
        _activePlayersCountText.text = $"Players online: {MasterServerManager.Instance.PlayersCount}";
    }

    private void UpdatePlayerName()
    {
        _playerNameText.text = AccountManager.Instance != null ? AccountManager.Instance.PlayerName : string.Empty;
    }
}
