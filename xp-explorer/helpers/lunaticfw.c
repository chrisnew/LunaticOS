/* LunaticOS's Windows Firewall control panel (firewall.cpl), in XP's look.
 *
 * XP's own firewall.cpl speaks with XP's service SharedAccess and its driver,
 * which Wine does not have (plans/control-panel.md, "What was tried"). This
 * applet takes its place, on Linux's firewall, UFW. Its pages are XP's own dialog
 * templates, and its texts and icons XP's own, from xpsp2res.dll, where XP SP2 put
 * them; read when the applet runs: no Microsoft file is in this one.
 *
 * Pages: General (on, off, no exceptions), Exceptions (three services and the
 * ports that were added; ticked ones may come in) and Advanced (Restore Defaults;
 * what UFW has no counterpart for, or this applet no words, is greyed). There is
 * no Add Program: UFW knows ports, not programs. `control firewall.cpl,,1` opens
 * the second page.
 *
 * UFW's rules are the only record of what is open. The applet reads and changes
 * them through the Linux helper "firewall" (session/firewall.c): one request for
 * all changes of an OK, so that the administrator's password is asked for once.
 * A port whose tick is taken away has no rule any more: it is remembered in
 * HKCU\Software\win4wine\Firewall, "tcp 8080" with its name, to stay in the list.
 *
 * The DLL is also the firewall provider (Wine patch L0042): Wine's hnetcfg asks it
 * whether file and printer sharing may come in, for XP's Sharing tab.
 *
 * Built as firewall.cpl (bridge-wm/build.sh). Public Win32 APIs, and Wine's path
 * functions. */
#ifndef UNICODE
#define UNICODE
#endif
#define WIN32_LEAN_AND_MEAN
#include <winsock2.h> /* before windows.h, for iphlpapi.h's addresses */
#include <windows.h>
#include <windowsx.h>
#include <commctrl.h>
#include <cpl.h>
#include <prsht.h>
#include <iphlpapi.h>
#include <shellapi.h>
#include "linuxhelper.h"

/* xpsp2res.dll's dialogs. */
#define DLG_GENERAL 10601
#define DLG_EXCEPTIONS 10602
#define DLG_PORT 10605
#define DLG_ADVANCED 10606
/* General. */
#define IDC_TITLE 109
#define IDC_ON 103
#define IDC_OFF 106
#define IDC_BLOCK 104
#define IDC_DOMAIN 108
#define IDC_LINK 107
/* Exceptions. */
#define IDC_INTRO 101
#define IDC_LIST 102
#define IDC_ADD_PROGRAM 103
#define IDC_ADD_PORT 104
#define IDC_EDIT 105
#define IDC_DELETE 106
#define IDC_NOTIFY 109
/* Add a Port. */
#define IDC_PORT_NAME 109
#define IDC_PORT_NUMBER 105
#define IDC_TCP 106
#define IDC_UDP 107
#define IDC_PORT_LINK 113
#define IDC_SCOPE 114
/* Advanced. */
#define IDC_CONNECTIONS 101
#define IDC_CONNECTION_SETTINGS 102
#define IDC_LOG_SETTINGS 103
#define IDC_ICMP_SETTINGS 104
#define IDC_DEFAULTS 105
/* Its strings. */
#define STR_NAME 12122
#define STR_INFO 12123
#define STR_PROBLEM 12138
#define STR_COLUMN 12145
#define STR_INTRO_ON 12148
#define STR_INTRO_OFF 12149
#define STR_INTRO_BLOCK 12156
#define STR_EDIT_PORT 12150
#define STR_TITLE_ON 12151
#define STR_TITLE_OFF 12152
#define STR_RESET 12154
#define STR_RESET_CAPTION 12155
#define STR_REMOVE 12157
#define STR_REMOVE_CAPTION 12170
#define STR_BAD_PORT 12158
#define STR_BAD_PORT_CAPTION 12159
#define STR_PORT_EXISTS 12161
#define ICON_SHIELD 10601

#define HELPER_PATH L"C:\\xp\\bin\\firewall"
#define SETTINGS_KEY L"Software\\win4wine\\Firewall"
/* A little more than the helper's own limit: someone types a password. */
#define CHANGE_MS 300000
#define MAX_PORTS 200
#define NAME_CHARS 60

struct port
{
    WCHAR proto[4], ports[128], name[NAME_CHARS + 1];
    BOOL open;
};

enum { SHARING, GAMES, SSH, SERVICES };

struct state
{
    BOOL enabled, blocked;
    BOOL services[SERVICES];
    int count;
    struct port ports[MAX_PORTS];
};

/* As session/firewall-root.c calls them, and as the list shows them, in XP's order: by name. */
static const struct { const char *word; const WCHAR *name; } services[SERVICES] = {
    { "sharing", L"File and Printer Sharing" },
    { "games", L"LAN Games (DirectPlay)" },
    { "ssh", L"Remote Login (SSH)" },
};

static HINSTANCE self;
static HMODULE xp_res;
static struct state saved, now; /* UFW's, and what the pages show */
static HWND general, exceptions; /* the pages, once shown */
static BOOL filling;

