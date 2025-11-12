#ifndef UTIL_UTIL_H_
#define UTIL_UTIL_H_

#include <memory>
#include <string>

#define INSTANCE_IMP(class_name, ...) \
class_name &class_name::Instance() { \
    static std::shared_ptr<class_name> s_instance(new class_name(__VA_ARGS__)); \
    static class_name &s_instance_ref = *s_instance; \
    return s_instance_ref; \
}

namespace skan {

class noncopyable {
protected:
    noncopyable() {}
    ~noncopyable() {}
private:
    //Prohibit copying
    noncopyable(const noncopyable &that) = delete;
    noncopyable(noncopyable &&that) = delete;
    noncopyable &operator=(const noncopyable &that) = delete;
    noncopyable &operator=(noncopyable &&that) = delete;
};


/**
 * @brief 获取当前时间戳
 * 
 * @return std::string 格式为 "YYYY-MM-DD HH:MM:SS.FFF"
 */
std::string getTimestamp();

#if defined(_WIN32)

int vasprintf(char **strp, const char *fmt, va_list ap);

#endif  // _WIN32

}  // namespace skan

#endif  // UTIL_UTIL_H_