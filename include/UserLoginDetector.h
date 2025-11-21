#ifndef USER_LOGIN_DETECTOR_H
#define USER_LOGIN_DETECTOR_H

#include <string>
#include <functional>
#include <thread>
#include <atomic>
#include <mutex>

/**
 * 跨平台用户登录检测器
 * 支持 Windows 和 Linux 平台的当前登录用户检测和变化监控
 */
class UserLoginDetector {
public:
    /**
     * 用户信息结构
     */
    struct UserInfo {
        std::string username;       // 用户名
        bool valid;                 // 是否有效

        UserInfo() : username(""), valid(false) {}
        UserInfo(const std::string& name) : username(name), valid(true) {}

        bool operator==(const UserInfo& other) const {
            return valid == other.valid && username == other.username;
        }

        bool operator!=(const UserInfo& other) const {
            return !(*this == other);
        }
    };

    /**
     * 用户变化回调函数类型
     * 参数1: 旧用户信息
     * 参数2: 新用户信息
     */
    using UserChangeCallback = std::function<void(const UserInfo&, const UserInfo&)>;

    /**
     * 构造函数
     */
    UserLoginDetector();

    /**
     * 析构函数 - 确保监控线程正确停止
     */
    ~UserLoginDetector();

    /**
     * 获取当前登录的用户信息
     * @return UserInfo 当前用户信息
     */
    UserInfo getCurrentUser();

    /**
     * 开始监控用户变化
     * @param callback 用户变化时的回调函数
     * @param pollIntervalMs 轮询间隔(毫秒),默认1000ms
     */
    void startMonitoring(UserChangeCallback callback, int pollIntervalMs = 1000);

    /**
     * 停止监控用户变化
     */
    void stopMonitoring();

    /**
     * 检查是否正在监控
     * @return bool 是否正在监控
     */
    bool isMonitoring() const;

    /**
     * 获取最后一次错误信息
     * @return std::string 错误信息
     */
    std::string getLastError() const;

    /**
     * 获取最后一次记录的用户
     * @return UserInfo 最后一次记录的用户信息
     */
    UserInfo getLastKnownUser() const;

private:
    /**
     * 平台特定的用户获取实现
     */
#ifdef _WIN32
    UserInfo getCurrentUser_Windows();
#else
    UserInfo getCurrentUser_Linux();
    UserInfo getCurrentUser_Systemd();      // 通过 systemd-logind D-Bus 获取
    UserInfo getCurrentUser_LoginUid();     // 通过 /proc/self/loginuid 获取
    UserInfo getCurrentUser_Utmp();         // 通过 utmp 获取
    UserInfo getCurrentUser_ConsoleDevice(); // 通过 /dev/console 设备所有者检测
    UserInfo getCurrentUser_ProcFd();      // 通过 /proc/self/fd/0 所有者检测
    UserInfo getCurrentUser_XdgRuntime();  // 通过 XDG_RUNTIME_DIR 检测
    UserInfo getCurrentUser_Fallback();    // 回退到 getuid()
#endif

    /**
     * 监控线程函数
     */
    void monitorThreadFunc(UserChangeCallback callback, int pollIntervalMs);

    std::thread monitorThread;          // 监控线程
    std::atomic<bool> monitoring;       // 监控标志
    mutable std::string lastError;      // 最后一次错误信息

    UserInfo currentUser;               // 当前记录的用户
    mutable std::mutex userMutex;       // 保护 currentUser 的互斥锁
};

#endif // USER_LOGIN_DETECTOR_H
