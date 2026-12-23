/* What a program that wants 256 colors gets on a desktop of its own (the word
 * DESKTOP=640x480, Wine patches L0022 and L0023; plans/compatibility-tab.md, task 4b).
 * It reports, it does not judge: "yes" is what Windows does with 256 colors.
 *
 *   colors-256-test.exe [SECONDS]   run a copy on such a desktop, with SECONDS after each
 *                                   picture (default 0) to look at the screen
 *   colors-256-test.exe here [SECONDS]
 *                                   the same on this desktop: it changes the mode, for a real Windows
 *
 * It copies itself to C:\colors 256 probe and removes that again. */
#include <windows.h>
#include <ddraw.h>
#include <stdio.h>
#include <stdlib.h>
#include <wchar.h>

#define OURS L"Software\\win4wine\\Compatibility"
#define FOLDER L"C:\\colors 256 probe"
#define PROGRAM FOLDER L"\\Colors.exe"

static int hold;

static void say(const char *what, BOOL works, const char *detail)
{
    printf("  %-3s %s%s%s\n", works ? "yes" : "NO", what, *detail ? ": " : "", detail);
    fflush(stdout);
}

static void caps(const char *when)
{
    HDC dc = GetDC(NULL);
    DEVMODEW mode = { .dmSize = sizeof(mode) };
    int raster = GetDeviceCaps(dc, RASTERCAPS);

    EnumDisplaySettingsW(NULL, ENUM_CURRENT_SETTINGS, &mode);
    printf("%s: mode %lux%lux%lu, BITSPIXEL %d, NUMCOLORS %d, RC_PALETTE %s, SIZEPALETTE %d, NUMRESERVED %d\n", when,
           mode.dmPelsWidth, mode.dmPelsHeight, mode.dmBitsPerPel, GetDeviceCaps(dc, BITSPIXEL), GetDeviceCaps(dc, NUMCOLORS),
           raster & RC_PALETTE ? "yes" : "no", GetDeviceCaps(dc, SIZEPALETTE), GetDeviceCaps(dc, NUMRESERVED));
    fflush(stdout);
    ReleaseDC(NULL, dc);
}

static void pump(DWORD time)
{
    DWORD end = GetTickCount() + time;
    MSG message;

    do
    {
        while (PeekMessageW(&message, NULL, 0, 0, PM_REMOVE)) DispatchMessageW(&message);
        Sleep(10);
    } while ((int)(end - GetTickCount()) > 0);
}

/* A pixel as it is on the screen, not in the window's memory. */
static COLORREF screen_pixel(int x, int y)
{
    HDC screen = GetDC(NULL), memory = CreateCompatibleDC(screen);
    BITMAPINFO info = { .bmiHeader = { sizeof(info.bmiHeader), 1, 1, 1, 32, BI_RGB, 0, 0, 0, 0, 0 } };
    DWORD *bits;
    HBITMAP bitmap = CreateDIBSection(NULL, &info, DIB_RGB_COLORS, (void **)&bits, NULL, 0);
    DWORD pixel;

    pump(300 + hold * 1000);
    SelectObject(memory, bitmap);
    BitBlt(memory, 0, 0, 1, 1, screen, x, y, SRCCOPY);
    GdiFlush();
    pixel = *bits;
    DeleteDC(memory);
    DeleteObject(bitmap);
    ReleaseDC(NULL, screen);
    return RGB(pixel >> 16 & 255, pixel >> 8 & 255, pixel & 255);
}

static void check_pixel(const char *what, int x, int y, COLORREF expected)
{
    COLORREF got = screen_pixel(x, y);
    char detail[64];

    snprintf(detail, sizeof(detail), "%06lx on the screen, %06lx expected", got, expected);
    say(what, got == expected, detail);
}

static HWND make_window(void)
{
    WNDCLASSW class = { .lpfnWndProc = DefWindowProcW, .lpszClassName = L"Colors256Probe" };
    HWND window;

    RegisterClassW(&class);
    window = CreateWindowExW(WS_EX_TOPMOST, class.lpszClassName, L"256 colors", WS_POPUP | WS_VISIBLE, 0, 0, 640, 480, NULL, NULL,
                             NULL, NULL);
    SetForegroundWindow(window);
    pump(300);
    return window;
}

