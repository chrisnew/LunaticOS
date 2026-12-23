/* A program on a desktop of its own (Wine patch L0022): the word DESKTOP=640x480
 * among its settings in HKCU\Software\win4wine\Compatibility.
 *
 *   compat-desktop-test.exe         the checks; exit code 0 and PASS when all pass
 *   compat-desktop-test.exe show    a window with the size of the screen that this process sees
 *   compat-desktop-test.exe full [WIDTH HEIGHT]
 *                                   as an old game: sets that mode and covers the screen until Escape or a click
 *   compat-desktop-test.exe hold    the same, and holds the mouse as Half-Life does
 *
 * It copies itself to C:\compat desktop probe, keeps settings for the copies there
 * and runs them; all of it is removed again. */
#include <windows.h>
#include <stdio.h>
#include <wchar.h>

#define OURS L"Software\\win4wine\\Compatibility"
#define FOLDER L"C:\\compat desktop probe"
#define FIRST FOLDER L"\\First.exe"
#define SECOND FOLDER L"\\Second.exe"
#define DESKTOP L"Compat 640x480 First.exe"

static int failures;

static DWORD screen(void)
{
    return GetSystemMetrics(SM_CXSCREEN) << 16 | GetSystemMetrics(SM_CYSCREEN);
}

/* The screen's size as a program sees it, once it has a window. */
static DWORD screen_with_window(void)
{
    HWND window = CreateWindowW(L"static", L"probe", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 0, 0, 200, 100, NULL, NULL, NULL, NULL);
    DWORD size = screen();
    RECT area;

    GetWindowRect(GetDesktopWindow(), &area);
    if (size != (DWORD)((area.right - area.left) << 16 | (area.bottom - area.top))) size = 1;
    DestroyWindow(window);
    return size;
}

static DWORD change_mode(int width, int height)
{
    DEVMODEW mode = { .dmSize = sizeof(mode), .dmFields = DM_PELSWIDTH | DM_PELSHEIGHT, .dmPelsWidth = width, .dmPelsHeight = height };
    LONG status;

    screen_with_window();
    if ((status = ChangeDisplaySettingsW(&mode, CDS_FULLSCREEN))) return 0x1000 + status;
    return screen();
}

/* A game's window: the screen's corners, its size, the last key and the mouse. */
static LRESULT CALLBACK game_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    static WCHAR last[100] = L"";
    WCHAR text[300];
    PAINTSTRUCT paint;
    RECT area;

    switch (message)
    {
    case WM_MOUSEMOVE:
        swprintf(last, 100, L"mouse %d,%d", (short)LOWORD(lparam), (short)HIWORD(lparam));
        InvalidateRect(window, NULL, TRUE);
        return 0;
    case WM_KEYDOWN:
        if (wparam != VK_ESCAPE)
        {
            swprintf(last, 100, L"key %#x", (unsigned int)wparam);
            InvalidateRect(window, NULL, TRUE);
            return 0;
        }
        /* fall through */
    case WM_LBUTTONDOWN:
    case WM_CLOSE:
        DestroyWindow(window);
        return 0;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    case WM_PAINT:
        BeginPaint(window, &paint);
        GetClientRect(window, &area);
        FrameRect(paint.hdc, &area, GetStockObject(WHITE_BRUSH));
        MoveToEx(paint.hdc, 0, 0, NULL);
        LineTo(paint.hdc, area.right, area.bottom);
        swprintf(text, 300, L"The game's screen is %d x %d.\n%ls", GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN), last);
        DrawTextW(paint.hdc, text, -1, &area, DT_CENTER);
        EndPaint(window, &paint);
        return 0;
    }
    return DefWindowProcW(window, message, wparam, lparam);
}

static int full(int width, int height, BOOL hold)
{
    DEVMODEW mode = { .dmSize = sizeof(mode), .dmFields = DM_PELSWIDTH | DM_PELSHEIGHT, .dmPelsWidth = width, .dmPelsHeight = height };
    WNDCLASSW class = { .lpfnWndProc = game_proc, .lpszClassName = L"game", .hbrBackground = GetStockObject(GRAY_BRUSH) };
    MSG message;
    LONG status;

    RegisterClassW(&class);
    if ((status = ChangeDisplaySettingsW(&mode, CDS_FULLSCREEN))) printf("mode: %ld\n", status);
    CreateWindowExW(WS_EX_TOPMOST, L"game", L"Game", WS_POPUP | WS_VISIBLE, 0, 0, width, height, NULL, NULL, NULL, NULL);
    if (hold) SetTimer(NULL, 0, 20, NULL);
    while (GetMessageW(&message, NULL, 0, 0))
    {
        if (message.message == WM_TIMER && !message.hwnd)
        {
            RECT area = { 0, 0, width - 1, height - 1 };  /* all of the screen would be no lock */
            ClipCursor(&area);
            SetCursorPos(width / 2, height / 2);
        }
        DispatchMessageW(&message);
    }
    return 0;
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

static DWORD run(const WCHAR *program, const WCHAR *arguments)
{
    HANDLE process = start(program, arguments);
    DWORD code = ~0u;

    if (WaitForSingleObject(process, 20000)) TerminateProcess(process, code);
    GetExitCodeProcess(process, &code);
    CloseHandle(process);
    return code;
}

static BOOL desktop_exists(void)
{
    HDESK desktop = OpenDesktopW(DESKTOP, 0, FALSE, DESKTOP_READOBJECTS);
    if (desktop) CloseDesktop(desktop);
    return desktop != NULL;
}

/* Whether the desktop comes or goes within the time. */
static BOOL wait_desktop(BOOL there, int seconds)
{
    int i;
    for (i = 0; i < seconds * 10; i++)
    {
        if (desktop_exists() == there) return TRUE;
        Sleep(100);
    }
    return FALSE;
}

static void setting(const WCHAR *program, const WCHAR *value)
{
    HKEY key;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, OURS, 0, NULL, 0, KEY_SET_VALUE | KEY_WOW64_64KEY, NULL, &key, NULL)) return;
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

