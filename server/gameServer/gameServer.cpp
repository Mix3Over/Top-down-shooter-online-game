#include <algorithm>
#include <chrono>
#include <cmath>
#include <signal.h>

#include <string>
#include <vector>
#include <unordered_map>

#include "common/utils.hpp"
#include "common/connectionService.hpp"
#include "common/GameType.hpp"
#include "outgoingMessages.hpp"
#include "incomingMessages.hpp"
#include "player.hpp"
#include "bullet.hpp"
#include "playerTypeConfig.hpp"
#include "gameMode.hpp"

ConnectionService connectionService;
Connection* masterServerConnection;

const int bulletLifetime = 128;
const int ticksPerSecond = 32;
const int noActivePlayerTimeout = 5000; // 5 seconds

int tickCount = 0;

int nextPlayerID = 0;
int nextBulletID = 0;

std::chrono::steady_clock::time_point lastActivePlayerTime;

GameType currentGameType = GameType::FFA;

std::unordered_map<int, Bullet> idToBullet;
std::unordered_map<int, Player*> idToPlayer;
std::unordered_map<const Connection*, Player> connectionToPlayerMap;

enum class MatchState {
    WaitingForPlayers,
    Countdown,
    InProgress,
    Finished
};

const int minPlayersToStart = 2;
const int countdownDurationMs = 5000;

MatchState matchState = MatchState::WaitingForPlayers;
std::chrono::steady_clock::time_point countdownStartTime;
int lastBroadcastedSecondsLeft = -1;

std::chrono::steady_clock::time_point matchStartTime;
std::chrono::steady_clock::time_point lastZoneDamageTime;
outgoingMessages::MatchResults matchResults;

void handleMsgInit(Player& player, const incomingPlayerMessages::InitMessage& message);
void handleMsgUdpUpdate(const incomingPlayerMessages::UDP_UpdateMessage& message);
void handleSetGameModeMessage(const incomingMasterServerMessages::SetGameModeMessage& message);
void spawnBulletForPlayer(Player& player);
void playersUpdate(int deltaTime);
int getInitializedPlayersCount();
void broadcastMatchState(int secondsLeft, int currentPlayers);
void updateMatchState(bool forceBroadcast = false);
void startMatchRules();
void onPlayerKilled(Player& player, int killerId);
void sendPlayerTeams();
void sendMatchProgress();
void addSpectator(Player& player, const incomingPlayerMessages::InitMessage& message);
void sendPlayerProgress(Player& player);
void addXp(int playerId, int amount);
void handleMsgUpgrade(Player& player, const incomingPlayerMessages::UpgradeMessage& message);

void onMasterServerDisconnected(const Connection& connection) {
    printf("[GameServer] Master server disconnected. Closing game server.\n");
    connectionService.closeAllConnections();
    exit(0);
}

void onNewMasterServerMessage(const Connection& connection, const std::string& message) {
    using namespace incomingMasterServerMessages;

    printf("[GameServer] Received message from master server: %s\n", message.c_str());

    auto messageParts = split(message, fieldSeparator);
    Type messageType = (Type)std::stoi(messageParts[0].data());

    switch (messageType){
        case Type::SetGameMode: {
            SetGameModeMessage setGameModeMessage;

            if(!setGameModeMessage.TryParse(messageParts)){
                printf("[GameServer] Failed to parse SetGameModeMessage: %s\n", message.c_str());
                return;
            }
            handleSetGameModeMessage(setGameModeMessage);
            break;
        }
        default:
            printf("[GameServer] Unknown message type from master server: %d Message: %s\n", (int)messageType, message.c_str());
            break;
    }
}

void onNewConnection(Connection& connection) {
    connectionToPlayerMap[&connection] = Player(nextPlayerID++, connection);
    Player& newPlayer = connectionToPlayerMap[&connection];
    idToPlayer[newPlayer.id] = &newPlayer;

    outgoingMessages::Init initMessage{ 
        .udpPort = connectionService.getUdpPort(), 
        .playerId = newPlayer.id 
    };

    connectionService.sendTcpMessageTo(*newPlayer.connection, initMessage);
}

