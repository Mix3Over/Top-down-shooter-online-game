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

class Connection{
    public:
        int tcpFd;
        std::string inputBuffer;
        void(*onNewMessage)(const Connection& connection, const std::string& message);
        void(*onDisconnected)(const Connection& connection);

        sockaddr_in udpAddress;
        bool isUdpInitialized = false;

        HSteamNetConnection gnsConnection = k_HSteamNetConnection_Invalid;

        Connection() = default;

        Connection(
            int tcpFd,
            void(*onNewMessage)(const Connection& connection, const std::string& message),
            void(*onDisconnected)(const Connection& connection),
            sockaddr_in udpAddress
        );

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

        int getUdpPort() const;
        int getTcpPort() const;

        void closeAllConnections();

        Connection& createConnection(
            int fd, 
            void(*onNewMessage)(const Connection& connection, const std::string& message), 
            void(*onDisconnected)(const Connection& connection), 
            sockaddr_in udpAddress, 
            bool isAdditional);

        template <typename MessageType>
        void sendTcpMessageTo(const Connection& connection, MessageType& message){
            const std::string builtMessage = message.Build() + messageEndChar;
            sendTcpMessageTo(connection, builtMessage);
        }

        template <typename MessageType>
        void sendTcpMessageToAllExcept(const Connection& connectionToSkip, MessageType& message){
            const std::string builtMessage = message.Build() + messageEndChar;

            for(auto [fd, connection] : fdToConnection){
                if(connection == connectionToSkip){
                    continue;
                }

                sendTcpMessageTo(connection, builtMessage);
            }
        }

        template <typename MessageType>
        void sendTcpMessageToAll(MessageType& message){
            const std::string builtMessage = message.Build() + messageEndChar;

            for(auto [fd, connection] : fdToConnection)
                sendTcpMessageTo(connection, builtMessage);
        }

        template <typename MessageType>
        void sendUdpMessageTo(const Connection& connection, MessageType& message){
            const std::string builtMessage = message.Build() + messageEndChar;
            sendUdpMessageTo(connection, builtMessage);
        }

        template <typename MessageType>
        void sendUdpMessageToAll(MessageType& message){
            const std::string builtMessage = message.Build() + messageEndChar;

            for(auto [fd, connection] : fdToConnection)
                sendUdpMessageTo(connection, builtMessage);
        }

    private:
        static const char messageEndChar = '~';

        int port = -1;
        int epollDesc = -1;
        int nextGnsConnectionId = -2;
        std::unordered_map<int, Connection> fdToConnection;
        std::unordered_map<int, Connection> additionalFdToConnection;

        ISteamNetworkingSockets* gns = nullptr;
        HSteamListenSocket gnsListenSocket = k_HSteamListenSocket_Invalid;
        HSteamNetPollGroup gnsPollGroup = k_HSteamNetPollGroup_Invalid;
        std::unordered_map<HSteamNetConnection, int> gnsConnectionToFd;
        bool handledGnsEvent = false;

        void(*onNewConnection)(Connection& connection);
        void(*onNewTcpMessage)(const Connection& connection, const std::string& message);
        void(*onPlayerDisconnected)(const Connection& connection);
    
        void(*onNewUdpMessage)(char* messageBuffer);

        static ConnectionService* instance;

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

        void sendTcpMessageTo(const Connection& connection, const std::string& message);
        void sendUdpMessageTo(const Connection& connection, const std::string& message);
};
