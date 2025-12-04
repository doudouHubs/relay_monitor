#define WIN32_LEAN_AND_MEAN
#define UNICODE
#define _UNICODE
#include <windows.h>
#include <windowsx.h>
#include <winhttp.h>
#include <shellapi.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

// 定义 min 宏
#ifndef min
#define min(a,b) ((a) < (b) ? (a) : (b))
#endif

#pragma comment(lib, "winhttp.lib")

// ===== 常量定义 =====
#define APP_VERSION L"1.0.3"
#define WM_TRAYICON (WM_USER + 1)
#define WM_CHECK_STATUS (WM_USER + 2)  // 异步检查状态消息
#define ID_TIMER 1

// 缓冲区大小常量
#define MAX_TOOLTIP_LEN 256
#define MAX_URL_LEN 512
#define MAX_JSON_BUFFER 65536  // 64KB
#define MAX_ERROR_MSG 512
#define MAX_CONFIG_LINE 512
#define MAX_CONFIG_KEY 64
#define MAX_CONFIG_VALUE 256

// 菜单项 ID
#define MENU_CHECK_NOW 1001
#define MENU_AUTO_START 1002
#define MENU_EXIT 1003

// JSON 解析目标 channel（API 返回的 JSON 中的 channel 字段）
#define TARGET_CHANNEL "vip5"

// ===== 配置结构体 =====
typedef struct {
    // API 配置
    wchar_t api_url[MAX_URL_LEN];           // API 基础 URL（域名）
    wchar_t api_provider[64];                // provider 参数
    wchar_t api_service[64];                 // service 参数
    wchar_t api_full_path[MAX_URL_LEN];     // 完整的 API 路径（包含参数）

    // 监控配置
    int poll_interval;                       // 轮询间隔（毫秒）

    // HTTP 配置
    int http_connect_timeout;                // 连接超时（毫秒）
    int http_send_timeout;                   // 发送超时（毫秒）
    int http_receive_timeout;                // 接收超时（毫秒）
    DWORD http_max_response_size;            // 最大响应大小（字节）

    // 显示配置
    wchar_t display_app_title[128];          // 应用标题
    wchar_t display_init_text[128];          // 初始化文本
    wchar_t display_connecting_text[128];    // 连接中文本
    wchar_t display_network_error_text[256]; // 网络错误文本
} AppConfig;

// ===== 全局变量 =====
HINSTANCE g_hInstance = NULL;
HWND g_hWnd = NULL;
NOTIFYICONDATAW g_nid = {0};
HICON g_hIconConnected = NULL;
HICON g_hIconDisconnected = NULL;
int g_lastStatus = -1;  // -1: 初始状态, 0: 断开, 1: 连接
wchar_t g_tooltip[MAX_TOOLTIP_LEN] = L"RelayPulse Monitor - 初始化...";
CRITICAL_SECTION g_CriticalSection;  // 保护全局状态
HANDLE g_hCheckThread = NULL;  // 检查线程句柄
AppConfig g_config = {0};  // 全局配置

// ===== 函数声明 =====
LRESULT CALLBACK WndProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam);
BOOL InitApplication(HINSTANCE hInstance);
BOOL InitInstance(HINSTANCE hInstance, int nCmdShow);
void CreateTrayIcon();
void UpdateTrayIcon(int status);
void UpdateTooltip(const wchar_t* status, int latency, time_t timestamp);
void ShowNotification(const wchar_t* title, const wchar_t* message);
DWORD WINAPI FetchAPIStatusThread(LPVOID lpParam);
int FetchAPIStatus();
char* WinHttpRequest(const wchar_t* hostname, const wchar_t* path, INTERNET_PORT port);
int ParseJSONForVip5Status(const char* json, int* out_latency, time_t* out_timestamp);
void SetAutoStart(BOOL enable);
BOOL IsAutoStartEnabled();
void Cleanup();
void LogError(const wchar_t* format, ...);
BOOL LoadConfig(const wchar_t* configPath, AppConfig* config);
void SetDefaultConfig(AppConfig* config);
void BuildAPIPath(AppConfig* config);

