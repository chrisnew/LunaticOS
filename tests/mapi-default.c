/* Which mail program mapi32.dll takes: the user's choice (HKCU\Software\Clients\Mail) before the machine's
 * (HKLM). Two of Windows' DLLs that nothing here needs stand in for the providers of two mail programs. The
 * registry is not changed: this process sees keys of its own for HKCU and HKLM (RegOverridePredefKey).
 * Prints PASS or FAIL for each case; exit code 0 when all passed. */
#ifndef UNICODE
#define UNICODE
#endif
#include <windows.h>
#include <stdio.h>

#define SCRATCH L"Software\\Win4WineMapiTest"
static const WCHAR *const providers[] = {L"lz32.dll", L"cabinet.dll"};

static void set(HKEY root, const WCHAR *path, const WCHAR *name, const WCHAR *text)
{
    RegSetKeyValueW(root, path, name, REG_SZ, text, (wcslen(text) + 1) * sizeof(WCHAR));
}

/* The provider expected (0 or 1, -1 for none) with these default mail programs */
static int check(const char *what, const WCHAR *user, const WCHAR *machine, int expected)
{
    HKEY scratch, keys[2];
    HMODULE mapi;
    int found = -1;

    RegCreateKeyW(HKEY_CURRENT_USER, SCRATCH, &scratch);
    RegCreateKeyW(scratch, L"User", &keys[0]);
    RegCreateKeyW(scratch, L"Machine", &keys[1]);
    set(keys[1], L"Software\\Clients\\Mail\\First", L"DLLPath", providers[0]);
    set(keys[1], L"Software\\Clients\\Mail\\Second", L"DLLPath", providers[1]);
    if (user) set(keys[0], L"Software\\Clients\\Mail", NULL, user);
    if (machine) set(keys[1], L"Software\\Clients\\Mail", NULL, machine);
    RegOverridePredefKey(HKEY_CURRENT_USER, keys[0]);
    RegOverridePredefKey(HKEY_LOCAL_MACHINE, keys[1]);
    mapi = LoadLibraryW(L"mapi32.dll");
    for (int i = 0; i < 2; i++) if (GetModuleHandleW(providers[i])) found = found == -1 ? i : 2;
    if (mapi) FreeLibrary(mapi);
    RegOverridePredefKey(HKEY_LOCAL_MACHINE, NULL);
    RegOverridePredefKey(HKEY_CURRENT_USER, NULL);
    RegCloseKey(keys[0]);
    RegCloseKey(keys[1]);
    RegDeleteTreeW(scratch, NULL);
    RegCloseKey(scratch);
    RegDeleteKeyW(HKEY_CURRENT_USER, SCRATCH);
    printf("%s: %s (provider %d, expected %d)\n", mapi && found == expected ? "PASS" : "FAIL", what, found, expected);
    return !mapi || found != expected;
}

int main(void)
{
    int failed = 0;

    for (int i = 0; i < 2; i++)
        if (GetModuleHandleW(providers[i])) return printf("FAIL: %ls is loaded already\n", providers[i]), 1;
    failed += check("only the machine's", NULL, L"First", 0);
    failed += check("the user's before the machine's", L"Second", L"First", 1);
    failed += check("only the user's", L"Second", NULL, 1);
    failed += check("an empty choice of the user", L"", L"First", 0);
    failed += check("none", NULL, NULL, -1);
    return failed != 0;
}
