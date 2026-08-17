add_executable(client
    main.cpp
    # script_runner.cpp   # uncomment if you have it
)

target_link_libraries(client PRIVATE common pthread)

target_include_directories(client PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
)

if(nlohmann_json_FOUND)
  target_link_libraries(client PRIVATE nlohmann_json::nlohmann_json)
endif()

target_include_directories(client PRIVATE ${PROJECT_SOURCE_DIR}/third_party)