// ===== 主函数 =====
int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPWSTR lpCmdLine, int nCmdShow)
{
    MSG msg;

    // 初始化全局实例句柄
    g_hInstance = hInstance;

    // 初始化临界区
    InitializeCriticalSection(&g_CriticalSection);

    // 加载配置文件
    wchar_t configPath[MAX_PATH];
    GetModuleFileNameW(NULL, configPath, MAX_PATH);
    wchar_t* lastSlash = wcsrchr(configPath, L'\\');
    if (lastSlash) {
        *(lastSlash + 1) = L'\0';
        wcscat_s(configPath, MAX_PATH, L"config.yaml");
    }

    if (!LoadConfig(configPath, &g_config))
    {
        // 加载失败，使用默认配置
        LogError(L"Failed to load config from %s, using defaults", configPath);
        SetDefaultConfig(&g_config);
    }

    // 构建完整的 API 路径
    BuildAPIPath(&g_config);

    // 初始化应用程序
    if (!InitApplication(hInstance))
    {
        MessageBoxW(NULL, L"初始化应用程序失败", L"错误", MB_ICONERROR);
        return 1;
    }

    // 创建主窗口实例
    if (!InitInstance(hInstance, SW_HIDE))
    {
        MessageBoxW(NULL, L"创建窗口实例失败", L"错误", MB_ICONERROR);
        return 1;
    }

    // 创建托盘图标
    CreateTrayIcon();

    // 设置定时器，使用配置的轮询间隔
    SetTimer(g_hWnd, ID_TIMER, g_config.poll_interval, NULL);

    // 立即执行一次检查（发送消息触发异步检查）
    PostMessage(g_hWnd, WM_CHECK_STATUS, 0, 0);

    // 主消息循环
    while (GetMessage(&msg, NULL, 0, 0))
    {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }

    Cleanup();
    return (int)msg.wParam;
}

// ===== 窗口过程函数 =====
LRESULT CALLBACK WndProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam)
{
    switch (message)
    {
        case WM_CREATE:
            // 加载图标资源（使用系统图标）
            g_hIconConnected = LoadIcon(NULL, IDI_APPLICATION);
            g_hIconDisconnected = LoadIcon(NULL, IDI_EXCLAMATION);

            if (!g_hIconConnected || !g_hIconDisconnected)
            {
                LogError(L"LoadIcon failed");
                // 使用默认图标作为后备
                g_hIconConnected = LoadIcon(NULL, IDI_INFORMATION);
                g_hIconDisconnected = LoadIcon(NULL, IDI_WARNING);
            }
            break;

        case WM_TIMER:
            if (wParam == ID_TIMER)
            {
                // 发送异步检查消息而不是直接调用
                PostMessage(hWnd, WM_CHECK_STATUS, 0, 0);
            }
            break;

        case WM_CHECK_STATUS:
            // 创建工作线程执行 HTTP 请求
            if (g_hCheckThread == NULL || WaitForSingleObject(g_hCheckThread, 0) == WAIT_OBJECT_0)
            {
                // 上一个线程已完成或不存在，创建新线程
                if (g_hCheckThread != NULL)
                {
                    CloseHandle(g_hCheckThread);
                }

                g_hCheckThread = CreateThread(NULL, 0, FetchAPIStatusThread, hWnd, 0, NULL);
                if (g_hCheckThread == NULL)
                {
                    LogError(L"CreateThread failed: %lu", GetLastError());
                }
            }
            break;

        case WM_TRAYICON:
            if (lParam == WM_RBUTTONUP)
            {
                // 显示右键菜单
                HMENU hMenu = CreatePopupMenu();
                if (!hMenu)
                {
                    LogError(L"CreatePopupMenu failed");
                    break;
                }

                AppendMenuW(hMenu, MF_STRING, MENU_CHECK_NOW, L"立即检查");
                AppendMenuW(hMenu, MF_SEPARATOR, 0, NULL);
                AppendMenuW(hMenu, MF_STRING, MENU_AUTO_START, L"开机自启动");
                AppendMenuW(hMenu, MF_SEPARATOR, 0, NULL);
                AppendMenuW(hMenu, MF_STRING, MENU_EXIT, L"退出");

                // 检查当前是否已设置开机自启动
                if (IsAutoStartEnabled())
                {
                    CheckMenuItem(hMenu, MENU_AUTO_START, MF_BYCOMMAND | MF_CHECKED);
                }

                POINT pt;
                GetCursorPos(&pt);
                SetForegroundWindow(hWnd);
                TrackPopupMenu(hMenu, TPM_RIGHTBUTTON, pt.x, pt.y, 0, hWnd, NULL);
                DestroyMenu(hMenu);
            }
            else if (lParam == WM_LBUTTONDBLCLK)
            {
                // 双击托盘图标显示信息
                wchar_t info[512];
                EnterCriticalSection(&g_CriticalSection);
                _snwprintf_s(info, 512, _TRUNCATE,
                           L"RelayPulse Monitor v%s\n\n%s\n\n右键菜单可进行更多操作",
                           APP_VERSION, g_tooltip);
                LeaveCriticalSection(&g_CriticalSection);

                MessageBoxW(hWnd, info, L"状态信息", MB_OK | MB_ICONINFORMATION);
            }
            break;

        case WM_COMMAND:
            if (LOWORD(wParam) == MENU_CHECK_NOW)
            {
                // 立即检查
                PostMessage(hWnd, WM_CHECK_STATUS, 0, 0);
            }
            else if (LOWORD(wParam) == MENU_AUTO_START)
            {
                // 切换自启动状态
                BOOL enabled = IsAutoStartEnabled();
                SetAutoStart(!enabled);

                const wchar_t* msg = enabled ? L"已禁用开机自启动" : L"已启用开机自启动";
                MessageBoxW(hWnd, msg, L"提示", MB_OK | MB_ICONINFORMATION);
            }
            else if (LOWORD(wParam) == MENU_EXIT)
            {
                DestroyWindow(hWnd);
            }
            break;

        case WM_DESTROY:
            // 停止定时器
            KillTimer(hWnd, ID_TIMER);

            // 等待工作线程结束
            if (g_hCheckThread != NULL)
            {
                WaitForSingleObject(g_hCheckThread, 2000);  // 最多等待 2 秒
                CloseHandle(g_hCheckThread);
                g_hCheckThread = NULL;
            }

            // 移除托盘图标
            Shell_NotifyIconW(NIM_DELETE, &g_nid);
            PostQuitMessage(0);
            break;

        default:
            return DefWindowProc(hWnd, message, wParam, lParam);
    }
    return 0;
}

