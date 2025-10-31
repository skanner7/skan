#!/bin/bash

# Skan Build Script
# 跨平台构建脚本

set -e

echo "=== Skan Media Player Build Script ==="

# 检测操作系统
OS="$(uname -s)"
case "${OS}" in
    Linux*)     PLATFORM=Linux;;
    Darwin*)    PLATFORM=Mac;;
    CYGWIN*)    PLATFORM=Cygwin;;
    MINGW*)     PLATFORM=MinGw;;
    *)          PLATFORM="UNKNOWN:${OS}"
esac

echo "Platform detected: ${PLATFORM}"

# 创建构建目录
BUILD_DIR="build"
if [ -d "$BUILD_DIR" ]; then
    echo "Cleaning existing build directory..."
    rm -rf "$BUILD_DIR"
fi

mkdir -p "$BUILD_DIR"
cd "$BUILD_DIR"

# 配置构建类型
BUILD_TYPE=${1:-Release}
echo "Build type: ${BUILD_TYPE}"

# 检测并配置CMake
if ! command -v cmake &> /dev/null; then
    echo "Error: CMake not found. Please install CMake 3.15 or later."
    exit 1
fi

CMAKE_VERSION=$(cmake --version | head -n1 | cut -d' ' -f3)
echo "CMake version: ${CMAKE_VERSION}"

# 配置项目
echo "Configuring project..."
cmake .. -DCMAKE_BUILD_TYPE=${BUILD_TYPE}

# 构建项目
echo "Building project..."
if [ "$PLATFORM" = "Linux" ] || [ "$PLATFORM" = "Mac" ]; then
    # Unix平台使用make
    CORES=$(nproc 2>/dev/null || sysctl -n hw.ncpu 2>/dev/null || echo 4)
    make -j${CORES}
elif [ "$PLATFORM" = "MinGw" ] || [ "$PLATFORM" = "Cygwin" ]; then
    # Windows平台使用cmake --build
    cmake --build . --config ${BUILD_TYPE} --parallel
else
    # 默认使用cmake --build
    cmake --build . --config ${BUILD_TYPE}
fi

echo "Build completed successfully!"

# 运行基础测试
echo "Running basic tests..."
if [ -f "./skan" ]; then
    echo "Testing skan executable..."
    ./skan --version 2>/dev/null || echo "Note: --version not yet implemented"
elif [ -f "./Release/skan.exe" ]; then
    echo "Testing skan.exe..."
    ./Release/skan.exe --version 2>/dev/null || echo "Note: --version not yet implemented"
elif [ -f "./Debug/skan.exe" ]; then
    echo "Testing skan.exe (Debug)..."
    ./Debug/skan.exe --version 2>/dev/null || echo "Note: --version not yet implemented"
else
    echo "Warning: skan executable not found"
fi

echo "=== Build script completed ==="