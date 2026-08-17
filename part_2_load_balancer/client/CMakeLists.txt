add_executable(client
    main.cpp
)

# Ensure 'common' is linked properly
target_link_libraries(client PRIVATE common pthread)

# Include necessary directories for common
target_include_directories(client PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${PROJECT_SOURCE_DIR}/common  # Include the 'common' directory for header files
)

if(nlohmann_json_FOUND)
  target_link_libraries(client PRIVATE nlohmann_json::nlohmann_json)
endif()

target_include_directories(client PRIVATE ${PROJECT_SOURCE_DIR}/third_party)
