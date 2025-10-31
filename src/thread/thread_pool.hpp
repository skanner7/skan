#pragma once

#include <vector>
#include <queue>
#include <thread>
#include <mutex>
#include <condition_variable>
#include <future>
#include <functional>
#include <atomic>
#include <memory>

namespace skan {

class Logger;

/**
 * @brief 任务队列 - 线程安全的生产者消费者队列
 */
template<typename T>
class TaskQueue {
public:
    /**
     * @brief 添加任务到队列
     */
    void push(T&& item) {
        std::lock_guard<std::mutex> lock(mutex_);
        queue_.push(std::forward<T>(item));
        condition_.notify_one();
    }
    
    void push(const T& item) {
        std::lock_guard<std::mutex> lock(mutex_);
        queue_.push(item);
        condition_.notify_one();
    }
    
    /**
     * @brief 从队列取出任务
     * @param timeout_ms 超时时间（毫秒），0表示无限等待
     * @return true表示成功获取任务，false表示超时或队列关闭
     */
    bool pop(T& item, uint64_t timeout_ms = 0) {
        std::unique_lock<std::mutex> lock(mutex_);
        
        if (timeout_ms == 0) {
            // 无限等待
            condition_.wait(lock, [this] { return !queue_.empty() || stopped_; });
        } else {
            // 有超时等待
            auto timeout = std::chrono::milliseconds(timeout_ms);
            if (!condition_.wait_for(lock, timeout, [this] { return !queue_.empty() || stopped_; })) {
                return false; // 超时
            }
        }
        
        if (stopped_ && queue_.empty()) {
            return false; // 队列已关闭且为空
        }
        
        item = std::move(queue_.front());
        queue_.pop();
        return true;
    }
    
    /**
     * @brief 获取队列大小
     */
    size_t size() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return queue_.size();
    }
    
    /**
     * @brief 检查队列是否为空
     */
    bool empty() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return queue_.empty();
    }
    
    /**
     * @brief 停止队列，唤醒所有等待的线程
     */
    void stop() {
        std::lock_guard<std::mutex> lock(mutex_);
        stopped_ = true;
        condition_.notify_all();
    }
    
    /**
     * @brief 清空队列
     */
    void clear() {
        std::lock_guard<std::mutex> lock(mutex_);
        std::queue<T> empty;
        queue_.swap(empty);
    }
    
private:
    mutable std::mutex mutex_;
    std::condition_variable condition_;
    std::queue<T> queue_;
    std::atomic<bool> stopped_{false};
};

/**
 * @brief C++11线程池实现
 * 
 * 特性：
 * - 支持可变数量的工作线程
 * - 支持任务优先级
 * - 返回std::future用于获取结果
 * - 线程安全
 * - 优雅关闭
 */
class ThreadPool {
public:
    using Ptr = std::shared_ptr<ThreadPool>;
    using Task = std::function<void()>;
    
    /**
     * @brief 创建线程池
     * @param logger 日志实例
     * @param thread_count 线程数量，0表示使用硬件并发数
     */
    static Ptr create(std::shared_ptr<Logger> logger, 
                     size_t thread_count = 0);
    
    /**
     * @brief 析构函数 - 等待所有任务完成并关闭线程池
     */
    ~ThreadPool();
    
    /**
     * @brief 提交任务到线程池
     * @param func 要执行的函数
     * @param args 函数参数
     * @return std::future用于获取结果
     */
    template<typename Func, typename... Args>
    auto submit(Func&& func, Args&&... args) 
        -> std::future<typename std::result_of<Func(Args...)>::type> {
        
        using ReturnType = typename std::result_of<Func(Args...)>::type;
        
        // 创建packaged_task
        auto task = std::make_shared<std::packaged_task<ReturnType()>>(
            std::bind(std::forward<Func>(func), std::forward<Args>(args)...)
        );
        
        auto future = task->get_future();
        
        // 包装成无返回值的函数
        auto wrapper = [task]() { (*task)(); };
        
        // 添加到任务队列
        if (!task_queue_.empty() || !running_) {
            // 线程池已关闭，抛出异常
            throw std::runtime_error("ThreadPool is stopped");
        }
        
        task_queue_.push(std::move(wrapper));
        
        return future;
    }
    
    /**
     * @brief 设置线程数量
     */
    void setThreadCount(size_t count);
    
    /**
     * @brief 获取当前线程数量
     */
    size_t threadCount() const { return workers_.size(); }
    
    /**
     * @brief 获取待处理任务数量
     */
    size_t taskCount() const { return task_queue_.size(); }
    
    /**
     * @brief 获取活跃线程数量
     */
    size_t activeThreads() const { return active_threads_.load(); }
    
    /**
     * @brief 等待所有任务完成
     */
    void waitForAll();
    
    /**
     * @brief 清空任务队列
     */
    void clearTasks() { task_queue_.clear(); }
    
private:
    ThreadPool(std::shared_ptr<Logger> logger, size_t thread_count);
    
    /**
     * @brief 工作线程函数
     */
    void workerThread(size_t thread_id);
    
    /**
     * @brief 创建工作线程
     */
    void createWorkers(size_t count);
    
    /**
     * @brief 停止所有工作线程
     */
    void stopWorkers();
    
    std::shared_ptr<Logger> logger_;
    std::vector<std::thread> workers_;
    TaskQueue<Task> task_queue_;
    
    std::atomic<bool> running_{true};
    std::atomic<size_t> active_threads_{0};
    
    mutable std::mutex mutex_;
    std::condition_variable all_done_;
};

} // namespace skan