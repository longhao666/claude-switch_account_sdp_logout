#include "UserLoginDetector.h"
#include <iostream>
#include <chrono>
#include <thread>

int main() {
    std::cout << "==================================" << std::endl;
    std::cout << "用户登录检测器 改进版测试" << std::endl;
    std::cout << "==================================" << std::endl;

    UserLoginDetector detector;

    // 测试 1: 在监控前获取最后已知用户
    std::cout << "\n测试 1: 在监控前获取最后已知用户" << std::endl;
    auto user = detector.getLastKnownUser();
    if (user.valid) {
        std::cout << "  已知用户: " << user.username << std::endl;
    } else {
        std::cout << "  未记录任何用户 (预期行为)" << std::endl;
    }

    // 测试 2: 获取当前用户
    std::cout << "\n测试 2: 获取当前登录用户" << std::endl;
    user = detector.getCurrentUser();
    if (user.valid) {
        std::cout << "  当前用户: " << user.username << std::endl;
    } else {
        std::cerr << "  错误: " << detector.getLastError() << std::endl;
        return 1;
    }

    // 测试 3: 启动监控并检查记录的用户
    std::cout << "\n测试 3: 启动监控" << std::endl;
    int callbackCount = 0;
    detector.startMonitoring([&callbackCount](const UserLoginDetector::UserInfo& oldUser,
                                                const UserLoginDetector::UserInfo& newUser) {
        callbackCount++;
        std::cout << "  [回调 " << callbackCount << "] 用户变化: "
                  << oldUser.username << " -> " << newUser.username << std::endl;
    }, 500);  // 500ms 轮询间隔

    std::cout << "  监控已启动" << std::endl;

    // 测试 4: 检查启动后记录的用户
    std::cout << "\n测试 4: 检查启动后记录的用户" << std::endl;
    user = detector.getLastKnownUser();
    if (user.valid) {
        std::cout << "  记录的用户: " << user.username << std::endl;
    } else {
        std::cout << "  错误: 未能记录用户" << std::endl;
    }

    // 测试 5: 运行几秒钟，看是否有误报
    std::cout << "\n测试 5: 监控 5 秒，验证没有误报..." << std::endl;
    for (int i = 0; i < 5; i++) {
        std::this_thread::sleep_for(std::chrono::seconds(1));
        std::cout << "  [" << (i+1) << "秒] 回调次数: " << callbackCount << std::endl;
    }

    // 测试 6: 停止监控
    std::cout << "\n测试 6: 停止监控" << std::endl;
    detector.stopMonitoring();
    std::cout << "  监控已停止" << std::endl;

    // 测试 7: 停止后检查记录的用户
    std::cout << "\n测试 7: 停止后检查记录的用户" << std::endl;
    user = detector.getLastKnownUser();
    if (user.valid) {
        std::cout << "  记录的用户: " << user.username << std::endl;
    } else {
        std::cout << "  错误: 未能获取记录的用户" << std::endl;
    }

    // 测试结果
    std::cout << "\n==================================" << std::endl;
    std::cout << "测试结果:" << std::endl;
    std::cout << "  总回调次数: " << callbackCount << std::endl;
    if (callbackCount == 0) {
        std::cout << "  ✓ 没有误报，只在真正用户变化时才回调" << std::endl;
    } else {
        std::cout << "  注意: 有 " << callbackCount << " 次用户变化" << std::endl;
    }
    std::cout << "==================================" << std::endl;

    return 0;
}
