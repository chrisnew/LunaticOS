/* LunaticOS's Bluetooth Devices control panel (bthprops.cpl), in XP's look.
 *
 * XP's own bthprops.cpl cannot run here: it and XP's Bluetooth Support Service
 * speak XP's private interface to its kernel driver, which Wine's winebth.sys
 * does not offer (plans/bluetooth.md, task 3 and D3). This applet takes its
 * place, on Wine's Bluetooth API (bluetoothapis.dll, on BlueZ). Its pages are
 * XP's own dialog templates, and its texts XP's own strings, from xpsp2res.dll,
 * where XP SP2 put them; its device pictures are irprops.cpl's. Both are read
 * when the applet runs: no Microsoft file is in this one.
 *
 * Built as bthprops.cpl (bridge-wm/build.sh), it also forwards the Bluetooth API
 * that Wine's 32-bit bthprops.cpl gives XP programs (lunaticbt.def).
 *
 * Pages: Devices (the paired devices, grouped as XP groups them; Remove) and
 * Options (discovery, connections). Add and Properties are tasks 6 and 7 of the
 * plan. Public Win32 APIs only. */
#ifndef UNICODE
#define UNICODE
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <windowsx.h>
#include <commctrl.h>
#include <cpl.h>
#include <prsht.h>
#include <bluetoothapis.h>

/* xpsp2res.dll: dialogs, strings, the Bluetooth logo. */
#define DLG_DEVICES 107
#define DLG_OPTIONS 135
#define IDC_LIST 1031
#define IDC_ADD 1027
#define IDC_REMOVE 1028
#define IDC_PROPERTIES 1029
#define IDC_DISCOVERY 1075
#define IDC_CONNECT 1076
#define IDC_ALERT 1077
#define IDC_TRAY 1100
#define IDC_RADIO_OFF 1110
#define IDC_DEFAULTS 1096
#define IDC_LINK 1068
#define STR_NAME 1015
#define STR_INFO 1016
#define STR_CONNECTED 1017
#define STR_GROUP_FIRST 1027 /* computers, PDAs, phones, audio, peripherals, imaging, others */
#define STR_PASSKEY 2113
#define STR_NO_PASSKEY 2114
#define STR_NO_RADIO 2111
#define STR_REMOVE_QUESTION 3051
#define STR_REMOVE_FAILED 2110
#define STR_SAVE_FAILED 2124
#define STR_SAVE_DISCOVERY 2125
#define STR_SAVE_CONNECTIONS 2126
#define ICON_LOGO 200
/* irprops.cpl's pictures. */
#define ICON_RADIO 151
#define ICON_PHONE 159
#define ICON_COMPUTER 160
#define ICON_INPUT 162
#define ICON_PDA 166
#define ICON_PRINTER 167
#define ICON_SCANNER 168
#define ICON_CAMERA 158

enum group { COMPUTERS, PDAS, PHONES, AUDIO, PERIPHERALS, IMAGING, OTHERS, GROUPS };

/* Where the applet keeps what Wine's API has no place for (the alert and the
 * notification-area icon, task 8). */
static const WCHAR settings_key[] = L"Software\\win4wine\\Bluetooth";

static HINSTANCE self;
static HMODULE xp_res, xp_icons;

struct entry
{
    BOOL heading;
    enum group group;
    WCHAR text[BLUETOOTH_MAX_NAME_SIZE];
    WCHAR line[64];
    HICON icon;
    BLUETOOTH_DEVICE_INFO info;
};

struct devices
{
    HWND list;
    struct entry *entries;
    int count;
    int heading_height, tile_height;
    HFONT bold;
};

static HANDLE radio;

static void xp_string(UINT id, const WCHAR *otherwise, WCHAR *buffer, int chars)
{
    if (!xp_res || !LoadStringW(xp_res, id, buffer, chars)) lstrcpynW(buffer, otherwise, chars);
}

static void load_xp_files(void)
{
    if (!xp_res) xp_res = LoadLibraryExW(L"xpsp2res.dll", NULL, LOAD_LIBRARY_AS_DATAFILE);
    if (!xp_icons) xp_icons = LoadLibraryExW(L"irprops.cpl", NULL, LOAD_LIBRARY_AS_DATAFILE);
}

static HICON xp_icon(HMODULE module, UINT id, int size)
{
    return module ? LoadImageW(module, MAKEINTRESOURCEW(id), IMAGE_ICON, size, size, LR_DEFAULTCOLOR) : NULL;
}