// ===== 初始化应用程序 =====
BOOL InitApplication(HINSTANCE hInstance)
{
    WNDCLASSEXW wcex = {0};

    wcex.cbSize = sizeof(WNDCLASSEXW);
    wcex.style = CS_HREDRAW | CS_VREDRAW;
    wcex.lpfnWndProc = WndProc;
    wcex.cbClsExtra = 0;
    wcex.cbWndExtra = 0;
    wcex.hInstance = hInstance;
    wcex.hIcon = LoadIcon(NULL, IDI_APPLICATION);
    wcex.hCursor = LoadCursor(NULL, IDC_ARROW);
    wcex.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    wcex.lpszMenuName = NULL;
    wcex.lpszClassName = L"RelayPulseMonitor";
    wcex.hIconSm = LoadIcon(NULL, IDI_APPLICATION);

    if (!RegisterClassExW(&wcex))
    {
        DWORD err = GetLastError();
        if (err != ERROR_CLASS_ALREADY_EXISTS)
        {
            LogError(L"RegisterClassExW failed: %lu", err);
            return FALSE;
        }
    }

    return TRUE;
}

// ===== 创建窗口实例 =====
BOOL InitInstance(HINSTANCE hInstance, int nCmdShow)
{
    g_hWnd = CreateWindowW(
        L"RelayPulseMonitor",
        L"RelayPulse Monitor",
        WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT, CW_USEDEFAULT,
        300, 200,
        NULL,
        NULL,
        hInstance,
        NULL);

    if (!g_hWnd)
    {
        LogError(L"CreateWindowW failed: %lu", GetLastError());
        return FALSE;
    }

    ShowWindow(g_hWnd, nCmdShow);
    UpdateWindow(g_hWnd);

    return TRUE;
}

// ===== 创建系统托盘图标 =====
void CreateTrayIcon()
{
    memset(&g_nid, 0, sizeof(NOTIFYICONDATAW));
    g_nid.cbSize = sizeof(NOTIFYICONDATAW);
    g_nid.hWnd = g_hWnd;
    g_nid.uID = 100;
    g_nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
    g_nid.uCallbackMessage = WM_TRAYICON;
    g_nid.hIcon = g_hIconDisconnected;

    EnterCriticalSection(&g_CriticalSection);
    wcsncpy_s(g_nid.szTip, 128, g_tooltip, _TRUNCATE);
    LeaveCriticalSection(&g_CriticalSection);

    if (!Shell_NotifyIconW(NIM_ADD, &g_nid))
    {
        LogError(L"Shell_NotifyIconW(NIM_ADD) failed");
    }
}

// ===== 更新托盘图标 =====
void UpdateTrayIcon(int status)
{
    EnterCriticalSection(&g_CriticalSection);

    g_nid.hIcon = (status == 1) ? g_hIconConnected : g_hIconDisconnected;
    g_nid.uFlags = NIF_ICON | NIF_TIP;
    wcsncpy_s(g_nid.szTip, 128, g_tooltip, _TRUNCATE);

    Shell_NotifyIconW(NIM_MODIFY, &g_nid);

    LeaveCriticalSection(&g_CriticalSection);
}

