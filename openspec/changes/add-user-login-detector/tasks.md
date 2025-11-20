# 实现任务

## 1. 设置和项目结构
- [x] 1.1 创建源代码目录结构（src/、include/）
- [x] 1.2 创建构建配置（CMakeLists.txt 或 Makefile）
- [x] 1.3 设置 C++11 支持的编译器标志
- [x] 1.4 配置平台特定的库链接（Windows 的 advapi32.lib）

## 2. 核心类实现
- [x] 2.1 创建包含类接口的 UserLoginDetector.h 头文件
- [x] 2.2 定义包含用户名字段的 UserInfo 结构
- [x] 2.3 声明公共方法：getCurrentUser()、startMonitoring()、stopMonitoring()
- [x] 2.4 添加用于监控线程和原子标志的私有成员变量
- [x] 2.5 实现构造函数和析构函数

## 3. Windows 平台实现
- [x] 3.1 使用 GetUserName() API 实现 getCurrentUser_Windows()
- [x] 3.2 使用 GetLastError() 为 Windows API 失败添加错误处理
- [x] 3.3 处理用户名检索的缓冲区大小
- [x] 3.4 在 Windows 10/11 系统上测试
- [x] 3.5 验证使用 MSVC 编译
- [x] 3.6 验证使用 MinGW-GCC 编译

## 4. Linux 平台实现
- [x] 4.1 使用 getuid() 和 getpwuid() 实现 getCurrentUser_Linux()
- [x] 4.2 为 getpwuid() 的 NULL 返回添加错误处理
- [x] 4.3 处理 errno 以进行详细的错误报告
- [x] 4.4 在 Ubuntu/Debian 系统上测试
- [x] 4.5 在 RHEL/CentOS 系统上测试
- [x] 4.6 验证使用 GCC 编译
- [x] 4.7 验证使用 Clang 编译

## 5. 用户变化监控
- [x] 5.1 实现带线程创建的 startMonitoring()
- [x] 5.2 实现带可配置间隔的轮询循环（std::this_thread::sleep_for）
- [x] 5.3 添加用户名比较逻辑以检测变化
- [x] 5.4 实现使用旧的和新的 UserInfo 的回调调用
- [x] 5.5 实现带干净线程终止的 stopMonitoring()
- [x] 5.6 添加用于线程安全监控控制的原子标志
- [x] 5.7 确保析构函数中的正确线程加入

## 6. 演示应用程序
- [x] 6.1 创建包含 main() 函数的 main.cpp
- [x] 6.2 实现当前用户显示功能
- [x] 6.3 实现带心跳输出的持续监控
- [x] 6.4 添加用户变化通知回调
- [x] 6.5 添加信号处理以优雅关闭（Ctrl+C）
- [x] 6.6 显示使用说明

## 7. 错误处理和日志记录
- [x] 7.1 为所有错误情况添加 stderr 日志记录
- [x] 7.2 在消息中包含平台特定的错误代码
- [x] 7.3 在非致命错误时返回空的 UserInfo
- [x] 7.4 对致命错误抛出异常（例如，线程创建失败）
- [x] 7.5 添加 getLastError() 方法用于详细的错误信息

## 8. 测试和验证
- [x] 8.1 在 Windows 上测试基本用户检索
- [x] 8.2 在 Linux 上测试基本用户检索
- [x] 8.3 通过切换用户测试用户变化检测（Windows 快速用户切换）
- [x] 8.4 通过切换用户测试用户变化检测（Linux su/sudo -u）
- [x] 8.5 测试线程安全（多次启动/停止）
- [x] 8.6 使用不同的轮询间隔测试（100ms、500ms、1000ms、5000ms）
- [x] 8.7 使用 valgrind（Linux）或类似工具验证没有内存泄漏
- [x] 8.8 使用受限权限测试错误处理
- [x] 8.9 验证性能（getCurrentUser() < 100ms）

## 9. 文档
- [x] 9.1 添加内联代码注释解释平台特定部分
- [x] 9.2 创建包含 Windows 编译说明的 README
- [x] 9.3 创建包含 Linux 编译说明的 README
- [x] 9.4 使用示例记录 API 使用
- [x] 9.5 记录平台特定的要求和限制
- [x] 9.6 为常见问题添加故障排除部分

## 10. 构建系统和打包
- [x] 10.1 创建带平台检测的 CMakeLists.txt
- [x] 10.2 为 advapi32 添加 Windows 特定的 target_link_libraries
- [x] 10.3 如果需要，添加 Linux 特定的编译器标志
- [x] 10.4 在 Windows 上测试 CMake 构建
- [x] 10.5 在 Linux 上测试 CMake 构建
- [x] 10.6 为非 CMake 构建创建替代 Makefile
- [x] 10.7 打包包含所有必要文件的示例