void onNewPlayerMessage(const Connection& connection, const std::string& message) {
    using namespace incomingPlayerMessages;

    if(!connectionToPlayerMap.contains(&connection)) {
        printf("[GameServer] Received message from unknown connection\nSource: %d\nMessage: %s\n", connection.tcpFd, message.c_str());
        return;
    }

    Player& player = connectionToPlayerMap[&connection];

    Type messageType;
    std::vector<std::string_view> messageParts;
    
    splitMessage(message, messageParts, messageType);

    switch (messageType){
        case Type::Init: {
            InitMessage initMessage;

            if(!initMessage.TryParse(messageParts)){
                printf("[GameServer] Failed to parse InitMessage: %s\n", message.c_str());
                return;
            }
            handleMsgInit(player, initMessage);
            break;
        }
        case Type::Upgrade: {
            UpgradeMessage upgradeMessage;

            if(!upgradeMessage.TryParse(messageParts)){
                printf("[GameServer] Failed to parse UpgradeMessage: %s\n", message.c_str());
                return;
            }
            handleMsgUpgrade(player, upgradeMessage);
            break;
        }
        default:
            printf("[GameServer] Unknown message type from player: %d Message: %s\n", (int)messageType, message.c_str());
            break;
    }
}

void onNewUdpMessage(char* messageBuffer) {
    using namespace incomingPlayerMessages;

    Type messageType;
    std::vector<std::string_view> messageParts;
    std::string message = std::string(messageBuffer);
    
    splitMessage(message, messageParts, messageType);

    switch (messageType){
        case Type::UDP_Update: {
            UDP_UpdateMessage udpUpdateMessage;

            if(!udpUpdateMessage.TryParse(messageParts)){
                printf("[GameServer] Failed to parse UDP_UpdateMessage: %s\n", messageBuffer);
                return;
            }

            handleMsgUdpUpdate(udpUpdateMessage);
            break;
        }
        default:
            printf("[GameServer] Unknown UDP message type: %d Message: %s\n", (int)messageType, messageBuffer);
            break;
    }
}

void onPlayerDisconnected(const Connection& connection) {
    if(!connectionToPlayerMap.contains(&connection)) {
        printf("[GameServer] Unknown connection disconnected\n");
        return;
    }

    Player* player = &connectionToPlayerMap[&connection];
    idToPlayer.erase(player->id);

    printf("[GameServer] Client Id: %d, tcpFd: %d disconnected\n", player->id, player->connection->tcpFd);

    outgoingMessages::RemoveRemotePlayer removeMessage{ .playerId = player->id };

    connectionToPlayerMap.erase(&connection);
    connectionService.sendTcpMessageToAll(removeMessage);
    updateMatchState(true);
}

void handleSetGameModeMessage(const incomingMasterServerMessages::SetGameModeMessage& message) {
    currentGameType = (GameType)message.gameMode;
    printf("[GameServer] Game mode set to: %d\n", (int)currentGameType);
}

void handleMsgUdpUpdate(const incomingPlayerMessages::UDP_UpdateMessage& message) {
    if (!idToPlayer.contains(message.playerId))
        return;

    Player *player = idToPlayer[message.playerId];
    player->inputMoveX = message.moveX;
    player->inputMoveY = message.moveY;
    player->rotation = message.rotation;
    player->isShooting = (message.isShooting !=0);
}

