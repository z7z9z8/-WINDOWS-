#define WIN32_LEAN_AND_MEAN
#ifndef UNICODE
#define UNICODE
#endif
#define _UNICODE
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif
#include <windows.h>
#include "metrics.h"

enum { WIDTH = 348, HEIGHT = 216, TIMER = 1, PERIOD_MS = 1000 };
static const WCHAR window_class[] = L"MiniTask.Performance";
static CpuSampler sampler;
static int readings[3] = { NO_READING, NO_READING, NO_SENSOR };
static bool running;
static UINT dpi = 96;
static HFONT label_font, value_font, note_font;
static HICON symbols[3];
static HDC buffer;
static HBITMAP bitmap, previous_bitmap;
static int buffer_width, buffer_height;

static uint64_t ticks(FILETIME t)
{
    return ((uint64_t)t.dwHighDateTime << 32) | t.dwLowDateTime;
}

static bool add_group_times(CpuTimes *t)
{
    FILETIME idle, kernel, user;
    if (!GetSystemTimes(&idle, &kernel, &user)) return false;
    t->idle += ticks(idle);
    t->kernel += ticks(kernel);
    t->user += ticks(user);
    return true;
}

static bool system_times(CpuTimes *t)
{
    WORD groups = GetActiveProcessorGroupCount();
    if (groups <= 1) return add_group_times(t);
    /* GetSystemTimes only sees the caller's primary group on large systems. */
    GROUP_AFFINITY saved;
    HANDLE thread = GetCurrentThread();
    if (!GetThreadGroupAffinity(thread, &saved)) return false;
    bool ok = true;
    for (WORD i = 0; i < groups; ++i) {
        GROUP_AFFINITY group = {0};
        group.Group = i;
        group.Mask = 1;
        if (!SetThreadGroupAffinity(thread, &group, NULL) || !add_group_times(t)) {
            ok = false;
            break;
        }
    }
    return SetThreadGroupAffinity(thread, &saved, NULL) && ok;
}

#ifdef MINITASK_TEST
#define SENSOR_NAME L"MiniTask.Test.Sensor"
#define OLD_SENSOR_NAME L"MiniTask.Test.Legacy"
#else
#define SENSOR_NAME L"CoreTempMappingObjectEx"
#define OLD_SENSOR_NAME L"CoreTempMappingObject"
#endif

static int temperature(void)
{
    HANDLE h = OpenFileMappingW(FILE_MAP_READ, FALSE, SENSOR_NAME);
    if (!h) h = OpenFileMappingW(FILE_MAP_READ, FALSE, OLD_SENSOR_NAME);
    if (!h) return NO_SENSOR;
    const void *view = MapViewOfFile(h, FILE_MAP_READ, 0, 0, SENSOR_BYTES);
    int result = NO_READING;
    if (view) {
        CoreTempData snapshot;
        CopyMemory(&snapshot, view, SENSOR_BYTES);
        UnmapViewOfFile(view);
        result = hottest_core(&snapshot);
    }
    CloseHandle(h); /* Avoid keeping a stopped producer's last snapshot alive. */
    return result;
}

static void sample(HWND hwnd)
{
    CpuTimes now = {0};
    MEMORYSTATUSEX mem = {0};
    mem.dwLength = sizeof mem;
    int cpu = cpu_usage(&sampler, system_times(&now) ? &now : NULL);
    int ram = GlobalMemoryStatusEx(&mem)
            ? memory_usage(mem.ullTotalPhys, mem.ullAvailPhys) : NO_READING;
    int temp = temperature();
    if (readings[0] == cpu && readings[1] == ram && readings[2] == temp) return;
    readings[0] = cpu;
    readings[1] = ram;
    readings[2] = temp;
    InvalidateRect(hwnd, NULL, FALSE);
}

static int px(int logical) { return MulDiv(logical, (int)dpi, 96); }

static HFONT font(int size, int weight, const WCHAR *face)
{
    return CreateFontW(-px(size), 0, 0, 0, weight, FALSE, FALSE, FALSE,
                       DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                       CLEARTYPE_QUALITY, DEFAULT_PITCH, face);
}

