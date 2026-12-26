#include <algorithm>
#include <climits>
#include <random>

#include "common/utils.hpp"
#include "gameMode.hpp"

const int spawnCandidatesCount = 20;

const GameModeConfig& getGameModeConfig(GameType gameType) {
    auto it = GameModeConfigs.find(gameType);
    return it != GameModeConfigs.end() ? it->second : GameModeConfigs.at(GameType::FFA);
}

void assignTeams(const PlayersMap& players) {
    std::vector<Player*> shuffled;
    for (const auto& [id, player] : players) {
        if (player->isInitialized)
            shuffled.push_back(player);
    }

    static std::mt19937 generator(std::random_device{}());
    std::shuffle(shuffled.begin(), shuffled.end(), generator);

    int team = getRandomNumberInRange(0, teamsCount) /* max is exclusive */;
    for (Player* player : shuffled) {
        player->team = team;
        team = (team + 1) % teamsCount;
    }
}

int getSmallerTeam(const PlayersMap& players) {
    int counts[teamsCount] = {};
    for (const auto& [id, player] : players) {
        if (player->isInitialized && player->team >= 0)
            counts[player->team]++;
    }
    return (int)(std::min_element(counts, counts + teamsCount) - counts);
}

int getTeamKills(const PlayersMap& players, int team) {
    int kills = 0;
    for (const auto& [id, player] : players) {
        if (player->team == team)
            kills += player->kills;
    }
    return kills;
}

void placeAtSpawnPoint(Player& player, const PlayersMap& players) {
    // Teams have their own spawn areas: team 0 on the left side of the map, team 1 on the right
    int minX = player.team == 1 ? 1800 : -2800;
    int maxX = player.team == 0 ? -1800 : 2800;

    long bestDistance = -1;
    int bestX = 0, bestY = 0;

    for (int i = 0; i < spawnCandidatesCount; i++) {
        long x = getRandomNumberInRange(minX, maxX);
        long y = getRandomNumberInRange(-1800, 1800);

        long closestEnemy = LONG_MAX;
        for (const auto& [id, other] : players) {
            if (other == &player || !other->isAlive || player.IsAllyOf(other->team))
                continue;

            long dx = x - other->positionX;
            long dy = y - other->positionY;
            closestEnemy = std::min(closestEnemy, dx * dx + dy * dy);
        }

        if (closestEnemy > bestDistance) {
            bestDistance = closestEnemy;
            bestX = (int)x;
            bestY = (int)y;
        }
    }

    player.positionX = bestX;
    player.positionY = bestY;
}

int getZoneRadius(int matchTimeMs) {
    int shrinkTimeMs = std::clamp(matchTimeMs - zoneShrinkDelayMs, 0, zoneShrinkDurationMs);
    return (int)((long long)zoneStartRadius * (zoneShrinkDurationMs - shrinkTimeMs) / zoneShrinkDurationMs);
}

bool isOutsideZone(const Player& player, int zoneRadius) {
    long x = player.positionX;
    long y = player.positionY;
    return x * x + y * y > (long)zoneRadius * zoneRadius || zoneRadius == 0;
}

MatchOutcome getMatchOutcome(const GameModeConfig& config, const PlayersMap& players, int matchTimeMs) {
    MatchOutcome outcome;

    // Sides (players or teams) that can still win: with respawn everyone who is in the match,
    // without it only those who are alive
    std::vector<int> sides;
    for (const auto& [id, player] : players) {
        if (!player->isParticipant || (!config.canRespawn && !player->isAlive))
            continue;

        int side = config.isTeamMode ? player->team : id;
        if (std::find(sides.begin(), sides.end(), side) == sides.end())
            sides.push_back(side);
    }

    int& winner = config.isTeamMode ? outcome.winnerTeam : outcome.winnerId;

    if (sides.size() <= 1) {
        outcome.isFinished = true;
        winner = sides.empty() ? -1 : sides[0];
        return outcome;
    }

    int bestKills = -1;
    int bestSide = -1;
    for (int side : sides) {
        int kills = config.isTeamMode ? getTeamKills(players, side) : players.at(side)->kills;
        if (kills > bestKills) {
            bestKills = kills;
            bestSide = side;
        } else if (kills == bestKills) {
            bestSide = -1; // draw
        }
    }

    bool isKillLimitReached = config.killLimit > 0 && bestKills >= config.killLimit;
    bool isTimeUp = config.timeLimitMs > 0 && matchTimeMs >= config.timeLimitMs;

    if (isKillLimitReached || isTimeUp) {
        outcome.isFinished = true;
        winner = bestSide;
    }
    return outcome;
}
