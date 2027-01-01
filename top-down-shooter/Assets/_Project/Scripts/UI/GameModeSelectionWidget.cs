using TMPro;
using UnityEngine;
using UnityEngine.UI;
using System.Collections.Generic;

public class GameModeSelectionWidget : UIWindow
{
    [SerializeField] private GameObject _gameModeSelection;
    [SerializeField] private List<Button> _gameModeButtons;

    protected override void Awake()
    {
        base.Awake();

        for (int i = 0; i < _gameModeButtons.Count; i++)
        {
            int index = i;
            _gameModeButtons[i].onClick.AddListener(() => OnGameModeSelected(index));
            _gameModeButtons[i].GetComponentInChildren<TMP_Text>().text = ((GameType)index).ToString().Replace('_', ' ');
        }

    }

    private void OnGameModeSelected(int gameTypeIndex)
    {
        GameManager.SetGameType(gameTypeIndex);
        ConnectionManager.Instance.ConnectToGameServer(AccountManager.Instance.PlayerName);
        Close();
    }
}
