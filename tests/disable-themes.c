/* A program without visual styles (Wine patch L0024): the word DISABLETHEMES among
 * its compatibility layers, as XP's "Disable visual themes".
 *
 *   disable-themes-test.exe         the checks; exit code 0 and PASS when all pass
 *   disable-themes-test.exe show    a window with a menu, buttons and scroll bars, to look at
 *
 * Needs a session with a visual style that is on and has a second colour scheme (XP's
 * Luna). It copies itself to C:\disable themes probe, keeps layers for the copies there and
 * runs them, and changes the colour scheme for a moment; all of it is undone again, but
 * applying a scheme writes its sizes anew: the user's own (MenuHeight, BorderWidth) may
 * differ afterwards. Save user.reg first in a prefix that matters. */
#include <windows.h>
#include <uxtheme.h>
#include <stdio.h>
#include <wchar.h>

#define LAYERS L"Software\\Microsoft\\Windows NT\\CurrentVersion\\AppCompatFlags\\Layers"
#define OURS L"Software\\win4wine\\Compatibility"
#define FOLDER L"C:\\disable themes probe"
#define FIRST FOLDER L"\\First.exe"
#define SECOND FOLDER L"\\Second.exe"

/* What a program sees, bit by bit; the exit code of a copy. */
#define ACTIVE 1       /* IsThemeActive */
#define THEMED 2       /* IsAppThemed */
#define DATA 4         /* OpenThemeData without a window */
#define WINDOW_DATA 8  /* and for a window */
#define NAME 16        /* GetCurrentThemeName */
#define PROPERTIES 32  /* GetThemeAppProperties */
#define BUTTON 64      /* the caption buttons have the style's width */
#define ALL 127
#define CHANGED 256    /* WM_THEMECHANGED came */
#define NEW_COLOR 512  /* and the name of the colour scheme is another one */

static int failures;
static BOOL changed;

static LRESULT CALLBACK window_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == WM_THEMECHANGED) changed = TRUE;
    if (message == WM_DESTROY) PostQuitMessage(0);
    return DefWindowProcW(window, message, wparam, lparam);
}

static HWND make_window(DWORD style, HMENU menu)
{
    WNDCLASSW class = { .lpfnWndProc = window_proc, .lpszClassName = L"DisableThemesProbe",
                        .hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1), .hCursor = LoadCursorW(NULL, (WCHAR *)IDC_ARROW) };
    RegisterClassW(&class);
    return CreateWindowW(class.lpszClassName, L"Visual styles probe", style, 200, 100, 400, 300, NULL, menu, NULL, NULL);
}

/* The style's width of a caption button differs from the stored one with Luna. */
static BOOL style_button(void)
{
    typedef int (WINAPI *metrics_t)(int);
    metrics_t classic = (metrics_t)(void *)GetProcAddress(GetModuleHandleW(L"uxtheme.dll"), MAKEINTRESOURCEA(43));
    return classic && classic(SM_CXSIZE) != GetSystemMetrics(SM_CXSIZE);
}

static DWORD look(HWND window, WCHAR color[64])
{
    WCHAR file[MAX_PATH];
    DWORD seen = 0;
    HTHEME theme;

    if (IsThemeActive()) seen |= ACTIVE;
    if (IsAppThemed()) seen |= THEMED;
    if ((theme = OpenThemeData(NULL, L"Button"))) { seen |= DATA; CloseThemeData(theme); }
    if ((theme = OpenThemeData(window, L"ScrollBar"))) { seen |= WINDOW_DATA; CloseThemeData(theme); }
    color[0] = 0;
    if (SUCCEEDED(GetCurrentThemeName(file, MAX_PATH, color, 64, NULL, 0))) seen |= NAME;
    if (GetThemeAppProperties()) seen |= PROPERTIES;
    if (style_button()) seen |= BUTTON;
    return seen;
}

static void pump(DWORD time)
{
    DWORD end = GetTickCount() + time;
    MSG message;

    while ((int)(end - GetTickCount()) > 0)
    {
        while (PeekMessageW(&message, NULL, 0, 0, PM_REMOVE)) DispatchMessageW(&message);
        MsgWaitForMultipleObjects(0, NULL, FALSE, 50, QS_ALLINPUT);
    }
}

