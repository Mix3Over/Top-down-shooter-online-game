#pragma once

#include "common/connectionService.hpp"
#include "common/GameType.hpp"
#include <vector>
class Player;
class GameServerData {
  public:
    int writeFd = -1;
    
    Connection* connection = nullptr;
    GameType gameType = GameType::FFA;

    int tcpPort = -1;
    bool isStarted = false;
    bool isMatchStarted = false;

    std::vector<Player*> waitingPlayers;

    GameServerData() = default;
    GameServerData(int writeFd, Connection& connection, GameType gameType);

    void OnServerStarted(int tcpPort);
};