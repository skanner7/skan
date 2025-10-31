#include "dispatch_queue.hpp"
#include "../common/logger.hpp"
#include <chrono>

namespace skan {

DispatchQueue::Ptr DispatchQueue::create(std::shared_ptr<Logger> logger) {
    if (!logger) {
        return nullptr;
    }
    
    return std::shared_ptr<DispatchQueue>(
        new DispatchQueue(logger),
        [](DispatchQueue* p) { delete p; }
    );
}

DispatchQueue::DispatchQueue(std::shared_ptr<Logger> logger)
    : logger_(logger) {
    logger_->debug("DispatchQueue created");
}

DispatchQueue::~DispatchQueue() {
    logger_->debug("Destroying DispatchQueue");
    
    running_ = false;
    interrupt();
    
    // 清空队列
    task_queue_.clear();
    
    logger_->debug("DispatchQueue destroyed");
}

void DispatchQueue::enqueue(Task task) {
    if (!running_) {
        logger_->warn("Cannot enqueue task: DispatchQueue is stopped");
        return;
    }
    
    task_queue_.push(std::move(task));
    notifyWakeup();
}

void DispatchQueue::enqueueAutofree(Task task) {
    // 包装任务，添加自动清理功能
    auto wrapped_task = [task = std::move(task)]() mutable {
        try {
            task();
        } catch (...) {
            // 自动处理异常，避免程序崩溃
        }
        // 任务完成后，task会自动析构，释放资源
    };
    
    enqueue(std::move(wrapped_task));
}

void DispatchQueue::enqueueNotify(Task task) {
    auto wrapped_task = [this, task = std::move(task)]() mutable {
        task();
        notifyWakeup(); // 执行完成后通知
    };
    
    enqueue(std::move(wrapped_task));
}

void DispatchQueue::cancelTask(const Task& task) {
    // 注意：std::function无法直接比较，这里提供接口但实现有限
    logger_->warn("Task cancellation is not fully supported with std::function");
    // 实际应用中可能需要使用任务ID系统
}

void DispatchQueue::run(Task task) {
    if (!running_) {
        logger_->warn("Cannot run task: DispatchQueue is stopped");
        return;
    }
    
    std::mutex done_mutex;
    std::condition_variable done_cv;
    bool completed = false;
    std::exception_ptr exception_ptr = nullptr;
    
    // 包装任务，添加完成通知
    auto wrapped_task = [&, task = std::move(task)]() mutable {
        try {
            task();
        } catch (...) {
            exception_ptr = std::current_exception();
        }
        
        std::lock_guard<std::mutex> lock(done_mutex);
        completed = true;
        done_cv.notify_one();
    };
    
    // 入队任务
    enqueue(std::move(wrapped_task));
    
    // 等待完成
    std::unique_lock<std::mutex> lock(done_mutex);
    done_cv.wait(lock, [&] { return completed; });
    
    // 重新抛出异常（如果有）
    if (exception_ptr) {
        std::rethrow_exception(exception_ptr);
    }
}

void DispatchQueue::process(double timeout_sec) {
    if (!running_) {
        return;
    }
    
    auto start_time = std::chrono::steady_clock::now();
    auto timeout_duration = std::chrono::duration<double>(timeout_sec);
    bool has_timeout = timeout_sec >= 0.0;
    
    interrupted_ = false;
    
    while (running_ && !interrupted_) {
        Task task;
        uint64_t wait_time_ms = 100; // 默认等待100ms
        
        // 计算剩余超时时间
        if (has_timeout) {
            auto elapsed = std::chrono::steady_clock::now() - start_time;
            auto remaining = timeout_duration - elapsed;
            
            if (remaining <= std::chrono::duration<double>(0)) {
                break; // 超时
            }
            
            wait_time_ms = std::min(wait_time_ms, 
                static_cast<uint64_t>(
                    std::chrono::duration_cast<std::chrono::milliseconds>(remaining).count()
                ));
        }
        
        // 尝试获取任务
        if (task_queue_.pop(task, wait_time_ms)) {
            executeTask(task);
        } else if (has_timeout) {
            // 检查是否超时
            auto elapsed = std::chrono::steady_clock::now() - start_time;
            if (elapsed >= timeout_duration) {
                break;
            }
        }
    }
}

void DispatchQueue::interrupt() {
    interrupted_ = true;
    task_queue_.stop();
    condition_.notify_all();
}

void DispatchQueue::adjustTimeout(int64_t until_ns) {
    timeout_until_.store(until_ns);
}

void DispatchQueue::lock() {
    sync_mutex_.lock();
    
    if (lock_callback_) {
        try {
            lock_callback_();
        } catch (const std::exception& e) {
            logger_->error("Exception in lock callback: {}", e.what());
        }
    }
}

void DispatchQueue::unlock() {
    sync_mutex_.unlock();
}

void DispatchQueue::executeTask(Task& task) {
    try {
        task();
    } catch (const std::exception& e) {
        logger_->error("Exception in dispatch task: {}", e.what());
    } catch (...) {
        logger_->error("Unknown exception in dispatch task");
    }
}

void DispatchQueue::notifyWakeup() {
    if (wakeup_callback_) {
        try {
            wakeup_callback_();
        } catch (const std::exception& e) {
            logger_->error("Exception in wakeup callback: {}", e.what());
        }
    }
}

} // namespace skan