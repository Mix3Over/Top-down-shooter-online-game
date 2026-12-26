using System;
using UnityEngine;

public class Player : MonoBehaviour
{
    public event Action HealthUpdated;
    public event Action Initialized;
    public event Action TeamChanged;

    public bool IsInitialized { get; private set; }
    public int Score { get; private set; }
    public int Team { get; private set; } = -1; // -1: no team

    public PlayerTypeData PlayerTypeData { get; private set; }
    public string PlayerName { get; private set; }
    public int Health { get; private set; }

    private Vector3 _currentMovementDirection;

    public GameObject Visual { get; private set; }

    public void Init(PlayerTypeData playerTypeData, string playerName, int health)
    {
        PlayerTypeData = playerTypeData;
        Health = health > 0 ? health : playerTypeData.StartingHealth;
        PlayerName = playerName;

        Visual = Instantiate(playerTypeData.VisualPrefab, transform);
        Visual.transform.SetLocalPositionAndRotation(Vector3.zero, Quaternion.identity);

        IsInitialized = true;
        Initialized?.Invoke();
        HealthUpdated?.Invoke();
    }

    private void Update()
    {
        if (PlayerTypeData == null)
            return;
        transform.position += PlayerTypeData.MovementSpeed * Time.deltaTime * _currentMovementDirection;
    }

    public void SetPositionAndRotation(Vector3 position, float rotation)
    {
        transform.position = position;
        Visual.transform.rotation = Quaternion.Euler(new Vector3(0,0,rotation));
    }

    public void SetHealth(int health)
    {
        Health = health;
        HealthUpdated?.Invoke();
    }

    public void SetTeam(int team)
    {
        Team = team;
        TeamChanged?.Invoke();
    }

    public void SetScore(int score)
    {
        Score = score;
    }
}
