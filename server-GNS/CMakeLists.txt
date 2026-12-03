cmake_minimum_required(VERSION 3.10)

project(SK2_Projekt LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# GameNetworkingSockets v1.4.1 (installed with `sudo cmake --install build` in server/GameNetworkingSockets).
# v1.4.1 does not look up its own dependencies, so find them first.
find_package(Protobuf REQUIRED)
find_package(OpenSSL REQUIRED)
find_package(GameNetworkingSockets CONFIG REQUIRED)

add_executable(masterServer
    masterServer/masterServer.cpp
    masterServer/player.cpp
    common/connectionService.cpp
    common/messageBuilder.cpp
    common/utils.cpp
)

add_executable(gameServer
    gameServer/gameServer.cpp
    gameServer/player.cpp
    common/connectionService.cpp
    common/messageBuilder.cpp
    common/utils.cpp
)

target_include_directories(masterServer PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_include_directories(gameServer PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})

target_link_libraries(masterServer PRIVATE GameNetworkingSockets::GameNetworkingSockets)
target_link_libraries(gameServer PRIVATE GameNetworkingSockets::GameNetworkingSockets)