static HICON logo(int size)
{
    HICON icon = xp_icon(xp_icons, ICON_RADIO, size);

    if (!icon) icon = xp_icon(xp_res, ICON_LOGO, size);
    if (!icon) icon = LoadIconW(NULL, (const WCHAR *)IDI_APPLICATION);
    return icon;
}

static BOOL open_radio(void)
{
    BLUETOOTH_FIND_RADIO_PARAMS params = { sizeof(params) };
    HBLUETOOTH_RADIO_FIND find;

    if (radio) return TRUE;
    if (!(find = BluetoothFindFirstRadio(&params, &radio))) return FALSE;
    BluetoothFindRadioClose(find);
    return TRUE;
}

/* The group and picture of a device, from its Class of Device (Bluetooth
 * Assigned Numbers, "Baseband"): major class in bits 8-12, minor in 2-7. */
static enum group group_of(ULONG cod, UINT *icon)
{
    UINT major = (cod >> 8) & 0x1f, minor = (cod >> 2) & 0x3f;

    switch (major)
    {
    case 1:
        *icon = minor == 4 || minor == 5 ? ICON_PDA : ICON_COMPUTER;
        return minor == 4 || minor == 5 ? PDAS : COMPUTERS;
    case 2:
        *icon = ICON_PHONE;
        return PHONES;
    case 4:
        *icon = 0; /* no audio picture in irprops.cpl: the Bluetooth logo */
        return AUDIO;
    case 5:
        *icon = ICON_INPUT;
        return PERIPHERALS;
    case 6:
        *icon = minor & 0x20 ? ICON_PRINTER : minor & 0x10 ? ICON_SCANNER : ICON_CAMERA;
        return IMAGING;
    }
    *icon = 0;
    return OTHERS;
}

static void free_entries(struct devices *devices)
{
    int i;

    for (i = 0; i < devices->count; i++)
        if (devices->entries[i].icon) DestroyIcon(devices->entries[i].icon);
    HeapFree(GetProcessHeap(), 0, devices->entries);
    devices->entries = NULL;
    devices->count = 0;
}

static int compare_entries(const struct entry *a, const struct entry *b)
{
    if (a->group != b->group) return a->group - b->group;
    if (a->heading != b->heading) return a->heading ? -1 : 1;
    return lstrcmpiW(a->text, b->text);
}

/* The paired devices, with a heading for each group that has one, as XP's tab
 * lists them. No inquiry: only what the radio remembers. */
static void fill_list(struct devices *devices)
{
    BLUETOOTH_DEVICE_SEARCH_PARAMS search;
    BLUETOOTH_DEVICE_INFO info;
    HBLUETOOTH_DEVICE_FIND find;
    BOOL present[GROUPS] = { FALSE };
    int capacity = 16, i, j;

    SendMessageW(devices->list, LB_RESETCONTENT, 0, 0);
    free_entries(devices);
    devices->entries = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, capacity * sizeof(*devices->entries));
    if (!devices->entries || !radio) return;

    ZeroMemory(&search, sizeof(search));
    search.dwSize = sizeof(search);
    search.fReturnAuthenticated = search.fReturnRemembered = TRUE;
    search.hRadio = radio;
    ZeroMemory(&info, sizeof(info));
    info.dwSize = sizeof(info);
    if ((find = BluetoothFindFirstDevice(&search, &info)))
    {
        do
        {
            struct entry *entry;
            UINT icon;

            if (!info.fRemembered && !info.fAuthenticated) continue;
            if (devices->count + GROUPS + 1 >= capacity)
            {
                struct entry *more = HeapReAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, devices->entries,
                                                 2 * capacity * sizeof(*more));
                if (!more) break;
                devices->entries = more;
                capacity *= 2;
            }
            entry = &devices->entries[devices->count++];
            entry->info = info;
            entry->group = group_of(info.ulClassofDevice, &icon);
            lstrcpynW(entry->text, info.szName[0] ? info.szName : L"?", ARRAYSIZE(entry->text));
            if (info.fConnected) xp_string(STR_CONNECTED, L"Connected", entry->line, ARRAYSIZE(entry->line));
            else if (info.fAuthenticated) xp_string(STR_PASSKEY, L"Passkey enabled", entry->line, ARRAYSIZE(entry->line));
            else xp_string(STR_NO_PASSKEY, L"No passkey", entry->line, ARRAYSIZE(entry->line));
            entry->icon = icon ? xp_icon(xp_icons, icon, 32) : NULL;
            if (!entry->icon) entry->icon = logo(32);
            present[entry->group] = TRUE;
            info.dwSize = sizeof(info);
        } while (BluetoothFindNextDevice(find, &info));
        BluetoothFindDeviceClose(find);
    }
    for (i = 0; i < GROUPS; i++)
    {
        struct entry *heading;

        if (!present[i]) continue;
        heading = &devices->entries[devices->count++];
        heading->heading = TRUE;
        heading->group = i;
        xp_string(STR_GROUP_FIRST + i, L"Devices", heading->text, ARRAYSIZE(heading->text));
    }
    /* A few entries: insertion sort keeps it short. */
    for (i = 1; i < devices->count; i++)
        for (j = i; j > 0 && compare_entries(&devices->entries[j - 1], &devices->entries[j]) > 0; j--)
        {
            struct entry swap = devices->entries[j];
            devices->entries[j] = devices->entries[j - 1];
            devices->entries[j - 1] = swap;
        }
    for (i = 0; i < devices->count; i++)
        SendMessageW(devices->list, LB_ADDSTRING, 0, (LPARAM)i);
}

