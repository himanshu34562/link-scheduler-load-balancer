add_library(common STATIC
    protocol.cpp
    net_io.cpp
    # utils.cpp
)

target_include_directories(common PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