void handleMsgInit(Player& player, const incomingPlayerMessages::InitMessage& message) {
    const GameModeConfig& config = getGameModeConfig(currentGameType);

    if (config.hasMatchRules) {
        // Choosing a class again would revive or heal the player. Respawning is up to the server.
        if (player.isInitialized)
            return;

        if (matchState == MatchState::Finished || (matchState == MatchState::InProgress && !config.canRespawn)) {
            addSpectator(player, message);
            return;
        }
    }

    player.Initialize(message.udpPort, message.name, message.type);

    if (config.hasMatchRules && matchState == MatchState::InProgress) {
        player.isParticipant = true;
        if (config.isTeamMode)
            player.team = getSmallerTeam(idToPlayer);
        placeAtSpawnPoint(player, idToPlayer);
    }

    printf("[GameServer] Player initialized: %d\n", player.isAlive);

    outgoingMessages::InitLocalPlayer initMessage{ .positionX = player.positionX, .positionY = player.positionY };
    connectionService.sendTcpMessageTo(*player.connection, initMessage);
    sendPlayerProgress(player);
        
    outgoingMessages::InitRemotePlayers initRemotePlayersMessage;
    for (const auto& [id, player] : idToPlayer) {
        if (!player->isAlive) continue;

        initRemotePlayersMessage.addRecord(outgoingMessages::InitRemotePlayerRecord { 
            .id = player->id, 
            .name = player->name,
            .type = player->type,
            .positionX = player->positionX,
            .positionY = player->positionY,
            .rotation = player->rotation,
            .health = player->health
        });
    }
    connectionService.sendTcpMessageTo(*player.connection, initRemotePlayersMessage);

    outgoingMessages::AddRemotePlayer addPlayerMessage{ 
        .id = player.id,
        .name = player.name,
        .type = player.type,
        .positionX = player.positionX,
        .positionY = player.positionY,
        .rotation = player.rotation,
        .health = player.health
    };

    connectionService.sendTcpMessageToAll(addPlayerMessage);
    updateMatchState(true);

    if (config.hasMatchRules && matchState == MatchState::InProgress) {
        sendPlayerTeams();
        sendMatchProgress();
    }
}

void spawnBulletForPlayer(Player &player)
{
    if (!player.isAlive)
        return;

    Bullet bulletData{
        .id = nextBulletID++,
        .playerId = player.id,
        .positionX = player.positionX,
        .positionY = player.positionY,
        .direction = player.rotation,
        .speed = player.bulletSpeed,
        .lifetime = bulletLifetime,
        .damage = player.damage,
        .team = player.team};

    idToBullet[bulletData.id] = bulletData;

    printf("[GameServer] Player %d shot bullet %d at (%d, %d) with rotation %d\n", player.id, bulletData.id, player.positionX, player.positionY, player.rotation);

    outgoingMessages::BulletSpawn shootMessage{
        .id = bulletData.id,
        .playerId = bulletData.playerId,
        .positionX = bulletData.positionX,
        .positionY = bulletData.positionY,
        .direction = bulletData.direction};

    connectionService.sendTcpMessageToAll(shootMessage);
}

void playersUpdate(int deltaTime)
{
    auto now = std::chrono::steady_clock::now();

    for (auto &[id, player] : idToPlayer)
    {
        if (!player->isInitialized || !player->isAlive)
            continue;

        float dirX = player->inputMoveX / 100.0f;
        float dirY = player->inputMoveY / 100.0f;
        float length = std::sqrt(dirX * dirX + dirY * dirY);

        if (length > 1.0f)
        {
            dirX /= length;
            dirY /= length;
        }

        player->positionX += (int)std::round(100.0f * player->movementSpeed * dirX * deltaTime / 1000.0f);
        player->positionY += std::round(100.0f * player->movementSpeed * dirY * deltaTime / 1000.0f);

        if (player->positionX > 3000)
            player->positionX = 3000;
        if (player->positionX < -3000)
            player->positionX = -3000;
        if (player->positionY > 2000)
            player->positionY = 2000;
        if (player->positionY < -2000)
            player->positionY = -2000;

        if (matchState == MatchState::InProgress && player->isShooting)
        {
            auto elapsedTime = std::chrono::duration_cast<std::chrono::milliseconds>(now - player->lastShootTime).count();
            if (elapsedTime >= player->shootingCooldown)
            {
                player->lastShootTime = now;
                spawnBulletForPlayer(*player);
            }
        }
    }
}