static struct entry *selected(struct devices *devices)
{
    LRESULT index = SendMessageW(devices->list, LB_GETCURSEL, 0, 0);

    if (index == LB_ERR || index >= devices->count || devices->entries[index].heading) return NULL;
    return &devices->entries[index];
}

static void update_buttons(HWND page, struct devices *devices)
{
    EnableWindow(GetDlgItem(page, IDC_REMOVE), selected(devices) != NULL);
    /* The Add Bluetooth Device Wizard and a device's Properties: tasks 6 and 7. */
    EnableWindow(GetDlgItem(page, IDC_ADD), FALSE);
    EnableWindow(GetDlgItem(page, IDC_PROPERTIES), FALSE);
}

static void remove_device(HWND page, struct devices *devices)
{
    struct entry *entry = selected(devices);
    WCHAR question[512], title[64];

    if (!entry) return;
    xp_string(STR_REMOVE_QUESTION, L"Do you want to remove the device?", question, ARRAYSIZE(question));
    xp_string(STR_NAME, L"Bluetooth Devices", title, ARRAYSIZE(title));
    if (MessageBoxW(page, question, title, MB_YESNO | MB_ICONQUESTION) != IDYES) return;
    if (BluetoothRemoveDevice(&entry->info.Address) != ERROR_SUCCESS)
    {
        xp_string(STR_REMOVE_FAILED, L"Error removing device", question, ARRAYSIZE(question));
        MessageBoxW(page, question, title, MB_OK | MB_ICONERROR);
    }
    fill_list(devices);
    update_buttons(page, devices);
}

