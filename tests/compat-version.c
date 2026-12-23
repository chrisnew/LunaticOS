/* The Windows version from a program's compatibility layers (Wine patches L0017
 * and L0018): those kept for its path, and those a child process inherits.
 *
 *   compat-version-test.exe         the checks; exit code 0 and PASS when all pass
 *   compat-version-test.exe show    print the version and layers this process sees
 *
 * It copies itself to C:\compat version probe, keeps layers for the copies there
 * and runs them, and for one in the Windows folder's system32; all of it is
 * removed again. */
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>

#define LAYERS L"Software\\Microsoft\\Windows NT\\CurrentVersion\\AppCompatFlags\\Layers"
#define OURS L"Software\\win4wine\\Compatibility"
#define FOLDER L"C:\\compat version probe"
#define FIRST FOLDER L"\\First.exe"
#define SECOND FOLDER L"\\Second.exe"
#define SYSTEM L"C:\\windows\\system32\\compat-version-probe.exe"
#define SYSWOW L"C:\\windows\\syswow64\\compat-version-probe.exe"

static int failures;

/* Major, minor and platform in one number; the exit code of a copy. */
static DWORD version(void)
{
    typedef LONG (WINAPI *get_t)(OSVERSIONINFOW *);
    get_t get = (get_t)(void *)GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "RtlGetVersion");
    OSVERSIONINFOW info = { .dwOSVersionInfoSize = sizeof(info) };

    get(&info);
    return info.dwPlatformId << 16 | info.dwMajorVersion << 8 | info.dwMinorVersion;
}

static DWORD run(const WCHAR *program, const WCHAR *arguments)
{
    STARTUPINFOW startup = { .cb = sizeof(startup) };
    PROCESS_INFORMATION process;
    WCHAR line[MAX_PATH * 2];
    DWORD code = ~0u;

    swprintf(line, sizeof(line) / sizeof(*line), L"\"%ls\" %ls", program, arguments);
    if (!CreateProcessW(program, line, NULL, NULL, FALSE, 0, NULL, NULL, &startup, &process)) return code;
    WaitForSingleObject(process.hProcess, 20000);
    GetExitCodeProcess(process.hProcess, &code);
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    return code;
}

static void layer(HKEY root, const WCHAR *key_name, const WCHAR *program, const WCHAR *value)
{
    HKEY key;
    if (RegCreateKeyExW(root, key_name, 0, NULL, 0, KEY_SET_VALUE | KEY_WOW64_64KEY, NULL, &key, NULL)) return;
    if (value) RegSetValueExW(key, program, 0, REG_SZ, (const BYTE *)value, (wcslen(value) + 1) * sizeof(WCHAR));
    else RegDeleteValueW(key, program);
    RegCloseKey(key);
}

static void check(const char *what, DWORD got, DWORD expected)
{
    if (got == expected) return;
    failures++;
    printf("FAIL %s: %#lx, expected %#lx\n", what, got, expected);
}

