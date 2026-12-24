/* Which renderer Wine's DirectDraw and Direct3D use in a process, and what works with it
 * (plans/compatibility-tab.md, 3b, software drawing). It reports, it does not judge.
 *
 *   d3d-renderer-test.exe [SECONDS]        every case, each in a process of its own, drawing
 *                                          for SECONDS (default 2)
 *   d3d-renderer-test.exe CASE [SECONDS]   one of them: gl ddraw palette d3d7 d3d8 d3d9 d3d11
 *
 * Choose the renderer from outside: WINE_D3D_CONFIG=renderer=gdi (or no3d, vulkan, gl), or
 * LIBGL_ALWAYS_SOFTWARE=1 for Mesa's software OpenGL. "palette" sets 640x480 in 256 colors: run it
 * on a desktop of its own (explorer /desktop=probe,1024x600 ...).
 *
 * "asked" is wined3d's setting. "loaded" is what the process really has: the drivers mapped into it
 * and Mesa's software drawing threads, from /proc. "shown" is read back from the screen. */
#define DIRECT3D_VERSION 0x0700
#include "d3d-renderer.h"
#include <ddraw.h>
#include <d3d.h>
#include <GL/gl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int seconds = 2;
static DWORD start_time, frames;
static ULONGLONG start_cpu;
static const char *mark = "";
HWND window;

void say(const char *name, const char *format, ...)
{
    va_list args;
    printf("  %-9s ", name);
    va_start(args, format);
    vprintf(format, args);
    va_end(args);
    printf("\n");
    fflush(stdout);
}

BOOL result(const char *what, HRESULT hr)
{
    if (hr == S_OK) say(what, "yes");
    else say(what, "NO, %#lx", hr);
    return hr == S_OK;
}

static void pump(void)
{
    MSG message;
    while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) DispatchMessageA(&message);
}

void make_window(DWORD style)
{
    WNDCLASSA class = {0};
    RECT rect = {0, 0, WIDTH, HEIGHT};

    class.lpfnWndProc = DefWindowProcA;
    class.lpszClassName = "RendererProbe";
    class.hCursor = LoadCursorA(NULL, (char *)IDC_ARROW);
    RegisterClassA(&class);
    AdjustWindowRect(&rect, style, FALSE);
    window = CreateWindowA("RendererProbe", "Renderer probe", style | WS_VISIBLE, 20, 20,
                           rect.right - rect.left, rect.bottom - rect.top, NULL, NULL, NULL, NULL);
    SetForegroundWindow(window);
    pump();
}

static ULONGLONG cpu_time(void)
{
    FILETIME created, ended, kernel, user;
    GetProcessTimes(GetCurrentProcess(), &created, &ended, &kernel, &user);
    return (((ULONGLONG)kernel.dwHighDateTime << 32) | kernel.dwLowDateTime)
         + (((ULONGLONG)user.dwHighDateTime << 32) | user.dwLowDateTime);
}

void begin(void)
{
    frames = 0;
    start_time = GetTickCount();
    start_cpu = cpu_time();
}

BOOL more(void)
{
    pump();
    ++frames;
    return GetTickCount() - start_time < (DWORD)seconds * 1000;
}

void report(void)
{
    double elapsed = GetTickCount() - start_time, cpu = (cpu_time() - start_cpu) / 10000.0;
    if (frames && elapsed)
        say("speed", "%.1f frames a second, %.2f ms CPU a frame, %.0f%% of a CPU", frames * 1000 / elapsed,
            cpu / frames, cpu * 100 / elapsed);
}

static DWORD rgb(COLORREF color) { return GetRValue(color) << 16 | GetGValue(color) << 8 | GetBValue(color); }

static BOOL near_to(COLORREF color, DWORD expected)
{
    int i, difference = 0;
    for (i = 0; i < 24; i += 8) difference = max(difference, abs((int)(rgb(color) >> i & 255) - (int)(expected >> i & 255)));
    return difference < 9;
}

