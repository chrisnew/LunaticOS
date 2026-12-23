/* apphelp.dll's GetPermLayers and SetPermLayers (and the two Sdb functions that
 * do the same), with which XP's Compatibility tab keeps a program's settings.
 *
 *   perm-layers-test.exe [DLL]    the checks; exit code 0 and PASS when all pass
 *
 * DLL is another apphelp.dll, such as XP's own (I386/APPHELP.DL_ on the XP media,
 * extracted under another name into .local/); it passes under Wine. XP's then
 * tells its compatibility cache through kernel32's BaseUpdateAppcompatCache, a
 * stub in Wine, which this program replaces in its own memory (32-bit only).
 * Not documented, so arguments and results were found by calling XP's.
 *
 * It keeps layers for a made-up program, for the user and for the machine
 * (so it needs an administrator), and removes them. */
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>

#define KEY L"Software\\Microsoft\\Windows NT\\CurrentVersion\\AppCompatFlags\\Layers"
#define FOLDER L"C:\\perm layers probe"
#define PROGRAM FOLDER L"\\Some Program.exe"
#define NETWORK L"\\\\perm-layers-probe\\share\\a.exe"

typedef BOOL (WINAPI *get_t)(const WCHAR *, WCHAR *, DWORD *, DWORD);
typedef BOOL (WINAPI *set_t)(const WCHAR *, const WCHAR *, BOOL);

static get_t get;
static set_t set;
static int failures;

static void check(int ok, const char *what, int line)
{
    if (ok) return;
    failures++;
    printf("FAIL line %d: %s\n", line, what);
}
#define CHECK(x) check(!!(x), #x, __LINE__)

/* Whether the layers are EXPECTED (NULL: none), as the function and the registry say. */
static int layers(const WCHAR *path, DWORD flags, const WCHAR *expected)
{
    WCHAR buffer[200] = L"#";
    DWORD size = sizeof(buffer);
    BOOL ret = get(path, buffer, &size, flags);

    if (!expected) return !ret && !size && !wcscmp(buffer, L"#");
    /* XP says 2 bytes more than there are when it joins the machine's and the user's */
    return ret && !wcscmp(buffer, expected) && size >= (wcslen(expected) + 1) * sizeof(WCHAR) &&
           size <= (wcslen(expected) + 1 + (flags == 3)) * sizeof(WCHAR);
}

static int stored(HKEY root, const WCHAR *path, const WCHAR *expected)
{
    WCHAR buffer[200] = L"";
    DWORD size = sizeof(buffer), type = 0;
    HKEY key;
    LONG status = RegOpenKeyExW(root, KEY, 0, KEY_QUERY_VALUE | KEY_WOW64_64KEY, &key);

    if (!status)
    {
        status = RegQueryValueExW(key, path, NULL, &type, (BYTE *)buffer, &size);
        RegCloseKey(key);
    }
    if (!expected) return status == ERROR_FILE_NOT_FOUND;
    return !status && type == REG_SZ && !wcscmp(buffer, expected);
}