void bulletsUpdate(int deltaTime) {
    for (auto it = idToBullet.begin(); it != idToBullet.end(); ) {
        
        auto& bulletData = it->second; 
        bool bulletRemoved = false;

        // Aktualizacja pozycji
        bulletData.positionX += 100 * bulletData.speed * cos(bulletData.direction * M_PI / 180.0) * deltaTime / 1000;
        bulletData.positionY += 100 * bulletData.speed * sin(bulletData.direction * M_PI / 180.0) * deltaTime / 1000;

        // Sprawdzanie kolizji z graczami
        for (const auto& playerEntry : idToPlayer) {
            const auto& player = playerEntry.second;

            if (player->id == bulletData.playerId || !player->isAlive || player->IsAllyOf(bulletData.team))
                continue; 

            long dx = bulletData.positionX - player->positionX;
            long dy = bulletData.positionY - player->positionY;
            long distanceSquared = dx * dx + dy * dy;
            long collisionDistance = 65; 

            if (distanceSquared <= collisionDistance * collisionDistance) {
                
                idToPlayer[player->id]->health -= bulletData.damage;
                addXp(bulletData.playerId, 10);
                
                printf("[GameServer] Player %d hit by bullet %d. Health: %d\n",
                       player->id, bulletData.id, idToPlayer[player->id]->health);

                
                if (idToPlayer[player->id]->health <= 0) {
                    printf("[GameServer] Player %d has died.\n", player->id);

                    onPlayerKilled(*player, bulletData.playerId);
                }

                outgoingMessages::PlayerHit hitMessage{ 
                    .playerId = player->id, 
                    .bulletId = bulletData.id, 
                    .health = idToPlayer[player->id]->health, 
                    .isAlive = idToPlayer[player->id]->isAlive 
                };

                connectionService.sendTcpMessageToAll(hitMessage);

                it = idToBullet.erase(it); 
                bulletRemoved = true;
                break; 
            }
        }
        
        if (bulletRemoved) 
            continue;

        bulletData.lifetime -= 1;

        if (bulletData.lifetime <= 0) {
            outgoingMessages::RemoveBullet removeMessage{ .id = bulletData.id };
            connectionService.sendTcpMessageToAll(removeMessage);

            it = idToBullet.erase(it);
        } else {
            ++it;
        }
    }
}

void updatePlayersScore(){
    if (matchState == MatchState::InProgress && !getGameModeConfig(currentGameType).hasMatchRules)
    {
        for (const auto &i : idToPlayer)
        {
            if (i.second->isAlive)
                idToPlayer[i.first]->points += 1;
        }
    }

    outgoingMessages::PlayerScores scoreMessage;
    for(const auto& [id, player] : idToPlayer){
        if(!player->isInitialized)
            continue;
        scoreMessage.addRecord(outgoingMessages::PlayerScoreRecord { 
            .id = player->id, 
            .points = player->points 
        });
    }

    connectionService.sendTcpMessageToAll(scoreMessage);
}

void sendUpdateToPlayers(){
    outgoingMessages::UPD_Update updateMessage;
    for(const auto& [id, player] : idToPlayer){
        if(!player->isAlive)
            continue;

        updateMessage.addRecord(outgoingMessages::UPD_UpdateRecord { 
            .id = player->id, 
            .positionX = player->positionX, 
            .positionY = player->positionY, 
            .rotation = player->rotation 
        });
    }

    connectionService.sendUdpMessageToAll(updateMessage);
}

int getInitializedPlayerCount(){
    int count = 0;
    for (const auto& [id,player]: idToPlayer){
        if (player->isInitialized){
            count++;
        }
    }
    return count;
}