/* What is on the screen, in the middle of the window and in its corner. Colors are 0xRRGGBB. */
void shown(DWORD middle, DWORD corner)
{
    COLORREF a, b;
    POINT p = {WIDTH / 2, HEIGHT / 2}, q = {8, HEIGHT - 8};
    HDC dc;
    int i;

    for (i = 0; i < 20; i++) { pump(); Sleep(10); }
    ClientToScreen(window, &p);
    ClientToScreen(window, &q);
    dc = GetDC(NULL);
    a = GetPixel(dc, p.x, p.y);
    b = GetPixel(dc, q.x, q.y);
    ReleaseDC(NULL, dc);
    say("shown", "%s (middle %06lx, corner %06lx)", near_to(a, middle) && near_to(b, corner) ? "right" : "WRONG",
        rgb(a), rgb(b));
}

/* The process's drivers. Wine's file functions reach /proc, but only the program's own ID is
 * known here, not Linux's: it is found by the mark on its command line. */
static DWORD read_file(const char *path, char *buffer, DWORD size)
{
    HANDLE file = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    DWORD got, length = 0;

    if (file == INVALID_HANDLE_VALUE) return 0;
    while (length < size - 1 && ReadFile(file, buffer + length, size - 1 - length, &got, NULL) && got) length += got;
    CloseHandle(file);
    buffer[length] = 0;
    return length;
}

void loaded(void)
{
    static char maps[4 << 20];
    static const struct { const char *file, *name; } drivers[] =
        {{"libgallium", "OpenGL (Mesa)"}, {"libvulkan.so", "Vulkan"}, {"libvulkan_lvp", "lavapipe"}, {"libLLVM", "LLVM"}};
    char path[MAX_PATH], text[4096], line[512] = "";
    WIN32_FIND_DATAA found, task;
    HANDLE search, tasks;
    unsigned int i, software = 0;
    DWORD length, j;
    int (CDECL *get_renderer)(void) = (void *)GetProcAddress(GetModuleHandleA("wined3d.dll"), "wined3d_get_renderer");
    static const char *renderers[] = {"auto", "vulkan", "gl", "gdi (no 3D)"};

    if (get_renderer) say("asked", "%s", (unsigned int)get_renderer() < 4 ? renderers[get_renderer()] : "?");
    if ((search = FindFirstFileA("Z:\\proc\\*", &found)) == INVALID_HANDLE_VALUE) return;
    do
    {
        if (found.cFileName[0] < '0' || found.cFileName[0] > '9') continue;
        sprintf(path, "Z:\\proc\\%s\\cmdline", found.cFileName);
        length = read_file(path, text, sizeof(text));
        for (j = 0; j < length; j++) if (!text[j]) text[j] = ' ';
        if (!length || !strstr(text, mark) || !strstr(text, " child ")) continue;
        sprintf(path, "Z:\\proc\\%s\\maps", found.cFileName);
        length = read_file(path, maps, sizeof(maps));
        for (i = 0; i < ARRAYSIZE(drivers); i++)
            if (length && strstr(maps, drivers[i].file)) sprintf(line + strlen(line), "%s%s", *line ? ", " : "", drivers[i].name);
        sprintf(path, "Z:\\proc\\%s\\task\\*", found.cFileName);
        if ((tasks = FindFirstFileA(path, &task)) != INVALID_HANDLE_VALUE)
        {
            do
            {
                sprintf(path, "Z:\\proc\\%s\\task\\%s\\comm", found.cFileName, task.cFileName);
                if (read_file(path, text, sizeof(text)) && !strncmp(text, "llvmpipe", 8)) software++;
            } while (FindNextFileA(tasks, &task));
            FindClose(tasks);
        }
        if (!length) strcpy(line, "maps not readable");
        else if (!*line) strcpy(line, "no graphics driver");
        if (software) sprintf(line + strlen(line), ", %u llvmpipe threads", software);
        say("loaded", "%s", line);
        break;
    } while (FindNextFileA(search, &found));
    FindClose(search);
}

