#include <string>
#include <netdb.h>

#include "player.hpp"

Player::Player(int id, Connection& connection): id(id), connection(&connection) {}

void Player::Initialize() {
    this->isInitialized = true;
}

void Player::ResetAccount() {
    accountId = -1;
    isLoggedIn = false;
    name.clear();
    sessionToken.clear();
}
