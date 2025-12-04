// 简单的API测试程序
#include <windows.h>
#include <winhttp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#pragma comment(lib, "winhttp.lib")

// 辅助函数：将多字节字符串转换为宽字符串
wchar_t* MultiByteToWideCharString(const char* str)
{
    if (!str) return NULL;
    
    int len = MultiByteToWideChar(CP_UTF8, 0, str, -1, NULL, 0);
    if (len == 0) return NULL;
    
    wchar_t* wstr = malloc(len * sizeof(wchar_t));
    if (!wstr) return NULL;
    
    MultiByteToWideChar(CP_UTF8, 0, str, -1, wstr, len);
    return wstr;
}

// 简单的HTTP请求测试
int main()
{
    printf("RelayPulse API 测试程序\n");
    printf("=======================\n\n");
    
    const char* url = "https://relaypulse.top/api/status?period=24h&provider=88code&service=cc";
    printf("请求URL: %s\n\n", url);
    
    // 将URL转换为宽字符串
    wchar_t* wurl = MultiByteToWideCharString(url);
    if (!wurl)
    {
        printf("错误: 无法转换URL\n");
        return 1;
    }
    
    // 解析URL
    URL_COMPONENTSW urlComp;
    ZeroMemory(&urlComp, sizeof(urlComp));
    urlComp.dwStructSize = sizeof(urlComp);
    urlComp.dwHostNameLength = 1;
    urlComp.dwUrlPathLength = 1;
    urlComp.dwExtraInfoLength = 1;
    
    if (!WinHttpCrackUrl(wurl, 0, 0, &urlComp))
    {
        printf("错误: 无法解析URL\n");
        free(wurl);
        return 1;
    }
    
    free(wurl);
    
    // 提取主机名和路径
    wchar_t hostname[256];
    wchar_t path[1024];
    wcsncpy(hostname, urlComp.lpszHostName, urlComp.dwHostNameLength);
    hostname[urlComp.dwHostNameLength] = L'\0';
    
    wcsncpy(path, urlComp.lpszUrlPath, urlComp.dwUrlPathLength + urlComp.dwExtraInfoLength);
    path[urlComp.dwUrlPathLength + urlComp.dwExtraInfoLength] = L'\0';
    
    wprintf(L"主机名: %s\n", hostname);
    wprintf(L"路径: %s\n", path);
    printf("端口: %d\n\n", urlComp.nPort);
    
    // 创建会话
    HINTERNET hSession = WinHttpOpen(L"RelayPulseTest/1.0", 
                                     WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
                                     WINHTTP_NO_PROXY_NAME, 
                                     WINHTTP_NO_PROXY_BYPASS, 0);
    if (!hSession)
    {
        printf("错误: 无法创建WinHTTP会话\n");
        return 1;
    }
    
    // 设置超时
    WinHttpSetTimeouts(hSession, 10000, 10000, 10000, 10000);
    
    // 创建连接
    HINTERNET hConnect = WinHttpConnect(hSession, hostname, urlComp.nPort, 0);
    if (!hConnect)
    {
        printf("错误: 无法连接到服务器\n");
        WinHttpCloseHandle(hSession);
        return 1;
    }
    
    // 创建请求
    HINTERNET hRequest = WinHttpOpenRequest(hConnect, L"GET", path,
                                           NULL, WINHTTP_NO_REFERER, 
                                           WINHTTP_DEFAULT_ACCEPT_TYPES, 
                                           WINHTTP_FLAG_SECURE);
    if (!hRequest)
    {
        printf("错误: 无法创建HTTP请求\n");
        WinHttpCloseHandle(hConnect);
        WinHttpCloseHandle(hSession);
        return 1;
    }
    
    printf("正在发送请求...\n");
    
    // 发送请求
    if (!WinHttpSendRequest(hRequest, WINHTTP_NO_ADDITIONAL_HEADERS, 0,
                           WINHTTP_NO_REQUEST_DATA, 0, 0, 0))
    {
        printf("错误: 发送请求失败\n");
        WinHttpCloseHandle(hRequest);
        WinHttpCloseHandle(hConnect);
        WinHttpCloseHandle(hSession);
        return 1;
    }
    
    // 接收响应
    if (!WinHttpReceiveResponse(hRequest, NULL))
    {
        printf("错误: 接收响应失败\n");
        WinHttpCloseHandle(hRequest);
        WinHttpCloseHandle(hConnect);
        WinHttpCloseHandle(hSession);
        return 1;
    }
    
    printf("请求成功！正在读取响应...\n\n");
    
    // 读取响应数据
    DWORD dwSize = 0;
    DWORD dwDownloaded = 0;
    char buffer[4096];
    char* response = malloc(1);
    response[0] = '\0';
    
    do
    {
        if (!WinHttpQueryDataAvailable(hRequest, &dwSize))
        {
            printf("错误: 查询可用数据失败\n");
            free(response);
            WinHttpCloseHandle(hRequest);
            WinHttpCloseHandle(hConnect);
            WinHttpCloseHandle(hSession);
            return 1;
        }
        
        if (dwSize == 0)
            break;
        
        ZeroMemory(buffer, sizeof(buffer));
        
        if (!WinHttpReadData(hRequest, buffer, sizeof(buffer)-1, &dwDownloaded))
        {
            printf("错误: 读取数据失败\n");
            free(response);
            WinHttpCloseHandle(hRequest);
            WinHttpCloseHandle(hConnect);
            WinHttpCloseHandle(hSession);
            return 1;
        }
        
        if (dwDownloaded == 0)
            break;
        
        buffer[dwDownloaded] = '\0';
        
        // 追加到响应字符串
        char* new_response = realloc(response, strlen(response) + dwDownloaded + 1);
        if (!new_response)
        {
            printf("错误: 内存分配失败\n");
            free(response);
            WinHttpCloseHandle(hRequest);
            WinHttpCloseHandle(hConnect);
            WinHttpCloseHandle(hSession);
            return 1;
        }
        response = new_response;
        strncat(response, buffer, dwDownloaded);
        
    } while (dwSize > 0);
    
    // 清理资源
    WinHttpCloseHandle(hRequest);
    WinHttpCloseHandle(hConnect);
    WinHttpCloseHandle(hSession);
    
    printf("响应数据（前500字符）:\n");
    printf("========================================\n");
    if (strlen(response) > 500)
    {
        char preview[501];
        strncpy(preview, response, 500);
        preview[500] = '\0';
        printf("%s...\n", preview);
    }
    else
    {
        printf("%s\n", response);
    }
    printf("========================================\n\n");
    
    // 简单解析JSON查找vip5状态
    printf("正在解析JSON查找vip5状态...\n");
    
    const char* pos = response;
    int found_vip5 = 0;
    int status = -1;
    
    while (*pos && !found_vip5)
    {
        // 查找 "channel": "vip5"
        if (strncmp(pos, "\"channel\":", 10) == 0)
        {
            pos += 10;
            while (*pos && *pos != '"') pos++;
            if (*pos == '"')
            {
                pos++;
                if (strncmp(pos, "vip5", 4) == 0)
                {
                    found_vip5 = 1;
                    printf("找到vip5 channel\n");
                    
                    // 查找status字段
                    while (*pos && status == -1)
                    {
                        if (strncmp(pos, "\"status\":", 9) == 0)
                        {
                            pos += 9;
                            while (*pos && (*pos < '0' || *pos > '9')) pos++;
                            if (*pos >= '0' && *pos <= '9')
                            {
                                status = atoi(pos);
                                printf("vip5状态: %d (%s)\n", status, status == 1 ? "连接" : "断开");
                            }
                        }
                        pos++;
                    }
                }
            }
        }
        pos++;
    }
    
    if (!found_vip5)
    {
        printf("警告: 未找到vip5 channel\n");
    }
    else if (status == -1)
    {
        printf("警告: 未找到status字段\n");
    }
    
    free(response);
    
    printf("\n测试完成！\n");
    system("pause");
    return 0;
}
