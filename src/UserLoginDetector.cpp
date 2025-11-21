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
// systemd-logind D-Bus 支持
#ifdef __has_include
  #if __has_include(<systemd/sd-bus.h>)
    #define HAS_SYSTEMD_DBUS
    #include <systemd/sd-bus.h>
  #endif
#endif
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
// Linux 平台实现 - 按优先级尝试多种方法获取当前用户
UserLoginDetector::UserInfo UserLoginDetector::getCurrentUser_Linux() {
    // 检测当前是否以root权限运行
    bool isRunningAsRoot = (getuid() == 0);

    // 如果以root权限运行，优先使用会话管理器检测实际控制台用户
    if (isRunningAsRoot) {
        // 方法1: systemd-logind D-Bus 接口（最可靠）
        UserInfo user = getCurrentUser_Systemd();
        if (user.valid) {
            return user;
        }

        // 方法2: utmp 文件（检测实际控制台会话用户）
        user = getCurrentUser_Utmp();
        if (user.valid) {
            return user;
        }

        // 方法3: /proc/self/loginuid（最后的选择，因为root下loginuid不变）
        user = getCurrentUser_LoginUid();
        if (user.valid) {
            return user;
        }
    } else {
        // 普通用户运行，保持原有优先级顺序
        // 方法1: systemd-logind D-Bus 接口（最可靠，适用于现代 Linux 系统）
        UserInfo user = getCurrentUser_Systemd();
        if (user.valid) {
            return user;
        }

        // 方法2: /proc/self/loginuid（适用于大多数现代系统）
        user = getCurrentUser_LoginUid();
        if (user.valid) {
            return user;
        }

        // 方法3: utmp 文件（传统方法）
        user = getCurrentUser_Utmp();
        if (user.valid) {
            return user;
        }
    }

    // 方法4: getuid() 回退（最后的选择）
    return getCurrentUser_Fallback();
}

