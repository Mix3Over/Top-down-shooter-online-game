cmake_minimum_required(VERSION 3.14)

project(SK2_Projekt LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

find_package(Protobuf REQUIRED)
find_package(OpenSSL REQUIRED)
find_package(GameNetworkingSockets CONFIG REQUIRED)
find_package(SQLite3 REQUIRED)

add_executable(masterServer
    masterServer/masterServer.cpp
    masterServer/player.cpp
    masterServer/dbService.cpp
    common/connectionService.cpp
    masterServer/gameServerData.cpp
    common/utils.cpp
)

add_executable(gameServer
    gameServer/gameServer.cpp
    gameServer/player.cpp
    common/connectionService.cpp
    common/utils.cpp
)

target_include_directories(masterServer PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_include_directories(gameServer PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})

target_link_libraries(masterServer PRIVATE GameNetworkingSockets::GameNetworkingSockets)
target_link_libraries(gameServer PRIVATE GameNetworkingSockets::GameNetworkingSockets)

target_link_libraries(masterServer PRIVATE SQLite::SQLite3)
