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
#include <sys/stat.h>  // for stat/fstat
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
        // 使用 ListSessions 遍历所有会话，找到活跃的控制台用户
        UserInfo user = getCurrentUser_Systemd();
        if (user.valid) {
            return user;
        }

        // 方法2: utmp 文件（检测实际控制台会话用户）
        // 在 root 下，优先返回非 root 用户的控制台会话
        user = getCurrentUser_Utmp();
        if (user.valid) {
            return user;
        }

        // 方法3: /dev/console 设备所有者（不依赖systemd）
        // 在图形界面下，/dev/console 通常是当前控制台会话的所有者
        user = getCurrentUser_ConsoleDevice();
        if (user.valid) {
            return user;
        }

        // 方法4: /proc/self/fd/0 所有者（标准输入）
        // 如果程序附加到终端，可以检测终端所有者
        user = getCurrentUser_ProcFd();
        if (user.valid) {
            return user;
        }

        // 方法5: XDG_RUNTIME_DIR 环境变量（图形界面）
        // 在图形界面下，每个用户有独立的 XDG_RUNTIME_DIR
        user = getCurrentUser_XdgRuntime();
        if (user.valid) {
            return user;
        }

        // 方法6: /proc/self/loginuid（警告：root下loginuid不会随用户切换而改变）
        // 这只会返回最初登录的用户，不是当前控制台用户
        // 作为最后选择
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
        // 普通用户下，loginuid 是可靠的（不会改变）
        user = getCurrentUser_LoginUid();
        if (user.valid) {
            return user;
        }

        // 方法3: utmp 文件（传统方法）
        user = getCurrentUser_Utmp();
        if (user.valid) {
            return user;
        }

        // 方法4: /dev/console 设备所有者（不依赖systemd）
        user = getCurrentUser_ConsoleDevice();
        if (user.valid) {
            return user;
        }

        // 方法5: XDG_RUNTIME_DIR 环境变量（图形界面）
        user = getCurrentUser_XdgRuntime();
        if (user.valid) {
            return user;
        }
    }

    // 方法N: getuid() 回退（最后的选择）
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
        uid_t login_uid = UINT32_MAX;

        // 读取 loginuid
        if (fscanf(loginuid_file, "%u", &login_uid) == 1) {
            fclose(loginuid_file);

            // 检查是否有效 (4294967295 表示未设置)
            if (login_uid != UINT32_MAX && login_uid != (uid_t)-1) {
                struct passwd *pw = getpwuid(login_uid);
                if (pw != nullptr && pw->pw_name != nullptr && strlen(pw->pw_name) > 0) {
                    lastError.clear();
                    return UserInfo(std::string(pw->pw_name));
                } else {
                    lastError = "getpwuid failed for loginuid: " + std::to_string(login_uid);
                }
            } else {
                lastError = "loginuid not set or invalid (value: " + std::to_string(login_uid) + ")";
            }
        } else {
            lastError = "Failed to read loginuid file";
            fclose(loginuid_file);
        }
    } else {
        lastError = "Failed to open /proc/self/loginuid: " + std::string(strerror(errno));
    }
    return UserInfo();
}

// 方法3: 通过 utmp 获取当前活跃控制台用户
UserLoginDetector::UserInfo UserLoginDetector::getCurrentUser_Utmp() {
    FILE *utmp_file = fopen("/var/run/utmp", "r");
    if (utmp_file == nullptr) {
        lastError = "Failed to open /var/run/utmp: " + std::string(strerror(errno));
        return UserInfo();
    }

    struct utmp entry;
    UserInfo foundUser;
    bool isRunningAsRoot = (getuid() == 0);

    // 在 root 权限下，优先找非 root 的控制台用户
    // 普通用户下，直接找当前用户的会话

    while (fread(&entry, sizeof(entry), 1, utmp_file) == 1) {
        // 只处理用户登录记录
        if (entry.ut_type != USER_PROCESS) {
            continue;
        }

        // 检查终端线路和用户名是否有效
        if (entry.ut_line[0] == '\0' || entry.ut_user[0] == '\0') {
            continue;
        }

        // 检查是否是控制台会话 (忽略 pts - 远程终端)
        bool is_console = (strcmp(entry.ut_line, "console") == 0);
        bool is_tty = (strncmp(entry.ut_line, "tty", 3) == 0);

        // 只处理物理控制台会话，忽略 pts (远程登录)
        if (!is_console && !is_tty) {
            continue;
        }

        // 获取用户名对应的用户信息
        struct passwd *pw = getpwnam(entry.ut_user);
        if (pw == nullptr || pw->pw_name == nullptr || strlen(pw->pw_name) == 0) {
            continue;
        }

        std::string username(pw->pw_name);

        // 如果是在 root 权限下运行，优先找非 root 用户
        // 因为 root 可能是通过 su/sudo 切换的，不是真正的控制台登录用户
        if (isRunningAsRoot) {
            // 找到非 root 用户，立即返回（这是最可能的真实控制台用户）
            if (username != "root") {
                fclose(utmp_file);
                lastError.clear();
                return UserInfo(username);
            }
            // 如果是 root，先记录下来作为备选
            if (!foundUser.valid) {
                foundUser = UserInfo(username);
            }
        } else {
            // 普通用户，返回第一个匹配的控制台用户
            fclose(utmp_file);
            lastError.clear();
            return UserInfo(username);
        }
    }

    fclose(utmp_file);

    // 如果找到用户（可能是 root 作为备选）
    if (foundUser.valid) {
        lastError.clear();
        return foundUser;
    }

    lastError = "No active console user session found in utmp";
    return UserInfo();
}