void broadcastMatchState(int secondsLeft, int currentPlayers) {
    outgoingMessages::MatchStateUpdate stateMessage {
        .state = static_cast<int>(matchState),
        .secondsLeft = secondsLeft,
        .currentPlayers = currentPlayers,
        .requiredPlayers = minPlayersToStart
    };

    for (const auto& [id,player]: idToPlayer){
        if (!player->isInitialized)
        continue;
        connectionService.sendTcpMessageTo(*player->connection,stateMessage);
    }
}

void updateMatchState(bool forceBroadcast) {
    int currentPlayers = getInitializedPlayerCount();
    auto now = std::chrono::steady_clock::now();

    if (matchState == MatchState::WaitingForPlayers) {
        if (currentPlayers >= minPlayersToStart) {
            matchState = MatchState::Countdown;
            countdownStartTime = now;
            lastBroadcastedSecondsLeft = countdownDurationMs / 1000;

            printf("[GameServer]: Minimum players reached (%d/%d). Starting %ds countdown for mode: %d.\n",
            currentPlayers, minPlayersToStart, lastBroadcastedSecondsLeft, static_cast<int>(currentGameType));
            broadcastMatchState(lastBroadcastedSecondsLeft, currentPlayers);
        } else if (forceBroadcast) {
            broadcastMatchState(0, currentPlayers);
        }
        return;
    }

    if (matchState == MatchState::Countdown) {
        if (currentPlayers < minPlayersToStart) {
            matchState = MatchState::WaitingForPlayers;
            lastBroadcastedSecondsLeft = -1;

            printf("[GameServer] Player left during countdown (%d/%d). Waiting For Players.\n",
            currentPlayers, minPlayersToStart);
            broadcastMatchState(0, currentPlayers);
            return;
        }

        auto elapsedMs = std::chrono::duration_cast<std::chrono::milliseconds>(now - countdownStartTime).count();
        if (elapsedMs >= countdownDurationMs) {
            matchState = MatchState::InProgress;
            lastBroadcastedSecondsLeft = 0;

            for (auto& [id, player] : idToPlayer) {
                player->points = 0;
            }

            printf("[GameServer] Match STARTED! (gameMode: %d, players: %d)\n",
            static_cast<int>(currentGameType), currentPlayers);

            outgoingMasterServerMessages::MatchStarted matchStartedMsg{};
            connectionService.sendTcpMessageTo(*masterServerConnection, matchStartedMsg);

            broadcastMatchState(0, currentPlayers);
            startMatchRules();
        } else {
            int remainingMs = countdownDurationMs - static_cast<int>(elapsedMs);
            int secondsLeft = (remainingMs + 999) / 1000;

            if (secondsLeft != lastBroadcastedSecondsLeft || forceBroadcast) {
                lastBroadcastedSecondsLeft = secondsLeft;
                printf("[GameServer] Match starting in %ds...\n", secondsLeft);
                broadcastMatchState(secondsLeft, currentPlayers);
            }
        }
        return;
    }

    if (forceBroadcast) {
        broadcastMatchState(0, currentPlayers);
    }
}

int getMatchTimeMs() {
    return (int)std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - matchStartTime).count();
}

void sendPlayerTeams() {
    if (!getGameModeConfig(currentGameType).isTeamMode)
        return;

    outgoingMessages::PlayerTeams teamsMessage;
    for (const auto& [id, player] : idToPlayer) {
        if (player->team >= 0)
            teamsMessage.addRecord(outgoingMessages::PlayerTeamRecord { .id = id, .team = player->team });
    }
    connectionService.sendTcpMessageToAll(teamsMessage);
}

