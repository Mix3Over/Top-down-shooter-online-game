using System.Collections.Generic;
using System.Linq;
using MasterServer.Incoming;

public class PartyView
{
    public struct PartyPlayer
    {
        public int PlayerId;
        public string PlayerName;

        public PartyPlayer(int playerId, string playerName)
        {
            PlayerId = playerId;
            PlayerName = playerName;
        }
    }

    public bool IsInParty;
    public int JoinCode;
    public int LeaderId;
    public List<PartyPlayer> Players = new();

    public bool IsLeader => IsInParty && MasterServerManager.Instance != null && LeaderId == MasterServerManager.Instance.PlayerAccountId;

    public void Init(PartyInfoMessage partyInfo)
    {
        IsInParty = true;
        JoinCode = partyInfo.JoinCode;
        LeaderId = partyInfo.LeaderId;

        Players.Clear();

        if (string.IsNullOrEmpty(partyInfo.PlayerIds) || string.IsNullOrEmpty(partyInfo.PlayerNames))
            return;

        List<int> playerIds = partyInfo.PlayerIds.Split(',').Select(int.Parse).ToList();
        List<string> playerNames = partyInfo.PlayerNames.Split(',').ToList();

        int count = System.Math.Min(playerIds.Count, playerNames.Count);
        for (int i = 0; i < count; i++)
        {
            Players.Add(new PartyPlayer(playerIds[i], playerNames[i]));
        }
    }

    public void AddPlayer(PartyJoinMessage message)
    {
        Players.Add(new PartyPlayer(message.PlayerId, message.PlayerName));
    }

    public void RemovePlayer(PartyLeaveMessage message)
    {
        int index = Players.FindIndex(x => x.PlayerId == message.PlayerId);
        if (index >= 0)
            Players.RemoveAt(index);

        LeaderId = message.PartyLeaderId;
    }

    public void Clear()
    {
        IsInParty = false;
        LeaderId = -1;
        JoinCode = -1;
        Players.Clear();
    }
}
