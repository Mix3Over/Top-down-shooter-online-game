#pragma once

#include "common/messages.hpp"

namespace incomingPlayerMessages {

    enum class Type {
        Init,
        Shoot,
        UDP_Update,
        Upgrade,
    };

    struct InitMessage : IncomingMessage<InitMessage> {
        int udpPort = 0;
        std::string name;
        int type = 0;

        auto Fields() { return std::tie(udpPort, name, type); }
    };

    struct ShootMessage : IncomingMessage<ShootMessage> {
        int positionX = 0;
        int positionY = 0;
        int rotation = 0;

        auto Fields() { return std::tie(positionX, positionY, rotation); }
    };

    struct UDP_UpdateMessage : IncomingMessage<UDP_UpdateMessage> {
        int playerId = 0;
        int moveX = 0;
        int moveY = 0;
        int rotation = 0;
        int isShooting =0;

        auto Fields() { return std::tie(playerId, moveX, moveY, rotation, isShooting); }
    };

    struct UpgradeMessage : IncomingMessage<UpgradeMessage> {
        int stat = 0;

        auto Fields() { return std::tie(stat); }
    };
}

namespace incomingMasterServerMessages {

    enum class Type {
        SetGameMode,
    };

    struct SetGameModeMessage : IncomingMessage<SetGameModeMessage> {
        int gameMode = 0;

        auto Fields() { return std::tie(gameMode); }
    };
}

