/* A screen saver's preview ends when it is told to. Display Properties starts
 * "NAME.scr /p HWND" for its small monitor, waits until it is idle
 * (WaitForInputIdle), and the saver draws into a child of that window from its
 * own process. For another saver, another tab or OK, it sends WM_CLOSE to that
 * child. This probe does the same, or takes the window away:
 *   next    WM_CLOSE to the saver's window
 *   close   DestroyWindow on the dialog around it
 *   none    nothing: the saver should still run (it checks the check)
 * Usage: saver-preview-test.exe SAVER.scr WAY [MS]
 *   MS      how long the preview runs before, from its first idle moment (default
 *           3000). XP's 3D savers wait there for half a second before they draw:
 *           0 to 400 ends them in that wait, as choosing the next saver soon does
 * Prints PASS or FAIL (exit status 1); a saver that is left over is ended.
 * Not checked: a dialog whose process is killed. Its child gets WM_NCDESTROY but
 * no WM_DESTROY, on Windows too (Wine's user32 test "destroy child on thread
 * exit"), so the saver stays. */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static LRESULT CALLBACK proc(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam)
{
    return DefWindowProcA(hwnd, msg, wparam, lparam);
}

/* Lets this thread's messages through for MS, as a dialog does. TRUE when PROCESS ended. */
static BOOL pump(HANDLE process, DWORD ms)
{
    DWORD start = GetTickCount(), now;
    MSG msg;

    while ((now = GetTickCount() - start) < ms)
    {
        if (MsgWaitForMultipleObjects(1, &process, FALSE, ms - now, QS_ALLINPUT) == WAIT_OBJECT_0) return TRUE;
        while (PeekMessageA(&msg, NULL, 0, 0, PM_REMOVE)) DispatchMessageA(&msg);
    }
    return WaitForSingleObject(process, 0) == WAIT_OBJECT_0;
}

int main(int argc, char **argv)
{
    WNDCLASSA wc = {.lpfnWndProc = proc, .hInstance = GetModuleHandleA(NULL), .lpszClassName = "saver-preview",
                    .hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1)};
    STARTUPINFOA si = {.cb = sizeof(si)};
    PROCESS_INFORMATION pi;
    HWND window, monitor, child;
    char line[MAX_PATH + 40];
    DWORD ms = argc > 3 ? strtoul(argv[3], NULL, 0) : 3000, start, waited, code;
    BOOL none, ended;

    if (argc < 3 || (strcmp(argv[2], "next") && strcmp(argv[2], "close") && strcmp(argv[2], "none")))
    {
        printf("usage: saver-preview-test.exe SAVER.scr next|close|none [MS]\n");
        return 2;
    }
    none = !strcmp(argv[2], "none");
    RegisterClassA(&wc);
    window = CreateWindowA("saver-preview", "Saver preview", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 200, 100, 320, 280,
                           NULL, NULL, wc.hInstance, NULL);
    monitor = CreateWindowA("static", NULL, WS_CHILD | WS_VISIBLE, 60, 40, 152, 112, window, NULL, wc.hInstance, NULL);
    snprintf(line, sizeof(line), "\"%s\" /p %lu", argv[1], (DWORD)(ULONG_PTR)monitor);
    if (!CreateProcessA(NULL, line, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi))
    {
        printf("FAIL: %s not started, error %lu\n", argv[1], GetLastError());
        return 1;
    }
    WaitForInputIdle(pi.hProcess, 30000);
    if (pump(pi.hProcess, ms) || !(child = GetWindow(monitor, GW_CHILD)))
    {
        printf("FAIL: %s: no preview after %lu ms\n", argv[1], ms);
        TerminateProcess(pi.hProcess, 1);
        return 1;
    }
    start = GetTickCount();
    if (!strcmp(argv[2], "next")) PostMessageA(child, WM_CLOSE, 0, 0);
    else if (!none) DestroyWindow(window);
    ended = pump(pi.hProcess, 5000);
    waited = GetTickCount() - start;
    printf("%s: %s %s after %lu ms: ", ended != none ? "PASS" : "FAIL", argv[1], argv[2], ms);
    if (ended)
    {
        GetExitCodeProcess(pi.hProcess, &code);
        printf("ended %lu ms later, exit code %lu\n", waited, code);
    }
    else
    {
        printf("still runs 5 s later\n");
        TerminateProcess(pi.hProcess, 1);
    }
    return ended == none;
}
