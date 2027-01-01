#include <cctype>
#include <chrono>
#include <cstdio>
#include <signal.h>

#include <string>
#include <string_view>
#include <vector>
#include <unordered_map>

#include "common/cryptoUtils.hpp"
#include "dbService.hpp"
#include "player.hpp"
#include "party.hpp"
#include "gameServerData.hpp"
#include "common/utils.hpp"
#include "common/connectionService.hpp"
#include "outgoingMessages.hpp"
#include "incomingMessages.hpp"

#include <fcntl.h>

ConnectionService connectionService;
dbService db;

int heartbeatInterval = 1000;
int nextPlayerID = 0;
int maxPartySize = 4;

std::unordered_map<int, Player*> idToPlayer;
std::unordered_map<int, Player*> accountIdToPlayer;
std::unordered_map<const Connection*, Player> connectionToPlayerMap;

std::unordered_map<int, GameServerData> fdToGameServer;
std::unordered_map<int, Party> idToParty;

void ctrl_c(int);

void handleMsgStartGame(Player& player, const incomingPlayerMessages::StartGameMessage& message);
void handleMsgCreateAccount(Player& player, const incomingPlayerMessages::CreateAccountMessage& message);
void handleMsgLogin(Player& player, const incomingPlayerMessages::LoginMessage& message);
void handleMsgLoginWithToken(Player& player, const incomingPlayerMessages::LoginWithTokenMessage& message);
void handleMsgLogout(Player& player, const incomingPlayerMessages::LogoutMessage& message);
void handleMsgChangeName(Player& player, const incomingPlayerMessages::ChangeNameMessage& message);
void handleMsgDeleteAccount(Player& player, const incomingPlayerMessages::DeleteAccountMessage& message);
void handleMsgCreateParty(Player& player, const incomingPlayerMessages::CreateParty& message);
void handleMsgJoinParty(Player& player, const incomingPlayerMessages::JoinParty& message);
void handleMsgLeaveParty(Player& player, const incomingPlayerMessages::LeaveParty& message, bool printError);

bool isValidAccountInput(std::string_view value) {
    if (value.size() < 5)
        return false;

    for (char c : value) {
        if (c == '!' || c == ';' || c == '~' || c == ',')
            return false;
    }

    return true;
}

void onGameServerDisconnected(const Connection& connection) {
   if (fdToGameServer.contains(connection.tcpFd)){
    const GameServerData& server = fdToGameServer[connection.tcpFd];
    printf("[MasterServer] Game server disconnected (fd: %d, mode: %d, port: %d)\n", connection.tcpFd, static_cast<int>(server.gameType),server.tcpPort);
    fdToGameServer.erase(connection.tcpFd);
   } else {
    printf("[MasterServer]: Unknown game server disconnected (fd: %d)\n", connection.tcpFd);
   }

}

void handleServerStartedMessage(const Connection& connection, const incomingGameServerMessages::GameServerStarted& message) {
    GameServerData& server = fdToGameServer[connection.tcpFd];
    server.OnServerStarted(message.tcpPort);

    printf("[MasterServer] Game server (fd: %d, mode: %d) started on port: %d\n", connection.tcpFd, static_cast<int>(server.gameType), message.tcpPort);

    for(auto* player : server.waitingPlayers){
        // ToDo: Send also IpAddress
        outgoingMessages::GameServerInfo serverInfoMessage { .tcpPort = message.tcpPort };
        printf("[MasterServer] Send game server info (port: %d) to player: %d\n",message.tcpPort, player->id);
        connectionService.sendTcpMessageTo(*player->connection, serverInfoMessage);
    }
    
    server.waitingPlayers.clear();
}

void handleMatchStartedMessage(const Connection& connection) {
    GameServerData& server = fdToGameServer[connection.tcpFd];
    server.isMatchStarted = true;
    printf("[MasterServer] Game server (fd: %d, mode: %d, port: %d) match started.\n",
    connection.tcpFd, static_cast<int>(server.gameType), server.tcpPort);
}

void sendPlayerCountMessageToAll(){
    outgoingMessages::PlayersCount serverInfoMessage { .playersCount = (int)idToPlayer.size() };
    connectionService.sendTcpMessageToAll(serverInfoMessage);
}