/* GDI's palette: colours by index, and changed without drawing again. */
static void gdi_palette(void)
{
    struct { WORD version, count; PALETTEENTRY entries[236]; } log = { 0x300, 236, {{0}} };
    struct { BITMAPINFOHEADER header; WORD index[256]; } dib = {{ sizeof(dib.header), 16, 16, 1, 8, BI_RGB, 0, 0, 0, 0, 0 }, {0}};
    PALETTEENTRY blue = { 10, 20, 200, PC_RESERVED }, seen[256];
    HWND window = make_window();
    HDC dc = GetDC(window);
    HPALETTE palette;
    HBRUSH brush;
    RECT left = { 0, 0, 320, 480 }, right = { 320, 0, 640, 480 };
    BYTE bits[256];
    char detail[64];
    UINT count;
    int i;

    for (i = 0; i < 236; i++)
        log.entries[i] = (PALETTEENTRY){ (BYTE)(i + 10), (BYTE)(250 - i), 77, PC_RESERVED };
    palette = CreatePalette((LOGPALETTE *)&log);
    SelectPalette(dc, palette, FALSE);
    count = RealizePalette(dc);
    snprintf(detail, sizeof(detail), "%u entries", count);
    say("RealizePalette maps the palette", count > 0 && count != GDI_ERROR, detail);
    count = GetSystemPaletteEntries(dc, 0, 256, seen);
    snprintf(detail, sizeof(detail), "%u", count);
    say("GetSystemPaletteEntries has 256 entries", count == 256, detail);

    brush = CreateSolidBrush(PALETTEINDEX(100));
    FillRect(dc, &left, brush);
    memset(bits, 100, sizeof(bits));
    for (i = 0; i < 256; i++) dib.index[i] = i;
    StretchDIBits(dc, right.left, 0, 320, 480, 0, 0, 16, 16, bits, (BITMAPINFO *)&dib, DIB_PAL_COLORS, SRCCOPY);
    check_pixel("a brush with a palette index", 100, 100, RGB(110, 150, 77));
    check_pixel("an 8 bit picture by palette index", 500, 100, RGB(110, 150, 77));
    say("AnimatePalette answers", AnimatePalette(palette, 100, 1, &blue), "");
    check_pixel("AnimatePalette changes the brush's area without drawing", 100, 100, RGB(10, 20, 200));
    check_pixel("AnimatePalette changes the picture without drawing", 500, 100, RGB(10, 20, 200));
    FillRect(dc, &left, brush);
    StretchDIBits(dc, right.left, 0, 320, 480, 0, 0, 16, 16, bits, (BITMAPINFO *)&dib, DIB_PAL_COLORS, SRCCOPY);
    check_pixel("the brush drawn again has the new colour", 100, 100, RGB(10, 20, 200));
    check_pixel("the picture drawn again has the new colour", 500, 100, RGB(10, 20, 200));
    ReleaseDC(window, dc);
    DestroyWindow(window);
    DeleteObject(brush);
    DeleteObject(palette);
}

/* DirectDraw in the whole screen with a palette, as most games of the time. */
static void direct_draw(void)
{
    DDSURFACEDESC desc = { .dwSize = sizeof(desc), .dwFlags = DDSD_CAPS, .ddsCaps = { DDSCAPS_PRIMARYSURFACE } };
    PALETTEENTRY entries[256] = {{0}}, blue = { 10, 20, 200, 0 };
    IDirectDrawSurface *primary = NULL;
    IDirectDrawPalette *palette = NULL;
    IDirectDraw *draw = NULL;
    HWND window = make_window();
    HRESULT result;
    char detail[64];
    unsigned int y;

    if (FAILED(result = DirectDrawCreate(NULL, &draw, NULL)) ||
        FAILED(result = IDirectDraw_SetCooperativeLevel(draw, window, DDSCL_EXCLUSIVE | DDSCL_FULLSCREEN)) ||
        FAILED(result = IDirectDraw_SetDisplayMode(draw, 640, 480, 8)))
    {
        snprintf(detail, sizeof(detail), "%#lx", result);
        say("DirectDraw sets 640x480 with 256 colors", FALSE, detail);
        if (draw) IDirectDraw_Release(draw);
        DestroyWindow(window);
        return;
    }
    say("DirectDraw sets 640x480 with 256 colors", TRUE, "");
    caps("  with DirectDraw's mode");
    entries[100] = (PALETTEENTRY){ 110, 150, 77, 0 };
    result = IDirectDraw_CreateSurface(draw, &desc, &primary, NULL);
    if (SUCCEEDED(result)) result = IDirectDraw_CreatePalette(draw, DDPCAPS_8BIT | DDPCAPS_ALLOW256, entries, &palette, NULL);
    if (SUCCEEDED(result)) result = IDirectDrawSurface_SetPalette(primary, palette);
    snprintf(detail, sizeof(detail), "%#lx", result);
    say("a primary surface with a palette", SUCCEEDED(result), detail);
    if (SUCCEEDED(result))
    {
        static const char *const pictures[] = {"a picture drawn at once", "drawn again after the window's messages"};
        int i;

        for (i = 0; i < 2; i++)
        {
            desc.dwSize = sizeof(desc);
            if (FAILED(result = IDirectDrawSurface_Lock(primary, NULL, &desc, DDLOCK_WAIT, NULL))) break;
            for (y = 0; y < desc.dwHeight; y++) memset((BYTE *)desc.lpSurface + y * desc.lPitch, 100, desc.dwWidth);
            IDirectDrawSurface_Unlock(primary, NULL);
            check_pixel(pictures[i], 320, 240, RGB(110, 150, 77));
        }
        IDirectDrawPalette_SetEntries(palette, 0, 100, 1, &blue);
        check_pixel("SetEntries changes it without drawing", 320, 240, RGB(10, 20, 200));
    }
    if (palette) IDirectDrawPalette_Release(palette);
    if (primary) IDirectDrawSurface_Release(primary);
    IDirectDraw_RestoreDisplayMode(draw);
    IDirectDraw_Release(draw);
    DestroyWindow(window);
}

