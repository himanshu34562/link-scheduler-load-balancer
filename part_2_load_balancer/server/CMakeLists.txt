add_executable(server
    main.cpp
    worker_unit.cpp
    # scheduler_core.hpp is header-only; do NOT add it here
)

# Link pthread in a minimal way (works on Linux)
target_link_libraries(server PRIVATE common pthread)

target_include_directories(server PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}    # for scheduler_core.hpp, worker_unit.hpp
    ${CMAKE_CURRENT_SOURCE_DIR}/..   
    ${PROJECT_SOURCE_DIR}/common  # Include the 'common' directory for header files
)

if(nlohmann_json_FOUND)
  target_link_libraries(server PRIVATE nlohmann_json::nlohmann_json)
endif()

target_include_directories(server PRIVATE ${PROJECT_SOURCE_DIR}/third_party)
