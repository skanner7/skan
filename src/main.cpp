#include "common/global.hpp"
#include "common/logger.hpp"
#include "common/playlist.hpp"
#include "common/stats.hpp"
#include "thread/thread_pool.hpp"
#include "thread/dispatch_queue.hpp"
#include "thread/waiter.hpp"
#include "util/config.hpp"

#include <iostream>
#include <chrono>
#include <thread>

using namespace skan;

/**
 * @brief 简单的播放器示例
 */
class SimplePlayer {
public:
    SimplePlayer() {
        // 初始化全局上下文
        global_ = Global::instance();
        if (!global_->initialize()) {
            throw std::runtime_error("Failed to initialize global context");
        }
        
        logger_ = global_->logger();
        config_ = global_->config();
        stats_ctx_ = global_->stats()->createContext("player");
        
        logger_->info("SimplePlayer created");
    }
    
    ~SimplePlayer() {
        logger_->info("SimplePlayer destroyed");
        global_->shutdown();
    }
    
    void loadFile(const std::string& filename) {
        logger_->info("Loading file: {}", filename);
        
        // 创建播放列表
        playlist_ = Playlist::create(logger_);
        playlist_->appendFile(filename);
        
        SKAN_STATS_EVENT(stats_ctx_, "file_loaded");
    }
    
    void play() {
        if (!playlist_ || playlist_->empty()) {
            logger_->error("No file loaded");
            return;
        }
        
        logger_->info("Starting playback");
        SKAN_STATS_TIME(stats_ctx_, "playback_duration");
        
        auto current = playlist_->current();
        if (!current) {
            current = playlist_->first();
            playlist_->setCurrent(current);
        }
        
        if (current) {
            logger_->info("Playing: {}", current->filename());
            
            // 模拟播放过程
            simulatePlayback(current);
        }
    }
    
    void showStats() {
        auto global_info = global_->stats()->getGlobalInfo();
        
        std::cout << "\n=== Skan Player Statistics ===" << std::endl;
        std::cout << "Poll time: " << global_info.poll_time_ms << " ms" << std::endl;
        std::cout << "Total entries: " << global_info.total_entries << std::endl;
        std::cout << "\nDetailed stats:" << std::endl;
        
        for (const auto& stat : global_info.all_stats) {
            std::cout << "  " << stat.name << ": " << stat.formatted_value << std::endl;
        }
        std::cout << std::endl;
    }
    
private:
    void simulatePlayback(PlaylistEntry::Ptr entry) {
        // 使用线程池模拟异步处理
        auto thread_pool = global_->threadPool();
        
        // 模拟解复用任务
        auto demux_future = thread_pool->submit([this, entry]() {
            SKAN_STATS_TIME(stats_ctx_, "demux_time");
            logger_->debug("Demuxing: {}", entry->filename());
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
            SKAN_STATS_EVENT(stats_ctx_, "packets_demuxed");
        });
        
        // 模拟解码任务
        auto decode_future = thread_pool->submit([this]() {
            SKAN_STATS_TIME(stats_ctx_, "decode_time");
            logger_->debug("Decoding frames");
            std::this_thread::sleep_for(std::chrono::milliseconds(200));
            SKAN_STATS_EVENT(stats_ctx_, "frames_decoded");
        });
        
        // 模拟渲染任务
        auto render_future = thread_pool->submit([this]() {
            SKAN_STATS_TIME(stats_ctx_, "render_time");
            logger_->debug("Rendering frames");
            std::this_thread::sleep_for(std::chrono::milliseconds(150));
            SKAN_STATS_EVENT(stats_ctx_, "frames_rendered");
        });
        
        // 等待所有任务完成
        demux_future.wait();
        decode_future.wait();
        render_future.wait();
        
        logger_->info("Playback completed");
    }
    
    Global::Ptr global_;
    std::shared_ptr<Logger> logger_;
    std::shared_ptr<Config> config_;
    StatsContext::Ptr stats_ctx_;
    Playlist::Ptr playlist_;
};

/**
 * @brief 测试基础设施
 */
void testInfrastructure() {
    std::cout << "=== Testing Skan Infrastructure ===" << std::endl;
    
    try {
        // 测试全局上下文
        auto global = Global::instance();
        assert(global->initialize());
        
        auto logger = global->logger();
        logger->info("Infrastructure test started");
        
        // 测试配置系统
        auto config = global->config();
        config->set("test.string", "hello world");
        config->set("test.number", 42);
        config->set("test.bool", true);
        
        assert(config->getString("test.string") == "hello world");
        assert(config->getInt("test.number") == 42);
        assert(config->getBool("test.bool") == true);
        
        logger->info("Config test passed");
        
        // 测试线程池
        auto thread_pool = global->threadPool();
        auto future = thread_pool->submit([]() {
            return 123;
        });
        
        assert(future.get() == 123);
        logger->info("ThreadPool test passed");
        
        // 测试等待器
        auto waiter = Waiter::create();
        
        std::thread t([&waiter]() {
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
            waiter->wakeup(456);
        });
        
        auto result = waiter->wait();
        assert(result == 456);
        t.join();
        
        logger->info("Waiter test passed");
        
        // 测试取消机制
        auto cancellation = Cancellation::create();
        assert(!cancellation->test());
        
        cancellation->trigger();
        assert(cancellation->test());
        
        logger->info("Cancellation test passed");
        
        // 测试播放列表
        auto playlist = Playlist::create(logger);
        playlist->appendFile("test1.mp4");
        playlist->appendFile("test2.mp4");
        
        assert(playlist->entryCount() == 2);
        assert(playlist->first()->filename() == "test1.mp4");
        
        logger->info("Playlist test passed");
        
        std::cout << "All infrastructure tests passed!" << std::endl;
        
        global->shutdown();
        
    } catch (const std::exception& e) {
        std::cerr << "Test failed: " << e.what() << std::endl;
    }
}

int main(int argc, char* argv[]) {
    try {
        // 首先测试基础设施
        testInfrastructure();
        
        std::cout << "\n=== Skan Player Demo ===" << std::endl;
        
        // 创建简单播放器
        SimplePlayer player;
        
        // 加载配置
        auto config = Global::instance()->config();
        config->set("video.renderer", "gpu");
        config->set("audio.channels", 2);
        config->set("log.level", "debug");
        
        // 设置日志级别
        auto logger = Global::instance()->logger();
        logger->setLevel(LogLevel::Debug);
        
        if (argc > 1) {
            // 加载并播放文件
            player.loadFile(argv[1]);
            player.play();
        } else {
            // 演示播放列表功能
            logger->info("No file specified, running demo");
            player.loadFile("demo_video.mp4");
            player.play();
        }
        
        // 显示统计信息
        player.showStats();
        
        return 0;
        
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << std::endl;
        return 1;
    }
}