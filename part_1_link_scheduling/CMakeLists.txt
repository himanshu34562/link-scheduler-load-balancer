cmake_minimum_required(VERSION 3.12)
project(LinkScheduling LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(nlohmann_json QUIET)

add_subdirectory(common)
add_subdirectory(server)
add_subdirectory(client)