// ===== 更新工具提示 =====
void UpdateTooltip(const wchar_t* status, int latency, time_t timestamp)
{
    wchar_t timeStr[64];
    wchar_t nowStr[64];
    struct tm timeinfo;
    struct tm nowinfo;

    // 数据时间
    if (localtime_s(&timeinfo, &timestamp) == 0)
    {
        wcsftime(timeStr, 64, L"%H:%M:%S", &timeinfo);
    }
    else
    {
        wcscpy_s(timeStr, 64, L"未知");
    }

    // 当前时间
    time_t now = time(NULL);
    if (localtime_s(&nowinfo, &now) == 0)
    {
        wcsftime(nowStr, 64, L"%H:%M:%S", &nowinfo);
    }
    else
    {
        wcscpy_s(nowStr, 64, L"未知");
    }

    EnterCriticalSection(&g_CriticalSection);
    _snwprintf_s(g_tooltip, MAX_TOOLTIP_LEN, _TRUNCATE,
               L"RelayPulse Monitor\n状态: %s\n延迟: %dms\n数据时间: %s\n最后检查: %s",
               status, latency, timeStr, nowStr);
    LeaveCriticalSection(&g_CriticalSection);
}

// ===== 显示气泡通知 =====
void ShowNotification(const wchar_t* title, const wchar_t* message)
{
    NOTIFYICONDATAW nid = {0};
    nid.cbSize = sizeof(NOTIFYICONDATAW);
    nid.hWnd = g_hWnd;
    nid.uID = 100;
    nid.uFlags = NIF_INFO;
    nid.dwInfoFlags = NIIF_INFO;

    wcsncpy_s(nid.szInfoTitle, 64, title, _TRUNCATE);
    wcsncpy_s(nid.szInfo, 256, message, _TRUNCATE);

    Shell_NotifyIconW(NIM_MODIFY, &nid);
}

// ===== 检查自启动状态 =====
BOOL IsAutoStartEnabled()
{
    HKEY hKey;
    BOOL result = FALSE;

    LONG status = RegOpenKeyExW(HKEY_CURRENT_USER,
                               L"Software\\Microsoft\\Windows\\CurrentVersion\\Run",
                               0, KEY_READ, &hKey);
    if (status != ERROR_SUCCESS)
    {
        return FALSE;
    }

    wchar_t exePath[MAX_PATH];
    wchar_t regValue[MAX_PATH];
    DWORD size = sizeof(regValue);

    GetModuleFileNameW(NULL, exePath, MAX_PATH);

    status = RegQueryValueExW(hKey, L"RelayPulseMonitor", NULL, NULL,
                             (LPBYTE)regValue, &size);

    if (status == ERROR_SUCCESS && wcsstr(regValue, exePath) != NULL)
    {
        result = TRUE;
    }

    RegCloseKey(hKey);
    return result;
}

// ===== 设置开机自启动 =====
void SetAutoStart(BOOL enable)
{
    HKEY hKey;
    LONG result = RegOpenKeyExW(HKEY_CURRENT_USER,
                               L"Software\\Microsoft\\Windows\\CurrentVersion\\Run",
                               0, KEY_READ | KEY_WRITE, &hKey);
    if (result != ERROR_SUCCESS)
    {
        LogError(L"RegOpenKeyExW failed: %ld", result);
        MessageBoxW(g_hWnd, L"无法访问注册表，请以管理员身份运行", L"错误", MB_OK | MB_ICONERROR);
        return;
    }

    if (enable)
    {
        wchar_t exePath[MAX_PATH];
        wchar_t cmdLine[MAX_PATH + 10];

        GetModuleFileNameW(NULL, exePath, MAX_PATH);
        _snwprintf_s(cmdLine, MAX_PATH + 10, _TRUNCATE, L"\"%s\"", exePath);

        result = RegSetValueExW(hKey, L"RelayPulseMonitor", 0, REG_SZ,
                               (BYTE*)cmdLine, (DWORD)(wcslen(cmdLine) + 1) * sizeof(wchar_t));
        if (result != ERROR_SUCCESS)
        {
            LogError(L"RegSetValueExW failed: %ld", result);
        }
    }
    else
    {
        result = RegDeleteValueW(hKey, L"RelayPulseMonitor");
        if (result != ERROR_SUCCESS && result != ERROR_FILE_NOT_FOUND)
        {
            LogError(L"RegDeleteValueW failed: %ld", result);
        }
    }

    RegCloseKey(hKey);
}

// ===== 清理资源 =====
void Cleanup()
{
    // 删除临界区
    DeleteCriticalSection(&g_CriticalSection);

    // 不要销毁系统图标（LoadIcon 返回的共享图标）
}

