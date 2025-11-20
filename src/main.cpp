#include "UserLoginDetector.h"
#include <iostream>
#include <csignal>
#include <atomic>

// 全局标志用于优雅关闭
std::atomic<bool> running(true);

// 信号处理函数
void signalHandler(int signal) {
    std::cout << "\n接收到信号 " << signal << ",正在关闭..." << std::endl;
    running = false;
}

// 用户变化回调函数
void onUserChange(const UserLoginDetector::UserInfo& oldUser, const UserLoginDetector::UserInfo& newUser) {
    std::cout << "\n==================================" << std::endl;
    std::cout << "检测到用户变化!" << std::endl;
    std::cout << "旧用户: " << (oldUser.valid ? oldUser.username : "(无效)") << std::endl;
    std::cout << "新用户: " << (newUser.valid ? newUser.username : "(无效)") << std::endl;
    std::cout << "==================================" << std::endl;
}

int main() {
    std::cout << "==================================" << std::endl;
    std::cout << "用户登录检测器 演示程序" << std::endl;
    std::cout << "==================================" << std::endl;

    // 设置信号处理
    signal(SIGINT, signalHandler);
    signal(SIGTERM, signalHandler);

    // 创建检测器实例
    UserLoginDetector detector;

    // 显示当前用户
    std::cout << "\n正在检测当前登录用户..." << std::endl;
    UserLoginDetector::UserInfo currentUser = detector.getCurrentUser();

    if (currentUser.valid) {
        std::cout << "当前用户: " << currentUser.username << std::endl;
    } else {
        std::cerr << "无法检测当前用户!" << std::endl;
        std::cerr << "错误: " << detector.getLastError() << std::endl;
        return 1;
    }

    // 开始监控
    std::cout << "\n开始监控用户变化..." << std::endl;
    std::cout << "轮询间隔: 1000ms" << std::endl;
    std::cout << "按 Ctrl+C 停止监控" << std::endl;
    std::cout << "----------------------------------" << std::endl;

    detector.startMonitoring(onUserChange, 1000);

    // 主循环 - 显示心跳
    int heartbeatCount = 0;
    while (running) {
        std::this_thread::sleep_for(std::chrono::seconds(5));

        if (running) {
            heartbeatCount++;
            std::cout << "[心跳 " << heartbeatCount << "] 监控运行中... (当前用户: "
                      << detector.getCurrentUser().username << ")" << std::endl;
        }
    }

    // 停止监控
    std::cout << "\n停止监控..." << std::endl;
    detector.stopMonitoring();

    std::cout << "程序已退出。" << std::endl;
    return 0;
}
