# 调低最低 CMake 版本，避免本机常见环境无法配置项目
cmake_minimum_required(VERSION 3.20)
project(chatroom)

set(CMAKE_CXX_STANDARD 20)

add_executable(server
        project/server/main.cpp
)

add_executable(client
        project/client/main.cpp
)
