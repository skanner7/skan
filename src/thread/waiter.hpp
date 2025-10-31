#pragma once

#include <mutex>
#include <condition_variable>
#include <atomic>
#include <memory>
#include <functional>
#include <chrono>

namespace skan {

/**
 * @brief 等待器 - C++11重构版的mp_waiter
 * 
 * 轻量级的线程同步原语，用于一个线程等待另一个线程的信号。
 * 相当于单次使用的信号量。
 */
class Waiter {
public:
    using Ptr = std::unique_ptr<Waiter>;
    
    /**
     * @brief 创建等待器
     */
    static Ptr create() {
        return std::unique_ptr<Waiter>(new Waiter());
    }
    
    /**
     * @brief 等待信号
     * @return 唤醒时传递的值
     */
    uintptr_t wait() {
        std::unique_lock<std::mutex> lock(mutex_);
        condition_.wait(lock, [this] { return done_.load(); });
        return value_;
    }
    
    /**
     * @brief 等待信号（带超时）
     * @param timeout_ms 超时时间（毫秒）
     * @return pair<是否成功, 值>
     */
    std::pair<bool, uintptr_t> waitTimeout(uint64_t timeout_ms) {
        std::unique_lock<std::mutex> lock(mutex_);
        auto timeout = std::chrono::milliseconds(timeout_ms);
        
        if (condition_.wait_for(lock, timeout, [this] { return done_.load(); })) {
            return {true, value_};
        } else {
            return {false, 0};
        }
    }
    
    /**
     * @brief 唤醒等待的线程
     * @param value 传递给等待线程的值
     */
    void wakeup(uintptr_t value = 0) {
        std::lock_guard<std::mutex> lock(mutex_);
        if (done_.load()) {
            return; // 已经被唤醒过
        }
        
        value_ = value;
        done_.store(true);
        condition_.notify_all();
    }
    
    /**
     * @brief 检查是否已被唤醒
     */
    bool poll() const {
        return done_.load();
    }
    
    /**
     * @brief 重置等待器（可重复使用）
     */
    void reset() {
        std::lock_guard<std::mutex> lock(mutex_);
        done_.store(false);
        value_ = 0;
    }
    
private:
    Waiter() = default;
    
    std::mutex mutex_;
    std::condition_variable condition_;
    std::atomic<bool> done_{false};
    uintptr_t value_{0};
};

/**
 * @brief 取消机制 - C++11重构版的mp_cancel
 * 
 * 用于请求取消长时间运行的操作，支持：
 * - 取消信号
 * - 层级取消（父子关系）
 * - 回调通知
 * - 超时等待
 */
class Cancellation {
public:
    using Ptr = std::shared_ptr<Cancellation>;
    using Callback = std::function<void()>;
    
    /**
     * @brief 创建取消器
     */
    static Ptr create() {
        return std::shared_ptr<Cancellation>(new Cancellation());
    }
    
    /**
     * @brief 触发取消
     */
    void trigger() {
        std::lock_guard<std::mutex> lock(mutex_);
        if (triggered_.load()) {
            return; // 已经被触发
        }
        
        triggered_.store(true);
        
        // 调用回调
        if (callback_) {
            try {
                callback_();
            } catch (...) {
                // 忽略回调中的异常
            }
        }
        
        // 触发所有子取消器
        for (auto& weak_child : children_) {
            if (auto child = weak_child.lock()) {
                child->trigger();
            }
        }
        
        // 通知等待的线程
        condition_.notify_all();
    }
    
    /**
     * @brief 检查是否被取消
     */
    bool test() const {
        return triggered_.load();
    }
    
    /**
     * @brief 等待取消信号
     * @param timeout_sec 超时时间（秒），负数表示无限等待
     * @return true表示被取消，false表示超时
     */
    bool wait(double timeout_sec = -1.0) {
        if (triggered_.load()) {
            return true;
        }
        
        std::unique_lock<std::mutex> lock(mutex_);
        
        if (timeout_sec < 0.0) {
            // 无限等待
            condition_.wait(lock, [this] { return triggered_.load(); });
            return true;
        } else {
            // 带超时等待
            auto timeout = std::chrono::duration<double>(timeout_sec);
            return condition_.wait_for(lock, timeout, [this] { return triggered_.load(); });
        }
    }
    
    /**
     * @brief 重置取消状态
     */
    void reset() {
        std::lock_guard<std::mutex> lock(mutex_);
        triggered_.store(false);
        
        // 清理已失效的子取消器
        children_.erase(
            std::remove_if(children_.begin(), children_.end(),
                [](const std::weak_ptr<Cancellation>& weak) {
                    return weak.expired();
                }),
            children_.end()
        );
    }
    
    /**
     * @brief 设置取消回调
     */
    void setCallback(Callback callback) {
        std::lock_guard<std::mutex> lock(mutex_);
        callback_ = std::move(callback);
        
        // 如果已经被触发，立即调用回调
        if (triggered_.load() && callback_) {
            try {
                callback_();
            } catch (...) {
                // 忽略回调中的异常
            }
        }
    }
    
    /**
     * @brief 设置父取消器
     * 当父取消器被触发时，会自动触发当前取消器
     */
    void setParent(Ptr parent) {
        if (!parent) {
            std::lock_guard<std::mutex> lock(mutex_);
            parent_.reset();
            return;
        }
        
        std::lock_guard<std::mutex> lock(mutex_);
        std::lock_guard<std::mutex> parent_lock(parent->mutex_);
        
        parent_ = parent;
        parent->children_.push_back(shared_from_this());
        
        // 如果父已被触发，立即触发当前取消器
        if (parent->triggered_.load()) {
            lock.~lock_guard(); // 释放锁避免死锁
            trigger();
        }
    }
    
    /**
     * @brief 创建子取消器
     */
    Ptr createChild() {
        auto child = create();
        child->setParent(shared_from_this());
        return child;
    }
    
private:
    Cancellation() = default;
    
    mutable std::mutex mutex_;
    std::condition_variable condition_;
    std::atomic<bool> triggered_{false};
    
    Callback callback_;
    std::weak_ptr<Cancellation> parent_;
    std::vector<std::weak_ptr<Cancellation>> children_;
};

/**
 * @brief RAII 取消守卫
 * 析构时自动触发取消
 */
class CancellationGuard {
public:
    explicit CancellationGuard(Cancellation::Ptr cancellation)
        : cancellation_(std::move(cancellation)) {}
    
    ~CancellationGuard() {
        if (cancellation_) {
            cancellation_->trigger();
        }
    }
    
    // 禁止拷贝
    CancellationGuard(const CancellationGuard&) = delete;
    CancellationGuard& operator=(const CancellationGuard&) = delete;
    
    // 允许移动
    CancellationGuard(CancellationGuard&& other) noexcept
        : cancellation_(std::move(other.cancellation_)) {}
    
    CancellationGuard& operator=(CancellationGuard&& other) noexcept {
        if (this != &other) {
            if (cancellation_) {
                cancellation_->trigger();
            }
            cancellation_ = std::move(other.cancellation_);
        }
        return *this;
    }
    
    /**
     * @brief 释放取消器（不会自动触发）
     */
    Cancellation::Ptr release() {
        return std::move(cancellation_);
    }
    
private:
    Cancellation::Ptr cancellation_;
};

} // namespace skan