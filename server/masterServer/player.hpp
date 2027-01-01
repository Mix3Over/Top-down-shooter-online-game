#pragma once
#include <string>
#include <netdb.h>

#include "common/connectionService.hpp"

class Player {
  public:
    int id = -1;
    int accountId = -1;
    int partyId = -1;

    std::string name;
    std::string sessionToken;

    bool isInitialized = false;
    bool isLoggedIn = false;

    Connection* connection = nullptr;

    Player() = default;

    Player(int id, Connection& connection);

    void Initialize();
    void ResetAccount();
};
