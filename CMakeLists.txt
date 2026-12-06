cmake_minimum_required(VERSION 3.20)

project(
    ArcadeApp
    VERSION 0.0.0
    LANGUAGES C CXX
)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_BUILD_WITH_INSTALL_RPATH ON)
set(CMAKE_INSTALL_RPATH "$ORIGIN")
set(CMAKE_WINDOWS_EXPORT_ALL_SYMBOLS ON)

if(WIN32)
    add_compile_definitions(
        WIN32_LEAN_AND_MEAN
        NOMINMAX
        SDL_MAIN_HANDLED
        _CRT_SECURE_NO_WARNINGS
    )
endif()

if(MSVC)
    add_compile_options(/utf-8 /EHsc)
endif()

if(UNIX AND NOT APPLE)
    add_link_options($<$<OR:$<STREQUAL:$<TARGET_PROPERTY:TYPE>,SHARED_LIBRARY>,$<STREQUAL:$<TARGET_PROPERTY:TYPE>,MODULE_LIBRARY>>:-Wl,--no-undefined>)
endif()

set(AVAILABLE_GAMES pacman breakout paclovers)
set(ARCADE_GAMES "ALL" CACHE STRING "Games to build/install: ALL or a semicolon/comma-separated list from: ${AVAILABLE_GAMES}")
option(ARCADE_FETCH_SDL2 "Download and build SDL2 automatically if not found locally" ON)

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

# Locate SDL2 (system, vcpkg, MSYS2, or SDL2_DIR); optionally fetch on Windows/fresh systems
find_package(SDL2 QUIET)
if(NOT SDL2_FOUND)
    if(ARCADE_FETCH_SDL2)
        message(STATUS "SDL2 not found locally; fetching SDL2 via FetchContent...")
        include(FetchContent)
        set(SDL_SHARED ON CACHE BOOL "" FORCE)
        set(SDL_STATIC OFF CACHE BOOL "" FORCE)
        set(SDL_TEST OFF CACHE BOOL "" FORCE)
        FetchContent_Declare(
            SDL2
            GIT_REPOSITORY https://github.com/libsdl-org/SDL.git
            GIT_TAG release-2.30.11
            GIT_SHALLOW TRUE
        )
        FetchContent_MakeAvailable(SDL2)
    else()
        find_package(SDL2 REQUIRED)
    endif()
endif()

if(NOT TARGET SDL2::SDL2)
    add_library(SDL2::SDL2 INTERFACE IMPORTED)
    target_include_directories(SDL2::SDL2 INTERFACE ${SDL2_INCLUDE_DIRS})
    target_link_libraries(SDL2::SDL2 INTERFACE ${SDL2_LIBRARIES})
endif()

if(WIN32 AND TARGET SDL2::SDL2)
    set(_sdl2_real_target SDL2::SDL2)
    get_target_property(_sdl2_aliased SDL2::SDL2 ALIASED_TARGET)
    if(_sdl2_aliased)
        set(_sdl2_real_target ${_sdl2_aliased})
    endif()
    get_target_property(_sdl2_type ${_sdl2_real_target} TYPE)
    if(_sdl2_type STREQUAL "SHARED_LIBRARY")
        install(FILES $<TARGET_FILE:${_sdl2_real_target}>
            DESTINATION ${CMAKE_BINARY_DIR}/dist/bin
            COMPONENT core
        )
    endif()
endif()

install(
    FILES
        res/ArcadeFont.bmp
        res/ArcadeFont.txt
    DESTINATION ${CMAKE_BINARY_DIR}/dist/bin/res
    COMPONENT core
)

add_subdirectory(src)
add_subdirectory(main)
