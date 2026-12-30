/* Wine's mpr.dll with several network providers (Wine L0094): the error of the
 * one that knew the name is reported, whatever the others answer, and the lists
 * of connected drives are put together.
 *
 *   net-providers-test.exe             run in a prefix of its own, or in any: the
 *                                      list of providers is put back at the end
 *
 * The same file is the two providers, net-provider-a.dll and -b.dll (NAME, "a"
 * or "b"; tests/build.sh), which have to be beside it. Provider a knows the
 * computer \\a, b knows \\b, and the share says what happens to a connection:
 * denied, cancel, open, ok. Each other name is refused with WN_BAD_NETNAME. Both
 * say who they were asked by in the environment variable NET_PROVIDERS_ASKED.
 * It does not connect to anything. Prints PASS or FAIL lines; exit code 0 when
 * all pass. On Windows it needs an administrator (the list is in HKLM). */
#ifndef UNICODE
#define UNICODE
#define _UNICODE
#endif
#include <windows.h>
#include <winnetwk.h>
#include <npapi.h>
#include <stdio.h>
#include <wchar.h>

#ifdef NAME /* ---- the providers ---- */

#define WIDE2(x) L##x
#define WIDE(x) WIDE2(x)
#define EXPORT __declspec(dllexport)
#define PROVIDER L"Test provider " WIDE(NAME)

static void asked(void)
{
    WCHAR so_far[64] = {0};

    GetEnvironmentVariableW(L"NET_PROVIDERS_ASKED", so_far, 32);
    wcscat(so_far, WIDE(NAME));
    SetEnvironmentVariableW(L"NET_PROVIDERS_ASKED", so_far);
}

/* The share of \\NAME\share, or NULL. */
static const WCHAR *own_share(const WCHAR *name)
{
    const WCHAR *mine = L"\\\\" WIDE(NAME) L"\\";
    size_t length = wcslen(mine);

    return name && !_wcsnicmp(name, mine, length) ? name + length : NULL;
}

EXPORT DWORD APIENTRY NPGetCaps(DWORD index)
{
    switch (index)
    {
    case WNNC_SPEC_VERSION: return WNNC_SPEC_VERSION51;
    case WNNC_NET_TYPE: return *NAME == 'a' ? 0x7fe10000 : 0x7fe20000;
    case WNNC_CONNECTION:
        return WNNC_CON_ADDCONNECTION | WNNC_CON_ADDCONNECTION3 | WNNC_CON_CANCELCONNECTION | WNNC_CON_GETCONNECTIONS;
    case WNNC_ENUMERATION: return WNNC_ENUM_LOCAL | WNNC_ENUM_GLOBAL;
    case WNNC_DIALOG: return WNNC_DLG_GETRESOURCEINFORMATION;
    case WNNC_START: return 1;
    }
    return 0;
}

EXPORT DWORD APIENTRY NPAddConnection3(HWND owner, NETRESOURCEW *resource, WCHAR *password, WCHAR *user, DWORD flags)
{
    const WCHAR *share = own_share(resource->lpRemoteName);

    (void)owner, (void)password, (void)user, (void)flags;
    asked();
    if (!share) return WN_BAD_NETNAME;
    if (!wcscmp(share, L"denied")) return ERROR_LOGON_FAILURE;
    if (!wcscmp(share, L"cancel")) return WN_CANCEL;
    return WN_SUCCESS;
}

EXPORT DWORD APIENTRY NPAddConnection(NETRESOURCEW *resource, WCHAR *password, WCHAR *user)
{
    return NPAddConnection3(NULL, resource, password, user, 0);
}

EXPORT DWORD APIENTRY NPCancelConnection(WCHAR *name, BOOL force)
{
    const WCHAR *share = own_share(name);

    (void)force;
    asked();
    if (!share) return WN_NOT_CONNECTED;
    if (!wcscmp(share, L"denied")) return ERROR_UNEXP_NET_ERR;
    if (!wcscmp(share, L"open")) return WN_OPEN_FILES;
    return WN_SUCCESS;
}

EXPORT DWORD APIENTRY NPGetConnection(WCHAR *local, WCHAR *remote, DWORD *length)
{
    (void)local, (void)remote, (void)length;
    return WN_NOT_CONNECTED;
}

EXPORT DWORD APIENTRY NPGetResourceInformation(NETRESOURCEW *resource, void *buffer, DWORD *size, WCHAR **system)
{
    NETRESOURCEW *out = buffer;

    asked();
    if (!own_share(resource->lpRemoteName)) return WN_BAD_NETNAME;
    if (*size < sizeof(*out))
    {
        *size = sizeof(*out);
        return WN_MORE_DATA;
    }
    memset(out, 0, sizeof(*out));
    *system = NULL;
    return WN_SUCCESS;
}

