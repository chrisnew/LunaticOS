/* Starts the program of XP's that PROGRAM names, waits for it and ends with its
 * exit code. For programs that others start from the system directory, but that
 * need XP DLLs which may lie only beside them:
 *   shrpubw.exe   the Create A Shared Folder Wizard, which the Shared Folders
 *                 console starts; XP's mfc42u.dll and aclui.dll are beside MMC
 *   ntbackup.exe  Backup, which a drive's Properties and Control Panel start;
 *                 with XP's mfc42u.dll, comctl32.dll and ntmsapi.dll
 * Installed in C:\windows\system32 and syswow64 (w4w extras), as MMC turns the
 * redirection off. plans/mmc.md, plans/control-panel.md */
#ifndef UNICODE
#define UNICODE
#endif
#include <windows.h>
#include <wchar.h>

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE previous, WCHAR *arguments, int show)
{
    STARTUPINFOW startup;
    PROCESS_INFORMATION process;
    WCHAR *line;
    DWORD code;

    (void)instance; (void)previous; (void)show;
    if (!(line = LocalAlloc(LMEM_FIXED, (wcslen(arguments) + wcslen(PROGRAM) + 4) * sizeof(WCHAR)))) return ERROR_NOT_ENOUGH_MEMORY;
    wcscat(wcscat(wcscpy(line, L"\"" PROGRAM L"\""), L" "), arguments);
    GetStartupInfoW(&startup);
    if (!CreateProcessW(PROGRAM, line, NULL, NULL, TRUE, 0, NULL, NULL, &startup, &process)) return GetLastError();
    CloseHandle(process.hThread);
    WaitForSingleObject(process.hProcess, INFINITE);
    if (!GetExitCodeProcess(process.hProcess, &code)) code = GetLastError();
    CloseHandle(process.hProcess);
    LocalFree(line);
    return code;
}
