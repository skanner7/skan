cmake_minimum_required(VERSION 3.12)
project(skan VERSION 1.0.0 LANGUAGES CXX)

# C++11 标准
set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# 编译选项
if(MSVC)
    add_compile_options(/W4)
else()
    add_compile_options(-Wall -Wextra -pedantic)
endif()

# 选项
option(ENABLE_EXAMPLES "Enable examples" ON)
option(ENABLE_GPU_RENDER "Enable GPU rendering" ON)

# 查找依赖
find_package(Threads REQUIRED)

# 跨平台设置
if(WIN32)
    add_definitions(-D_WIN32_WINNT=0x0601)
elseif(APPLE)
    find_library(COCOA_LIBRARY Cocoa)
elseif(UNIX)
    find_package(X11 REQUIRED)
endif()

# 包含目录
include_directories(
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)

# 源文件
add_subdirectory(src)

# 示例
if(ENABLE_EXAMPLES)
    add_subdirectory(examples)
endif()

# 安装
install(TARGETS skan-core
    RUNTIME DESTINATION bin
    LIBRARY DESTINATION lib
    ARCHIVE DESTINATION lib
)
