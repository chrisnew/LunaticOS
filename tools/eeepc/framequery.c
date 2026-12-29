/*
 * What the proxy's frames.tsv loop (bridge-wm/proxy.c, frame_geometry) pays for reading a frame's borders:
 * its four calls against GetWindowInfo alone, and whether both give the same borders in every window state.
 * framequery.exe [ROUNDS]     exit code: how many of the proxy's window states differ (0 expected).
 * The right-to-left window is there to show the one case that does differ; the proxy makes none.
 * Build: i686-w64-mingw32-gcc -std=c11 -Wall -Wextra -Werror -O2 framequery.c -o framequery.exe -luser32
 * (plans/performance-handover.md, A1)
 */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>

struct borders { LONG left, right, top, bottom; };

static void four_calls( HWND hwnd, struct borders *b, WINDOWINFO *info )
{
    RECT outer, inner;
    POINT origin = { 0, 0 };
    GetWindowRect( hwnd, &outer );
    GetClientRect( hwnd, &inner );
    ClientToScreen( hwnd, &origin );
    GetWindowInfo( hwnd, info );
    b->left = origin.x - outer.left;
    b->right = outer.right - origin.x - inner.right;
    b->top = origin.y - outer.top;
    b->bottom = outer.bottom - origin.y - inner.bottom;
}

static void one_call( HWND hwnd, struct borders *b, WINDOWINFO *info )
{
    GetWindowInfo( hwnd, info );
    b->left = info->rcClient.left - info->rcWindow.left;
    b->right = info->rcWindow.right - info->rcClient.right;
    b->top = info->rcClient.top - info->rcWindow.top;
    b->bottom = info->rcWindow.bottom - info->rcClient.bottom;
}

static double run( void (*query)( HWND, struct borders *, WINDOWINFO * ), HWND hwnd, int rounds )
{
    WINDOWINFO info = { .cbSize = sizeof(info) };
    LARGE_INTEGER freq, start, end;
    struct borders b;
    int i;
    QueryPerformanceFrequency( &freq );
    QueryPerformanceCounter( &start );
    for (i = 0; i < rounds; i++) query( hwnd, &b, &info );
    QueryPerformanceCounter( &end );
    return (double)(end.QuadPart - start.QuadPart) * 1e6 / freq.QuadPart / rounds;
}

static int differ;

static void compare( HWND hwnd, const char *name, BOOL counts )
{
    WINDOWINFO i4 = { .cbSize = sizeof(i4) }, i1 = { .cbSize = sizeof(i1) };
    struct borders b4, b1;
    MSG msg;
    while (PeekMessageW( &msg, 0, 0, 0, PM_REMOVE )) DispatchMessageW( &msg );
    four_calls( hwnd, &b4, &i4 );
    one_call( hwnd, &b1, &i1 );
    if (counts && memcmp( &b4, &b1, sizeof(b4) )) differ++;
    printf( "%-32s %s  four %ld %ld %ld %ld  one %ld %ld %ld %ld\n", name, memcmp( &b4, &b1, sizeof(b4) ) ? "DIFFER" : "same  ",
            b4.left, b4.right, b4.top, b4.bottom, b1.left, b1.right, b1.top, b1.bottom );
}

int main( int argc, char **argv )
{
    static const struct { const char *name; DWORD style, ex; } kinds[] =
    {
        { "window", WS_OVERLAPPEDWINDOW, WS_EX_APPWINDOW },
        { "dialog", WS_CAPTION | WS_SYSMENU | WS_THICKFRAME, 0 },
        { "undecorated", WS_POPUP, 0 },
        { "right-to-left (not in the proxy)", WS_OVERLAPPEDWINDOW, WS_EX_LAYOUTRTL },
    };
    int rounds = argc > 1 ? atoi( argv[1] ) : 100000, k, pass;
    WNDCLASSW wc = { .lpfnWndProc = DefWindowProcW, .hInstance = GetModuleHandleW( NULL ), .lpszClassName = L"framequery" };
    HWND first = 0;
    char name[64];

    RegisterClassW( &wc );
    for (k = 0; k < 4; k++)
    {
        HWND hwnd = CreateWindowExW( kinds[k].ex, L"framequery", L"framequery", kinds[k].style, -40, 60, 400, 300, 0, 0, wc.hInstance, 0 );
        if (!first) first = hwnd;
        sprintf( name, "%s, hidden", kinds[k].name ); compare( hwnd, name, !(kinds[k].ex & WS_EX_LAYOUTRTL) );
        ShowWindow( hwnd, SW_SHOWNOACTIVATE ); sprintf( name, "%s, shown", kinds[k].name ); compare( hwnd, name, !(kinds[k].ex & WS_EX_LAYOUTRTL) );
        ShowWindow( hwnd, SW_MAXIMIZE ); sprintf( name, "%s, maximized", kinds[k].name ); compare( hwnd, name, !(kinds[k].ex & WS_EX_LAYOUTRTL) );
        ShowWindow( hwnd, SW_MINIMIZE ); sprintf( name, "%s, minimized", kinds[k].name ); compare( hwnd, name, !(kinds[k].ex & WS_EX_LAYOUTRTL) );
        ShowWindow( hwnd, SW_RESTORE );
        if (hwnd != first) DestroyWindow( hwnd );
    }
    run( four_calls, first, rounds / 10 );
    for (pass = 0; pass < 4; pass++) /* 4-1, 1-4, 4-1, 1-4 */
    {
        double a, b;
        if (pass & 1) { b = run( one_call, first, rounds ); a = run( four_calls, first, rounds ); }
        else { a = run( four_calls, first, rounds ); b = run( one_call, first, rounds ); }
        printf( "per frame: four calls %.2f us, GetWindowInfo alone %.2f us, saved %.2f us\n", a, b, a - b );
    }
    return differ;
}
