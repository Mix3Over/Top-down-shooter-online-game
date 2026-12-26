using System.Collections.Generic;
using System.Linq;
using TMPro;
using UnityEngine;

public class LeaderboardUI : UIWindow
{
    [SerializeField] private Transform _leaderboardListParent;

    private List<Transform> _children;

    private void Start()
    {
        _children = new List<Transform>(_leaderboardListParent.childCount);
        foreach (Transform child in _leaderboardListParent)
        {
            _children.Add(child);
            child.gameObject.SetActive(false);
        }

        UpdateLeaderboard();
    }

    private void OnEnable()
    {
        GameManager.PlayerScoresUpdated += UpdateLeaderboard;
    }

    private void OnDisable()
    {
        GameManager.PlayerScoresUpdated -= UpdateLeaderboard;
    }

    private void UpdateLeaderboard()
    {
        if (GameManager.Instance == null || GameManager.Instance.Players == null || GameManager.Instance.Players.Count == 0)
            return;

        List<Player> players = GameManager.Instance.Players.Values.ToList();

        players.Sort((p1, p2) => p2.Score.CompareTo(p1.Score));

        foreach (Transform child in _children)
            child.gameObject.SetActive(false);

        for (int i = 0; i < _children.Count &&  i < players.Count; i++)
        {
            bool isLocalPlayer = GameManager.Instance.LocalPlayer == players[i];
            string underline = isLocalPlayer ? "<u>" : "";
            _children[i].GetChild(0).GetComponent<TMP_Text>().text = (i + 1) + " " + underline + MatchModeController.ColorizeForTeam(players[i].PlayerName, players[i].Team);
            _children[i].GetChild(1).GetComponent<TMP_Text>().text = players[i].Score.ToString();
            _children[i].gameObject.SetActive(true);
        }
    }
}
