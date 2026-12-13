/* HideCaret and ShowCaret on a window that has the caret, one that has not, NULL, and a window of another thread whose
 * input is attached to ours (AttachThreadInput: one caret for both). Wine 0247 answers "not this window" from the
 * shared input state without a wineserver request (plans/rover-idle-cpu.md); the answers must stay the same.
 * Usage: caret-owner-test.exe; prints PASS or FAIL lines, exit code 0 when all pass. Also runs on XP. */
#include <windows.h>
#include <stdio.h>

static int failures;
static HWND other_window;
static HANDLE other_ready, other_done;

static void check(const char *what, BOOL got, BOOL want)
{
    DWORD error = GetLastError();
    printf("%s %s: %d (want %d), last error %lu\n", got == want ? "PASS" : "FAIL", what, got, want, error);
    if (got != want) failures++;
}

static DWORD WINAPI other_thread(void *arg)
{
    MSG msg;
    (void)arg;
    other_window = CreateWindowW(L"STATIC", L"other", WS_OVERLAPPED | WS_VISIBLE, 300, 0, 200, 100, NULL, NULL, NULL, NULL);
    CreateCaret(other_window, NULL, 2, 14);
    ShowCaret(other_window);
    SetEvent(other_ready);
    while (WaitForSingleObject(other_done, 0) == WAIT_TIMEOUT)
    {
        while (PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE)) DispatchMessageW(&msg);
        Sleep(10);
    }
    DestroyCaret();
    DestroyWindow(other_window);
    return 0;
}

int main(void)
{
    HWND with = CreateWindowW(L"STATIC", L"with caret", WS_OVERLAPPED | WS_VISIBLE, 0, 0, 200, 100, NULL, NULL, NULL, NULL);
    HWND without = CreateWindowW(L"STATIC", L"without", WS_OVERLAPPED | WS_VISIBLE, 0, 120, 200, 100, NULL, NULL, NULL, NULL);
    PAINTSTRUCT ps;
    HANDLE thread;
    DWORD other_tid;

    /* not checked: Wine answers TRUE (it only counts the hide); XP's answer is not known yet */
    printf("INFO HideCaret(NULL) with no caret: %d\n", HideCaret(NULL));
    ShowCaret(NULL);
    check("HideCaret(window) with no caret", HideCaret(without), FALSE);

    CreateCaret(with, NULL, 2, 14);
    check("ShowCaret(caret window)", ShowCaret(with), TRUE);
    SetLastError(0xdeadbeef);
    check("HideCaret(other window)", HideCaret(without), FALSE);
    SetLastError(0xdeadbeef);
    check("ShowCaret(other window)", ShowCaret(without), FALSE);
    check("HideCaret(caret window)", HideCaret(with), TRUE);
    check("ShowCaret(caret window) again", ShowCaret(with), TRUE);
    check("HideCaret(NULL) with a caret", HideCaret(NULL), TRUE);
    check("ShowCaret(NULL) with a caret", ShowCaret(NULL), TRUE);

    /* BeginPaint and EndPaint hide and show the caret of the window they paint; the caret is shown after */
    InvalidateRect(with, NULL, TRUE);
    BeginPaint(with, &ps);
    EndPaint(with, &ps);
    InvalidateRect(without, NULL, TRUE);
    BeginPaint(without, &ps);
    EndPaint(without, &ps);
    check("HideCaret(caret window) after painting", HideCaret(with), TRUE);
    check("ShowCaret(caret window) after painting", ShowCaret(with), TRUE);
    DestroyCaret();
    check("HideCaret(former caret window)", HideCaret(with), FALSE);

    /* a caret of another thread: ours only when the input is attached */
    other_ready = CreateEventW(NULL, TRUE, FALSE, NULL);
    other_done = CreateEventW(NULL, TRUE, FALSE, NULL);
    thread = CreateThread(NULL, 0, other_thread, NULL, 0, &other_tid);
    WaitForSingleObject(other_ready, INFINITE);
    check("HideCaret(other thread's caret window), not attached", HideCaret(other_window), FALSE);
    if (AttachThreadInput(GetCurrentThreadId(), other_tid, TRUE))
    {
        check("HideCaret(other thread's caret window), attached", HideCaret(other_window), TRUE);
        check("ShowCaret(other thread's caret window), attached", ShowCaret(other_window), TRUE);
        check("HideCaret(own window), attached", HideCaret(without), FALSE);
        AttachThreadInput(GetCurrentThreadId(), other_tid, FALSE);
    }
    else { printf("FAIL AttachThreadInput\n"); failures++; }
    SetEvent(other_done);
    WaitForSingleObject(thread, 5000);

    printf("%s: %d failed\n", failures ? "FAIL" : "PASS", failures);
    return failures != 0;
}
