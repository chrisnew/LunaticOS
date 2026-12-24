/* DirectDraw without 3D for one program (Wine patch L0025): the word SOFTDRAW among its
 * compatibility layers, from the environment, from the settings kept for its path, and in
 * a program that it starts; and that the variable WINE_D3D_CONFIG still comes first.
 *
 *   soft-draw-test.exe       the checks; exit code 0 and PASS when all pass
 *
 * Wine only: it asks wined3d which renderer it uses. It keeps a setting for its own path
 * while it runs and removes it again. tests/d3d-renderer.c shows what works with it. */
#include <windows.h>
#include <ddraw.h>
#include <stdio.h>
#include <wchar.h>

#define OURS L"Software\\win4wine\\Compatibility"
enum { OPENGL = 2, NO3D = 3 }; /* enum wined3d_renderer */

static int failures;
static WCHAR self[MAX_PATH];

/* The renderer, and 16 more when DirectDraw gives a screen that can be drawn on. */
static DWORD look(void)
{
    typedef HRESULT (WINAPI *create_t)(GUID *, IDirectDraw **, IUnknown *);
    typedef int (CDECL *renderer_t)(void);
    create_t create = (create_t)(void *)GetProcAddress(LoadLibraryW(L"ddraw.dll"), "DirectDrawCreate");
    renderer_t renderer = (renderer_t)(void *)GetProcAddress(LoadLibraryW(L"wined3d.dll"), "wined3d_get_renderer");
    DDSURFACEDESC desc = {.dwSize = sizeof(desc), .dwFlags = DDSD_CAPS, .ddsCaps.dwCaps = DDSCAPS_PRIMARYSURFACE};
    IDirectDrawSurface *primary;
    IDirectDraw *ddraw;
    DWORD result;

    if (!create || !renderer) return 99;
    result = renderer();
    if (create(NULL, &ddraw, NULL)) return result;
    if (!IDirectDraw_SetCooperativeLevel(ddraw, GetDesktopWindow(), DDSCL_NORMAL) &&
        !IDirectDraw_CreateSurface(ddraw, &desc, &primary, NULL))
    {
        result += 16;
        IDirectDrawSurface_Release(primary);
    }
    IDirectDraw_Release(ddraw);
    return result;
}

static DWORD run(const WCHAR *argument)
{
    STARTUPINFOW startup = {.cb = sizeof(startup)};
    PROCESS_INFORMATION process;
    WCHAR line[MAX_PATH + 32];
    DWORD code = ~0u;

    swprintf(line, sizeof(line) / sizeof(*line), L"\"%ls\" %ls", self, argument);
    if (!CreateProcessW(self, line, NULL, NULL, FALSE, 0, NULL, NULL, &startup, &process)) return code;
    WaitForSingleObject(process.hProcess, 30000);
    GetExitCodeProcess(process.hProcess, &code);
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    return code;
}

static void check(const char *what, const WCHAR *layers, const WCHAR *config, const WCHAR *argument, DWORD expected)
{
    DWORD got;

    SetEnvironmentVariableW(L"__COMPAT_LAYER", layers);
    SetEnvironmentVariableW(L"WINE_D3D_CONFIG", config);
    got = run(argument);
    if (got != expected) failures++;
    printf("%s: %s: %ld, expected %ld\n", got == expected ? "ok" : "FAIL", what, (long)got, (long)expected);
    fflush(stdout);
}

int wmain(int argc, WCHAR **argv)
{
    static const WCHAR word[] = L"SOFTDRAW";
    HKEY key;

    GetModuleFileNameW(NULL, self, MAX_PATH);
    if (argc > 1 && !wcscmp(argv[1], L"look")) return look();
    if (argc > 1 && !wcscmp(argv[1], L"start")) return run(L"look");

    check("without the word", NULL, NULL, L"look", OPENGL + 16);
    check("with it", L"SOFTDRAW", NULL, L"look", NO3D + 16);
    check("among others, in lower case", L"WIN98 softdraw ONECPU", NULL, L"look", NO3D + 16);
    check("a longer word is another one", L"SOFTDRAWING", NULL, L"look", OPENGL + 16);
    check("in a program that the program starts", L"SOFTDRAW", NULL, L"start", NO3D + 16);
    check("the variable comes first", L"SOFTDRAW", L"renderer=gl", L"look", OPENGL + 16);
    check("a variable about something else", L"SOFTDRAW", L"csmt=1", L"look", NO3D + 16);
    if (!RegCreateKeyExW(HKEY_CURRENT_USER, OURS, 0, NULL, 0, KEY_SET_VALUE | KEY_WOW64_64KEY, NULL, &key, NULL))
    {
        RegSetValueExW(key, self, 0, REG_SZ, (const BYTE *)word, sizeof(word));
        check("kept for the program's path", NULL, NULL, L"look", NO3D + 16);
        RegDeleteValueW(key, self);
        RegCloseKey(key);
        check("and removed again", NULL, NULL, L"look", OPENGL + 16);
    }
    else failures++;
    printf(failures ? "FAIL\n" : "PASS\n");
    return failures != 0;
}
