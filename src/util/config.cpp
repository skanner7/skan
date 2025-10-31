#include "config.hpp"
#include "../common/logger.hpp"
#include <fstream>
#include <sstream>
#include <algorithm>

namespace skan {

// ConfigValue 实现
ConfigValue::ConfigValue(const std::string& value) 
    : value_(value), type_(ConfigType::String) {}

ConfigValue::ConfigValue(int value) 
    : value_(std::to_string(value)), type_(ConfigType::Integer) {}

ConfigValue::ConfigValue(double value) 
    : value_(std::to_string(value)), type_(ConfigType::Double) {}

ConfigValue::ConfigValue(bool value) 
    : value_(value ? "true" : "false"), type_(ConfigType::Boolean) {}

std::string ConfigValue::asString() const {
    return value_;
}

int ConfigValue::asInt() const {
    try {
        return std::stoi(value_);
    } catch (...) {
        return 0;
    }
}

double ConfigValue::asDouble() const {
    try {
        return std::stod(value_);
    } catch (...) {
        return 0.0;
    }
}

bool ConfigValue::asBool() const {
    std::string lower = value_;
    std::transform(lower.begin(), lower.end(), lower.begin(), ::tolower);
    return lower == "true" || lower == "1" || lower == "yes" || lower == "on";
}

// Config 实现
Config::Ptr Config::create(std::shared_ptr<Logger> logger) {
    return std::shared_ptr<Config>(new Config(logger));
}

Config::Config(std::shared_ptr<Logger> logger) 
    : logger_(logger) {
}

void Config::set(const std::string& key, const ConfigValue& value) {
    std::lock_guard<std::mutex> lock(mutex_);
    values_[key] = value;
    notifyChange(key, value);
}

void Config::set(const std::string& key, const std::string& value) {
    set(key, ConfigValue(value));
}

void Config::set(const std::string& key, int value) {
    set(key, ConfigValue(value));
}

void Config::set(const std::string& key, double value) {
    set(key, ConfigValue(value));
}

void Config::set(const std::string& key, bool value) {
    set(key, ConfigValue(value));
}

ConfigValue Config::get(const std::string& key) const {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = values_.find(key);
    return it != values_.end() ? it->second : ConfigValue();
}

std::string Config::getString(const std::string& key, const std::string& default_value) const {
    auto value = get(key);
    return value.isValid() ? value.asString() : default_value;
}

int Config::getInt(const std::string& key, int default_value) const {
    auto value = get(key);
    return value.isValid() ? value.asInt() : default_value;
}

double Config::getDouble(const std::string& key, double default_value) const {
    auto value = get(key);
    return value.isValid() ? value.asDouble() : default_value;
}

bool Config::getBool(const std::string& key, bool default_value) const {
    auto value = get(key);
    return value.isValid() ? value.asBool() : default_value;
}

bool Config::has(const std::string& key) const {
    std::lock_guard<std::mutex> lock(mutex_);
    return values_.find(key) != values_.end();
}

void Config::remove(const std::string& key) {
    std::lock_guard<std::mutex> lock(mutex_);
    values_.erase(key);
}

void Config::clear() {
    std::lock_guard<std::mutex> lock(mutex_);
    values_.clear();
    logger_->debug("Configuration cleared");
}

bool Config::loadFromFile(const std::string& filename) {
    std::ifstream file(filename);
    if (!file.is_open()) {
        logger_->error("Cannot open config file: {}", filename);
        return false;
    }
    
    std::string content;
    std::string line;
    while (std::getline(file, line)) {
        content += line + "\n";
    }
    
    bool result = loadFromString(content);
    if (result) {
        logger_->info("Loaded configuration from: {}", filename);
    }
    
    return result;
}

bool Config::saveToFile(const std::string& filename) const {
    std::ofstream file(filename);
    if (!file.is_open()) {
        logger_->error("Cannot create config file: {}", filename);
        return false;
    }
    
    file << toString();
    logger_->info("Saved configuration to: {}", filename);
    return true;
}

bool Config::loadFromString(const std::string& content) {
    std::istringstream iss(content);
    std::string line;
    int line_number = 0;
    
    while (std::getline(iss, line)) {
        line_number++;
        if (!parseLine(line)) {
            logger_->warn("Invalid config line {}: {}", line_number, line);
        }
    }
    
    return true;
}

std::string Config::toString() const {
    std::lock_guard<std::mutex> lock(mutex_);
    std::ostringstream oss;
    
    for (const auto& pair : values_) {
        oss << pair.first << "=" << pair.second.asString() << "\n";
    }
    
    return oss.str();
}

void Config::setChangeCallback(ChangeCallback callback) {
    std::lock_guard<std::mutex> lock(mutex_);
    change_callback_ = std::move(callback);
}

std::vector<std::string> Config::getAllKeys() const {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<std::string> keys;
    
    for (const auto& pair : values_) {
        keys.push_back(pair.first);
    }
    
    std::sort(keys.begin(), keys.end());
    return keys;
}

bool Config::parseLine(const std::string& line) {
    // 跳过空行和注释
    std::string trimmed = line;
    trimmed.erase(0, trimmed.find_first_not_of(" \t"));
    trimmed.erase(trimmed.find_last_not_of(" \t") + 1);
    
    if (trimmed.empty() || trimmed[0] == '#') {
        return true;
    }
    
    // 查找等号
    size_t eq_pos = trimmed.find('=');
    if (eq_pos == std::string::npos) {
        return false;
    }
    
    std::string key = trimmed.substr(0, eq_pos);
    std::string value = trimmed.substr(eq_pos + 1);
    
    // 去除前后空格
    key.erase(0, key.find_first_not_of(" \t"));
    key.erase(key.find_last_not_of(" \t") + 1);
    value.erase(0, value.find_first_not_of(" \t"));
    value.erase(value.find_last_not_of(" \t") + 1);
    
    if (key.empty()) {
        return false;
    }
    
    // 设置配置值
    set(key, value);
    return true;
}

void Config::notifyChange(const std::string& key, const ConfigValue& value) {
    if (change_callback_) {
        try {
            change_callback_(key, value);
        } catch (const std::exception& e) {
            logger_->error("Exception in config change callback: {}", e.what());
        }
    }
}

} // namespace skan