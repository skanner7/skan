#pragma once

#include "util.hpp"

namespace skan {

// 前置声明
class Logger;
class Config;
class Stats;
class ThreadPool;
class DispatchQueue;

/**
 * @brief 全局上下文
 * 
 * 替代mpv的mpv_global，使用智能指针管理生命周期，
 * 提供线程安全的全局资源访问。
 */
class Global : public noncopyable {
public:
    using Ptr = std::shared_ptr<Global>;
    
    /**
     * @brief 创建全局上下文实例
     */
    static Ptr create();
    
    /**
     * @brief 获取全局实例 (单例模式)
     */
    static Ptr instance();
    
    /**
     * @brief 获取日志系统
     */
    std::shared_ptr<Logger> logger() const { return logger_; }
    
    /**
     * @brief 获取配置系统
     */
    std::shared_ptr<Config> config() const { return config_; }
    
    /**
     * @brief 获取统计系统
     */
    std::shared_ptr<Stats> stats() const { return stats_; }
    
    /**
     * @brief 获取线程池
     */
    std::shared_ptr<ThreadPool> threadPool() const { return thread_pool_; }
    
    /**
     * @brief 获取调度队列
     */
    std::shared_ptr<DispatchQueue> dispatchQueue() const { return dispatch_queue_; }
    
    /**
     * @brief 设置配置目录
     */
    void setConfigDir(const std::string& dir) { config_dir_ = dir; }
    
    /**
     * @brief 获取配置目录
     */
    const std::string& configDir() const { return config_dir_; }
    
    /**
     * @brief 初始化所有子系统
     */
    bool initialize();
    
    /**
     * @brief 关闭所有子系统
     */
    void shutdown();
    
private:
    Global() = default;
    ~Global() = default;
    
    std::shared_ptr<Logger> logger_;
    std::shared_ptr<Config> config_;
    std::shared_ptr<Stats> stats_;
    std::shared_ptr<ThreadPool> thread_pool_;
    std::shared_ptr<DispatchQueue> dispatch_queue_;
    
    std::string config_dir_;
    bool initialized_{false};
    
    // 单例实例
    static std::weak_ptr<Global> instance_;
};

} // namespace skan