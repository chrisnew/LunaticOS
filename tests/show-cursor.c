/* A window shown or hidden under a still pointer gets WM_SETCURSOR.
 *
 * Windows sends a mouse move to the window that the pointer is over after a
 * top-level window appears or disappears under it, so that window sets its
 * cursor at once. Before Wine 0250 only a move of a visible window did that:
 * a window shown under the pointer (a context menu, a new program window) got
 * no cursor until the mouse moved, and under X11 showed the root window's.
 *
 *   show-cursor-test.exe   prints PASS or FAIL; exit code 0 on PASS
 *
 * Run it with nothing moving the mouse. It moves the pointer itself.
 */
#include <windows.h>
#include <stdio.h>

static int set_cursor_count;

static LRESULT CALLBACK proc(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam) {
    if (msg == WM_SETCURSOR && (HWND)wparam == hwnd) set_cursor_count++;
    return DefWindowProcA(hwnd, msg, wparam, lparam);
}

static void pump(DWORD ms) {
    DWORD end = GetTickCount() + ms;
    MSG msg;
    do {
        while (PeekMessageA(&msg, 0, 0, 0, PM_REMOVE)) DispatchMessageA(&msg);
        Sleep(10);
    } while ((LONG)(end - GetTickCount()) > 0);
}

int main(void) {
    WNDCLASSA wc = {0};
    HWND below, above;
    HCURSOR cross = LoadCursorA(NULL, (LPCSTR)IDC_CROSS);
    int failed = 0;

    wc.lpfnWndProc = proc;
    wc.hInstance = GetModuleHandleA(NULL);
    wc.hCursor = cross;
    wc.hbrBackground = (HBRUSH)GetStockObject(WHITE_BRUSH);
    wc.lpszClassName = "ShowCursorTest";
    RegisterClassA(&wc);

    SetCursorPos(300, 300);
    pump(300);

    /* Shown under the pointer: it gets WM_SETCURSOR without a mouse move. */
    below = CreateWindowExA(WS_EX_TOPMOST | WS_EX_TOOLWINDOW, wc.lpszClassName, "below", WS_POPUP, 200, 200, 200, 200,
                            0, 0, wc.hInstance, 0);
    set_cursor_count = 0;
    ShowWindow(below, SW_SHOWNOACTIVATE);
    pump(500);
    /* DefWindowProc answered it with the class cursor (GetCursor: this thread's;
     * the window is not in the foreground, which GetCursorInfo reports on Wine). */
    printf("shown: WM_SETCURSOR %d, cursor %s\n", set_cursor_count, GetCursor() == cross ? "cross" : "other");
    if (!set_cursor_count || GetCursor() != cross) failed = 1;

    /* Another one over it, then hidden: the one below gets WM_SETCURSOR again. */
    above = CreateWindowExA(WS_EX_TOPMOST | WS_EX_TOOLWINDOW, "STATIC", "above", WS_POPUP, 250, 250, 100, 100,
                            0, 0, wc.hInstance, 0);
    ShowWindow(above, SW_SHOWNOACTIVATE);
    pump(300);
    set_cursor_count = 0;
    ShowWindow(above, SW_HIDE);
    pump(500);
    printf("uncovered: WM_SETCURSOR %d\n", set_cursor_count);
    if (!set_cursor_count) failed = 1;

    DestroyWindow(above);
    DestroyWindow(below);
    printf("%s\n", failed ? "FAIL" : "PASS");
    return failed;
}
