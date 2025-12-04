@echo off
setlocal enabledelayedexpansion
echo ==========================================
echo RelayPulse Monitor - 编译脚本
echo ==========================================
echo.

REM 检查是否已经有 cl.exe（已在 VS 环境中）
where cl >nul 2>&1
if %errorlevel% equ 0 (
    echo [检测] 已在 Visual Studio 开发环境中
    goto :compile
)

REM 未找到编译器，尝试自动设置 VS 环境
echo [检测] 未找到编译器，正在设置 Visual Studio 环境...
echo.

REM 尝试常见的 VS 安装路径
set "VCVARS_PATH="
if exist "C:\Program Files (x86)\Microsoft Visual Studio\2019\Community\VC\Auxiliary\Build\vcvarsall.bat" (
    set "VCVARS_PATH=C:\Program Files (x86)\Microsoft Visual Studio\2019\Community\VC\Auxiliary\Build\vcvarsall.bat"
    set "VS_VERSION=2019 Community"
)
if exist "C:\Program Files (x86)\Microsoft Visual Studio\2019\Professional\VC\Auxiliary\Build\vcvarsall.bat" (
    set "VCVARS_PATH=C:\Program Files (x86)\Microsoft Visual Studio\2019\Professional\VC\Auxiliary\Build\vcvarsall.bat"
    set "VS_VERSION=2019 Professional"
)
if exist "C:\Program Files (x86)\Microsoft Visual Studio\2019\Enterprise\VC\Auxiliary\Build\vcvarsall.bat" (
    set "VCVARS_PATH=C:\Program Files (x86)\Microsoft Visual Studio\2019\Enterprise\VC\Auxiliary\Build\vcvarsall.bat"
    set "VS_VERSION=2019 Enterprise"
)
if exist "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvarsall.bat" (
    set "VCVARS_PATH=C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvarsall.bat"
    set "VS_VERSION=2022 Community"
)

if not defined VCVARS_PATH (
    echo [错误] 未找到 Visual Studio 安装
    echo.
    echo 请确保已安装以下之一：
    echo   - Visual Studio 2019 (Community/Professional/Enterprise)
    echo   - Visual Studio 2022 (Community/Professional/Enterprise)
    echo.
    echo 安装时请选择 "使用 C++ 的桌面开发" 工作负载
    echo.
    pause
    exit /b 1
)

echo [设置] 使用 Visual Studio %VS_VERSION%
call "%VCVARS_PATH%" x64 >nul 2>&1

if %errorlevel% neq 0 (
    echo [错误] 设置 Visual Studio 环境失败
    pause
    exit /b 1
)

REM 再次检查编译器
where cl >nul 2>&1
if %errorlevel% neq 0 (
    echo [错误] 设置环境后仍未找到编译器
    pause
    exit /b 1
)

echo [成功] Visual Studio 环境设置完成
echo.

:compile
REM 创建输出目录
if not exist output mkdir output

REM 编译
echo [编译] relay_monitor.c...
cl relay_monitor.c /Fe:output\relay_monitor.exe /Fo:output\ /utf-8 /W3 /link winhttp.lib user32.lib gdi32.lib shell32.lib advapi32.lib /nologo

if %errorlevel% neq 0 (
    echo.
    echo [失败] 编译失败！
    echo.
    pause
    exit /b 1
)

REM 复制配置文件
if exist config.yaml (
    copy /Y config.yaml output\config.yaml >nul
    echo [完成] 配置文件已复制
)

REM 显示结果
echo.
echo ==========================================
echo [成功] 编译完成！
echo ==========================================
echo 输出文件: output\relay_monitor.exe
if exist output\relay_monitor.exe (
    for %%F in (output\relay_monitor.exe) do set size=%%~zF
    set /a size_kb=!size! / 1024
    echo 文件大小: !size_kb! KB
)
echo 配置文件: output\config.yaml
echo ==========================================
echo.
echo 可以运行程序了: output\relay_monitor.exe
echo.
pause