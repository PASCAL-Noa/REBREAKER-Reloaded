cmake_minimum_required(VERSION 3.28)
project(HelloEngine LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT TARGET RebreakerEngine::Engine)
    find_package(RebreakerEngine REQUIRED)
endif()

add_executable(HelloEngine main.cpp)
target_link_libraries(HelloEngine PRIVATE RebreakerEngine::Engine)