static void checks(BOOL null_removes)
{
    WCHAR buffer[200], other[MAX_PATH];
    DWORD size;

    CHECK(layers(PROGRAM, 1, NULL));
    CHECK(set(PROGRAM, L"WIN98", FALSE));
    CHECK(stored(HKEY_CURRENT_USER, PROGRAM, L"WIN98"));
    CHECK(stored(HKEY_LOCAL_MACHINE, PROGRAM, NULL));
    CHECK(layers(PROGRAM, 0, NULL));
    CHECK(layers(PROGRAM, 1, L"WIN98"));
    CHECK(layers(PROGRAM, 2, NULL));
    CHECK(layers(PROGRAM, 3, L"WIN98"));
    CHECK(layers(L"c:\\PERM layers PROBE\\some program.EXE", 1, L"WIN98"));

    size = 12;
    CHECK(get(PROGRAM, buffer, &size, 1) && size == 12);
    size = 10;
    wcscpy(buffer, L"#");
    CHECK(!get(PROGRAM, buffer, &size, 1) && size == 12 && !wcscmp(buffer, L"#"));

    /* kept as they are, unknown words too */
    CHECK(set(PROGRAM, L"WIN2000 256COLOR WIN4WINE_X=y", FALSE));
    CHECK(layers(PROGRAM, 1, L"WIN2000 256COLOR WIN4WINE_X=y"));
    CHECK(set(PROGRAM, L"  WIN98   256COLOR ", FALSE));
    CHECK(layers(PROGRAM, 1, L"  WIN98   256COLOR "));

    if (GetShortPathNameW(PROGRAM, other, MAX_PATH))
    {
        CHECK(set(other, L"NT4SP5", FALSE));
        CHECK(stored(HKEY_CURRENT_USER, PROGRAM, L"NT4SP5"));
        CHECK(layers(other, 1, L"NT4SP5"));
    }

    CHECK(set(PROGRAM, L"640X480 WIN95", TRUE));
    CHECK(stored(HKEY_LOCAL_MACHINE, PROGRAM, L"640X480 WIN95"));
    CHECK(layers(PROGRAM, 1, L"NT4SP5"));
    CHECK(layers(PROGRAM, 2, L"640X480 WIN95"));
    CHECK(layers(PROGRAM, 3, L"640X480 WIN95 NT4SP5"));

    CHECK(set(PROGRAM, L"", TRUE));
    CHECK(set(PROGRAM, L"", FALSE));
    CHECK(set(PROGRAM, L"", FALSE));  /* nothing there any more */
    CHECK(stored(HKEY_CURRENT_USER, PROGRAM, NULL));
    CHECK(stored(HKEY_LOCAL_MACHINE, PROGRAM, NULL));
    CHECK(layers(PROGRAM, 3, NULL));

    CHECK(set(PROGRAM, L"WIN95", FALSE));
    CHECK(set(PROGRAM, NULL, FALSE) == null_removes);
    CHECK(stored(HKEY_CURRENT_USER, PROGRAM, null_removes ? NULL : L"WIN95"));
    CHECK(set(PROGRAM, L"", FALSE));
    CHECK(!set(NULL, L"WIN98", FALSE));
    CHECK(!set(FOLDER L"\\missing.exe", L"WIN98", FALSE));
    CHECK(stored(HKEY_CURRENT_USER, FOLDER L"\\missing.exe", NULL));

    /* a network path is not looked up */
    CHECK(set(NETWORK, L"WIN98", FALSE));
    CHECK(stored(HKEY_CURRENT_USER, NETWORK, L"WIN98"));
    CHECK(set(NETWORK, L"", FALSE));
    CHECK(stored(HKEY_CURRENT_USER, NETWORK, NULL));
}

int wmain(int argc, WCHAR **argv)
{
    HMODULE module = LoadLibraryW(argc > 1 ? argv[1] : L"apphelp.dll");
    HANDLE file;

    get = (get_t)(void *)GetProcAddress(module, "GetPermLayers");
    set = (set_t)(void *)GetProcAddress(module, "SetPermLayers");
    if (!get || !set)
    {
        printf("FAIL no GetPermLayers or SetPermLayers\n");
        return 1;
    }
#ifdef __i386__
    if (argc > 1)
    {
        static const BYTE nothing[] = { 0xb8, 1, 0, 0, 0, 0xc2, 12, 0 };  /* return 1, 3 arguments */
        void *stub = (void *)GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "BaseUpdateAppcompatCache");
        DWORD old;
        if (stub && VirtualProtect(stub, sizeof(nothing), PAGE_EXECUTE_READWRITE, &old))
            memcpy(stub, nothing, sizeof(nothing));
    }
#endif
    CreateDirectoryW(FOLDER, NULL);
    file = CreateFileW(PROGRAM, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    if (file == INVALID_HANDLE_VALUE)
    {
        printf("FAIL cannot make the made-up program\n");
        return 1;
    }
    CloseHandle(file);
    checks(FALSE);
    get = (get_t)(void *)GetProcAddress(module, "SdbGetPermLayerKeys");
    set = (set_t)(void *)GetProcAddress(module, "SdbSetPermLayerKeys");
    CHECK(get && set);
    if (get && set) checks(TRUE);
    DeleteFileW(PROGRAM);
    RemoveDirectoryW(FOLDER);

    if (!failures) printf("PASS\n");
    return failures != 0;
}