static void xp_string(UINT id, const WCHAR *otherwise, WCHAR *buffer, int chars)
{
    if (!xp_res || !LoadStringW(xp_res, id, buffer, chars)) lstrcpynW(buffer, otherwise, chars);
}

static int message(HWND owner, const WCHAR *text, UINT caption, UINT flags)
{
    WCHAR title[128];

    xp_string(caption, L"Windows Firewall", title, ARRAYSIZE(title));
    return MessageBoxW(owner, text, title, flags);
}

static HICON shield(int size)
{
    HICON icon = xp_res ? LoadImageW(xp_res, MAKEINTRESOURCEW(ICON_SHIELD), IMAGE_ICON, size, size, 0) : NULL;

    return icon ? icon : LoadIconW(NULL, (const WCHAR *)IDI_SHIELD);
}

/* ---- The Linux side ----------------------------------------------------- */

struct call
{
    struct request *request;
    char *reply;
    size_t size;
    DWORD ms, error;
};

static DWORD WINAPI call_thread(void *data)
{
    struct call *call = data;

    call->error = run_helper_at(HELPER_PATH, call->request, call->reply, call->size, call->ms);
    return 0;
}

/* Run the helper and keep OWNER's windows painted, but closed to input, as someone
 * may be typing a password meanwhile. */
static DWORD run_waiting(HWND owner, struct request *request, char *reply, size_t size, DWORD ms)
{
    struct call call = { request, reply, size, ms, ERROR_NOT_ENOUGH_MEMORY };
    HWND top = owner ? GetAncestor(owner, GA_ROOT) : NULL;
    BOOL was_enabled = top && !EnableWindow(top, FALSE);
    HCURSOR cursor = SetCursor(LoadCursorW(NULL, (const WCHAR *)IDC_WAIT));
    HANDLE thread = CreateThread(NULL, 0, call_thread, &call, 0, NULL);
    MSG msg;

    if (!thread) call_thread(&call);
    while (thread && MsgWaitForMultipleObjects(1, &thread, FALSE, INFINITE, QS_ALLINPUT) == WAIT_OBJECT_0 + 1)
        while (PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE))
        {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    if (thread) CloseHandle(thread);
    SetCursor(cursor);
    if (was_enabled)
    {
        EnableWindow(top, TRUE);
        SetForegroundWindow(top);
    }
    return call.error;
}

static struct port *find_port(struct state *state, const WCHAR *proto, const WCHAR *ports)
{
    int i;

    for (i = 0; i < state->count; i++)
        if (!lstrcmpW(state->ports[i].proto, proto) && !lstrcmpW(state->ports[i].ports, ports)) return &state->ports[i];
    return NULL;
}

static struct port *add_port(struct state *state, const WCHAR *proto, const WCHAR *ports, const WCHAR *name, BOOL open)
{
    struct port *port;

    if (state->count == MAX_PORTS) return NULL;
    port = &state->ports[state->count++];
    lstrcpynW(port->proto, proto, ARRAYSIZE(port->proto));
    lstrcpynW(port->ports, ports, ARRAYSIZE(port->ports));
    lstrcpynW(port->name, name, ARRAYSIZE(port->name));
    port->open = open;
    return port;
}

/* "tcp 8080" in two; FALSE if TEXT is not that. */
static BOOL split_port(WCHAR *text, WCHAR **ports)
{
    if (!(*ports = wcschr(text, ' '))) return FALSE;
    *(*ports)++ = 0;
    return **ports != 0;
}

/* The ports whose tick was taken away. */
static void read_closed(struct state *state)
{
    WCHAR value[160], name[NAME_CHARS + 1], *ports;
    DWORD i, chars, size;
    HKEY key;

    if (RegOpenKeyExW(HKEY_CURRENT_USER, SETTINGS_KEY, 0, KEY_QUERY_VALUE, &key)) return;
    for (i = 0;; i++)
    {
        chars = ARRAYSIZE(value);
        size = sizeof(name) - sizeof(WCHAR);
        ZeroMemory(name, sizeof(name));
        if (RegEnumValueW(key, i, value, &chars, NULL, NULL, (BYTE *)name, &size)) break;
        if (split_port(value, &ports) && !find_port(state, value, ports)) add_port(state, value, ports, name, FALSE);
    }
    RegCloseKey(key);
}

static void save_closed(const struct state *state)
{
    WCHAR value[160];
    HKEY key;
    int i;

    RegDeleteKeyW(HKEY_CURRENT_USER, SETTINGS_KEY);
    for (i = 0; i < state->count; i++)
    {
        const struct port *port = &state->ports[i];

        if (port->open) continue;
        if (RegCreateKeyExW(HKEY_CURRENT_USER, SETTINGS_KEY, 0, NULL, 0, KEY_SET_VALUE, NULL, &key, NULL)) return;
        wsprintfW(value, L"%s %s", port->proto, port->ports);
        RegSetValueExW(key, value, 0, REG_SZ, (const BYTE *)port->name, (lstrlenW(port->name) + 1) * sizeof(WCHAR));
        RegCloseKey(key);
    }
}

