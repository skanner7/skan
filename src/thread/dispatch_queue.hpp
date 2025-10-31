#pragma once

#include <functional>
#include <memory>
#include <mutex>
#include <atomic>
#include <chrono>
#include "task_queue.hpp"

namespace skan {

class Logger;

/**
 * @brief 调度队列 - C++11重构版的mp_dispatch_queue
 * 
 * 提供线程安全的任务调度功能，支持：
 * - 异步任务执行
 * - 同步任务执行（阻塞等待）
 * - 任务取消
 * - 超时控制
 * - 锁机制
 */
class DispatchQueue {
public:
    using Ptr = std::shared_ptr<DispatchQueue>;
    using Task = std::function<void()>;
    using WakeupCallback = std::function<void()>;
    using LockCallback = std::function<void()>;
    
    /**
     * @brief 创建调度队列
     */
    static Ptr create(std::shared_ptr<Logger> logger);
    
    /**
     * @brief 析构函数
     */
    ~DispatchQueue();
    
    /**
     * @brief 设置唤醒回调
     * 当有新任务入队时调用
     */
    void setWakeupCallback(WakeupCallback callback) {
        std::lock_guard<std::mutex> lock(mutex_);
        wakeup_callback_ = std::move(callback);
    }
    
    /**
     * @brief 设置加锁回调
     * 当获取锁时调用
     */
    void setLockCallback(LockCallback callback) {
        std::lock_guard<std::mutex> lock(mutex_);
        lock_callback_ = std::move(callback);
    }
    
    /**
     * @brief 异步执行任务
     */
    void enqueue(Task task);
    
    /**
     * @brief 异步执行任务（自动释放）
     * 任务执行完成后自动释放相关资源
     */
    void enqueueAutofree(Task task);
    
    /**
     * @brief 异步执行任务并通知
     * 执行完成后会调用唤醒回调
     */
    void enqueueNotify(Task task);
    
    /**
     * @brief 取消特定任务
     * 注意：只能取消尚未执行的任务
     */
    void cancelTask(const Task& task);
    
    /**
     * @brief 同步执行任务
     * 阻塞等待任务完成
     */
    void run(Task task);
    
    /**
     * @brief 处理队列中的任务
     * @param timeout_sec 超时时间（秒），负数表示无限等待
     */
    void process(double timeout_sec = -1.0);
    
    /**
     * @brief 中断队列处理
     * 唤醒正在等待的process()调用
     */
    void interrupt();
    
    /**
     * @brief 调整超时时间
     * @param until_ns 绝对时间（纳秒）
     */
    void adjustTimeout(int64_t until_ns);
    
    /**
     * @brief 获取锁
     * 用于同步访问
     */
    void lock();
    
    /**
     * @brief 释放锁
     */
    void unlock();
    
    /**
     * @brief 获取待处理任务数量
     */
    size_t taskCount() const { return task_queue_.size(); }
    
    /**
     * @brief 检查是否为空
     */
    bool empty() const { return task_queue_.empty(); }
    
private:
    explicit DispatchQueue(std::shared_ptr<Logger> logger);
    
    /**
     * @brief 执行单个任务
     */
    void executeTask(Task& task);
    
    /**
     * @brief 通知唤醒回调
     */
    void notifyWakeup();
    
    std::shared_ptr<Logger> logger_;
    
    TaskQueue<Task> task_queue_;
    
    mutable std::mutex mutex_;
    std::condition_variable condition_;
    
    // 回调函数
    WakeupCallback wakeup_callback_;
    LockCallback lock_callback_;
    
    // 同步锁（用于lock/unlock接口）
    std::mutex sync_mutex_;
    
    // 中断标志
    std::atomic<bool> interrupted_{false};
    
    // 超时控制
    std::atomic<int64_t> timeout_until_{0};
    
    // 运行状态
    std::atomic<bool> running_{true};
};

/**
 * @brief RAII 锁守卫
 */
class DispatchLockGuard {
public:
    explicit DispatchLockGuard(DispatchQueue& queue) : queue_(queue) {
        queue_.lock();
    }
    
    ~DispatchLockGuard() {
        queue_.unlock();
    }
    
    // 禁止拷贝
    DispatchLockGuard(const DispatchLockGuard&) = delete;
    DispatchLockGuard& operator=(const DispatchLockGuard&) = delete;
    
private:
    DispatchQueue& queue_;
};

} // namespace skan