void onNewServerMessage(const Connection& connection, const std::string& message) {
    using namespace incomingGameServerMessages;

    printf("[MasterServer] Received message from game server: %s\n", message.c_str());

    Type messageType;
    std::vector<std::string_view> messageParts;

    splitMessage(message, messageParts, messageType);

    switch (messageType){
        case Type::ServerStarted: {
            GameServerStarted startedMessage;

            if(!startedMessage.TryParse(messageParts)){
                printf("[MasterServer] Failed to parse GameServerStarted: %s\n", message.c_str());
                return;
            }
            handleServerStartedMessage(connection, startedMessage);
            break;
        }
        case Type::MatchStarted: {
            MatchStarted matchStartedMessage;

            if(!matchStartedMessage.TryParse(messageParts)){
                printf("[MasterServer] Failed to parse MatchStarted: %s\n", message.c_str());
                return;
            }
            handleMatchStartedMessage(connection);
            break;
        }
        default:
            printf("[MasterServer] Unknown message type from game server: %d Message: %s\n", (int)messageType, message.c_str());
            break;
    }
}

void onNewConnection(Connection& connection) {
    connectionToPlayerMap[&connection] = Player(nextPlayerID++, connection);
    Player& newPlayer = connectionToPlayerMap[&connection];
    idToPlayer[newPlayer.id] = &newPlayer;

    outgoingMessages::PlayerInit playerInitMessage { .playerId = newPlayer.id };
    printf("[MasterServer] New player connected: %d, tcpFd: %d\n", newPlayer.id, newPlayer.connection->tcpFd);
    connectionService.sendTcpMessageTo(*newPlayer.connection, playerInitMessage);
    printf("[MasterServer] Init message sent to player: %d, tcpFd: %d\n", newPlayer.id, newPlayer.connection->tcpFd);

    sendPlayerCountMessageToAll();
}

