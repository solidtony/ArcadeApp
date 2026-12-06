project(Shapes)

add_library(${PROJECT_NAME} OBJECT
    AARectangle.cpp
    Circle.cpp
    Lines2D.cpp
    Shape.cpp
    Star.cpp
    Triangle.cpp
)

target_include_directories(${PROJECT_NAME} PRIVATE
    ${CMAKE_SOURCE_DIR}/inc
)
