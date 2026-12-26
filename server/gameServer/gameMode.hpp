#pragma once

#include <unordered_map>
#include <vector>

#include "common/GameType.hpp"
#include "player.hpp"

// All numbers that define how the game modes play are kept here.
struct GameModeConfig {
    bool hasMatchRules;   // false: endless game (FFA), none of the rules below apply
    bool isTeamMode;
    bool canRespawn;
    bool hasShrinkingZone;
    int killLimit;        // 0: no limit. Team modes count kills of the whole team
    int timeLimitMs;      // 0: no limit
};

inline const std::unordered_map<GameType, GameModeConfig> GameModeConfigs = {
    { GameType::FFA, {
        .hasMatchRules = false, .isTeamMode = false, .canRespawn = true, .hasShrinkingZone = false,
        .killLimit = 0, .timeLimitMs = 0 } },
    { GameType::Solo_Deathmatch, {
        .hasMatchRules = true, .isTeamMode = false, .canRespawn = true, .hasShrinkingZone = false,
        .killLimit = 15, .timeLimitMs = 5 * 60 * 1000 } },
    { GameType::Solo_LastManStanding, {
        .hasMatchRules = true, .isTeamMode = false, .canRespawn = false, .hasShrinkingZone = true,
        .killLimit = 0, .timeLimitMs = 0 } },
    { GameType::Team_Deathmatch, {
        .hasMatchRules = true, .isTeamMode = true, .canRespawn = true, .hasShrinkingZone = false,
        .killLimit = 30, .timeLimitMs = 5 * 60 * 1000 } },
    { GameType::Team_LastManStanding, {
        .hasMatchRules = true, .isTeamMode = true, .canRespawn = false, .hasShrinkingZone = true,
        .killLimit = 0, .timeLimitMs = 0 } },
};

const int respawnDelayMs = 4000;

const int zoneShrinkDelayMs = 60 * 1000;     // the zone covers the whole map until then
const int zoneShrinkDurationMs = 120 * 1000; // time needed to shrink to radius 0
const int zoneStartRadius = 3650;            // reaches the corners of the 6000x4000 map
const int zoneDamagePercent = 5;             // of max health, once per second

const int teamsCount = 2;

struct MatchOutcome {
    bool isFinished = false;
    // Neither is set: draw
    int winnerId = -1;
    int winnerTeam = -1;
};

using PlayersMap = std::unordered_map<int, Player*>;

const GameModeConfig& getGameModeConfig(GameType gameType);

void assignTeams(const PlayersMap& players);
int getSmallerTeam(const PlayersMap& players);
int getTeamKills(const PlayersMap& players, int team);

// Moves the player to the safest of a few random points (far from living enemies)
void placeAtSpawnPoint(Player& player, const PlayersMap& players);

int getZoneRadius(int matchTimeMs);
bool isOutsideZone(const Player& player, int zoneRadius);

MatchOutcome getMatchOutcome(const GameModeConfig& config, const PlayersMap& players, int matchTimeMs);
