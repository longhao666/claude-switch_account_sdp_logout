# user-login-detection Specification

## Purpose
TBD - created by archiving change add-user-login-detector. Update Purpose after archive.
## Requirements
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
系统 SHALL 提供一种机制来持续监控登录用户的变化，并在检测到用户真正改变时通知应用程序。系统 SHALL 记录当前已知的用户状态，并确保只有在用户名实际改变时才触发回调。

#### Scenario: 记录当前用户状态
- **WHEN** 应用程序调用 `startMonitoring()` 启动监控
- **THEN** 系统获取当前登录用户并将其存储在内部状态中
- **AND** 系统使用线程安全机制保护用户状态

#### Scenario: 只在用户真正改变时触发回调
- **WHEN** 监控处于活动状态且系统检测到新的用户
- **THEN** 系统将新用户与当前记录的用户进行比较
- **AND** 只有当用户名不同时才调用回调函数
- **AND** 系统更新内部记录的当前用户状态

#### Scenario: 过滤无效用户变化
- **WHEN** 监控过程中 `getCurrentUser()` 返回无效的用户信息（valid = false）
- **THEN** 系统不触发用户变化回调
- **AND** 系统保持当前记录的有效用户状态不变
- **AND** 错误被记录到 stderr

#### Scenario: 防止重复通知
- **WHEN** 连续两次轮询返回相同的用户名
- **THEN** 系统不触发回调
- **AND** 内部状态保持不变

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

### Requirement: 查询当前记录的用户
系统 SHALL 提供一种机制来查询当前记录的用户状态，而无需触发新的系统 API 调用。

#### Scenario: 获取最后一次记录的用户
- **WHEN** 应用程序调用 `getLastKnownUser()`
- **THEN** 系统返回内部记录的当前用户信息
- **AND** 不触发任何系统 API 调用（如 WTSQuerySessionInformation 或 getpwuid）
- **AND** 返回的信息是线程安全的副本

#### Scenario: 监控启动前查询用户
- **WHEN** 应用程序在调用 `startMonitoring()` 之前调用 `getLastKnownUser()`
- **THEN** 系统返回一个无效的 UserInfo（valid = false）
- **AND** 不抛出异常

### Requirement: 线程安全的用户状态访问
系统 SHALL 确保对内部用户状态的所有访问都是线程安全的。

#### Scenario: 并发访问当前用户状态
- **WHEN** 监控线程正在更新用户状态同时主线程调用 `getLastKnownUser()`
- **THEN** 系统使用互斥锁保护访问
- **AND** 不发生数据竞争
- **AND** 所有操作都返回一致的状态

#### Scenario: 监控停止期间的状态保持
- **WHEN** 应用程序调用 `stopMonitoring()` 后再调用 `getLastKnownUser()`
- **THEN** 系统返回监控停止前最后记录的用户
- **AND** 状态信息保持有效直到下次启动监控

