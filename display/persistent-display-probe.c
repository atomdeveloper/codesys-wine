#define WIN32_LEAN_AND_MEAN
#define __WINESRC__
#include <windows.h>
#include <ntuser.h>
#include <stdio.h>
#include <string.h>

/* Display-configuration diagnostics only. No window enumeration, input,
 * screenshots, application inspection, or display-setting mutations. */
static BOOL CALLBACK report_monitor(HMONITOR monitor, HDC dc, LPRECT rect, LPARAM data)
{
    MONITORINFOEXA info = {0};
    info.cbSize = sizeof(info);
    if (!GetMonitorInfoA(monitor, (MONITORINFO *)&info)) {
        printf("monitor_info_failed handle=%p error=%lu enum_bounds=%ld,%ld,%ld,%ld\n",
            monitor, GetLastError(), rect->left, rect->top, rect->right, rect->bottom);
        return TRUE;
    }
    printf("monitor=%s primary=%lu bounds=%ld,%ld,%ld,%ld work=%ld,%ld,%ld,%ld\n",
        info.szDevice, info.dwFlags & MONITORINFOF_PRIMARY,
        info.rcMonitor.left, info.rcMonitor.top, info.rcMonitor.right, info.rcMonitor.bottom,
        info.rcWork.left, info.rcWork.top, info.rcWork.right, info.rcWork.bottom);
    return TRUE;
}

static void report(const char *label)
{
    RECT work = {0};
    printf("context=%s dpi=%u monitors=%d virtual=%d,%d,%d,%d primary=%dx%d\n", label,
        GetDpiForSystem(), GetSystemMetrics(SM_CMONITORS),
        GetSystemMetrics(SM_XVIRTUALSCREEN), GetSystemMetrics(SM_YVIRTUALSCREEN),
        GetSystemMetrics(SM_CXVIRTUALSCREEN), GetSystemMetrics(SM_CYVIRTUALSCREEN),
        GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN));
    if (SystemParametersInfoA(SPI_GETWORKAREA, 0, &work, 0))
        printf("primary_work=%ld,%ld,%ld,%ld\n", work.left, work.top, work.right, work.bottom);
    EnumDisplayMonitors(NULL, NULL, report_monitor, 0);
    for (DWORD i = 0; i < 8; ++i) {
        DISPLAY_DEVICEA dev = {0};
        DEVMODEA mode = {0};
        dev.cb = sizeof(dev);
        mode.dmSize = sizeof(mode);
        if (!EnumDisplayDevicesA(NULL, i, &dev, 0)) break;
        printf("display_device=%s flags=%lx", dev.DeviceName, dev.StateFlags);
        if (EnumDisplaySettingsA(dev.DeviceName, ENUM_CURRENT_SETTINGS, &mode))
            printf(" current=%ld,%ld %lux%lu orientation=%lu", mode.dmPosition.x,
                mode.dmPosition.y, mode.dmPelsWidth, mode.dmPelsHeight, mode.dmDisplayOrientation);
        printf("\n");
    }
}


typedef ULONG_PTR (WINAPI *call_no_param_fn)(ULONG);
int main(int argc, char **argv)
{
    char command[128], isolated[64];
    HMODULE win32u;
    call_no_param_fn refresh;
    if (argc != 2 || strcmp(argv[1], "--isolated-display-refresh-test") ||
        !GetEnvironmentVariableA("WINE_DISPLAY_REFRESH_TEST", isolated, sizeof(isolated)) ||
        strcmp(isolated, "private-headless-only")) return 2;
    setvbuf(stdout, NULL, _IONBF, 0);
    SetThreadDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    report("startup");
    win32u = LoadLibraryA("win32u.dll");
    refresh = win32u ? (call_no_param_fn)GetProcAddress(win32u, "NtUserCallNoParam") : NULL;
    if (!refresh) return 3;
    puts("READY");
    while (fgets(command, sizeof(command), stdin))
    {
        command[strcspn(command, "\r\n")] = 0;
        if (!strcmp(command, "QUIT")) break;
        if (!strcmp(command, "REFRESH"))
            printf("refresh_result=%llu\n", (unsigned long long)refresh(NtUserCallNoParam_DisplayModeChanged));
        else if (strcmp(command, "SNAPSHOT")) {puts("INVALID_COMMAND"); continue;}
        report(command);
        puts("DONE");
    }
    FreeLibrary(win32u);
    return 0;
}
