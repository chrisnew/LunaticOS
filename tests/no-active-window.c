/* SetActiveWindow(NULL) in threads with and without a window of their own.
 *
 *   no-active-window-test.exe [w]      w: with a visible window in the main thread
 *
 * It returns the window that was active. With the first version of Wine L0127 the
 * X11 driver was called for threads that had no X connection: the access violation
 * was caught in the system call, which returned c0000005 (WINEDEBUG=+seh showed it).
 * Run it in the session: the driver is only called there. Prints PASS or FAIL. */
#include <windows.h>
#include <stdio.h>

static int failed;

static void deactivate(const char *what)
{
    HWND before = GetActiveWindow(), result = SetActiveWindow(NULL);
    int ok = result == before && !GetActiveWindow();
    if (!ok) failed = 1;
    printf("%s %s: active %p, returned %p\n", ok ? "PASS" : "FAIL", what, (void *)before, (void *)result);
    fflush(stdout);
}

static DWORD WINAPI no_window(void *arg)
{
    MSG msg;
    (void)arg;
    PeekMessageW(&msg, NULL, 0, 0, PM_NOREMOVE);
    deactivate("no window");
    return 0;
}

static DWORD WINAPI hidden_window(void *arg)
{
    HWND hwnd = CreateWindowW(L"STATIC", L"hidden", WS_POPUP, 0, 0, 10, 10, NULL, NULL, NULL, NULL);
    (void)arg;
    SetActiveWindow(hwnd);
    deactivate("hidden window");
    DestroyWindow(hwnd);
    return 0;
}

static DWORD WINAPI message_window(void *arg)
{
    HWND hwnd = CreateWindowW(L"STATIC", L"message", 0, 0, 0, 10, 10, HWND_MESSAGE, NULL, NULL, NULL);
    (void)arg;
    SetActiveWindow(hwnd);
    SetFocus(hwnd);
    deactivate("message-only window");
    DestroyWindow(hwnd);
    return 0;
}

int main(int argc, char **argv)
{
    LPTHREAD_START_ROUTINE threads[] = {no_window, hidden_window, message_window};
    (void)argv;
    if (argc > 1)
        UpdateWindow(CreateWindowW(L"STATIC", L"main", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 50, 50, 200, 100,
                                   NULL, NULL, NULL, NULL));
    for (int i = 0; i < 3; i++)
    {
        HANDLE thread = CreateThread(NULL, 0, threads[i], NULL, 0, NULL);
        if (!thread || WaitForSingleObject(thread, 5000) != WAIT_OBJECT_0) failed = 1, puts("FAIL: a thread hangs");
        if (thread) CloseHandle(thread);
    }
    return failed;
}
