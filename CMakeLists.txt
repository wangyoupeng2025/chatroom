cmake_minimum_required(VERSION 4.0)
project(chatroom)

set(CMAKE_CXX_STANDARD 20)

add_executable(server
        project/server/main.cpp
)

add_executable(client
        project/client/main.cpp
)