/* OpenGL itself, which wined3d's setting does not touch: a cleared window and Mesa's name. */
static void gl_case(void)
{
    PIXELFORMATDESCRIPTOR format = {.nSize = sizeof(format), .nVersion = 1, .iPixelType = PFD_TYPE_RGBA, .cColorBits = 32,
                                    .dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER};
    HGLRC context;
    HDC dc;

    make_window(WS_OVERLAPPEDWINDOW);
    dc = GetDC(window);
    if (!SetPixelFormat(dc, ChoosePixelFormat(dc, &format), &format) || !(context = wglCreateContext(dc)) || !wglMakeCurrent(dc, context))
    {
        say("context", "NO, %lu", GetLastError());
        return;
    }
    say("driver", "%s, OpenGL %s", (const char *)glGetString(GL_RENDERER), (const char *)glGetString(GL_VERSION));
    begin();
    do
    {
        glClearColor(0x20 / 255.0f, 0x40 / 255.0f, 0xc0 / 255.0f, 1);
        glClear(GL_COLOR_BUFFER_BIT);
        glColor3ub(0x20, 0xc0, 0x40);
        glRectf(-0.5f, -0.5f, 0.5f, 0.5f);
        SwapBuffers(dc);
    } while (more());
    report();
    loaded();
    shown(GREEN, BLUE);
}

static IDirectDraw7 *make_ddraw(DWORD level)
{
    DDDEVICEIDENTIFIER2 id;
    IDirectDraw7 *ddraw;
    DDCAPS caps = {0};

    if (!result("ddraw", DirectDrawCreateEx(NULL, (void **)&ddraw, &IID_IDirectDraw7, NULL))) return NULL;
    if (SUCCEEDED(IDirectDraw7_GetDeviceIdentifier(ddraw, &id, 0))) say("adapter", "%s", id.szDescription);
    caps.dwSize = sizeof(caps);
    if (SUCCEEDED(IDirectDraw7_GetCaps(ddraw, &caps, NULL)))
        say("caps", "3D %s, video memory %lu MB", caps.dwCaps & DDCAPS_3D ? "yes" : "no", caps.dwVidMemTotal >> 20);
    if (!result("level", IDirectDraw7_SetCooperativeLevel(ddraw, window, level))) return NULL;
    return ddraw;
}

static IDirectDrawSurface7 *make_surface(IDirectDraw7 *ddraw, const char *name, DWORD caps, int width, int height)
{
    IDirectDrawSurface7 *surface = NULL;
    DDSURFACEDESC2 desc = {0};
    HRESULT hr;

    desc.dwSize = sizeof(desc);
    desc.dwFlags = DDSD_CAPS | (width ? DDSD_WIDTH | DDSD_HEIGHT : 0);
    desc.ddsCaps.dwCaps = caps;
    desc.dwWidth = width;
    desc.dwHeight = height;
    if ((hr = IDirectDraw7_CreateSurface(ddraw, &desc, &surface, NULL)) != DD_OK) say(name, "NO, %#lx", hr);
    return surface;
}

static void fill(IDirectDrawSurface7 *surface, DWORD color)
{
    DDBLTFX effects = {0};
    effects.dwSize = sizeof(effects);
    effects.dwFillColor = color;
    IDirectDrawSurface7_Blt(surface, NULL, NULL, NULL, DDBLT_COLORFILL | DDBLT_WAIT, &effects);
}

static DWORD first_pixel(IDirectDrawSurface7 *surface, int x)
{
    DDSURFACEDESC2 desc = {0};
    DWORD color;

    desc.dwSize = sizeof(desc);
    if (FAILED(IDirectDrawSurface7_Lock(surface, NULL, &desc, DDLOCK_WAIT, NULL))) return ~0u;
    color = ((DWORD *)desc.lpSurface)[x] & 0xffffff;
    IDirectDrawSurface7_Unlock(surface, NULL);
    return color;
}