/* XP's group heading: blue text over a line; a tile: picture, name, state. */
static void draw_entry(struct devices *devices, const DRAWITEMSTRUCT *draw)
{
    const struct entry *entry;
    RECT rect = draw->rcItem, text;
    BOOL chosen = draw->itemState & ODS_SELECTED;
    HFONT old;

    if (draw->itemID == (UINT)-1 || (int)draw->itemID >= devices->count) return;
    entry = &devices->entries[draw->itemID];
    FillRect(draw->hDC, &rect, GetSysColorBrush(chosen && !entry->heading ? COLOR_HIGHLIGHT : COLOR_WINDOW));
    SetBkMode(draw->hDC, TRANSPARENT);
    if (entry->heading)
    {
        HPEN pen = CreatePen(PS_SOLID, 1, RGB(0xa5, 0xb9, 0xe6)), old_pen;

        old = SelectObject(draw->hDC, devices->bold);
        SetTextColor(draw->hDC, RGB(0x1e, 0x39, 0x8e));
        text = rect;
        text.left += 6;
        text.bottom -= 4;
        DrawTextW(draw->hDC, entry->text, -1, &text, DT_LEFT | DT_BOTTOM | DT_SINGLELINE | DT_NOPREFIX);
        old_pen = SelectObject(draw->hDC, pen);
        MoveToEx(draw->hDC, rect.left + 6, rect.bottom - 2, NULL);
        LineTo(draw->hDC, rect.right - 6, rect.bottom - 2);
        SelectObject(draw->hDC, old_pen);
        DeleteObject(pen);
        SelectObject(draw->hDC, old);
        return;
    }
    DrawIconEx(draw->hDC, rect.left + 14, rect.top + (rect.bottom - rect.top - 32) / 2, entry->icon, 32, 32, 0, NULL,
               DI_NORMAL);
    old = SelectObject(draw->hDC, (HFONT)SendMessageW(devices->list, WM_GETFONT, 0, 0));
    text = rect;
    text.left += 56;
    text.bottom = rect.top + (rect.bottom - rect.top) / 2;
    SetTextColor(draw->hDC, GetSysColor(chosen ? COLOR_HIGHLIGHTTEXT : COLOR_WINDOWTEXT));
    DrawTextW(draw->hDC, entry->text, -1, &text, DT_LEFT | DT_BOTTOM | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
    text.top = text.bottom;
    text.bottom = rect.bottom;
    SetTextColor(draw->hDC, GetSysColor(chosen ? COLOR_HIGHLIGHTTEXT : COLOR_GRAYTEXT));
    DrawTextW(draw->hDC, entry->line, -1, &text, DT_LEFT | DT_TOP | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
    SelectObject(draw->hDC, old);
    if (draw->itemState & ODS_FOCUS) DrawFocusRect(draw->hDC, &rect);
}

/* The template's list view, which Wine draws without XP's tiles and groups, is
 * replaced by an owner-drawn list box in its place, with its ID. */
static void make_list(HWND page, struct devices *devices)
{
    HWND template = GetDlgItem(page, IDC_LIST);
    HFONT font = (HFONT)SendMessageW(page, WM_GETFONT, 0, 0);
    LOGFONTW logfont;
    TEXTMETRICW metrics;
    RECT rect;
    HDC dc;

    GetWindowRect(template, &rect);
    MapWindowPoints(NULL, page, (POINT *)&rect, 2);
    devices->list = CreateWindowExW(WS_EX_CLIENTEDGE, L"LISTBOX", NULL,
                                    WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_VSCROLL | LBS_NOTIFY |
                                    LBS_OWNERDRAWVARIABLE | LBS_NOINTEGRALHEIGHT,
                                    rect.left, rect.top, rect.right - rect.left, rect.bottom - rect.top, page,
                                    NULL, self, NULL);
    SetWindowPos(devices->list, template, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    DestroyWindow(template);
    SetWindowLongPtrW(devices->list, GWLP_ID, IDC_LIST);
    SendMessageW(devices->list, WM_SETFONT, (WPARAM)font, FALSE);
    GetObjectW(font ? font : GetStockObject(DEFAULT_GUI_FONT), sizeof(logfont), &logfont);
    logfont.lfWeight = FW_BOLD;
    devices->bold = CreateFontIndirectW(&logfont);
    dc = GetDC(page);
    SelectObject(dc, font);
    GetTextMetricsW(dc, &metrics);
    ReleaseDC(page, dc);
    devices->heading_height = metrics.tmHeight + 12;
    devices->tile_height = max(44, 2 * metrics.tmHeight + 12);
}

static INT_PTR CALLBACK devices_page(HWND page, UINT message, WPARAM wparam, LPARAM lparam)
{
    struct devices *devices = (struct devices *)GetWindowLongPtrW(page, DWLP_USER);

    switch (message)
    {
    case WM_INITDIALOG:
        devices = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*devices));
        SetWindowLongPtrW(page, DWLP_USER, (LONG_PTR)devices);
        if (!devices) return TRUE;
        make_list(page, devices);
        fill_list(devices);
        update_buttons(page, devices);
        return TRUE;
    case WM_MEASUREITEM:
    {
        MEASUREITEMSTRUCT *measure = (MEASUREITEMSTRUCT *)lparam;

        if (!devices || measure->CtlID != IDC_LIST) break;
        measure->itemHeight = (int)measure->itemID < devices->count && devices->entries[measure->itemID].heading
                                  ? devices->heading_height : devices->tile_height;
        return TRUE;
    }
    case WM_DRAWITEM:
        if (!devices || wparam != IDC_LIST) break;
        draw_entry(devices, (const DRAWITEMSTRUCT *)lparam);
        return TRUE;
    case WM_COMMAND:
        if (!devices) break;
        if (LOWORD(wparam) == IDC_LIST && HIWORD(wparam) == LBN_SELCHANGE)
        {
            /* A heading cannot be chosen: the selection goes to the tile under it. */
            LRESULT index = SendMessageW(devices->list, LB_GETCURSEL, 0, 0);
            if (index != LB_ERR && index < devices->count && devices->entries[index].heading &&
                index + 1 < devices->count)
                SendMessageW(devices->list, LB_SETCURSEL, index + 1, 0);
            update_buttons(page, devices);
        }
        else if (LOWORD(wparam) == IDC_REMOVE) remove_device(page, devices);
        break;
    case WM_DESTROY:
        if (!devices) break;
        free_entries(devices);
        if (devices->bold) DeleteObject(devices->bold);
        HeapFree(GetProcessHeap(), 0, devices);
        SetWindowLongPtrW(page, DWLP_USER, 0);
        break;
    }
    return FALSE;
}

static DWORD setting(const WCHAR *name, DWORD otherwise)
{
    DWORD value = otherwise, size = sizeof(value);

    RegGetValueW(HKEY_CURRENT_USER, settings_key, name, RRF_RT_REG_DWORD, NULL, &value, &size);
    return value;
}

static BOOL save_setting(const WCHAR *name, DWORD value)
{
    return !RegSetKeyValueW(HKEY_CURRENT_USER, settings_key, name, REG_DWORD, &value, sizeof(value));
}

static void options_state(HWND page)
{
    BOOL connect = IsDlgButtonChecked(page, IDC_CONNECT) == BST_CHECKED;

    /* Others can find the computer only while they may connect to it, as on XP. */
    EnableWindow(GetDlgItem(page, IDC_DISCOVERY), radio && connect);
    if (!connect) CheckDlgButton(page, IDC_DISCOVERY, BST_UNCHECKED);
}

static void options_defaults(HWND page)
{
    CheckDlgButton(page, IDC_DISCOVERY, BST_UNCHECKED);
    CheckDlgButton(page, IDC_CONNECT, BST_CHECKED);
    CheckDlgButton(page, IDC_ALERT, BST_CHECKED);
    CheckDlgButton(page, IDC_TRAY, BST_CHECKED);
    options_state(page);
}

static BOOL options_apply(HWND page)
{
    BOOL discovery = IsDlgButtonChecked(page, IDC_DISCOVERY) == BST_CHECKED;
    BOOL connect = IsDlgButtonChecked(page, IDC_CONNECT) == BST_CHECKED;
    WCHAR message[512], part[64], title[64];
    BOOL failed = FALSE;

    xp_string(STR_SAVE_FAILED, L"An error occurred while Windows was saving your settings. The following settings "
              L"were not saved:\n", message, ARRAYSIZE(message));
    if (radio && connect != BluetoothIsConnectable(radio) && !BluetoothEnableIncomingConnections(radio, connect))
    {
        xp_string(STR_SAVE_CONNECTIONS, L"\nConnection settings", part, ARRAYSIZE(part));
        lstrcatW(message, part);
        failed = TRUE;
    }
    if (radio && discovery != BluetoothIsDiscoverable(radio) && !BluetoothEnableDiscovery(radio, discovery))
    {
        xp_string(STR_SAVE_DISCOVERY, L"\nDiscoverability settings", part, ARRAYSIZE(part));
        lstrcatW(message, part);
        failed = TRUE;
    }
    save_setting(L"Alert", IsDlgButtonChecked(page, IDC_ALERT) == BST_CHECKED);
    save_setting(L"TrayIcon", IsDlgButtonChecked(page, IDC_TRAY) == BST_CHECKED);
    if (failed)
    {
        xp_string(STR_NAME, L"Bluetooth Devices", title, ARRAYSIZE(title));
        MessageBoxW(page, message, title, MB_OK | MB_ICONWARNING);
    }
    return !failed;
}

static INT_PTR CALLBACK options_page(HWND page, UINT message, WPARAM wparam, LPARAM lparam)
{
    switch (message)
    {
    case WM_INITDIALOG:
        CheckDlgButton(page, IDC_CONNECT, radio && BluetoothIsConnectable(radio) ? BST_CHECKED : BST_UNCHECKED);
        CheckDlgButton(page, IDC_DISCOVERY, radio && BluetoothIsDiscoverable(radio) ? BST_CHECKED : BST_UNCHECKED);
        CheckDlgButton(page, IDC_ALERT, setting(L"Alert", 1) ? BST_CHECKED : BST_UNCHECKED);
        CheckDlgButton(page, IDC_TRAY, setting(L"TrayIcon", 1) ? BST_CHECKED : BST_UNCHECKED);
        EnableWindow(GetDlgItem(page, IDC_CONNECT), radio != NULL);
        /* Turning the radio off has no Win32 call here (BlueZ's Powered, later). */
        EnableWindow(GetDlgItem(page, IDC_RADIO_OFF), FALSE);
        /* XP's help topics behind the link are not here. */
        ShowWindow(GetDlgItem(page, IDC_LINK), SW_HIDE);
        options_state(page);
        return TRUE;
    case WM_COMMAND:
        switch (LOWORD(wparam))
        {
        case IDC_DEFAULTS:
            options_defaults(page);
            break;
        case IDC_CONNECT:
            options_state(page);
            break;
        case IDC_DISCOVERY:
        case IDC_ALERT:
        case IDC_TRAY:
            break;
        default:
            return FALSE;
        }
        PropSheet_Changed(GetParent(page), page);
        return TRUE;
    case WM_NOTIFY:
        if (((NMHDR *)lparam)->code == PSN_APPLY)
        {
            SetWindowLongPtrW(page, DWLP_MSGRESULT, options_apply(page) ? PSNRET_NOERROR : PSNRET_INVALID);
            return TRUE;
        }
        break;
    }
    return FALSE;
}

static HPROPSHEETPAGE make_page(UINT template, DLGPROC procedure)
{
    PROPSHEETPAGEW page;

    ZeroMemory(&page, sizeof(page));
    page.dwSize = sizeof(page);
    page.hInstance = xp_res;
    page.pszTemplate = MAKEINTRESOURCEW(template);
    page.pfnDlgProc = procedure;
    return CreatePropertySheetPageW(&page);
}

static void show_sheet(HWND owner)
{
    INITCOMMONCONTROLSEX controls = { sizeof(controls), ICC_WIN95_CLASSES | ICC_LINK_CLASS };
    HPROPSHEETPAGE pages[2];
    PROPSHEETHEADERW header;
    WCHAR caption[64];

    InitCommonControlsEx(&controls);
    load_xp_files();
    if (!xp_res)
    {
        MessageBoxW(owner, L"Bluetooth Devices needs xpsp2res.dll from the Windows XP CD.", L"Bluetooth Devices",
                    MB_OK | MB_ICONERROR);
        return;
    }
    if (!open_radio())
    {
        WCHAR text[256];

        xp_string(STR_NO_RADIO, L"The Bluetooth radio is not currently plugged in.", text, ARRAYSIZE(text));
        xp_string(STR_NAME, L"Bluetooth Devices", caption, ARRAYSIZE(caption));
        MessageBoxW(owner, text, caption, MB_OK | MB_ICONINFORMATION);
    }
    pages[0] = make_page(DLG_DEVICES, devices_page);
    pages[1] = make_page(DLG_OPTIONS, options_page);
    xp_string(STR_NAME, L"Bluetooth Devices", caption, ARRAYSIZE(caption));
    ZeroMemory(&header, sizeof(header));
    header.dwSize = sizeof(header);
    header.dwFlags = PSH_NOCONTEXTHELP | PSH_USEHICON;
    header.hwndParent = owner;
    header.hInstance = self;
    header.hIcon = logo(16);
    header.pszCaption = caption;
    header.nPages = ARRAYSIZE(pages);
    header.phpage = pages;
    PropertySheetW(&header);
    if (radio)
    {
        CloseHandle(radio);
        radio = NULL;
    }
}

LONG CALLBACK CPlApplet(HWND window, UINT message, LPARAM first, LPARAM second)
{
    (void)first;
    switch (message)
    {
    case CPL_INIT:
        return TRUE;
    case CPL_GETCOUNT:
        return 1;
    case CPL_INQUIRE:
    {
        /* Everything is asked for again with CPL_NEWINQUIRE, as the resources
         * are not in this file. */
        CPLINFO *info = (CPLINFO *)second;

        info->idIcon = CPL_DYNAMIC_RES;
        info->idName = CPL_DYNAMIC_RES;
        info->idInfo = CPL_DYNAMIC_RES;
        info->lData = 0;
        return 0;
    }
    case CPL_NEWINQUIRE:
    {
        NEWCPLINFOW *info = (NEWCPLINFOW *)second;

        load_xp_files();
        ZeroMemory(info, sizeof(*info));
        info->dwSize = sizeof(*info);
        xp_string(STR_NAME, L"Bluetooth Devices", info->szName, ARRAYSIZE(info->szName));
        xp_string(STR_INFO, L"Configure and manage your Bluetooth devices.", info->szInfo, ARRAYSIZE(info->szInfo));
        info->hIcon = logo(32);
        return 0;
    }
    case CPL_DBLCLK:
        show_sheet(window);
        return 0;
    }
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
