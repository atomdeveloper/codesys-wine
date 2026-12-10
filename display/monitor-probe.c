#define WIN32_LEAN_AND_MEAN
#include <windows.h>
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

int main(int argc, char **argv)
{
    report("default");
    SetThreadDpiAwarenessContext(DPI_AWARENESS_CONTEXT_SYSTEM_AWARE);
    report("system-aware-probe-only");
    SetThreadDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    report("per-monitor-aware-probe-only");
    fflush(stdout);
    if (argc == 2 && !strcmp(argv[1], "--hold-for-mapping-check")) Sleep(5000);
    return 0;
}
