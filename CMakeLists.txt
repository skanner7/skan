cmake_minimum_required(VERSION 3.12)
project(skan-core VERSION 1.0.0 LANGUAGES CXX)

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
option(ENABLE_TEST "Enable test" ON)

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
    network/*.cpp
) 

if(ENABLE_API_STATIC_LIB)
    add_library(${PROJECT_NAME} STATIC ${SKAN_SRC_LIST})
elseif(IOS)
    add_library(${PROJECT_NAME} STATIC ${SKAN_SRC_LIST})
else()
    add_library(${PROJECT_NAME} SHARED ${SKAN_SRC_LIST})
endif()

# 包含目录
target_include_directories(${PROJECT_NAME}
    PRIVATE
    "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>"
    PUBLIC
    "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>"
)

if(ENABLE_TEST)
    add_subdirectory(tests)
endif()

# 示例
if(ENABLE_PLAYER)
    add_subdirectory(player)
endif()