void sendMatchProgress() {
    const GameModeConfig& config = getGameModeConfig(currentGameType);
    int matchTimeMs = getMatchTimeMs();

    outgoingMessages::MatchProgress progressMessage {
        .secondsLeft = config.timeLimitMs > 0 ? std::max(0, (config.timeLimitMs - matchTimeMs + 999) / 1000) : -1,
        .killLimit = config.killLimit,
        .team0Kills = getTeamKills(idToPlayer, 0),
        .team1Kills = getTeamKills(idToPlayer, 1),
        .zoneRadius = config.hasShrinkingZone ? getZoneRadius(matchTimeMs) : -1
    };
    connectionService.sendTcpMessageToAll(progressMessage);
}

void startMatchRules() {
    const GameModeConfig& config = getGameModeConfig(currentGameType);
    if (!config.hasMatchRules)
        return;

    matchStartTime = std::chrono::steady_clock::now();
    lastZoneDamageTime = matchStartTime;

    if (config.isTeamMode)
        assignTeams(idToPlayer);

    for (auto& [id, player] : idToPlayer) {
        if (!player->isInitialized)
            continue;
        player->isParticipant = true;
        placeAtSpawnPoint(*player, idToPlayer);
    }

    sendPlayerTeams();
    sendMatchProgress();
}

// Joined after an elimination match started: receives the game state, but doesn't play
void addSpectator(Player& player, const incomingPlayerMessages::InitMessage& message) {
    player.Initialize(message.udpPort, message.name, message.type);
    player.isAlive = false;
    player.health = 0;

    outgoingMessages::InitRemotePlayers playersMessage;
    for (const auto& [id, other] : idToPlayer) {
        if (!other->isAlive)
            continue;

        playersMessage.addRecord(outgoingMessages::InitRemotePlayerRecord {
            .id = other->id,
            .name = other->name,
            .type = other->type,
            .positionX = other->positionX,
            .positionY = other->positionY,
            .rotation = other->rotation,
            .health = other->health
        });
    }
    connectionService.sendTcpMessageTo(*player.connection, playersMessage);

    outgoingMessages::LocalPlayerDied spectateMessage { .respawnSeconds = -1 };
    connectionService.sendTcpMessageTo(*player.connection, spectateMessage);

    sendPlayerTeams();
    if (matchState == MatchState::Finished)
        connectionService.sendTcpMessageTo(*player.connection, matchResults);
}

// killerId: -1 when the player was killed by the zone
void onPlayerKilled(Player& player, int killerId) {
    const GameModeConfig& config = getGameModeConfig(currentGameType);

    player.isAlive = false;
    player.health = 0;

    // The killer could have left the game while the bullet was still flying
    auto killerEntry = idToPlayer.find(killerId);
    Player* killer = killerEntry != idToPlayer.end() ? killerEntry->second : nullptr;

    addXp(killerId, 50);

    if (!config.hasMatchRules) {
        if (killer != nullptr)
            killer->points += 100;
        player.points = 0;
        return;
    }

    if (killer != nullptr) {
        killer->kills++;
        killer->points = killer->kills;
    }

    player.deaths++;
    player.deathTime = std::chrono::steady_clock::now();

    outgoingMessages::LocalPlayerDied diedMessage { .respawnSeconds = config.canRespawn ? respawnDelayMs / 1000 : -1 };
    connectionService.sendTcpMessageTo(*player.connection, diedMessage);
}

void sendPlayerProgress(Player& player) {
    outgoingMessages::PlayerProgress progressMessage {
        .level = player.level,
        .xp = player.xp,
        .xpToNextLevel = player.level * 100,
        .upgradePoints = player.upgradePoints,
        .damage = player.damage,
        .maxHealth = player.maxHealth,
        .shootingCooldown = player.shootingCooldown
    };
    connectionService.sendTcpMessageTo(*player.connection, progressMessage);
}

void addXp(int playerId, int amount) {
    auto entry = idToPlayer.find(playerId);
    if (entry == idToPlayer.end())
        return;

    Player& player = *entry->second;
    player.xp += amount;

    while (player.xp >= player.level * 100) {
        player.xp -= player.level * 100;
        player.level++;
        player.upgradePoints++;
        printf("[GameServer] Player %d reached level %d\n", player.id, player.level);
    }

    sendPlayerProgress(player);
}