// ===== 错误日志函数 =====
void LogError(const wchar_t* format, ...)
{
    wchar_t buffer[MAX_ERROR_MSG];
    va_list args;

    va_start(args, format);
    _vsnwprintf_s(buffer, MAX_ERROR_MSG, _TRUNCATE, format, args);
    va_end(args);

    // 输出到调试器
    OutputDebugStringW(L"[RelayPulse] ERROR: ");
    OutputDebugStringW(buffer);
    OutputDebugStringW(L"\n");
}

// ===== WinHTTP 请求函数 =====
char* WinHttpRequest(const wchar_t* hostname, const wchar_t* path, INTERNET_PORT port)
{
    HINTERNET hSession = NULL;
    HINTERNET hConnect = NULL;
    HINTERNET hRequest = NULL;
    char* response = NULL;
    DWORD dwSize = 0;
    DWORD dwDownloaded = 0;
    char* buffer = NULL;
    size_t response_len = 0;

    // 创建会话
    hSession = WinHttpOpen(L"RelayPulseMonitor/1.0",
                          WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
                          WINHTTP_NO_PROXY_NAME,
                          WINHTTP_NO_PROXY_BYPASS, 0);
    if (!hSession)
    {
        LogError(L"WinHttpOpen failed: %lu", GetLastError());
        goto cleanup;
    }

    // 设置超时（使用配置的值）
    int timeout = g_config.http_connect_timeout;
    WinHttpSetOption(hSession, WINHTTP_OPTION_CONNECT_TIMEOUT, &timeout, sizeof(timeout));
    timeout = g_config.http_send_timeout;
    WinHttpSetOption(hSession, WINHTTP_OPTION_SEND_TIMEOUT, &timeout, sizeof(timeout));
    timeout = g_config.http_receive_timeout;
    WinHttpSetOption(hSession, WINHTTP_OPTION_RECEIVE_TIMEOUT, &timeout, sizeof(timeout));

    // 创建连接
    hConnect = WinHttpConnect(hSession, hostname, port, 0);
    if (!hConnect)
    {
        LogError(L"WinHttpConnect failed: %lu", GetLastError());
        goto cleanup;
    }

    // 创建请求
    hRequest = WinHttpOpenRequest(hConnect, L"GET", path,
                                  NULL, WINHTTP_NO_REFERER,
                                  WINHTTP_DEFAULT_ACCEPT_TYPES,
                                  WINHTTP_FLAG_SECURE);
    if (!hRequest)
    {
        LogError(L"WinHttpOpenRequest failed: %lu", GetLastError());
        goto cleanup;
    }

    // 发送请求
    if (!WinHttpSendRequest(hRequest, WINHTTP_NO_ADDITIONAL_HEADERS, 0,
                           WINHTTP_NO_REQUEST_DATA, 0, 0, 0))
    {
        LogError(L"WinHttpSendRequest failed: %lu", GetLastError());
        goto cleanup;
    }

    // 接收响应
    if (!WinHttpReceiveResponse(hRequest, NULL))
    {
        LogError(L"WinHttpReceiveResponse failed: %lu", GetLastError());
        goto cleanup;
    }

    // 检查 HTTP 状态码
    DWORD statusCode = 0;
    DWORD statusCodeSize = sizeof(statusCode);
    if (WinHttpQueryHeaders(hRequest,
                           WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                           NULL, &statusCode, &statusCodeSize, NULL))
    {
        if (statusCode != 200)
        {
            LogError(L"HTTP status code: %lu", statusCode);
            goto cleanup;
        }
    }

    // 分配初始响应缓冲区
    response = (char*)malloc(1);
    if (!response)
    {
        LogError(L"malloc failed for response buffer");
        goto cleanup;
    }
    response[0] = '\0';
    response_len = 0;

    // 分配读取缓冲区
    buffer = (char*)malloc(8192);
    if (!buffer)
    {
        LogError(L"malloc failed for read buffer");
        goto cleanup;
    }

    // 读取响应数据
    do
    {
        // 检查可用数据
        if (!WinHttpQueryDataAvailable(hRequest, &dwSize))
        {
            LogError(L"WinHttpQueryDataAvailable failed: %lu", GetLastError());
            free(response);
            response = NULL;
            goto cleanup;
        }

        if (dwSize == 0)
            break;

        // 限制单次读取大小
        DWORD toRead = min(dwSize, 8192);
        memset(buffer, 0, 8192);

        // 读取数据
        if (!WinHttpReadData(hRequest, buffer, toRead, &dwDownloaded))
        {
            LogError(L"WinHttpReadData failed: %lu", GetLastError());
            free(response);
            response = NULL;
            goto cleanup;
        }

        if (dwDownloaded == 0)
            break;

        // 检查响应大小限制（防止内存耗尽）
        if (response_len + dwDownloaded > MAX_JSON_BUFFER)
        {
            LogError(L"Response too large: %zu bytes", response_len + dwDownloaded);
            free(response);
            response = NULL;
            goto cleanup;
        }

        // 扩展响应缓冲区
        char* new_response = (char*)realloc(response, response_len + dwDownloaded + 1);
        if (!new_response)
        {
            LogError(L"realloc failed");
            free(response);
            response = NULL;
            goto cleanup;
        }
        response = new_response;

        // 追加数据
        memcpy(response + response_len, buffer, dwDownloaded);
        response_len += dwDownloaded;
        response[response_len] = '\0';

    } while (dwSize > 0);

cleanup:
    if (buffer) free(buffer);
    if (hRequest) WinHttpCloseHandle(hRequest);
    if (hConnect) WinHttpCloseHandle(hConnect);
    if (hSession) WinHttpCloseHandle(hSession);

    return response;
}

