# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## 项目概述

RelayPulse Monitor 是一个用纯 C 语言编写的 Windows 系统托盘监控程序，用于监控 RelayPulse API 的连接状态。

**关键特性**：
- 可配置轮询间隔检查 API 状态（默认 5 秒）
- **YAML 配置文件** - 支持自定义 API 参数、超时时间、显示文本等
- 系统托盘图标显示实时状态（连接/断开）
- 状态变化时发送 Windows 原生通知
- 支持开机自启动（通过注册表）
- 无外部依赖，完全使用 Windows SDK
- **完整 Unicode 支持** - 使用 Windows Unicode API（`W` 后缀），避免中文乱码

## 构建与编译

### 推荐方式（自动检测编译器）

```bash
# 在 Developer Command Prompt for VS 中运行
build.bat
```

### 其他构建方式

```bash
# 使用 PowerShell 脚本（自动设置环境变量）
powershell -ExecutionPolicy Bypass -File compile.ps1

# 使用硬编码 VS2019 路径的脚本
simple_build.bat
```

### 手动编译

```bash
# 确保在 Developer Command Prompt for VS 中
cl relay_monitor.c /Fe:relay_monitor.exe /link winhttp.lib user32.lib gdi32.lib /nologo
```

**编译要求**：
- Visual Studio 2019 或更高版本（需要 C 编译器）
- Windows SDK（WinHTTP, Shell API）
- 链接库：winhttp.lib, user32.lib, gdi32.lib

**编译输出**：
- 可执行文件：`output/relay_monitor.exe`
- 配置文件：`output/config.yaml`（自动复制）
- 中间文件：`output/*.obj`

## 核心架构

### 主程序文件

**`relay_monitor.c`** - 完整的监控程序实现
- Windows 消息循环和隐藏窗口（WndProc）
- 系统托盘图标管理（Shell_NotifyIcon API）
- WinHTTP 封装用于 HTTPS 请求
- 手写 JSON 解析器（仅解析必要字段）
- **轻量级 YAML 配置解析器**（支持简单键值对和嵌套结构）
- 定时器驱动的轮询机制（可配置间隔）
- 注册表操作实现开机自启动

**`config.yaml`** - YAML 配置文件
- API 配置（URL、provider、service 参数）
- 监控配置（轮询间隔）
- HTTP 配置（超时时间、最大响应大小）
- 显示配置（应用标题、提示文本）

**`test_api.c`** - API 测试工具
- 用于验证 HTTP 请求是否正常
- 测试 JSON 解析逻辑
- 独立编译和运行

### 关键技术实现

**WinHTTP 请求流程**：
1. `WinHttpOpen()` - 创建会话
2. `WinHttpConnect()` - 连接主机
3. `WinHttpOpenRequest()` - 创建 GET 请求
4. `WinHttpSendRequest()` / `WinHttpReceiveResponse()` - 发送/接收
5. `WinHttpReadData()` - 循环读取响应体

**JSON 解析策略**：
- 不使用第三方库，手写字符串解析
- 仅提取 `data[].channel == "vip5"` 对象的 `current_status.status`
- 同时提取 `latency` 和 `timestamp` 用于工具提示

**内存管理**：
- 所有 `malloc()` 必须有对应的 `free()`
- 使用 `goto cleanup` 模式统一清理资源
- HTTP 响应使用 `realloc()` 动态增长缓冲区

**定时器机制**：
- `SetTimer(g_hWnd, ID_TIMER, g_config.poll_interval, NULL)` 设置可配置的定时器
- `WM_TIMER` 消息触发异步检查消息 `WM_CHECK_STATUS`
- 使用工作线程（`CreateThread`）执行 HTTP 请求，避免阻塞 UI 消息循环
- 使用 `CRITICAL_SECTION` 保护共享状态（`g_lastStatus`、`g_tooltip`）

## 配置文件（config.yaml）

**文件位置**：
- 开发环境：项目根目录 `config.yaml`
- 运行时：与 `relay_monitor.exe` 同目录的 `config.yaml`

**配置结构**：
```yaml
# API 配置
api:
  url: https://relaypulse.top/api/status
  provider: vip5
  service: relay

# 监控配置
monitor:
  poll_interval: 5000  # 轮询间隔（毫秒）

# HTTP 配置
http:
  connect_timeout: 10000
  send_timeout: 10000
  receive_timeout: 10000
  max_response_size: 10485760

# 显示配置
display:
  app_title: RelayPulse Monitor
  init_text: 初始化...
  connecting_text: 正在连接...
  network_error_text: 网络错误，请检查连接
```

**配置加载流程**：
1. 程序启动时，从 `relay_monitor.exe` 所在目录读取 `config.yaml`
2. 如果加载失败，使用硬编码的默认配置
3. 使用内置的轻量级 YAML 解析器（支持注释、嵌套结构、键值对）

**修改配置**：
- 直接编辑 `config.yaml` 文件
- 重启程序使配置生效
- 配置错误时会回退到默认值并记录日志

**默认配置值**：
- API URL: `relaypulse.top`
- Provider: `vip5`
- Service: `relay`
- 轮询间隔: `5000` 毫秒（5 秒）
- HTTP 超时: 各 `10000` 毫秒（10 秒）

## 监控逻辑

**API 端点**（由配置文件指定）：
```
https://{api.url}/api/status?provider={api.provider}&service={api.service}
```

**默认端点示例**：
```
https://relaypulse.top/api/status?provider=vip5&service=relay
```

**监控条件**：
- 仅监控 `channel == "vip5"` 的 `current_status.status`
- `status == 0` → 断开（灰色图标）
- `status == 1` → 连接（彩色图标）

