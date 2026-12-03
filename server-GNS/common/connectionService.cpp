#include <sys/epoll.h>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <fcntl.h>

#include <chrono>
#include <iostream>
#include <cstring>
#include <thread>
#include <vector>

#include "connectionService.hpp"
#include "utils.hpp"

ConnectionService* ConnectionService::instance = nullptr;
volatile sig_atomic_t ConnectionService::pendingSignal = 0;
void (*ConnectionService::userSignalHandler)(int) = nullptr;

void ConnectionService::deferSignal(int signal) {
    pendingSignal = signal;
}

void ConnectionService::runPendingSignalHandler() {
    if (pendingSignal == 0 || userSignalHandler == nullptr)
        return;
    int signal = pendingSignal;
    pendingSignal = 0;
    userSignalHandler(signal);
}

Connection::Connection(
    int tcpFd,
    void(*onNewMessage)(const Connection& connection, const std::string& message),
    sockaddr_in udpAddress): tcpFd(tcpFd), onNewMessage(onNewMessage), udpAddress(udpAddress) {}

ConnectionService::ConnectionService(
    int tcpPort,
    void(*onNewConnection)(Connection& connection), 
    void(*onNewTcpMessage)(const Connection& connection, const std::string& message),
    void(*onPlayerDisconnected)(const Connection& connection),
    
    bool createUdpSocket,
    void(*onNewUdpMessage)(char* messageBuffer)
): onNewConnection(onNewConnection), onNewTcpMessage(onNewTcpMessage), onPlayerDisconnected(onPlayerDisconnected), onNewUdpMessage(onNewUdpMessage) 
{
    static bool gnsInitialized = false;
    if (!gnsInitialized) {
        SteamNetworkingErrMsg errMsg;
        if (!GameNetworkingSockets_Init(nullptr, errMsg))
            error(1, 0, "GameNetworkingSockets_Init failed: %s", errMsg);
        gnsInitialized = true;
    }
    gns = SteamNetworkingSockets();

    // Take over the program's SIGINT handler (ctrl_c) and run it from listenForEvents (see header)
    struct sigaction currentAction{};
    sigaction(SIGINT, nullptr, &currentAction);
    if (currentAction.sa_handler != SIG_DFL && currentAction.sa_handler != SIG_IGN && currentAction.sa_handler != deferSignal) {
        userSignalHandler = currentAction.sa_handler;
        signal(SIGINT, deferSignal);
    }

    // GNS can't listen on "port 0", so for RANDOM_PORT ask the OS for a free UDP port first
    port = (tcpPort == RANDOM_PORT) ? findFreeUdpPort() : tcpPort;

    SteamNetworkingIPAddr address;
    address.Clear();
    address.m_port = (uint16)port;

    SteamNetworkingConfigValue_t option;
    option.SetPtr(k_ESteamNetworkingConfig_Callback_ConnectionStatusChanged, (void*)onGnsStatusChanged);

    gnsListenSocket = gns->CreateListenSocketIP(address, 1, &option);
    if (gnsListenSocket == k_HSteamListenSocket_Invalid)
        error(1, 0, "GNS failed to listen on UDP port %d", port);

    gnsPollGroup = gns->CreatePollGroup();

    printf("GNS (UDP) port: %d\n", port);

    epollDesc = epoll_create1(0);
    std::cout << "Epoll created, desc: " << epollDesc << std::endl;
}

int ConnectionService::findFreeUdpPort() {
    int sockFd = socket(AF_INET, SOCK_DGRAM, 0);
    if (sockFd == -1) error(1, errno, "socket failed");

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port = 0;
    if (bind(sockFd, (sockaddr*)&addr, sizeof(addr)))
        error(1, errno, "bind failed");

    socklen_t addrLen = sizeof(addr);
    if (getsockname(sockFd, (sockaddr*)&addr, &addrLen))
        error(1, errno, "getsockname failed");

    close(sockFd);
    return ntohs(addr.sin_port);
}

void ConnectionService::listenForEvents(int timeout)
{
    instance = this;   // connectionService is copied after construction, so set it here

    auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeout > 0 ? timeout : 0);

    while (true) {
        runPendingSignalHandler();

        if (pollGns())
            return;

        // local fds (masterServer <-> gameServer); wait at most 1 ms so GNS is polled often
        epoll_event events[16];
        int count = epoll_wait(epollDesc, events, 16, timeout > 0 ? 1 : 0);
        for (int i = 0; i < count; i++)
            handleTcpMessage(events[i].data.fd);

        if (count > 0 || std::chrono::steady_clock::now() >= deadline)
            return;
    }
}

