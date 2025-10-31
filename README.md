# Skan Media Player

Skan是一个基于C++11的现代媒体播放器，重构自mpv播放器，采用现代C++设计模式和内存安全的智能指针管理。

## 项目特性

- **C++11标准**: 使用现代C++特性，包括智能指针、RAII、移动语义等
- **线程安全**: 采用std::mutex、std::condition_variable等标准库同步原语
- **内存安全**: 使用std::shared_ptr和std::unique_ptr替代手动内存管理
- **模块化设计**: 清晰的模块分离，便于维护和扩展
- **跨平台支持**: 支持Windows、Linux、macOS等主流操作系统

## 项目结构

```
skan/
├── CMakeLists.txt          # 主构建配置
├── README.md              # 项目说明
└── src/                   # 源代码目录
    ├── CMakeLists.txt     # 源代码构建配置
    ├── main.cpp           # 主程序入口
    ├── common/            # 通用模块
    │   ├── global.hpp/.cpp    # 全局上下文管理
    │   ├── logger.hpp/.cpp    # 日志系统
    │   ├── playlist.hpp/.cpp  # 播放列表管理
    │   └── stats.hpp/.cpp     # 统计信息收集
    ├── thread/            # 线程模块
    │   ├── thread_pool.hpp/.cpp     # 线程池
    │   ├── dispatch_queue.hpp/.cpp  # 任务分发队列
    │   └── waiter.hpp/.cpp          # 等待器和取消机制
    └── util/              # 实用工具模块
        └── config.hpp/.cpp        # 配置系统
```

## 核心模块说明

### 1. Global (全局上下文)
- 采用单例模式管理全局资源
- 负责Logger、Config、Stats、ThreadPool等子系统的生命周期
- 使用智能指针确保资源的正确释放

### 2. Logger (日志系统)
- 线程安全的日志记录
- 支持多种日志级别 (Debug, Info, Warn, Error)
- 支持格式化输出和时间戳
- 可配置输出到控制台或文件

### 3. ThreadPool (线程池)
- 基于std::thread和std::future的现代线程池实现
- 支持任务提交和结果获取
- 自动工作线程管理和优雅关闭

### 4. DispatchQueue (分发队列)
- 替代mpv的mp_dispatch_queue
- 支持同步和异步任务执行
- 线程间安全的任务分发机制

### 5. Waiter (等待器)
- 基于std::condition_variable的等待机制
- 支持超时等待和中断
- 层次化的取消机制

### 6. Stats (统计系统)
- 性能统计信息收集
- 支持计时器、计数器等多种统计类型
- 线程安全的统计数据管理

### 7. Playlist (播放列表)
- 媒体文件播放列表管理
- 支持M3U、PLS等格式解析
- 智能指针管理播放列表条目

### 8. Config (配置系统)
- 键值对配置管理
- 支持多种数据类型 (String, Int, Double, Bool)
- 配置文件的加载和保存
- 配置变更回调机制

## 构建说明

### 前置要求
- CMake 3.15+
- C++11兼容的编译器 (GCC 4.8+, Clang 3.3+, MSVC 2015+)
- 线程库支持

### 构建步骤

**Windows (Visual Studio):**
```powershell
mkdir build
cd build
cmake ..
cmake --build . --config Release
```

**Linux/macOS:**
```bash
mkdir build
cd build
cmake ..
make -j$(nproc)
```

## 使用示例

```cpp
#include "common/global.hpp"
#include "common/logger.hpp"

int main() {
    try {
        // 初始化全局上下文
        auto global = skan::Global::instance();
        global->initialize();
        
        // 获取日志器
        auto logger = global->logger();
        logger->info("Skan player started");
        
        // 使用配置系统
        auto config = global->config();
        config->set("video.renderer", "gpu");
        
        // 创建播放列表
        auto playlist = skan::Playlist::create(logger);
        playlist->appendFile("video.mp4");
        
        // 清理资源
        global->shutdown();
        
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << std::endl;
        return 1;
    }
    
    return 0;
}
```

## 与mpv的主要差异

| 特性 | mpv | Skan |
|------|-----|------|
| 内存管理 | talloc | std::shared_ptr/unique_ptr |
| 线程同步 | 自定义原语 | std::mutex/condition_variable |
| 错误处理 | 返回码 | C++异常 |
| 资源管理 | 手动管理 | RAII自动管理 |
| 类型安全 | C风格 | C++强类型 |
| 模板支持 | 无 | 完整C++11模板支持 |

## 开发路线图

### 已完成
- [x] 基础设施模块 (Global, Logger, ThreadPool, etc.)
- [x] 配置系统
- [x] 统计系统
- [x] 播放列表管理
- [x] 线程安全的同步原语

### 计划中
- [ ] 流处理模块 (Stream)
- [ ] 解复用模块 (Demux)
- [ ] 解码模块 (Codec)
- [ ] 输出模块 (Video/Audio Output)
- [ ] 滤镜系统 (Filters)
- [ ] 用户界面 (GUI/Controls)

## 贡献指南

1. 遵循C++11标准和RAII原则
2. 使用智能指针管理资源
3. 保持线程安全
4. 添加适当的日志和错误处理
5. 编写单元测试

## 许可证

本项目采用与mpv相同的许可证 (GPL v2+)。

## 致谢

感谢mpv项目提供了优秀的媒体播放器架构设计。