int wmain(int argc, WCHAR **argv)
{
    static const struct { const WCHAR *layers; DWORD version; } versions[] =
    {
        { L"WIN95", 0x10400 }, { L"WIN98", 0x1040a }, { L"NT4SP5", 0x20400 }, { L"WIN2000", 0x20500 },
        { L"WINXPSP3", 0x20501 }, { L"WIN7RTM", 0x20601 }, { L"WIN10RTM", 0x20a00 },
        { L"256COLOR win2000 DISABLETHEMES", 0x20500 }, { L"~ WIN7RTM", 0x20601 },
    };
    DWORD own = version(), i;
    WCHAR self[MAX_PATH], buffer[300] = L"";

    if (argc > 1 && !wcscmp(argv[1], L"show"))
    {
        OSVERSIONINFOW info = { .dwOSVersionInfoSize = sizeof(info) };
        GetVersionExW(&info);
        GetEnvironmentVariableW(L"__COMPAT_LAYER", buffer, 300);
        printf("GetVersionEx %lu.%lu.%lu platform %lu '%ls', __COMPAT_LAYER '%ls'\n", info.dwMajorVersion,
               info.dwMinorVersion, info.dwBuildNumber, info.dwPlatformId, info.szCSDVersion, buffer);
        return 0;
    }
    if (argc > 1 && !wcscmp(argv[1], L"version")) return own;
    if (argc > 1 && !wcscmp(argv[1], L"child")) return run(SECOND, L"version");

    GetModuleFileNameW(NULL, self, MAX_PATH);
    CreateDirectoryW(FOLDER, NULL);
    SetEnvironmentVariableW(L"__COMPAT_LAYER", NULL);
    if (!CopyFileW(self, FIRST, FALSE) || !CopyFileW(self, SECOND, FALSE))
    {
        printf("FAIL cannot copy itself\n");
        return 1;
    }
    check("no layers", run(FIRST, L"version"), own);
    for (i = 0; i < sizeof(versions) / sizeof(*versions); i++)
    {
        char name[100];
        layer(HKEY_CURRENT_USER, LAYERS, FIRST, versions[i].layers);
        snprintf(name, sizeof(name), "%ls", versions[i].layers);
        check(name, run(FIRST, L"version"), versions[i].version);
    }
    layer(HKEY_CURRENT_USER, LAYERS, FIRST, L"WIN2000");
    check("other program", run(SECOND, L"version"), own);
    check("child", run(FIRST, L"child"), 0x20500);
    layer(HKEY_CURRENT_USER, LAYERS, SECOND, L"WIN98");
    check("child with its own", run(FIRST, L"child"), 0x1040a);
    layer(HKEY_CURRENT_USER, LAYERS, SECOND, NULL);

    layer(HKEY_LOCAL_MACHINE, LAYERS, FIRST, L"WIN98");
    check("user before machine", run(FIRST, L"version"), 0x20500);
    layer(HKEY_CURRENT_USER, LAYERS, FIRST, L"256COLOR");
    check("machine", run(FIRST, L"version"), 0x1040a);
    layer(HKEY_LOCAL_MACHINE, LAYERS, FIRST, NULL);
    check("no version in it", run(FIRST, L"version"), own);

    /* our own key, before Windows' */
    layer(HKEY_CURRENT_USER, OURS, FIRST, L"WIN10RTM");
    check("ours", run(FIRST, L"version"), 0x20a00);
    layer(HKEY_CURRENT_USER, LAYERS, FIRST, L"WIN98");
    check("ours before Windows'", run(FIRST, L"version"), 0x20a00);
    check("ours in a child", run(FIRST, L"child"), 0x20a00);
    layer(HKEY_CURRENT_USER, OURS, FIRST, NULL);
    layer(HKEY_CURRENT_USER, LAYERS, FIRST, NULL);

    SetEnvironmentVariableW(L"__COMPAT_LAYER", L"WIN2000");
    check("the variable", run(FIRST, L"version"), 0x20500);

    SetEnvironmentVariableW(L"__COMPAT_LAYER", NULL);

    /* A 32-bit program's system32 is syswow64: both names are the same program. */
    if (CopyFileW(self, SYSTEM, FALSE))
    {
        layer(HKEY_CURRENT_USER, LAYERS, SYSTEM, L"WIN98");
        check("system32", run(SYSTEM, L"version"), 0x1040a);
        if (sizeof(void *) == 4 && GetFileAttributesW(SYSWOW) != INVALID_FILE_ATTRIBUTES)
        {
            check("system32's by the syswow64 name", run(SYSWOW, L"version"), 0x1040a);
            layer(HKEY_CURRENT_USER, LAYERS, SYSWOW, L"WIN2000");
            check("syswow64 first", run(SYSTEM, L"version"), 0x20500);
            layer(HKEY_CURRENT_USER, LAYERS, SYSWOW, NULL);
        }
        layer(HKEY_CURRENT_USER, LAYERS, SYSTEM, NULL);
        DeleteFileW(SYSTEM);
    }
    else printf("skipped: cannot write to system32\n");

    DeleteFileW(FIRST);
    DeleteFileW(SECOND);
    RemoveDirectoryW(FOLDER);
    if (!failures) printf("PASS\n");
    return failures != 0;
}
