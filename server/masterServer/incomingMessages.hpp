#pragma once

#include "common/messages.hpp"

namespace incomingPlayerMessages {

    enum class Type {
        StartGame,
        CreateAccount,
        Login,
        LoginWithToken,
        Logout,
        ChangeName,
        DeleteAccount,
    };

    struct StartGameMessage : IncomingMessage<StartGameMessage> {
        int gameMode = 0;
        auto Fields() { return std::tie(gameMode); }
    };

    struct CreateAccountMessage : IncomingMessage<CreateAccountMessage> {
        std::string login;
        std::string password;
        auto Fields() { return std::tie(login, password); }
    };

    struct LoginMessage : IncomingMessage<LoginMessage> {
        std::string login;
        std::string password;
        auto Fields() { return std::tie(login, password); }
    };

    struct LoginWithTokenMessage : IncomingMessage<LoginWithTokenMessage> {
        std::string login;
        std::string sessionToken;
        auto Fields() { return std::tie(login, sessionToken); }
    };

    struct LogoutMessage : IncomingMessage<LogoutMessage> {
        std::string sessionToken;
        auto Fields() { return std::tie(sessionToken); }
    };

    struct ChangeNameMessage : IncomingMessage<ChangeNameMessage> {
        std::string newName;
        auto Fields() { return std::tie(newName); }
    };

    struct DeleteAccountMessage : IncomingMessage<DeleteAccountMessage> {
        std::string login;
        std::string sessionToken;
        std::string password;
        auto Fields() { return std::tie(login, sessionToken, password); }
    };
}

namespace incomingGameServerMessages {

    enum class Type {
        ServerStarted,
        MatchStarted,
    };

    struct GameServerStarted : IncomingMessage<GameServerStarted> {
        int tcpPort = 0;

        auto Fields() { return std::tie(tcpPort); }
    };

    struct MatchStarted : IncomingMessage<MatchStarted> {
        auto Fields() { return std::tie(); }
    };
}