static int probe(void)
{
    DEVMODEW mode = { .dmSize = sizeof(mode) }, eight = mode;
    BOOL listed = FALSE;
    char detail[32];
    LONG status;
    DWORD i;

    DestroyWindow(make_window()); /* the desktop is there with the first window */
    caps("at the start");
    for (i = 0; EnumDisplaySettingsW(NULL, i, &mode); i++)
        listed |= mode.dmPelsWidth == 640 && mode.dmPelsHeight == 480 && mode.dmBitsPerPel == 8;
    say("640x480 with 256 colors is among the modes", listed, "");
    printf("GDI in the first mode\n");
    gdi_palette();
    printf("DirectDraw\n");
    direct_draw();
    pump(300);
    caps("after DirectDraw");
    eight.dmFields = DM_PELSWIDTH | DM_PELSHEIGHT | DM_BITSPERPEL;
    eight.dmPelsWidth = 640;
    eight.dmPelsHeight = 480;
    eight.dmBitsPerPel = 8;
    status = ChangeDisplaySettingsW(&eight, CDS_FULLSCREEN);
    snprintf(detail, sizeof(detail), "%ld", status);
    say("ChangeDisplaySettings sets 256 colors", status == DISP_CHANGE_SUCCESSFUL, detail);
    caps("with 256 colors");
    printf("GDI with 256 colors\n");
    gdi_palette();
    ChangeDisplaySettingsW(NULL, 0);
    return 0;
}

int wmain(int argc, WCHAR **argv)
{
    STARTUPINFOW startup = { .cb = sizeof(startup), .dwFlags = STARTF_USESTDHANDLES };
    PROCESS_INFORMATION process;
    WCHAR self[MAX_PATH], line[MAX_PATH + 40];
    const WCHAR layers[] = L"DESKTOP=640x480";
    HKEY key;

    if (argc > 1 && !wcscmp(argv[1], L"here"))
    {
        hold = argc > 2 ? _wtoi(argv[2]) : 0;
        return probe();
    }
    GetModuleFileNameW(NULL, self, MAX_PATH);
    CreateDirectoryW(FOLDER, NULL);
    if (!CopyFileW(self, PROGRAM, FALSE) ||
        RegCreateKeyExW(HKEY_CURRENT_USER, OURS, 0, NULL, 0, KEY_SET_VALUE | KEY_WOW64_64KEY, NULL, &key, NULL))
    {
        printf("cannot copy itself or keep the setting\n");
        return 1;
    }
    RegSetValueExW(key, PROGRAM, 0, REG_SZ, (const BYTE *)layers, sizeof(layers));
    swprintf(line, sizeof(line) / sizeof(*line), L"\"%ls\" here %ls", PROGRAM, argc > 1 ? argv[1] : L"0");
    startup.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
    startup.hStdOutput = GetStdHandle(STD_OUTPUT_HANDLE);
    startup.hStdError = GetStdHandle(STD_ERROR_HANDLE);
    if (CreateProcessW(PROGRAM, line, NULL, NULL, TRUE, 0, NULL, NULL, &startup, &process))
    {
        WaitForSingleObject(process.hProcess, 60000);
        CloseHandle(process.hThread);
        CloseHandle(process.hProcess);
    }
    else printf("cannot start the copy\n");
    RegDeleteValueW(key, PROGRAM);
    RegCloseKey(key);
    DeleteFileW(PROGRAM);
    RemoveDirectoryW(FOLDER);
    return 0;
}
