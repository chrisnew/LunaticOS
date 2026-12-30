/* Enter the Linux web browsers and mail programs as the Start menu's
 * "Internet" and "E-mail" for session/linux-apps.c: subkeys of
 * HKLM\Software\Clients\StartMenuInternet and \Mail, which XP lists under
 * Customize Start Menu
 * (https://learn.microsoft.com/windows/win32/shell/start-menu-reg).
 * Reads UTF-8 lines from standard input, with tab-separated fields:
 *   client KIND KEY NAME ICON COMMAND   a program, KIND being "browser" or "mail"
 *   default KIND KEY FORCE              Linux's default ("" without one)
 * Programs of ours (their icon is in C:\xp\linux-apps\icons) that are not among
 * the lines go. A Linux program is the standard one only if it is Linux's
 * default. A Windows program (Outlook) that the user or its setup made the
 * standard stays it, unless FORCE is 1: the default was changed in Linux.
 * Prints "ok KIND KEY" with the standard one of each kind, or "fail ERROR WHAT",
 * and tells XP Explorer, which then shows it at once. 32-bit, as XP Explorer is:
 * HKLM\Software has a view of its own for it. Public Win32 APIs only. */
#ifndef UNICODE
#define UNICODE
#endif
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#define ICONS L"C:\\xp\\linux-apps\\icons\\"
#define OUTLOOK L"Microsoft Outlook"
/* Through which Windows programs send mail with a Linux one (xp-explorer/helpers/lunaticmapi.c). */
#define MAPI_PROVIDER L"C:\\xp\\bin\\lunaticmapi.dll"

enum { VERB, KIND, KEY, NAME, ICON, COMMAND, FIELDS };
#define FORCE NAME

static const struct { const WCHAR *kind, *path; } KINDS[] = {
    { L"browser", L"Software\\Clients\\StartMenuInternet" },
    { L"mail", L"Software\\Clients\\Mail" },
};

typedef struct { WCHAR *field[FIELDS]; } Line;
static Line *lines;
static int line_count, failures;

static void complain(LSTATUS error, const WCHAR *what)
{
    printf("fail %ld %ls\n", error, what);
    failures++;
}

/* The default value of KEY\SUBKEY, "" without one. */
static void value_of(HKEY key, const WCHAR *subkey, WCHAR *out, DWORD count)
{
    DWORD size = count * sizeof(WCHAR);
    if (RegGetValueW(key, subkey, NULL, RRF_RT_REG_SZ | RRF_RT_REG_EXPAND_SZ | RRF_NOEXPAND, NULL, out, &size)) *out = 0;
}

static void set(HKEY root, const WCHAR *key, const WCHAR *subkey, const WCHAR *name, DWORD type, const void *data,
                DWORD size)
{
    WCHAR path[512];
    LSTATUS error;
    _snwprintf(path, ARRAYSIZE(path), L"%ls%ls", key, subkey);
    path[ARRAYSIZE(path) - 1] = 0;
    if ((error = RegSetKeyValueW(root, path, name, type, data, size))) complain(error, path);
}

static void set_text(const WCHAR *key, const WCHAR *subkey, const WCHAR *name, const WCHAR *text)
{
    set(HKEY_LOCAL_MACHINE, key, subkey, name, REG_SZ, text, (wcslen(text) + 1) * sizeof(WCHAR));
}

static BOOL listed(const WCHAR *kind, const WCHAR *key)
{
    for (int i = 0; i < line_count; i++)
        if (!wcscmp(lines[i].field[VERB], L"client") && !wcscmp(lines[i].field[KIND], kind) &&
            !_wcsicmp(lines[i].field[KEY], key)) return TRUE;
    return FALSE;
}

static BOOL ours(HKEY root, const WCHAR *key)
{
    WCHAR path[300], icon[MAX_PATH];
    _snwprintf(path, ARRAYSIZE(path), L"%ls\\DefaultIcon", key);
    path[ARRAYSIZE(path) - 1] = 0;
    value_of(root, path, icon, ARRAYSIZE(icon));
    return !_wcsnicmp(icon, ICONS, wcslen(ICONS));
}

static BOOL has_program(HKEY root, const WCHAR *key)
{
    WCHAR path[300], command[1024];
    _snwprintf(path, ARRAYSIZE(path), L"%ls\\shell\\open\\command", key);
    path[ARRAYSIZE(path) - 1] = 0;
    value_of(root, path, command, ARRAYSIZE(command));
    return *command != 0;
}

/* Whether KEY is a program that can be the standard one: it has something to
 * open, or as Outlook Express only a DLL that sends. Wine's own (wine.inf) has
 * a DLL too, but no program behind it. */
static BOOL usable(HKEY root, const WCHAR *key)
{
    return *key && _wcsicmp(key, L"Native Mail Client") &&
           (has_program(root, key) ||
            !RegGetValueW(root, key, L"DLLPath", RRF_RT_ANY, NULL, NULL, NULL) ||
            !RegGetValueW(root, key, L"DLLPathEx", RRF_RT_ANY, NULL, NULL, NULL));
}