// ===== 简单 JSON 解析器 =====
int ParseJSONForVip5Status(const char* json, int* out_latency, time_t* out_timestamp)
{
    if (!json || strlen(json) < 10)
    {
        LogError(L"Invalid JSON input");
        return -1;
    }

    const char* pos = json;
    int in_data_array = 0;
    int in_vip5_object = 0;
    int in_current_status = 0;
    int brace_depth = 0;
    int found_status = 0;
    int status_value = -1;
    int latency_value = 0;
    time_t timestamp_value = 0;

    // 初始化输出参数
    if (out_latency) *out_latency = 0;
    if (out_timestamp) *out_timestamp = 0;

    while (*pos)
    {
        // 查找 "data": [
        if (!in_data_array && strncmp(pos, "\"data\":", 7) == 0)
        {
            pos += 7;
            while (*pos && *pos != '[') pos++;
            if (*pos == '[')
            {
                in_data_array = 1;
                pos++;
            }
            continue;
        }

        // 在 data 数组中查找 "channel": "vip5"
        if (in_data_array && !in_vip5_object)
        {
            if (strncmp(pos, "\"channel\":", 10) == 0)
            {
                pos += 10;
                // 跳过空白和引号
                while (*pos && (*pos == ' ' || *pos == '\t' || *pos == '\n' || *pos == '\r')) pos++;
                if (*pos == '"')
                {
                    pos++;
                    if (strncmp(pos, TARGET_CHANNEL, strlen(TARGET_CHANNEL)) == 0)
                    {
                        in_vip5_object = 1;
                        brace_depth = 0;
                    }
                }
            }
        }

        // 在 vip5 对象中查找 "current_status"
        if (in_vip5_object && strncmp(pos, "\"current_status\":", 17) == 0)
        {
            pos += 17;
            in_current_status = 1;
        }

        // 在 current_status 对象中查找字段
        if (in_current_status)
        {
            if (strncmp(pos, "\"status\":", 9) == 0)
            {
                pos += 9;
                // 解析数字值
                while (*pos && (*pos < '0' || *pos > '9') && *pos != '-') pos++;
                if (*pos >= '0' && *pos <= '9')
                {
                    status_value = atoi(pos);
                    found_status = 1;
                }
            }
            else if (strncmp(pos, "\"latency\":", 10) == 0)
            {
                pos += 10;
                while (*pos && (*pos < '0' || *pos > '9') && *pos != '-') pos++;
                if (*pos >= '0' && *pos <= '9')
                {
                    latency_value = atoi(pos);
                }
            }
            else if (strncmp(pos, "\"timestamp\":", 12) == 0)
            {
                pos += 12;
                while (*pos && (*pos < '0' || *pos > '9') && *pos != '-') pos++;
                if (*pos >= '0' && *pos <= '9')
                {
                    timestamp_value = (time_t)_atoi64(pos);
                }
            }
        }

        // 处理大括号嵌套
        if (*pos == '{')
        {
            brace_depth++;
        }
        else if (*pos == '}')
        {
            brace_depth--;
            if (in_current_status && brace_depth <= 0)
            {
                in_current_status = 0;
                // 找到完整的 current_status 对象后退出
                if (found_status)
                {
                    break;
                }
            }
        }

        pos++;

        // 防止无限循环（检查是否到达字符串末尾附近）
        if (pos - json > MAX_JSON_BUFFER)
        {
            LogError(L"JSON parsing exceeded buffer limit");
            break;
        }
    }

    // 设置输出参数
    if (found_status)
    {
        if (out_latency) *out_latency = latency_value;
        if (out_timestamp) *out_timestamp = timestamp_value;
        return status_value;
    }

    LogError(L"Failed to find vip5 status in JSON");
    return -1;
}

