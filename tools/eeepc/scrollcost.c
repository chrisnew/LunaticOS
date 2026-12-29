/*
 * What SetScrollInfo costs when nothing changed, as the edit control calls it on every key (plans/gui-costs.md, F2):
 * a visible multi-line edit control whose text fits, the same values again, with redraw and without.
 * scrollcost.exe [ROUNDS]
 * Build: i686-w64-mingw32-gcc -std=gnu11 -Wall -Wextra -Werror -O2 scrollcost.c -o scrollcost.exe -luser32 -lgdi32 -luxtheme
 */
#include <windows.h>
#include <uxtheme.h>
#include <stdio.h>
#include <stdlib.h>

static double run( HWND edit, BOOL redraw, int rounds )
{
    SCROLLINFO si = { .cbSize = sizeof(si), .fMask = SIF_PAGE | SIF_POS | SIF_RANGE | SIF_DISABLENOSCROLL,
                      .nMin = 0, .nMax = 2, .nPage = 15, .nPos = 0 };
    LARGE_INTEGER freq, start, end;
    int i;
    SetScrollInfo( edit, SB_VERT, &si, TRUE );
    GdiFlush();
    QueryPerformanceFrequency( &freq );
    QueryPerformanceCounter( &start );
    for (i = 0; i < rounds; i++) SetScrollInfo( edit, SB_VERT, &si, redraw );
    GdiFlush();
    QueryPerformanceCounter( &end );
    return (double)(end.QuadPart - start.QuadPart) * 1e6 / freq.QuadPart / rounds;
}

int main( int argc, char **argv )
{
    int rounds = argc > 1 ? atoi( argv[1] ) : 1000, pass;
    HWND edit = CreateWindowW( L"EDIT", L"scrollcost", WS_OVERLAPPEDWINDOW | WS_VISIBLE | WS_VSCROLL | ES_MULTILINE,
                               506, 80, 370, 338, 0, 0, GetModuleHandleW( NULL ), NULL );
    DWORD end = GetTickCount() + 1000;
    MSG msg;
    while (GetTickCount() < end)
    {
        while (PeekMessageW( &msg, 0, 0, 0, PM_REMOVE )) DispatchMessageW( &msg );
        Sleep( 10 );
    }
    printf( "themed: %d\n", IsAppThemed() );
    for (pass = 0; pass < 4; pass++)
    {
        double with = run( edit, TRUE, rounds ), without = run( edit, FALSE, rounds * 10 );
        printf( "nothing changed: with redraw %.1f us, without %.1f us\n", with, without );
    }
    return 0;
}
