# MiniTask 轻量性能监视器

[下载 Windows x64 版](https://github.com/z7z9z8/-WINDOWS-/raw/refs/tags/v1.0.0/dist/MiniTask.exe) · [SHA-256 校验文件](dist/SHA256SUMS.txt) · [发布记录](https://github.com/z7z9z8/-WINDOWS-/releases)

适用系统为 Windows 10 1607 及以上版本和 Windows 11，处理器架构为 x64。建议使用装有简体中文字体的系统。双击 MiniTask.exe 即可运行。程序未做代码签名，无需安装，不请求管理员权限。

## 三项读数

- **CPU 占用率**取相邻两次 GetSystemTimes 的非空闲时间比例。启动和恢复后的第一秒显示横线。动态频率、取样时刻及统计口径会导致读数与 Windows 任务管理器有差异。
- **内存占用率**取 GlobalMemoryStatusEx 返回的物理内存总量减去可用量，再除以总量。
- **CPU 温度**取当前各核心有效读数的最高值，单位为摄氏度。它与封装温度、历史最高温度可能不同。

## 启用 CPU 温度

Windows 没有适配所有 CPU 的核心测温接口。请从 [Core Temp 官网](https://www.alcpu.com/CoreTemp/) 获取并运行 Core Temp。请先确认它能显示本机核心温度，在设置中启用共享内存（Enable shared memory），建议使用摄氏度并关闭显示距 TjMax 的差值。保持它在同一用户会话中运行，MiniTask 会在下一次采样自动读取。

MiniTask 只读访问 [Core Temp 共享内存](https://www.alcpu.com/CoreTemp/developers.html)，不装驱动。Core Temp 是独立软件，可能需要管理员权限和受支持的驱动，其资源占用另计。未运行、未开启共享或权限不足时，温度栏会提示启动 Core Temp。共享数据无效时显示“传感器数据不可用”。若温度来源本身停止更新但仍保留共享区，MiniTask 无法判断数据是否陈旧。

## 资源使用

程序使用单个 Win32 消息循环，正常显示时每秒采样一次。读数未变时不主动要求重绘。字体、图标和双缓冲位图重复使用，最小化后停用定时器并释放绘图缓冲。程序不联网、不写日志、不设开机自启。53 KiB 是可执行文件大小，实际工作集随系统、字体和显示缩放变化。

## 从源码编译

- Windows 下使用 Visual Studio 2022 的 x64 Native Tools Command Prompt，进入源码目录，运行 `build.bat`。也可在 PATH 已包含 64 位 MinGW-w64 的 gcc 和 windres 的命令行里运行此脚本。
- Linux 下安装 MinGW-w64 x64 交叉编译工具链后运行 `make`。若 GCC 命令带 posix 后缀，使用 `make CC=x86_64-w64-mingw32-gcc-posix`。交付的 EXE 通过此方式生成。Windows 批处理与 MSVC 构建路径未经实机验证。

## 测试

原生计算测试在 Linux 下用 GCC 运行。下列命令会启用地址和未定义行为检测。

```sh
gcc -std=c11 -O1 -g -fsanitize=address,undefined test_metrics.c -o test_metrics
ASAN_OPTIONS=detect_leaks=1 ./test_metrics
```

Windows 集成测试可在 MinGW-w64 环境下运行以下命令。它使用独立命名的模拟共享内存，不会修改 Core Temp 的数据。测试使用断言，请保留断言功能。

```bat
windres -O coff app.rc app.res.o
gcc -std=c11 -Os -finput-charset=UTF-8 -municode test_windows.c app.res.o -o test_windows.exe -lgdi32 -luser32
test_windows.exe
```

交叉编译也可使用 `make test_windows.exe`。本次验证使用 Linux 和 Wine，未在 Windows 真机上长期运行，未连接真实温度传感器。计算测试通过 100 万轮循环。集成测试通过 1 万次温度读取、1,000 次重绘和 100 次最小化、恢复及模拟 DPI 切换。测试代码跟踪的字体及位图、图标、内存设备上下文、映射视图与映射句柄均成对释放。测试结果仅涵盖上述路径。
