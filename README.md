# 用户登录检测器 (UserLoginDetector)

一个跨平台的 C++ 库,用于检测 Windows 和 Linux 系统上当前登录的用户,并实时监控用户变化。

## 功能特性

- ✅ 跨平台支持 (Windows 7+ 和 Linux)
- ✅ 检测当前登录用户
- ✅ 实时监控用户切换
- ✅ 基于线程的异步监控
- ✅ 可配置的轮询间隔
- ✅ 简单易用的 C++ API
- ✅ 无需第三方依赖

## 系统要求

### Windows
- Windows 7 或更高版本
- MSVC (Visual Studio 2015+) 或 MinGW-GCC
- C++11 支持

### Linux
- 主流发行版 (Ubuntu, Debian, RHEL, CentOS 等)
- GCC 4.8+ 或 Clang 3.3+
- C++11 支持

## 快速开始

### 使用 CMake 构建

```bash
# 创建构建目录
mkdir build
cd build

# 配置
cmake ..

# 编译
cmake --build .

# 运行
./user_login_detector        # Linux
user_login_detector.exe       # Windows
```

### 使用 Makefile 构建

```bash
# 编译
make

# 运行
make run

# 清理
make clean
```

### Windows 特定构建

#### 使用 MSVC
```cmd
mkdir build
cd build
cmake .. -G "Visual Studio 16 2019"
cmake --build . --config Release
```

#### 使用 MinGW (CMake)
```cmd
mkdir build
cd build
cmake .. -G "MinGW Makefiles"
cmake --build .
```

#### 使用 MinGW (直接使用 g++)
```cmd
g++ -std=c++11 -I./include src/UserLoginDetector.cpp src/main.cpp -o user_login_detector.exe -ladvapi32 -lwtsapi32
```

### Linux 特定构建

```bash
# 使用 GCC
g++ -std=c++11 -I./include src/UserLoginDetector.cpp src/main.cpp -o user_login_detector -lpthread

# 使用 Clang
clang++ -std=c++11 -I./include src/UserLoginDetector.cpp src/main.cpp -o user_login_detector -lpthread
```

## API 使用示例

### 基本用法 - 获取当前用户

```cpp
#include "UserLoginDetector.h"
#include <iostream>

int main() {
    UserLoginDetector detector;

    // 获取当前用户
    auto user = detector.getCurrentUser();

    if (user.valid) {
        std::cout << "当前用户: " << user.username << std::endl;
    } else {
        std::cerr << "错误: " << detector.getLastError() << std::endl;
    }

    return 0;
}
```

### 高级用法 - 监控用户变化

```cpp
#include "UserLoginDetector.h"
#include <iostream>

void onUserChange(const UserLoginDetector::UserInfo& oldUser,
                  const UserLoginDetector::UserInfo& newUser) {
    std::cout << "用户已从 " << oldUser.username
              << " 切换到 " << newUser.username << std::endl;
}

int main() {
    UserLoginDetector detector;

    // 开始监控,轮询间隔 1000ms
    detector.startMonitoring(onUserChange, 1000);

    // 查询当前记录的用户
    auto user = detector.getLastKnownUser();
    if (user.valid) {
        std::cout << "当前记录的用户: " << user.username << std::endl;
    }

    // 让程序运行一段时间
    std::this_thread::sleep_for(std::chrono::minutes(5));

    // 停止监控
    detector.stopMonitoring();

    return 0;
}
```

### 特性说明

#### 用户状态持久化
- 类内部维护 `currentUser` 成员变量记录当前用户
- 使用 `std::mutex` 保证线程安全访问
- 可通过 `getLastKnownUser()` 查询而无需触发系统 API

#### 智能变化检测
- 只在用户名真正改变时才触发回调
- 自动过滤无效用户（API 暂时失败）
- 避免重复通知和误报

## API 参考

### UserLoginDetector 类

#### 构造函数
```cpp
UserLoginDetector()
```

#### 方法

