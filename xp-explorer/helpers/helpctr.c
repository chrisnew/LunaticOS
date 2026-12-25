/* Help and Support Center for the XP shell: LunaticOS's own help pages.
 *
 * XP's Start menu, F1 on the desktop or in a folder window and a folder's
 * Help menu all run "C:\windows\system32\helpctr.exe -FromStartHelp" (32-bit:
 * syswow64, where w4w extras puts this file). XP's own Help and Support
 * Center is not installed; this opens ours, C:\xp\help\helpctr.hta, in XP's
 * mshta.exe beside IE6's engine (plans/p2-bugs.md, task 5). A window that is
 * open already comes forward instead of a second one, on the page it shows.
 * It opens the start page, except for the topics of TOPICS: compatibility_tab from
 * the Compatibility tab's "Learn more" (as in the hcp:// address of XP's own page)
 * linux_services from Help in the Linux Services console (lunaticsvc.c) and
 * windows_firewall from the links in Windows Firewall (lunaticfw.c), automatic_updates
 * from the one in Automatic Updates (lunaticwu.c) and wschelp from
 * those in XP's Security Center (also an hcp:// address).
 * Usage: helpctr.exe [any XP arguments] */
#ifndef UNICODE
#define UNICODE
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <wchar.h>

#define TITLE L"Help and Support Center"
#define PAGES L"C:\\xp\\help\\helpctr.hta"

static const struct { const WCHAR *topic, *page; } topics[] = {
    {L"compatibility_tab", L" compat.htm"},
    {L"linux_services", L" services.htm"},
    {L"windows_firewall", L" firewall.htm"},
    {L"automatic_updates", L" security.htm"},
    {L"wschelp", L" security.htm"},
};

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE previous, WCHAR *command_line, int show)
{
    WCHAR program[MAX_PATH], line[2 * MAX_PATH];
    STARTUPINFOW startup = {.cb = sizeof(startup)};
    PROCESS_INFORMATION process;
    const WCHAR *page = L"";
    HWND window = FindWindowW(L"HTML Application Host Window Class", TITLE);
    (void)instance; (void)previous; (void)show;

    if (window)
    {
        if (IsIconic(window)) ShowWindow(window, SW_RESTORE);
        SetForegroundWindow(window);
        return 0;
    }
    if (FAILED(SHGetFolderPathW(NULL, CSIDL_PROGRAM_FILES, NULL, SHGFP_TYPE_CURRENT, program)))
        wcscpy(program, L"C:\\Program Files");
    wcscat(program, L"\\Internet Explorer\\mshta.exe");
    if (GetFileAttributesW(program) == INVALID_FILE_ATTRIBUTES || GetFileAttributesW(PAGES) == INVALID_FILE_ATTRIBUTES)
    {
        MessageBoxW(NULL, L"Help and Support is not installed. Run LunaticOS's setup again to add it.", TITLE,
                    MB_OK | MB_ICONINFORMATION);
        return 1;
    }
    for (size_t i = 0; i < sizeof(topics) / sizeof(*topics); i++)
        if (StrStrIW(command_line, topics[i].topic)) page = topics[i].page;
    swprintf(line, sizeof(line) / sizeof(*line), L"\"%ls\" \"%ls\"%ls", program, PAGES, page);
    if (!CreateProcessW(program, line, NULL, NULL, FALSE, 0, NULL, NULL, &startup, &process))
        return 1;
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    return 0;
}
