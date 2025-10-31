set(SOURCES
    # Common
    common/global.cpp
    common/logger.cpp
    common/playlist.cpp
    common/stats.cpp
    
    # Util
    util/memory_pool.cpp
    util/config.cpp
    
    # Thread
    thread/thread_pool.cpp
    thread/task_queue.cpp
    thread/dispatch_queue.cpp
    thread/waiter.cpp
    thread/cancellation.cpp
)

# 核心库
add_library(skan-core STATIC ${SOURCES})
target_link_libraries(skan-core
    Threads::Threads
)

# 主程序
add_executable(skan main.cpp)
target_link_libraries(skan skan-core)