**状态变化检测**：
```c
if (currentStatus != -1 && g_lastStatus != -1 && currentStatus != g_lastStatus) {
    // 显示通知
    ShowNotification(...);
}
g_lastStatus = currentStatus;
```

**错误处理**：
- 网络错误不改变图标状态，更新工具提示为 "网络错误"
- JSON 解析失败返回 `-1`，不触发通知

## 系统托盘交互

**右键菜单**：
- "立即检查" → 触发一次 API 轮询
- "开机自启动" → 切换注册表键值（带勾选标记）
- "退出" → 清理资源并退出

**双击托盘图标**：
- 显示当前状态信息对话框

**工具提示内容**：
```
RelayPulse Monitor
状态: 连接/断开
延迟: 189ms
数据时间: HH:MM:SS
最后检查: HH:MM:SS
```

## 开机自启动实现

**注册表路径**：
```
HKEY_CURRENT_USER\Software\Microsoft\Windows\CurrentVersion\Run
```

**注册表键名**：`RelayPulseMonitor`

**键值内容**：`"C:\Full\Path\To\relay_monitor.exe"`（带引号）

**权限要求**：
- 不需要管理员权限（HKCU）
- 如果访问失败会提示"请以管理员身份运行"

## 常见开发任务

### 编译测试程序

```bash
cl test_api.c /Fe:test_api.exe /link winhttp.lib /nologo
```

### 调试网络请求

运行测试程序查看 API 原始响应：
```bash
test_api.exe
```

### 修改轮询间隔

编辑 `config.yaml` 配置文件：
```yaml
monitor:
  poll_interval: 10000  # 修改为其他值（毫秒），例如 10 秒
```

然后重启程序使配置生效。

**提示**：轮询间隔过短可能导致频繁网络请求，建议设置在 3000-30000 毫秒之间（3-30 秒）。

### 添加新的监控 channel

修改 `ParseJSONForVip5Status()` 函数：
```c
if (strncmp(pos, "vip5", 4) == 0)  // 改为其他 channel 名称
```

## 技术约束与注意事项

**Windows 版本兼容性**：
- 最低要求：Windows 7（Shell_NotifyIcon NIIF_INFO 支持）
- 推荐：Windows 10/11（更好的通知体验）

**内存占用**：
- 预期范围：5-20 MB
- HTTP 响应缓冲区动态分配，API 返回数据通常 2-5 KB

**网络流量**：
- 每 15 秒约 2-5 KB
- 每小时约 480-1200 KB（0.5-1.2 MB）

**已知限制**：
1. 图标资源使用系统图标（IDI_APPLICATION, IDI_EXCLAMATION）而非自定义图标
2. JSON 解析器仅支持简单嵌套结构，不支持复杂 JSON
3. YAML 解析器仅支持简单键值对和一级嵌套，不支持复杂 YAML 特性（数组、多级嵌套、锚点等）
4. 网络超时通过配置文件设置，默认 10 秒
5. 日志仅输出到 DebugView（需要安装 Sysinternals DebugView 查看）

## Unicode 编码说明

**重要**：本程序使用完整的 Unicode API 来支持中文显示。

**技术细节**：
- 编译时定义 `UNICODE` 和 `_UNICODE` 宏
- 入口函数使用 `wWinMain` 而非 `WinMain`
- 所有 Windows API 使用 `W` 后缀（Unicode 版本）：
  - `Shell_NotifyIconW` (而非 `Shell_NotifyIconA`)
  - `MessageBoxW` (而非 `MessageBoxA`)
  - `RegisterClassExW` (而非 `RegisterClassExA`)
- 所有中文字符串使用 `L"..."` 宽字符前缀
- 字符串处理使用宽字符函数（`wcsncpy_s`、`_snwprintf_s` 等）

**为什么不用 ANSI 版本**：
- ANSI 版本（`A` 后缀）在中文 Windows 上使用 GBK 编码
- UTF-8 源文件编译后传给 ANSI API 会导致乱码
- Unicode 版本（`W` 后缀）使用 UTF-16，不受系统代码页影响，更通用

## 代码风格与规范

**命名约定**：
- 全局变量：`g_` 前缀（如 `g_hWnd`, `g_lastStatus`）
- Windows API 类型：UPPER_CASE 或 PascalCase（如 `HWND`, `HINTERNET`）
- 常量宏：UPPER_CASE（如 `WM_TRAYICON`, `POLL_INTERVAL`）

**错误处理模式**：
```c
// 使用 goto cleanup 统一清理
char* WinHttpRequest(const char* url) {
    // 变量声明
    HINTERNET hSession = NULL;

    // 操作代码
    if (!hSession) {
        goto cleanup;
    }

cleanup:
    if (hSession) WinHttpCloseHandle(hSession);
    return response;
}
```

**注释要求**：
- 关键算法必须注释（如 JSON 解析逻辑）
- Windows API 调用无需注释（假设熟悉 Win32）
- 状态变化逻辑必须注释

## 调试技巧

**启用控制台输出**（用于调试）：
```c
// 在 WinMain 中临时启用
AllocConsole();
freopen("CONOUT$", "w", stdout);
printf("Debug: status=%d\n", status);
```

**检查 HTTP 响应**：
```c
// 在 FetchAPIStatus() 中临时添加
printf("Response: %s\n", response);
```

**查看注册表自启动状态**：
```bash
# 在 PowerShell 中运行
Get-ItemProperty -Path "HKCU:\Software\Microsoft\Windows\CurrentVersion\Run" -Name "RelayPulseMonitor"
```

## 文档参考

项目需求详见 `需求分析和计划.md`，包含：
- API 数据结构分析
- 技术选型决策
- 关键挑战和解决方案
- 风险提示
