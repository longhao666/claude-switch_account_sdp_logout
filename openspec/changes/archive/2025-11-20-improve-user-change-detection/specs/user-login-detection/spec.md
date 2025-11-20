# user-login-detection 规范增量

## MODIFIED Requirements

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

## ADDED Requirements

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
