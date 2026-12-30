/* Network folders over SFTP, WebDAV, FTP and NFS, as programs use them: mapping
 * by address and by name, the "Security Alert", listing, passwords, open files,
 * remembered connections, names in capitals. Needs the XP session with LunaticOS's network
 * providers (xp-explorer/helpers/lunaticnp.c, Wine patches 0171, 0175 and L0094)
 * and the server of tools/bench/files-peer.sh:
 *
 *   tools/bench/bench.sh files NAME
 *   netfolders-test.exe [PROTOCOL]      sftp, https, http, ftp or nfs; all without
 *
 * Run it with the session's D-Bus (DBUS_SESSION_BUS_ADDRESS), and with nothing
 * known about the server: ssh-keygen -R nas; rm the file trusted-certificates in
 * ~/.config/win4wine; secret-tool clear server nas; none of its folders connected.
 *
 * Each protocol has a drive letter from Q: to U:, which must be free, so that the five
 * can run at the same time; what is remembered for it is forgotten. The probe answers
 * the Security Alert itself. Prints PASS or FAIL for each check; the exit code is
 * the number of failures. Not for a real XP: the password is the bench's. */
#include <windows.h>
#include <winnetwk.h>
#include <stdio.h>
#include <string.h>

static int failures;
static const char *protocol;
static WCHAR letter[] = L"Q:", root[] = L"Q:\\", key[] = L"Network\\Q";  /* the protocol's */

static void check(int ok, const char *what, DWORD value)
{
    printf("%s %s: %s (%lu)\n", ok ? "PASS" : "FAIL", protocol, what, value);
    if (!ok) failures++;
}

static DWORD map(const WCHAR *letter, const WCHAR *remote, const WCHAR *user, const WCHAR *password, DWORD flags)
{
    NETRESOURCEW resource = {.dwType = RESOURCETYPE_DISK, .lpLocalName = (WCHAR *)letter,
                             .lpRemoteName = (WCHAR *)remote};
    return WNetAddConnection3W(NULL, &resource, password, user, flags);
}

static BOOL exists(const WCHAR *file)
{
    return GetFileAttributesW(file) != INVALID_FILE_ATTRIBUTES;
}

/* What was remembered for the drive, or "". */
static const WCHAR *remembered(void)
{
    static WCHAR remote[MAX_PATH];
    DWORD size = sizeof(remote);

    if (RegGetValueW(HKEY_CURRENT_USER, key, L"RemotePath", RRF_RT_REG_SZ, NULL, remote, &size))
        remote[0] = 0;
    return remote;
}

/* What XP's shell learns about NAME in capitals, as its shortcuts have it: the name
 * in the right case, and in *LEVELS the parts of what it is to connect to. */
static const WCHAR *in_capitals(const WCHAR *name, unsigned int *levels)
{
    static WCHAR whole[MAX_PATH];
    WCHAR capitals[MAX_PATH], *system = NULL, *p;
    NETRESOURCEW resource = {.dwType = RESOURCETYPE_DISK, .lpRemoteName = capitals};
    char buffer[2048];
    DWORD size = sizeof(buffer);

    wcscpy(capitals, name);
    CharUpperW(capitals);
    whole[0] = 0;
    *levels = 0;
    if (WNetGetResourceInformationW(&resource, buffer, &size, &system)) return whole;
    wcscpy(whole, ((NETRESOURCEW *)buffer)->lpRemoteName);
    for (p = whole + 2; *p; p++) *levels += *p == '\\';
    if (system) wcscat(whole, system);
    return whole;
}

