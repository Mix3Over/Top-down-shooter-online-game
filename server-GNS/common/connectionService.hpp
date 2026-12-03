#pragma once

#include <string>
#include <netdb.h>
#include <sys/epoll.h>
#include <unordered_map>
#include <vector>
#include <csignal>

#include <steam/steamnetworkingsockets.h>
#include <steam/isteamnetworkingutils.h>

#define RANDOM_PORT 0

// Same interface as server/common/connectionService.hpp, but players connect with
// GameNetworkingSockets (GNS) instead of TCP + UDP:
//   sendTcp...  -> reliable GNS message
//   sendUdp...  -> unreliable GNS message (same connection)
// Local socketpair connections (masterServer <-> gameServer) still use plain fds + epoll.

class Connection{
    public:
        int tcpFd;   // real fd for local connections, unique negative id for GNS connections
        std::string inputBuffer;
        void(*onNewMessage)(const Connection& connection, const std::string& message);
        
        sockaddr_in udpAddress;
        bool isUdpInitialized = false;

        HSteamNetConnection gnsConnection = k_HSteamNetConnection_Invalid;   // invalid for local fd connections

        Connection() = default;

        Connection(int tcpFd, void(*onNewMessage)(const Connection& connection, const std::string& message), sockaddr_in udpAddress);

        bool operator==(const Connection& other) const {
            return tcpFd == other.tcpFd;
        }
};

namespace std {
    template <>
    struct hash<Connection> {
        size_t operator()(const Connection& connection) const noexcept {
            return std::hash<int>{}(connection.tcpFd);
        }
    };
}

class ConnectionService {
    public:
        ConnectionService() = default;

        ConnectionService(  
            int tcpPort,
            void(*onNewConnection)(Connection& connection), 
            void(*onNewTcpMessage)(const Connection& connection, const std::string& message),
            void(*onPlayerDisconnected)(const Connection& connection),
            
            bool createUdpSocket, 
            void(*onNewUdpMessage)(char* messageBuffer)
        );

        void listenForEvents(int timeout);  
        
        void sendTcpMessageTo(const Connection& connection, const std::string& message);
        void sendTcpMessageToAllExcept(const Connection& connectionToSkip, const std::string& message);
        void sendTcpMessageToAll(const std::string& message);

        void sendUdpMessageTo(const Connection& connection, const std::string& message);
        void sendUdpMessageToAll(const std::string& message);
        int getUdpPort() const;
        int getTcpPort() const;

        void closeAllConnections();

        Connection& createNewConnection(int fd, void(*onNewMessage)(const Connection& connection, const std::string& message), sockaddr_in udpAddress);

    private:
        
        int port = -1;   // GNS (UDP) port, used for both getTcpPort() and getUdpPort()
        int epollDesc = -1;
        int nextGnsConnectionId = -2;
        std::unordered_map<int, Connection> fdToConnection;

        ISteamNetworkingSockets* gns = nullptr;
        HSteamListenSocket gnsListenSocket = k_HSteamListenSocket_Invalid;
        HSteamNetPollGroup gnsPollGroup = k_HSteamNetPollGroup_Invalid;
        std::unordered_map<HSteamNetConnection, int> gnsConnectionToFd;
        bool handledGnsEvent = false;

        void(*onNewConnection)(Connection& connection);
        void(*onNewTcpMessage)(const Connection& connection, const std::string& message);
        void(*onPlayerDisconnected)(const Connection& connection);
    
        void(*onNewUdpMessage)(char* messageBuffer);

        static ConnectionService* instance;   // GNS status callback is a plain C function

        // Ctrl+C: the program's SIGINT handler (ctrl_c) uses GNS, which must not be called from inside
        // a signal handler (GNS could be locked at that moment -> deadlock). So the signal is only noted
        // here and ctrl_c is called from listenForEvents instead.
        static volatile sig_atomic_t pendingSignal;
        static void (*userSignalHandler)(int);
        static void deferSignal(int signal);
        void runPendingSignalHandler();
        static void onGnsStatusChanged(SteamNetConnectionStatusChangedCallback_t* info);
        void handleGnsStatusChanged(SteamNetConnectionStatusChangedCallback_t* info);
        bool pollGns();
        void handleReceivedData(Connection& connection, const char* data, int size);

        int findFreeUdpPort();
        std::vector<int> getConnectionIds() const;
        void handleTcpMessage(int connectionFd);
        void closeConnection(int connectionFd);
        void handleDisconnect(const Connection& connection);
};