/* UFW's state into STATE. */
static DWORD read_state(HWND owner, struct state *state)
{
    struct request request = { .length = 0 };
    static char reply[32768];
    char *line, *next, *value;
    BOOL server = FALSE;
    DWORD error;
    int i;

    add_line(&request, "op", L"status");
    if ((error = run_waiting(owner, &request, reply, sizeof(reply), HELPER_MS))) return error;
    ZeroMemory(state, sizeof(*state));
    for (line = reply; line && *line; line = next)
    {
        if ((next = strchr(line, '\n'))) *next++ = 0;
        if (!(value = strchr(line, '='))) continue;
        *value++ = 0;
        if (!strcmp(line, "enabled")) state->enabled = *value == '1';
        else if (!strcmp(line, "blocked")) state->blocked = *value == '1';
        else if (!strcmp(line, "sshd")) server = *value == '1';
        else if (!strcmp(line, "port"))
        {
            /* PROTO PORTS NAME */
            WCHAR text[512], *ports, *name;

            if (!MultiByteToWideChar(CP_UTF8, 0, value, -1, text, ARRAYSIZE(text)) || !split_port(text, &ports)) continue;
            if ((name = wcschr(ports, ' '))) *name++ = 0;
            add_port(state, text, ports, name ? name : L"", TRUE);
        }
        else for (i = 0; i < SERVICES; i++)
            if (!strcmp(line, services[i].word)) state->services[i] = *value == '1';
    }
    /* The helper lets an ssh server that runs in when the firewall is switched on. */
    if (!state->enabled && server) state->services[SSH] = TRUE;
    read_closed(state);
    return 0;
}

struct words
{
    struct request request;
    int count;
};

static void add_word(struct words *words, const WCHAR *format, ...)
{
    WCHAR text[400];
    char key[16];
    va_list arguments;

    va_start(arguments, format);
    wvsprintfW(text, format, arguments);
    va_end(arguments);
    snprintf(key, sizeof(key), "word%d", ++words->count);
    add_line(&words->request, key, text);
}

/* What leads from OLD to WANTED, in the words of session/firewall-root.c. */
static void changes(struct words *words, struct state *old, struct state *wanted)
{
    int i;

    if (old->enabled && !wanted->enabled) add_word(words, L"off");
    for (i = 0; i < SERVICES; i++)
        if (old->services[i] != wanted->services[i])
            add_word(words, wanted->services[i] ? L"allow:%S" : L"refuse:%S", services[i].word);
    for (i = 0; i < old->count; i++)
    {
        const struct port *port = &old->ports[i], *after = find_port(wanted, port->proto, port->ports);

        if (port->open && !(after && after->open)) add_word(words, L"close:%s:%s", port->proto, port->ports);
    }
    for (i = 0; i < wanted->count; i++)
    {
        const struct port *port = &wanted->ports[i], *before = find_port(old, port->proto, port->ports);

        if (port->open && !(before && before->open && !lstrcmpW(before->name, port->name)))
            add_word(words, L"open:%s:%s:%s", port->proto, port->ports, port->name);
    }
    if (old->blocked != wanted->blocked) add_word(words, wanted->blocked ? L"block" : L"unblock");
    if (!old->enabled && wanted->enabled) add_word(words, L"on");
}

static DWORD send_words(HWND owner, struct words *words)
{
    WCHAR count[16];

    if (!words->count) return 0;
    wsprintfW(count, L"%d", words->count);
    add_line(&words->request, "op", L"apply");
    add_line(&words->request, "words", count);
    return run_waiting(owner, &words->request, NULL, 0, CHANGE_MS);
}

/* Why it did not work; nothing when the password was not given, as that was seen. */
static void show_error(HWND owner, DWORD error)
{
    WCHAR text[512], reason[256] = L"";

    if (error == ERROR_CANCELLED) return;
    if (error == ERROR_FILE_NOT_FOUND)
    {
        message(owner, L"Windows Firewall needs the Linux firewall UFW, which is not installed.\n"
                L"Install the package \"ufw\", and then try again.", STR_NAME, MB_OK | MB_ICONERROR);
        return;
    }
    if (error == ERROR_ACCESS_DENIED)
        xp_string(12133, L"You must be a computer administrator to change these settings", text, ARRAYSIZE(text));
    else
    {
        xp_string(STR_PROBLEM, L"Due to an unidentified problem, Windows cannot display Windows Firewall settings.",
                  text, ARRAYSIZE(text));
        FormatMessageW(FORMAT_MESSAGE_FROM_SYSTEM, NULL, error, 0, reason, ARRAYSIZE(reason), NULL);
        lstrcatW(text, L"\n\n");
        lstrcatW(text, reason);
    }
    message(owner, text, STR_NAME, MB_OK | MB_ICONERROR);
}