int wmain(int argc, WCHAR **argv)
{
    static const DWORD small = 640 << 16 | 480, medium = 800 << 16 | 600;
    WCHAR self[MAX_PATH], text[100];
    const WCHAR *what = argc > 1 ? argv[1] : L"";
    HANDLE process;
    DWORD own;

    if (!wcscmp(what, L"show"))
    {
        swprintf(text, 100, L"This program sees a screen of %d x %d.", GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN));
        MessageBoxW(NULL, text, L"Desktop probe", MB_OK);
        return 0;
    }
    if (!wcscmp(what, L"full")) return argc > 3 ? full(_wtoi(argv[2]), _wtoi(argv[3]), FALSE) : full(640, 480, FALSE);
    if (!wcscmp(what, L"hold")) return full(640, 480, TRUE);
    if (!wcscmp(what, L"early")) return screen();
    if (!wcscmp(what, L"size")) return screen_with_window();
    if (!wcscmp(what, L"mode")) return change_mode(800, 600);
    if (!wcscmp(what, L"low")) return change_mode(320, 240);
    if (!wcscmp(what, L"child")) return run(SECOND, L"size");
    if (!wcscmp(what, L"self")) return run(FIRST, L"size");
    if (!wcscmp(what, L"stay"))
    {
        screen_with_window();
        Sleep(20000);
        return 0;
    }

    SetErrorMode(SEM_NOGPFAULTERRORBOX | SEM_FAILCRITICALERRORS);
    own = screen_with_window();
    if (own == small)
    {
        printf("FAIL the screen itself is 640x480: nothing to tell apart\n");
        return 1;
    }
    GetModuleFileNameW(NULL, self, MAX_PATH);
    CreateDirectoryW(FOLDER, NULL);
    SetEnvironmentVariableW(L"__COMPAT_LAYER", NULL);
    if (!CopyFileW(self, FIRST, FALSE) || !CopyFileW(self, SECOND, FALSE))
    {
        printf("FAIL cannot copy itself\n");
        return 1;
    }
    check("no setting", run(FIRST, L"size"), own);

    setting(FIRST, L"WIN98 DESKTOP=640x480 ONECPU");
    check("before a window", run(FIRST, L"early"), small);
    check("with a window", run(FIRST, L"size"), small);
    check("its child", run(FIRST, L"child"), small);
    check("itself once more", run(FIRST, L"self"), small);
    check("other program", run(SECOND, L"size"), own);
    check("changes its mode", run(FIRST, L"mode"), medium);
    check("changes to 320x240", run(FIRST, L"low"), 320 << 16 | 240);
    check("the screen after that", screen(), own);
    check("the desktop ends", wait_desktop(FALSE, 10), TRUE);

    /* two at a time are on one desktop, which goes when the last one is killed, as after a crash */
    process = start(FIRST, L"stay");
    check("the desktop comes", wait_desktop(TRUE, 10), TRUE);
    check("a second beside it", run(FIRST, L"size"), small);
    Sleep(2000);
    check("the desktop stays", desktop_exists(), TRUE);
    TerminateProcess(process, 0);
    CloseHandle(process);
    check("the desktop ends after a kill", wait_desktop(FALSE, 10), TRUE);

    setting(FIRST, L"DESKTOP=800x600");
    check("800x600", run(FIRST, L"size"), medium);
    setting(FIRST, L"DESKTOP=large");
    check("no size", run(FIRST, L"size"), own);
    setting(FIRST, L"DESKTOP=");
    check("empty", run(FIRST, L"size"), own);
    setting(FIRST, NULL);

    Sleep(1500); /* the last desktops end */
    DeleteFileW(FIRST);
    DeleteFileW(SECOND);
    RemoveDirectoryW(FOLDER);
    if (!failures) printf("PASS\n");
    return failures != 0;
}
