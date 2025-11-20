# 设计文档：改进用户变化检测

## 背景

当前的 `UserLoginDetector` 实现在 `monitorThreadFunc()` 中使用局部变量来跟踪用户状态。虽然这种方法可以工作，但存在以下问题：

1. **状态不持久化**：用户状态只存在于监控线程的局部作用域中
2. **无法查询当前状态**：外部代码无法获取检测器记录的当前用户
3. **潜在的误报**：如果 API 调用暂时失败，可能导致错误的用户变化通知

## 目标 / 非目标

### 目标
- 在类级别持久化当前用户状态
- 只有在用户名真正改变时才触发回调
- 提供 API 查询当前记录的用户
- 保持线程安全
- 保持向后兼容性

### 非目标
- 修改现有的 API 签名
- 改变监控机制（仍使用轮询）
- 添加复杂的状态管理逻辑

## 决策

### 决策 1：使用类成员变量存储当前用户

**选择**：添加 `UserInfo currentUser` 作为类的私有成员变量。

**理由**：
- 状态持久化：用户状态在类的整个生命周期内保持
- 可查询：可以添加公共方法访问当前用户
- 简单直接：无需复杂的状态管理
- 线程安全：可以使用 mutex 保护访问

**考虑的替代方案**：
- **原子指针**：过于复杂，UserInfo 包含 std::string
- **无锁队列**：过度设计，不需要这种复杂度

### 决策 2：使用 std::mutex 保护用户状态

**选择**：使用 `std::mutex` 来同步对 `currentUser` 的访问。

**理由**：
- 简单可靠的线程同步机制
- C++11 标准库支持
- 性能开销可接受（访问频率低）
- 易于理解和维护

**考虑的替代方案**：
- **读写锁**：过于复杂，读写比例不明显
- **原子操作**：无法直接用于 std::string

### 决策 3：添加 getLastKnownUser() 方法

**选择**：提供公共方法查询当前记录的用户。

**理由**：
- 允许外部代码查询当前状态
- 不触发新的 API 调用
- 返回缓存的用户信息
- 有助于调试和状态检查

## 技术架构

### 修改后的类结构

```cpp
class UserLoginDetector {
public:
    // 现有方法...

    /**
     * 获取最后一次记录的用户
     * @return UserInfo 最后一次记录的用户信息
     */
    UserInfo getLastKnownUser() const;

private:
    std::thread monitorThread;
    std::atomic<bool> monitoring;
    mutable std::string lastError;

    // 新增成员
    UserInfo currentUser;           // 当前记录的用户
    mutable std::mutex userMutex;   // 保护 currentUser 的互斥锁
};
```

### 实现逻辑

#### startMonitoring() 修改
```cpp
void startMonitoring(UserChangeCallback callback, int pollIntervalMs) {
    if (monitoring) {
        return;
    }

    // 初始化当前用户
    {
        std::lock_guard<std::mutex> lock(userMutex);
        currentUser = getCurrentUser();
    }

    monitoring = true;
    monitorThread = std::thread(...);
}
```

#### monitorThreadFunc() 修改
```cpp
void monitorThreadFunc(UserChangeCallback callback, int pollIntervalMs) {
    while (monitoring) {
        sleep(...);

        UserInfo newUser = getCurrentUser();
        UserInfo oldUser;

        {
            std::lock_guard<std::mutex> lock(userMutex);
            oldUser = currentUser;

            if (newUser != currentUser) {
                currentUser = newUser;
            }
        }

        // 只有真正变化时才回调
        if (newUser != oldUser && newUser.valid) {
            callback(oldUser, newUser);
        }
    }
}
```

## 风险 / 权衡

### 风险：互斥锁性能开销
- **缓解措施**：访问频率很低，开销可忽略
- **权衡**：简单性和正确性优先于微优化

### 风险：无效用户过滤
- **缓解措施**：只在新用户有效时才触发回调
- **权衡**：避免因 API 暂时失败导致的误报

## 迁移计划

### 向后兼容性
- 现有 API 完全兼容
- 仅增加新方法，不修改现有方法签名
- 现有代码无需修改即可使用新实现

### 升级路径
1. 重新编译使用新头文件
2. 可选：使用新的 `getLastKnownUser()` 方法
3. 无需修改现有回调逻辑
