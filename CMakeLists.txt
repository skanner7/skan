cmake_minimum_required(VERSION 3.12)
project(skan VERSION 1.0.0 LANGUAGES CXX)

# C++11 标准
set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(CMAKE_VERBOSE_MAKEFILE ON CACHE INTERNAL "" FORCE)

# 编译选项
if(MSVC)
    add_compile_options(/W4)
else()
    add_compile_options(-Wall -Wextra -pedantic)
endif()

# 选项
option(ENABLE_PLAYER "Enable player" ON)

# 查找依赖
find_package(Threads REQUIRED)

# 跨平台设置
if(WIN32)
    add_definitions(-D_WIN32_WINNT=0x0601)
elseif(APPLE)
    find_library(COCOA_LIBRARY Cocoa)
elseif(UNIX)
endif()

file(GLOB SKAN_SRC_LIST 
    util/*.cpp 
    thread/*.cpp 
) 

add_library(skan-core STATIC ${SKAN_SRC_LIST})

# 包含目录
target_include_directories(skan-core 
    PUBLIC
    "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>"
)

target_link_libraries(skan-core
    Threads::Threads
)

# 示例
if(ENABLE_PLAYER)
    add_subdirectory(player)
endif()