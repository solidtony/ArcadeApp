cmake_minimum_required(VERSION 3.20)

project(
    ArcadeApp
    VERSION 0.0.0
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_BUILD_WITH_INSTALL_RPATH ON)
set(CMAKE_INSTALL_RPATH "$ORIGIN")
set(CMAKE_WINDOWS_EXPORT_ALL_SYMBOLS ON)

set(AVAILABLE_GAMES pacman breakout paclovers)
set(ARCADE_GAMES "ALL" CACHE STRING "Games to build/install: ALL or a semicolon/comma-separated list from: ${AVAILABLE_GAMES}")

if(ARCADE_GAMES STREQUAL "ALL" OR ARCADE_GAMES STREQUAL "all")
    set(ENABLED_GAMES ${AVAILABLE_GAMES})
else()
    string(REPLACE "," ";" _arcade_games_list "${ARCADE_GAMES}")
    set(ENABLED_GAMES "")
    foreach(_game IN LISTS _arcade_games_list)
        string(STRIP "${_game}" _game)
        string(TOLOWER "${_game}" _game)
        if(_game STREQUAL "")
            continue()
        endif()
        list(FIND AVAILABLE_GAMES "${_game}" _idx)
        if(_idx EQUAL -1)
            message(FATAL_ERROR "Unknown game '${_game}' in ARCADE_GAMES. Available games: ${AVAILABLE_GAMES}")
        endif()
        list(APPEND ENABLED_GAMES "${_game}")
    endforeach()
    list(REMOVE_DUPLICATES ENABLED_GAMES)
endif()

message(STATUS "Enabled arcade games: ${ENABLED_GAMES}")

find_package(SDL2 REQUIRED)

install(
    FILES
        res/ArcadeFont.bmp
        res/ArcadeFont.txt
    DESTINATION ${CMAKE_BINARY_DIR}/dist/bin/res
    COMPONENT core
)

add_subdirectory(main)
add_subdirectory(src)
