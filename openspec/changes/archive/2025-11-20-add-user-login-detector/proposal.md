# 添加用户登录检测器

## 为什么
系统需要在 Windows 和 Linux 平台上检测当前登录的用户，并实时监控用户变化。这对于需要响应用户会话变化的安全敏感应用程序至关重要，例如当不同用户登录或发生会话切换时自动注销。

## 变更内容
- 添加一个跨平台的 C++ 类 `UserLoginDetector`，为 Windows 和 Linux 提供用户检测抽象
- 使用 Windows API（GetUserName/WTSGetActiveConsoleSessionId）实现 Windows 特定的检测
- 使用系统调用（getuid/getpwuid）实现 Linux 特定的检测
- 提供轮询或监控用户切换的用户变化检测机制
- 包含一个持续监控当前用户并检测变化的 main 函数演示
- 支持在 Windows（MSVC/MinGW）和 Linux（GCC/Clang）上编译

## 影响范围
- 影响的规范：`user-login-detection`（新功能）
- 影响的代码：将创建新的 C++ 实现文件：
  - `UserLoginDetector.h` - 跨平台接口
  - `UserLoginDetector.cpp` - 通用实现
  - 平台特定实现（Windows/Linux）
  - `main.cpp` - 演示应用程序
- 依赖项：Windows API（windows.h、wtsapi32.lib）、Linux 系统头文件（unistd.h、pwd.h）
