/* SHAddToRecentDocs for a file, then what the Recent folder and the RecentDocs
 * key hold. Run it as startmenu.exe, so that XP's shell32 answers.
 * Usage: startmenu.exe FILE */
#include <windows.h>
#include <shlobj.h>
#include <objbase.h>
#include <stdio.h>

int wmain(int argc, WCHAR **argv)
{
    WCHAR folder[MAX_PATH], pattern[MAX_PATH];
    WIN32_FIND_DATAW data;
    HANDLE find;
    HKEY key;
    if (argc < 2) return 2;
    CoInitialize(NULL);
    SHAddToRecentDocs(SHARD_PATHW, argv[1]);
    Sleep(1500);
    if (SHGetSpecialFolderPathW(NULL, folder, CSIDL_RECENT, FALSE))
        wprintf(L"Recent folder: %ls\n", folder);
    swprintf(pattern, MAX_PATH, L"%ls\\*", folder);
    for (find = FindFirstFileW(pattern, &data); find != INVALID_HANDLE_VALUE; ) {
        wprintf(L"  %ls\n", data.cFileName);
        if (!FindNextFileW(find, &data)) break;
    }
    wprintf(L"RecentDocs key: %ls\n",
            RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\RecentDocs",
                          0, KEY_READ, &key) ? L"missing" : L"present");
    return 0;
}
