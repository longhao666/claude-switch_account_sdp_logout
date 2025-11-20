# 用户登录检测规范

## ADDED Requirements

### Requirement: 当前用户检测
系统 SHALL 提供一种机制来检测并检索 Windows 和 Linux 平台上当前登录的系统用户信息。

#### Scenario: 在 Windows 上检索当前用户
- **WHEN** 应用程序在 Windows 系统上调用 `getCurrentUser()`
- **THEN** 系统返回包含当前 Windows 用户名的 UserInfo 结构
- **AND** 操作在 100 毫秒内完成

#### Scenario: 在 Linux 上检索当前用户
- **WHEN** 应用程序在 Linux 系统上调用 `getCurrentUser()`
- **THEN** 系统返回包含当前 Linux 用户名的 UserInfo 结构
- **AND** 操作在 100 毫秒内完成

#### Scenario: 处理用户信息不可用时的错误
- **WHEN** 应用程序调用 `getCurrentUser()` 且无法检索用户信息
- **THEN** 系统返回空的 UserInfo 结构或抛出适当的异常
- **AND** 错误消息被记录到 stderr

### Requirement: 用户变化监控
系统 SHALL 提供一种机制来持续监控登录用户的变化，并在检测到用户变化时通知应用程序。

#### Scenario: 开始监控用户变化
- **WHEN** 应用程序使用回调函数和轮询间隔调用 `startMonitoring()`
- **THEN** 系统启动一个后台线程，定期检查当前用户
- **AND** 应用程序继续执行而不阻塞

#### Scenario: 检测用户变化
- **WHEN** 监控处于活动状态且当前用户从用户 A 更改为用户 B
- **THEN** 系统使用旧的 UserInfo（用户 A）和新的 UserInfo（用户 B）调用已注册的回调函数
- **AND** 回调在实际用户变化发生后的一个轮询间隔内被调用

#### Scenario: 停止监控
- **WHEN** 应用程序调用 `stopMonitoring()`
- **THEN** 后台监控线程干净地终止
- **AND** 不再调用任何回调

### Requirement: 跨平台编译
系统 SHALL 使用标准 C++ 编译器在 Windows 和 Linux 平台上正确编译和执行。

#### Scenario: 在 Windows 上使用 MSVC 编译
- **WHEN** 使用 Windows 上的 Microsoft Visual C++ 编译器编译源代码
- **THEN** 编译成功且没有错误
- **AND** 可执行文件正确检测 Windows 用户

#### Scenario: 在 Windows 上使用 MinGW 编译
- **WHEN** 使用 Windows 上的 MinGW-GCC 编译源代码
- **THEN** 编译成功且没有错误
- **AND** 可执行文件正确检测 Windows 用户

#### Scenario: 在 Linux 上使用 GCC 编译
- **WHEN** 使用 Linux 系统上的 GCC 编译源代码
- **THEN** 编译成功且没有错误
- **AND** 可执行文件正确检测 Linux 用户

#### Scenario: 在 Linux 上使用 Clang 编译
- **WHEN** 使用 Linux 系统上的 Clang 编译源代码
- **THEN** 编译成功且没有错误
- **AND** 可执行文件正确检测 Linux 用户

### Requirement: 平台特定实现隔离
系统 SHALL 使用条件编译来隔离平台特定的代码，同时保持统一的公共 API。

#### Scenario: 在 Windows 上仅包含 Windows 实现
- **WHEN** 代码在 Windows 上编译
- **THEN** 二进制文件中仅包含 Windows 特定的 API 调用
- **AND** Linux 特定的代码通过预处理器指令被排除

#### Scenario: 在 Linux 上仅包含 Linux 实现
- **WHEN** 代码在 Linux 上编译
- **THEN** 二进制文件中仅包含 Linux 特定的系统调用
- **AND** Windows 特定的代码通过预处理器指令被排除

### Requirement: 演示应用程序
系统 SHALL 包含一个 main 函数，演示用户登录检测和变化监控功能。

#### Scenario: 演示当前用户检索
- **WHEN** 执行 main 函数
- **THEN** 它将当前登录的用户名显示到 stdout
- **AND** 如果检索到用户信息则成功退出

#### Scenario: 演示持续监控
- **WHEN** main 函数启动用户变化监控
- **THEN** 它持续显示显示当前用户的心跳消息
- **AND** 每当用户变化时打印通知消息
- **AND** 继续监控直到手动终止（Ctrl+C）

### Requirement: 线程安全
系统 SHALL 确保对监控状态的并发访问是线程安全的。

#### Scenario: 安全的线程启动和停止
- **WHEN** 调用 `startMonitoring()` 后跟 `stopMonitoring()`
- **THEN** 监控线程终止时没有竞争条件或未定义的行为
- **AND** 不发生内存泄漏

#### Scenario: 防止多个并发监控线程
- **WHEN** 在监控已经处于活动状态时调用 `startMonitoring()`
- **THEN** 系统忽略第二次调用或首先停止先前的线程
- **AND** 在任何时候只有一个监控线程处于活动状态

### Requirement: 可配置的轮询间隔
系统 SHALL 允许配置用户变化检测的轮询间隔。

#### Scenario: 使用默认轮询间隔
- **WHEN** 调用 `startMonitoring()` 而不指定轮询间隔
- **THEN** 系统使用默认间隔 1000 毫秒

#### Scenario: 使用自定义轮询间隔
- **WHEN** 调用 `startMonitoring()` 并指定自定义间隔为 500 毫秒
- **THEN** 系统每 500 毫秒检查一次用户变化
- **AND** 在发生后的 500 毫秒内检测到变化

### Requirement: 错误处理和日志记录
系统 SHALL 优雅地处理错误并提供适当的错误信息。

#### Scenario: 在 Windows API 失败时记录错误
- **WHEN** Windows API 调用失败（例如，`GetUserName()` 返回 FALSE）
- **THEN** 系统将包含 Windows 错误代码的错误消息记录到 stderr
- **AND** 适当地返回空的 UserInfo 或抛出异常

#### Scenario: 在 Linux 系统调用失败时记录错误
- **WHEN** Linux 系统调用失败（例如，`getpwuid()` 返回 NULL）
- **THEN** 系统将包含 errno 值的错误消息记录到 stderr
- **AND** 适当地返回空的 UserInfo 或抛出异常