/* What else 2D programs ask for. */
static void ddraw_extras(IDirectDraw7 *ddraw)
{
    IDirectDrawSurface7 *surface, *target, *video;
    RECT left = {0, 0, 16, 32};
    DDSURFACEDESC2 desc = {0};
    DDBLTFX effects = {0};
    HRESULT hr;
    HDC dc;

    if ((surface = make_surface(ddraw, "video mem", DDSCAPS_OFFSCREENPLAIN | DDSCAPS_VIDEOMEMORY, 32, 32))) say("video mem", "yes");
    if (!(surface = make_surface(ddraw, "source", DDSCAPS_OFFSCREENPLAIN, 32, 32))
        || !(target = make_surface(ddraw, "target", DDSCAPS_OFFSCREENPLAIN, 64, 64))) return;
    fill(surface, BLUE);
    effects.dwSize = sizeof(effects);
    effects.dwFillColor = GREEN;
    IDirectDrawSurface7_Blt(surface, &left, NULL, NULL, DDBLT_COLORFILL | DDBLT_WAIT, &effects);
    hr = IDirectDrawSurface7_Blt(target, NULL, surface, NULL, DDBLT_WAIT, NULL);
    say("stretch", hr == DD_OK && first_pixel(target, 2) == GREEN && first_pixel(target, 60) == BLUE ? "yes" : "NO, %#lx", hr);
    effects.dwDDFX = DDBLTFX_MIRRORLEFTRIGHT;
    hr = IDirectDrawSurface7_Blt(target, NULL, surface, NULL, DDBLT_DDFX | DDBLT_WAIT, &effects);
    say("mirror", hr == DD_OK && first_pixel(target, 2) == BLUE && first_pixel(target, 60) == GREEN ? "yes" : "NO, %#lx", hr);
    if (result("GetDC", IDirectDrawSurface7_GetDC(target, &dc))) IDirectDrawSurface7_ReleaseDC(target, dc);

    /* A frame of a video, YUY2, onto RGB: white. */
    desc.dwSize = sizeof(desc);
    desc.dwFlags = DDSD_CAPS | DDSD_WIDTH | DDSD_HEIGHT | DDSD_PIXELFORMAT;
    desc.ddsCaps.dwCaps = DDSCAPS_OFFSCREENPLAIN;
    desc.dwWidth = desc.dwHeight = 32;
    desc.ddpfPixelFormat.dwSize = sizeof(desc.ddpfPixelFormat);
    desc.ddpfPixelFormat.dwFlags = DDPF_FOURCC;
    desc.ddpfPixelFormat.dwFourCC = MAKEFOURCC('Y', 'U', 'Y', '2');
    if ((hr = IDirectDraw7_CreateSurface(ddraw, &desc, &video, NULL)) == DD_OK
        && (hr = IDirectDrawSurface7_Lock(video, NULL, &desc, DDLOCK_WAIT, NULL)) == DD_OK)
    {
        DWORD i, color;
        for (i = 0; i < 32 * (DWORD)desc.lPitch / 4; i++) ((DWORD *)desc.lpSurface)[i] = 0x80eb80eb;
        IDirectDrawSurface7_Unlock(video, NULL);
        hr = IDirectDrawSurface7_Blt(target, NULL, video, NULL, DDBLT_WAIT, NULL);
        color = first_pixel(target, 8);
        say("YUY2", hr == DD_OK && (color & 0xf0f0f0) == 0xf0f0f0 ? "yes" : "NO, %#lx, %06lx", hr, color);
    }
    else say("YUY2", "NO, %#lx", hr);
}

/* A 2D game in a window: the CPU writes a whole picture, 300 sprites with a transparent color go
 * over it, then it is copied to the window. */
