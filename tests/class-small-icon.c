/* Which picture a window class's small icon is, when the class names only the
 * big one: the icon's resource has an image of the small size, and that is it
 * (documented for WNDCLASSEX.hIconSm). The icons of class-small-icon.rc have a
 * red 32x32 image and a green or a blue 16x16 one, so the colour tells which
 * image was taken. Wine 12.0-rc3 without L0059 shrinks the big icon: red.
 *
 *   i686-w64-mingw32-windres class-small-icon.rc res.o
 *   i686-w64-mingw32-gcc -municode class-small-icon.c res.o -lgdi32 -luser32
 *
 * No arguments. Prints PASS or FAIL for each check.
 */
#include <windows.h>
#include <stdio.h>

static int failed;

static void check(const char *what, BOOL ok)
{
    printf("%s: %s\n", ok ? "PASS" : "FAIL", what);
    if (!ok) failed = 1;
}

/* The colour in the middle of an icon, and its width. */
static COLORREF middle(HICON icon, int *width)
{
    ICONINFO info = {0};
    BITMAP bitmap = {0};
    COLORREF color = CLR_INVALID;
    HDC dc;

    *width = 0;
    if (!icon || !GetIconInfo(icon, &info)) return CLR_INVALID;
    if (info.hbmColor && GetObjectW(info.hbmColor, sizeof(bitmap), &bitmap))
    {
        *width = bitmap.bmWidth;
        dc = CreateCompatibleDC(NULL);
        SelectObject(dc, info.hbmColor);
        color = GetPixel(dc, bitmap.bmWidth / 2, bitmap.bmHeight / 2);
        DeleteDC(dc);
    }
    DeleteObject(info.hbmColor);
    DeleteObject(info.hbmMask);
    return color;
}

static void check_small(const char *what, HICON icon, COLORREF expect)
{
    char text[200];
    int width;
    COLORREF color = middle(icon, &width);

    snprintf(text, sizeof(text), "%s: %d wide, colour %06lx (expected %d, %06lx)", what, width, (unsigned long)color,
             GetSystemMetrics(SM_CXSMICON), (unsigned long)expect);
    check(text, color == expect && width == GetSystemMetrics(SM_CXSMICON));
}

int wmain(void)
{
    static const BYTE zero[32 * 4];
    HINSTANCE instance = GetModuleHandleW(NULL);
    WNDCLASSEXW class = {.cbSize = sizeof(class)}, info = {.cbSize = sizeof(info)};
    HICON green = LoadIconW(instance, MAKEINTRESOURCEW(1)), blue = LoadIconW(instance, MAKEINTRESOURCEW(2)), plain;
    HWND window;
    int width;

    if (GetSystemMetrics(SM_CXSMICON) != 16 || GetSystemMetrics(SM_CXICON) != 32)
    {
        printf("SKIP: the icon sizes are not 32 and 16\n");
        return 0;
    }
    check("the big icon is the red 32x32 image", middle(green, &width) == RGB(255, 0, 0) && width == 32);

    class.lpfnWndProc = DefWindowProcW;
    class.hInstance = instance;
    class.hIcon = green;
    class.lpszClassName = L"small icon probe";
    check("the class is registered", RegisterClassExW(&class) != 0);
    window = CreateWindowExW(0, class.lpszClassName, L"", WS_OVERLAPPEDWINDOW, 0, 0, 100, 100, NULL, NULL, instance, NULL);
    check("the window is made", window != NULL);

    GetClassInfoExW(instance, class.lpszClassName, &info);
    check_small("GetClassInfoEx, after RegisterClassEx", info.hIconSm, RGB(0, 255, 0));
    check_small("GCLP_HICONSM, after RegisterClassEx", (HICON)GetClassLongPtrW(window, GCLP_HICONSM), RGB(0, 255, 0));

    SetClassLongPtrW(window, GCLP_HICON, (LONG_PTR)blue);
    check_small("GCLP_HICONSM, after another GCLP_HICON", (HICON)GetClassLongPtrW(window, GCLP_HICONSM), RGB(0, 0, 255));

    SetClassLongPtrW(window, GCLP_HICONSM, (LONG_PTR)green);
    check("a small icon that was set is given back", (HICON)GetClassLongPtrW(window, GCLP_HICONSM) == green);
    SetClassLongPtrW(window, GCLP_HICONSM, 0);
    check_small("GCLP_HICONSM, after it was taken away", (HICON)GetClassLongPtrW(window, GCLP_HICONSM), RGB(0, 0, 255));

    /* an icon without a resource: there is only the big one to shrink */
    plain = CreateIcon(instance, 32, 32, 1, 1, zero, zero);
    SetClassLongPtrW(window, GCLP_HICON, (LONG_PTR)plain);
    check("an icon without a resource gives a small one too", GetClassLongPtrW(window, GCLP_HICONSM) != 0);

    SetClassLongPtrW(window, GCLP_HICON, 0);
    check("no icon, no small one", GetClassLongPtrW(window, GCLP_HICONSM) == 0);

    DestroyWindow(window);
    return failed;
}