// 方法1: 通过 systemd-logind D-Bus 获取当前会话用户
UserLoginDetector::UserInfo UserLoginDetector::getCurrentUser_Systemd() {
#ifdef HAS_SYSTEMD_DBUS
    sd_bus_error error = SD_BUS_ERROR_NULL;
    sd_bus_message *reply = nullptr;
    sd_bus *bus = nullptr;
    int r;

    // 连接到系统总线
    r = sd_bus_open_system(&bus);
    if (r < 0) {
        lastError = "Failed to connect to system bus: " + std::string(strerror(-r));
        return UserInfo();
    }

    // 检测是否以root权限运行
    bool isRunningAsRoot = (getuid() == 0);

    if (isRunningAsRoot) {
        // 以root权限运行时，使用 ListSessions 获取所有会话，找到活跃的控制台会话
        // 因为当前进程的PID不会改变，GetSessionByPID 返回的是进程的原始会话，不是当前控制台会话

        r = sd_bus_call_method(
            bus,
            "org.freedesktop.login1",
            "/org/freedesktop/login1",
            "org.freedesktop.login1.Manager",
            "ListSessions",
            &error,
            &reply,
            "",  // 无输入参数
            nullptr
        );

        if (r < 0) {
            lastError = "Failed to call ListSessions: " + std::string(error.message);
            sd_bus_error_free(&error);
            sd_bus_unref(bus);
            return UserInfo();
        }

        // 读取会话数组: a(susso) - 数组,每个元素是 (string, uint32, string, string, object_path)
        r = sd_bus_message_enter_container(reply, 'a', "(susso)");
        if (r < 0) {
            lastError = "Failed to enter array";
            sd_bus_message_unref(reply);
            sd_bus_unref(bus);
            return UserInfo();
        }

        // 遍历所有会话，寻找活跃的控制台会话
        UserInfo foundUser;
        const char *session_id = nullptr;
        uint32_t uid_val = 0;
        const char *user_name = nullptr;
        const char *seat_id = nullptr;
        const char *session_path = nullptr;

        while (sd_bus_message_enter_container(reply, 'r', "susso") > 0) {
            r = sd_bus_message_read(reply, "susso", &session_id, &uid_val, &user_name, &seat_id, &session_path);
            if (r < 0) {
                sd_bus_message_exit_container(reply);
                break;
            }

            // 检查是否是控制台会话并且有座位（seat）
            if (session_path != nullptr && seat_id != nullptr && strlen(seat_id) > 0) {
                // 获取该会话的 Active 属性
                sd_bus_message *session_reply = nullptr;
                int active = 0;

                r = sd_bus_get_property(
                    bus,
                    "org.freedesktop.login1",
                    session_path,
                    "org.freedesktop.login1.Session",
                    "Active",
                    &error,
                    &session_reply,
                    "b"
                );

                if (r >= 0) {
                    r = sd_bus_message_read(session_reply, "b", &active);
                    sd_bus_message_unref(session_reply);
                    sd_bus_error_free(&error);
                    error = SD_BUS_ERROR_NULL;

                    // 如果是活跃会话，获取用户名
                    if (active && user_name != nullptr) {
                        foundUser = UserInfo(std::string(user_name));
                        sd_bus_message_exit_container(reply);
                        break;
                    }
                } else {
                    sd_bus_error_free(&error);
                    error = SD_BUS_ERROR_NULL;
                    sd_bus_message_unref(session_reply);
                }
            }

            sd_bus_message_exit_container(reply);
        }

        sd_bus_message_unref(reply);

        // 如果找到活跃会话的用户
        if (foundUser.valid) {
            sd_bus_error_free(&error);
            sd_bus_unref(bus);
            lastError.clear();
            return foundUser;
        }

        // 没有找到活跃会话，使用 GetSessionByPID 作为备用方案
        sd_bus_message_unref(reply);
        reply = nullptr;
    }

    // 非root权限或备用方案：使用 GetSessionByPID 获取当前进程的会话
    r = sd_bus_call_method(
        bus,
        "org.freedesktop.login1",
        "/org/freedesktop/login1",
        "org.freedesktop.login1.Manager",
        "GetSessionByPID",
        &error,
        &reply,
        "u",
        (uint32_t)getpid()
    );

    if (r < 0) {
        lastError = "Failed to call GetSessionByPID: " + std::string(error.message);
        sd_bus_error_free(&error);
        sd_bus_unref(bus);
        return UserInfo();
    }

    const char *session_path = nullptr;
    r = sd_bus_message_read(reply, "o", &session_path);
    sd_bus_message_unref(reply);
    reply = nullptr;

    if (r < 0 || session_path == nullptr) {
        lastError = "Failed to parse GetSessionByPID response";
        sd_bus_unref(bus);
        return UserInfo();
    }

    // 获取会话的 Name 属性
    r = sd_bus_get_property(
        bus,
        "org.freedesktop.login1",
        session_path,
        "org.freedesktop.login1.Session",
        "Name",
        &error,
        &reply,
        "s"
    );

    if (r < 0) {
        lastError = "Failed to get session Name property: " + std::string(error.message);
        sd_bus_error_free(&error);
        sd_bus_unref(bus);
        return UserInfo();
    }

    const char *username = nullptr;
    r = sd_bus_message_read(reply, "s", &username);
    if (r < 0 || username == nullptr) {
        lastError = "Failed to parse session Name property";
        sd_bus_message_unref(reply);
        sd_bus_unref(bus);
        return UserInfo();
    }

    std::string result_username(username);
    sd_bus_message_unref(reply);
    sd_bus_error_free(&error);
    sd_bus_unref(bus);

    if (!result_username.empty()) {
        lastError.clear();
        return UserInfo(result_username);
    }
#endif
    return UserInfo();
}

// 方法2: 通过 /proc/self/loginuid 获取登录用户
UserLoginDetector::UserInfo UserLoginDetector::getCurrentUser_LoginUid() {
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
    return UserInfo();
}

// 方法3: 通过 utmp 获取当前活跃控制台用户
UserLoginDetector::UserInfo UserLoginDetector::getCurrentUser_Utmp() {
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
    return UserInfo();
}

// 方法4: 回退到 getuid()（获取当前进程用户）
UserLoginDetector::UserInfo UserLoginDetector::getCurrentUser_Fallback() {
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
