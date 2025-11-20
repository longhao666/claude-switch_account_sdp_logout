#include "UserLoginDetector.h"
#include <iostream>
#include <chrono>

#ifdef _WIN32
#include <windows.h>
#include <lmcons.h>
#include <wtsapi32.h>
#pragma comment(lib, "wtsapi32.lib")
#else
#include <unistd.h>
#include <pwd.h>
#include <cerrno>
#include <cstring>
#include <utmp.h>
#include <cstdint>
#endif

// 构造函数
UserLoginDetector::UserLoginDetector() : monitoring(false) {
}

// 析构函数
UserLoginDetector::~UserLoginDetector() {
    stopMonitoring();
}

// 获取当前用户
UserLoginDetector::UserInfo UserLoginDetector::getCurrentUser() {
#ifdef _WIN32
    return getCurrentUser_Windows();
#else
    return getCurrentUser_Linux();
#endif
}

#ifdef _WIN32
// Windows 平台实现 - 获取当前活跃控制台会话用户
UserLoginDetector::UserInfo UserLoginDetector::getCurrentUser_Windows() {
    // 获取活动控制台会话ID
    DWORD sessionId = WTSGetActiveConsoleSessionId();
    if (sessionId == 0xFFFFFFFF) {
        lastError = "WTSGetActiveConsoleSessionId failed: no active console session";
        std::cerr << lastError << std::endl;
        return UserInfo();
    }

    // 获取会话用户信息
    LPSTR pUserName = nullptr;
    DWORD bufferSize = 0;

    // 首先获取缓冲区大小
    if (WTSQuerySessionInformationA(WTS_CURRENT_SERVER_HANDLE, sessionId, WTSUserName,
                                    &pUserName, &bufferSize)) {
        if (pUserName != nullptr && bufferSize > 0) {
            std::string username(pUserName);
            WTSFreeMemory(pUserName);

            if (!username.empty()) {
                lastError.clear();
                return UserInfo(username);
            } else {
                lastError = "WTSQuerySessionInformation returned empty username";
                std::cerr << lastError << std::endl;
                return UserInfo();
            }
        } else {
            lastError = "WTSQuerySessionInformation returned invalid user data";
            std::cerr << lastError << std::endl;
            return UserInfo();
        }
    } else {
        DWORD error = GetLastError();
        lastError = "WTSQuerySessionInformation failed with error code: " + std::to_string(error);
        std::cerr << lastError << std::endl;
        return UserInfo();
    }
}
#else
// Linux 平台实现 - 获取当前活跃控制台用户
UserLoginDetector::UserInfo UserLoginDetector::getCurrentUser_Linux() {
    // 方法1: 尝试从 utmp 获取当前活跃的控制台会话
    FILE *utmp_file = fopen("/var/run/utmp", "r");
    if (utmp_file != nullptr) {
        struct utmp entry;
        while (fread(&entry, sizeof(entry), 1, utmp_file) == 1) {
            // 检查是否是用户进程且是控制台终端
            if (entry.ut_type == USER_PROCESS &&
                (strncmp(entry.ut_line, "tty", 3) == 0 ||
                 strncmp(entry.ut_line, "pts", 3) == 0 ||
                 strcmp(entry.ut_line, "console") == 0)) {

                // 获取用户名对应的用户信息
                struct passwd *pw = getpwnam(entry.ut_user);
                if (pw != nullptr) {
                    fclose(utmp_file);
                    lastError.clear();
                    return UserInfo(std::string(pw->pw_name));
                }
            }
        }
        fclose(utmp_file);
    }

    // 方法2: 尝试从 /proc/self/loginuid 获取登录UID（如果可用）
    FILE *loginuid_file = fopen("/proc/self/loginuid", "r");
    if (loginuid_file != nullptr) {
        uid_t login_uid;
        if (fscanf(loginuid_file, "%u", &login_uid) == 1 && login_uid != UINT32_MAX) {
            struct passwd *pw = getpwuid(login_uid);
            if (pw != nullptr && pw->pw_name != nullptr) {
                fclose(loginuid_file);
                lastError.clear();
                return UserInfo(std::string(pw->pw_name));
            }
        }
        fclose(loginuid_file);
    }

    // 方法3: 回退到 getuid()（获取当前进程用户）
    uid_t uid = getuid();
    struct passwd *pw = getpwuid(uid);

    if (pw != nullptr && pw->pw_name != nullptr) {
        lastError.clear();
        return UserInfo(std::string(pw->pw_name));
    } else {
        if (pw == nullptr) {
            lastError = "getpwuid failed: ";
            lastError += strerror(errno);
        } else {
            lastError = "getpwuid returned NULL pw_name";
        }
        std::cerr << lastError << std::endl;
        return UserInfo();
    }
}
#endif

// 开始监控
void UserLoginDetector::startMonitoring(UserChangeCallback callback, int pollIntervalMs) {
    if (monitoring) {
        std::cerr << "Monitoring is already running" << std::endl;
        return;
    }

    // 初始化当前用户
    {
        std::lock_guard<std::mutex> lock(userMutex);
        currentUser = getCurrentUser();
    }

    monitoring = true;
    monitorThread = std::thread(&UserLoginDetector::monitorThreadFunc, this, callback, pollIntervalMs);
}

// 停止监控
void UserLoginDetector::stopMonitoring() {
    if (monitoring) {
        monitoring = false;
        if (monitorThread.joinable()) {
            monitorThread.join();
        }
    }
}

// 检查是否正在监控
bool UserLoginDetector::isMonitoring() const {
    return monitoring;
}

// 获取最后一次错误
std::string UserLoginDetector::getLastError() const {
    return lastError;
}

// 获取最后一次记录的用户
UserLoginDetector::UserInfo UserLoginDetector::getLastKnownUser() const {
    std::lock_guard<std::mutex> lock(userMutex);
    return currentUser;
}

// 监控线程函数
void UserLoginDetector::monitorThreadFunc(UserChangeCallback callback, int pollIntervalMs) {
    while (monitoring) {
        std::this_thread::sleep_for(std::chrono::milliseconds(pollIntervalMs));

        if (!monitoring) {
            break;
        }

        UserInfo newUser = getCurrentUser();
        UserInfo oldUser;
        bool userChanged = false;

        {
            std::lock_guard<std::mutex> lock(userMutex);
            oldUser = currentUser;

            // 只有在用户真正改变且新用户有效时才更新
            if (newUser.valid && newUser != currentUser) {
                currentUser = newUser;
                userChanged = true;
            }
        }

        // 只有真正变化时才回调
        if (userChanged) {
            try {
                callback(oldUser, newUser);
            } catch (const std::exception& e) {
                std::cerr << "Exception in user change callback: " << e.what() << std::endl;
            } catch (...) {
                std::cerr << "Unknown exception in user change callback" << std::endl;
            }
        }
    }
}
