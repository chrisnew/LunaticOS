/* A child that paints at once when its window is activated shows completely, also when that
 * comes while the window is being restored or maximized. Office's toolbars paint on
 * WM_ACTIVATEAPP; the window still had the shape of its minimized caption then, which clipped
 * what they painted, and they stayed white.
 * Run it with a visual style on (XP's Luna): only then do windows have a shape of ours.
 *
 *   region-child-paint-test.exe            the window minimizes and restores itself
 *   region-child-paint-test.exe SECONDS    it waits that long to be minimized and restored from
 *                                          outside (the taskbar, Win+D) and checks after each. That
 *                                          way the taskbar restored it showed the fault on Wine 12
 *                                          where the window's own ShowWindow did not
 * PASS or FAIL for each step, and how often the child painted; exit code 0 when all pass. */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>

#define COLOR RGB(37, 71, 173)
static HWND child;
static int paints, failures;

static LRESULT CALLBACK child_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    if (msg == WM_ERASEBKGND) return 1;
    if (msg == WM_PAINT)
    {
        PAINTSTRUCT ps;
        HBRUSH brush = CreateSolidBrush(COLOR);
        BeginPaint(hwnd, &ps);
        FillRect(ps.hdc, &ps.rcPaint, brush);
        EndPaint(hwnd, &ps);
        DeleteObject(brush);
        paints++;
        return 0;
    }
    return DefWindowProcA(hwnd, msg, wp, lp);
}

static LRESULT CALLBACK parent_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    if (child && ((msg == WM_ACTIVATEAPP && wp) || (msg == WM_ACTIVATE && LOWORD(wp)) || msg == WM_SIZE))
        RedrawWindow(child, NULL, 0, RDW_UPDATENOW | RDW_ALLCHILDREN);
    return DefWindowProcA(hwnd, msg, wp, lp);
}

static void pump(DWORD ms)
{
    DWORD end = GetTickCount() + ms;
    MSG msg;
    while ((int)(end - GetTickCount()) > 0)
    {
        while (PeekMessageA(&msg, 0, 0, 0, PM_REMOVE)) DispatchMessageA(&msg);
        Sleep(5);
    }
}

static void check(HWND hwnd, const char *step)
{
    RECT rect;
    HDC dc;
    int x, y, bad = 0, all = 0;

    pump(400);
    GetClientRect(hwnd, &rect);
    dc = GetDC(child);
    for (y = 4; y < rect.bottom; y += 16)
        for (x = 4; x < rect.right; x += 16, all++)
            if (GetPixel(dc, x, y) != COLOR) bad++;
    ReleaseDC(child, dc);
    printf("%s %s: %d of %d places lost, painted %d times\n", bad || !all ? "FAIL" : "PASS", step, bad, all, paints);
    if (bad || !all) failures++;
    paints = 0;
}

/* restored by the taskbar or by Show Desktop, for SECONDS */
static void check_from_outside(HWND hwnd, int seconds)
{
    DWORD end = GetTickCount() + seconds * 1000;
    BOOL iconic = FALSE;
    int restored = 0;

    while ((int)(end - GetTickCount()) > 0)
    {
        pump(20);
        if (IsIconic(hwnd))
        {
            if (!iconic) paints = 0;
            iconic = TRUE;
        }
        else if (iconic)
        {
            iconic = FALSE;
            restored++;
            check(hwnd, "restored from outside");
        }
    }
    if (!restored)
    {
        printf("FAIL nobody minimized and restored it\n");
        failures++;
    }
}

int main(int argc, char **argv)
{
    WNDCLASSA wc = {0};
    HWND hwnd, other;
    HRGN region = CreateRectRgn(0, 0, 0, 0);

    wc.lpfnWndProc = child_proc;
    wc.lpszClassName = "RegionChild";
    RegisterClassA(&wc);
    wc.lpfnWndProc = parent_proc;
    wc.lpszClassName = "RegionParent";
    wc.hbrBackground = (HBRUSH)GetStockObject(WHITE_BRUSH);
    RegisterClassA(&wc);
    hwnd = CreateWindowA("RegionParent", "Region and children", WS_OVERLAPPEDWINDOW, 40, 40, 400, 300, 0, 0, 0, 0);
    child = CreateWindowA("RegionChild", "", WS_CHILD | WS_VISIBLE, 0, 0, 2000, 1500, hwnd, 0, 0, 0);
    ShowWindow(hwnd, SW_SHOWNORMAL);
    check(hwnd, "shown");
    printf("the window %s a shape\n", GetWindowRgn(hwnd, region) == ERROR ? "has NOT" : "has");
    if (argc > 1)
    {
        setvbuf(stdout, NULL, _IONBF, 0);
        check_from_outside(hwnd, atoi(argv[1]));
        DestroyWindow(hwnd);
        return failures != 0;
    }
    ShowWindow(hwnd, SW_MINIMIZE); pump(400); paints = 0;
    ShowWindow(hwnd, SW_RESTORE); check(hwnd, "minimized and restored");
    SetWindowPos(hwnd, 0, 0, 0, 700, 480, SWP_NOMOVE | SWP_NOZORDER); check(hwnd, "made larger");
    SetWindowPos(hwnd, 0, 0, 0, 400, 300, SWP_NOMOVE | SWP_NOZORDER); check(hwnd, "made smaller");
    other = CreateWindowA("RegionParent", "Other", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 600, 300, 200, 150, 0, 0, 0, 0);
    SetForegroundWindow(other); pump(300); paints = 0;
    ShowWindow(hwnd, SW_MAXIMIZE); check(hwnd, "maximized while inactive");
    ShowWindow(hwnd, SW_MINIMIZE); pump(400); paints = 0;
    ShowWindow(hwnd, SW_RESTORE); check(hwnd, "minimized and restored to maximized");
    ShowWindow(hwnd, SW_RESTORE); check(hwnd, "restored");
    DestroyWindow(hwnd);
    return failures != 0;
}
