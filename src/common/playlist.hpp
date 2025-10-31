#pragma once

#include <string>
#include <vector>
#include <memory>
#include <unordered_map>
#include <atomic>

namespace skan {

class Logger;

/**
 * @brief 播放列表参数
 */
struct PlaylistParam {
    std::string name;
    std::string value;
    
    PlaylistParam() = default;
    PlaylistParam(const std::string& n, const std::string& v) 
        : name(n), value(v) {}
};

/**
 * @brief 播放列表条目
 */
class PlaylistEntry {
public:
    using Ptr = std::shared_ptr<PlaylistEntry>;
    
    /**
     * @brief 创建播放列表条目
     */
    static Ptr create(const std::string& filename);
    
    /**
     * @brief 获取文件名
     */
    const std::string& filename() const { return filename_; }
    
    /**
     * @brief 设置标题
     */
    void setTitle(const std::string& title) { title_ = title; }
    
    /**
     * @brief 获取标题
     */
    const std::string& title() const { return title_; }
    
    /**
     * @brief 设置播放列表路径
     */
    void setPlaylistPath(const std::string& path) { playlist_path_ = path; }
    
    /**
     * @brief 获取播放列表路径
     */
    const std::string& playlistPath() const { return playlist_path_; }
    
    /**
     * @brief 添加参数
     */
    void addParam(const std::string& name, const std::string& value);
    
    /**
     * @brief 获取参数
     */
    std::string getParam(const std::string& name) const;
    
    /**
     * @brief 获取所有参数
     */
    const std::vector<PlaylistParam>& params() const { return params_; }
    
    /**
     * @brief 设置流标志
     */
    void setStreamFlags(int flags) { stream_flags_ = flags; }
    
    /**
     * @brief 获取流标志
     */
    int streamFlags() const { return stream_flags_; }
    
    /**
     * @brief 获取条目ID
     */
    uint64_t id() const { return id_; }
    
    /**
     * @brief 获取在播放列表中的索引
     */
    int playlistIndex() const { return playlist_index_; }
    
    /**
     * @brief 获取原始索引（用于洗牌）
     */
    int originalIndex() const { return original_index_; }
    
    /**
     * @brief 标记为播放失败
     */
    void setInitFailed(bool failed) { init_failed_ = failed; }
    
    /**
     * @brief 检查是否播放失败
     */
    bool initFailed() const { return init_failed_; }
    
    /**
     * @brief 设置为前一个尝试
     */
    void setPrevAttempt(bool attempt) { prev_attempt_ = attempt; }
    
    /**
     * @brief 检查是否为前一个尝试
     */
    bool prevAttempt() const { return prev_attempt_; }
    
private:
    friend class Playlist;
    
    explicit PlaylistEntry(const std::string& filename);
    
    std::string filename_;
    std::string title_;
    std::string playlist_path_;
    std::vector<PlaylistParam> params_;
    
    uint64_t id_{0};
    int playlist_index_{-1};
    int original_index_{-1};
    int stream_flags_{0};
    
    bool init_failed_{false};
    bool prev_attempt_{false};
    bool removed_{false};
};

/**
 * @brief 播放列表
 */
class Playlist {
public:
    using Ptr = std::shared_ptr<Playlist>;
    using EntryPtr = PlaylistEntry::Ptr;
    
    /**
     * @brief 创建播放列表
     */
    static Ptr create(std::shared_ptr<Logger> logger);
    
    /**
     * @brief 在指定位置插入条目
     * @param entry 要插入的条目
     * @param at 插入位置，nullptr表示追加到末尾
     */
    void insertAt(EntryPtr entry, EntryPtr at = nullptr);
    
    /**
     * @brief 追加文件到播放列表
     */
    void appendFile(const std::string& filename);
    
    /**
     * @brief 移除条目
     */
    void remove(EntryPtr entry);
    
    /**
     * @brief 清空播放列表
     */
    void clear();
    
    /**
     * @brief 清空除当前条目外的所有条目
     */
    void clearExceptCurrent();
    
    /**
     * @brief 移动条目到指定位置
     */
    void move(EntryPtr entry, EntryPtr at = nullptr);
    