static void ddraw_case(void)
{
    IDirectDrawSurface7 *primary, *back, *sprite;
    IDirectDrawClipper *clipper;
    IDirectDraw7 *ddraw;
    DDSURFACEDESC2 desc;
    DDCOLORKEY key = {0, 0};
    RECT rect, target, middle = {8, 8, 24, 24};
    DDBLTFX effects = {0};
    HRESULT hr = S_OK, lock = S_OK, keyed = S_OK;
    unsigned int x, y;

    make_window(WS_OVERLAPPEDWINDOW);
    if (!(ddraw = make_ddraw(DDSCL_NORMAL))) return;
    primary = make_surface(ddraw, "primary", DDSCAPS_PRIMARYSURFACE, 0, 0);
    back = make_surface(ddraw, "back", DDSCAPS_OFFSCREENPLAIN, WIDTH, HEIGHT);
    sprite = make_surface(ddraw, "sprite", DDSCAPS_OFFSCREENPLAIN, 32, 32);
    if (!primary || !back || !sprite) return;
    IDirectDraw7_CreateClipper(ddraw, 0, &clipper, NULL);
    IDirectDrawClipper_SetHWnd(clipper, 0, window);
    IDirectDrawSurface7_SetClipper(primary, clipper);
    fill(sprite, 0);
    effects.dwSize = sizeof(effects);
    effects.dwFillColor = GREEN;
    IDirectDrawSurface7_Blt(sprite, &middle, NULL, NULL, DDBLT_COLORFILL | DDBLT_WAIT, &effects);
    IDirectDrawSurface7_SetColorKey(sprite, DDCKEY_SRCBLT, &key);
    begin();
    do
    {
        memset(&desc, 0, sizeof(desc));
        desc.dwSize = sizeof(desc);
        if (SUCCEEDED(lock = IDirectDrawSurface7_Lock(back, NULL, &desc, DDLOCK_WAIT, NULL)))
        {
            for (y = 0; y < HEIGHT; y++)
                for (x = 0; x < WIDTH; x++) ((DWORD *)((BYTE *)desc.lpSurface + y * desc.lPitch))[x] = BLUE;
            IDirectDrawSurface7_Unlock(back, NULL);
        }
        for (x = 0; x < 300; x++)
        {
            SetRect(&target, 160 + x % 20 * 16, 120 + x / 20 * 16 - 8, 192 + x % 20 * 16, 152 + x / 20 * 16 - 8);
            keyed = IDirectDrawSurface7_Blt(back, &target, sprite, NULL, DDBLT_KEYSRC | DDBLT_WAIT, NULL);
        }
        GetClientRect(window, &rect);
        MapWindowPoints(window, NULL, (POINT *)&rect, 2);
        hr = IDirectDrawSurface7_Blt(primary, &rect, back, NULL, DDBLT_WAIT, NULL);
    } while (more());
    report();
    result("lock", lock);
    result("sprites", keyed);
    result("blt", hr);
    ddraw_extras(ddraw);
    loaded();
    shown(GREEN, BLUE);
}