/* Say that it is ready, wait until the colour scheme has changed, and look again. */
static DWORD watch(void)
{
    HANDLE ready = OpenEventW(EVENT_ALL_ACCESS, FALSE, L"DisableThemesReady");
    HANDLE go = OpenEventW(EVENT_ALL_ACCESS, FALSE, L"DisableThemesGo");
    HWND window = make_window(WS_OVERLAPPEDWINDOW | WS_VISIBLE, NULL);
    WCHAR before[64], after[64];
    DWORD seen = look(window, before), end = GetTickCount() + 15000;

    pump(300);
    changed = FALSE;
    SetEvent(ready);
    while (WaitForSingleObject(go, 0) && (int)(end - GetTickCount()) > 0) pump(50);
    pump(700); /* user32 looks at the button width twice a second */
    if (look(window, after) != seen) return 0x8000;
    if (changed) seen |= CHANGED;
    if (wcscmp(before, after)) seen |= NEW_COLOR;
    DestroyWindow(window);
    return seen;
}

static HANDLE start(const WCHAR *program, const WCHAR *arguments)
{
    STARTUPINFOW startup = { .cb = sizeof(startup) };
    PROCESS_INFORMATION process;
    WCHAR line[MAX_PATH * 2];

    swprintf(line, sizeof(line) / sizeof(*line), L"\"%ls\" %ls", program, arguments);
    if (!CreateProcessW(program, line, NULL, NULL, FALSE, 0, NULL, NULL, &startup, &process)) return NULL;
    CloseHandle(process.hThread);
    return process.hProcess;
}

static DWORD finish(HANDLE process)
{
    DWORD code = ~0u;
    WaitForSingleObject(process, 30000);
    GetExitCodeProcess(process, &code);
    CloseHandle(process);
    return code;
}

static DWORD run(const WCHAR *program, const WCHAR *arguments)
{
    return finish(start(program, arguments));
}

static void layer(const WCHAR *key_name, const WCHAR *program, const WCHAR *value)
{
    HKEY key;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, key_name, 0, NULL, 0, KEY_SET_VALUE | KEY_WOW64_64KEY, NULL, &key, NULL)) return;
    if (value) RegSetValueExW(key, program, 0, REG_SZ, (const BYTE *)value, (wcslen(value) + 1) * sizeof(WCHAR));
    else RegDeleteValueW(key, program);
    RegCloseKey(key);
}

static void check(const char *what, DWORD got, DWORD expected)
{
    if (got == expected) return;
    failures++;
    printf("FAIL %s: %#lx, expected %#lx\n", what, got, expected);
}

/* A program that runs while the colour scheme changes; also one that changes it itself. */
static void check_change(void)
{
    typedef HRESULT (WINAPI *set_t)(const WCHAR *, const WCHAR *, const WCHAR *, UINT);
    set_t set_style = (set_t)(void *)GetProcAddress(GetModuleHandleW(L"uxtheme.dll"), MAKEINTRESOURCEA(65));
    HANDLE ready = CreateEventW(NULL, FALSE, FALSE, L"DisableThemesReady"), without, with;
    HANDLE go = CreateEventW(NULL, TRUE, FALSE, L"DisableThemesGo");
    WCHAR file[MAX_PATH], color[64], size[64];
    const WCHAR *other;
    HRESULT result;

    if (!set_style || FAILED(GetCurrentThemeName(file, MAX_PATH, color, 64, size, 64)))
    {
        check("the style's name", 0, 1);
        return;
    }
    other = lstrcmpiW(color, L"Metallic") ? L"Metallic" : L"NormalColor";
    without = start(FIRST, L"watch");
    WaitForSingleObject(ready, 15000);
    with = start(SECOND, L"watch");
    WaitForSingleObject(ready, 15000);
    if (FAILED(result = set_style(file, other, size, 0))) check("another colour scheme", result, 0);
    SetEvent(go);
    check("without styles after a change", finish(without), CHANGED);
    check("with styles after a change", finish(with), ALL | CHANGED | NEW_COLOR);
    set_style(file, color, size, 0);
    CloseHandle(ready);
    CloseHandle(go);
}