    /**
     * @brief 洗牌
     */
    void shuffle();
    
    /**
     * @brief 取消洗牌
     */
    void unshuffle();
    
    /**
     * @brief 获取条目数量
     */
    size_t entryCount() const { return entries_.size(); }
    
    /**
     * @brief 检查是否为空
     */
    bool empty() const { return entries_.empty(); }
    
    /**
     * @brief 根据索引获取条目
     */
    EntryPtr entryFromIndex(int index) const;
    
    /**
     * @brief 获取条目索引
     */
    int entryToIndex(EntryPtr entry) const;
    
    /**
     * @brief 获取第一个条目
     */
    EntryPtr first() const;
    
    /**
     * @brief 获取最后一个条目
     */
    EntryPtr last() const;
    
    /**
     * @brief 获取当前条目
     */
    EntryPtr current() const { return current_; }
    
    /**
     * @brief 设置当前条目
     */
    void setCurrent(EntryPtr entry);
    
    /**
     * @brief 获取下一个条目
     * @param direction 方向：1为向前，-1为向后
     */
    EntryPtr getNext(int direction = 1);
    
    /**
     * @brief 获取相对于某个条目的条目
     */
    EntryPtr getRelative(EntryPtr entry, int direction);
    
    /**
     * @brief 设置播放列表目录
     */
    void setPlaylistDir(const std::string& dir) { playlist_dir_ = dir; }
    
    /**
     * @brief 获取播放列表目录
     */
    const std::string& playlistDir() const { return playlist_dir_; }
    
    /**
     * @brief 设置流标志
     */
    void setStreamFlags(int flags);
    
    /**
     * @brief 添加基础路径
     */
    void addBasePath(const std::string& base_path);
    
    /**
     * @brief 转移条目到另一个播放列表
     */
    uint64_t transferEntries(Ptr target_playlist);
    
    /**
     * @brief 追加另一个播放列表的条目
     */
    uint64_t appendEntries(Ptr source_playlist);
    
    /**
     * @brief 检查播放列表是否已完成
     */
    bool isCompleted() const { return completed_; }
    
    /**
     * @brief 设置完成状态
     */
    void setCompleted(bool completed) { completed_ = completed; }
    
    /**
     * @brief 检查播放列表是否已开始
     */
    bool isStarted() const { return started_; }
    
    /**
     * @brief 设置开始状态
     */
    void setStarted(bool started) { started_ = started; }
    
private:
    explicit Playlist(std::shared_ptr<Logger> logger);
    
    /**
     * @brief 更新索引
     */
    void updateIndexes(int start = 0, int end = -1);
    
    /**
     * @brief 分配新ID
     */
    uint64_t allocateId() { return ++id_alloc_; }
    
    std::shared_ptr<Logger> logger_;
    std::vector<EntryPtr> entries_;
    EntryPtr current_;
    
    std::string playlist_dir_;
    
    bool current_was_replaced_{false};
    bool completed_{false};
    bool started_{false};
    
    std::atomic<uint64_t> id_alloc_{0};
};

/**
 * @brief 播放列表解析器
 */
class PlaylistParser {
public:
    /**
     * @brief 从文件解析播放列表
     */
    static Playlist::Ptr parseFile(const std::string& filename,
                                   std::shared_ptr<Logger> logger);
    
    /**
     * @brief 从字符串解析播放列表
     */
    static Playlist::Ptr parseString(const std::string& content,
                                     const std::string& base_path,
                                     std::shared_ptr<Logger> logger);
    
private:
    /**
     * @brief 解析M3U格式
     */
    static bool parseM3U(const std::string& content,
                         const std::string& base_path,
                         Playlist::Ptr playlist);
    
    /**
     * @brief 解析PLS格式
     */
    static bool parsePLS(const std::string& content,
                         const std::string& base_path,
                         Playlist::Ptr playlist);
    
    /**
     * @brief 检测播放列表格式
     */
    static std::string detectFormat(const std::string& content);
    
    /**
     * @brief 规范化路径
     */
    static std::string normalizePath(const std::string& path,
                                     const std::string& base_path);
};

} // namespace skan