/* A 2D game in full screen with 256 colors: the CPU writes the back buffer, then a flip. */
static void palette_case(void)
{
    IDirectDrawSurface7 *primary = NULL, *back = NULL;
    DDSCAPS2 caps = {DDSCAPS_BACKBUFFER, 0, 0, {0}};
    IDirectDrawPalette *palette;
    PALETTEENTRY entries[256];
    DDSURFACEDESC2 desc = {0};
    IDirectDraw7 *ddraw;
    HRESULT hr;
    int y;

    make_window(WS_POPUP);
    if (!(ddraw = make_ddraw(DDSCL_EXCLUSIVE | DDSCL_FULLSCREEN))) return;
    if (!result("mode", IDirectDraw7_SetDisplayMode(ddraw, WIDTH, HEIGHT, 8, 0, 0))) return;
    desc.dwSize = sizeof(desc);
    desc.dwFlags = DDSD_CAPS | DDSD_BACKBUFFERCOUNT;
    desc.ddsCaps.dwCaps = DDSCAPS_PRIMARYSURFACE | DDSCAPS_FLIP | DDSCAPS_COMPLEX;
    desc.dwBackBufferCount = 1;
    if (!result("primary", IDirectDraw7_CreateSurface(ddraw, &desc, &primary, NULL))) return;
    if (!result("back", IDirectDrawSurface7_GetAttachedSurface(primary, &caps, &back))) return;
    memset(entries, 0, sizeof(entries));
    entries[1].peRed = 0x20, entries[1].peGreen = 0x40, entries[1].peBlue = 0xc0;
    entries[2].peRed = 0x20, entries[2].peGreen = 0xc0, entries[2].peBlue = 0x40;
    IDirectDraw7_CreatePalette(ddraw, DDPCAPS_8BIT | DDPCAPS_ALLOW256, entries, &palette, NULL);
    IDirectDrawSurface7_SetPalette(primary, palette);
    begin();
    do
    {
        memset(&desc, 0, sizeof(desc));
        desc.dwSize = sizeof(desc);
        if (SUCCEEDED(hr = IDirectDrawSurface7_Lock(back, NULL, &desc, DDLOCK_WAIT, NULL)))
        {
            for (y = 0; y < HEIGHT; y++)
            {
                BYTE *line = (BYTE *)desc.lpSurface + y * desc.lPitch;
                memset(line, 1, WIDTH);
                if (y >= 120 && y < 360) memset(line + 160, 2, 320);
            }
            IDirectDrawSurface7_Unlock(back, NULL);
        }
        hr = IDirectDrawSurface7_Flip(primary, NULL, DDFLIP_WAIT | DDFLIP_NOVSYNC);
    } while (more());
    report();
    result("flip", hr);
    loaded();
    shown(GREEN, BLUE);
    IDirectDraw7_RestoreDisplayMode(ddraw);
}

static HRESULT CALLBACK d3d_device(char *description, char *name, D3DDEVICEDESC7 *desc, void *context)
{
    (void)description, (void)context;
    say("device", "%s%s", name, desc->dwDevCaps & D3DDEVCAPS_HWRASTERIZATION ? ", in hardware" : "");
    return D3DENUMRET_OK;
}

/* Direct3D of the DirectX 5 to 7 games: which devices the program is offered, and drawing. */
static void d3d7_case(void)
{
    struct { float x, y, z, rhw; DWORD color; } square[4] =
        {{160, 120, 0.5f, 1, GREEN}, {480, 120, 0.5f, 1, GREEN}, {160, 360, 0.5f, 1, GREEN}, {480, 360, 0.5f, 1, GREEN}};
    IDirectDrawSurface7 *primary, *back;
    IDirect3DDevice7 *device = NULL;
    IDirectDraw7 *ddraw;
    IDirect3D7 *d3d;
    HRESULT hr;
    RECT rect;

    make_window(WS_OVERLAPPEDWINDOW);
    if (!(ddraw = make_ddraw(DDSCL_NORMAL))) return;
    if (!result("d3d7", IDirectDraw7_QueryInterface(ddraw, &IID_IDirect3D7, (void **)&d3d))) return;
    IDirect3D7_EnumDevices(d3d, d3d_device, NULL);
    primary = make_surface(ddraw, "primary", DDSCAPS_PRIMARYSURFACE, 0, 0);
    if (!(back = make_surface(ddraw, "target", DDSCAPS_OFFSCREENPLAIN | DDSCAPS_3DDEVICE, WIDTH, HEIGHT))) return;
    result("HAL", IDirect3D7_CreateDevice(d3d, &IID_IDirect3DHALDevice, back, &device));
    if (!device)
    {
        back = make_surface(ddraw, "target", DDSCAPS_OFFSCREENPLAIN | DDSCAPS_3DDEVICE | DDSCAPS_SYSTEMMEMORY, WIDTH, HEIGHT);
        if (back) result("RGB", IDirect3D7_CreateDevice(d3d, &IID_IDirect3DRGBDevice, back, &device));
    }
    if (device)
    {
        D3DVIEWPORT7 viewport = {0, 0, WIDTH, HEIGHT, 0, 1};
        IDirect3DDevice7_SetViewport(device, &viewport);
        IDirect3DDevice7_SetRenderState(device, D3DRENDERSTATE_LIGHTING, FALSE);
        IDirect3DDevice7_SetRenderState(device, D3DRENDERSTATE_ZENABLE, FALSE);
        begin();
        do
        {
            IDirect3DDevice7_Clear(device, 0, NULL, D3DCLEAR_TARGET, BLUE, 1, 0);
            IDirect3DDevice7_BeginScene(device);
            hr = IDirect3DDevice7_DrawPrimitive(device, D3DPT_TRIANGLESTRIP, D3DFVF_XYZRHW | D3DFVF_DIFFUSE, square, 4, 0);
            IDirect3DDevice7_EndScene(device);
            GetClientRect(window, &rect);
            MapWindowPoints(window, NULL, (POINT *)&rect, 2);
            IDirectDrawSurface7_Blt(primary, &rect, back, NULL, DDBLT_WAIT, NULL);
        } while (more());
        report();
        result("draw", hr);
    }
    loaded();
    if (device) shown(GREEN, BLUE);
}

