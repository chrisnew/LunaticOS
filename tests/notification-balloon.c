/* Check that Shell_NotifyIconW sends NIF_INFO to an external Shell_TrayWnd
 * with the XP layout (Wine 0034), which is how bridge-wm/proxy.c shows a
 * Linux notification's balloon. The window is the decoy taskbar: run it with
 * WIN4WINE_EXTERNAL_SHELL=1. The output's "found=1" and exit code 0 mean
 * the title and body arrived. */
#ifndef UNICODE
#define UNICODE
#endif
#include <windows.h>
#include <shellapi.h>
#include <stdio.h>

struct xp_notify
{
    DWORD signature;
    DWORD message;
    DWORD cbSize;
    DWORD hWnd;
    UINT uID;
    UINT uFlags;
    UINT uCallbackMessage;
    DWORD hIcon;
    WCHAR szTip[128];
    DWORD dwState;
    DWORD dwStateMask;
    WCHAR szInfo[256];
    UINT uTimeout;
    WCHAR szInfoTitle[64];
    DWORD dwInfoFlags;
    GUID guidItem;
};

static int found;

static LRESULT CALLBACK tray_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    (void)hwnd, (void)wp;
    if (msg == WM_COPYDATA)
    {
        COPYDATASTRUCT *copy = (void *)lp;
        if (copy->dwData == 1 && copy->cbData >= sizeof(struct xp_notify))
        {
            struct xp_notify *notify = copy->lpData;
            printf("COPYDATA signature=%08lx message=%lu cbSize=%lu flags=%08lx info=%lu title=%ls body=%ls\n",
                   (unsigned long)notify->signature, (unsigned long)notify->message, (unsigned long)notify->cbSize,
                   (unsigned long)notify->uFlags, (unsigned long)notify->dwInfoFlags, notify->szInfoTitle,
                   notify->szInfo);
            if (notify->signature == 0x34753423 && notify->message == NIM_MODIFY && (notify->uFlags & NIF_INFO) &&
                !wcscmp(notify->szInfoTitle, L"Balloon title") && !wcscmp(notify->szInfo, L"Balloon body"))
                found = 1;
        }
        return TRUE;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

int main(void)
{
    WNDCLASSW cls = {0};
    NOTIFYICONDATAW data = {0};
    HWND window;
    BOOL added, modified;
    cls.lpfnWndProc = tray_proc;
    cls.hInstance = GetModuleHandleW(NULL);
    cls.lpszClassName = L"Shell_TrayWnd";
    if (!RegisterClassW(&cls)) return 2;
    window = CreateWindowW(cls.lpszClassName, L"notification probe", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 0, 0, 300, 40,
                           NULL, NULL, cls.hInstance, NULL);
    if (!window) return 3;
    data.cbSize = NOTIFYICONDATAW_V3_SIZE;
    data.hWnd = window;
    data.uID = 7;
    data.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
    data.uCallbackMessage = WM_APP + 7;
    data.hIcon = LoadIconW(NULL, IDI_APPLICATION);
    lstrcpyW(data.szTip, L"probe icon");
    added = Shell_NotifyIconW(NIM_ADD, &data);
    data.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP | NIF_INFO;
    data.dwInfoFlags = NIIF_INFO;
    data.uTimeout = 10000;
    lstrcpyW(data.szInfoTitle, L"Balloon title");
    lstrcpyW(data.szInfo, L"Balloon body");
    modified = Shell_NotifyIconW(NIM_MODIFY, &data);
    printf("add=%d modify=%d found=%d\n", added, modified, found);
    return added && modified && found ? 0 : 1;
}
