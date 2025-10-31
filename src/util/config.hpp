#pragma once

#include <string>
#include <unordered_map>
#include <memory>
#include <mutex>
#include <functional>

namespace skan {

class Logger;

/**
 * @brief 配置值类型
 */
enum class ConfigType {
    String,
    Integer,
    Double,
    Boolean
};

/**
 * @brief 配置值
 */
class ConfigValue {
public:
    ConfigValue() = default;
    explicit ConfigValue(const std::string& value);
    explicit ConfigValue(int value);
    explicit ConfigValue(double value);
    explicit ConfigValue(bool value);
    
    // 类型转换
    std::string asString() const;
    int asInt() const;
    double asDouble() const;
    bool asBool() const;
    
    ConfigType type() const { return type_; }
    bool isValid() const { return !value_.empty(); }
    
private:
    std::string value_;
    ConfigType type_{ConfigType::String};
};

/**
 * @brief 配置系统
 */
class Config {
public:
    using Ptr = std::shared_ptr<Config>;
    using ChangeCallback = std::function<void(const std::string&, const ConfigValue&)>;
    
    /**
     * @brief 创建配置系统
     */
    static Ptr create(std::shared_ptr<Logger> logger);
    
    /**
     * @brief 设置配置值
     */
    void set(const std::string& key, const ConfigValue& value);
    void set(const std::string& key, const std::string& value);
    void set(const std::string& key, int value);
    void set(const std::string& key, double value);
    void set(const std::string& key, bool value);
    
    /**
     * @brief 获取配置值
     */
    ConfigValue get(const std::string& key) const;
    std::string getString(const std::string& key, const std::string& default_value = "") const;
    int getInt(const std::string& key, int default_value = 0) const;
    double getDouble(const std::string& key, double default_value = 0.0) const;
    bool getBool(const std::string& key, bool default_value = false) const;
    
    /**
     * @brief 检查配置项是否存在
     */
    bool has(const std::string& key) const;
    
    /**
     * @brief 移除配置项
     */
    void remove(const std::string& key);
    
    /**
     * @brief 清空所有配置
     */
    void clear();
    
    /**
     * @brief 从文件加载配置
     */
    bool loadFromFile(const std::string& filename);
    
    /**
     * @brief 保存配置到文件
     */
    bool saveToFile(const std::string& filename) const;
    
    /**
     * @brief 从字符串加载配置
     */
    bool loadFromString(const std::string& content);
    
    /**
     * @brief 导出为字符串
     */
    std::string toString() const;
    
    /**
     * @brief 设置变更回调
     */
    void setChangeCallback(ChangeCallback callback);
    
    /**
     * @brief 获取所有配置键
     */
    std::vector<std::string> getAllKeys() const;
    
private:
    explicit Config(std::shared_ptr<Logger> logger);
    
    /**
     * @brief 解析配置行
     */
    bool parseLine(const std::string& line);
    
    /**
     * @brief 通知配置变更
     */
    void notifyChange(const std::string& key, const ConfigValue& value);
    
    std::shared_ptr<Logger> logger_;
    
    mutable std::mutex mutex_;
    std::unordered_map<std::string, ConfigValue> values_;
    ChangeCallback change_callback_;
};

} // namespace skan