/*
 * An edit control's scroll bars while text is typed: they are redrawn only when they change, and always look
 * as if just painted. Both edit controls: user32's, and comctl32 version 6's (through a manifest).
 *
 *   edit-scrollbar-test.exe [KEYS]
 *
 * A redraw is counted by its EVENT_OBJECT_VALUECHANGE, which Wine sends with each one. After every step the bars'
 * pixels are compared with those after a full repaint of the frame. Prints PASS or FAIL, and the time a key takes.
 */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>

static int failed, redraws;
static const char *control;

static void check( BOOL ok, const char *what )
{
    printf( "%s: %s: %s\n", ok ? "PASS" : "FAIL", control, what );
    if (!ok) failed++;
}

static void CALLBACK value_change( HWINEVENTHOOK hook, DWORD event, HWND hwnd, LONG object, LONG child, DWORD thread, DWORD time )
{
    (void)hook; (void)event; (void)hwnd; (void)child; (void)thread; (void)time;
    if (object == OBJID_VSCROLL || object == OBJID_HSCROLL) redraws++;
}

static void pump( DWORD ms )
{
    DWORD end = GetTickCount() + ms;
    MSG msg;
    do
    {
        while (PeekMessageW( &msg, 0, 0, 0, PM_REMOVE )) DispatchMessageW( &msg );
        if (ms) Sleep( 5 );
    } while ((LONG)(end - GetTickCount()) > 0);
}

/* The window's pixels right of and below its client area: its scroll bars. */
static unsigned int *bars( HWND hwnd, int *count )
{
    RECT window, client;
    POINT origin = { 0, 0 };
    BITMAPINFO info = { .bmiHeader = { .biSize = sizeof(info.bmiHeader), .biPlanes = 1, .biBitCount = 32 } };
    unsigned int *bits, *copy;
    HBITMAP bitmap;
    HDC hdc, mem;
    int x, y, w, h;

    GetWindowRect( hwnd, &window );
    GetClientRect( hwnd, &client );
    ClientToScreen( hwnd, &origin );
    OffsetRect( &client, origin.x - window.left, origin.y - window.top );
    w = window.right - window.left;
    h = window.bottom - window.top;
    info.bmiHeader.biWidth = w;
    info.bmiHeader.biHeight = -h;
    hdc = GetWindowDC( hwnd );
    mem = CreateCompatibleDC( hdc );
    bitmap = CreateDIBSection( mem, &info, DIB_RGB_COLORS, (void **)&bits, 0, 0 );
    SelectObject( mem, bitmap );
    BitBlt( mem, 0, 0, w, h, hdc, 0, 0, SRCCOPY );
    GdiFlush();
    copy = malloc( w * h * sizeof(*copy) );
    for (y = 0; y < h; y++)
        for (x = 0; x < w; x++)
            copy[y * w + x] = (x >= client.right || y >= client.bottom) ? bits[y * w + x] & 0xffffff : 0;
    DeleteDC( mem );
    DeleteObject( bitmap );
    ReleaseDC( hwnd, hdc );
    *count = w * h;
    return copy;
}

static void check_bars( HWND edit, const char *step )
{
    unsigned int *now, *fresh;
    int count, fresh_count;
    char text[128];

    pump( 0 );
    now = bars( edit, &count );
    RedrawWindow( edit, NULL, NULL, RDW_FRAME | RDW_INVALIDATE | RDW_UPDATENOW );
    fresh = bars( edit, &fresh_count );
    sprintf( text, "%s: the scroll bars are as after a repaint", step );
    check( count == fresh_count && !memcmp( now, fresh, count * sizeof(*now) ), text );
    free( now );
    free( fresh );
}

static double type( HWND edit, const WCHAR *text, int keys )
{
    LARGE_INTEGER freq, start, end;
    int i, len = lstrlenW( text );
    redraws = 0;
    QueryPerformanceFrequency( &freq );
    QueryPerformanceCounter( &start );
    for (i = 0; i < keys; i++) SendMessageW( edit, WM_CHAR, text[i % len], 1 );
    GdiFlush();
    QueryPerformanceCounter( &end );
    return (double)(end.QuadPart - start.QuadPart) * 1e6 / freq.QuadPart / keys;
}

static void same_state( HWND edit, int min, int max, int page, int pos, const char *step )
{
    SCROLLINFO si = { .cbSize = sizeof(si), .fMask = SIF_ALL };
    char text[160];
    GetScrollInfo( edit, SB_VERT, &si );
    sprintf( text, "%s: range %d-%d page %u pos %d", step, si.nMin, si.nMax, si.nPage, si.nPos );
    check( si.nMin == min && si.nMax == max && (page < 0 || (int)si.nPage == page) && (pos < 0 || si.nPos == pos), text );
}

