#pragma once

#include "common/messages.hpp"

namespace outgoingMessages {

    enum class AccountErrorCode {
        None = 0,
        UnknownError = 1,
        UsernameTaken = 2,
        InvalidCredentials = 3,
        InvalidSessionToken = 4,
        AlreadyLoggedIn = 5,
        NotLoggedIn = 6,
        InvalidFormat = 7,
    };

    enum class Type {
        Heartbeat,
        PlayerInfo,
        PlayersCount,
        GameServerInfo,
        CreateAccountResponse,
        LoginResponse,
        LogoutResponse,
        ChangeNameResponse,
        DeleteAccountResponse,
    };

    struct GameServerInfo : OutgoingMessage<GameServerInfo> {
        static constexpr Type MessageType = Type::GameServerInfo;

        int tcpPort = 0;

        auto Fields() const { return std::tie(tcpPort); }
    };

    struct PlayerInit : OutgoingMessage<PlayerInit> {
        static constexpr Type MessageType = Type::PlayerInfo;

        int playerId = 0;

        auto Fields() const { return std::tie(playerId); }
    };

    struct PlayersCount : OutgoingMessage<PlayersCount> {
        static constexpr Type MessageType = Type::PlayersCount;

        int playersCount = 0;

        auto Fields() const { return std::tie(playersCount); }
    };

    struct Hearbeat : OutgoingMessage<Hearbeat> {
        static constexpr Type MessageType = Type::Heartbeat;

        auto Fields() const { return std::tie(); }
    };

    struct CreateAccountResponse : OutgoingMessage<CreateAccountResponse> {
        static constexpr Type MessageType = Type::CreateAccountResponse;

        int errorCode = 0;
        std::string sessionToken;
        std::string playerName;

        auto Fields() const { return std::tie(errorCode, sessionToken, playerName); }
    };

    struct LoginResponse : OutgoingMessage<LoginResponse> {
        static constexpr Type MessageType = Type::LoginResponse;

        int errorCode = 0;
        std::string sessionToken;
        std::string playerName;

        auto Fields() const { return std::tie(errorCode, sessionToken, playerName); }
    };

    struct LogoutResponse : OutgoingMessage<LogoutResponse> {
        static constexpr Type MessageType = Type::LogoutResponse;

        int errorCode = 0;

        auto Fields() const { return std::tie(errorCode); }
    };

    struct ChangeNameResponse : OutgoingMessage<ChangeNameResponse> {
        static constexpr Type MessageType = Type::ChangeNameResponse;

        int errorCode = 0;
        std::string newName;

        auto Fields() const { return std::tie(errorCode, newName); }
    };

    struct DeleteAccountResponse : OutgoingMessage<DeleteAccountResponse> {
        static constexpr Type MessageType = Type::DeleteAccountResponse;

        int errorCode = 0;

        auto Fields() const { return std::tie(errorCode); }
    };
}
