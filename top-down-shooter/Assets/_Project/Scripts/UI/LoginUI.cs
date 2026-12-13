using TMPro;
using UnityEngine;
using UnityEngine.UI;

public class LoginUI : UIWindow
{
    [SerializeField] private Button _loginButton;
    [SerializeField] private Button _createAccountButton;

    [SerializeField] private TMP_InputField _nameInputField;
    [SerializeField] private TMP_InputField _passwordInputField;

    protected override void Awake()
    {
        base.Awake();

        _loginButton.onClick.AddListener(OnLoginButton);
        _createAccountButton.onClick.AddListener(OnCreateAccountButton);
    }

    private void OnEnable()
    {
        AccountManager.LoggedIn += Close;
    }

    private void OnDisable()
    {
        AccountManager.LoggedIn -= Close;
    }

    public override void Open()
    {
        base.Open();
        _passwordInputField.text = string.Empty;
    }

    private void OnLoginButton()
    {
        if (!ValidateInput(out string login, out string password))
            return;

        AccountManager.Instance.Login(login, password);
    }

    private void OnCreateAccountButton()
    {
        if (!ValidateInput(out string login, out string password))
            return;

        AccountManager.Instance.CreateAccount(login, password);
    }

    private bool ValidateInput(out string login, out string password)
    {
        login = _nameInputField.text;
        password = _passwordInputField.text;

        if (!AccountManager.ValidateInput(login, "Login", out string errorMessage) ||
            !AccountManager.ValidateInput(password, "Password", out errorMessage))
        {
            UIManager.Instance?.InfoUI?.Open(errorMessage, "OK", null);
            return false;
        }

        return true;
    }
}