/* Connected drives: a has two, b none, or with NET_PROVIDERS_B=1 one. */
struct list { DWORD next, count; };

EXPORT DWORD APIENTRY NPOpenEnum(DWORD scope, DWORD type, DWORD usage, NETRESOURCEW *resource, HANDLE *handle)
{
    struct list *list;

    (void)type, (void)usage, (void)resource;
    if (scope != RESOURCE_CONNECTED) return WN_NOT_SUPPORTED;
    list = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*list));
    list->count = *NAME == 'a' ? 2 : GetEnvironmentVariableW(L"NET_PROVIDERS_B", NULL, 0) ? 1 : 0;
    *handle = list;
    return WN_SUCCESS;
}

EXPORT DWORD APIENTRY NPEnumResource(HANDLE handle, DWORD *count, void *buffer, DWORD *size)
{
    static WCHAR locals[2][3] = {L"P:", L"Q:"}, remote[] = L"\\\\" WIDE(NAME) L"\\ok", provider[] = PROVIDER;
    struct list *list = handle;
    NETRESOURCEW *out = buffer;
    DWORD given = 0;

    if (list->next == list->count)
    {
        *count = 0;
        return WN_NO_MORE_ENTRIES;
    }
    /* Room for the entries and their strings, which the caller copies. */
    for (; list->next < list->count && given < *count && (given + 1) * (sizeof(*out) + 128) <= *size; given++)
    {
        memset(&out[given], 0, sizeof(*out));
        out[given].dwScope = RESOURCE_CONNECTED;
        out[given].dwType = RESOURCETYPE_DISK;
        out[given].lpLocalName = locals[list->next++];
        out[given].lpRemoteName = remote;
        out[given].lpProvider = provider;
    }
    *count = given;
    if (given) return WN_SUCCESS;
    *size = sizeof(*out) + 128;
    return WN_MORE_DATA;
}

EXPORT DWORD APIENTRY NPCloseEnum(HANDLE handle)
{
    HeapFree(GetProcessHeap(), 0, handle);
    return WN_SUCCESS;
}

#else /* ---- the test ---- */

static int failures;

static void check(BOOL ok, const char *what, DWORD got, DWORD expected)
{
    printf("  %s %s: %lu", ok ? "PASS" : "FAIL", what, got);
    if (!ok) printf(", expected %lu", expected), failures++;
    printf("\n");
}

static void is(const char *what, DWORD got, DWORD expected) { check(got == expected, what, got, expected); }

static DWORD add(const WCHAR *name)
{
    NETRESOURCEW resource = {.dwType = RESOURCETYPE_DISK, .lpRemoteName = (WCHAR *)name};

    SetEnvironmentVariableW(L"NET_PROVIDERS_ASKED", NULL);
    return WNetAddConnection3W(NULL, &resource, NULL, NULL, 0);
}

static DWORD information(const WCHAR *name, DWORD size)
{
    NETRESOURCEW resource = {.lpRemoteName = (WCHAR *)name};
    BYTE buffer[1024];
    WCHAR *system;

    return WNetGetResourceInformationW(&resource, buffer, &size, &system);
}

/* The connected drives, ROOM entries at a time. */
static DWORD connected(DWORD room)
{
    BYTE buffer[4096];
    DWORD total = 0, count, size, error;
    HANDLE handle;

    if (WNetOpenEnumW(RESOURCE_CONNECTED, RESOURCETYPE_ANY, 0, NULL, &handle)) return ~0u;
    do
    {
        count = room;
        size = sizeof(buffer);
        if (!(error = WNetEnumResourceW(handle, &count, buffer, &size))) total += count;
    } while (!error && total < 100);
    WNetCloseEnum(handle);
    return error == WN_NO_MORE_ENTRIES ? total : 1000 + error;
}

