#include "stats.hpp"
#include "logger.hpp"
#include <algorithm>
#include <sstream>
#include <iomanip>

namespace skan {

// StatEntry 实现
StatEntry::StatEntry(const std::string& name, StatType type)
    : name_(name), type_(type) {
}

void StatEntry::setValue(double value) {
    value_.store(value);
}

void StatEntry::increment(double value) {
    value_.fetch_add(value);
    count_.fetch_add(1);
    total_.fetch_add(value);
}

void StatEntry::startTimer() {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!timing_) {
        start_time_ = std::chrono::steady_clock::now();
        timing_ = true;
    }
}

void StatEntry::endTimer() {
    std::lock_guard<std::mutex> lock(mutex_);
    if (timing_) {
        auto end_time = std::chrono::steady_clock::now();
        auto duration = std::chrono::duration_cast<std::chrono::microseconds>(
            end_time - start_time_).count();
        
        double duration_ms = duration / 1000.0;
        value_.fetch_add(duration_ms);
        count_.fetch_add(1);
        total_.fetch_add(duration_ms);
        timing_ = false;
    }
}

double StatEntry::getValue() const {
    return value_.load();
}

StatEntry::Info StatEntry::getInfo() const {
    Info info;
    info.name = name_;
    info.type = type_;
    info.value = value_.load();
    info.count = count_.load();
    info.average = info.count > 0 ? total_.load() / info.count : 0.0;
    info.formatted_value = formatValue(info.value, type_);
    return info;
}

std::string StatEntry::formatValue(double val, StatType type) const {
    std::ostringstream oss;
    
    switch (type) {
        case StatType::StaticSize: {
            // 格式化为人类可读的大小
            const char* units[] = {"B", "KB", "MB", "GB", "TB"};
            size_t unit_index = 0;
            double size = val;
            
            while (size >= 1024.0 && unit_index < 4) {
                size /= 1024.0;
                unit_index++;
            }
            
            oss << std::fixed << std::setprecision(2) << size << " " << units[unit_index];
            break;
        }
        
        case StatType::Timer:
        case StatType::ThreadCpuTime: {
            oss << std::fixed << std::setprecision(3) << val << " ms";
            if (count_.load() > 1) {
                double avg = count_.load() > 0 ? total_.load() / count_.load() : 0.0;
                oss << " (avg: " << std::setprecision(3) << avg << " ms)";
            }
            break;
        }
        
        default:
            oss << std::fixed << std::setprecision(2) << val;
            break;
    }
    
    return oss.str();
}

// StatsContext 实现
StatsContext::Ptr StatsContext::create(const std::string& prefix, std::shared_ptr<Logger> logger) {
    return std::shared_ptr<StatsContext>(
        new StatsContext(prefix, logger),
        [](StatsContext* p) { delete p; }
    );
}

StatsContext::StatsContext(const std::string& prefix, std::shared_ptr<Logger> logger)
    : prefix_(prefix), logger_(logger) {
}

void StatsContext::setValue(const std::string& name, double value) {
    auto entry = getOrCreateEntry(name, StatType::Static);
    entry->setValue(value);
}

void StatsContext::setSizeValue(const std::string& name, double value) {
    auto entry = getOrCreateEntry(name, StatType::StaticSize);
    entry->setValue(value);
}

void StatsContext::event(const std::string& name) {
    auto entry = getOrCreateEntry(name, StatType::Increment);
    entry->increment();
}

void StatsContext::timeStart(const std::string& name) {
    auto entry = getOrCreateEntry(name, StatType::Timer);
    entry->startTimer();
}

void StatsContext::timeEnd(const std::string& name) {
    auto entry = getOrCreateEntry(name, StatType::Timer);
    entry->endTimer();
}

void StatsContext::registerThreadCpuTime(const std::string& name) {
    getOrCreateEntry(name, StatType::ThreadCpuTime);
}

void StatsContext::unregisterThread(const std::string& name) {
    std::lock_guard<std::mutex> lock(mutex_);
    entries_.erase(name);
}

std::vector<StatEntry::Info> StatsContext::getAllStats() const {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<StatEntry::Info> result;
    
    for (const auto& pair : entries_) {
        result.push_back(pair.second->getInfo());
    }
    
    // 按名称排序
    std::sort(result.begin(), result.end(),
        [](const StatEntry::Info& a, const StatEntry::Info& b) {
            return a.name < b.name;
        });
    
    return result;
}

std::shared_ptr<StatEntry> StatsContext::getOrCreateEntry(const std::string& name, StatType type) {
    std::lock_guard<std::mutex> lock(mutex_);
    
    auto it = entries_.find(name);
    if (it != entries_.end()) {
        return it->second;
    }
    
    // 创建新条目
    std::string full_name = prefix_ + "/" + name;
    auto entry = std::make_shared<StatEntry>(full_name, type);
    entries_[name] = entry;
    
    return entry;
}

// Stats 实现
Stats::Ptr Stats::create(std::shared_ptr<Logger> logger) {
    return std::shared_ptr<Stats>(
        new Stats(logger),
        [](Stats* p) { delete p; }
    );
}

Stats::Stats(std::shared_ptr<Logger> logger)
    : logger_(logger) {
    last_poll_time_ = std::chrono::steady_clock::now();
    logger_->debug("Stats system created");
}

StatsContext::Ptr Stats::createContext(const std::string& prefix) {
    auto context = StatsContext::create(prefix, logger_);
    
    std::lock_guard<std::mutex> lock(mutex_);
    contexts_.push_back(context);
    
    logger_->debug("Created stats context: {}", prefix);
    return context;
}

Stats::GlobalInfo Stats::getGlobalInfo() {
    std::lock_guard<std::mutex> lock(mutex_);
    
    GlobalInfo info;
    
    // 计算轮询时间
    auto now = std::chrono::steady_clock::now();
    auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(
        now - last_poll_time_).count();
    info.poll_time_ms = duration;
    last_poll_time_ = now;
    
    // 清理过期的上下文
    contexts_.erase(
        std::remove_if(contexts_.begin(), contexts_.end(),
            [](const std::weak_ptr<StatsContext>& weak) {
                return weak.expired();
            }),
        contexts_.end()
    );
    
    // 收集所有统计信息
    for (const auto& weak_ctx : contexts_) {
        if (auto ctx = weak_ctx.lock()) {
            info.contexts.push_back(ctx);
            auto stats = ctx->getAllStats();
            info.all_stats.insert(info.all_stats.end(), stats.begin(), stats.end());
        }
    }
    
    info.total_entries = info.all_stats.size();
    
    // 按名称排序
    std::sort(info.all_stats.begin(), info.all_stats.end(),
        [](const StatEntry::Info& a, const StatEntry::Info& b) {
            return a.name < b.name;
        });
    
    return info;
}

void Stats::reset() {
    std::lock_guard<std::mutex> lock(mutex_);
    
    // 清理所有过期的上下文
    contexts_.clear();
    
    last_poll_time_ = std::chrono::steady_clock::now();
    
    logger_->info("Stats system reset");
}

} // namespace skan