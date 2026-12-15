/* A notification icon whose image changes every PERIOD milliseconds, as XP's
 * and xptray's network icon lights its screens while there is traffic, so
 * that the cost of the notification area's repaints can be measured (Wine
 * 0156, plans/gui-costs.md task 3). Each change is a NIM_MODIFY with
 * NIF_MESSAGE | NIF_ICON | NIF_TIP, the flags xptray sends.
 * Usage: tray-blink SECONDS [PERIOD]   PERIOD 0: the icon is added and stays
 * as it is (the control); default 1000. Prints the number of changes and
 * PASS when the icon was added and every change was taken. The icons' pixels
 * are made here; nothing is read from the shell's files. */
#ifndef UNICODE
#define UNICODE
#endif
#include <windows.h>
#include <shellapi.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static HICON make_icon(COLORREF color)
{
    BITMAPINFO info = {0};
    BYTE mask[16 * 4];
    ICONINFO icon = {0};
    DWORD *bits;
    HICON result;
    int i;
    info.bmiHeader.biSize = sizeof(info.bmiHeader);
    info.bmiHeader.biWidth = 16;
    info.bmiHeader.biHeight = -16;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    icon.fIcon = TRUE;
    icon.hbmColor = CreateDIBSection(NULL, &info, DIB_RGB_COLORS, (void **)&bits, NULL, 0);
    for (i = 0; i < 16 * 16; i++)
        bits[i] = 0xff000000 | (GetRValue(color) << 16) | (GetGValue(color) << 8) | GetBValue(color);
    memset(mask, 0, sizeof(mask));
    icon.hbmMask = CreateBitmap(16, 16, 1, 1, mask);
    result = CreateIconIndirect(&icon);
    DeleteObject(icon.hbmColor);
    DeleteObject(icon.hbmMask);
    return result;
}

static void pump(DWORD milliseconds)
{
    DWORD end = GetTickCount() + milliseconds;
    MSG msg;
    while ((LONG)(end - GetTickCount()) > 0)
    {
        MsgWaitForMultipleObjects(0, NULL, FALSE, end - GetTickCount(), QS_ALLINPUT);
        while (PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE)) DispatchMessageW(&msg);
    }
}

int main(int argc, char **argv)
{
    int seconds = argc > 1 ? atoi(argv[1]) : 10, period = argc > 2 ? atoi(argv[2]) : 1000, changes = 0, failed = 0;
    HICON icons[2] = { make_icon(RGB(0, 128, 255)), make_icon(RGB(255, 200, 0)) };
    NOTIFYICONDATAW data = {0};
    DWORD end;
    data.cbSize = sizeof(data);
    data.hWnd = CreateWindowExW(0, L"STATIC", L"tray-blink", 0, 0, 0, 0, 0, HWND_MESSAGE, NULL, NULL, NULL);
    data.uID = 1;
    data.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
    data.uCallbackMessage = WM_APP;
    data.hIcon = icons[0];
    wcscpy(data.szTip, L"tray-blink");
    if (!Shell_NotifyIconW(NIM_ADD, &data))
    {
        printf("FAIL: NIM_ADD\n");
        return 1;
    }
    pump(1000);
    end = GetTickCount() + seconds * 1000;
    while ((LONG)(end - GetTickCount()) > 0)
    {
        if (!period)
        {
            pump(end - GetTickCount());
            break;
        }
        pump(period);
        data.hIcon = icons[++changes % 2];
        if (!Shell_NotifyIconW(NIM_MODIFY, &data)) failed++;
    }
    Shell_NotifyIconW(NIM_DELETE, &data);
    printf("%d changes, %d failed\n%s\n", changes, failed, failed ? "FAIL" : "PASS");
    return failed != 0;
}
