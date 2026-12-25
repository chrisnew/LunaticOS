/* What a SysLink of Common Controls 6 asks its parent while it paints, and what of the
 * answers it uses: WM_CTLCOLORSTATIC's text colour, and NM_CUSTOMDRAW for each item.
 *
 *   syslink-draw.exe          prints the notifications and PASS or FAIL per check
 *
 * The program tests Wine's comctl32; the DLL in C:\windows\rundll32.exe XP's (Wine patch 0149). It needs a
 * manifest for Common Controls 6, as in xp-explorer/helpers/lunaticwsc.manifest with ID 1. Build:
 * echo '1 24 "xp-explorer/helpers/lunaticwsc.manifest"' | i686-w64-mingw32-windres -O coff -o m.res
 * i686-w64-mingw32-gcc -municode -o syslink-draw.exe tests/syslink-draw.c m.res -lcomctl32 -lgdi32
 * For XP's, a DLL with the manifest as ID 2 (XP's registers its classes only for a program such as
 * rundll32.exe): -DDLL -shared -Wl,--kill-at -o syslink-draw.dll, and Run at the end of this file. */
#ifndef UNICODE
#define UNICODE
#endif
#define _WIN32_WINNT 0x0600
#include <windows.h>
#include <commctrl.h>
#include <stdio.h>

static int mode;        /* 0 plain, 1 WM_CTLCOLORSTATIC sets a colour, 2 custom draw sets one per item */
static BOOL print;
static int failures, stages[8], stage_count;

static LRESULT CALLBACK parent_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == WM_CTLCOLORSTATIC && mode)
    {
        SetTextColor((HDC)wparam, RGB(255, 0, 0));
        SetBkMode((HDC)wparam, TRANSPARENT);
        return (LRESULT)GetStockObject(WHITE_BRUSH);
    }
    if (message == WM_NOTIFY && ((NMHDR *)lparam)->code == NM_CUSTOMDRAW)
    {
        NMCUSTOMDRAW *draw = (NMCUSTOMDRAW *)lparam;
        LOGFONTW font;

        GetObjectW(GetCurrentObject(draw->hdc, OBJ_FONT), sizeof(font), &font);
        if (print)
            printf("  draw: stage %05lx item %Id state %x rect %ld,%ld-%ld,%ld text %06lx underline %d bkmode %d\n",
                   draw->dwDrawStage, draw->dwItemSpec, draw->uItemState, draw->rc.left, draw->rc.top, draw->rc.right,
                   draw->rc.bottom, GetTextColor(draw->hdc), font.lfUnderline, GetBkMode(draw->hdc));
        if (stage_count < 8) stages[stage_count++] = draw->dwDrawStage;
        if (mode < 2) return CDRF_DODEFAULT;
        if (draw->dwDrawStage == CDDS_PREPAINT) return CDRF_NOTIFYITEMDRAW;
        if (draw->dwDrawStage == CDDS_ITEMPREPAINT)
        {
            SetTextColor(draw->hdc, draw->dwItemSpec == 1 ? RGB(0, 255, 0) : RGB(0, 0, 255));
            if (mode == 3)
            {
                SelectObject(draw->hdc, GetStockObject(SYSTEM_FONT));
                return CDRF_NEWFONT;
            }
            if (mode == 4) return CDRF_SKIPDEFAULT;
        }
        return CDRF_DODEFAULT;
    }
    return DefWindowProcW(window, message, wparam, lparam);
}

static int count(HDC dc, const RECT *rect, COLORREF colour)
{
    int found = 0;

    for (int y = rect->top; y < rect->bottom; y++)
        for (int x = rect->left; x < rect->right; x++) found += GetPixel(dc, x, y) == colour;
    return found;
}

