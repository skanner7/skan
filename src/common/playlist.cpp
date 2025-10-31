#include "playlist.hpp"
#include "logger.hpp"
#include <algorithm>
#include <random>
#include <fstream>
#include <sstream>

namespace skan {

// PlaylistEntry 实现
PlaylistEntry::Ptr PlaylistEntry::create(const std::string& filename) {
    return std::shared_ptr<PlaylistEntry>(new PlaylistEntry(filename));
}

PlaylistEntry::PlaylistEntry(const std::string& filename)
    : filename_(filename) {
}

void PlaylistEntry::addParam(const std::string& name, const std::string& value) {
    // 检查是否已存在
    for (auto& param : params_) {
        if (param.name == name) {
            param.value = value;
            return;
        }
    }
    
    // 添加新参数
    params_.emplace_back(name, value);
}

std::string PlaylistEntry::getParam(const std::string& name) const {
    for (const auto& param : params_) {
        if (param.name == name) {
            return param.value;
        }
    }
    return "";
}

// Playlist 实现
Playlist::Ptr Playlist::create(std::shared_ptr<Logger> logger) {
    return std::shared_ptr<Playlist>(new Playlist(logger));
}

Playlist::Playlist(std::shared_ptr<Logger> logger)
    : logger_(logger) {
}

void Playlist::insertAt(EntryPtr entry, EntryPtr at) {
    if (!entry) {
        return;
    }
    
    int index = at ? entryToIndex(at) : static_cast<int>(entries_.size());
    if (index < 0) {
        index = static_cast<int>(entries_.size());
    }
    
    // 设置条目属性
    entry->id_ = allocateId();
    entry->playlist_index_ = index;
    
    // 插入到向量中
    entries_.insert(entries_.begin() + index, entry);
    
    // 更新后续条目的索引
    updateIndexes(index + 1);
    
    logger_->debug("Inserted entry '{}' at index {}", entry->filename(), index);
}

void Playlist::appendFile(const std::string& filename) {
    auto entry = PlaylistEntry::create(filename);
    insertAt(entry);
}

void Playlist::remove(EntryPtr entry) {
    if (!entry) {
        return;
    }
    
    int index = entryToIndex(entry);
    if (index < 0) {
        return;
    }
    
    // 如果是当前条目，需要更新当前指针
    if (current_ == entry) {
        // 尝试设置为下一个条目
        if (index + 1 < static_cast<int>(entries_.size())) {
            current_ = entries_[index + 1];
        } else if (index > 0) {
            current_ = entries_[index - 1];
        } else {
            current_ = nullptr;
        }
        current_was_replaced_ = true;
    }
    
    // 从向量中移除
    entries_.erase(entries_.begin() + index);
    
    // 更新索引
    updateIndexes(index);
    
    // 标记条目为已移除
    entry->removed_ = true;
    entry->playlist_index_ = -1;
    
    logger_->debug("Removed entry '{}' from index {}", entry->filename(), index);
}

void Playlist::clear() {
    entries_.clear();
    current_ = nullptr;
    current_was_replaced_ = false;
    completed_ = false;
    started_ = false;
    playlist_dir_.clear();
    
    logger_->debug("Playlist cleared");
}

void Playlist::clearExceptCurrent() {
    if (!current_) {
        clear();
        return;
    }
    
    EntryPtr current_copy = current_;
    clear();
    
    entries_.push_back(current_copy);
    current_ = current_copy;
    current_copy->playlist_index_ = 0;
    current_copy->id_ = allocateId();
    
    logger_->debug("Cleared playlist except current entry");
}

void Playlist::move(EntryPtr entry, EntryPtr at) {
    if (!entry || entry == at) {
        return;
    }
    
    int from_index = entryToIndex(entry);
    if (from_index < 0) {
        return;
    }
    
    int to_index = at ? entryToIndex(at) : static_cast<int>(entries_.size() - 1);
    if (to_index < 0) {
        to_index = static_cast<int>(entries_.size() - 1);
    }
    
    // 移除并重新插入
    entries_.erase(entries_.begin() + from_index);
    
    // 调整目标索引
    if (to_index > from_index) {
        to_index--;
    }
    
    entries_.insert(entries_.begin() + to_index, entry);
    
    // 更新索引
    updateIndexes();
    
    logger_->debug("Moved entry '{}' from {} to {}", 
                   entry->filename(), from_index, to_index);
}

void Playlist::shuffle() {
    if (entries_.empty()) {
        return;
    }
    
    // 保存原始索引
    for (size_t i = 0; i < entries_.size(); ++i) {
        entries_[i]->original_index_ = static_cast<int>(i);
    }
    
    // 洗牌
    std::random_device rd;
    std::mt19937 g(rd());
    std::shuffle(entries_.begin(), entries_.end(), g);
    
    // 更新索引
    updateIndexes();
    
    logger_->debug("Playlist shuffled");
}

void Playlist::unshuffle() {
    if (entries_.empty()) {
        return;
    }
    
    // 按原始索引排序
    std::sort(entries_.begin(), entries_.end(),
        [](const EntryPtr& a, const EntryPtr& b) {
            return a->original_index_ < b->original_index_;
        });
    
    // 更新索引
    updateIndexes();
    
    logger_->debug("Playlist unshuffled");
}

PlaylistEntry::Ptr Playlist::entryFromIndex(int index) const {
    if (index < 0 || index >= static_cast<int>(entries_.size())) {
        return nullptr;
    }
    return entries_[index];
}

int Playlist::entryToIndex(EntryPtr entry) const {
    if (!entry) {
        return -1;
    }
    
    auto it = std::find(entries_.begin(), entries_.end(), entry);
    if (it != entries_.end()) {
        return static_cast<int>(std::distance(entries_.begin(), it));
    }
    return -1;
}

PlaylistEntry::Ptr Playlist::first() const {
    return entries_.empty() ? nullptr : entries_.front();
}

PlaylistEntry::Ptr Playlist::last() const {
    return entries_.empty() ? nullptr : entries_.back();
}

void Playlist::setCurrent(EntryPtr entry) {
    current_ = entry;
    current_was_replaced_ = false;
}

PlaylistEntry::Ptr Playlist::getNext(int direction) {
    if (!current_ || entries_.empty()) {
        return direction > 0 ? first() : last();
    }
    
    int current_index = entryToIndex(current_);
    if (current_index < 0) {
        return direction > 0 ? first() : last();
    }
    
    int next_index = current_index + direction;
    
    // 循环播放
    if (next_index >= static_cast<int>(entries_.size())) {
        next_index = 0;
    } else if (next_index < 0) {
        next_index = static_cast<int>(entries_.size()) - 1;
    }
    
    return entryFromIndex(next_index);
}

PlaylistEntry::Ptr Playlist::getRelative(EntryPtr entry, int direction) {
    if (!entry) {
        return nullptr;
    }
    
    int index = entryToIndex(entry);
    if (index < 0) {
        return nullptr;
    }
    
    int target_index = index + direction;
    return entryFromIndex(target_index);
}

void Playlist::setStreamFlags(int flags) {
    for (auto& entry : entries_) {
        entry->setStreamFlags(flags);
    }
}

void Playlist::addBasePath(const std::string& base_path) {
    for (auto& entry : entries_) {
        // 如果条目是相对路径，添加基础路径
        if (!entry->filename().empty() && entry->filename()[0] != '/') {
            std::string new_path = base_path + "/" + entry->filename();
            entry->filename_ = new_path;
        }
    }
}

uint64_t Playlist::transferEntries(Ptr target_playlist) {
    if (!target_playlist || entries_.empty()) {
        return 0;
    }
    
    uint64_t first_id = 0;
    for (auto& entry : entries_) {
        target_playlist->insertAt(entry);
        if (first_id == 0) {
            first_id = entry->id();
        }
    }
    
    clear();
    return first_id;
}

uint64_t Playlist::appendEntries(Ptr source_playlist) {
    if (!source_playlist) {
        return 0;
    }
    
    return source_playlist->transferEntries(shared_from_this());
}

void Playlist::updateIndexes(int start, int end) {
    if (end < 0) {
        end = static_cast<int>(entries_.size());
    }
    
    for (int i = start; i < end && i < static_cast<int>(entries_.size()); ++i) {
        entries_[i]->playlist_index_ = i;
    }
}

// PlaylistParser 实现
Playlist::Ptr PlaylistParser::parseFile(const std::string& filename,
                                         std::shared_ptr<Logger> logger) {
    std::ifstream file(filename);
    if (!file.is_open()) {
        logger->error("Cannot open playlist file: {}", filename);
        return nullptr;
    }
    
    std::string content;
    std::string line;
    while (std::getline(file, line)) {
        content += line + "\n";
    }
    
    // 获取基础路径
    size_t last_slash = filename.find_last_of("/\\");
    std::string base_path = (last_slash != std::string::npos) 
                           ? filename.substr(0, last_slash) 
                           : "";
    
    return parseString(content, base_path, logger);
}

Playlist::Ptr PlaylistParser::parseString(const std::string& content,
                                          const std::string& base_path,
                                          std::shared_ptr<Logger> logger) {
    auto playlist = Playlist::create(logger);
    
    std::string format = detectFormat(content);
    
    if (format == "m3u") {
        if (parseM3U(content, base_path, playlist)) {
            return playlist;
        }
    } else if (format == "pls") {
        if (parsePLS(content, base_path, playlist)) {
            return playlist;
        }
    }
    
    // 尝试按行解析（简单文本列表）
    std::istringstream iss(content);
    std::string line;
    while (std::getline(iss, line)) {
        // 跳过空行和注释
        if (line.empty() || line[0] == '#') {
            continue;
        }
        
        std::string normalized = normalizePath(line, base_path);
        playlist->appendFile(normalized);
    }
    
    return playlist;
}

bool PlaylistParser::parseM3U(const std::string& content,
                               const std::string& base_path,
                               Playlist::Ptr playlist) {
    std::istringstream iss(content);
    std::string line;
    std::string title;
    
    while (std::getline(iss, line)) {
        if (line.empty()) continue;
        
        if (line.substr(0, 8) == "#EXTINF:") {
            // 提取标题
            size_t comma = line.find(',');
            if (comma != std::string::npos) {
                title = line.substr(comma + 1);
            }
        } else if (line[0] != '#') {
            // 这是一个文件路径
            std::string normalized = normalizePath(line, base_path);
            auto entry = PlaylistEntry::create(normalized);
            if (!title.empty()) {
                entry->setTitle(title);
                title.clear();
            }
            playlist->insertAt(entry);
        }
    }
    
    return true;
}

bool PlaylistParser::parsePLS(const std::string& content,
                               const std::string& base_path,
                               Playlist::Ptr playlist) {
    std::istringstream iss(content);
    std::string line;
    std::unordered_map<int, std::string> files;
    std::unordered_map<int, std::string> titles;
    
    while (std::getline(iss, line)) {
        if (line.empty()) continue;
        
        if (line.substr(0, 4) == "File") {
            size_t eq = line.find('=');
            if (eq != std::string::npos) {
                int index = std::stoi(line.substr(4, eq - 4));
                files[index] = line.substr(eq + 1);
            }
        } else if (line.substr(0, 5) == "Title") {
            size_t eq = line.find('=');
            if (eq != std::string::npos) {
                int index = std::stoi(line.substr(5, eq - 5));
                titles[index] = line.substr(eq + 1);
            }
        }
    }
    
    // 按索引排序添加文件
    for (const auto& pair : files) {
        std::string normalized = normalizePath(pair.second, base_path);
        auto entry = PlaylistEntry::create(normalized);
        
        auto title_it = titles.find(pair.first);
        if (title_it != titles.end()) {
            entry->setTitle(title_it->second);
        }
        
        playlist->insertAt(entry);
    }
    
    return true;
}

std::string PlaylistParser::detectFormat(const std::string& content) {
    if (content.find("#EXTM3U") != std::string::npos) {
        return "m3u";
    } else if (content.find("[playlist]") != std::string::npos) {
        return "pls";
    }
    return "text";
}

std::string PlaylistParser::normalizePath(const std::string& path,
                                          const std::string& base_path) {
    if (path.empty()) {
        return path;
    }
    
    // 如果是绝对路径或URL，直接返回
    if (path[0] == '/' || path.find("://") != std::string::npos) {
        return path;
    }
    
    // 相对路径，添加基础路径
    if (!base_path.empty()) {
        return base_path + "/" + path;
    }
    
    return path;
}

} // namespace skan