void onNewPlayerMessage(const Connection& connection, const std::string& message) {
    using namespace incomingPlayerMessages;
    using outgoingMessages::AccountErrorCode;

    if(!connectionToPlayerMap.contains(&connection)) {
        printf("[MasterServer] Received message from unknown connection\nSource: %d\nMessage: %s\n", connection.tcpFd, message.c_str());
        return;
    }

    Player& player = connectionToPlayerMap[&connection];

    Type messageType;
    std::vector<std::string_view> messageParts;

    splitMessage(message, messageParts, messageType);

    switch (messageType){
        case Type::StartGame: {
            StartGameMessage startGameMessage;

            if(!startGameMessage.TryParse(messageParts)){
                printf("[MasterServer] Failed to parse StartGameMessage: %s\n", message.c_str());
                return;
            }
            handleMsgStartGame(player, startGameMessage);
            break;
        }
        case Type::CreateAccount: {
            CreateAccountMessage createAccountMessage;

            if(!createAccountMessage.TryParse(messageParts)){
                printf("[MasterServer] Failed to parse CreateAccountMessage: %s\n", message.c_str());
                outgoingMessages::CreateAccountResponse response {
                    .errorCode = static_cast<int>(AccountErrorCode::InvalidFormat),
                    .sessionToken = "",
                    .playerName = ""
                };
                connectionService.sendTcpMessageTo(*player.connection, response);
                return;
            }
            handleMsgCreateAccount(player, createAccountMessage);
            break;
        }
        case Type::Login: {
            LoginMessage loginMessage;

            if(!loginMessage.TryParse(messageParts)){
                printf("[MasterServer] Failed to parse LoginMessage: %s\n", message.c_str());
                outgoingMessages::LoginResponse response {
                    .errorCode = static_cast<int>(AccountErrorCode::InvalidFormat),
                    .sessionToken = "",
                    .playerName = ""
                };
                connectionService.sendTcpMessageTo(*player.connection, response);
                return;
            }
            handleMsgLogin(player, loginMessage);
            break;
        }
        case Type::LoginWithToken: {
            LoginWithTokenMessage loginWithTokenMessage;

            if(!loginWithTokenMessage.TryParse(messageParts)){
                printf("[MasterServer] Failed to parse LoginWithTokenMessage: %s\n", message.c_str());
                outgoingMessages::LoginResponse response {
                    .errorCode = static_cast<int>(AccountErrorCode::InvalidFormat),
                    .sessionToken = "",
                    .playerName = ""
                };
                connectionService.sendTcpMessageTo(*player.connection, response);
                return;
            }
            handleMsgLoginWithToken(player, loginWithTokenMessage);
            break;
        }
        case Type::Logout: {
            LogoutMessage logoutMessage;

            if(!logoutMessage.TryParse(messageParts)){
                printf("[MasterServer] Failed to parse LogoutMessage: %s\n", message.c_str());
                outgoingMessages::LogoutResponse response {
                    .errorCode = static_cast<int>(AccountErrorCode::InvalidFormat)
                };
                connectionService.sendTcpMessageTo(*player.connection, response);
                return;
            }
            handleMsgLogout(player, logoutMessage);
            break;
        }
        case Type::ChangeName: {
            ChangeNameMessage changeNameMessage;

            if(!changeNameMessage.TryParse(messageParts)){
                printf("[MasterServer] Failed to parse ChangeNameMessage: %s\n", message.c_str());
                outgoingMessages::ChangeNameResponse response {
                    .errorCode = static_cast<int>(AccountErrorCode::InvalidFormat),
                    .newName = ""
                };
                connectionService.sendTcpMessageTo(*player.connection, response);
                return;
            }
            handleMsgChangeName(player, changeNameMessage);
            break;
        }
        case Type::DeleteAccount: {
            DeleteAccountMessage deleteAccountMessage;

            if(!deleteAccountMessage.TryParse(messageParts)){
                printf("[MasterServer] Failed to parse DeleteAccountMessage: %s\n", message.c_str());
                outgoingMessages::DeleteAccountResponse response {
                    .errorCode = static_cast<int>(AccountErrorCode::InvalidFormat)
                };
                connectionService.sendTcpMessageTo(*player.connection, response);
                return;
            }
            handleMsgDeleteAccount(player, deleteAccountMessage);
            break;
        }
        case Type::CreateParty: {
            CreateParty createPartyMessage;

            if(!createPartyMessage.TryParse(messageParts)){
                printf("[MasterServer] Failed to parse createPartyMessage: %s\n", message.c_str());
                return;
            }
            handleMsgCreateParty(player, createPartyMessage);
            break;
        }
        case Type::JoinParty: {
            JoinParty joinPartyMessage;

            if(!joinPartyMessage.TryParse(messageParts)){
                printf("[MasterServer] Failed to parse joinPartyMessage: %s\n", message.c_str());
                return;
            }
            handleMsgJoinParty(player, joinPartyMessage);
            break;
        }
        case Type::LeaveParty: {
            LeaveParty leavePartyMessage;

            if(!leavePartyMessage.TryParse(messageParts)){
                printf("[MasterServer] Failed to parse leavePartyMessage: %s\n", message.c_str());
                return;
            }
            handleMsgLeaveParty(player, leavePartyMessage, true);
            break;
        }

        default:
            printf("[MasterServer] Unknown message type from player: %d Message: %s\n", (int)messageType, message.c_str());
            break;
    }
}

void onPlayerDisconnected(const Connection& connection) {
    if(!connectionToPlayerMap.contains(&connection)) {
        printf("[MasterServer] Unknown connection disconnected\n");
        return;
    }

    Player& player = connectionToPlayerMap[&connection];

    for (auto& [fd,server] : fdToGameServer)
    {
        std::erase(server.waitingPlayers, &player);
    }

    handleMsgLeaveParty(player, {}, false);

    if (player.isLoggedIn) {
        accountIdToPlayer.erase(player.accountId);
    }

    idToPlayer.erase(player.id);
    printf("[MasterServer] Client Id: %d, tcpFd: %d disconnected\n", player.id, player.connection->tcpFd);

    connectionToPlayerMap.erase(&connection);

    sendPlayerCountMessageToAll();
}

void sendHeartbeat() {
    outgoingMessages::Hearbeat heartbeatMessage{};
    connectionService.sendTcpMessageToAll(heartbeatMessage);
}