/* The control painted in MODE: pixels of each pure colour. */
static void paint(HWND link, int which, const char *name, int result[4])
{
    RECT rect;
    HDC dc;

    GetClientRect(link, &rect);
    mode = which;
    print = TRUE;
    stage_count = 0;
    printf("%s\n", name);
    RedrawWindow(link, NULL, NULL, RDW_INVALIDATE | RDW_ERASE | RDW_UPDATENOW);
    print = FALSE;
    dc = GetDC(link);
    result[0] = count(dc, &rect, RGB(0, 0, 0));
    result[1] = count(dc, &rect, RGB(255, 0, 0));
    result[2] = count(dc, &rect, RGB(0, 255, 0));
    result[3] = count(dc, &rect, RGB(0, 0, 255));
    ReleaseDC(link, dc);
    printf("  pixels: black %d red %d green %d blue %d\n", result[0], result[1], result[2], result[3]);
}

static void check(const char *what, BOOL good)
{
    printf("%s: %s\n", good ? "PASS" : "FAIL", what);
    failures += !good;
}

static int test(void)
{
    WNDCLASSW class = {.lpfnWndProc = parent_proc, .lpszClassName = L"syslink-draw", .hbrBackground = GetStockObject(WHITE_BRUSH)};
    INITCOMMONCONTROLSEX controls = {sizeof(controls), 0x8000 /* ICC_LINK_CLASS */};
    WCHAR file[MAX_PATH];
    HWND parent, link;
    int plain[4], coloured[4], drawn[4], font[4], skipped[4];

    InitCommonControlsEx(&controls);
    GetModuleFileNameW(GetModuleHandleW(L"comctl32.dll"), file, MAX_PATH);
    printf("%ls\n", file);
    RegisterClassW(&class);
    parent = CreateWindowW(class.lpszClassName, L"", WS_OVERLAPPEDWINDOW, 0, 0, 400, 200, NULL, NULL, NULL, NULL);
    link = CreateWindowW(L"SysLink", L"Before <a>one</a> middle <a>two</a>", WS_CHILD | WS_VISIBLE, 0, 0, 350, 60, parent,
                         (HMENU)7, NULL, NULL);
    if (!link) { printf("FAIL: no SysLink: %lu\n", GetLastError()); return 1; }
    SendMessageW(link, WM_SETFONT,
                 (WPARAM)CreateFontW(-11, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET, 0, 0,
                                     NONANTIALIASED_QUALITY, 0, L"Tahoma"), FALSE);
    ShowWindow(parent, SW_SHOWNA);
    UpdateWindow(parent);
    paint(link, 0, "plain", plain);
    check("asks before painting (CDDS_PREPAINT)", stage_count && stages[0] == CDDS_PREPAINT);
    paint(link, 1, "WM_CTLCOLORSTATIC sets red", coloured);
    check("the text takes WM_CTLCOLORSTATIC's colour", coloured[1] > 0 && !coloured[0]);
    paint(link, 2, "NM_CUSTOMDRAW: item 1 green, others blue", drawn);
    check("an item takes the colour of its CDDS_ITEMPREPAINT", drawn[2] > 0 && drawn[3] > 0 && !drawn[0] && !drawn[1]);
    paint(link, 3, "the same with CDRF_NEWFONT", font);
    check("and its font", font[2] > 0 && font[2] != drawn[2]);
    paint(link, 4, "the same with CDRF_SKIPDEFAULT", skipped);
    check("CDRF_SKIPDEFAULT changes nothing for an item", !memcmp(skipped, drawn, sizeof(drawn)));
    printf(failures ? "%d failed\n" : "all passed\n", failures);
    return failures;
}

/* C:\windows\rundll32.exe syslink-draw.dll,Run FILE: beside XP's comctl32.dll. It says nothing if
 * the program has no standard output, so it goes into a file. */
__declspec(dllexport) void CALLBACK Run(HWND owner, HINSTANCE instance, char *line, int show)
{
    (void)owner; (void)instance; (void)show;
    if (*line) freopen(line, "w", stdout);
    LoadLibraryW(L"shell32.dll");
    test();
    fflush(stdout);
}

#ifndef DLL
int wmain(void)
{
    return test();
}
#endif
