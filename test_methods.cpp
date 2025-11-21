#include "UserLoginDetector.h"
#include <iostream>
#include <fstream>
#include <iomanip>
#include <chrono>
#include <ctime>
#include <sstream>
#include <cstdio>
#include <cerrno>
#include <sys/stat.h>
#include <pwd.h>

// 获取当前时间字符串
std::string getCurrentTime() {
    auto now = std::chrono::system_clock::now();
    auto time_t = std::chrono::system_clock::to_time_t(now);
    auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()) % 1000;

    std::stringstream ss;
    ss << std::put_time(std::localtime(&time_t), "%Y-%m-%d %H:%M:%S");
    ss << '.' << std::setfill('0') << std::setw(3) << ms.count();
    return ss.str();
}

// 输出到文件和终端
void logResult(std::ofstream& logFile, const std::string& message) {
    std::string timestamped = "[" + getCurrentTime() + "] " + message;
    std::cout << timestamped << std::endl;
    logFile << timestamped << std::endl;
}

void testMethod(std::ofstream& logFile, UserLoginDetector& detector, const std::string& name,
                UserLoginDetector::UserInfo user, const std::string& error) {
    std::string result = "[" + name + "] ";
    if (user.valid) {
        result += "用户: " + user.username + " (有效)";
    } else {
        result += "无效";
    }
    if (!error.empty()) {
        result += " | 错误: " + error;
    }
    logResult(logFile, result);
}

int main() {
    // 创建日志文件
    std::ofstream logFile("user_detection_test.log", std::ios::app);

    if (!logFile.is_open()) {
        std::cerr << "无法创建日志文件 user_detection_test.log" << std::endl;
        return 1;
    }

    logResult(logFile, "========== 用户检测方法测试开始 ==========");
    logResult(logFile, "测试环境: " + std::string(
        #ifdef _WIN32
            "Windows"
        #else
            #ifdef HAS_SYSTEMD_DBUS
                "Linux (with systemd)"
            #else
                "Linux (no systemd)"
            #endif
        #endif
    ));

    UserLoginDetector detector;

    // 显示当前系统状态
    logResult(logFile, "--- 系统状态 ---");

    #ifndef _WIN32
    // 在Linux上显示额外系统信息
    logResult(logFile, "执行 who 命令:");
    system("who | sed 's/^/[who] /' >> user_detection_test.log 2>&1");

    logResult(logFile, "执行 loginctl list-sessions:");
    system("loginctl list-sessions 2>/dev/null | sed 's/^/[loginctl] /' >> user_detection_test.log 2>&1");

    logResult(logFile, "环境变量:");
    const char* xdg_runtime = getenv("XDG_RUNTIME_DIR");
    if (xdg_runtime) {
        logResult(logFile, "  XDG_RUNTIME_DIR = " + std::string(xdg_runtime));
    } else {
        logResult(logFile, "  XDG_RUNTIME_DIR = (未设置)");
    }

    const char* display = getenv("DISPLAY");
    if (display) {
        logResult(logFile, "  DISPLAY = " + std::string(display));
    } else {
        logResult(logFile, "  DISPLAY = (未设置)");
    }
    #endif

    logResult(logFile, "--- 检测方法测试 ---");

    // 测试 systemd（如果可用）
    #ifdef HAS_SYSTEMD_DBUS
    auto user1 = detector.getCurrentUser_Systemd();
    testMethod(logFile, detector, "systemd", user1, detector.getLastError());
    #else
    logResult(logFile, "[systemd] 不可用 (未编译systemd支持)");
    #endif

    #ifndef _WIN32
    // 测试 loginuid (Linux only)
    auto user2 = detector.getCurrentUser_LoginUid();
    testMethod(logFile, detector, "loginuid", user2, detector.getLastError());

    // 测试 utmp (Linux only)
    auto user3 = detector.getCurrentUser_Utmp();
    testMethod(logFile, detector, "utmp", user3, detector.getLastError());

    // 测试 /dev/console (Linux only)
    auto user4 = detector.getCurrentUser_ConsoleDevice();
    testMethod(logFile, detector, "/dev/console", user4, detector.getLastError());

    // 测试 /proc/self/fd/0 (Linux only)
    auto user5 = detector.getCurrentUser_ProcFd();
    testMethod(logFile, detector, "/proc/self/fd/0", user5, detector.getLastError());

    // 测试 XDG_RUNTIME_DIR (Linux only)
    auto user6 = detector.getCurrentUser_XdgRuntime();
    testMethod(logFile, detector, "XDG_RUNTIME_DIR", user6, detector.getLastError());
    #else
    logResult(logFile, "[Linux方法] Windows系统，跳过Linux专用检测方法");
    #endif

    // 测试最终方法（综合）
    auto user7 = detector.getCurrentUser();
    testMethod(logFile, detector, "最终方法", user7, detector.getLastError());

    // 显示文件权限信息（Linux专用）
    #ifndef _WIN32
    logResult(logFile, "--- 文件权限检查 ---");

    struct stat st;
    if (stat("/dev/console", &st) == 0) {
        logResult(logFile, "/dev/console 设备:");
        logResult(logFile, "  UID: " + std::to_string(st.st_uid));
        logResult(logFile, "  GID: " + std::to_string(st.st_gid));
        logResult(logFile, "  模式: " + std::to_string(st.st_mode));
    } else {
        logResult(logFile, "无法 stat /dev/console: " + std::string(strerror(errno)));
    }

    if (fstat(0, &st) == 0) {
        logResult(logFile, "/proc/self/fd/0 设备:");
        logResult(logFile, "  UID: " + std::to_string(st.st_uid));
        logResult(logFile, "  GID: " + std::to_string(st.st_gid));
        struct passwd *pw = getpwuid(st.st_uid);
        if (pw) {
            logResult(logFile, "  用户名: " + std::string(pw->pw_name));
        }
    } else {
        logResult(logFile, "无法 fstat fd 0: " + std::string(strerror(errno)));
    }
    #endif

    logResult(logFile, "========== 测试完成 ==========");
    logResult(logFile, "日志已保存到: user_detection_test.log");

    logFile.close();

    std::cout << "\n测试完成！所有结果已保存到 user_detection_test.log" << std::endl;
    std::cout << "请查看该文件获取详细测试结果。" << std::endl;

    return 0;
}