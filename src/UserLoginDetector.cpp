#include "UserLoginDetector.h"
#include <iostream>
#include <chrono>

#ifdef _WIN32
#include <windows.h>
#include <lmcons.h>
#else
#include <unistd.h>
#include <pwd.h>
#include <cerrno>
#include <cstring>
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
// Windows 平台实现
UserLoginDetector::UserInfo UserLoginDetector::getCurrentUser_Windows() {
    char username[UNLEN + 1];
    DWORD username_len = UNLEN + 1;

    if (GetUserNameA(username, &username_len)) {
        lastError.clear();
        return UserInfo(std::string(username));
    } else {
        DWORD error = GetLastError();
        lastError = "GetUserName failed with error code: " + std::to_string(error);
        std::cerr << lastError << std::endl;
        return UserInfo();
    }
}
#else
// Linux 平台实现
UserLoginDetector::UserInfo UserLoginDetector::getCurrentUser_Linux() {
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

// 监控线程函数
void UserLoginDetector::monitorThreadFunc(UserChangeCallback callback, int pollIntervalMs) {
    UserInfo currentUser = getCurrentUser();

    while (monitoring) {
        std::this_thread::sleep_for(std::chrono::milliseconds(pollIntervalMs));

        if (!monitoring) {
            break;
        }

        UserInfo newUser = getCurrentUser();

        if (newUser != currentUser) {
            try {
                callback(currentUser, newUser);
            } catch (const std::exception& e) {
                std::cerr << "Exception in user change callback: " << e.what() << std::endl;
            } catch (...) {
                std::cerr << "Unknown exception in user change callback" << std::endl;
            }
            currentUser = newUser;
        }
    }
}
