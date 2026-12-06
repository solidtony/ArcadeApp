project(Games)

# Shared game helper library (used by multiple game plugins)
add_library(${PROJECT_NAME} SHARED
    Excluder.cpp
)

target_include_directories(${PROJECT_NAME} PRIVATE
    ${CMAKE_SOURCE_DIR}/inc
)

target_link_libraries(${PROJECT_NAME}
    PRIVATE
        App
)

install(TARGETS ${PROJECT_NAME}
    RUNTIME DESTINATION ${CMAKE_BINARY_DIR}/dist/bin
    LIBRARY DESTINATION ${CMAKE_BINARY_DIR}/dist/bin
    ARCHIVE DESTINATION ${CMAKE_BINARY_DIR}/dist/lib
    COMPONENT core
)

add_custom_target(arcade_games)

function(add_arcade_game_plugin GAME_NAME)
    set(options)
    set(oneValueArgs)
    set(multiValueArgs SOURCES LINK_LIBS RESOURCE_FILES RESOURCE_DIRS)
    cmake_parse_arguments(GAME "${options}" "${oneValueArgs}" "${multiValueArgs}" ${ARGN})

    add_library(${GAME_NAME} MODULE ${GAME_SOURCES})

    set_target_properties(${GAME_NAME} PROPERTIES
        PREFIX ""
        INSTALL_RPATH "$ORIGIN:$ORIGIN/.."
    )

    target_include_directories(${GAME_NAME} PRIVATE
        ${CMAKE_SOURCE_DIR}/inc
    )

    target_link_libraries(${GAME_NAME}
        PRIVATE
            App
            Games
            ${GAME_LINK_LIBS}
    )

    install(TARGETS ${GAME_NAME}
        LIBRARY DESTINATION ${CMAKE_BINARY_DIR}/dist/bin/games
        RUNTIME DESTINATION ${CMAKE_BINARY_DIR}/dist/bin/games
        COMPONENT ${GAME_NAME}
    )

    if(GAME_RESOURCE_FILES)
        install(FILES ${GAME_RESOURCE_FILES}
            DESTINATION ${CMAKE_BINARY_DIR}/dist/bin/res
            COMPONENT ${GAME_NAME}
        )
    endif()

    if(GAME_RESOURCE_DIRS)
        install(DIRECTORY ${GAME_RESOURCE_DIRS}
            DESTINATION ${CMAKE_BINARY_DIR}/dist/bin/res
            COMPONENT ${GAME_NAME}
        )
    endif()

    add_dependencies(arcade_games ${GAME_NAME})
endfunction()

if("pacman" IN_LIST ENABLED_GAMES)
    add_arcade_game_plugin(pacman
        SOURCES
            Actor.cpp
            Ghost.cpp
            GhostAI.cpp
            Pacman.cpp
            PacmanGame.cpp
            PacmanGameUtils.cpp
            PacmanLevel.cpp
            PacmanPlugin.cpp
            ${CMAKE_SOURCE_DIR}/src/Scenes/PacmanStartScene.cpp
        RESOURCE_FILES
            ${CMAKE_SOURCE_DIR}/res/Ghost_animations.txt
            ${CMAKE_SOURCE_DIR}/res/Pacman_animations.txt
            ${CMAKE_SOURCE_DIR}/res/Pacman_level.txt
            ${CMAKE_SOURCE_DIR}/res/pacman_level.bmp
            ${CMAKE_SOURCE_DIR}/res/PacmanSprites.bmp
            ${CMAKE_SOURCE_DIR}/res/PacmanSprites.txt
        RESOURCE_DIRS
            ${CMAKE_SOURCE_DIR}/res/audio
    )
endif()

if("breakout" IN_LIST ENABLED_GAMES)
    add_arcade_game_plugin(breakout
        SOURCES
            Ball.cpp
            Block.cpp
            BreakOut.cpp
            BreakoutGameLevel.cpp
            BreakoutPlugin.cpp
            LevelBoundary.cpp
            Paddle.cpp
        RESOURCE_FILES
            ${CMAKE_SOURCE_DIR}/res/BreakoutLevels.txt
    )
endif()

if("paclovers" IN_LIST ENABLED_GAMES)
    add_arcade_game_plugin(paclovers
        SOURCES
            Actor.cpp
            Ghost.cpp
            GhostAI.cpp
            Pacman.cpp
            PacmanGameUtils.cpp
            PacmanLevel.cpp
            PacLoversConfig.cpp
            PacLoversGame.cpp
            PacLoversPlugin.cpp
            ${CMAKE_SOURCE_DIR}/src/Scenes/PacLoversNetworkConfigScene.cpp
            ${CMAKE_SOURCE_DIR}/src/Scenes/PacLoversStartScene.cpp
        LINK_LIBS
            Network
        RESOURCE_FILES
            ${CMAKE_SOURCE_DIR}/res/Ghost_animations.txt
            ${CMAKE_SOURCE_DIR}/res/MsPacman_animations.txt
            ${CMAKE_SOURCE_DIR}/res/MsPacmanSprites.bmp
            ${CMAKE_SOURCE_DIR}/res/MsPacmanSprites.txt
            ${CMAKE_SOURCE_DIR}/res/Pacman_animations.txt
            ${CMAKE_SOURCE_DIR}/res/Pacman_level.txt
            ${CMAKE_SOURCE_DIR}/res/pacman_level.bmp
            ${CMAKE_SOURCE_DIR}/res/PacmanSprites.bmp
            ${CMAKE_SOURCE_DIR}/res/PacmanSprites.txt
        RESOURCE_DIRS
            ${CMAKE_SOURCE_DIR}/res/audio
    )
endif()
