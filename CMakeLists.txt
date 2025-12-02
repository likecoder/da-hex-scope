cmake_minimum_required(VERSION 3.10)
project(HexScope)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_executable(hexscope main.cpp)

# 针对Windows平台设置控制台应用程序
if(WIN32)
    set_target_properties(hexscope PROPERTIES
        WIN32_EXECUTABLE FALSE
        LINK_FLAGS "/SUBSYSTEM:CONSOLE"
    )
endif()