static int one_order(void)
{
    WCHAR who[64] = {0};

    is("connect \\\\a\\ok", add(L"\\\\a\\ok"), WN_SUCCESS);
    is("connect \\\\b\\ok", add(L"\\\\b\\ok"), WN_SUCCESS);
    is("a wrong password, \\\\a", add(L"\\\\a\\denied"), ERROR_LOGON_FAILURE);
    is("a wrong password, \\\\b", add(L"\\\\b\\denied"), ERROR_LOGON_FAILURE);
    is("a name nobody knows", add(L"\\\\c\\x"), WN_BAD_NETNAME);
    is("cancelled, \\\\a", add(L"\\\\a\\cancel"), WN_CANCEL);
    is("cancelled, \\\\b", add(L"\\\\b\\cancel"), WN_CANCEL);
    GetEnvironmentVariableW(L"NET_PROVIDERS_ASKED", who, 64);
    check(who[wcslen(who) - 1] == 'b', "nobody is asked after Cancel", wcslen(who), 0);
    is("information, no room, \\\\a", information(L"\\\\a\\ok", 4), WN_MORE_DATA);
    is("information, no room, \\\\b", information(L"\\\\b\\ok", 4), WN_MORE_DATA);
    is("information, \\\\a", information(L"\\\\a\\ok", 1024), WN_SUCCESS);
    is("information, a name nobody knows", information(L"\\\\c\\x", 1024), WN_BAD_NETNAME);
    is("disconnect \\\\a\\ok", WNetCancelConnection2W(L"\\\\a\\ok", 0, FALSE), WN_SUCCESS);
    is("disconnect, files open", WNetCancelConnection2W(L"\\\\a\\open", 0, FALSE), WN_OPEN_FILES);
    is("disconnect, an error of \\\\a", WNetCancelConnection2W(L"\\\\a\\denied", 0, FALSE), ERROR_UNEXP_NET_ERR);
    is("disconnect, an error of \\\\b", WNetCancelConnection2W(L"\\\\b\\denied", 0, FALSE), ERROR_UNEXP_NET_ERR);
    is("disconnect what is not", WNetCancelConnection2W(L"\\\\c\\x", 0, FALSE), WN_NOT_CONNECTED);
    SetEnvironmentVariableW(L"NET_PROVIDERS_B", NULL);
    is("drives, only a has some", connected(~0u), 2);
    is("drives, one at a time", connected(1), 2);
    SetEnvironmentVariableW(L"NET_PROVIDERS_B", L"1");
    is("drives of both", connected(~0u), 3);
    is("drives of both, one at a time", connected(1), 3);
    is("drives of both, two at a time", connected(2), 3);
    return failures != 0;
}

static LONG set(const WCHAR *key, const WCHAR *name, const WCHAR *value)
{
    return RegSetKeyValueW(HKEY_LOCAL_MACHINE, key, name, REG_SZ, value, (wcslen(value) + 1) * sizeof(WCHAR));
}

int wmain(int argc, WCHAR **argv)
{
    static const WCHAR order[] = L"System\\CurrentControlSet\\Control\\NetworkProvider\\Order";
    static const WCHAR *const orders[] = {L"NetProviderA,NetProviderB", L"NetProviderB,NetProviderA"};
    WCHAR before[1024] = {0}, self[MAX_PATH], folder[MAX_PATH], path[MAX_PATH + 32], key[128], line[MAX_PATH + 16];
    DWORD size = sizeof(before), code;
    int failed = 0, i;

    (void)argv;
    if (argc > 1) return one_order();
    GetModuleFileNameW(NULL, self, MAX_PATH);
    wcscpy(folder, self);
    *wcsrchr(folder, '\\') = 0;
    RegGetValueW(HKEY_LOCAL_MACHINE, order, L"ProviderOrder", RRF_RT_REG_SZ, NULL, before, &size);
    for (i = 0; i < 2; i++)
    {
        swprintf(key, 128, L"System\\CurrentControlSet\\Services\\NetProvider%c\\NetworkProvider", 'A' + i);
        swprintf(path, ARRAYSIZE(path), L"%ls\\net-provider-%c.dll", folder, 'a' + i);
        if (set(key, L"ProviderPath", path) || set(key, L"Name", i ? L"Test provider b" : L"Test provider a"))
        {
            printf("FAIL: the registry cannot be written\n");
            return 1;
        }
    }
    /* mpr reads the list when it is loaded: a process for each order. */
    for (i = 0; i < 2; i++)
    {
        STARTUPINFOW startup = {.cb = sizeof(startup)};
        PROCESS_INFORMATION process;

        printf("%ls\n", orders[i]);
        fflush(stdout);
        set(order, L"ProviderOrder", orders[i]);
        swprintf(line, ARRAYSIZE(line), L"\"%ls\" run", self);
        if (!CreateProcessW(NULL, line, NULL, NULL, TRUE, 0, NULL, NULL, &startup, &process)) code = 1;
        else
        {
            WaitForSingleObject(process.hProcess, 30000);
            GetExitCodeProcess(process.hProcess, &code);
        }
        failed += code != 0;
    }
    set(order, L"ProviderOrder", before);
    for (i = 0; i < 2; i++)
    {
        swprintf(key, 128, L"System\\CurrentControlSet\\Services\\NetProvider%c", 'A' + i);
        RegDeleteTreeW(HKEY_LOCAL_MACHINE, key);
    }
    printf("%s\n", failed ? "FAIL" : "PASS");
    return failed != 0;
}
#endif
