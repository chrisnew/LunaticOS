#define _WIN32_WINNT 0x0501
#include <windows.h>
#include <commctrl.h>
#include <shellapi.h>
#include <wchar.h>

#include "window.h"

enum { UPDATE_AVAILABLE = 1, CAN_ROLL_BACK = 2, BUSY = 4 };

struct dialog {
    const WCHAR *directory;
    BOOL german;
    BOOL busy;
    FILETIME displayed;
    HFONT heading;
};

static const WCHAR *label(const struct dialog *app, const WCHAR *english, const WCHAR *german)
{
    return app->german ? german : english;
}

static BOOL path_for(const struct dialog *app, const WCHAR *name, WCHAR *path)
{
    int result = _snwprintf(path, 4096, L"%ls\\%ls", app->directory, name);
    return result > 0 && result < 4096;
}

static void busy(HWND window, struct dialog *app, BOOL enabled)
{
    app->busy = enabled;
    HWND progress = GetDlgItem(window, IDC_PROGRESS);
    SendMessageW(progress, PBM_SETMARQUEE, enabled, 45);
    ShowWindow(progress, enabled ? SW_SHOW : SW_HIDE);
    if (enabled)
    {
        EnableWindow(GetDlgItem(window, IDC_CHECK), FALSE);
        EnableWindow(GetDlgItem(window, IDC_PREPARE), FALSE);
        EnableWindow(GetDlgItem(window, IDC_ROLLBACK), FALSE);
        EnableWindow(GetDlgItem(window, IDCANCEL), FALSE);
    }
}

static WCHAR *line(WCHAR **cursor)
{
    WCHAR *start = *cursor;
    WCHAR *end = wcschr(start, L'\n');
    if (end)
    {
        *end = 0;
        *cursor = end + 1;
    }
    else *cursor = start + wcslen(start);
    return start;
}

static void refresh(HWND window, struct dialog *app)
{
    static const int labels[] = {
        IDC_CHANNEL, IDC_ACTIVE, IDC_RELEASE, IDC_SUBJECT, IDC_DOWNLOAD_SIZE, IDC_MESSAGE
    };
    WCHAR path[4096], *record, *cursor;
    FILETIME modified;
    BY_HANDLE_FILE_INFORMATION info;
    DWORD bytes;
    int flags;

    if (!path_for(app, L"view", path)) return;
    HANDLE file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE, NULL,
                              OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE) return;

    if (!GetFileInformationByHandle(file, &info) || info.nFileSizeHigh ||
        !info.nFileSizeLow || info.nFileSizeLow > 32768 ||
        info.nFileSizeLow % sizeof(WCHAR))
    {
        CloseHandle(file);
        return;
    }
    modified = info.ftLastWriteTime;
    if (!CompareFileTime(&modified, &app->displayed))
    {
        CloseHandle(file);
        return;
    }
    record = HeapAlloc(GetProcessHeap(), 0, info.nFileSizeLow + sizeof(WCHAR));
    if (!record)
    {
        CloseHandle(file);
        return;
    }
    if (!ReadFile(file, record, info.nFileSizeLow, &bytes, NULL) || bytes != info.nFileSizeLow)
    {
        CloseHandle(file);
        HeapFree(GetProcessHeap(), 0, record);
        return;
    }
    CloseHandle(file);
    app->displayed = modified;
    record[bytes / sizeof(WCHAR)] = 0;
    cursor = record;
    flags = _wtoi(line(&cursor));
    for (size_t i = 0; i < ARRAYSIZE(labels); i++)
        SetDlgItemTextW(window, labels[i], line(&cursor));
    HWND history = GetDlgItem(window, IDC_HISTORY);
    SendMessageW(history, LB_RESETCONTENT, 0, 0);
    while (*cursor)
        SendMessageW(history, LB_ADDSTRING, 0, (LPARAM)line(&cursor));
    busy(window, app, !!(flags & BUSY));
    if (!app->busy)
    {
        EnableWindow(GetDlgItem(window, IDC_CHECK), TRUE);
        EnableWindow(GetDlgItem(window, IDC_PREPARE), !!(flags & UPDATE_AVAILABLE));
        EnableWindow(GetDlgItem(window, IDC_ROLLBACK), !!(flags & CAN_ROLL_BACK));
        EnableWindow(GetDlgItem(window, IDCANCEL), TRUE);
    }
    HeapFree(GetProcessHeap(), 0, record);
}

static void request(HWND window, struct dialog *app, const WCHAR *command)
{
    WCHAR path[4096];
    if (app->busy || !path_for(app, command, path)) return;
    HANDLE file = CreateFileW(path, GENERIC_WRITE, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE)
    {
        SetDlgItemTextW(window, IDC_MESSAGE, label(app, L"Could not send the request.",
                                                 L"Die Anfrage konnte nicht gesendet werden."));
        return;
    }
    CloseHandle(file);
    SetDlgItemTextW(window, IDC_MESSAGE, label(app, L"Please wait…", L"Bitte warten…"));
    busy(window, app, TRUE);
}