bool ConnectionService::pollGns() {
    handledGnsEvent = false;
    gns->RunCallbacks();   // may call handleGnsStatusChanged

    ISteamNetworkingMessage* messages[64];
    while (true) {
        int count = gns->ReceiveMessagesOnPollGroup(gnsPollGroup, messages, 64);
        if (count <= 0)
            break;

        for (int i = 0; i < count; i++) {
            ISteamNetworkingMessage* message = messages[i];
            auto it = gnsConnectionToFd.find(message->m_conn);
            bool reliable = (message->m_nFlags & k_nSteamNetworkingSend_Reliable) != 0;

            if (it != gnsConnectionToFd.end() && fdToConnection.contains(it->second)) {
                if (reliable) {
                    // Former TCP message
                    handleReceivedData(fdToConnection[it->second], (const char*)message->m_pData, message->m_cbSize);
                }
                else if (onNewUdpMessage != nullptr) {
                    // Former UDP message: give the handler a null-terminated buffer, like recvfrom did
                    char buffer[256];
                    int size = message->m_cbSize < 255 ? message->m_cbSize : 255;
                    memcpy(buffer, message->m_pData, size);
                    buffer[size] = '\0';
                    onNewUdpMessage(buffer);
                }
            }
            message->Release();
        }
        handledGnsEvent = true;
    }
    return handledGnsEvent;
}

// Reliable messages are handled exactly like TCP data: split on '~'
void ConnectionService::handleReceivedData(Connection& connection, const char* data, int size) {
    connection.inputBuffer += std::string(data, size);

    size_t pos = 0;
    while ((pos = connection.inputBuffer.find('~')) != std::string::npos) {
        std::string message = connection.inputBuffer.substr(0, pos);
        connection.inputBuffer.erase(0, pos + 1);

        if(connection.onNewMessage != nullptr){
            connection.onNewMessage(connection, message);
        }
    }
}

void ConnectionService::onGnsStatusChanged(SteamNetConnectionStatusChangedCallback_t* info) {
    if (instance != nullptr)
        instance->handleGnsStatusChanged(info);
}

void ConnectionService::handleGnsStatusChanged(SteamNetConnectionStatusChangedCallback_t* info) {
    handledGnsEvent = true;
    HSteamNetConnection gnsConnection = info->m_hConn;

    switch (info->m_info.m_eState) {
        case k_ESteamNetworkingConnectionState_Connecting:
            if (info->m_info.m_hListenSocket != gnsListenSocket)
                break;
            if (gns->AcceptConnection(gnsConnection) != k_EResultOK) {
                gns->CloseConnection(gnsConnection, 0, nullptr, false);
                break;
            }
            gns->SetConnectionPollGroup(gnsConnection, gnsPollGroup);
            break;

        case k_ESteamNetworkingConnectionState_Connected: {
            sockaddr_in clientAddr{};
            clientAddr.sin_family = AF_INET;
            clientAddr.sin_addr.s_addr = htonl(info->m_info.m_addrRemote.GetIPv4());
            clientAddr.sin_port = htons(info->m_info.m_addrRemote.m_port);

            int id = nextGnsConnectionId--;
            fdToConnection.try_emplace(id, id, onNewTcpMessage, clientAddr);
            fdToConnection[id].gnsConnection = gnsConnection;
            gnsConnectionToFd[gnsConnection] = id;

            printf("New connection from: %s (fd: %d)\n", info->m_info.m_szConnectionDescription, id);

            if(onNewConnection != nullptr)
                onNewConnection(fdToConnection[id]);
            break;
        }

        case k_ESteamNetworkingConnectionState_ClosedByPeer:
        case k_ESteamNetworkingConnectionState_ProblemDetectedLocally: {
            auto it = gnsConnectionToFd.find(gnsConnection);
            if (it != gnsConnectionToFd.end() && fdToConnection.contains(it->second))
                handleDisconnect(fdToConnection[it->second]);
            else
                gns->CloseConnection(gnsConnection, 0, nullptr, false);
            break;
        }

        default:
            break;
    }
}

void ConnectionService::handleTcpMessage(int connectionFd) {
    if(!fdToConnection.contains(connectionFd)){
        printf("[ConnectionService] Received message from unknown connection: %d\n", connectionFd);
        closeConnection(connectionFd);
        return;
    }

    Connection& connection = fdToConnection[connectionFd];

    char buffer[255];
    int count = read(connection.tcpFd, buffer, 255);

    if (count < 1) {
        if (count == -1 && (errno == EAGAIN || errno == EWOULDBLOCK)) {
            return;
        }

        handleDisconnect(connection);
        return;
    }

    connection.inputBuffer += std::string(buffer, count);

    size_t pos = 0;
    while ((pos = connection.inputBuffer.find('~')) != std::string::npos) {
        std::string message = connection.inputBuffer.substr(0, pos);
        connection.inputBuffer.erase(0, pos + 1);

        if(connection.onNewMessage != nullptr){
            connection.onNewMessage(connection, message);
        }
    }
}

