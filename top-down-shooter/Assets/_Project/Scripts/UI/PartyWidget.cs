using System;
using MasterServer.Outgoing;
using TMPro;
using UnityEngine;
using UnityEngine.UI;

public class PartyWidget : MonoBehaviour
{
    [SerializeField] private Button _createButton;
    [SerializeField] private Button _joinButton;
    [SerializeField] private GameObject _joinPartyWidget;
    [SerializeField] private Button _cancelJoinParty;
    [SerializeField] private Button _confirmJoinParty;
    [SerializeField] private TMP_InputField _joinCodeInputField;

    [Header("Party View")]
    [SerializeField] private GameObject _partyView;
    [SerializeField] private RectTransform _playersParent;
    [SerializeField] private TMP_Text _playerPrefab;
    [SerializeField] private TMP_Text _joinCodeText;

    [SerializeField] private Button _leaveButton;
    [SerializeField] private Button _copyButton;

    private const int JoinCodeLength = 5;

    private PartyView View => MasterServerManager.Instance.PartyView;

    private void Refresh()
    {
        bool isInParty = View.IsInParty;

        _createButton.gameObject.SetActive(!isInParty);
        _joinButton.gameObject.SetActive(!isInParty);
        _partyView.SetActive(isInParty);

        if (isInParty)
            _joinPartyWidget.SetActive(false);

        if (!isInParty)
            return;

        for (int i = _playersParent.childCount - 1; i >= 0; i--)
        {
            Destroy(_playersParent.GetChild(i).gameObject);
        }

        foreach (PartyView.PartyPlayer player in View.Players)
        {
            TMP_Text playerText = Instantiate(_playerPrefab, _playersParent);
            playerText.text = player.PlayerId == View.LeaderId
                ? $"{player.PlayerName} (Leader)"
                : player.PlayerName;
        }

        _joinCodeText.text = View.JoinCode.ToString();
    }

    private void OnCreateButton()
    {
        CreatePartyMessage message = new();
        ConnectionManager.Instance.SendMessageToMasterServer(message.ToString());
    }

    private void OnJoinButton()
    {
        _joinCodeInputField.text = string.Empty;
        _confirmJoinParty.interactable = false;
        _joinPartyWidget.SetActive(true);
    }

    private void OnCancelJoinParty()
    {
        _joinPartyWidget.SetActive(false);
    }

    private void OnJoinCodeChanged(string value)
    {
        string trimmed = value.Trim();
        _confirmJoinParty.interactable = trimmed.Length == JoinCodeLength && int.TryParse(trimmed, out _);
    }

    private void OnConfirmJoinParty()
    {
        string trimmed = _joinCodeInputField.text.Trim();
        if (trimmed.Length != JoinCodeLength || !int.TryParse(trimmed, out int joinCode))
        {
            Debug.LogWarning("Invalid party join code.");
            return;
        }

        JoinPartyMessage message = new(joinCode: joinCode);
        ConnectionManager.Instance.SendMessageToMasterServer(message.ToString());
    }

    private void OnLeaveButton()
    {
        LeavePartyMessage message = new();
        ConnectionManager.Instance.SendMessageToMasterServer(message.ToString());

        View.Clear();
        Refresh();
    }

    private void OnCopyButton()
    {
        GUIUtility.systemCopyBuffer = View.JoinCode.ToString();
    }

    private void OnEnable()
    {
        MasterServerManager.PartyUpdated += Refresh;

        if (MasterServerManager.Instance != null)
            Refresh();
    }

    private void OnDisable()
    {
        MasterServerManager.PartyUpdated -= Refresh;
    }

    private void Awake()
    {
        _createButton.onClick.AddListener(OnCreateButton);
        _joinButton.onClick.AddListener(OnJoinButton);
        _cancelJoinParty.onClick.AddListener(OnCancelJoinParty);
        _confirmJoinParty.onClick.AddListener(OnConfirmJoinParty);
        _joinCodeInputField.onValueChanged.AddListener(OnJoinCodeChanged);
        _leaveButton.onClick.AddListener(OnLeaveButton);
        _copyButton.onClick.AddListener(OnCopyButton);

        _joinPartyWidget.SetActive(false);
        _confirmJoinParty.interactable = false;
    }
}