static void write_client(const WCHAR *path, WCHAR **field)
{
    WCHAR key[400];
    DWORD shown = 1;
    _snwprintf(key, ARRAYSIZE(key), L"%ls\\%ls", path, field[KEY]);
    key[ARRAYSIZE(key) - 1] = 0;
    set_text(key, L"", NULL, field[NAME]);
    set_text(key, L"", L"LocalizedString", field[NAME]);
    set_text(key, L"\\DefaultIcon", NULL, field[ICON]);
    set_text(key, L"\\shell\\open\\command", NULL, field[COMMAND]);
    if (!wcscmp(field[KIND], L"mail")) set_text(key, L"", L"DLLPath", MAPI_PROVIDER);
    /* Set Program Access and Computer Defaults: the icons are shown. */
    set(HKEY_LOCAL_MACHINE, key, L"\\InstallInfo", L"IconsVisible", REG_DWORD, &shown, sizeof(shown));
}

static void remove_old(HKEY root, const WCHAR *kind)
{
    WCHAR name[256];
    for (DWORD i = 0;;)
    {
        DWORD length = ARRAYSIZE(name);
        LSTATUS error = RegEnumKeyExW(root, i, name, &length, NULL, NULL, NULL, NULL);
        if (error == ERROR_MORE_DATA) { i++; continue; }
        if (error) break;
        if (ours(root, name) && !listed(kind, name) && !RegDeleteTreeW(root, name)) i = 0;
        else i++;
    }
}

static void set_standard(HKEY root, const WCHAR *path, const WCHAR *linux_default, BOOL force)
{
    WCHAR user[256], machine[256];

    value_of(HKEY_CURRENT_USER, path, user, ARRAYSIZE(user));
    value_of(root, NULL, machine, ARRAYSIZE(machine));
    /* The user's own choice wins over the machine's on XP. */
    if (*user && (force || !usable(root, user) || (ours(root, user) && *linux_default && _wcsicmp(user, linux_default))))
        RegDeleteTreeW(HKEY_CURRENT_USER, path);
    if (*linux_default)
    {
        if (force || !usable(root, machine) || ours(root, machine)) wcscpy(machine, linux_default);
    }
    else if (!usable(root, machine))
        wcscpy(machine, has_program(root, OUTLOOK) ? OUTLOOK : L"");
    if (*machine) set_text(path, L"", NULL, machine);
    else RegDeleteValueW(root, NULL);
}

static void update(const WCHAR *kind, const WCHAR *path)
{
    const WCHAR *linux_default = L"";
    WCHAR now[256];
    BOOL force = FALSE;
    DWORD_PTR result;
    LSTATUS error;
    HKEY root;

    if ((error = RegCreateKeyExW(HKEY_LOCAL_MACHINE, path, 0, NULL, 0, KEY_ALL_ACCESS, NULL, &root, NULL)))
    {
        complain(error, path);
        return;
    }
    for (int i = 0; i < line_count; i++)
    {
        WCHAR **field = lines[i].field;
        if (wcscmp(field[KIND], kind)) continue;
        if (!wcscmp(field[VERB], L"client")) write_client(path, field);
        else if (listed(kind, field[KEY]))
        {
            linux_default = field[KEY];
            force = !wcscmp(field[FORCE], L"1");
        }
    }
    remove_old(root, kind);
    set_standard(root, path, linux_default, force);
    value_of(HKEY_CURRENT_USER, path, now, ARRAYSIZE(now));
    if (!*now) value_of(root, NULL, now, ARRAYSIZE(now));
    RegCloseKey(root);
    SendMessageTimeoutW(HWND_BROADCAST, WM_SETTINGCHANGE, 0, (LPARAM)path, SMTO_ABORTIFHUNG, 1000, &result);
    printf("ok %ls %ls\n", kind, now);
}

int wmain(void)
{
    static char line[32768];

    while (fgets(line, sizeof(line), stdin))
    {
        WCHAR *wide, *cursor;
        int count, length;
        Line *grown;

        line[strcspn(line, "\r\n")] = 0;
        length = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, line, -1, NULL, 0);
        if (length <= 1) continue;
        if (!(grown = realloc(lines, (line_count + 1) * sizeof(*lines))) ||
            !(wide = malloc(length * sizeof(*wide)))) return 2;
        lines = grown;
        MultiByteToWideChar(CP_UTF8, 0, line, -1, wide, length);
        cursor = wide;
        for (count = 0; count < FIELDS; count++)
        {
            lines[line_count].field[count] = cursor;
            if (!(cursor = wcschr(cursor, '\t'))) break;
            *cursor++ = 0;
        }
        count++;
        /* A key is one name (255 characters at most), never a path. */
        if (count == (wcscmp(wide, L"client") ? FORCE + 1 : FIELDS) && wcslen(lines[line_count].field[KEY]) < 256 &&
            !wcschr(lines[line_count].field[KEY], '\\')) line_count++;
        else complain(ERROR_INVALID_DATA, wide);
    }
    for (size_t i = 0; i < ARRAYSIZE(KINDS); i++) update(KINDS[i].kind, KINDS[i].path);
    return failures ? 1 : 0;
}
