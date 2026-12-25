/* shrpubw.exe: starts XP's Create A Shared Folder Wizard, C:\xp\mmc\shrpubw.exe,
 * waits for it and ends with its exit code. The Shared Folders console starts
 * the wizard from the system directory, but its DLLs (XP's mfc42u.dll and
 * aclui.dll) are only beside MMC. Installed as C:\windows\system32\shrpubw.exe
 * and in syswow64 (w4w extras), as MMC turns the redirection off.
 * plans/mmc.md */
#ifndef UNICODE
#define UNICODE
#endif
#include <windows.h>
#include <wchar.h>

#define WIZARD L"C:\\xp\\mmc\\shrpubw.exe"

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE previous, WCHAR *arguments, int show)
{
    STARTUPINFOW startup;
    PROCESS_INFORMATION process;
    WCHAR *line;
    DWORD code;

    (void)instance; (void)previous; (void)show;
    if (!(line = LocalAlloc(LMEM_FIXED, (wcslen(arguments) + 32) * sizeof(WCHAR)))) return ERROR_NOT_ENOUGH_MEMORY;
    wcscat(wcscat(wcscpy(line, L"\"" WIZARD L"\""), L" "), arguments);
    GetStartupInfoW(&startup);
    if (!CreateProcessW(WIZARD, line, NULL, NULL, TRUE, 0, NULL, NULL, &startup, &process)) return GetLastError();
    CloseHandle(process.hThread);
    WaitForSingleObject(process.hProcess, INFINITE);
    if (!GetExitCodeProcess(process.hProcess, &code)) code = GetLastError();
    CloseHandle(process.hProcess);
    LocalFree(line);
    return code;
}
