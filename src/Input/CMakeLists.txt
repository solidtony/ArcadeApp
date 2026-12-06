project(Input)

add_library(${PROJECT_NAME} OBJECT
    GameController.cpp
    InputController.cpp
)

target_include_directories(${PROJECT_NAME} PRIVATE
    ${CMAKE_SOURCE_DIR}/inc
)

target_link_libraries(${PROJECT_NAME}
    PRIVATE
        SDL2::SDL2
)