// 方法4: 回退到 getuid()（获取当前进程用户）
UserLoginDetector::UserInfo UserLoginDetector::getCurrentUser_Fallback() {
    uid_t uid = getuid();
    errno = 0;  // 清除错误状态
    struct passwd *pw = getpwuid(uid);

    if (pw != nullptr && pw->pw_name != nullptr && strlen(pw->pw_name) > 0) {
        lastError.clear();
        return UserInfo(std::string(pw->pw_name));
    } else {
        if (pw == nullptr) {
            if (errno != 0) {
                lastError = "getpwuid(" + std::to_string(uid) + ") failed: " + strerror(errno);
            } else {
                lastError = "getpwuid(" + std::to_string(uid) + ") returned NULL (user not found)";
            }
        } else {
            lastError = "getpwuid returned NULL pw_name";
        }
        std::cerr << "[Fallback] " << lastError << std::endl;
        return UserInfo();
    }
}

// 方法5: 通过 /dev/console 设备所有者检测当前控制台用户（不依赖systemd）
UserLoginDetector::UserInfo UserLoginDetector::getCurrentUser_ConsoleDevice() {
    struct stat st;

    // 打开 /dev/console 设备的元数据
    if (stat("/dev/console", &st) == 0) {
        struct passwd *pw = getpwuid(st.st_uid);

        if (pw != nullptr && pw->pw_name != nullptr && strlen(pw->pw_name) > 0) {
            // 在 root 权限下，优先返回非 root 用户
            bool isRunningAsRoot = (getuid() == 0);
            if (isRunningAsRoot && std::string(pw->pw_name) == "root") {
                lastError = "/dev/console owned by root, skipping in root context";
                return UserInfo();
            }

            lastError.clear();
            return UserInfo(std::string(pw->pw_name));
        } else {
            lastError = "getpwuid failed for /dev/console owner: " + std::to_string(st.st_uid);
        }
    } else {
        lastError = "Failed to stat /dev/console: " + std::string(strerror(errno));
    }

    return UserInfo();
}

// 方法6: 通过 /proc/self/fd/0 所有者检测当前用户（标准输入）
UserLoginDetector::UserInfo UserLoginDetector::getCurrentUser_ProcFd() {
    struct stat st;

    // stat 标准输入（文件描述符0）
    if (fstat(0, &st) == 0) {
        struct passwd *pw = getpwuid(st.st_uid);

        if (pw != nullptr && pw->pw_name != nullptr && strlen(pw->pw_name) > 0) {
            lastError.clear();
            return UserInfo(std::string(pw->pw_name));
        } else {
            lastError = "getpwuid failed for fd0 owner: " + std::to_string(st.st_uid);
        }
    } else {
        lastError = "Failed to fstat fd 0: " + std::string(strerror(errno));
    }

    return UserInfo();
}

// 方法7: 通过 XDG_RUNTIME_DIR 环境变量检测当前用户（图形界面）
UserLoginDetector::UserInfo UserLoginDetector::getCurrentUser_XdgRuntime() {
    const char *xdg_runtime_dir = getenv("XDG_RUNTIME_DIR");

    if (xdg_runtime_dir != nullptr && strlen(xdg_runtime_dir) > 0) {
        // XDG_RUNTIME_DIR 通常是 /run/user/<uid>
        // 提取路径中的 UID
        std::string path(xdg_runtime_dir);

        // 查找最后一个 '/' 后面的内容
        size_t last_slash = path.rfind('/');
        if (last_slash != std::string::npos && last_slash + 1 < path.length()) {
            std::string uid_str = path.substr(last_slash + 1);

            try {
                uid_t uid = std::stoi(uid_str);
                struct passwd *pw = getpwuid(uid);

                if (pw != nullptr && pw->pw_name != nullptr && strlen(pw->pw_name) > 0) {
                    lastError.clear();
                    return UserInfo(std::string(pw->pw_name));
                } else {
                    lastError = "getpwuid failed for XDG_RUNTIME_DIR uid: " + uid_str;
                }
            } catch (...) {
                lastError = "Failed to parse UID from XDG_RUNTIME_DIR: " + uid_str;
            }
        } else {
            lastError = "Invalid XDG_RUNTIME_DIR format: " + path;
        }
    } else {
        lastError = "XDG_RUNTIME_DIR environment variable not set";
    }

    return UserInfo();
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
