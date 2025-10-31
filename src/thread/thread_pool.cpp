#include "thread_pool.hpp"
#include "../common/logger.hpp"
#include <algorithm>

namespace skan {

ThreadPool::Ptr ThreadPool::create(std::shared_ptr<Logger> logger, size_t thread_count) {
    if (!logger) {
        return nullptr;
    }
    
    if (thread_count == 0) {
        thread_count = std::thread::hardware_concurrency();
        if (thread_count == 0) {
            thread_count = 4; // 默认值
        }
    }
    
    // 使用custom deleter访问私有构造函数
    auto pool = std::shared_ptr<ThreadPool>(
        new ThreadPool(logger, thread_count),
        [](ThreadPool* p) { delete p; }
    );
    
    return pool;
}

ThreadPool::ThreadPool(std::shared_ptr<Logger> logger, size_t thread_count)
    : logger_(logger) {
    
    logger_->info("Creating thread pool with {} threads", thread_count);
    createWorkers(thread_count);
}

ThreadPool::~ThreadPool() {
    logger_->info("Destroying thread pool");
    stopWorkers();
    logger_->info("Thread pool destroyed");
}

void ThreadPool::createWorkers(size_t count) {
    workers_.reserve(count);
    
    for (size_t i = 0; i < count; ++i) {
        workers_.emplace_back(&ThreadPool::workerThread, this, i);
    }
    
    logger_->debug("Created {} worker threads", count);
}

void ThreadPool::workerThread(size_t thread_id) {
    logger_->trace("Worker thread {} started", thread_id);
    
    while (running_) {
        Task task;
        
        // 尝试获取任务
        if (task_queue_.pop(task, 100)) { // 100ms超时
            if (!running_) {
                break;
            }
            
            try {
                // 增加活跃线程计数
                active_threads_.fetch_add(1);
                
                // 执行任务
                task();
                
                // 减少活跃线程计数
                active_threads_.fetch_sub(1);
                
                // 通知等待的线程
                all_done_.notify_all();
                
            } catch (const std::exception& e) {
                logger_->error("Exception in worker thread {}: {}", thread_id, e.what());
                active_threads_.fetch_sub(1);
            } catch (...) {
                logger_->error("Unknown exception in worker thread {}", thread_id);
                active_threads_.fetch_sub(1);
            }
        }
    }
    
    logger_->trace("Worker thread {} stopped", thread_id);
}

void ThreadPool::stopWorkers() {
    if (!running_) {
        return;
    }
    
    logger_->debug("Stopping thread pool");
    
    // 设置停止标志
    running_ = false;
    
    // 停止任务队列
    task_queue_.stop();
    
    // 等待所有线程完成
    for (auto& worker : workers_) {
        if (worker.joinable()) {
            worker.join();
        }
    }
    
    workers_.clear();
    logger_->debug("All worker threads stopped");
}

void ThreadPool::setThreadCount(size_t count) {
    if (count == workers_.size()) {
        return;
    }
    
    logger_->info("Changing thread pool size from {} to {}", workers_.size(), count);
    
    // 停止当前线程
    stopWorkers();
    
    // 重新启动线程池
    running_ = true;
    task_queue_ = TaskQueue<Task>(); // 重置队列
    
    // 创建新线程
    createWorkers(count);
}

void ThreadPool::waitForAll() {
    std::unique_lock<std::mutex> lock(mutex_);
    
    all_done_.wait(lock, [this] {
        return task_queue_.empty() && active_threads_.load() == 0;
    });
}

} // namespace skan