// ===== 工作线程：获取 API 状态 =====
DWORD WINAPI FetchAPIStatusThread(LPVOID lpParam)
{
    HWND hWnd = (HWND)lpParam;
    int currentStatus = FetchAPIStatus();

    // 检查状态变化
    EnterCriticalSection(&g_CriticalSection);
    int lastStatus = g_lastStatus;
    LeaveCriticalSection(&g_CriticalSection);

    if (currentStatus != -1 && lastStatus != -1 && currentStatus != lastStatus)
    {
        // 状态变化，显示通知
        if (currentStatus == 1)
        {
            ShowNotification(L"RelayPulse 状态变化", L"vip5 已连接");
        }
        else
        {
            ShowNotification(L"RelayPulse 状态变化", L"vip5 已断开");
        }
    }

    // 更新全局状态
    EnterCriticalSection(&g_CriticalSection);
    g_lastStatus = currentStatus;
    LeaveCriticalSection(&g_CriticalSection);

    return 0;
}

// ===== 获取 API 状态的主函数 =====
int FetchAPIStatus()
{
    char* response = NULL;
    int status = -1;
    int latency = 0;
    time_t timestamp = 0;

    response = WinHttpRequest(g_config.api_url, g_config.api_full_path, INTERNET_DEFAULT_HTTPS_PORT);
    if (!response)
    {
        // 网络错误，更新工具提示
        EnterCriticalSection(&g_CriticalSection);
        _snwprintf_s(g_tooltip, MAX_TOOLTIP_LEN, _TRUNCATE, L"%s\n%s",
                    g_config.display_app_title, g_config.display_network_error_text);
        int lastStatus = g_lastStatus;
        LeaveCriticalSection(&g_CriticalSection);

        UpdateTrayIcon(lastStatus == 1 ? 1 : 0);  // 保持当前图标状态
        return -1;
    }

    // 解析 JSON 获取状态、延迟和时间戳
    status = ParseJSONForVip5Status(response, &latency, &timestamp);

    if (status != -1)
    {
        const wchar_t* status_text = (status == 1) ? L"连接" : L"断开";
        UpdateTooltip(status_text, latency, timestamp);
        UpdateTrayIcon(status);
    }
    else
    {
        EnterCriticalSection(&g_CriticalSection);
        wcscpy_s(g_tooltip, MAX_TOOLTIP_LEN, L"RelayPulse Monitor\n解析数据失败");
        int lastStatus = g_lastStatus;
        LeaveCriticalSection(&g_CriticalSection);

        UpdateTrayIcon(lastStatus == 1 ? 1 : 0);
    }

    free(response);
    return status;
}

// ===== 设置默认配置 =====
void SetDefaultConfig(AppConfig* config)
{
    // API 配置
    wcscpy_s(config->api_url, MAX_URL_LEN, L"relaypulse.top");
    wcscpy_s(config->api_provider, 64, L"vip5");
    wcscpy_s(config->api_service, 64, L"relay");

    // 监控配置
    config->poll_interval = 5000;  // 默认 5 秒

    // HTTP 配置
    config->http_connect_timeout = 10000;
    config->http_send_timeout = 10000;
    config->http_receive_timeout = 10000;
    config->http_max_response_size = 10485760;  // 10MB

    // 显示配置
    wcscpy_s(config->display_app_title, 128, L"RelayPulse Monitor");
    wcscpy_s(config->display_init_text, 128, L"初始化...");
    wcscpy_s(config->display_connecting_text, 128, L"正在连接...");
    wcscpy_s(config->display_network_error_text, 256, L"网络错误，请检查连接");
}

// ===== 构建完整的 API 路径 =====
void BuildAPIPath(AppConfig* config)
{
    _snwprintf_s(config->api_full_path, MAX_URL_LEN, _TRUNCATE,
                L"/api/status?provider=%s&service=%s",
                config->api_provider, config->api_service);
}