void ConnectionService::closeConnection(int connectionFd){
    if (connectionFd < 0)
        return;   // GNS connection, not a real fd
    epoll_ctl(epollDesc, EPOLL_CTL_DEL, connectionFd, nullptr);
    shutdown(connectionFd, SHUT_RDWR);
    close(connectionFd);
}

void ConnectionService::handleDisconnect(const Connection& connection){
    Connection closedConnection = connection;

    // Call the handler while the Connection still exists (handlers use its address as a key)
    if(onPlayerDisconnected != nullptr){
        onPlayerDisconnected(connection);
    }

    fdToConnection.erase(closedConnection.tcpFd);

    if (closedConnection.gnsConnection != k_HSteamNetConnection_Invalid) {
        gnsConnectionToFd.erase(closedConnection.gnsConnection);
        gns->CloseConnection(closedConnection.gnsConnection, 0, nullptr, false);
    }
    else {
        closeConnection(closedConnection.tcpFd);
    }
}

int ConnectionService::getUdpPort() const {
    return port;
}

int ConnectionService::getTcpPort() const {
    return port;
}

void ConnectionService::closeAllConnections() {
    for (const auto& [fd, connection] : fdToConnection) {
        if (connection.gnsConnection != k_HSteamNetConnection_Invalid)
            gns->CloseConnection(connection.gnsConnection, 0, "Server shutting down", false);
        else
            closeConnection(fd);
    }
    fdToConnection.clear();
    gnsConnectionToFd.clear();

    gns->CloseListenSocket(gnsListenSocket);
    gns->DestroyPollGroup(gnsPollGroup);

    std::this_thread::sleep_for(std::chrono::milliseconds(100));   // let GNS send the close packets
    GameNetworkingSockets_Kill();
}

void ConnectionService::sendTcpMessageTo(const Connection& connection, const std::string& message){
    if (connection.gnsConnection != k_HSteamNetConnection_Invalid) {
        EResult result = gns->SendMessageToConnection(connection.gnsConnection, message.c_str(), message.size(), k_nSteamNetworkingSend_ReliableNoNagle, nullptr);
        if (result != k_EResultOK)
            printf("Write failed on %d\n", connection.tcpFd);
        return;
    }

    if (message.size() != send(connection.tcpFd, message.c_str(), message.size(), MSG_DONTWAIT))
    {
        printf("Write failed on %d\n", connection.tcpFd);
        handleDisconnect(connection);
    }
}

// A failed send can remove a connection from fdToConnection, so loop over a copy of the ids
std::vector<int> ConnectionService::getConnectionIds() const {
    std::vector<int> ids;
    for(const auto& [fd, connection] : fdToConnection)
        ids.push_back(fd);
    return ids;
}

void ConnectionService::sendTcpMessageToAllExcept(const Connection& connectionToSkip, const std::string& message){
    for(int fd : getConnectionIds()){
        auto it = fdToConnection.find(fd);
        if(it == fdToConnection.end() || it->second == connectionToSkip){
            continue;
        }
        sendTcpMessageTo(it->second, message);
    }
}

void ConnectionService::sendTcpMessageToAll(const std::string& message){
    for(int fd : getConnectionIds()){
        auto it = fdToConnection.find(fd);
        if(it != fdToConnection.end())
            sendTcpMessageTo(it->second, message);
    }
}

void ConnectionService::sendUdpMessageTo(const Connection& connection, const std::string& message){
    if(!connection.isUdpInitialized || connection.gnsConnection == k_HSteamNetConnection_Invalid){
        return;
    }

    EResult result = gns->SendMessageToConnection(connection.gnsConnection, message.c_str(), message.size(), k_nSteamNetworkingSend_UnreliableNoNagle, nullptr);
    if (result != k_EResultOK)
    {
        printf("Write failed on UDP socket\n");
    }
}
        
void ConnectionService::sendUdpMessageToAll(const std::string& message){
    for(auto [fd, connection] : fdToConnection)
        sendUdpMessageTo(connection, message);
}

Connection& ConnectionService::createNewConnection(int fd, void(*onNewMessage)(const Connection& connection, const std::string& message), sockaddr_in udpAddress){
    epoll_event ee{};
    ee.events = EPOLLIN;
    ee.data.fd = fd;
    epoll_ctl(epollDesc, EPOLL_CTL_ADD, fd, &ee);

    fdToConnection.try_emplace(fd, fd, onNewMessage, udpAddress);

    return fdToConnection[fd];
}
