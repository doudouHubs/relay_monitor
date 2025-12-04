# RelayPulse Monitor

<div align="center">

![Version](https://img.shields.io/badge/version-1.0.3-blue.svg)
![Platform](https://img.shields.io/badge/platform-Windows-lightgrey.svg)
![Language](https://img.shields.io/badge/language-C-orange.svg)
![License](https://img.shields.io/badge/license-MIT-green.svg)

**轻量级 Windows 系统托盘监控工具，用于实时监控 RelayPulse API 连接状态**

[功能特性](#-功能特性) • [快速开始](#-快速开始) • [配置说明](#-配置说明) • [编译构建](#-编译构建) • [常见问题](#-常见问题)

</div>

---

## 📖 简介

RelayPulse Monitor 是一个用纯 C 语言编写的 Windows 系统托盘监控程序，无需安装任何运行时依赖。它通过轮询 RelayPulse API 实时监控指定 channel 的连接状态，并在状态变化时发送 Windows 原生通知。

### 为什么选择 RelayPulse Monitor？

- ✨ **轻量高效** - 仅 178KB，内存占用 < 15MB
- 🔧 **完全可配置** - YAML 配置文件支持自定义所有参数
- 🌐 **零依赖** - 纯 Windows API，无需额外运行时
- 🔔 **原生通知** - 使用 Windows 系统通知，无需第三方库
- 🌍 **完整 Unicode** - 完美支持中文显示

---

## ✨ 功能特性

### 核心功能

- 🔄 **实时监控** - 可配置的轮询间隔（默认 5 秒）
- 📊 **状态显示** - 系统托盘图标实时显示连接状态
- 🔔 **状态通知** - 连接状态变化时自动弹出通知
- ⚙️ **灵活配置** - YAML 配置文件管理所有参数
- 🚀 **开机自启** - 支持设置为开机自动启动

### 托盘功能

右键点击系统托盘图标可以：
- ✅ **立即检查** - 手动触发一次 API 轮询
- 🔁 **开机自启动** - 切换开机自动启动状态
- ❌ **退出程序** - 关闭监控程序

### 状态指示

| 图标状态 | 说明 | Tooltip 信息 |
|---------|------|-------------|
| 🟢 彩色图标 | 连接正常 | 显示延迟和最后更新时间 |
| 🔴 灰色图标 | 连接断开 | 显示断开状态和检查时间 |
| ⚠️ 警告图标 | 网络错误 | 显示错误提示信息 |

---

## 🚀 快速开始

### 系统要求

- **操作系统**: Windows 7 及以上版本
- **网络**: 能够访问 `relaypulse.top` API

### 下载与运行

1. **下载最新版本**
   ```
   下载 output/relay_monitor.exe 和 output/config.yaml
   ```

2. **配置参数**（可选）
   ```yaml
   # 编辑 config.yaml
   api:
     url: https://relaypulse.top/api/status
     provider: vip5          # 修改为你的 provider
     service: relay          # 修改为你的 service

   monitor:
     poll_interval: 5000     # 轮询间隔（毫秒）
   ```

3. **启动程序**
   ```
   双击 relay_monitor.exe
   ```

4. **检查托盘**

   程序会在系统托盘显示图标，右键查看菜单选项。

---

## ⚙️ 配置说明

### 配置文件位置

配置文件 `config.yaml` 必须与 `relay_monitor.exe` 在同一目录。

### 完整配置示例

```yaml
# RelayPulse Monitor 配置文件

# API 配置
api:
  # API 基础 URL（支持完整 URL 或仅主机名）
  url: https://relaypulse.top/api/status
  # 查询参数：provider
  provider: vip5
  # 查询参数：service
  service: relay

# 监控配置
monitor:
  # 轮询间隔（毫秒）
  # 推荐范围：3000-30000（3-30 秒）
  poll_interval: 5000

# HTTP 配置
http:
  # 连接超时（毫秒）
  connect_timeout: 10000
  # 发送超时（毫秒）
  send_timeout: 10000
  # 接收超时（毫秒）
  receive_timeout: 10000
  # 最大响应大小（字节）
  max_response_size: 10485760

# 显示配置
display:
  # 应用标题
  app_title: RelayPulse Monitor
  # 初始化提示文本
  init_text: 初始化...
  # 连接中提示文本
  connecting_text: 正在连接...
  # 网络错误提示
  network_error_text: 网络错误，请检查连接
```

### 配置参数说明

#### API 配置

| 参数 | 类型 | 默认值 | 说明 |
|------|------|--------|------|
| `url` | String | `https://relaypulse.top/api/status` | API 端点 URL，程序会自动提取主机名 |
| `provider` | String | `vip5` | URL 查询参数：`?provider=<value>` |
| `service` | String | `relay` | URL 查询参数：`&service=<value>` |

**API 调用示例**：
```
https://relaypulse.top/api/status?provider=vip5&service=relay
```

#### 监控配置

| 参数 | 类型 | 默认值 | 说明 |
|------|------|--------|------|
| `poll_interval` | Integer | `5000` | 轮询间隔（毫秒）。建议 3000-30000 |

**注意**：轮询间隔过短会增加网络请求频率，建议根据实际需求调整。

#### HTTP 配置

| 参数 | 类型 | 默认值 | 说明 |
|------|------|--------|------|
| `connect_timeout` | Integer | `10000` | 连接超时（毫秒） |
| `send_timeout` | Integer | `10000` | 发送超时（毫秒） |
| `receive_timeout` | Integer | `10000` | 接收超时（毫秒） |
| `max_response_size` | Integer | `10485760` | 最大响应大小（字节，默认 10MB） |

#### 显示配置

| 参数 | 类型 | 默认值 | 说明 |
|------|------|--------|------|
| `app_title` | String | `RelayPulse Monitor` | 应用标题，显示在通知和托盘 |
| `init_text` | String | `初始化...` | 初始化状态提示 |
| `connecting_text` | String | `正在连接...` | 连接中状态提示 |
| `network_error_text` | String | `网络错误，请检查连接` | 网络错误提示 |

---

## 🔨 编译构建

### 前置要求

- **Visual Studio 2019** 或 **2022**（Community/Professional/Enterprise）
- 安装时选择 **"使用 C++ 的桌面开发"** 工作负载

### 编译步骤

#### 方式 1：使用自动化脚本（推荐）

```cmd
双击 build.bat
```

脚本会自动：
1. 检测 Visual Studio 安装
2. 设置编译环境
3. 编译程序
4. 复制配置文件到 `output/` 目录

#### 方式 2：使用 Visual Studio

1. 双击打开 `RelayPulseMonitor.sln`
2. 选择 **Release** 配置 + **x64** 平台
3. 按 `Ctrl+Shift+B` 或点击 **生成** → **生成解决方案**

#### 方式 3：命令行编译

在 **Developer Command Prompt for VS** 中运行：

```cmd
cd /d F:\Tests\relayTest
build.bat
```

### 编译输出

```
output/
├── relay_monitor.exe  (178 KB) - 可执行文件
├── relay_monitor.obj  (30 KB)  - 中间文件（可删除）
└── config.yaml        (748 B)  - 配置文件
```

---

## 📝 使用示例

### 基本使用

```cmd
# 启动程序
cd output
relay_monitor.exe

# 程序会在系统托盘显示图标
# 右键点击图标查看菜单
```

### 自定义配置

```yaml
# config.yaml - 监控其他 channel
api:
  url: https://relaypulse.top/api/status
  provider: custom_provider
  service: custom_service

monitor:
  poll_interval: 10000  # 10 秒轮询一次
```

### 开机自启动

1. 右键点击系统托盘图标
2. 选择 **"开机自启动"**（勾选）
3. 程序会自动添加到注册表启动项

**注册表位置**：
```
HKEY_CURRENT_USER\Software\Microsoft\Windows\CurrentVersion\Run
键名：RelayPulseMonitor
```

---

## 🐛 常见问题

### Q1: 程序启动后没有托盘图标？

**可能原因**：
- 托盘图标被隐藏在 "显示隐藏的图标" 中
- Windows 资源管理器（explorer.exe）未响应

**解决方案**：
1. 点击任务栏右侧的 ▲ 图标查看隐藏的托盘图标
2. 重启 Windows 资源管理器

---

### Q2: 显示 "网络错误，请检查连接"？

**可能原因**：
- 无法访问 API 地址
- 配置文件中的 URL 格式错误
- 防火墙阻止了程序的网络访问

**解决方案**：
1. 检查网络连接：
   ```cmd
   curl https://relaypulse.top/api/status?provider=vip5&service=relay
   ```
2. 验证配置文件中的 `api.url` 格式
3. 在防火墙中允许 `relay_monitor.exe` 访问网络

---

### Q3: 提示 "编译失败：找不到 cl.exe"？

**可能原因**：
- 未安装 Visual Studio
- 未安装 C++ 开发工具

**解决方案**：
1. 安装 Visual Studio 2019 或 2022
2. 在安装程序中勾选 **"使用 C++ 的桌面开发"**
3. 重新运行 `build.bat`

---

### Q4: 如何查看程序日志？

程序使用 `OutputDebugString` 输出日志，可以使用以下工具查看：

1. **DebugView**（推荐）
   - 下载：[Sysinternals DebugView](https://docs.microsoft.com/en-us/sysinternals/downloads/debugview)
   - 运行 DebugView 后启动程序，即可看到日志输出

2. **Visual Studio 调试器**
   - 在 VS 中打开项目并按 F5 调试运行

---

### Q5: 如何完全卸载程序？

```cmd
# 1. 右键托盘图标，点击 "退出"
# 2. 如果设置了开机自启动，取消勾选
# 3. 删除程序目录
rmdir /s /q F:\Tests\relayTest\output

# 4. 手动删除注册表项（如果需要）
reg delete "HKCU\Software\Microsoft\Windows\CurrentVersion\Run" /v RelayPulseMonitor /f
```

---

## 🛠️ 技术架构

### 核心技术栈

- **语言**: C (C99)
- **API**: Windows API (Win32)
- **网络**: WinHTTP
- **UI**: Shell_NotifyIcon (系统托盘)
- **配置**: 手写 YAML 解析器

### 架构设计

```
┌─────────────────────────────────────────┐
│         relay_monitor.exe               │
├─────────────────────────────────────────┤
│  主线程 (UI Thread)                      │
│  ├─ Windows 消息循环                     │
│  ├─ 系统托盘图标管理                     │
│  └─ 定时器 (WM_TIMER)                   │
├─────────────────────────────────────────┤
│  工作线程 (Worker Thread)               │
│  ├─ HTTP 请求 (WinHTTP)                 │
│  ├─ JSON 解析                           │
│  └─ 状态更新                            │
├─────────────────────────────────────────┤
│  配置系统                                │
│  ├─ YAML 解析器                         │
│  ├─ 配置加载/验证                        │
│  └─ 默认值回退                          │
└─────────────────────────────────────────┘
```

### 线程模型

- **主线程**：处理 UI 消息、托盘交互、定时器事件
- **工作线程**：执行 HTTP 请求、JSON 解析（避免阻塞 UI）
- **线程同步**：使用 `CRITICAL_SECTION` 保护共享状态

---

## 📂 项目结构

```
RelayPulse Monitor/
├── README.md                  # 项目说明文档
├── CLAUDE.md                  # 开发文档（技术细节）
├── config.yaml                # 配置文件模板
├── relay_monitor.c            # 主程序源代码（33KB）
├── build.bat                  # 自动化编译脚本
├── RelayPulseMonitor.sln      # Visual Studio 解决方案
├── RelayPulseMonitor.vcxproj  # Visual Studio 项目文件
├── .gitignore                 # Git 忽略配置
├── 编译指南.md                 # 编译详细说明
└── output/                    # 编译输出目录
    ├── relay_monitor.exe      # 可执行文件
    └── config.yaml            # 配置文件
```

---

## 📄 许可证

本项目采用 MIT 许可证。详见 [LICENSE](LICENSE) 文件。

---

## 🤝 贡献指南

欢迎提交 Issue 和 Pull Request！

### 报告 Bug

请在 [Issues](https://github.com/your-repo/relaytest/issues) 中描述：
1. 问题复现步骤
2. 预期行为 vs 实际行为
3. 系统环境（Windows 版本、VS 版本）
4. 配置文件内容
5. 日志输出（使用 DebugView 获取）

### 提交代码

1. Fork 本仓库
2. 创建特性分支 (`git checkout -b feature/AmazingFeature`)
3. 提交更改 (`git commit -m 'Add some AmazingFeature'`)
4. 推送到分支 (`git push origin feature/AmazingFeature`)
5. 创建 Pull Request

---

## 📧 联系方式

- **问题反馈**: [GitHub Issues](https://github.com/your-repo/relaytest/issues)
- **项目主页**: [GitHub Repository](https://github.com/your-repo/relaytest)

---

## 🙏 致谢

- [WinHTTP API](https://docs.microsoft.com/en-us/windows/win32/winhttp/about-winhttp) - Windows HTTP 客户端
- [Shell_NotifyIcon](https://docs.microsoft.com/en-us/windows/win32/api/shellapi/nf-shellapi-shell_notifyiconw) - 系统托盘 API

---

<div align="center">

**⭐ 如果这个项目对你有帮助，请给一个 Star！⭐**

Made with ❤️ by RelayPulse Team

</div>