int main(int argc, char **argv) {
    if (argc != 2)
        error(1, 0, "Usage: %s <tcp-port>", argv[0]);

    int tcpPort = atoi(argv[1]);

    if (tcpPort > 65535 || tcpPort < 1024)
        error(1, 0, "Ports must be in range 1024-65535");

    if (!db.initialize())
        error(1, 0, "Failed to initialize database");

    srand(time(nullptr));

    // set up ctrl+c handler for a graceful exit
    signal(SIGINT, ctrl_c);
    // prevent dead sockets from throwing pipe errors on write
    signal(SIGPIPE, SIG_IGN);
    signal(SIGCHLD, SIG_IGN);

    connectionService = ConnectionService(
        tcpPort,
        onNewConnection,
        onNewPlayerMessage,
        onPlayerDisconnected,

        false,
        nullptr
    );

    auto lastHeartbeatTime = std::chrono::high_resolution_clock::now();

    while (true) {
        auto duration = std::chrono::high_resolution_clock::now() - lastHeartbeatTime;
        auto deltaTime = std::chrono::duration_cast<std::chrono::milliseconds>(duration).count();

        if(deltaTime >= heartbeatInterval){
            sendHeartbeat();
            lastHeartbeatTime = std::chrono::high_resolution_clock::now();
            continue;
        }

        connectionService.listenForEvents(heartbeatInterval - deltaTime);
    }
}

void ctrl_c(int) {
    connectionService.closeAllConnections();

    printf("[MasterServer] Closing server\n");
    exit(0);
}

int startGameServer(GameType gameType){
    int sv[2];
    if (socketpair(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0, sv) != 0) {
        perror("socketpair"); return -1;
    }

    fcntl(sv[0], F_SETFL, fcntl(sv[0], F_GETFL) | O_NONBLOCK);

    pid_t pid = fork();
    if (pid < 0) { perror("fork"); close(sv[0]); close(sv[1]); return -1; }

    if (pid == 0) {
        close(sv[0]);
        fcntl(sv[1], F_SETFD, fcntl(sv[1], F_GETFD) & ~FD_CLOEXEC);

        std::string fdstr = std::to_string(sv[1]);
        std::string gameModeStr = std::to_string(static_cast<int>(gameType));
        execl("./build/gameServer", "gameServer", fdstr.c_str(), gameModeStr.c_str(), (char*)nullptr);
        _exit(127);
    }

    close(sv[1]);

    Connection& serverConn = connectionService.createConnection(sv[0], onNewServerMessage, onGameServerDisconnected, sockaddr_in{}, true);
    fdToGameServer.emplace(sv[0], GameServerData(sv[0], serverConn, gameType));
    printf("[MasterServer] Started game server (gamemode: %d). FD: %d GameServerFD: %d\n",static_cast<int>(gameType), sv[0], sv[1]);
    return sv[0];
}

void handleMsgStartGame(Player& player, const incomingPlayerMessages::StartGameMessage& message) {
    if (!player.isLoggedIn) {
        printf("[MasterServer] Ignoring StartGame from unauthenticated player %d\n", player.id);
        return;
    }

    if (message.gameMode < 0 || message.gameMode > static_cast<int>(GameType::Team_LastManStanding)) {
        printf("[MasterServer] Invalid game mode %d from player %d\n", message.gameMode, player.id);
        return;
    }

    printf("[MasterServer] Handling start game message for player %d (account %d) Gamemode: %d\n", player.id, player.accountId, message.gameMode);
    
    GameType requestedType = static_cast<GameType>(message.gameMode);
    GameServerData* targetServer = nullptr;

    for (auto& [fd,server] : fdToGameServer){
        if (server.gameType == requestedType && !server.isMatchStarted){
            targetServer = &server;
            break;
        }
    }

    if (targetServer != nullptr){
        if (targetServer->isStarted){
            outgoingMessages::GameServerInfo gameServerInfoMessage {.tcpPort=targetServer->tcpPort};
            connectionService.sendTcpMessageTo(*player.connection,gameServerInfoMessage);

            return;
        }

        targetServer->waitingPlayers.push_back(&player);
        return;
    }
        
    int newServerFd = startGameServer(requestedType);
    if (newServerFd != -1)
    {
        fdToGameServer[newServerFd].waitingPlayers.push_back(&player);
    }
}

