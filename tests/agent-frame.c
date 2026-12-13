/* Copies the frame loop Microsoft Agent runs for an idle character (plans/rover-idle-cpu.md, seen with +relay), with
 * our own code, to time each step and count wineserver requests:
 *
 *   a shaped top-level window (thread 1) with a child "stage" (thread 1) that erases with a gradient;
 *   an 80x80 child of the stage, created by thread 2, with a timer; on each tick thread 2 does
 *   KillTimer, SetWindowRgn(child, next shape, FALSE), in WM_WINDOWPOSCHANGED RedrawWindow(stage, child's rect,
 *   0x345: a cross-thread WM_PAINT), InvalidateRect + UpdateWindow (BeginPaint, StretchBlt 80x80, EndPaint), SetTimer.
 *
 * Usage: agent-frame-test.exe [fast FRAMES | timer SECONDS] [skip=rgn,redraw,paint]
 *   fast:  frames back to back (posted messages, no timer): the time per frame and per step, in microseconds.
 *   timer: one frame every 96 ms, as Agent does, for SECONDS (default 10): for counting wakeups and requests.
 * Prints one line per step: name, calls, mean microseconds. */
#include <windows.h>
#include <stdio.h>
#include <string.h>

#define WM_FRAME (WM_APP + 1)
enum { S_KILL, S_RGN, S_REDRAW, S_PAINT, S_SET, S_FRAME, S_STAGEPAINT, S_COUNT };
static const char *step_names[S_COUNT] = { "KillTimer", "SetWindowRgn", "RedrawWindow(stage)", "Invalidate+Update",
                                           "SetTimer", "whole frame", "stage WM_PAINT (thread 1)" };
static LONGLONG step_ticks[S_COUNT], step_calls[S_COUNT], freq;
static HWND top, stage, actor;
static HRGN shapes[2];
static HDC frame_dc;
static int fast, frames_left, skip_rgn, skip_redraw, skip_paint, frame_no;
static DWORD main_tid;

static LONGLONG now(void) { LARGE_INTEGER t; QueryPerformanceCounter(&t); return t.QuadPart; }
static void add(int step, LONGLONG start) { step_ticks[step] += now() - start; step_calls[step]++; }

static LRESULT CALLBACK stage_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    if (msg == WM_ERASEBKGND)
    {
        RECT rc; TRIVERTEX v[2]; GRADIENT_RECT r = { 0, 1 };
        GetClientRect(hwnd, &rc);
        v[0].x = 0; v[0].y = 0; v[0].Red = 0x7a00; v[0].Green = 0xa100; v[0].Blue = 0xe600; v[0].Alpha = 0;
        v[1].x = rc.right; v[1].y = rc.bottom; v[1].Red = 0x6300; v[1].Green = 0x7500; v[1].Blue = 0xd600; v[1].Alpha = 0;
        GdiGradientFill((HDC)wp, v, 2, &r, 1, GRADIENT_FILL_RECT_V);
        return 1;
    }
    if (msg == WM_PAINT)
    {
        LONGLONG t = now();
        PAINTSTRUCT ps;
        BeginPaint(hwnd, &ps);
        EndPaint(hwnd, &ps);
        add(S_STAGEPAINT, t);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

static void frame(HWND hwnd)
{
    LONGLONG start = now(), t;
    HRGN rgn;

    t = now(); if (!fast) KillTimer(hwnd, 0x66); add(S_KILL, t);
    if (!skip_rgn)
    {
        rgn = CreateRectRgn(0, 0, 0, 0);
        CombineRgn(rgn, shapes[frame_no++ & 1], NULL, RGN_COPY);
        t = now(); SetWindowRgn(hwnd, rgn, FALSE); add(S_RGN, t);
    }
    if (!skip_paint) { t = now(); InvalidateRect(hwnd, NULL, FALSE); UpdateWindow(hwnd); add(S_PAINT, t); }
    t = now(); if (!fast) SetTimer(hwnd, 0x66, 96, NULL); add(S_SET, t);
    add(S_FRAME, start);
    if (fast && --frames_left > 0) PostMessageW(hwnd, WM_FRAME, 0, 0);
    else if (fast) PostThreadMessageW(main_tid, WM_QUIT, 0, 0);
}

static LRESULT CALLBACK actor_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg)
    {
    case WM_TIMER: if (wp == 0x66) frame(hwnd); return 0;
    case WM_FRAME: frame(hwnd); return 0;
    case WM_WINDOWPOSCHANGED:
        if (!skip_redraw)
        {
            LONGLONG t = now();
            RECT rc;
            GetWindowRect(hwnd, &rc);
            MapWindowPoints(NULL, stage, (POINT *)&rc, 2);
            RedrawWindow(stage, &rc, NULL, 0x345);
            add(S_REDRAW, t);
        }
        return 0;
    case WM_PAINT:
    {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);
        SetStretchBltMode(hdc, HALFTONE);
        StretchBlt(hdc, 0, 0, 80, 80, frame_dc, 0, 0, 80, 80, SRCCOPY);
        EndPaint(hwnd, &ps);
        return 0;
    }
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