static void free_buffer(void)
{
    if (buffer) {
        if (previous_bitmap) SelectObject(buffer, previous_bitmap);
        DeleteDC(buffer);
    }
    if (bitmap) DeleteObject(bitmap);
    buffer = NULL;
    bitmap = previous_bitmap = NULL;
}

static void free_ui(void)
{
    free_buffer();
    if (label_font) DeleteObject(label_font);
    if (value_font) DeleteObject(value_font);
    if (note_font) DeleteObject(note_font);
    label_font = value_font = note_font = NULL;
    for (int i = 0; i < 3; ++i) {
        if (symbols[i]) DestroyIcon(symbols[i]);
        symbols[i] = NULL;
    }
}

static void init_ui(UINT resolution)
{
    free_ui();
    dpi = resolution ? resolution : 96;
    label_font = font(15, FW_MEDIUM, L"Microsoft YaHei UI");
    note_font = font(12, FW_NORMAL, L"Microsoft YaHei UI");
    value_font = font(25, FW_SEMIBOLD, L"Segoe UI");
    for (int i = 0; i < 3; ++i)
        symbols[i] = (HICON)LoadImageW(GetModuleHandleW(NULL), MAKEINTRESOURCEW(11+i),
                                       IMAGE_ICON, px(38), px(38), LR_DEFAULTCOLOR);
}

static HDC canvas(HDC dc, int w, int h)
{
    if (buffer && w == buffer_width && h == buffer_height) return buffer;
    free_buffer();
    buffer = CreateCompatibleDC(dc);
    bitmap = CreateCompatibleBitmap(dc, w, h);
    if (buffer && bitmap) previous_bitmap = (HBITMAP)SelectObject(buffer, bitmap);
    if (!previous_bitmap) {
        free_buffer();
        return dc;
    }
    buffer_width = w;
    buffer_height = h;
    return buffer;
}

static void fill(HDC dc, RECT r, COLORREF color)
{
    SetDCBrushColor(dc, color);
    FillRect(dc, &r, (HBRUSH)GetStockObject(DC_BRUSH));
}

static void draw_text(HDC dc, HFONT f, const WCHAR *s, RECT r, COLORREF color, UINT align)
{
    HGDIOBJ old = SelectObject(dc, f ? (HGDIOBJ)f : GetStockObject(DEFAULT_GUI_FONT));
    SetTextColor(dc, color);
    DrawTextW(dc, s, -1, &r, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | align);
    if (old) SelectObject(dc, old);
}

/* All readings are bounded by 1500. Avoid a printf runtime in the paint path. */
static void format_value(WCHAR out[16], int v, bool degrees)
{
    WCHAR *p = out;
    if (v < 0) {
        *p++ = L'—';
    } else {
        if (v >= 1000) *p++ = L'1';
        if (v >= 100) *p++ = (WCHAR)(L'0' + (v / 100) % 10);
        *p++ = (WCHAR)(L'0' + (v / 10) % 10);
        *p++ = L'.';
        *p++ = (WCHAR)(L'0' + v % 10);
    }
    if (degrees) {
        *p++ = L' ';
        *p++ = L'°';
        *p++ = L'C';
    } else *p++ = L'%';
    *p = 0;
}