void handleMsgUpgrade(Player& player, const incomingPlayerMessages::UpgradeMessage& message) {
    if (player.upgradePoints <= 0 || message.stat < 0 || message.stat > 2)
        return;

    player.upgradePoints--;

    if (message.stat == 0) {
        player.damageUpgrades++;
        player.damage += 5;
    }
    else if (message.stat == 1) {
        player.healthUpgrades++;
        player.maxHealth += 20;

        if (player.isAlive) {
            player.health += 20;

            outgoingMessages::PlayerHit healthMessage {
                .playerId = player.id,
                .bulletId = -1,
                .health = player.health,
                .isAlive = player.isAlive
            };
            connectionService.sendTcpMessageToAll(healthMessage);
        }
    }
    else {
        player.fireRateUpgrades++;
        player.shootingCooldown = std::max(100, player.shootingCooldown - 50);
    }

    printf("[GameServer] Player %d upgraded stat %d\n", player.id, message.stat);
    sendPlayerProgress(player);
}

void respawnPlayers() {
    auto now = std::chrono::steady_clock::now();

    for (auto& [id, player] : idToPlayer) {
        if (!player->isParticipant || player->isAlive || now - player->deathTime < std::chrono::milliseconds(respawnDelayMs))
            continue;

        placeAtSpawnPoint(*player, idToPlayer);
        player->health = player->maxHealth;
        player->inputMoveX = 0;
        player->inputMoveY = 0;
        player->isShooting = false;
        player->isAlive = true;

        outgoingMessages::InitLocalPlayer initMessage { .positionX = player->positionX, .positionY = player->positionY };
        connectionService.sendTcpMessageTo(*player->connection, initMessage);

        outgoingMessages::AddRemotePlayer addPlayerMessage {
            .id = player->id,
            .name = player->name,
            .type = player->type,
            .positionX = player->positionX,
            .positionY = player->positionY,
            .rotation = player->rotation,
            .health = player->health
        };
        connectionService.sendTcpMessageToAll(addPlayerMessage);
    }
}

void applyZoneDamage() {
    auto now = std::chrono::steady_clock::now();
    if (now - lastZoneDamageTime < std::chrono::seconds(1))
        return;
    lastZoneDamageTime = now;

    int zoneRadius = getZoneRadius(getMatchTimeMs());

    for (auto& [id, player] : idToPlayer) {
        if (!player->isAlive || !isOutsideZone(*player, zoneRadius))
            continue;

        player->health -= std::max(1, (player->maxHealth * zoneDamagePercent + 99) / 100);
        if (player->health <= 0)
            onPlayerKilled(*player, -1);

        outgoingMessages::PlayerHit hitMessage {
            .playerId = player->id,
            .bulletId = -1,
            .health = player->health,
            .isAlive = player->isAlive
        };
        connectionService.sendTcpMessageToAll(hitMessage);
    }
}

void finishMatch(const MatchOutcome& outcome) {
    matchState = MatchState::Finished;
    idToBullet.clear();

    for (const auto& [id, player] : idToPlayer) {
        if (!player->isParticipant)
            continue;

        bool isWinner = id == outcome.winnerId || (outcome.winnerTeam >= 0 && player->team == outcome.winnerTeam);
        matchResults.addRecord(outgoingMessages::MatchResultRecord {
            .id = id,
            .name = player->name,
            .team = player->team,
            .kills = player->kills,
            .deaths = player->deaths,
            .isWinner = isWinner
        });
    }

    printf("[GameServer] Match FINISHED! (gameMode: %d, winner id: %d, winner team: %d)\n",
        static_cast<int>(currentGameType), outcome.winnerId, outcome.winnerTeam);

    sendMatchProgress();
    connectionService.sendTcpMessageToAll(matchResults);
}