/* The pages' changes to UFW, once for all of them. */
static BOOL apply(HWND page)
{
    struct words words = { .count = 0 };
    DWORD error;

    changes(&words, &saved, &now);
    if ((error = send_words(page, &words)))
    {
        show_error(page, error);
        return FALSE;
    }
    save_closed(&now);
    saved = now;
    return TRUE;
}

static BOOL notified(HWND page, LPARAM lparam, const WCHAR *topic)
{
    const NMHDR *header = (const NMHDR *)lparam;

    if (header->code == PSN_APPLY)
    {
        SetWindowLongPtrW(page, DWLP_MSGRESULT, apply(page) ? PSNRET_NOERROR : PSNRET_INVALID_NOCHANGEPAGE);
        return TRUE;
    }
    /* XP's links open its help: ours is on this page. */
    if ((header->code == NM_CLICK || header->code == NM_RETURN) && header->idFrom == IDC_LINK && topic)
    {
        ShellExecuteW(page, NULL, L"C:\\windows\\system32\\helpctr.exe", topic, NULL, SW_SHOWNORMAL);
        return TRUE;
    }
    return FALSE;
}

/* ---- General ------------------------------------------------------------ */

static void intro(void)
{
    WCHAR text[512];

    if (!exceptions) return;
    if (!now.enabled) xp_string(STR_INTRO_OFF, L"Windows Firewall is turned off.", text, ARRAYSIZE(text));
    else if (now.blocked) xp_string(STR_INTRO_BLOCK, L"Windows Firewall is blocking incoming network connections.",
                                    text, ARRAYSIZE(text));
    else xp_string(STR_INTRO_ON, L"Windows Firewall is blocking incoming network connections, except for the programs "
                   L"and services selected below.", text, ARRAYSIZE(text));
    SetDlgItemTextW(exceptions, IDC_INTRO, text);
}

static void show_general(void)
{
    WCHAR text[256];

    intro();
    if (!general) return;
    CheckRadioButton(general, IDC_ON, IDC_OFF, now.enabled ? IDC_ON : IDC_OFF);
    CheckDlgButton(general, IDC_BLOCK, now.blocked ? BST_CHECKED : BST_UNCHECKED);
    EnableWindow(GetDlgItem(general, IDC_BLOCK), now.enabled);
    if (now.enabled) xp_string(STR_TITLE_ON, L"Windows Firewall is helping to protect your PC", text, ARRAYSIZE(text));
    else xp_string(STR_TITLE_OFF, L"Your PC is not protected: turn on Windows Firewall", text, ARRAYSIZE(text));
    SetDlgItemTextW(general, IDC_TITLE, text);
}

static INT_PTR CALLBACK general_page(HWND page, UINT message, WPARAM wparam, LPARAM lparam)
{
    static HFONT bold;
    LOGFONTW font;

    switch (message)
    {
    case WM_INITDIALOG:
        general = page;
        GetObjectW((HFONT)SendMessageW(page, WM_GETFONT, 0, 0), sizeof(font), &font);
        font.lfWeight = FW_BOLD;
        lstrcpyW(font.lfFaceName, L"Tahoma"); /* has a bold cut of its own */
        bold = CreateFontIndirectW(&font);
        SendDlgItemMessageW(page, IDC_TITLE, WM_SETFONT, (WPARAM)bold, 0);
        /* A computer in a domain has two sets of settings: there is one here. */
        ShowWindow(GetDlgItem(page, IDC_DOMAIN), SW_HIDE);
        show_general();
        return TRUE;
    case WM_DESTROY:
        general = NULL;
        DeleteObject(bold);
        break;
    case WM_COMMAND:
        if (HIWORD(wparam) != BN_CLICKED) break;
        switch (LOWORD(wparam))
        {
        case IDC_ON:
        case IDC_OFF:
            now.enabled = LOWORD(wparam) == IDC_ON;
            break;
        case IDC_BLOCK:
            now.blocked = IsDlgButtonChecked(page, IDC_BLOCK) == BST_CHECKED;
            break;
        default:
            return FALSE;
        }
        show_general();
        PropSheet_Changed(GetParent(page), page);
        return TRUE;
    case WM_NOTIFY:
        return notified(page, lparam, L"windows_firewall");
    }
    return FALSE;
}

/* ---- Exceptions --------------------------------------------------------- */

/* What the list shows for PORT: its name, or the ports. */
static void port_text(const struct port *port, WCHAR *text, int chars)
{
    WCHAR upper[4];

    lstrcpynW(text, port->name, chars);
    if (*text) return;
    lstrcpynW(upper, lstrcmpW(port->proto, L"any") ? port->proto : L"", ARRAYSIZE(upper));
    CharUpperW(upper);
    _snwprintf(text, chars, *upper ? L"%ls %ls" : L"%ls%ls", upper, port->ports);
    text[chars - 1] = 0;
}