static void initialise(HWND window, struct dialog *app)
{
    LOGFONTW heading;
    HFONT font = (HFONT)SendMessageW(window, WM_GETFONT, 0, 0);
    if (GetObjectW(font, sizeof(heading), &heading))
    {
        heading.lfWeight = FW_BOLD;
        heading.lfHeight = MulDiv(heading.lfHeight, 3, 2);
        app->heading = CreateFontIndirectW(&heading);
        SendDlgItemMessageW(window, IDC_HEADING, WM_SETFONT, (WPARAM)app->heading, TRUE);
    }
    SetDlgItemTextW(window, IDC_CHECK, label(app, L"&Check for updates", L"Nach &Updates suchen"));
    SetDlgItemTextW(window, IDC_PREPARE, label(app, L"&Prepare", L"&Vorbereiten"));
    SetDlgItemTextW(window, IDC_ROLLBACK, label(app, L"Previous &version", L"&Vorherige Version"));
    SetDlgItemTextW(window, IDCANCEL, label(app, L"Close", L"Schließen"));
    SetDlgItemTextW(window, IDC_RELEASE_BOX, label(app, L"Available update", L"Verfügbares Update"));
    SetDlgItemTextW(window, IDC_HISTORY_BOX, label(app, L"Update history", L"Updateverlauf"));
    busy(window, app, TRUE);
    refresh(window, app);
    SetTimer(window, 1, 150, NULL);
}

static void moon(DRAWITEMSTRUCT *item)
{
    RECT r = item->rcItem;
    int padding = (r.right - r.left) / 8;
    HBRUSH fill = CreateSolidBrush(RGB(77, 66, 141));
    FillRect(item->hDC, &r, GetSysColorBrush(COLOR_BTNFACE));
    HGDIOBJ before = SelectObject(item->hDC, fill);
    HGDIOBJ pen = SelectObject(item->hDC, GetStockObject(NULL_PEN));
    Ellipse(item->hDC, r.left, r.top, r.right, r.bottom);
    SelectObject(item->hDC, GetStockObject(WHITE_BRUSH));
    Ellipse(item->hDC, r.left + padding * 2, r.top + padding, r.right - padding, r.bottom - padding);
    SelectObject(item->hDC, fill);
    Ellipse(item->hDC, r.left + padding * 4, r.top + padding / 2, r.right - padding / 2, r.bottom - padding * 3);
    SelectObject(item->hDC, pen);
    SelectObject(item->hDC, before);
    DeleteObject(fill);
}

static INT_PTR CALLBACK dialog_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    struct dialog *app = (struct dialog *)GetWindowLongPtrW(window, DWLP_USER);
    switch (message)
    {
    case WM_INITDIALOG:
        app = (struct dialog *)lparam;
        SetWindowLongPtrW(window, DWLP_USER, (LONG_PTR)app);
        initialise(window, app);
        return TRUE;
    case WM_TIMER:
        refresh(window, app);
        return TRUE;
    case WM_DRAWITEM:
        if (wparam == IDC_MOON)
        {
            moon((DRAWITEMSTRUCT *)lparam);
            return TRUE;
        }
        break;
    case WM_COMMAND:
        switch (LOWORD(wparam))
        {
        case IDC_CHECK: request(window, app, L"check"); return TRUE;
        case IDC_PREPARE: request(window, app, L"prepare"); return TRUE;
        case IDC_ROLLBACK: request(window, app, L"rollback"); return TRUE;
        case IDCANCEL: if (!app->busy) EndDialog(window, 0); return TRUE;
        }
        break;
    case WM_CLOSE:
        if (!app->busy) EndDialog(window, 0);
        return TRUE;
    case WM_DESTROY:
        KillTimer(window, 1);
        if (app->heading) DeleteObject(app->heading);
        break;
    }
    return FALSE;
}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE previous, WCHAR *command, int show)
{
    int argc;
    WCHAR **argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    struct dialog app = {0};
    INITCOMMONCONTROLSEX controls = {sizeof(controls), ICC_PROGRESS_CLASS};
    (void)previous;
    (void)command;
    (void)show;
    if (!argv) return 1;
    if (argc != 3)
    {
        LocalFree(argv);
        return 1;
    }
    app.directory = argv[1];
    app.german = !wcscmp(argv[2], L"de");
    InitCommonControlsEx(&controls);
    INT_PTR result = DialogBoxParamW(instance, MAKEINTRESOURCEW(IDD_UPDATE), NULL, dialog_proc, (LPARAM)&app);
    LocalFree(argv);
    return result < 0 ? 1 : (int)result;
}