int main(int argc, char **argv)
{
    static const struct { const char *name; void (*run)(void); } cases[] =
        {{"gl", gl_case}, {"ddraw", ddraw_case}, {"palette", palette_case}, {"d3d7", d3d7_case},
         {"d3d8", d3d8_case}, {"d3d9", d3d9_case}, {"d3d11", d3d11_case}};
    char self[MAX_PATH], command[MAX_PATH + 100], setting[256];
    const char *only = NULL;
    unsigned int i;

    if (argc > 4 && !strcmp(argv[1], "child"))
    {
        seconds = atoi(argv[3]);
        mark = argv[4];
        SetErrorMode(SEM_NOGPFAULTERRORBOX);
        for (i = 0; i < ARRAYSIZE(cases); i++) if (!strcmp(argv[2], cases[i].name)) cases[i].run();
        fflush(stdout);
        ExitProcess(0);
    }
    for (i = 1; i < (unsigned int)argc; i++)
        if (atoi(argv[i])) seconds = atoi(argv[i]);
        else only = argv[i];
    if (!GetEnvironmentVariableA("WINE_D3D_CONFIG", setting, sizeof(setting))) strcpy(setting, "not set");
    printf("%d-bit, WINE_D3D_CONFIG %s\n", (int)sizeof(void *) * 8, setting);
    GetModuleFileNameA(NULL, self, sizeof(self));
    for (i = 0; i < ARRAYSIZE(cases); i++)
    {
        STARTUPINFOA startup = {.cb = sizeof(startup)};
        PROCESS_INFORMATION process;
        DWORD code = 0;

        if (only && strcmp(only, cases[i].name)) continue;
        printf("%s\n", cases[i].name);
        fflush(stdout);
        sprintf(command, "\"%s\" child %s %d mark-%lu-%lu", self, cases[i].name, seconds, GetCurrentProcessId(), GetTickCount());
        if (!CreateProcessA(NULL, command, NULL, NULL, TRUE, 0, NULL, NULL, &startup, &process)) return 1;
        if (WaitForSingleObject(process.hProcess, 60000 + seconds * 1000) == WAIT_TIMEOUT)
        {
            say("end", "HANGS, ended");
            TerminateProcess(process.hProcess, 1);
        }
        else if (GetExitCodeProcess(process.hProcess, &code) && code) say("end", "CRASH, %#lx", code);
    }
    return 0;
}
