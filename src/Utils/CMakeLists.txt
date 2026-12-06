project(Utils)

add_library(${PROJECT_NAME} OBJECT
    FileCommandLoader.cpp
    HighScoreTable.cpp
    Utils.cpp
    Vec2D.cpp
)

target_include_directories(${PROJECT_NAME} PRIVATE
    ${CMAKE_SOURCE_DIR}/inc
)