/* The provider that lists the drive on REMOTE among the connected drives, and how many do. */
static const WCHAR *listed(const WCHAR *remote, unsigned int *times)
{
    static WCHAR provider[64];
    char buffer[16384];
    DWORD count, size, i;
    HANDLE list;

    *times = 0;
    provider[0] = 0;
    if (WNetOpenEnumW(RESOURCE_CONNECTED, RESOURCETYPE_DISK, 0, NULL, &list)) return provider;
    for (;;)
    {
        NETRESOURCEW *resource = (NETRESOURCEW *)buffer;

        count = -1;
        size = sizeof(buffer);
        if (WNetEnumResourceW(list, &count, buffer, &size) || !count) break;
        for (i = 0; i < count; i++)
            if (resource[i].lpLocalName && !wcscmp(resource[i].lpLocalName, letter) &&
                !_wcsicmp(resource[i].lpRemoteName, remote))
            {
                lstrcpynW(provider, resource[i].lpProvider, ARRAYSIZE(provider));
                ++*times;
            }
    }
    WNetCloseEnum(list);
    return provider;
}

/* Answers a Security Alert with ANSWER; ALERT gets its text, DEFAULTS its default button. */
static WCHAR alert[2048];
static volatile LONG answer, alerts, defaults, running = 1;

static BOOL CALLBACK longest(HWND window, LPARAM unused)
{
    WCHAR text[2048];

    (void)unused;
    if (GetWindowTextW(window, text, ARRAYSIZE(text)) > (int)wcslen(alert)) wcscpy(alert, text);
    return TRUE;
}

static DWORD WINAPI watch(void *unused)
{
    GUITHREADINFO info = {.cbSize = sizeof(info)};
    DWORD process, i;
    HWND window;

    (void)unused;
    for (; running; Sleep(50))
    {
        if (!(window = FindWindowW(L"#32770", L"Security Alert"))) continue;
        GetWindowThreadProcessId(window, &process);
        if (process != GetCurrentProcessId()) continue;  /* another protocol's, run at the same time */
        Sleep(200);
        alert[0] = 0;
        EnumChildWindows(window, longest, 0);
        /* A message box has the focus on its default button, which Enter presses. */
        for (info.hwndFocus = NULL, i = 0; !info.hwndFocus && i < 20; Sleep(100), i++)
        {
            if (i) SetForegroundWindow(window);
            GetGUIThreadInfo(GetWindowThreadProcessId(window, NULL), &info);
        }
        defaults = GetDlgCtrlID(info.hwndFocus);
        alerts++;
        PostMessageW(window, WM_COMMAND, answer, 0);
        while (IsWindow(window)) Sleep(20);
    }
    return 0;
}

static const struct test
{
    const char *protocol;
    const WCHAR *address, *remote, *file, *provider, *user, *password;
    BOOL asks;       /* about a key or a certificate */
    BOOL logs_on;    /* wants the password */
    BOOL writes;
} tests[] = {
    {"sftp", L"sftp://visitor@nas/srv/files", L"\\\\nas@SFTP\\srv\\files", L"Welcome.txt", L"SFTP Network", L"visitor",
     L"Visitor ^1", TRUE, TRUE, TRUE},
    {"https", L"https://nas/dav", L"\\\\nas@SSL\\DavWWWRoot\\dav", L"Welcome.txt", L"Web Client Network", L"visitor", L"Visitor ^1",
     TRUE, TRUE, TRUE},
    {"http", L"http://nas/open", L"\\\\nas\\DavWWWRoot\\open", L"Open.txt", L"Web Client Network", NULL, NULL, FALSE, FALSE, FALSE},
    {"ftp", L"ftp://nas/", L"\\\\nas@FTP\\FtpRoot", L"Welcome.txt", L"FTP Network", NULL, NULL, FALSE, FALSE, FALSE},
    {"nfs", L"nfs://nas/files", L"\\\\nas@NFS\\files", L"Welcome.txt", L"NFS Network", NULL, NULL, FALSE, FALSE, FALSE},
};