void handleMsgCreateAccount(Player& player, const incomingPlayerMessages::CreateAccountMessage& message) {
    using outgoingMessages::AccountErrorCode;

    auto sendResponse = [&](AccountErrorCode errorCode, const std::string& sessionToken = "", const std::string& playerName = "") {
        outgoingMessages::CreateAccountResponse response {
            .errorCode = static_cast<int>(errorCode),
            .sessionToken = sessionToken,
            .playerName = playerName
        };
        connectionService.sendTcpMessageTo(*player.connection, response);
    };

    if (player.isLoggedIn) {
        sendResponse(AccountErrorCode::AlreadyLoggedIn);
        return;
    }

    if (!isValidAccountInput(message.login) || !isValidAccountInput(message.password)) {
        sendResponse(AccountErrorCode::InvalidFormat);
        return;
    }

    AccountErrorCode createResult = db.createAccount(message.login, message.password);
    if (createResult != AccountErrorCode::None) {
        sendResponse(createResult);
        return;
    }

    std::string sessionToken;
    int accountId = -1;

    AccountErrorCode loginResult = db.login_password(message.login, message.password, sessionToken, accountId);
    
    if (loginResult != AccountErrorCode::None) {
        sendResponse(loginResult);
        return;
    }

    dbPlayerData playerData;
    if (!db.getPlayerData(accountId, playerData)) {
        playerData.name = message.login;
    }

    player.accountId = accountId;
    player.isLoggedIn = true;
    player.name = playerData.name;
    player.sessionToken = sessionToken;
    accountIdToPlayer[accountId] = &player;

    printf("[MasterServer] Created account & logged in player playerId: %d accountId: %d name: %s\n", player.id, accountId, player.name.c_str());
    sendResponse(AccountErrorCode::None, sessionToken, player.name);
}

void handleMsgLogin(Player& player, const incomingPlayerMessages::LoginMessage& message) {
    using outgoingMessages::AccountErrorCode;

    auto sendResponse = [&](AccountErrorCode errorCode, const std::string& sessionToken = "", const std::string& playerName = "") {
        outgoingMessages::LoginResponse response {
            .errorCode = static_cast<int>(errorCode),
            .sessionToken = sessionToken,
            .playerName = playerName
        };
        connectionService.sendTcpMessageTo(*player.connection, response);
    };

    if (player.isLoggedIn) {
        sendResponse(AccountErrorCode::AlreadyLoggedIn);
        return;
    }

    if (!isValidAccountInput(message.login) || !isValidAccountInput(message.password)) {
        sendResponse(AccountErrorCode::InvalidFormat);
        return;
    }

    std::string sessionToken;
    int accountId = -1;
    AccountErrorCode loginResult = db.login_password(message.login, message.password, sessionToken, accountId);
    if (loginResult != AccountErrorCode::None) {
        sendResponse(loginResult);
        return;
    }

    if (accountIdToPlayer.contains(accountId)) {
        db.logout(accountId, sessionToken);
        sendResponse(AccountErrorCode::AlreadyLoggedIn);
        return;
    }

    dbPlayerData playerData;
    if (!db.getPlayerData(accountId, playerData)) {
        db.logout(accountId, sessionToken);
        sendResponse(AccountErrorCode::UnknownError);
        return;
    }

    player.accountId = accountId;
    player.isLoggedIn = true;
    player.name = playerData.name;
    player.sessionToken = sessionToken;
    accountIdToPlayer[accountId] = &player;

    printf("[MasterServer] Logged in using login/password. playerId: %d accountId: %d name: %s\n", player.id, accountId, player.name.c_str());
    sendResponse(AccountErrorCode::None, sessionToken, player.name);
}

void handleMsgLoginWithToken(Player& player, const incomingPlayerMessages::LoginWithTokenMessage& message) {
    using outgoingMessages::AccountErrorCode;

    auto sendResponse = [&](AccountErrorCode errorCode, const std::string& sessionToken = "", const std::string& playerName = "") {
        outgoingMessages::LoginResponse response {
            .errorCode = static_cast<int>(errorCode),
            .sessionToken = sessionToken,
            .playerName = playerName
        };
        connectionService.sendTcpMessageTo(*player.connection, response);
    };

    if (player.isLoggedIn) {
        sendResponse(AccountErrorCode::AlreadyLoggedIn);
        return;
    }

    if (message.login.empty() || message.sessionToken.empty()) {
        sendResponse(AccountErrorCode::InvalidFormat);
        return;
    }

    int accountId = -1;
    AccountErrorCode loginResult = db.login_sessionToken(message.login, message.sessionToken, accountId);
    if (loginResult != AccountErrorCode::None) {
        sendResponse(loginResult);
        return;
    }

    if (accountIdToPlayer.contains(accountId)) {
        sendResponse(AccountErrorCode::AlreadyLoggedIn);
        return;
    }

    dbPlayerData playerData;
    if (!db.getPlayerData(accountId, playerData)) {
        sendResponse(AccountErrorCode::UnknownError);
        return;
    }

    player.accountId = accountId;
    player.isLoggedIn = true;
    player.name = playerData.name;
    player.sessionToken = message.sessionToken;
    accountIdToPlayer[accountId] = &player;

    printf("[MasterServer] Logged in player using token. playerId: %d accountId: %d name: %s\n", player.id, accountId, player.name.c_str());
    sendResponse(AccountErrorCode::None, message.sessionToken, player.name);
}

