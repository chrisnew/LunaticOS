/* OpenGL drawn into a child window lands on the child, also in a window with
 * a caption (Wine draws such a child offscreen and copies it with XComposite).
 * A child with a red OpenGL picture sits 40 pixels below the parent's client
 * top; the screen is then read through the public screen DC, as in
 * tests/screen-capture.c. With "other", the child is made and drawn by a
 * second process, as a screen saver draws its preview into Display Properties.
 * Usage: gl-child-test.exe [other]; prints PASS or FAIL. */
#include <windows.h>
#include <GL/gl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static LRESULT CALLBACK proc(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam)
{
    return DefWindowProcA(hwnd, msg, wparam, lparam);
}

static BOOL red(COLORREF c)
{
    return GetRValue(c) > 200 && GetGValue(c) < 60 && GetBValue(c) < 60;
}

/* The child and its picture, drawn until the process is ended. */
static HWND draw_child(HWND parent, BOOL forever)
{
    PIXELFORMATDESCRIPTOR pfd = {.nSize = sizeof(pfd), .nVersion = 1,
                                 .dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER,
                                 .iPixelType = PFD_TYPE_RGBA, .cColorBits = 24};
    HWND child = CreateWindowA("gl-child-test", NULL, WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS, 20, 40, 160, 120,
                               parent, NULL, GetModuleHandleA(NULL), NULL);
    HDC dc = GetDC(child);
    HGLRC context;
    MSG msg;

    if (!SetPixelFormat(dc, ChoosePixelFormat(dc, &pfd), &pfd) || !(context = wglCreateContext(dc)) ||
        !wglMakeCurrent(dc, context))
    {
        printf("FAIL: no OpenGL context (%lu)\n", GetLastError());
        ExitProcess(1);
    }
    for (int i = 0; forever || i < 40; i++)
    {
        while (PeekMessageA(&msg, NULL, 0, 0, PM_REMOVE)) DispatchMessageA(&msg);
        glClearColor(1.0f, 0.0f, 0.0f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        SwapBuffers(dc);
        Sleep(25);
    }
    return child;
}

int main(int argc, char **argv)
{
    WNDCLASSA wc = {.lpfnWndProc = proc, .hInstance = GetModuleHandleA(NULL), .lpszClassName = "gl-child-test",
                    .hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1), .hCursor = LoadCursorA(NULL, (LPCSTR)IDC_ARROW)};
    BOOL other = argc > 1 && !strcmp(argv[1], "other");
    PROCESS_INFORMATION pi = {0};
    HWND parent, child = NULL;
    HDC screen;
    POINT origin = {0, 0};
    RECT rect = {0, 0, 160, 120};
    MSG msg;
    BOOL inside, corner, above;
    COLORREF c_inside, c_corner, c_above;

    RegisterClassA(&wc);
    if (argc > 2 && !strcmp(argv[1], "child"))
    {
        draw_child((HWND)(ULONG_PTR)strtoul(argv[2], NULL, 0), TRUE);
        return 0;
    }
    parent = CreateWindowA("gl-child-test", other ? "GL child, other process" : "GL child",
                           WS_OVERLAPPEDWINDOW | WS_VISIBLE, 200, 100, 320, 280, NULL, NULL, wc.hInstance, NULL);
    SetForegroundWindow(parent);
    if (other)
    {
        STARTUPINFOA si = {.cb = sizeof(si)};
        char path[MAX_PATH], line[MAX_PATH + 40];

        GetModuleFileNameA(NULL, path, sizeof(path));
        snprintf(line, sizeof(line), "\"%s\" child %lu", path, (unsigned long)(ULONG_PTR)parent);
        if (!CreateProcessA(path, line, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi))
        {
            printf("FAIL: no second process (%lu)\n", GetLastError());
            return 1;
        }
        for (int i = 0; i < 80; i++)
        {
            while (PeekMessageA(&msg, NULL, 0, 0, PM_REMOVE)) DispatchMessageA(&msg);
            Sleep(25);
        }
        origin.x = 20;
        origin.y = 40;
        ClientToScreen(parent, &origin);
    }
    else
    {
        child = draw_child(parent, FALSE);
        ClientToScreen(child, &origin);
        GetClientRect(child, &rect);
    }
    screen = GetDC(NULL);
    c_inside = GetPixel(screen, origin.x + rect.right / 2, origin.y + rect.bottom / 2);
    c_corner = GetPixel(screen, origin.x + rect.right - 4, origin.y + rect.bottom - 4);
    c_above = GetPixel(screen, origin.x + rect.right / 2, origin.y - 6);
    ReleaseDC(NULL, screen);
    inside = red(c_inside);
    corner = red(c_corner);
    above = red(c_above);
    printf("child at %ld,%ld %ldx%ld: middle %06lx, bottom right %06lx, above %06lx\n", origin.x, origin.y,
           rect.right, rect.bottom, (unsigned long)c_inside, (unsigned long)c_corner, (unsigned long)c_above);
    printf("%s\n", inside && corner && !above ? "PASS" : "FAIL: the picture is not on the child");

    if (pi.hProcess)
    {
        TerminateProcess(pi.hProcess, 0);
        WaitForSingleObject(pi.hProcess, 5000);
    }
    DestroyWindow(parent);
    return inside && corner && !above ? 0 : 1;
}
