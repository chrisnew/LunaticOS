/* Our rstrui.exe, in the place of XP's System Restore
 * (C:\windows\system32\restore), which needs services of Windows: it opens
 * Timeshift through session/restore.c. plans/control-panel.md, task 8.
 *
 *   rstrui.exe                   open System Restore
 *   rstrui.exe /icon FROM TO     give the program file TO the first icon of the
 *                                program FROM: w4w extras does this with XP's own
 *                                rstrui.exe, as Control Panel and the Start menu
 *                                show the icon of this file */
#ifndef UNICODE
#define UNICODE
#endif
#include <windows.h>
#include <shellapi.h>
#include <wchar.h>

#include "linuxhelper.h"

#pragma pack(push, 2)
struct group_entry
{
    BYTE width, height, colors, reserved;
    WORD planes, bits;
    DWORD size;
    WORD id;
};
struct group
{
    WORD reserved, type, count;
    struct group_entry entries[];
};
#pragma pack(pop)

static void *resource(HMODULE module, const WCHAR *name, const WCHAR *type, DWORD *size)
{
    HRSRC found = FindResourceW(module, name, type);
    HGLOBAL data = found ? LoadResource(module, found) : NULL;

    *size = found ? SizeofResource(module, found) : 0;
    return data ? LockResource(data) : NULL;
}

static BOOL CALLBACK first_group(HMODULE module, const WCHAR *type, WCHAR *name, LONG_PTR param)
{
    HANDLE update = *(HANDLE *)param;
    DWORD size, bytes;
    struct group *group = resource(module, name, type, &size);
    BOOL done = group && size >= sizeof(*group) && size >= sizeof(*group) + group->count * sizeof(*group->entries);

    for (int i = 0; done && i < group->count; i++)
    {
        WCHAR *id = MAKEINTRESOURCEW(group->entries[i].id);
        void *image = resource(module, id, (WCHAR *)RT_ICON, &bytes);
        done = image && UpdateResourceW(update, (WCHAR *)RT_ICON, id, LANG_NEUTRAL, image, bytes);
    }
    if (!done || !UpdateResourceW(update, (WCHAR *)RT_GROUP_ICON, MAKEINTRESOURCEW(1), LANG_NEUTRAL, group, size))
        *(HANDLE *)param = NULL;
    return FALSE; /* the first is enough */
}

static int copy_icon(const WCHAR *from, const WCHAR *to)
{
    HMODULE module = LoadLibraryExW(from, NULL, LOAD_LIBRARY_AS_DATAFILE);
    HANDLE update, state;

    if (!module) return GetLastError();
    if (!(update = BeginUpdateResourceW(to, FALSE))) return GetLastError();
    state = update;
    EnumResourceNamesW(module, (WCHAR *)RT_GROUP_ICON, first_group, (LONG_PTR)&state);
    if (!EndUpdateResourceW(update, state == NULL)) return GetLastError();
    return state ? 0 : ERROR_RESOURCE_DATA_NOT_FOUND;
}

static BOOL there(const WCHAR *path)
{
    return GetFileAttributesW(path) != INVALID_FILE_ATTRIBUTES;
}

static BOOL open_restore(void)
{
    STARTUPINFOW startup = {.cb = sizeof(startup)};
    PROCESS_INFORMATION process;
    WCHAR line[1024];
    char *helper;
    int length;

    if (!there(L"Z:\\usr\\bin\\timeshift-gtk") || !there(L"Z:\\usr\\local\\libexec\\win4wine-restore") ||
        !(helper = unix_name(L"C:\\xp\\bin\\system-restore")))
        return FALSE;
    length = swprintf(line, ARRAYSIZE(line), L"/usr/bin/env -u WINEDEBUG \"");
    if (!MultiByteToWideChar(CP_UNIXCP, 0, helper, -1, line + length, ARRAYSIZE(line) - length - 1)) return FALSE;
    wcscat(line, L"\"");
    if (!CreateProcessW(L"Z:\\usr\\bin\\env", line, NULL, NULL, FALSE, 0, NULL, L"C:\\", &startup, &process)) return FALSE;
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    return TRUE;
}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE previous, WCHAR *arguments, int show)
{
    int count;
    WCHAR **words = CommandLineToArgvW(GetCommandLineW(), &count);

    (void)instance; (void)previous; (void)arguments; (void)show;
    if (words && count == 4 && !_wcsicmp(words[1], L"/icon")) return copy_icon(words[2], words[3]);
    if (open_restore()) return 0;
    MessageBoxW(NULL, L"System Restore is not installed on this computer.", L"System Restore", MB_OK | MB_ICONINFORMATION);
    return 1;
}
