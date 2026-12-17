/* Isolate simulated data from real Core Temp clients. */
#define MINITASK_TEST
#include <assert.h>
#include <stdio.h>
#include "test_resources.h"
#include "monitor.c"

static void redraw(HWND hwnd)
{
    assert(RedrawWindow(hwnd, NULL, NULL, RDW_INVALIDATE | RDW_UPDATENOW));
    assert(buffer && bitmap && previous_bitmap);
}

int wmain(void)
{
    HINSTANCE inst = GetModuleHandleW(NULL);
    WNDCLASSW wc = {0};
    wc.hInstance = inst;
    wc.lpfnWndProc = window_proc;
    wc.lpszClassName = window_class;
    assert(RegisterClassW(&wc));
    HWND hwnd = CreateWindowExW(0, window_class, L"Test", style, 10, 10,
                                WIDTH, HEIGHT, NULL, NULL, inst, NULL);
    assert(hwnd);
    resize_window(hwnd, NULL);
    ShowWindow(hwnd, SW_SHOW);
    redraw(hwnd);
    assert(running && label_font && note_font && value_font);
    assert(symbols[0] && symbols[1] && symbols[2]);
    assert(readings[1] >= 0 && readings[1] <= 1000);
    Sleep(1100);
    SendMessageW(hwnd, WM_TIMER, TIMER, 0);
    assert(readings[0] >= 0 && readings[0] <= 1000);
    assert(temperature() == NO_SENSOR);
    WCHAR text[16];
    format_value(text, 1000, false);
    assert(!lstrcmpW(text, L"100.0%"));
    format_value(text, 1500, true);
    assert(!lstrcmpW(text, L"150.0 °C"));

    HANDLE h = CreateFileMappingW(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, 0,
                                  8192, SENSOR_NAME);
    assert(h && GetLastError() != ERROR_ALREADY_EXISTS);
    CoreTempData *d = MapViewOfFile(h, FILE_MAP_WRITE, 0, 0, 8192);
    assert(d && temperature() == NO_READING);
    d->cores = 4; d->cpus = 1; d->temp[0] = 42; d->temp[3] = 62.5f;
    assert(temperature() == 625);
    DWORD before = 0, after = 0;
    BOOL can_count = GetProcessHandleCount(GetCurrentProcess(), &before);
    DWORD gdi0 = GetGuiResources(GetCurrentProcess(), GR_GDIOBJECTS);
    for (int i = 0; i < 10000; ++i) {
        d->temp[1] = (float)(63 + i % 20);
        assert(temperature() == (63 + i % 20) * 10);
        if (i % 10 == 0) {
            SendMessageW(hwnd, WM_TIMER, TIMER, 0);
            assert(readings[2] == (63 + i % 20) * 10);
            redraw(hwnd);
        }
    }
    assert(UnmapViewOfFile(d));
    assert(CloseHandle(h));
    assert(temperature() == NO_SENSOR);
    for (int i = 0; i < 100; ++i) {
        ShowWindow(hwnd, SW_MINIMIZE);
        assert(!running && !buffer && !sampler.ready);
        ShowWindow(hwnd, SW_RESTORE);
        assert(running && readings[0] == NO_READING && readings[2] == NO_SENSOR);
        RECT pos = {10, 10, 500, 500};
        UINT scale = 96 + (i % 3) * 48;
        SendMessageW(hwnd, WM_DPICHANGED, MAKELONG(scale,scale), (LPARAM)&pos);
        redraw(hwnd);
    }
    DWORD gdi1 = GetGuiResources(GetCurrentProcess(), GR_GDIOBJECTS);
    if (can_count && GetProcessHandleCount(GetCurrentProcess(), &after) && before) {
        printf("Handles %lu -> %lu (includes test sensor)\n", before, after);
        assert(after <= before);
    }
    if (gdi0 && gdi1) {
        printf("GDI %lu -> %lu\n", gdi0, gdi1);
        assert(gdi1 <= gdi0);
    }
    DestroyWindow(hwnd);
    assert(!running && !buffer && !bitmap && !label_font && !value_font && !note_font);
    assert(!symbols[0] && !symbols[1] && !symbols[2]);
    assert(UnregisterClassW(window_class, inst));
    report();
    puts("Windows integration: PASS");
    return 0;
}
