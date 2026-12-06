project(App)

add_library(${PROJECT_NAME} SHARED
    App.cpp
    Button.cpp
    GamePluginManager.cpp
    $<TARGET_OBJECTS:Audio>
    $<TARGET_OBJECTS:Graphics>
    $<TARGET_OBJECTS:Input>
    $<TARGET_OBJECTS:Scenes>
    $<TARGET_OBJECTS:Shapes>
    $<TARGET_OBJECTS:Utils>
)

target_include_directories(${PROJECT_NAME} PRIVATE
    ${CMAKE_SOURCE_DIR}/inc
)

target_link_libraries(${PROJECT_NAME}
    PRIVATE
        SDL2::SDL2
)

install(TARGETS ${PROJECT_NAME}
    RUNTIME DESTINATION ${CMAKE_BINARY_DIR}/dist/bin
    LIBRARY DESTINATION ${CMAKE_BINARY_DIR}/dist/bin
    ARCHIVE DESTINATION ${CMAKE_BINARY_DIR}/dist/lib
    COMPONENT core
)