static void run( HWND parent, int keys )
{
    HWND edit = CreateWindowExW( 0, L"EDIT", L"", WS_CHILD | WS_VISIBLE | WS_VSCROLL | ES_MULTILINE | ES_AUTOVSCROLL,
                                 0, 0, 340, 200, parent, 0, GetModuleHandleW( NULL ), NULL );
    SCROLLINFO si = { .cbSize = sizeof(si), .fMask = SIF_ALL };
    double us;
    int i, page, lines;
    char text[128];

    pump( 300 );
    check_bars( edit, "empty" );

    us = type( edit, L"a", 1 );
    check_bars( edit, "first key" );

    lines = SendMessageW( edit, EM_GETLINECOUNT, 0, 0 );
    us = type( edit, L"lazy dog ", keys );
    lines = SendMessageW( edit, EM_GETLINECOUNT, 0, 0 ) - lines;
    sprintf( text, "%d keys, %d new lines, nothing to scroll: %d redraws", keys, lines, redraws );
    check( redraws == lines, text );
    printf( "%s: %.1f us a key\n", control, us );
    check_bars( edit, "typed" );

    SetWindowTextW( edit, L"" );
    for (i = 0; i < 60; i++) SendMessageW( edit, WM_CHAR, '\r', 1 );
    GetScrollInfo( edit, SB_VERT, &si );
    page = si.nPage;
    check( si.nMax == 60 && page > 1 && page < 60 && si.nPos == 60 - page + 1, "60 lines: scrolled to the end" );
    check_bars( edit, "60 lines" );

    type( edit, L"x", 5 );
    sprintf( text, "keys on the last line: %d redraws", redraws );
    check( !redraws, text );
    redraws = 0;
    SendMessageW( edit, WM_CHAR, '\r', 1 );
    check( redraws >= 1, "a new line is a redraw" );
    same_state( edit, 0, 61, page, 62 - page, "a new line" );
    check_bars( edit, "a new line" );

    SendMessageW( edit, WM_VSCROLL, SB_TOP, 0 );
    pump( 0 );
    check_bars( edit, "scrolled to the top" );
    SendMessageW( edit, EM_LINESCROLL, 0, 10 );
    check_bars( edit, "scrolled by 10 lines" );
    same_state( edit, 0, 61, page, 10, "scrolled by 10 lines" );

    MoveWindow( edit, 0, 0, 300, 120, TRUE );
    check_bars( edit, "smaller" );
    MoveWindow( edit, 0, 0, 340, 200, TRUE );
    check_bars( edit, "larger again" );

    /* a program sets the bar itself: the next key puts it right again */
    si.fMask = SIF_POS;
    si.nPos = 3;
    SetScrollInfo( edit, SB_VERT, &si, TRUE );
    SendMessageW( edit, EM_SETSEL, 0, 0 );
    SendMessageW( edit, EM_SCROLLCARET, 0, 0 );
    type( edit, L"x", 1 );
    same_state( edit, 0, 61, page, 0, "set by a program, then a key" );
    check_bars( edit, "set by a program, then a key" );

    SendMessageW( edit, WM_SETREDRAW, FALSE, 0 );
    SetWindowTextW( edit, L"short" );
    SendMessageW( edit, WM_SETREDRAW, TRUE, 0 );
    RedrawWindow( edit, NULL, NULL, RDW_FRAME | RDW_INVALIDATE | RDW_UPDATENOW );
    type( edit, L"y", 3 );
    check_bars( edit, "changed without redraw, then keys" );

    ShowWindow( edit, SW_HIDE );
    SetWindowTextW( edit, L"1\r\n2\r\n3\r\n4\r\n5\r\n6\r\n7\r\n8\r\n9\r\n10\r\n11\r\n12\r\n13\r\n14\r\n15\r\n16\r\n17\r\n18\r\n19\r\n20" );
    ShowWindow( edit, SW_SHOW );
    pump( 100 );
    check_bars( edit, "changed while hidden" );

    EnableScrollBar( edit, SB_VERT, ESB_DISABLE_BOTH );
    type( edit, L"z", 1 );
    check_bars( edit, "disabled by a program, then a key" );

    SetWindowTextW( edit, L"" );
    check_bars( edit, "emptied" );
    DestroyWindow( edit );
}

int wmain( int argc, WCHAR **argv )
{
    static const char manifest[] =
        "<?xml version='1.0' encoding='UTF-8' standalone='yes'?>"
        "<assembly xmlns='urn:schemas-microsoft-com:asm.v1' manifestVersion='1.0'><dependency><dependentAssembly>"
        "<assemblyIdentity type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' "
        "publicKeyToken='6595b64144ccf1df' language='*'/></dependentAssembly></dependency></assembly>";
    int keys = argc > 1 ? _wtoi( argv[1] ) : 300;
    WCHAR path[MAX_PATH], dir[MAX_PATH];
    ACTCTXW ctx = { .cbSize = sizeof(ctx), .lpSource = path };
    HANDLE file, context;
    ULONG_PTR cookie;
    DWORD written;
    HWND parent;

    parent = CreateWindowExW( WS_EX_TOPMOST, L"STATIC", L"edit-scrollbar", WS_POPUP | WS_VISIBLE | WS_CLIPCHILDREN, 100, 100, 340, 200,
                              0, 0, GetModuleHandleW( NULL ), NULL );
    SetWinEventHook( EVENT_OBJECT_VALUECHANGE, EVENT_OBJECT_VALUECHANGE, GetModuleHandleW( NULL ), value_change,
                     GetCurrentProcessId(), 0, WINEVENT_INCONTEXT );

    control = "user32";
    run( parent, keys );

    control = "comctl32 6";
    GetTempPathW( ARRAYSIZE(dir), dir );
    GetTempFileNameW( dir, L"esb", 0, path );
    file = CreateFileW( path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, 0 );
    WriteFile( file, manifest, sizeof(manifest) - 1, &written, NULL );
    CloseHandle( file );
    context = CreateActCtxW( &ctx );
    if (context != INVALID_HANDLE_VALUE && ActivateActCtx( context, &cookie ))
    {
        LoadLibraryW( L"comctl32.dll" );
        run( parent, keys );
        check( GetModuleHandleW( L"comctl32.dll" ) != 0, "comctl32 version 6 is loaded" );
        DeactivateActCtx( 0, cookie );
    }
    else check( FALSE, "the manifest is taken" );
    DeleteFileW( path );

    printf( "%s\n", failed ? "FAIL" : "PASS" );
    return failed;
}