void handleMsgLogout(Player& player, const incomingPlayerMessages::LogoutMessage& message) {
    using outgoingMessages::AccountErrorCode;

    auto sendResponse = [&](AccountErrorCode errorCode) {
        outgoingMessages::LogoutResponse response {
            .errorCode = static_cast<int>(errorCode)
        };
        connectionService.sendTcpMessageTo(*player.connection, response);
    };

    if (!player.isLoggedIn) {
        sendResponse(AccountErrorCode::NotLoggedIn);
        return;
    }

    std::string_view token = message.sessionToken.empty() ? std::string_view(player.sessionToken) : std::string_view(message.sessionToken);
    AccountErrorCode logoutResult = db.logout(player.accountId, token);
    if (logoutResult != AccountErrorCode::None) {
        sendResponse(logoutResult);
        return;
    }

    printf("[MasterServer] Logged out playerId: %d accountId: %d\n", player.id, player.accountId);
    handleMsgLeaveParty(player, {}, false);
    accountIdToPlayer.erase(player.accountId);
    player.ResetAccount();

    sendResponse(AccountErrorCode::None);
}

void handleMsgChangeName(Player& player, const incomingPlayerMessages::ChangeNameMessage& message) {
    using outgoingMessages::AccountErrorCode;

    auto sendResponse = [&](AccountErrorCode errorCode, const std::string& newName = "") {
        outgoingMessages::ChangeNameResponse response {
            .errorCode = static_cast<int>(errorCode),
            .newName = newName
        };
        connectionService.sendTcpMessageTo(*player.connection, response);
    };

    if (!player.isLoggedIn) {
        sendResponse(AccountErrorCode::NotLoggedIn);
        return;
    }

    if (!isValidAccountInput(message.newName)) {
        sendResponse(AccountErrorCode::InvalidFormat);
        return;
    }

    dbPlayerData playerData;
    if (!db.getPlayerData(player.accountId, playerData)) {
        sendResponse(AccountErrorCode::UnknownError);
        return;
    }

    playerData.name = message.newName;
    if (!db.setPlayerData(player.accountId, playerData)) {
        sendResponse(AccountErrorCode::UnknownError);
        return;
    }

    player.name = message.newName;
    printf("[MasterServer] Changed name for playerId: %d accountId: %d to '%s'\n", player.id, player.accountId, player.name.c_str());
    sendResponse(AccountErrorCode::None, player.name);
}

void handleMsgDeleteAccount(Player& player, const incomingPlayerMessages::DeleteAccountMessage& message) {
    using outgoingMessages::AccountErrorCode;

    auto sendResponse = [&](AccountErrorCode errorCode) {
        outgoingMessages::DeleteAccountResponse response {
            .errorCode = static_cast<int>(errorCode)
        };
        connectionService.sendTcpMessageTo(*player.connection, response);
    };

    if (!player.isLoggedIn) {
        sendResponse(AccountErrorCode::NotLoggedIn);
        return;
    }

    AccountErrorCode deleteResult = db.deleteAccount(message.login, message.sessionToken, message.password);
    if (deleteResult != AccountErrorCode::None) {
        sendResponse(deleteResult);
        return;
    }

    printf("[MasterServer] Deleted account accountId: %d playerId: %d\n", player.accountId, player.id);
    handleMsgLeaveParty(player, {}, false);
    accountIdToPlayer.erase(player.accountId);
    player.ResetAccount();

    sendResponse(AccountErrorCode::None);
}

