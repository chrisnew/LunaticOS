/* LunaticOS's Automatic Updates control panel (wuaucpl.cpl), in XP's look.
 *
 * XP's own wuaucpl.cpl speaks with XP's service wuauserv, which would ask Microsoft's
 * servers for updates of Windows. This applet takes its place, for the updates of
 * Debian (unattended-upgrades). Its page is XP's own dialog template, and its texts and
 * icons XP's own, from C:\xp\wsc\wuaucpl.cpl (w4w extract), read when the applet runs:
 * no Microsoft file is in this one, and none of that one's code runs.
 *
 * XP's four choices are what APT can do by itself, as the helper "security"
 * (session/security.c) numbers them. Two can be chosen: automatic, and off. The two
 * between them, where someone must be told of new updates, are greyed, since nothing
 * here would tell them; they are only shown when someone has set APT up so in Linux.
 * The day and the time are those of Debian's timer apt-daily-upgrade, and are greyed too.
 *
 * Built as wuaucpl.cpl (bridge-wm/build.sh). Public Win32 APIs, and Wine's path
 * functions. */
#ifndef UNICODE
#define UNICODE
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <windowsx.h>
#include <commctrl.h>
#include <cpl.h>
#include <prsht.h>
#include <shellapi.h>
#include "security.h"
#include "waiting.h"

#define XP_FILE L"C:\\xp\\wsc\\wuaucpl.cpl"
#define DLG_PAGE 912
#define IDC_HOW 1003
#define IDC_TITLE 1005
#define IDC_NOTIFY 1006
#define IDC_OFF 1007
#define IDC_DOWNLOAD 1008
#define IDC_AUTOMATIC 1009
#define IDC_DAY 1010
#define IDC_TIME 1011
#define IDC_AT 1013
#define IDC_HIDDEN_LINK 1040
#define IDC_HIDDEN_TEXT 1043
#define IDC_WEB_SITE 1044
#define STR_NAME 100
#define STR_INFO 101
#define STR_EVERY_DAY 107
#define ICON_XP 1

/* When apt-daily-upgrade.timer starts, give or take an hour. */
#define UPDATE_HOUR 6
/* A little more than the helper's own limit: someone types a password. */
#define CHANGE_MS 300000

static HINSTANCE self;
static HMODULE xp;
static int saved; /* APT's state, UPDATES_... */

static void xp_string(UINT id, const WCHAR *otherwise, WCHAR *buffer, int chars)
{
    if (!xp) xp = LoadLibraryExW(XP_FILE, NULL, LOAD_LIBRARY_AS_DATAFILE);
    if (!xp || !LoadStringW(xp, id, buffer, chars)) lstrcpynW(buffer, otherwise, chars);
}

static HICON xp_icon(int size)
{
    HICON icon = xp ? LoadImageW(xp, MAKEINTRESOURCEW(ICON_XP), IMAGE_ICON, size, size, 0) : NULL;

    return icon ? icon : LoadIconW(NULL, (const WCHAR *)IDI_SHIELD);
}

static void say(HWND owner, const WCHAR *text)
{
    WCHAR title[64];

    xp_string(STR_NAME, L"Automatic Updates", title, ARRAYSIZE(title));
    MessageBoxW(owner, text, title, MB_OK | MB_ICONERROR);
}

/* Why it did not work; nothing when the password was not given, as that was seen. */
static void show_error(HWND owner, DWORD error)
{
    WCHAR text[512], reason[256] = L"";

    if (error == ERROR_CANCELLED) return;
    if (error == ERROR_FILE_NOT_FOUND)
        lstrcpyW(text, L"Automatic Updates needs the Linux package \"unattended-upgrades\", which is not installed.\n"
                 L"Install it, and then try again.");
    else if (error == ERROR_ACCESS_DENIED)
        lstrcpyW(text, L"You must be a computer administrator to change these settings.");
    else
    {
        FormatMessageW(FORMAT_MESSAGE_FROM_SYSTEM, NULL, error, 0, reason, ARRAYSIZE(reason), NULL);
        lstrcpyW(text, L"The settings of Automatic Updates could not be read or changed.\n\n");
        lstrcatW(text, reason);
    }
    say(owner, text);
}

/* ---- The page ----------------------------------------------------------- */

static int chosen(HWND page)
{
    return IsDlgButtonChecked(page, IDC_AUTOMATIC) ? UPDATES_ON : IsDlgButtonChecked(page, IDC_DOWNLOAD) ? UPDATES_DOWNLOAD
         : IsDlgButtonChecked(page, IDC_NOTIFY) ? UPDATES_NOTIFY : UPDATES_OFF;
}

static BOOL apply(HWND page)
{
    struct request request = {.length = 0};
    int wanted = chosen(page);
    DWORD error;

    if (wanted == saved) return TRUE;
    add_line(&request, "op", L"updates");
    add_line(&request, "on", wanted == UPDATES_ON ? L"1" : L"0");
    if ((error = run_waiting(page, SECURITY_HELPER, &request, NULL, 0, CHANGE_MS)))
    {
        show_error(page, error);
        return FALSE;
    }
    saved = wanted;
    return TRUE;
}

