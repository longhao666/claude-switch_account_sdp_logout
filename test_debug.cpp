#include "UserLoginDetector.h"
#include <iostream>
#include <chrono>
#include <thread>

void printUserInfo(const std::string& method, const UserLoginDetector::UserInfo& user,
                   const std::string& error) {
    std::cout << "[" << method << "] ";
    if (user.valid) {
        std::cout << "用户: " << user.username;
    } else {
        std::cout << "无效 ";
    }
    if (!error.empty()) {
        std::cout << " | 错误: " << error;
    }
    std::cout << std::endl;
}

int main() {
    std::cout << "=============================================" << std::endl;
    std::cout << "用户登录检测器 调试版本" << std::endl;
    std::cout << "=============================================" << std::endl;
    std::cout << std::endl;

    UserLoginDetector detector;

    // 测试 1: 获取当前用户（使用所有方法）
    std::cout << "测试 1: 获取当前登录用户" << std::endl;
    std::cout << "---------------------------------------------" << std::endl;

    auto user = detector.getCurrentUser();
    printUserInfo("最终方法", user, detector.getLastError());
    std::cout << std::endl;

    // 测试 2: 连续检测当前用户变化
    std::cout << "测试 2: 监控用户变化（每 2 秒检测一次）" << std::endl;
    std::cout << "---------------------------------------------" << std::endl;
    std::cout << "启动监控中..." << std::endl;
    std::cout << "请切换用户，观察检测结果是否变化" << std::endl;
    std::cout << std::endl;

    int callbackCount = 0;
    detector.startMonitoring([&callbackCount, &detector](const UserLoginDetector::UserInfo& oldUser,
                                                         const UserLoginDetector::UserInfo& newUser) {
        callbackCount++;
        std::cout << std::endl;
        std::cout << "【检测到用户变化】" << std::endl;
        std::cout << "回调次数: " << callbackCount << std::endl;
        std::cout << "旧用户: " << (oldUser.valid ? oldUser.username : "无") << std::endl;
        std::cout << "新用户: " << (newUser.valid ? newUser.username : "无") << std::endl;
        std::cout << std::endl;
    }, 2000);  // 2秒轮询间隔

    std::cout << "监控已启动，等待用户切换..." << std::endl;
    std::cout << std::endl;

    // 每隔5秒显示一次当前检测状态
    for (int i = 0; i < 60; i++) {
        std::this_thread::sleep_for(std::chrono::seconds(5));

        auto currentUser = detector.getLastKnownUser();
        std::cout << "【状态检查 " << (i+1) << "】";
        if (currentUser.valid) {
            std::cout << " 当前记录用户: " << currentUser.username;
        } else {
            std::cout << " 未记录用户";
        }
        std::cout << " | 回调次数: " << callbackCount << std::endl;

        // 获取系统实际状态
        std::cout << "      系统状态参考:";
        system("who | tr '\\n' '\\t'");
        std::cout << std::endl;

        if (!detector.isMonitoring()) {
            break;
        }
    }

    // 停止监控
    std::cout << std::endl;
    std::cout << "停止监控..." << std::endl;
    detector.stopMonitoring();

    std::cout << std::endl;
    std::cout << "=============================================" << std::endl;
    std::cout << "测试结束" << std::endl;
    std::cout << "总回调次数: " << callbackCount << std::endl;
    std::cout << "=============================================" << std::endl;

    return 0;
}
