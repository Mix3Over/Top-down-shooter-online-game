#pragma once

#include "common/messages.hpp"

namespace outgoingMessages {

    enum class Type {
        Init,
        InitLocalPlayer,
        InitPlayers,
        AddRemotePlayer,
        RemoveRemotePlayer,
        BulletSpawn,
        PlayerHit,
        RemoveBullet,
        PlayerScores,
        UPD_Update,
        MatchStateUpdate,
        PlayerTeams,
        MatchProgress,
        LocalPlayerDied,
        MatchResults,
        PlayerProgress,
    };

    struct Init : OutgoingMessage<Init> {
        static constexpr Type MessageType = Type::Init;

        int udpPort;
        int playerId;

        auto Fields() const { return std::tie(udpPort, playerId); }
    };

    struct InitLocalPlayer : OutgoingMessage<InitLocalPlayer> {
        static constexpr Type MessageType = Type::InitLocalPlayer;

        int positionX;
        int positionY;
        
        auto Fields() const { return std::tie(positionX, positionY); }
    };

    struct RemoveRemotePlayer : OutgoingMessage<RemoveRemotePlayer> {
        static constexpr Type MessageType = Type::RemoveRemotePlayer;

        int playerId;

        auto Fields() const { return std::tie(playerId); }
    };

    struct InitRemotePlayerRecord : OutgoingMessage<InitRemotePlayerRecord> {
        int id;
        std::string name;
        int type;
        int positionX;
        int positionY;
        int rotation;
        int health;

        auto Fields() const {
            return std::tie(id, name, type, positionX, positionY, rotation, health);
        }
    };

    struct InitRemotePlayers : OutgoingMultilineMessage<InitRemotePlayers, InitRemotePlayerRecord> { 
        static constexpr Type MessageType = Type::InitPlayers;
     };

    struct AddRemotePlayer : OutgoingMessage<AddRemotePlayer> {
        static constexpr Type MessageType = Type::AddRemotePlayer;

        int id;
        std::string name;
        int type;
        int positionX;
        int positionY;
        int rotation;
        int health;

        auto Fields() const { return std::tie(id, name, type, positionX, positionY, rotation, health); }
    };

    struct BulletSpawn : OutgoingMessage<BulletSpawn> {
        static constexpr Type MessageType = Type::BulletSpawn;

        int id;
        int playerId;
        int positionX;
        int positionY;
        int direction;

        auto Fields() const { return std::tie(id, playerId, positionX, positionY, direction); }
    };

    struct PlayerHit : OutgoingMessage<PlayerHit> {
        static constexpr Type MessageType = Type::PlayerHit;

        int playerId;
        int bulletId;
        int health;
        bool isAlive;

        auto Fields() const { return std::tie(playerId, bulletId, health, isAlive); }
    };

    struct RemoveBullet : OutgoingMessage<RemoveBullet> {
        static constexpr Type MessageType = Type::RemoveBullet;

        int id;

        auto Fields() const { return std::tie(id); }
    };

    struct PlayerScoreRecord : OutgoingMessage<PlayerScoreRecord> {
        int id;
        int points;

        auto Fields() const { return std::tie(id, points); }
    };

    struct PlayerScores : OutgoingMultilineMessage<PlayerScores, PlayerScoreRecord> { 
        static constexpr Type MessageType = Type::PlayerScores;
     };

    struct UPD_UpdateRecord : OutgoingMessage<UPD_UpdateRecord> {
        int id;
        int positionX;
        int positionY;
        int rotation;

        auto Fields() const { return std::tie(id, positionX, positionY, rotation); }
    };

    struct UPD_Update : OutgoingMultilineMessage<UPD_Update, UPD_UpdateRecord> { 
        static constexpr Type MessageType = Type::UPD_Update;
    };

    struct MatchStateUpdate : OutgoingMessage<MatchStateUpdate> {
        static constexpr Type MessageType = Type::MatchStateUpdate;

        int state;
        int secondsLeft;
        int currentPlayers;
        int requiredPlayers;

        auto Fields() const { return std::tie(state,secondsLeft,currentPlayers, requiredPlayers);}
    };

    struct PlayerTeamRecord : OutgoingMessage<PlayerTeamRecord> {
        int id;
        int team;

        auto Fields() const { return std::tie(id, team); }
    };

    struct PlayerTeams : OutgoingMultilineMessage<PlayerTeams, PlayerTeamRecord> {
        static constexpr Type MessageType = Type::PlayerTeams;
    };

    struct MatchProgress : OutgoingMessage<MatchProgress> {
        static constexpr Type MessageType = Type::MatchProgress;

        int secondsLeft; // -1: no time limit
        int killLimit;   // 0: no kill limit
        int team0Kills;
        int team1Kills;
        int zoneRadius;  // -1: no zone

        auto Fields() const { return std::tie(secondsLeft, killLimit, team0Kills, team1Kills, zoneRadius); }
    };

    struct LocalPlayerDied : OutgoingMessage<LocalPlayerDied> {
        static constexpr Type MessageType = Type::LocalPlayerDied;

        int respawnSeconds; // -1: no respawn, the player becomes a spectator

        auto Fields() const { return std::tie(respawnSeconds); }
    };

    struct MatchResultRecord : OutgoingMessage<MatchResultRecord> {
        int id;
        std::string name;
        int team;
        int kills;
        int deaths;
        int isWinner; // 0 for everyone: draw

        auto Fields() const { return std::tie(id, name, team, kills, deaths, isWinner); }
    };

    struct MatchResults : OutgoingMultilineMessage<MatchResults, MatchResultRecord> {
        static constexpr Type MessageType = Type::MatchResults;
    };

    struct PlayerProgress : OutgoingMessage<PlayerProgress> {
        static constexpr Type MessageType = Type::PlayerProgress;

        int level;
        int xp;
        int xpToNextLevel;
        int upgradePoints;
        int damage;
        int maxHealth;
        int shootingCooldown;

        auto Fields() const { return std::tie(level, xp, xpToNextLevel, upgradePoints, damage, maxHealth, shootingCooldown); }
    };
}

namespace outgoingMasterServerMessages {
    enum class Type {
        GameServerInfo,
        MatchStarted,
    };

    struct GameServerInfo : OutgoingMessage<GameServerInfo> {
        static constexpr Type MessageType = Type::GameServerInfo;

        int tcpPort;

        auto Fields() const { return std::tie(tcpPort); }
    };

    struct MatchStarted: OutgoingMessage<MatchStarted> {
        static constexpr Type MessageType = Type::MatchStarted;

        auto Fields() const { return std::tie();}
    };
}
