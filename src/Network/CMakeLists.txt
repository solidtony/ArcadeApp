project(Network)

add_library(${PROJECT_NAME} SHARED
    MulticastSocket.cpp
)

target_include_directories(${PROJECT_NAME} PRIVATE
    ${CMAKE_SOURCE_DIR}/inc
)

if(WIN32)
    target_link_libraries(${PROJECT_NAME}
        PRIVATE
            ws2_32
    )
endif()

install(TARGETS ${PROJECT_NAME}
    DESTINATION ${CMAKE_BINARY_DIR}/dist/bin
    COMPONENT core
)
