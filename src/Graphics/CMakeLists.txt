project(Graphics)

add_library(${PROJECT_NAME} OBJECT
    AnimatedSprite.cpp
    Animation.cpp
    AnimationPlayer.cpp
    BMPImage.cpp
    BitmapFont.cpp
    Color.cpp
    Screen.cpp
    ScreenBuffer.cpp
    SpriteSheet.cpp
)

target_include_directories(${PROJECT_NAME} PRIVATE
    ${CMAKE_SOURCE_DIR}/inc
)

target_link_libraries(${PROJECT_NAME}
    PRIVATE
        SDL2::SDL2
)
