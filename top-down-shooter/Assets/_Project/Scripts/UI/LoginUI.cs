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

    private void OnLoginButton()
    {

    }

    private void OnCreateAccountButton()
    {

    }

    private void ValidateInput()
    {

    }
}
