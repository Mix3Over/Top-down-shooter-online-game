#pragma once
#include <string>
#include <netdb.h>
#include <chrono>

#include "common/connectionService.hpp"

class Player {
  public:
    int id;

    std::string name;

    bool isInitialized = false;
    bool isAlive = false;

    int type = 0;
    int damage = 0;
    int bulletSpeed = 0;
    int health = 0;
    int points = 0;

    // Game mode state
    int team = -1; // -1: no team
    int maxHealth = 0;
    int kills = 0;
    int deaths = 0;
    bool isParticipant = false; // false: only watches the match
    std::chrono::steady_clock::time_point deathTime{};

    int positionX = 0;
    int positionY = 0;
    int rotation = 0;

    float movementSpeed = 0.0f;
    int shootingCooldown = 500;
    float bulletSize = 0.2f;
    std::chrono::steady_clock::time_point lastShootTime{};

    int level = 1;
    int xp = 0;
    int upgradePoints = 0;
    int damageUpgrades = 0;
    int healthUpgrades = 0;
    int fireRateUpgrades = 0;

    int inputMoveX = 0;
    int inputMoveY = 0;
    bool isShooting = false;

    Connection* connection;

    Player() = default;

    Player(int id, Connection& connection);

    void Initialize(int udpPort, std::string name, int type);

    bool IsAllyOf(int otherTeam) const { return team >= 0 && team == otherTeam; }
};