void updateMatchRules() {
    const GameModeConfig& config = getGameModeConfig(currentGameType);
    if (!config.hasMatchRules || matchState != MatchState::InProgress)
        return;

    if (config.hasShrinkingZone)
        applyZoneDamage();

    MatchOutcome outcome = getMatchOutcome(config, idToPlayer, getMatchTimeMs());
    if (outcome.isFinished) {
        finishMatch(outcome);
        return;
    }

    if (config.canRespawn)
        respawnPlayers();

    if (tickCount == 0)
        sendMatchProgress();
}

void tickUpdate(int deltaTime){
    updateMatchState();
    // Clients disconnect without regular messages, so a finished match still sends its (frozen) state
    if (matchState != MatchState::Finished)
        playersUpdate(deltaTime);
    sendUpdateToPlayers();
    if(tickCount % ticksPerSecond == 0){
        updatePlayersScore();
        tickCount = 0;
    }
    bulletsUpdate(deltaTime);
    updateMatchRules();
}

// handles SIGINT
void ctrl_c(int);

int main(int argc, char **argv) {
    if (argc != 3) 
        error(1, 0, "Usage: %s <tcp-port> <gamemode>", argv[0]);

    int masterServerFd = atoi(argv[1]);
    currentGameType = (GameType)atoi(argv[2]);
    printf("[GameServer] Started with port=%d, gameMode=%d\n", masterServerFd, (int)currentGameType);

    srand(time(0));

    // set up ctrl+c handler for a graceful exit
    signal(SIGINT, ctrl_c);
    // prevent dead sockets from throwing pipe errors on write
    signal(SIGPIPE, SIG_IGN);

    connectionService = ConnectionService(
        RANDOM_PORT, 
        onNewConnection, 
        onNewPlayerMessage,
        onPlayerDisconnected,

        true, 
        onNewUdpMessage
    );

    masterServerConnection = &connectionService.createConnection(masterServerFd, onNewMasterServerMessage, onMasterServerDisconnected, sockaddr_in{}, true);
    std::string message = std::to_string(connectionService.getTcpPort());

    outgoingMasterServerMessages::GameServerInfo serverInfoMessage { 
        .tcpPort = connectionService.getTcpPort() 
    };  
    printf("[GameServer] Sending message to master server: %s\n", message.c_str());
    connectionService.sendTcpMessageTo(*masterServerConnection, serverInfoMessage);

    int cooldown = 1000 / ticksPerSecond;

    using namespace std::chrono;

    auto lastTickTime = steady_clock::now();
    lastActivePlayerTime = lastTickTime;

    while (true) {
        auto now = steady_clock::now();
        auto deltaTime = duration_cast<milliseconds>(now - lastTickTime).count();

        if(idToPlayer.empty()){
            auto durationSinceLastActivePlayer = duration_cast<milliseconds>(now - lastActivePlayerTime).count();

            if(durationSinceLastActivePlayer >= noActivePlayerTimeout){
                printf("[GameServer] No active players for %d ms. Shutting down.\n", noActivePlayerTimeout);
                ctrl_c(0);
            }
        } else {
            lastActivePlayerTime = now;
        }

        if(deltaTime >= cooldown){
            if (deltaTime > 100) deltaTime = 100;
            auto t0 = steady_clock::now();
            tickUpdate(deltaTime);

            tickCount++;
            lastTickTime = steady_clock::now();
            continue;
        }

        int timeLeftToNextTick = cooldown - (int)deltaTime;
        if (timeLeftToNextTick < 1) timeLeftToNextTick = 1;
        if (timeLeftToNextTick > cooldown) timeLeftToNextTick = cooldown;

        connectionService.listenForEvents(timeLeftToNextTick);
    }
}

void ctrl_c(int) {
    connectionService.closeAllConnections();

    printf("[GameServer] Closing server\n");
    exit(0);
}