static int show(void)
{
    HMENU menu = CreateMenu(), popup = CreatePopupMenu();
    HWND window;
    MSG message;

    AppendMenuW(popup, MF_STRING, 1, L"&Open");
    AppendMenuW(popup, MF_STRING | MF_CHECKED, 2, L"&Checked");
    AppendMenuW(popup, MF_SEPARATOR, 0, NULL);
    AppendMenuW(popup, MF_STRING | MF_GRAYED, 3, L"&Grayed");
    AppendMenuW(menu, MF_POPUP, (UINT_PTR)popup, L"&File");
    window = make_window(WS_OVERLAPPEDWINDOW | WS_VISIBLE | WS_VSCROLL | WS_HSCROLL | WS_CLIPCHILDREN, menu);
    CreateWindowW(L"button", L"Button", WS_CHILD | WS_VISIBLE, 20, 20, 90, 25, window, NULL, NULL, NULL);
    CreateWindowW(L"button", L"Check box", WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX, 20, 60, 120, 20, window, NULL, NULL, NULL);
    CreateWindowW(L"edit", L"Text", WS_CHILD | WS_VISIBLE | WS_VSCROLL | ES_MULTILINE | WS_BORDER, 170, 20, 160, 100, window,
                  NULL, NULL, NULL);
    while (GetMessageW(&message, NULL, 0, 0) > 0)
    {
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }
    return 0;
}

int wmain(int argc, WCHAR **argv)
{
    WCHAR self[MAX_PATH], color[64];
    DWORD seen;

    if (argc > 1 && !wcscmp(argv[1], L"show")) return show();
    if (argc > 1 && !wcscmp(argv[1], L"look")) return look(make_window(WS_OVERLAPPEDWINDOW, NULL), color);
    if (argc > 1 && !wcscmp(argv[1], L"child")) return run(SECOND, L"look");
    if (argc > 1 && !wcscmp(argv[1], L"watch")) return watch();

    GetModuleFileNameW(NULL, self, MAX_PATH);
    SetEnvironmentVariableW(L"__COMPAT_LAYER", NULL);
    if ((seen = look(make_window(WS_OVERLAPPEDWINDOW, NULL), color)) != ALL)
    {
        printf("FAIL needs a visual style that is on: %#lx, expected %#x\n", seen, ALL);
        return 1;
    }
    CreateDirectoryW(FOLDER, NULL);
    if (!CopyFileW(self, FIRST, FALSE) || !CopyFileW(self, SECOND, FALSE))
    {
        printf("FAIL cannot copy itself\n");
        return 1;
    }
    check("no layers", run(FIRST, L"look"), ALL);
    layer(OURS, FIRST, L"DISABLETHEMES");
    check("ours", run(FIRST, L"look"), 0);
    check("other program", run(SECOND, L"look"), ALL);
    check("child", run(FIRST, L"child"), 0);
    layer(OURS, SECOND, L"WIN2000");
    check("child with its own", run(FIRST, L"child"), ALL);
    layer(OURS, SECOND, NULL);
    check_change();
    layer(OURS, FIRST, L"WIN98 disablethemes ONECPU");
    check("among others", run(FIRST, L"look"), 0);
    layer(OURS, FIRST, L"DISABLETHEMESX XDISABLETHEMES");
    check("other words", run(FIRST, L"look"), ALL);
    layer(OURS, FIRST, NULL);
    layer(LAYERS, FIRST, L"256COLOR DISABLETHEMES");
    check("Windows' own", run(FIRST, L"look"), 0);
    layer(LAYERS, FIRST, L"~ DISABLETHEMES");
    check("as later Windows write it", run(FIRST, L"look"), 0);
    layer(LAYERS, FIRST, NULL);
    SetEnvironmentVariableW(L"__COMPAT_LAYER", L"DISABLETHEMES");
    check("the variable", run(FIRST, L"look"), 0);

    DeleteFileW(FIRST);
    DeleteFileW(SECOND);
    RemoveDirectoryW(FOLDER);
    if (!failures) printf("PASS\n");
    return failures != 0;
}