void handleMsgCreateParty(Player& player, const incomingPlayerMessages::CreateParty& message){
    if(player.partyId != -1){
        printf("[MasterServer] Create party failed: Player already in party\n");

        outgoingMessages::PartyInfo partyMessage {
            .errorCode = (int)outgoingMessages::PartyErrorCode::AlreadyInParty
        };
        connectionService.sendTcpMessageTo(*player.connection, partyMessage);
        return;
    }

    int partyCode = crypto::randomRange(10000, 99999);

    while(idToParty.contains(partyCode)){
        partyCode = crypto::randomRange(10000, 99999);
    }

    Party& party = idToParty[partyCode];

    player.partyId = partyCode;
    party.id = partyCode;
    party.leaderId = player.id;
    party.players.push_back(&player);

    outgoingMessages::PartyInfo partyMessage {
        .errorCode = (int)outgoingMessages::PartyErrorCode::None,
        .partyId = party.id,
        .leaderId = party.leaderId,
        .playerIds = std::to_string(player.id),
        .playerNames = player.name
    };

    connectionService.sendTcpMessageTo(*player.connection, partyMessage);
}

void handleMsgJoinParty(Player& player, const incomingPlayerMessages::JoinParty& message){
    if(player.partyId != -1){
        printf("[MasterServer] Join party failed: Player already in party\n");

        outgoingMessages::PartyInfo partyMessage {
            .errorCode = (int)outgoingMessages::PartyErrorCode::AlreadyInParty
        };
        connectionService.sendTcpMessageTo(*player.connection, partyMessage);
        return;
    }

    if(!idToParty.contains(message.joinCode)){
        printf("[MasterServer] Join party failed: Party not found: %d\n", message.joinCode);

        outgoingMessages::PartyInfo partyMessage {
            .errorCode = (int)outgoingMessages::PartyErrorCode::PartyNotFound
        };
        connectionService.sendTcpMessageTo(*player.connection, partyMessage);
        return;
    }

    Party& party = idToParty[message.joinCode];

    if(party.players.size() >= maxPartySize){
        printf("[MasterServer] Join party failed: Party full: %d\n", message.joinCode);

        outgoingMessages::PartyInfo partyMessage {
            .errorCode = (int)outgoingMessages::PartyErrorCode::PartyFull
        };
        connectionService.sendTcpMessageTo(*player.connection, partyMessage);
        return;
    }

    outgoingMessages::JoinParty joinMessage {
        .playerId = player.id,
        .playerName = player.name
    };

    for(auto partyPlayer : party.players){
        connectionService.sendTcpMessageTo(*partyPlayer->connection, joinMessage);
    }

    player.partyId = party.id;
    party.players.push_back(&player);

    std::string playerIds;
    std::string playerNames;

    for(auto partyPlayer : party.players){
        playerIds += std::to_string(partyPlayer->id) + ",";
        playerNames += partyPlayer->name + ",";
    }

    playerIds.pop_back();
    playerNames.pop_back();

    outgoingMessages::PartyInfo partyMessage {
        .errorCode = (int)outgoingMessages::PartyErrorCode::None,
        .partyId = party.id,
        .leaderId = party.leaderId,
        .playerIds = playerIds,
        .playerNames = playerNames
    };

    connectionService.sendTcpMessageTo(*player.connection, partyMessage);
}

void handleMsgLeaveParty(Player& player, const incomingPlayerMessages::LeaveParty& message, bool printError){
    if(player.partyId == -1){
        if(printError)
            printf("[MasterServer] Leave party failed: Player not in party\n");
        return;
    }

    if(!idToParty.contains(player.partyId)){
        player.partyId = -1;
        if(printError)
            printf("[MasterServer] Leave party failed: Party not found: %d\n", player.partyId);
        return;
    }

    Party& party = idToParty[player.partyId];
    player.partyId = -1;
    std::erase(party.players, &player);

    if(party.players.empty()){
        idToParty.erase(party.id);
        return;
    }

    if(party.leaderId == player.id){
        party.leaderId = party.players.front()->id;
    }

    outgoingMessages::LeaveParty leaveMessage {
        .playerId = player.id,
        .partyLeaderId = party.leaderId
    };

    for(auto partyPlayer : party.players){
        connectionService.sendTcpMessageTo(*partyPlayer->connection, leaveMessage);
    }
}