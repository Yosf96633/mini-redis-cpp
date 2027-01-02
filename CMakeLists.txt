cmake_minimum_required(VERSION 3.16)
project(mini_redis_cpp CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_executable(mini_redis
    src/main.cpp
    src/server.cpp
    src/client.cpp
)

target_compile_options(mini_redis PRIVATE -Wall -Wextra -Wpedantic)