/* Programs that make trouble while the user drags a border of their window;
 * tests/border-drag.py --trouble DIR drags them (DIR has drag-trouble-test.exe).
 * Usage: drag-trouble-test MODE
 *   slow      each new size takes 120 ms
 *   hang      the fourth new size takes 7 s
 *   release   lets go of the mouse at each new size, as XP's Task Manager does
 *   grid      WM_SIZING allows multiples of 40 only
 *   changing  WM_WINDOWPOSCHANGING does not allow more than 500 x 300
 *   smallest  WM_GETMINMAXINFO: not less than 380 x 230
 *   hide      hides the window at the fourth new size, and shows it 500 ms later
 *   destroy   destroys it at the fourth new size
 *   exit      ends the program there
 *   menu      has a menu and child windows that move with its edges */
#include <windows.h>
#include <string.h>

static const char *mode;
static int sizes;
static HWND button, edit;
#define IS(name) (!strcmp(mode, name))

static LRESULT CALLBACK proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg)
    {
    case WM_SIZING:
        if (IS("grid"))
        {
            RECT *rect = (RECT *)lp;
            rect->right = rect->left + (rect->right - rect->left) / 40 * 40;
            rect->bottom = rect->top + (rect->bottom - rect->top) / 40 * 40;
            return TRUE;
        }
        break;
    case WM_WINDOWPOSCHANGING:
        if (IS("changing"))
        {
            WINDOWPOS *pos = (WINDOWPOS *)lp;
            if (!(pos->flags & SWP_NOSIZE)) { pos->cx = min(pos->cx, 500); pos->cy = min(pos->cy, 300); }
        }
        break;
    case WM_GETMINMAXINFO:
        if (IS("smallest")) { ((MINMAXINFO *)lp)->ptMinTrackSize.x = 380; ((MINMAXINFO *)lp)->ptMinTrackSize.y = 230; }
        break;
    case WM_SIZE:
        if (button) MoveWindow(button, LOWORD(lp) - 90, HIWORD(lp) - 32, 80, 24, TRUE);
        if (edit) MoveWindow(edit, 8, 8, LOWORD(lp) - 16, HIWORD(lp) - 48, TRUE);
        if (!(GetAsyncKeyState(VK_LBUTTON) & 0x8000)) break;
        sizes++;
        if (IS("slow")) Sleep(120);
        if (IS("release")) ReleaseCapture();
        if (sizes != 4) break;
        if (IS("hang")) Sleep(7000);
        if (IS("hide")) { ShowWindow(hwnd, SW_HIDE); SetTimer(hwnd, 1, 500, NULL); }
        if (IS("destroy")) DestroyWindow(hwnd);
        if (IS("exit")) ExitProcess(0);
        break;
    case WM_TIMER:
        KillTimer(hwnd, 1);
        ShowWindow(hwnd, SW_SHOW);
        break;
    case WM_PAINT:
    {
        PAINTSTRUCT ps;
        RECT rect;
        HDC dc = BeginPaint(hwnd, &ps);
        GetClientRect(hwnd, &rect);
        FillRect(dc, &rect, (HBRUSH)(COLOR_BTNFACE + 1));
        DrawTextA(dc, mode, -1, &rect, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcA(hwnd, msg, wp, lp);
}

int main(int argc, char **argv)
{
    WNDCLASSA cls = {.lpfnWndProc = proc, .hCursor = LoadCursorA(NULL, (const char *)IDC_ARROW), .lpszClassName = "Win4WineDragTrouble"};
    HMENU menu = NULL;
    HWND hwnd;
    MSG msg;

    mode = argc > 1 ? argv[1] : "slow";
    RegisterClassA(&cls);
    if (IS("menu")) { menu = CreateMenu(); AppendMenuA(menu, MF_STRING, 1, "&File"); AppendMenuA(menu, MF_STRING, 2, "&Edit"); }
    hwnd = CreateWindowExA(WS_EX_TOPMOST, cls.lpszClassName, "Drag trouble", WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, 200, 100, 480, 280,
                           0, menu, 0, 0);
    if (IS("menu"))
    {
        button = CreateWindowExA(0, "BUTTON", "OK", WS_CHILD | WS_VISIBLE, 380, 190, 80, 24, hwnd, 0, 0, 0);
        edit = CreateWindowExA(WS_EX_CLIENTEDGE, "EDIT", "text", WS_CHILD | WS_VISIBLE | ES_MULTILINE | WS_VSCROLL, 8, 8, 448, 170, hwnd, 0, 0, 0);
    }
    ShowWindow(hwnd, SW_SHOW);
    /* the loop of a drag takes WM_QUIT for itself */
    while (IsWindow(hwnd) && GetMessageA(&msg, 0, 0, 0) > 0) { TranslateMessage(&msg); DispatchMessageA(&msg); }
    return 0;
}