static void run(const struct test *t)
{
    WCHAR name[MAX_PATH], file[MAX_PATH], drive[MAX_PATH], written[MAX_PATH];
    char buffer[2048], text[32] = {0};
    const WCHAR *provider;
    unsigned int times, levels;
    WCHAR *rest;
    DWORD r, size, done;
    HANDLE handle;
    DWORD (WINAPI *restore)(HWND, LPCWSTR) =
        (void *)GetProcAddress(GetModuleHandleW(L"mpr.dll"), "WNetRestoreConnectionW");

    protocol = t->protocol;
    swprintf(file, MAX_PATH, L"%ls\\%ls", t->remote, t->file);
    swprintf(drive, MAX_PATH, L"%ls\\%ls", letter, t->file);
    swprintf(written, MAX_PATH, L"%ls\\netfolders-%hs.txt", letter, t->protocol);
    alerts = 0;
    if (GetDriveTypeW(root) != DRIVE_NO_ROOT_DIR)
    {
        check(FALSE, "its drive letter is free", letter[0]);
        return;
    }
    if (t->asks)
    {
        r = map(letter, t->address, t->user, t->password, 0);
        check(r == ERROR_MUTUAL_AUTH_FAILED, "an unknown server is refused where nobody is asked", r);
        answer = IDNO;
        r = map(letter, t->address, t->user, t->password, CONNECT_INTERACTIVE);
        check(r == ERROR_CANCELLED && alerts == 1, "\"No\" to the Security Alert ends it", r);
        check(defaults == IDNO, "\"No\" is the default", defaults);
        check(wcsstr(alert, L"\"nas\"") && wcsstr(alert, wcscmp(t->provider, L"SFTP Network") ? L"certificate" : L"SHA256:"), "it names the server",
              wcslen(alert));
        check(GetDriveTypeW(root) == DRIVE_NO_ROOT_DIR, "and nothing is connected", 0);
        answer = IDYES;
        r = map(letter, t->address, t->user, t->password, CONNECT_INTERACTIVE);
        check(r == NO_ERROR && alerts == 2, "\"Yes\" connects", r);
        WNetCancelConnection2W(letter, 0, FALSE);
    }
    r = map(letter, t->address, t->user, t->password, 0);
    check(r == NO_ERROR, "map an address", r);
    check(alerts == (t->asks ? 2 : 0), "without a question", alerts);
    check(GetDriveTypeW(root) == DRIVE_REMOTE, "the drive is remote", GetDriveTypeW(root));
    size = MAX_PATH;
    r = WNetGetConnectionW(letter, name, &size);
    check(!r && !_wcsicmp(name, t->remote), "WNetGetConnection gives the UNC name", r);
    check(exists(drive), "a file on the drive", GetLastError());
    check(exists(file), "the same file by its UNC path", GetLastError());
    provider = listed(t->remote, &times);
    check(times == 1 && !wcscmp(provider, t->provider), "listed once, by its own provider", times);
    size = sizeof(buffer);
    r = WNetGetUniversalNameW(drive, UNIVERSAL_NAME_INFO_LEVEL, buffer, &size);
    check(!r && !_wcsicmp(((UNIVERSAL_NAME_INFOW *)buffer)->lpUniversalName, file), "universal name", r);
    r = map(letter, t->address, t->user, t->password, 0);
    check(r == ERROR_ALREADY_ASSIGNED, "the letter is taken", r);

    if (t->writes)
    {
        DeleteFileW(written);
        handle = CreateFileW(written, GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_NEW, 0, NULL);
        check(handle != INVALID_HANDLE_VALUE && WriteFile(handle, "written", 7, &done, NULL), "write a file",
              GetLastError());
        r = WNetCancelConnection2W(letter, 0, FALSE);
        check(r == ERROR_OPEN_FILES, "disconnecting with a file open is refused", r);
        CloseHandle(handle);
        handle = CreateFileW(written, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
        done = 0;
        ReadFile(handle, text, sizeof(text) - 1, &done, NULL);
        CloseHandle(handle);
        check(!strcmp(text, "written"), "read it back", done);
        check(DeleteFileW(written), "delete it", GetLastError());
    }
    check(!wcsncmp(in_capitals(file, &levels), t->remote, wcslen(t->remote)), "a name in capitals gets its own case", 0);
    check(levels == 1, "the share is the first folder: the shell finds its own way below it", levels);
    r = WNetCancelConnection2W(letter, 0, FALSE);
    check(r == NO_ERROR, "disconnect", r);
    check(GetDriveTypeW(root) == DRIVE_NO_ROOT_DIR, "the letter is free", GetDriveTypeW(root));
    check(!exists(file), "the UNC path is gone", 0);
    r = WNetCancelConnection2W(letter, 0, FALSE);
    check(r == WN_NOT_CONNECTED, "disconnect again", r);

    r = map(letter, t->remote, t->user, t->password, 0);
    check(r == NO_ERROR && exists(drive), "map the UNC name", r);
    WNetCancelConnection2W(letter, 0, FALSE);
    check(!wcscmp(in_capitals(t->remote, &levels), t->remote), "in its own case when it is not connected", levels);
    wcscpy(name, t->remote);
    CharUpperW(name);
    r = map(letter, name, t->user, t->password, 0);
    check(r == NO_ERROR && exists(drive), "map the UNC name in capitals", r);
    WNetCancelConnection2W(letter, 0, FALSE);
    /* XP's shell connects to the first name of a folder only. */
    wcscpy(name, t->remote);
    if ((rest = wcschr(wcschr(name + 2, '\\') + 1, '\\'))) *rest = 0;
    r = map(NULL, name, t->user, t->password, 0);
    check(r == NO_ERROR && exists(t->remote), "connect to its first folder", r);
    WNetCancelConnection2W(name, 0, TRUE);
    WNetCancelConnection2W(t->remote, 0, TRUE);
    check(!exists(t->remote), "and end that", GetLastError());
    if (t->logs_on)
    {
        swprintf(name, MAX_PATH, L"nas\\%ls", t->user);
        r = map(letter, t->address, name, t->password, 0);
        check(r == NO_ERROR, "the user name as XP's password dialog completes it", r);
        WNetCancelConnection2W(letter, 0, FALSE);
        r = map(letter, t->address, t->user, L"wrong", 0);
        check(r == ERROR_LOGON_FAILURE || r == ERROR_ACCESS_DENIED, "a wrong password", r);
        if (!r) WNetCancelConnection2W(letter, 0, TRUE);
    }
    swprintf(name, MAX_PATH, L"%ls%lsnothing-there", t->address, t->address[wcslen(t->address) - 1] == '/' ? L"" : L"/");
    r = map(letter, name, t->user, t->password, 0);
    check(r == ERROR_BAD_NET_NAME, "no such folder", r);
    if (!r) WNetCancelConnection2W(letter, 0, TRUE);
    swprintf(name, MAX_PATH, L"%hs://no-such-computer/x", t->protocol);
    r = map(letter, name, NULL, NULL, 0);
    check(r == ERROR_BAD_NETPATH, "no such computer", r);

    r = map(letter, t->address, t->user, t->password, CONNECT_UPDATE_PROFILE | CONNECT_INTERACTIVE);
    check(r == NO_ERROR && !wcscmp(remembered(), t->remote), "remembered by its UNC name", r);
    r = WNetCancelConnection2W(letter, 0, FALSE);
    check(r == NO_ERROR && *remembered(), "disconnected, still remembered", r);
    /* That says nothing of the user, but net-connect knows. */
    r = restore ? restore(NULL, letter) : ERROR_PROC_NOT_FOUND;
    check(r == NO_ERROR && exists(drive), "WNetRestoreConnection", r);
    WNetCancelConnection2W(letter, 0, FALSE);
    r = WNetCancelConnection2W(letter, CONNECT_UPDATE_PROFILE, FALSE);
    check(r == NO_ERROR && !*remembered(), "forgotten", r);
    check(alerts == (t->asks ? 2 : 0), "no further question", alerts);
}

int main(int argc, char **argv)
{
    HANDLE thread;
    size_t i;

    setvbuf(stdout, NULL, _IONBF, 0);
    thread = CreateThread(NULL, 0, watch, NULL, 0, NULL);
    for (i = 0; i < ARRAYSIZE(tests); i++)
        if (argc < 2 || !strcmp(argv[1], tests[i].protocol))
        {
            letter[0] = root[0] = key[8] = 'Q' + i;
            run(&tests[i]);
        }
    running = 0;
    WaitForSingleObject(thread, 1000);
    printf("%d failures\n", failures);
    return failures;
}