##### getCurrentUser()
```cpp
UserInfo getCurrentUser()
```
获取当前登录的用户信息。

**返回值**: `UserInfo` 结构,包含用户名和有效标志。

##### startMonitoring()
```cpp
void startMonitoring(UserChangeCallback callback, int pollIntervalMs = 1000)
```
开始监控用户变化。

**参数**:
- `callback`: 用户变化时的回调函数
- `pollIntervalMs`: 轮询间隔(毫秒),默认 1000ms

##### stopMonitoring()
```cpp
void stopMonitoring()
```
停止监控用户变化。

##### isMonitoring()
```cpp
bool isMonitoring() const
```
检查是否正在监控。

**返回值**: `true` 表示正在监控,`false` 表示未监控。

##### getLastError()
```cpp
std::string getLastError() const
```
获取最后一次错误信息。

**返回值**: 错误信息字符串。

##### getLastKnownUser()
```cpp
UserInfo getLastKnownUser() const
```
获取最后一次记录的用户信息，无需触发系统 API 调用。

**返回值**: `UserInfo` 结构，包含最后一次记录的用户信息。

**特性**:
- 线程安全
- 不触发系统 API 调用（如 WTSQuerySessionInformation 或 getpwuid）
- 返回缓存的用户信息
- 如果从未启动监控，返回无效的 UserInfo (valid = false)

### UserInfo 结构

```cpp
struct UserInfo {
    std::string username;  // 用户名
    bool valid;            // 是否有效
}
```

## 平台实现细节

### Windows
- 使用 `WTSGetActiveConsoleSessionId()` 和 `WTSQuerySessionInformation()` API 获取活跃控制台会话用户
- 链接到 `advapi32.lib` 和 `wtsapi32.lib`
- 支持 Windows 7 及以上版本
- **重要**: 获取的是当前活跃控制台会话的用户，而不是进程运行用户

### Linux
- 使用 `utmp` 文件和 `/proc/self/loginuid` 获取活跃控制台会话用户
- 回退到 `getuid()` + `getpwuid()` 获取进程用户
- 使用 POSIX 线程库
- **重要**: 优先获取当前活跃控制台会话的用户，而不是进程运行用户
- 支持所有主流 Linux 发行版

## 性能

- 用户检测操作在 100ms 内完成
- 默认轮询间隔 1000ms,CPU 占用可忽略不计
- 内存占用极小 (< 1MB)

## 错误处理

库提供以下错误处理机制:

1. **非致命错误**: 返回无效的 `UserInfo` (valid = false)
2. **错误日志**: 错误信息输出到 stderr
3. **错误查询**: 使用 `getLastError()` 获取详细错误信息
4. **致命错误**: 抛出异常 (如线程创建失败)

## 故障排除

### Windows

**问题**: 编译时找不到 `windows.h`
```
解决方案: 确保安装了 Windows SDK
```

**问题**: 链接错误 `undefined reference to GetUserName`
```
解决方案: 确保链接了 advapi32.lib
cmake: target_link_libraries(your_app advapi32)
g++: -ladvapi32
```

### Linux

**问题**: 编译时找不到 `<thread>`
```
解决方案: 确保使用 C++11 或更高标准
g++ -std=c++11 ...
```

**问题**: 链接错误 `undefined reference to pthread_create`
```
解决方案: 链接 pthread 库
g++ ... -lpthread
```

## 限制

- 不支持 macOS (未来可能添加)
- 不支持远程桌面或 SSH 会话的用户检测
- 不支持同时多用户会话
- 用户变化检测延迟取决于轮询间隔

## 安全考虑

- 应用程序需要适当的权限才能运行
- Windows: 通常不需要管理员权限
- Linux: 可以检测当前进程用户,检测其他用户可能需要提升权限

## 许可证

本项目仅供学习和研究使用。

## 贡献

欢迎提交问题报告和拉取请求。

## 更新日志

### v1.0.0 (2025)
- 初始版本
- 支持 Windows 和 Linux
- 基本的用户检测和监控功能