/* XP's text above the choices is about Windows. It has no ID of its own: it is the
 * first text without one. */
static void set_intro(HWND page)
{
    HWND child;

    for (child = GetWindow(page, GW_CHILD); child; child = GetWindow(child, GW_HWNDNEXT))
        if ((WORD)GetDlgCtrlID(child) == 0xffff)
        {
            SetWindowTextW(child, L"This computer can regularly check for important updates of Linux and its programs, and install "
                           L"them for you. Windows programs are not updated.");
            return;
        }
}

static RECT place_of(HWND page, int id)
{
    RECT rect;

    GetWindowRect(GetDlgItem(page, id), &rect);
    MapWindowPoints(NULL, page, (POINT *)&rect, 2);
    return rect;
}

/* The template has a plain text where XP's code puts a link. */
static void make_link(HWND page)
{
    HWND text = GetDlgItem(page, IDC_HOW), link;
    RECT rect = place_of(page, IDC_HOW);
    WCHAR words[256];

    GetWindowTextW(text, words, ARRAYSIZE(words));
    link = CreateWindowExW(0, WC_LINK, words, WS_CHILD | WS_VISIBLE | WS_TABSTOP, rect.left, rect.top,
                           rect.right - rect.left, rect.bottom - rect.top, page, NULL, self, NULL);
    if (!link) return;
    SendMessageW(link, WM_SETFONT, SendMessageW(page, WM_GETFONT, 0, 0), FALSE);
    SetWindowPos(link, text, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    DestroyWindow(text);
    SetWindowLongPtrW(link, GWLP_ID, IDC_HOW);
}

/* The list ID, with TEXT as its only line, from LEFT on and as wide as it needs.
 * Returns where it ends. */
static int make_list(HWND page, int id, const WCHAR *text, int left)
{
    HWND list = GetDlgItem(page, id);
    RECT rect = place_of(page, id);
    HDC dc = GetDC(list);
    HGDIOBJ old = SelectObject(dc, (HFONT)SendMessageW(list, WM_GETFONT, 0, 0));
    SIZE size;
    int width;

    GetTextExtentPoint32W(dc, text, lstrlenW(text), &size);
    SelectObject(dc, old);
    ReleaseDC(list, dc);
    width = size.cx + GetSystemMetrics(SM_CXVSCROLL) + 16;
    ComboBox_AddString(list, text);
    ComboBox_SetCurSel(list, 0);
    EnableWindow(list, FALSE);
    SetWindowPos(list, NULL, left, rect.top, width, rect.bottom - rect.top, SWP_NOZORDER | SWP_NOACTIVATE);
    return left + width;
}

static void fill(HWND page)
{
    static const int unused[] = { IDC_WEB_SITE, IDC_HIDDEN_LINK, IDC_HIDDEN_TEXT }; /* of Microsoft's service */
    SYSTEMTIME time = { .wYear = 2000, .wMonth = 1, .wDay = 1, .wHour = UPDATE_HOUR };
    RECT at = place_of(page, IDC_AT);
    int gap = at.left - place_of(page, IDC_DAY).right, i, end;
    WCHAR text[64];

    set_intro(page);
    make_link(page);
    for (i = 0; i < (int)ARRAYSIZE(unused); i++) ShowWindow(GetDlgItem(page, unused[i]), SW_HIDE);
    xp_string(STR_EVERY_DAY, L"Every day", text, ARRAYSIZE(text));
    end = make_list(page, IDC_DAY, text, place_of(page, IDC_DAY).left) + gap;
    SetWindowPos(GetDlgItem(page, IDC_AT), NULL, end, at.top, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    EnableWindow(GetDlgItem(page, IDC_AT), FALSE);
    GetTimeFormatW(LOCALE_USER_DEFAULT, TIME_NOSECONDS, &time, NULL, text, ARRAYSIZE(text));
    make_list(page, IDC_TIME, text, end + at.right - at.left + gap);
    EnableWindow(GetDlgItem(page, IDC_DOWNLOAD), saved == UPDATES_DOWNLOAD);
    EnableWindow(GetDlgItem(page, IDC_NOTIFY), saved == UPDATES_NOTIFY);
    /* Not CheckRadioButton: the four IDs are not in the order of the choices. */
    CheckDlgButton(page, saved == UPDATES_ON ? IDC_AUTOMATIC : saved == UPDATES_DOWNLOAD ? IDC_DOWNLOAD
                       : saved == UPDATES_NOTIFY ? IDC_NOTIFY : IDC_OFF, BST_CHECKED);
}

static INT_PTR CALLBACK updates_page(HWND page, UINT message, WPARAM wparam, LPARAM lparam)
{
    static HFONT bold;
    const NMHDR *header = (const NMHDR *)lparam;
    LOGFONTW font;

    switch (message)
    {
    case WM_INITDIALOG:
        GetObjectW((HFONT)SendMessageW(page, WM_GETFONT, 0, 0), sizeof(font), &font);
        font.lfWeight = FW_BOLD;
        lstrcpyW(font.lfFaceName, L"Tahoma"); /* has a bold cut of its own */
        bold = CreateFontIndirectW(&font);
        SendDlgItemMessageW(page, IDC_TITLE, WM_SETFONT, (WPARAM)bold, 0);
        fill(page);
        return TRUE;
    case WM_DESTROY:
        DeleteObject(bold);
        break;
    case WM_COMMAND:
        if (HIWORD(wparam) != BN_CLICKED || LOWORD(wparam) < IDC_NOTIFY || LOWORD(wparam) > IDC_AUTOMATIC) break;
        if (chosen(page) == saved) PropSheet_UnChanged(GetParent(page), page);
        else PropSheet_Changed(GetParent(page), page);
        return TRUE;
    case WM_NOTIFY:
        if (header->code == PSN_APPLY)
        {
            SetWindowLongPtrW(page, DWLP_MSGRESULT, apply(page) ? PSNRET_NOERROR : PSNRET_INVALID_NOCHANGEPAGE);
            return TRUE;
        }
        if ((header->code == NM_CLICK || header->code == NM_RETURN) && header->idFrom == IDC_HOW)
        {
            ShellExecuteW(page, NULL, L"C:\\windows\\system32\\helpctr.exe", L"automatic_updates", NULL, SW_SHOWNORMAL);
            return TRUE;
        }
    }
    return FALSE;
}

/* ---- The applet --------------------------------------------------------- */

static void show_sheet(HWND owner)
{
    INITCOMMONCONTROLSEX controls = { sizeof(controls), ICC_WIN95_CLASSES | ICC_LINK_CLASS };
    struct request request = {.length = 0};
    PROPSHEETHEADERW header;
    PROPSHEETPAGEW page;
    WCHAR caption[64];
    char reply[512];
    HWND open;
    DWORD error;

    xp_string(STR_NAME, L"Automatic Updates", caption, ARRAYSIZE(caption));
    if ((open = FindWindowW((const WCHAR *)WC_DIALOG, caption)) && IsWindowVisible(open))
    {
        SetForegroundWindow(open);
        return;
    }
    if (!xp)
    {
        say(owner, L"Automatic Updates needs wuaucpl.cpl from the Windows XP CD.\nRun LunaticOS's setup again to add it.");
        return;
    }
    InitCommonControlsEx(&controls);
    add_line(&request, "op", L"status");
    if ((error = run_waiting(owner, SECURITY_HELPER, &request, reply, sizeof(reply), HELPER_MS)))
    {
        show_error(owner, error);
        return;
    }
    saved = security_number(reply, "updates");
    ZeroMemory(&page, sizeof(page));
    page.dwSize = sizeof(page);
    page.hInstance = xp;
    page.pszTemplate = MAKEINTRESOURCEW(DLG_PAGE);
    page.pfnDlgProc = updates_page;
    ZeroMemory(&header, sizeof(header));
    header.dwSize = sizeof(header);
    header.dwFlags = PSH_NOCONTEXTHELP | PSH_USEHICON | PSH_PROPSHEETPAGE;
    header.hwndParent = owner;
    header.hInstance = self;
    header.hIcon = xp_icon(16);
    header.pszCaption = caption;
    header.nPages = 1;
    header.ppsp = &page;
    PropertySheetW(&header);
}

LONG CALLBACK CPlApplet(HWND window, UINT message, LPARAM first, LPARAM second)
{
    /* control.exe's window is hidden: then the sheet goes without an owner, and has a taskbar button. */
    HWND owner = window && IsWindowVisible(window) ? window : NULL;

    (void)first;
    switch (message)
    {
    case CPL_INIT:
        return TRUE;
    case CPL_GETCOUNT:
        return 1;
    case CPL_INQUIRE:
    {
        CPLINFO *info = (CPLINFO *)second;

        /* The resources are not in this file: CPL_NEWINQUIRE has them. */
        info->idIcon = info->idName = info->idInfo = CPL_DYNAMIC_RES;
        info->lData = 0;
        return 0;
    }
    case CPL_NEWINQUIRE:
    {
        NEWCPLINFOW *info = (NEWCPLINFOW *)second;

        ZeroMemory(info, sizeof(*info));
        info->dwSize = sizeof(*info);
        xp_string(STR_NAME, L"Automatic Updates", info->szName, ARRAYSIZE(info->szName));
        xp_string(STR_INFO, L"Set up Windows to automatically deliver important updates", info->szInfo,
                  ARRAYSIZE(info->szInfo));
        info->hIcon = xp_icon(32);
        return 0;
    }
    case CPL_DBLCLK:
        show_sheet(owner);
        return 0;
    case CPL_STARTWPARMSW:
        show_sheet(owner);
        return TRUE;
    }
    return 0;
}

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, void *reserved)
{
    (void)reserved;
    if (reason == DLL_PROCESS_ATTACH)
    {
        self = instance;
        DisableThreadLibraryCalls(instance);
    }
    return TRUE;
}