/* The lParam of an item: a service's index, or SERVICES and more for a port's. */
static void fill_exceptions(int select)
{
    HWND list = GetDlgItem(exceptions, IDC_LIST);
    WCHAR text[200];
    LVITEMW item;
    int i, index;

    if (!exceptions) return;
    filling = TRUE;
    ListView_DeleteAllItems(list);
    for (i = 0; i < SERVICES + now.count; i++)
    {
        const struct port *port = i < SERVICES ? NULL : &now.ports[i - SERVICES];

        if (port) port_text(port, text, ARRAYSIZE(text));
        else lstrcpynW(text, services[i].name, ARRAYSIZE(text));
        ZeroMemory(&item, sizeof(item));
        item.mask = LVIF_TEXT | LVIF_PARAM;
        item.iItem = i;
        item.pszText = text;
        item.lParam = i;
        index = SendMessageW(list, LVM_INSERTITEMW, 0, (LPARAM)&item);
        ListView_SetCheckState(list, index, port ? port->open : now.services[i]);
        if (i == select)
        {
            ListView_SetItemState(list, index, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
            ListView_EnsureVisible(list, index, FALSE);
        }
    }
    filling = FALSE;
}

/* The port of the selected item, or NULL. */
static struct port *selected_port(HWND page)
{
    HWND list = GetDlgItem(page, IDC_LIST);
    LVITEMW item = { .mask = LVIF_PARAM };

    if ((item.iItem = ListView_GetNextItem(list, -1, LVNI_SELECTED)) < 0 ||
        !SendMessageW(list, LVM_GETITEMW, 0, (LPARAM)&item) || item.lParam < SERVICES) return NULL;
    return &now.ports[item.lParam - SERVICES];
}

static void exception_buttons(HWND page)
{
    struct port *port = selected_port(page);
    HWND focus = GetFocus();

    /* Edit has one number: not for ufw's ranges and lists. */
    EnableWindow(GetDlgItem(page, IDC_EDIT), port && !port->ports[wcsspn(port->ports, L"0123456789")] &&
                                             lstrcmpW(port->proto, L"any"));
    EnableWindow(GetDlgItem(page, IDC_DELETE), port != NULL);
    if (focus && !IsWindowEnabled(focus)) SetFocus(GetDlgItem(page, IDC_LIST));
}

/* XP's texts have FormatMessage's places, %1 %2!d! (%3). */
static void format(UINT id, const WCHAR *otherwise, WCHAR *text, int chars, const struct port *port,
                   const struct port *other)
{
    WCHAR form[256], first[4], second[4] = L"";
    DWORD_PTR arguments[5];

    xp_string(id, otherwise, form, ARRAYSIZE(form));
    lstrcpyW(first, port->proto);
    CharUpperW(first);
    if (other) lstrcpyW(second, other->proto);
    CharUpperW(second);
    arguments[0] = (DWORD_PTR)port->name;
    arguments[1] = _wtoi(port->ports);
    arguments[2] = (DWORD_PTR)first;
    arguments[3] = (DWORD_PTR)(other ? other->name : L"");
    arguments[4] = (DWORD_PTR)second;
    if (!FormatMessageW(FORMAT_MESSAGE_FROM_STRING | FORMAT_MESSAGE_ARGUMENT_ARRAY, form, 0, 0, text, chars,
                        (va_list *)arguments)) *text = 0;
}

/* Add a Port, and Edit a Port for the port LPARAM. */
static INT_PTR CALLBACK port_dialog(HWND dialog, UINT msg, WPARAM wparam, LPARAM lparam)
{
    struct port *edited = (struct port *)GetWindowLongPtrW(dialog, DWLP_USER), *other, wanted;
    WCHAR text[512], *c;
    BOOL valid;
    UINT number;

    switch (msg)
    {
    case WM_INITDIALOG:
        SetWindowLongPtrW(dialog, DWLP_USER, lparam);
        edited = (struct port *)lparam;
        SendDlgItemMessageW(dialog, IDC_PORT_NAME, EM_LIMITTEXT, NAME_CHARS, 0);
        SendDlgItemMessageW(dialog, IDC_PORT_NUMBER, EM_LIMITTEXT, 5, 0);
        SetWindowLongW(GetDlgItem(dialog, IDC_PORT_NUMBER), GWL_STYLE,
                       GetWindowLongW(GetDlgItem(dialog, IDC_PORT_NUMBER), GWL_STYLE) | ES_NUMBER);
        /* A port here is open to every address, and XP's help is not here. */
        EnableWindow(GetDlgItem(dialog, IDC_SCOPE), FALSE);
        ShowWindow(GetDlgItem(dialog, IDC_PORT_LINK), SW_HIDE);
        CheckRadioButton(dialog, IDC_TCP, IDC_UDP, edited && !lstrcmpW(edited->proto, L"udp") ? IDC_UDP : IDC_TCP);
        if (edited)
        {
            xp_string(STR_EDIT_PORT, L"Edit a Port", text, ARRAYSIZE(text));
            SetWindowTextW(dialog, text);
            SetDlgItemTextW(dialog, IDC_PORT_NAME, edited->name);
            SetDlgItemTextW(dialog, IDC_PORT_NUMBER, edited->ports);
        }
        /* fall through */
    case WM_COMMAND:
        if (msg == WM_COMMAND && LOWORD(wparam) == IDCANCEL)
        {
            EndDialog(dialog, 0);
            return TRUE;
        }
        if (msg == WM_COMMAND && LOWORD(wparam) == IDOK)
        {
            number = GetDlgItemInt(dialog, IDC_PORT_NUMBER, &valid, FALSE);
            if (!valid || !number || number > 65535)
            {
                xp_string(STR_BAD_PORT, L"The value entered for the port number is not valid. Enter a value between 1 "
                          L"and 65535.", text, ARRAYSIZE(text));
                message(dialog, text, STR_BAD_PORT_CAPTION, MB_OK | MB_ICONWARNING);
                SendDlgItemMessageW(dialog, IDC_PORT_NUMBER, EM_SETSEL, 0, -1);
                SetFocus(GetDlgItem(dialog, IDC_PORT_NUMBER));
                return TRUE;
            }
            ZeroMemory(&wanted, sizeof(wanted));
            wsprintfW(wanted.ports, L"%u", number);
            lstrcpyW(wanted.proto, IsDlgButtonChecked(dialog, IDC_UDP) ? L"udp" : L"tcp");
            GetDlgItemTextW(dialog, IDC_PORT_NAME, wanted.name, ARRAYSIZE(wanted.name));
            /* ufw's comments take every character but this one. */
            for (c = wanted.name; *c; c++)
                if (*c == '\'') *c = 0x2019;
            wanted.open = edited ? edited->open : TRUE;
            other = find_port(&now, wanted.proto, wanted.ports);
            if (other && other != edited)
            {
                format(STR_PORT_EXISTS, L"An entry for the same port already exists.", text, ARRAYSIZE(text), &wanted,
                       other);
                message(dialog, text, STR_NAME, MB_OK | MB_ICONWARNING);
                return TRUE;
            }
            if (edited) *edited = wanted;
            else add_port(&now, wanted.proto, wanted.ports, wanted.name, TRUE);
            EndDialog(dialog, 1);
            return TRUE;
        }
        /* As on XP, OK needs a name and a number. */
        EnableWindow(GetDlgItem(dialog, IDOK), GetWindowTextLengthW(GetDlgItem(dialog, IDC_PORT_NAME)) &&
                                               GetWindowTextLengthW(GetDlgItem(dialog, IDC_PORT_NUMBER)));
        return msg == WM_INITDIALOG;
    }
    return FALSE;
}

static void delete_port(HWND page, struct port *port)
{
    WCHAR text[512];
    int index = port - now.ports;

    format(STR_REMOVE, L"Are you sure you want to remove '%1' from the list of exceptions?", text, ARRAYSIZE(text),
           port, NULL);
    if (message(page, text, STR_REMOVE_CAPTION, MB_YESNO | MB_ICONQUESTION) != IDYES) return;
    memmove(port, port + 1, (--now.count - index) * sizeof(*port));
    fill_exceptions(SERVICES + min(index, now.count - 1));
    exception_buttons(page);
    PropSheet_Changed(GetParent(page), page);
}

static INT_PTR CALLBACK exceptions_page(HWND page, UINT message, WPARAM wparam, LPARAM lparam)
{
    HWND list = GetDlgItem(page, IDC_LIST);
    LVCOLUMNW column;
    WCHAR text[64];
    RECT rect;

    switch (message)
    {
    case WM_INITDIALOG:
        exceptions = page;
        ListView_SetExtendedListViewStyle(list, LVS_EX_CHECKBOXES | LVS_EX_FULLROWSELECT);
        xp_string(STR_COLUMN, L"Name", text, ARRAYSIZE(text));
        GetClientRect(list, &rect);
        ZeroMemory(&column, sizeof(column));
        column.mask = LVCF_TEXT | LVCF_WIDTH;
        column.pszText = text;
        column.cx = rect.right - GetSystemMetrics(SM_CXVSCROLL);
        SendMessageW(list, LVM_INSERTCOLUMNW, 0, (LPARAM)&column);
        EnableWindow(GetDlgItem(page, IDC_ADD_PROGRAM), FALSE); /* UFW knows ports, not programs */
        EnableWindow(GetDlgItem(page, IDC_NOTIFY), FALSE);      /* and tells nobody what it refuses */
        fill_exceptions(0);
        intro();
        exception_buttons(page);
        return TRUE;
    case WM_DESTROY:
        exceptions = NULL;
        break;
    case WM_COMMAND:
        if (HIWORD(wparam) != BN_CLICKED) break;
        if (LOWORD(wparam) == IDC_DELETE)
        {
            if (selected_port(page)) delete_port(page, selected_port(page));
            return TRUE;
        }
        if (LOWORD(wparam) == IDC_ADD_PORT || LOWORD(wparam) == IDC_EDIT)
        {
            struct port *port = LOWORD(wparam) == IDC_EDIT ? selected_port(page) : NULL;

            if (DialogBoxParamW(xp_res, MAKEINTRESOURCEW(DLG_PORT), page, port_dialog, (LPARAM)port) == 1)
            {
                fill_exceptions(SERVICES + (port ? port - now.ports : now.count - 1));
                exception_buttons(page);
                PropSheet_Changed(GetParent(page), page);
            }
            return TRUE;
        }
        break;
    case WM_NOTIFY:
        if (((NMHDR *)lparam)->idFrom == IDC_LIST)
        {
            const NMLISTVIEW *change = (const NMLISTVIEW *)lparam;

            if (change->hdr.code == LVN_ITEMCHANGED && change->uChanged & LVIF_STATE && !filling)
            {
                if ((change->uNewState ^ change->uOldState) & LVIS_STATEIMAGEMASK && change->uOldState & LVIS_STATEIMAGEMASK)
                {
                    BOOL open = ListView_GetCheckState(list, change->iItem);

                    if (change->lParam < SERVICES) now.services[change->lParam] = open;
                    else now.ports[change->lParam - SERVICES].open = open;
                    PropSheet_Changed(GetParent(page), page);
                }
                exception_buttons(page);
            }
            else if (change->hdr.code == NM_DBLCLK && IsWindowEnabled(GetDlgItem(page, IDC_EDIT)))
                PostMessageW(page, WM_COMMAND, IDC_EDIT, 0);
            return FALSE;
        }
        return notified(page, lparam, L"windows_firewall");
    }
    return FALSE;
}

/* ---- Advanced ----------------------------------------------------------- */

/* The computer's network connections, all of which UFW covers. */
static void fill_connections(HWND list)
{
    ULONG size = 32768;
    IP_ADAPTER_ADDRESSES *adapters = HeapAlloc(GetProcessHeap(), 0, size), *adapter;
    LVCOLUMNW column = { .mask = LVCF_WIDTH };
    LVITEMW item = { .mask = LVIF_TEXT };
    RECT rect;

    ListView_SetExtendedListViewStyle(list, LVS_EX_CHECKBOXES);
    GetClientRect(list, &rect);
    column.cx = rect.right - GetSystemMetrics(SM_CXVSCROLL);
    SendMessageW(list, LVM_INSERTCOLUMNW, 0, (LPARAM)&column);
    if (adapters && !GetAdaptersAddresses(AF_UNSPEC, GAA_FLAG_SKIP_UNICAST | GAA_FLAG_SKIP_ANYCAST |
                                          GAA_FLAG_SKIP_MULTICAST | GAA_FLAG_SKIP_DNS_SERVER, NULL, adapters, &size))
        for (adapter = adapters; adapter; adapter = adapter->Next)
        {
            if (adapter->IfType == IF_TYPE_SOFTWARE_LOOPBACK) continue;
            item.pszText = adapter->FriendlyName;
            ListView_SetCheckState(list, SendMessageW(list, LVM_INSERTITEMW, 0, (LPARAM)&item), TRUE);
        }
    HeapFree(GetProcessHeap(), 0, adapters);
}

static void restore_defaults(HWND page)
{
    struct words words = { .count = 0 };
    WCHAR text[512];
    DWORD error;

    xp_string(STR_RESET, L"Restoring the default settings will delete all settings of Windows Firewall that you have "
              L"made since Windows was installed. This may cause some programs to stop working.\n\nDo you want to "
              L"continue?", text, ARRAYSIZE(text));
    if (message(page, text, STR_RESET_CAPTION, MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) != IDYES) return;
    add_word(&words, L"reset");
    if ((error = send_words(page, &words)))
    {
        show_error(page, error);
        return;
    }
    RegDeleteKeyW(HKEY_CURRENT_USER, SETTINGS_KEY);
    if ((error = read_state(page, &saved))) show_error(page, error);
    now = saved;
    show_general();
    fill_exceptions(0);
    if (exceptions) exception_buttons(exceptions);
    if (general) PropSheet_UnChanged(GetParent(page), general);
    if (exceptions) PropSheet_UnChanged(GetParent(page), exceptions);
}

static INT_PTR CALLBACK advanced_page(HWND page, UINT message, WPARAM wparam, LPARAM lparam)
{
    switch (message)
    {
    case WM_INITDIALOG:
        fill_connections(GetDlgItem(page, IDC_CONNECTIONS));
        EnableWindow(GetDlgItem(page, IDC_CONNECTIONS), FALSE);
        EnableWindow(GetDlgItem(page, IDC_CONNECTION_SETTINGS), FALSE);
        EnableWindow(GetDlgItem(page, IDC_LOG_SETTINGS), FALSE);
        EnableWindow(GetDlgItem(page, IDC_ICMP_SETTINGS), FALSE);
        return TRUE;
    case WM_COMMAND:
        if (LOWORD(wparam) != IDC_DEFAULTS) break;
        restore_defaults(page);
        return TRUE;
    case WM_NOTIFY:
        return notified(page, lparam, NULL);
    }
    return FALSE;
}

/* ---- The applet --------------------------------------------------------- */

static void load_xp_files(void)
{
    if (!xp_res) xp_res = LoadLibraryExW(L"xpsp2res.dll", NULL, LOAD_LIBRARY_AS_DATAFILE);
}

static void show_sheet(HWND owner, UINT start)
{
    static const struct { UINT template; DLGPROC procedure; } parts[] = {
        { DLG_GENERAL, general_page }, { DLG_EXCEPTIONS, exceptions_page }, { DLG_ADVANCED, advanced_page } };
    INITCOMMONCONTROLSEX controls = { sizeof(controls), ICC_WIN95_CLASSES | ICC_LINK_CLASS };
    HPROPSHEETPAGE pages[ARRAYSIZE(parts)];
    PROPSHEETHEADERW header;
    PROPSHEETPAGEW page;
    WCHAR caption[64];
    HWND open;
    DWORD error;
    UINT i;

    load_xp_files();
    xp_string(STR_NAME, L"Windows Firewall", caption, ARRAYSIZE(caption));
    /* One window: two would undo each other's changes. */
    if ((open = FindWindowW((const WCHAR *)WC_DIALOG, caption)) && IsWindowVisible(open))
    {
        SetForegroundWindow(open);
        return;
    }
    InitCommonControlsEx(&controls);
    if (!xp_res)
    {
        MessageBoxW(owner, L"Windows Firewall needs xpsp2res.dll from the Windows XP CD.", caption, MB_OK | MB_ICONERROR);
        return;
    }
    if ((error = read_state(owner, &saved)))
    {
        show_error(owner, error);
        return;
    }
    now = saved;
    for (i = 0; i < ARRAYSIZE(parts); i++)
    {
        ZeroMemory(&page, sizeof(page));
        page.dwSize = sizeof(page);
        page.hInstance = xp_res;
        page.pszTemplate = MAKEINTRESOURCEW(parts[i].template);
        page.pfnDlgProc = parts[i].procedure;
        pages[i] = CreatePropertySheetPageW(&page);
    }
    ZeroMemory(&header, sizeof(header));
    header.dwSize = sizeof(header);
    header.dwFlags = PSH_NOCONTEXTHELP | PSH_NOAPPLYNOW | PSH_USEHICON;
    header.hwndParent = owner;
    header.hInstance = self;
    header.hIcon = shield(16);
    header.pszCaption = caption;
    header.nPages = ARRAYSIZE(pages);
    header.nStartPage = start < ARRAYSIZE(pages) ? start : 0;
    header.phpage = pages;
    PropertySheetW(&header);
}

LONG CALLBACK CPlApplet(HWND window, UINT message, LPARAM first, LPARAM second)
{
    /* control.exe's window is hidden: then the sheet goes without an owner, and has a taskbar button. */
    HWND owner = window && IsWindowVisible(window) ? window : NULL;

    (void)first;
    switch (message)
    {
    case CPL_INIT:
        return TRUE;
    case CPL_GETCOUNT:
        return 1;
    case CPL_INQUIRE:
    {
        CPLINFO *info = (CPLINFO *)second;

        /* The resources are not in this file: CPL_NEWINQUIRE has them. */
        info->idIcon = info->idName = info->idInfo = CPL_DYNAMIC_RES;
        info->lData = 0;
        return 0;
    }
    case CPL_NEWINQUIRE:
    {
        NEWCPLINFOW *info = (NEWCPLINFOW *)second;

        load_xp_files();
        ZeroMemory(info, sizeof(*info));
        info->dwSize = sizeof(*info);
        xp_string(STR_NAME, L"Windows Firewall", info->szName, ARRAYSIZE(info->szName));
        xp_string(STR_INFO, L"Configure the Windows Firewall", info->szInfo, ARRAYSIZE(info->szInfo));
        info->hIcon = shield(32);
        return 0;
    }
    case CPL_DBLCLK:
        show_sheet(owner, 0);
        return 0;
    case CPL_STARTWPARMSW:
    {
        const WCHAR *page = (const WCHAR *)second;

        show_sheet(owner, page && *page >= '0' && *page <= '9' ? *page - '0' : 0);
        return TRUE;
    }
    }
    return 0;
}

/* ---- The firewall provider ---------------------------------------------- */

static const char *service_word(DWORD type)
{
    return type == 0 /* NET_FW_SERVICE_FILE_AND_PRINT */ ? "sharing" : NULL;
}

/* Whether others can reach the service TYPE (NET_FW_SERVICE_TYPE) through the firewall. */
DWORD WINAPI FirewallProviderGetService(DWORD type, BOOL *enabled)
{
    struct request request = { .length = 0 };
    WCHAR service[16];
    char reply[64];
    DWORD error;

    if (!service_word(type)) return ERROR_NOT_SUPPORTED;
    wsprintfW(service, L"%S", service_word(type));
    add_line(&request, "op", L"lets");
    add_line(&request, "service", service);
    if ((error = run_helper_at(HELPER_PATH, &request, reply, sizeof(reply), HELPER_MS))) return error;
    *enabled = *reply == '1';
    return 0;
}

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, void *reserved)
{
    (void)reserved;
    if (reason == DLL_PROCESS_ATTACH)
    {
        self = instance;
        DisableThreadLibraryCalls(instance);
    }
    return TRUE;
}
