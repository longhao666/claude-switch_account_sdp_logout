# Makefile for UserLoginDetector
# 支持 Windows (MinGW) 和 Linux

# 检测操作系统
ifeq ($(OS),Windows_NT)
    PLATFORM := Windows
    CXX := g++
    LIBS := -ladvapi32 -lwtsapi32  # wtsapi32 用于获取活跃控制台会话用户
    EXE_EXT := .exe
    RM := del /Q
else
    PLATFORM := Linux
    CXX := g++
    LIBS := -lpthread
    # 尝试检测 libsystemd 是否可用
    HAS_SYSTEMD := $(shell pkg-config --exists libsystemd && echo yes)
    ifeq ($(HAS_SYSTEMD),yes)
        LIBS += -lsystemd
        $(info 检测到 libsystemd，启用 systemd-logind 支持)
    else
        $(info 未检测到 libsystemd，使用传统方法)
    endif
    EXE_EXT :=
    RM := rm -f
endif

# 编译器标志
CXXFLAGS := -std=c++11 -Wall -Wextra -I./include
TARGET := user_login_detector$(EXE_EXT)

# 源文件和对象文件
SOURCES := src/UserLoginDetector.cpp src/main.cpp
OBJECTS := $(SOURCES:.cpp=.o)

# 默认目标
all: $(TARGET)

# 链接
$(TARGET): $(OBJECTS)
	@echo "正在链接 $(TARGET) (平台: $(PLATFORM))..."
	$(CXX) $(OBJECTS) -o $(TARGET) $(LIBS)
	@echo "构建完成: $(TARGET)"

# 编译
%.o: %.cpp
	@echo "正在编译 $<..."
	$(CXX) $(CXXFLAGS) -c $< -o $@

# 清理
clean:
ifeq ($(OS),Windows_NT)
	-$(RM) src\*.o $(TARGET) 2>nul
else
	-$(RM) src/*.o $(TARGET)
endif
	@echo "清理完成"

# 运行
run: $(TARGET)
	./$(TARGET)

# 显示信息
info:
	@echo "平台: $(PLATFORM)"
	@echo "编译器: $(CXX)"
	@echo "标志: $(CXXFLAGS)"
	@echo "库: $(LIBS)"
	@echo "目标: $(TARGET)"

.PHONY: all clean run info