static void paint(HWND hwnd)
{
    PAINTSTRUCT ps;
    HDC dc = BeginPaint(hwnd, &ps);
    RECT r;
    GetClientRect(hwnd, &r);
    if (dc && r.right > 0 && r.bottom > 0) {
        static const WCHAR *const titles[] = {L"CPU 占用率", L"内存占用率", L"CPU 温度"};
        static const COLORREF colors[] = {RGB(37,99,235), RGB(0,145,126)};
        const COLORREF ink = RGB(23,39,62), muted = RGB(89,106,128);
        HDC target = canvas(dc, r.right, r.bottom);
        SetBkMode(target, TRANSPARENT);
        fill(target, r, RGB(255,255,255));
        for (int i = 0; i < 3; ++i) {
            int y = i * 72;
            if (i) {
                RECT line = {px(18), px(y), r.right - px(18), px(y)+1};
                fill(target, line, RGB(231,237,243));
            }
            if (symbols[i]) DrawIconEx(target, px(18), px(y+17), symbols[i],
                                        px(38), px(38), 0, NULL, DI_NORMAL);
            RECT label = {px(70), px(y+13), px(215), px(y+39)};
            draw_text(target, label_font, titles[i], label, ink, DT_LEFT);
            int v = readings[i];
            if (i < 2) {
                RECT bar = {px(70), px(y+46), px(208), px(y+51)};
                fill(target, bar, RGB(231,237,245));
                if (v > 0) {
                    bar.right = bar.left + MulDiv(bar.right - bar.left, v, 1000);
                    fill(target, bar, colors[i]);
                }
            } else {
                RECT note = {px(70), px(y+37), px(221), px(y+59)};
                const WCHAR *s = v == NO_SENSOR ? L"请启动 Core Temp" :
                                 v < 0 ? L"传感器数据不可用" : L"当前最高核心温度";
                draw_text(target, note_font, s, note, muted, DT_LEFT);
            }
            WCHAR text[16];
            format_value(text, v, i == 2);
            RECT value = {px(218), px(y+10), r.right - px(18), px(y+62)};
            draw_text(target, value_font, text, value, v < 0 ? muted : ink, DT_RIGHT);
        }
        if (target != dc) BitBlt(dc, 0, 0, r.right, r.bottom, target, 0, 0, SRCCOPY);
    }
    EndPaint(hwnd, &ps);
}

static const DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
static void resize_window(HWND hwnd, const RECT *position)
{
    RECT frame = {0,0,px(WIDTH),px(HEIGHT)};
    AdjustWindowRectExForDpi(&frame, style, FALSE, 0, dpi);
    SetWindowPos(hwnd, NULL, position ? position->left : 0, position ? position->top : 0,
                 frame.right-frame.left, frame.bottom-frame.top,
                 SWP_NOZORDER | SWP_NOACTIVATE | (position ? 0 : SWP_NOMOVE));
}

static void pause_sampling(HWND hwnd)
{
    if (running) KillTimer(hwnd, TIMER);
    running = sampler.ready = false;
}

static LRESULT CALLBACK window_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_CREATE:
        init_ui(GetDpiForWindow(hwnd));
        return 0;
    case WM_DPICHANGED:
        init_ui(LOWORD(wp));
        resize_window(hwnd, (const RECT *)lp);
        InvalidateRect(hwnd, NULL, FALSE);
        return 0;
    case WM_SIZE:
        if (wp == SIZE_MINIMIZED) {
            pause_sampling(hwnd);
            free_buffer();
        } else if (!running) {
            if (!SetTimer(hwnd, TIMER, PERIOD_MS, NULL)) {
                MessageBoxW(hwnd, L"无法启动采样定时器。", L"性能监视器", MB_ICONERROR);
                PostMessageW(hwnd, WM_CLOSE, 0, 0);
                return 0;
            }
            running = true;
            sample(hwnd);
        }
        return 0;
    case WM_POWERBROADCAST:
        if (wp == PBT_APMRESUMEAUTOMATIC && running) {
            sampler.ready = false;
            sample(hwnd);
        }
        return TRUE;
    case WM_TIMER:
        if (wp == TIMER && running) sample(hwnd);
        return 0;
    case WM_PAINT:
        paint(hwnd);
        return 0;
    case WM_ERASEBKGND:
        return 1;
    case WM_DESTROY:
        pause_sampling(hwnd);
        free_ui();
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE prev, PWSTR cmd, int show)
{
    (void)prev;
    (void)cmd;
    WNDCLASSW wc = {0};
    wc.lpfnWndProc = window_proc;
    wc.hInstance = inst;
    wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
    wc.hIcon = LoadIconW(inst, MAKEINTRESOURCEW(1));
    wc.lpszClassName = window_class;
    if (!RegisterClassW(&wc)) return 1;
    HWND hwnd = CreateWindowExW(0, window_class, L"性能监视器", style,
        CW_USEDEFAULT, CW_USEDEFAULT, WIDTH, HEIGHT, NULL, NULL, inst, NULL);
    if (!hwnd) {
        free_ui();
        return 1;
    }
    resize_window(hwnd, NULL);
    ShowWindow(hwnd, show);
    MSG msg;
    int status;
    while ((status = GetMessageW(&msg, NULL, 0, 0)) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    if (status < 0) DestroyWindow(hwnd);
    return status < 0;
}
