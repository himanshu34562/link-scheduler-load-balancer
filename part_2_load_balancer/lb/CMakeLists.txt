
add_executable(lb
    main.cpp
    proxy.cpp
    health_checker.cpp
    backend_manager.cpp
)

target_link_libraries(lb PRIVATE common pthread)

target_include_directories(lb PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/..
    ${PROJECT_SOURCE_DIR}/third_party
    ${PROJECT_SOURCE_DIR}/common  # Include the 'common' directory for header files

)

if(nlohmann_json_FOUND)
  target_link_libraries(lb PRIVATE nlohmann_json::nlohmann_json)
endif()