// ===== 从 YAML 文件加载配置 =====
BOOL LoadConfig(const wchar_t* configPath, AppConfig* config)
{
    FILE* file = NULL;
    errno_t err = _wfopen_s(&file, configPath, L"r, ccs=UTF-8");

    if (err != 0 || !file)
    {
        LogError(L"Failed to open config file: %s", configPath);
        return FALSE;
    }

    // 先设置默认值
    SetDefaultConfig(config);

    wchar_t line[MAX_CONFIG_LINE];
    wchar_t currentSection[MAX_CONFIG_KEY] = L"";

    while (fgetws(line, MAX_CONFIG_LINE, file))
    {
        // 移除换行符
        size_t len = wcslen(line);
        while (len > 0 && (line[len-1] == L'\n' || line[len-1] == L'\r')) {
            line[--len] = L'\0';
        }

        // 跳过空行和注释
        if (len == 0 || line[0] == L'#') {
            continue;
        }

        // 检查是否为顶级 section（不以空格开头，以冒号结尾）
        if (line[0] != L' ' && line[0] != L'\t' && wcsstr(line, L":"))
        {
            wchar_t* colon = wcsstr(line, L":");
            if (colon)
            {
                size_t sectionLen = colon - line;
                if (sectionLen < MAX_CONFIG_KEY)
                {
                    wcsncpy_s(currentSection, MAX_CONFIG_KEY, line, sectionLen);
                    currentSection[sectionLen] = L'\0';
                }
            }
            continue;
        }

        // 解析键值对（以空格或制表符开头）
        if ((line[0] == L' ' || line[0] == L'\t') && wcsstr(line, L":"))
        {
            wchar_t* start = line;
            // 跳过前导空格
            while (*start == L' ' || *start == L'\t') {
                start++;
            }

            wchar_t* colon = wcsstr(start, L":");
            if (!colon) continue;

            // 提取键
            wchar_t key[MAX_CONFIG_KEY];
            size_t keyLen = colon - start;
            if (keyLen >= MAX_CONFIG_KEY) continue;
            wcsncpy_s(key, MAX_CONFIG_KEY, start, keyLen);
            key[keyLen] = L'\0';

            // 提取值（跳过冒号和空格）
            wchar_t* value = colon + 1;
            while (*value == L' ' || *value == L'\t') {
                value++;
            }

            // 根据 section 和 key 设置配置
            if (wcscmp(currentSection, L"api") == 0)
            {
                if (wcscmp(key, L"url") == 0) {
                    // 从 URL 中提取主机名（去掉 https:// 前缀和路径部分）
                    wchar_t* hostStart = value;
                    if (wcsstr(value, L"://")) {
                        hostStart = wcsstr(value, L"://") + 3;
                    }

                    // 查找路径分隔符，只保留主机名
                    wchar_t* pathStart = wcschr(hostStart, L'/');
                    if (pathStart) {
                        // 只复制主机名部分
                        size_t hostLen = pathStart - hostStart;
                        if (hostLen < MAX_URL_LEN) {
                            wcsncpy_s(config->api_url, MAX_URL_LEN, hostStart, hostLen);
                            config->api_url[hostLen] = L'\0';
                        }
                    } else {
                        // 没有路径部分，直接复制
                        wcscpy_s(config->api_url, MAX_URL_LEN, hostStart);
                    }
                }
                else if (wcscmp(key, L"provider") == 0) {
                    wcscpy_s(config->api_provider, 64, value);
                }
                else if (wcscmp(key, L"service") == 0) {
                    wcscpy_s(config->api_service, 64, value);
                }
            }
            else if (wcscmp(currentSection, L"monitor") == 0)
            {
                if (wcscmp(key, L"poll_interval") == 0) {
                    config->poll_interval = _wtoi(value);
                }
            }
            else if (wcscmp(currentSection, L"http") == 0)
            {
                if (wcscmp(key, L"connect_timeout") == 0) {
                    config->http_connect_timeout = _wtoi(value);
                }
                else if (wcscmp(key, L"send_timeout") == 0) {
                    config->http_send_timeout = _wtoi(value);
                }
                else if (wcscmp(key, L"receive_timeout") == 0) {
                    config->http_receive_timeout = _wtoi(value);
                }
                else if (wcscmp(key, L"max_response_size") == 0) {
                    config->http_max_response_size = (DWORD)_wtoi(value);
                }
            }
            else if (wcscmp(currentSection, L"display") == 0)
            {
                if (wcscmp(key, L"app_title") == 0) {
                    wcscpy_s(config->display_app_title, 128, value);
                }
                else if (wcscmp(key, L"init_text") == 0) {
                    wcscpy_s(config->display_init_text, 128, value);
                }
                else if (wcscmp(key, L"connecting_text") == 0) {
                    wcscpy_s(config->display_connecting_text, 128, value);
                }
                else if (wcscmp(key, L"network_error_text") == 0) {
                    wcscpy_s(config->display_network_error_text, 256, value);
                }
            }
        }
    }

    fclose(file);
    return TRUE;
}