static DWORD WINAPI actor_thread(void *arg)
{
    MSG msg;
    (void)arg;
    actor = CreateWindowExW(0, L"agent-frame-actor", NULL, WS_CHILD | WS_VISIBLE, 40, 340, 80, 80, stage, NULL, NULL, NULL);
    if (fast) PostMessageW(actor, WM_FRAME, 0, 0);
    else SetTimer(actor, 0x66, 96, NULL);
    while (GetMessageW(&msg, NULL, 0, 0) > 0) { TranslateMessage(&msg); DispatchMessageW(&msg); }
    return 0;
}

static HRGN make_shape(int phase)
{
    /* a sitting dog's outline is ~90 rects; two ellipses and a body give a region of that order */
    HRGN rgn = CreateEllipticRgn(14, 4 + phase, 54, 40 + phase), part;
    part = CreateEllipticRgn(10, 30, 70, 78); CombineRgn(rgn, rgn, part, RGN_OR); DeleteObject(part);
    part = CreateEllipticRgn(50, 10 + phase, 64, 34); CombineRgn(rgn, rgn, part, RGN_OR); DeleteObject(part);
    return rgn;
}

int main(int argc, char **argv)
{
    WNDCLASSW wc = { 0 };
    HANDLE thread;
    HRGN frame_rgn;
    HBITMAP bmp;
    LONGLONG start;
    double seconds = 10;
    MSG msg;
    int i;

    for (i = 1; i < argc; i++)
    {
        if (!strcmp(argv[i], "fast") && i + 1 < argc) { fast = 1; frames_left = atoi(argv[++i]); }
        else if (!strcmp(argv[i], "timer") && i + 1 < argc) seconds = atof(argv[++i]);
        else if (!strncmp(argv[i], "skip=", 5))
        {
            skip_rgn = !!strstr(argv[i], "rgn");
            skip_redraw = !!strstr(argv[i], "redraw");
            skip_paint = !!strstr(argv[i], "paint");
        }
    }
    QueryPerformanceFrequency((LARGE_INTEGER *)&freq);
    main_tid = GetCurrentThreadId();

    wc.lpfnWndProc = DefWindowProcW; wc.lpszClassName = L"agent-frame-top";
    wc.hbrBackground = GetSysColorBrush(COLOR_WINDOW); wc.hCursor = LoadCursorW(NULL, (LPCWSTR)IDC_ARROW);
    RegisterClassW(&wc);
    wc.lpfnWndProc = stage_proc; wc.lpszClassName = L"agent-frame-stage"; wc.hbrBackground = NULL;
    RegisterClassW(&wc);
    wc.lpfnWndProc = actor_proc; wc.lpszClassName = L"agent-frame-actor";
    RegisterClassW(&wc);

    shapes[0] = make_shape(0);
    shapes[1] = make_shape(2);
    frame_dc = CreateCompatibleDC(NULL);
    {
        HDC screen = GetDC(NULL);
        bmp = CreateCompatibleBitmap(screen, 80, 80);
        ReleaseDC(NULL, screen);
    }
    SelectObject(frame_dc, bmp);
    PatBlt(frame_dc, 0, 0, 80, 80, WHITENESS);
    Ellipse(frame_dc, 10, 10, 70, 70);

    top = CreateWindowExW(0, L"agent-frame-top", L"Agent frame probe", WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
                          44, 0, 800, 570, NULL, NULL, NULL, NULL);
    /* XP's themed frame gives the top-level rounded corners: a window region, as Explorer's has */
    frame_rgn = CreateRoundRectRgn(0, 0, 801, 571, 12, 12);
    SetWindowRgn(top, frame_rgn, FALSE);
    stage = CreateWindowExW(0, L"agent-frame-stage", NULL, WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN,
                            0, 80, 200, 450, top, NULL, NULL, NULL);
    ShowWindow(top, SW_SHOW);
    UpdateWindow(top);
    /* let the first paints and the window manager settle */
    start = now();
    while (now() - start < freq)
    {
        while (PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE)) DispatchMessageW(&msg);
        Sleep(10);
    }

    thread = CreateThread(NULL, 0, actor_thread, NULL, 0, NULL);
    start = now();
    if (fast)
    {
        while (GetMessageW(&msg, NULL, 0, 0) > 0) DispatchMessageW(&msg);
    }
    else
    {
        while (now() - start < (LONGLONG)(seconds * freq))
        {
            MsgWaitForMultipleObjects(0, NULL, FALSE, 100, QS_ALLINPUT);
            while (PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE)) DispatchMessageW(&msg);
        }
    }
    printf("%s %.2f s%s%s%s\n", fast ? "fast" : "timer", (double)(now() - start) / freq,
           skip_rgn ? " skip-rgn" : "", skip_redraw ? " skip-redraw" : "", skip_paint ? " skip-paint" : "");
    for (i = 0; i < S_COUNT; i++)
        if (step_calls[i])
            printf("%-28s %6lld calls %9.1f us\n", step_names[i], step_calls[i],
                   1e6 * step_ticks[i] / freq / step_calls[i]);
    fflush(stdout);
    PostMessageW(actor, WM_CLOSE, 0, 0);
    WaitForSingleObject(thread, 1000);
    return 0;
}
