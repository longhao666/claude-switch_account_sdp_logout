cmake_minimum_required(VERSION 3.10)
project(UserLoginDetector VERSION 1.0)

# 设置 C++ 标准
set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# 包含头文件目录
include_directories(${PROJECT_SOURCE_DIR}/include)

# 源文件
set(SOURCES
    src/UserLoginDetector.cpp
    src/main.cpp
)

# 创建可执行文件
add_executable(user_login_detector ${SOURCES})

# 平台特定配置
if(WIN32)
    # Windows 平台需要链接 advapi32 和 wtsapi32 (用于获取活跃控制台会话用户)
    target_link_libraries(user_login_detector advapi32 wtsapi32)

    # 设置 Windows 特定编译选项
    if(MSVC)
        target_compile_options(user_login_detector PRIVATE /W4)
    else()
        # MinGW
        target_compile_options(user_login_detector PRIVATE -Wall -Wextra)
    endif()
else()
    # Linux 平台
    # 需要线程库支持
    find_package(Threads REQUIRED)
    target_link_libraries(user_login_detector Threads::Threads)

    # 设置 Linux 特定编译选项
    target_compile_options(user_login_detector PRIVATE -Wall -Wextra -Wpedantic)
endif()

# 输出信息
message(STATUS "Build type: ${CMAKE_BUILD_TYPE}")
message(STATUS "C++ standard: ${CMAKE_CXX_STANDARD}")
message(STATUS "System: ${CMAKE_SYSTEM_NAME}")
