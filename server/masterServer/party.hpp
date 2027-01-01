#pragma once

#include <vector>
#include "player.hpp"

class Party{
    public:
        int id = -1;    
        int leaderId = -1;
        bool inGame = false;
        std::vector<Player*> players;
};