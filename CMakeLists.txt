cmake_minimum_required(VERSION 4.4)
project(MiniRedisClient)

set(CMAKE_CXX_STANDARD 26)

option(LOGS "Enable logs" ON)

add_executable(MiniRedisClient main.cpp)

if(LOGS)
   target_compile_definitions(MiniRedisClient PRIVATE LOGS)
endif()