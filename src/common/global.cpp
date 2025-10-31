#include "global.hpp"
#include "logger.hpp"
#include "config.hpp"
#include "stats.hpp"
#include "../thread/thread_pool.hpp"
#include "../thread/dispatch_queue.hpp"

namespace skan {

std::weak_ptr<Global> Global::instance_;

Global::Ptr Global::create() {
    // 使用make_shared无法调用私有构造函数，使用自定义deleter
    auto ptr = std::shared_ptr<Global>(new Global(), [](Global* p) { delete p; });
    return ptr;
}

Global::Ptr Global::instance() {
    auto ptr = instance_.lock();
    if (!ptr) {
        ptr = create();
        instance_ = ptr;
    }
    return ptr;
}

bool Global::initialize() {
    if (initialized_) {
        return true;
    }
    
    try {
        // 创建日志系统 (最先创建，其他系统需要日志)
        logger_ = Logger::create();
        if (!logger_) {
            return false;
        }
        
        // 创建配置系统
        config_ = Config::create(logger_);
        if (!config_) {
            return false;
        }
        
        // 创建统计系统
        stats_ = Stats::create(logger_);
        if (!stats_) {
            return false;
        }
        
        // 创建线程池
        thread_pool_ = ThreadPool::create(logger_);
        if (!thread_pool_) {
            return false;
        }
        
        // 创建调度队列
        dispatch_queue_ = DispatchQueue::create(logger_);
        if (!dispatch_queue_) {
            return false;
        }
        
        initialized_ = true;
        
        logger_->info("Global context initialized successfully");
        return true;
        
    } catch (const std::exception& e) {
        if (logger_) {
            logger_->error("Failed to initialize global context: {}", e.what());
        }
        return false;
    }
}

void Global::shutdown() {
    if (!initialized_) {
        return;
    }
    
    if (logger_) {
        logger_->info("Shutting down global context");
    }
    
    // 按相反顺序关闭
    dispatch_queue_.reset();
    thread_pool_.reset();
    stats_.reset();
    config_.reset();
    
    if (logger_) {
        logger_->info("Global context shutdown complete");
    }
    logger_.reset();
    
    initialized_ = false;
}

} // namespace skan