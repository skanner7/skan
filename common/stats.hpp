#pragma once

#include <memory>
#include <string>
#include <unordered_map>
#include <mutex>
#include <atomic>
#include <chrono>
#include <vector>

namespace skan {

class Logger;

/**
 * @brief 统计条目类型
 */
enum class StatType {
    Static,        // 静态值
    StaticSize,    // 静态大小值（以字节为单位）
    Increment,     // 累加计数器
    Timer,         // 时间统计
    ThreadCpuTime  // 线程CPU时间
};

/**
 * @brief 统计条目
 */
class StatEntry {
public:
    StatEntry(const std::string& name, StatType type);
    
    // 设置静态值
    void setValue(double value);
    
    // 累加值
    void increment(double value = 1.0);
    
    // 开始计时
    void startTimer();
    
    // 结束计时
    void endTimer();
    
    // 获取值
    double getValue() const;
    
    // 获取统计信息
    struct Info {
        std::string name;
        StatType type;
        double value;
        double average;
        uint64_t count;
        std::string formatted_value;
    };
    
    Info getInfo() const;
    
private:
    std::string name_;
    StatType type_;
    
    mutable std::mutex mutex_;
    
    // 统计数据
    std::atomic<double> value_{0.0};
    std::atomic<uint64_t> count_{0};
    std::atomic<double> total_{0.0};
    
    // 计时相关
    std::chrono::steady_clock::time_point start_time_;
    std::chrono::steady_clock::time_point cpu_start_time_;
    bool timing_{false};
    
    // 格式化值
    std::string formatValue(double val, StatType type) const;
};

/**
 * @brief 统计上下文
 */
class StatsContext {
public:
    using Ptr = std::shared_ptr<StatsContext>;
    
    /**
     * @brief 创建统计上下文
     */
    static Ptr create(const std::string& prefix, std::shared_ptr<Logger> logger);
    
    /**
     * @brief 记录静态值
     */
    void setValue(const std::string& name, double value);
    
    /**
     * @brief 记录大小值（字节）
     */
    void setSizeValue(const std::string& name, double value);
    
    /**
     * @brief 事件计数
     */
    void event(const std::string& name);
    
    /**
     * @brief 开始计时
     */
    void timeStart(const std::string& name);
    
    /**
     * @brief 结束计时
     */
    void timeEnd(const std::string& name);
    
    /**
     * @brief 注册线程CPU时间
     */
    void registerThreadCpuTime(const std::string& name);
    
    /**
     * @brief 取消注册线程
     */
    void unregisterThread(const std::string& name);
    
    /**
     * @brief 获取所有统计信息
     */
    std::vector<StatEntry::Info> getAllStats() const;
    
    /**
     * @brief 获取前缀
     */
    const std::string& prefix() const { return prefix_; }
    
private:
    StatsContext(const std::string& prefix, std::shared_ptr<Logger> logger);
    
    /**
     * @brief 获取或创建统计条目
     */
    std::shared_ptr<StatEntry> getOrCreateEntry(const std::string& name, StatType type);
    
    std::string prefix_;
    std::shared_ptr<Logger> logger_;
    
    mutable std::mutex mutex_;
    std::unordered_map<std::string, std::shared_ptr<StatEntry>> entries_;
};

/**
 * @brief 全局统计系统
 */
class Stats {
public:
    using Ptr = std::shared_ptr<Stats>;
    
    /**
     * @brief 创建统计系统
     */
    static Ptr create(std::shared_ptr<Logger> logger);
    
    /**
     * @brief 创建统计上下文
     */
    StatsContext::Ptr createContext(const std::string& prefix);
    
    /**
     * @brief 启用/禁用统计
     */
    void setActive(bool active) { active_.store(active); }
    
    /**
     * @brief 检查是否启用
     */
    bool isActive() const { return active_.load(); }
    
    /**
     * @brief 获取全局统计信息
     */
    struct GlobalInfo {
        std::vector<StatsContext::Ptr> contexts;
        std::vector<StatEntry::Info> all_stats;
        double poll_time_ms;
        uint64_t total_entries;
    };
    
    GlobalInfo getGlobalInfo();
    
    /**
     * @brief 重置所有统计
     */
    void reset();
    
private:
    explicit Stats(std::shared_ptr<Logger> logger);
    
    std::shared_ptr<Logger> logger_;
    std::atomic<bool> active_{true};
    
    mutable std::mutex mutex_;
    std::vector<std::weak_ptr<StatsContext>> contexts_;
    
    // 全局计时
    std::chrono::steady_clock::time_point last_poll_time_;
};

/**
 * @brief RAII 计时器
 */
class ScopedTimer {
public:
    ScopedTimer(StatsContext::Ptr context, const std::string& name)
        : context_(std::move(context)), name_(name) {
        if (context_) {
            context_->timeStart(name_);
        }
    }
    
    ~ScopedTimer() {
        if (context_) {
            context_->timeEnd(name_);
        }
    }
    
    // 禁止拷贝
    ScopedTimer(const ScopedTimer&) = delete;
    ScopedTimer& operator=(const ScopedTimer&) = delete;
    
private:
    StatsContext::Ptr context_;
    std::string name_;
};

// 便利宏
#define SKAN_STATS_TIME(ctx, name) \
    skan::ScopedTimer timer_##__LINE__(ctx, name)

#define SKAN_STATS_EVENT(ctx, name) \
    do { if (ctx) ctx->event(name); } while(0)

#define SKAN_STATS_VALUE(ctx, name, value) \
    do { if (ctx) ctx->setValue(name, value); } while(0)

} // namespace skan