using TMPro;
using UnityEngine;
using UnityEngine.UI;

public class AccountUI : UIWindow
{
    [SerializeField] private TMP_InputField _nameInputField;
    [SerializeField] private Button _changeNameButton;
    [SerializeField] private Button _confirmButton;
    [SerializeField] private Button _logoutButton;
    [SerializeField] private Button _deleteAccountButton;
    [SerializeField] private Button _closeButton;

    [Header("Delete Account Confirmation")]
    [SerializeField] private GameObject _deleteAccountConfirmPanel;
    [SerializeField] private TMP_InputField _deleteAccountPasswordInputField;
    [SerializeField] private Button _confirmDeleteAccountButton;
    [SerializeField] private Button _cancelDeleteAccountButton;

    protected override void Awake()
    {
        base.Awake();

        _changeNameButton.onClick.AddListener(OnChangeNameButton);
        _confirmButton.onClick.AddListener(OnConfirmButton);

        if (_logoutButton != null)
            _logoutButton.onClick.AddListener(OnLogoutButton);

        if (_deleteAccountButton != null)
            _deleteAccountButton.onClick.AddListener(OnDeleteAccountButton);

        if (_closeButton != null)
            _closeButton.onClick.AddListener(Close);

        if (_confirmDeleteAccountButton != null)
            _confirmDeleteAccountButton.onClick.AddListener(OnConfirmDeleteAccountButton);

        if (_cancelDeleteAccountButton != null)
            _cancelDeleteAccountButton.onClick.AddListener(OnCancelDeleteAccountButton);
    }

    private void OnEnable()
    {
        AccountManager.NameChanged += OnNameChanged;
        AccountManager.LoggedOut += Close;
    }

    private void OnDisable()
    {
        AccountManager.NameChanged -= OnNameChanged;
        AccountManager.LoggedOut -= Close;
    }

    public override void Open()
    {
        base.Open();
        RefreshName();
        SetEditingName(false);
        SetDeleteAccountConfirmPanelActive(false);
    }

    public override void Close()
    {
        SetEditingName(false);
        SetDeleteAccountConfirmPanelActive(false);
        base.Close();
    }

    private void OnChangeNameButton()
    {
        SetEditingName(true);
        _nameInputField.ActivateInputField();
    }

    private void OnConfirmButton()
    {
        string newName = _nameInputField.text;

        if (AccountManager.Instance != null && newName == AccountManager.Instance.PlayerName)
        {
            SetEditingName(false);
            return;
        }

        if (!AccountManager.ValidateInput(newName, "Name", out string errorMessage))
        {
            UIManager.Instance?.InfoUI?.Open(errorMessage, "OK", null);
            return;
        }

        AccountManager.Instance.ChangeName(newName);
    }

    private static void OnLogoutButton()
    {
        AccountManager.Instance.Logout();
    }

    private void OnDeleteAccountButton()
    {
        SetDeleteAccountConfirmPanelActive(true);

        if (_deleteAccountPasswordInputField != null)
            _deleteAccountPasswordInputField.ActivateInputField();
    }

    private void OnConfirmDeleteAccountButton()
    {
        string password = _deleteAccountPasswordInputField != null
            ? _deleteAccountPasswordInputField.text
            : string.Empty;

        if (!AccountManager.ValidateInput(password, "Password", out string errorMessage))
        {
            UIManager.Instance?.InfoUI?.Open(errorMessage, "OK", null);
            return;
        }

        AccountManager.Instance.DeleteAccount(password);
    }

    private void OnCancelDeleteAccountButton()
    {
        SetDeleteAccountConfirmPanelActive(false);
    }

    private void OnNameChanged()
    {
        RefreshName();
        SetEditingName(false);
    }

    private void RefreshName()
    {
        if (_nameInputField != null && AccountManager.Instance != null)
        {
            _nameInputField.text = AccountManager.Instance.PlayerName;
        }
    }

    private void SetEditingName(bool isEditing)
    {
        if (_nameInputField != null)
            _nameInputField.interactable = isEditing;

        if (_changeNameButton != null)
            _changeNameButton.gameObject.SetActive(!isEditing);

        if (_confirmButton != null)
            _confirmButton.gameObject.SetActive(isEditing);
    }

    private void SetDeleteAccountConfirmPanelActive(bool isActive)
    {
        if (_deleteAccountConfirmPanel != null)
            _deleteAccountConfirmPanel.SetActive(isActive);

        if (_deleteAccountPasswordInputField != null)
            _deleteAccountPasswordInputField.text = string.Empty;
    }
}
