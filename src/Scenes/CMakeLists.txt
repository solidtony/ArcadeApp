project(Scenes)

add_library(${PROJECT_NAME} SHARED
    ArcadeScene.cpp
    ButtonOptionsScene.cpp
    GameScene.cpp
    HighScoreScene.cpp
    NotImplementedScene.cpp
    PauseMenuScene.cpp
)

target_include_directories(${PROJECT_NAME} PRIVATE
    ${CMAKE_SOURCE_DIR}/inc
)

install(TARGETS ${PROJECT_NAME}
    DESTINATION ${CMAKE_BINARY_DIR}/dist/bin
    COMPONENT core
)
