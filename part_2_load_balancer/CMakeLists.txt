# cmake_minimum_required(VERSION 3.12)
# project(LinkScheduling LANGUAGES CXX)

# set(CMAKE_CXX_STANDARD 17)
# set(CMAKE_CXX_STANDARD_REQUIRED ON)

# find_package(nlohmann_json QUIET)

# add_subdirectory(common)
# add_subdirectory(server)
# add_subdirectory(client)
# add_subdirectory(lb)

cmake_minimum_required(VERSION 3.10)

project(LinkScheduling)

# Set C++ standard to 17
set(CMAKE_CXX_STANDARD 17)

# Include directories
include_directories(common)

# Add subdirectories for client, server, lb
add_subdirectory(common) 
add_subdirectory(client)
add_subdirectory(server)
add_subdirectory(lb)

# Optional: add testing if needed
# add_subdirectory(test)
