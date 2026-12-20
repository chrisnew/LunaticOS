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
 * Pages: Devices (the paired devices, grouped as XP groups them; Add, which runs
 * XP's Add Bluetooth Device Wizard; Remove) and Options (discovery,
 * connections), a device's Properties (General, with its name to change, and
 * Services). `control bthprops.cpl,,add`
 * runs the wizard on its own, `,,1` opens the Options page (xptray's menu).
 * Public Win32 APIs only. */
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
#include <stdlib.h>
#include <wchar.h>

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
#define STR_WIZARD 2045
#define STR_NAME 1015
#define STR_INFO 1016
#define STR_CONNECTED 1017
#define STR_GROUP_FIRST 1027 /* computers, PDAs, phones, audio, peripherals, imaging, others */
#define STR_PASSKEY 2113
#define STR_NO_PASSKEY 2114
#define STR_ALREADY_ADDED 2118
#define STR_NEW_DEVICE 2119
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
#define ICON_SPEAKER 4379 /* in mmsys.cpl */

/* An inquiry's length in units of 1.28 s, as BluetoothFindFirstDevice counts:
 * about ten seconds, as XP searched; and a short one, to find a device again. */
#define SEARCH_UNITS 8
#define FIND_AGAIN_UNITS 4

enum group { COMPUTERS, PDAS, PHONES, AUDIO, PERIPHERALS, IMAGING, OTHERS, GROUPS };

/* Where the applet keeps what Wine's API has no place for (the alert and the
 * notification-area icon, task 8). */
static const WCHAR settings_key[] = L"Software\\win4wine\\Bluetooth";

static HINSTANCE self;
static HMODULE xp_res, xp_icons, xp_sound;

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
    HFONT font, bold;
};

static HANDLE radio;

static void xp_string(UINT id, const WCHAR *otherwise, WCHAR *buffer, int chars)
{
    if (!xp_res || !LoadStringW(xp_res, id, buffer, chars)) lstrcpynW(buffer, otherwise, chars);
}

static void load_xp_files(void)
{
    if (!xp_res) xp_res = LoadLibraryExW(L"xpsp2res.dll", NULL, LOAD_LIBRARY_AS_DATAFILE);
    /* XP's irprops.cpl, for its pictures, is in C:\xp\tray (w4w extract): the
     * system directory's is Wine's. */
    if (!xp_icons) xp_icons = LoadLibraryExW(L"C:\\xp\\tray\\irprops.cpl", NULL, LOAD_LIBRARY_AS_DATAFILE);
    if (!xp_icons) xp_icons = LoadLibraryExW(L"irprops.cpl", NULL, LOAD_LIBRARY_AS_DATAFILE);
    /* irprops.cpl has no audio picture: XP's Sounds and Audio Devices' speaker. */
    if (!xp_sound) xp_sound = LoadLibraryExW(L"C:\\xp\\native\\mmsys.cpl", NULL, LOAD_LIBRARY_AS_DATAFILE);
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
/* A peripheral whose minor class has the keyboard bit (the Bluetooth SIG's
 * Class of Device: bits 7-6 of a peripheral, 01 keyboard, 11 combo). */
static BOOL is_keyboard(ULONG cod)
{
    return ((cod >> 8) & 0x1f) == 5 && (cod & 0x40);
}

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
        *icon = ICON_SPEAKER;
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

/* The devices the radio knows: with an inquiry (units of 1.28 s), every one in
 * range too; without (0), only the ones it remembers. The caller frees the array. */
static int find_devices(HANDLE find_radio, int units, BLUETOOTH_DEVICE_INFO **out)
{
    BOOL inquiry = units > 0;
    BLUETOOTH_DEVICE_SEARCH_PARAMS search;
    BLUETOOTH_DEVICE_INFO info, *infos;
    HBLUETOOTH_DEVICE_FIND find;
    int capacity = 16, count = 0;

    *out = NULL;
    if (!find_radio || !(infos = HeapAlloc(GetProcessHeap(), 0, capacity * sizeof(*infos)))) return 0;
    ZeroMemory(&search, sizeof(search));
    search.dwSize = sizeof(search);
    search.fReturnAuthenticated = search.fReturnRemembered = TRUE;
    search.fReturnUnknown = search.fReturnConnected = inquiry;
    search.fIssueInquiry = inquiry;
    search.cTimeoutMultiplier = units;
    search.hRadio = find_radio;
    ZeroMemory(&info, sizeof(info));
    info.dwSize = sizeof(info);
    if ((find = BluetoothFindFirstDevice(&search, &info)))
    {
        do
        {
            if (!inquiry && !info.fRemembered && !info.fAuthenticated) continue;
            if (count == capacity)
            {
                BLUETOOTH_DEVICE_INFO *more = HeapReAlloc(GetProcessHeap(), 0, infos, 2 * capacity * sizeof(*more));
                if (!more) break;
                infos = more;
                capacity *= 2;
            }
            infos[count++] = info;
            info.dwSize = sizeof(info);
        } while (BluetoothFindNextDevice(find, &info));
        BluetoothFindDeviceClose(find);
    }
    *out = infos;
    return count;
}

/* The list's entries: on the Devices tab with a heading for each group that has
 * a device, as XP's tab lists them; in the wizard without headings, only the
 * group chosen in "Search for" (or all), each marked new or already added. */
static void show_devices(struct devices *devices, const BLUETOOTH_DEVICE_INFO *infos, int count, BOOL wizard,
                         int only)
{
    BOOL present[GROUPS] = { FALSE };
    int i, j;

    SendMessageW(devices->list, LB_RESETCONTENT, 0, 0);
    free_entries(devices);
    devices->entries = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, (count + GROUPS) * sizeof(*devices->entries));
    if (!devices->entries) return;
    for (i = 0; i < count; i++)
    {
        const BLUETOOTH_DEVICE_INFO *info = &infos[i];
        struct entry *entry;
        enum group group;
        UINT icon;

        group = group_of(info->ulClassofDevice, &icon);
        if (only >= 0 && (int)group != only) continue;
        entry = &devices->entries[devices->count++];
        entry->info = *info;
        entry->group = group;
        lstrcpynW(entry->text, info->szName[0] ? info->szName : L"?", ARRAYSIZE(entry->text));
        if (wizard && info->fAuthenticated)
            xp_string(STR_ALREADY_ADDED, L"Already connected", entry->line, ARRAYSIZE(entry->line));
        else if (wizard) xp_string(STR_NEW_DEVICE, L"New device", entry->line, ARRAYSIZE(entry->line));
        else if (info->fConnected) xp_string(STR_CONNECTED, L"Connected", entry->line, ARRAYSIZE(entry->line));
        else if (info->fAuthenticated) xp_string(STR_PASSKEY, L"Passkey enabled", entry->line, ARRAYSIZE(entry->line));
        else xp_string(STR_NO_PASSKEY, L"No passkey", entry->line, ARRAYSIZE(entry->line));
        entry->icon = icon ? xp_icon(icon == ICON_SPEAKER ? xp_sound : xp_icons, icon, 32) : NULL;
        if (!entry->icon) entry->icon = logo(32);
        present[entry->group] = TRUE;
    }
    for (i = 0; i < GROUPS && !wizard; i++)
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

/* The Devices tab: the paired devices. No inquiry: only what the radio remembers. */
static void fill_list(struct devices *devices)
{
    BLUETOOTH_DEVICE_INFO *infos;
    int count = find_devices(radio, 0, &infos);

    show_devices(devices, infos, count, FALSE, -1);
    HeapFree(GetProcessHeap(), 0, infos);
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
    EnableWindow(GetDlgItem(page, IDC_ADD), radio != NULL);
    EnableWindow(GetDlgItem(page, IDC_PROPERTIES), selected(devices) != NULL);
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
        fill_list(devices);
    }
    else
    {
        /* BlueZ removes a connected device only after it has disconnected it,
         * and the radio still lists it for that moment: the list drops it
         * itself. */
        BLUETOOTH_DEVICE_INFO *infos = HeapAlloc(GetProcessHeap(), 0, (devices->count + 1) * sizeof(*infos));
        BLUETOOTH_ADDRESS gone = entry->info.Address;
        int i, count = 0;

        if (!infos)
        {
            fill_list(devices);
            update_buttons(page, devices);
            return;
        }
        for (i = 0; i < devices->count; i++)
            if (!devices->entries[i].heading && devices->entries[i].info.Address.ullLong != gone.ullLong)
                infos[count++] = devices->entries[i].info;
        show_devices(devices, infos, count, FALSE, -1);
        HeapFree(GetProcessHeap(), 0, infos);
    }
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
    /* XP's list views write in the icon font (Tahoma 8 pt), their group
     * headings in its bold; the page's own font is Wine's bitmap MS Sans Serif,
     * whose bold is crude. */
    if (!SystemParametersInfoW(SPI_GETICONTITLELOGFONT, sizeof(logfont), &logfont, 0))
        GetObjectW(GetStockObject(DEFAULT_GUI_FONT), sizeof(logfont), &logfont);
    devices->font = CreateFontIndirectW(&logfont);
    logfont.lfWeight = FW_BOLD;
    devices->bold = CreateFontIndirectW(&logfont);
    SendMessageW(devices->list, WM_SETFONT, (WPARAM)devices->font, FALSE);
    dc = GetDC(page);
    SelectObject(dc, devices->font);
    GetTextMetricsW(dc, &metrics);
    ReleaseDC(page, dc);
    devices->heading_height = metrics.tmHeight + 12;
    devices->tile_height = max(44, 2 * metrics.tmHeight + 12);
}

/* The Add Bluetooth Device Wizard: XP's pages, in XP's order. */
#define DLG_WELCOME 101
#define DLG_SEARCH 147
#define DLG_PASSKEY 144
#define DLG_CONNECTING 143
#define DLG_COMPLETING 140
#define IDC_TITLE 1012
#define IDC_READY 1061
#define IDC_SEARCH_FOR 1051
#define IDC_PROGRESS 1052
#define IDC_ANIMATION 1056
#define IDC_NONE_FOUND 1078
#define IDC_SEARCH_AGAIN 3
#define IDC_CHOOSE_FOR_ME 1070
#define IDC_FROM_DOCUMENTATION 1074
#define IDC_DOCUMENTATION_PASSKEY 1061
#define IDC_OWN 1112
#define IDC_OWN_PASSKEY 1060
#define IDC_NO_PASSKEY 1071
#define IDC_EXPLAIN 1065
#define IDC_MARK_CONNECT 1107
#define IDC_MARK_PASSKEY 1108
#define IDC_MARK_INSTALL 1109
#define IDC_PASSKEY_TEXT 1105
#define IDC_PASSKEY_LABEL 1101
#define IDC_PASSKEY 1060
#define IDC_KEYBOARD_NOTE 1113
#define IDC_SUCCESS 1063
#define IDC_FAILURE 1064
#define IDC_CANCELLED 1103
#define IDC_WARNING 1082
#define IDC_DETAILS 1073
#define IDC_TO_FINISH 1061
#define IDC_TO_CANCEL 1062
#define IDC_DISCOVERY_NOTE 1102
#define STR_ALL_DEVICES 1026
#define STR_TITLE_FONT 2046
#define STR_TITLE_SIZE 2047
#define STR_HEAD_PASSKEY 2048
#define STR_HEAD_EXCHANGING 2050
#define STR_HEAD_SEARCH 2066
#define STR_NOTHING_FOUND 2075
#define STR_FAILED_EXCHANGE 2079
#define STR_FAILED_TIMEOUT 2081
#define STR_FAILED_REFUSED 2083
#define STR_FAILED_NO_ANSWER 2084
#define STR_FAILED_TERMINATED 2088
#define STR_HEAD_INSTALLING 2116
#define STR_ENTER_PASSKEY 2117
#define STR_PASSKEY_LENGTH 2123
#define IDC_TYPED_PASSKEY 1200
#define BMP_WATERMARK 142
#define BMP_HEADER 143
#define AVI_SEARCH 140

#define WM_SEARCHED (WM_APP + 1)
#define WM_REQUEST (WM_APP + 2)
#define WM_PAIRED (WM_APP + 3)
#define WM_INSTALLED (WM_APP + 4)
#define TIMER_PROGRESS 1
#define TIMER_NEXT 2

enum outcome { ADDED, FAILED, CANCELLED };

/* Page 144's choices, in its order. */
enum passkey_choice { CHOOSE_FOR_ME, FROM_DOCUMENTATION, OWN_PASSKEY, NO_PASSKEY };

struct wizard
{
    HFONT title_font, mark_font;
    struct devices list;
    BLUETOOTH_DEVICE_INFO *found;
    int found_count;
    BOOL searched, searching, pairing, compared, typing;
    enum passkey_choice choice;
    WCHAR passkey[BTH_MAX_PIN_SIZE + 1];
    BLUETOOTH_DEVICE_INFO device;
    HBLUETOOTH_AUTHENTICATION_REGISTRATION registration;
    enum outcome outcome;
    DWORD error;
    BOOL added;
};

struct found
{
    BLUETOOTH_DEVICE_INFO *infos;
    int count;
};

struct pairing
{
    HWND page;
    BLUETOOTH_DEVICE_INFO device;
    AUTHENTICATION_REQUIREMENTS requirements;
};

/* What "Installing Bluetooth device" connects after pairing, by group: the
 * profile a speaker plays through (A2DP's audio sink; else hands-free, then
 * headset), and HID for mice and keyboards. The Bluetooth SIG's UUIDs. */
static const GUID audio_sink = { 0x0000110b, 0x0000, 0x1000, { 0x80, 0x00, 0x00, 0x80, 0x5f, 0x9b, 0x34, 0xfb } };
static const GUID handsfree = { 0x0000111e, 0x0000, 0x1000, { 0x80, 0x00, 0x00, 0x80, 0x5f, 0x9b, 0x34, 0xfb } };
static const GUID headset = { 0x00001108, 0x0000, 0x1000, { 0x80, 0x00, 0x00, 0x80, 0x5f, 0x9b, 0x34, 0xfb } };
static const GUID hid = { 0x00001124, 0x0000, 0x1000, { 0x80, 0x00, 0x00, 0x80, 0x5f, 0x9b, 0x34, 0xfb } };

static int services_of(enum group group, const GUID **services)
{
    static const GUID *audio[] = { &audio_sink, &handsfree, &headset };
    static const GUID *input[] = { &hid };

    if (group == AUDIO)
    {
        memcpy(services, audio, sizeof(audio));
        return ARRAYSIZE(audio);
    }
    if (group == PERIPHERALS)
    {
        memcpy(services, input, sizeof(input));
        return ARRAYSIZE(input);
    }
    return 0;
}

/* Connects the first of the device's services that it has: BlueZ connects a
 * profile only when asked (its Pair connects none). */
static DWORD install_device(const BLUETOOTH_DEVICE_INFO *device)
{
    typedef DWORD (WINAPI *set_state_function)(HANDLE, const BLUETOOTH_DEVICE_INFO *, const GUID *, DWORD);
    set_state_function set_state =
        (set_state_function)(void *)GetProcAddress(GetModuleHandleW(L"bluetoothapis.dll"),
                                                   "BluetoothSetServiceState");
    const GUID *services[4];
    UINT icon;
    int count = services_of(group_of(device->ulClassofDevice, &icon), services), i;
    DWORD error = ERROR_SUCCESS;

    if (!set_state) return ERROR_CALL_NOT_IMPLEMENTED;
    for (i = 0; i < count; i++)
        if (!(error = set_state(NULL, device, services[i], BLUETOOTH_SERVICE_ENABLE))) break;
    return error;
}

static HPROPSHEETPAGE make_page(UINT template, DLGPROC procedure, DWORD flags, UINT title, LPARAM data,
                                const WCHAR *caption);

static struct wizard *wizard_of(HWND page, UINT message, LPARAM lparam)
{
    if (message == WM_INITDIALOG)
        SetWindowLongPtrW(page, DWLP_USER, ((PROPSHEETPAGEW *)lparam)->lParam);
    return (struct wizard *)GetWindowLongPtrW(page, DWLP_USER);
}

static void show(HWND page, UINT id, BOOL visible)
{
    ShowWindow(GetDlgItem(page, id), visible ? SW_SHOW : SW_HIDE);
}

/* XP's wizards set their exterior pages' titles in the font the strings name
 * ("Verdana Bold", 12 points). */
static HFONT title_font(HWND page)
{
    WCHAR face[LF_FACESIZE], size[8], *bold;
    HDC dc = GetDC(page);
    int points, height;

    xp_string(STR_TITLE_FONT, L"Verdana Bold", face, ARRAYSIZE(face));
    xp_string(STR_TITLE_SIZE, L"12", size, ARRAYSIZE(size));
    if ((bold = wcsstr(face, L" Bold"))) *bold = 0;
    points = _wtoi(size);
    height = -MulDiv(points ? points : 12, GetDeviceCaps(dc, LOGPIXELSY), 72);
    ReleaseDC(page, dc);
    return CreateFontW(height, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                       CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY, DEFAULT_PITCH | FF_SWISS, face);
}

static void set_title(HWND page, struct wizard *wizard)
{
    if (!wizard->title_font) wizard->title_font = title_font(page);
    SendDlgItemMessageW(page, IDC_TITLE, WM_SETFONT, (WPARAM)wizard->title_font, FALSE);
}

static void buttons(HWND page, DWORD which)
{
    PropSheet_SetWizButtons(GetParent(page), which);
}

/* Page 101: welcome. Next only once the device is said to be ready. */
static INT_PTR CALLBACK welcome_page(HWND page, UINT message, WPARAM wparam, LPARAM lparam)
{
    struct wizard *wizard = wizard_of(page, message, lparam);

    switch (message)
    {
    case WM_INITDIALOG:
        set_title(page, wizard);
        return TRUE;
    case WM_COMMAND:
        if (LOWORD(wparam) == IDC_READY)
            buttons(page, IsDlgButtonChecked(page, IDC_READY) == BST_CHECKED ? PSWIZB_NEXT : 0);
        break;
    case WM_NOTIFY:
        if (((NMHDR *)lparam)->code == PSN_SETACTIVE)
        {
            buttons(page, IsDlgButtonChecked(page, IDC_READY) == BST_CHECKED ? PSWIZB_NEXT : 0);
            return TRUE;
        }
        break;
    }
    return FALSE;
}

/* The inquiry blocks for its whole length, so it runs here and hands its
 * finds to the page; with its own radio handle, as the page may be gone. */
static DWORD WINAPI search_thread(void *data)
{
    BLUETOOTH_FIND_RADIO_PARAMS params = { sizeof(params) };
    HWND page = data;
    HBLUETOOTH_RADIO_FIND find;
    HANDLE own = NULL;
    struct found *found = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*found));

    if (!found) return 0;
    if ((find = BluetoothFindFirstRadio(&params, &own)))
    {
        BluetoothFindRadioClose(find);
        found->count = find_devices(own, SEARCH_UNITS, &found->infos);
        CloseHandle(own);
    }
    if (!PostMessageW(page, WM_SEARCHED, 0, (LPARAM)found))
    {
        HeapFree(GetProcessHeap(), 0, found->infos);
        HeapFree(GetProcessHeap(), 0, found);
    }
    return 0;
}

static int search_filter(HWND page)
{
    LRESULT index = SendDlgItemMessageW(page, IDC_SEARCH_FOR, CB_GETCURSEL, 0, 0);

    return index == CB_ERR ? -1 : (int)index - 1;
}

static void search_buttons(HWND page, struct wizard *wizard)
{
    struct entry *entry = selected(&wizard->list);

    /* A device that is already added has nothing more to add. */
    buttons(page, PSWIZB_BACK | (!wizard->searching && entry && !entry->info.fAuthenticated ? PSWIZB_NEXT : 0));
}

static void search_results(HWND page, struct wizard *wizard)
{
    BOOL none;

    show_devices(&wizard->list, wizard->found, wizard->found_count, TRUE, search_filter(page));
    none = !wizard->list.count;
    if (none)
    {
        WCHAR text[512];

        xp_string(STR_NOTHING_FOUND, L"Windows cannot find any Bluetooth devices.", text, ARRAYSIZE(text));
        SetDlgItemTextW(page, IDC_NONE_FOUND, text);
    }
    ShowWindow(wizard->list.list, none ? SW_HIDE : SW_SHOW);
    show(page, IDC_NONE_FOUND, none);
    search_buttons(page, wizard);
}

static void start_search(HWND page, struct wizard *wizard)
{
    HWND animation = GetDlgItem(page, IDC_ANIMATION);
    HANDLE thread;

    wizard->searching = wizard->searched = TRUE;
    ShowWindow(wizard->list.list, SW_HIDE);
    show(page, IDC_NONE_FOUND, FALSE);
    ShowWindow(animation, SW_SHOW);
    if (SendMessageW(animation, ACM_OPENW, (WPARAM)xp_res, (LPARAM)MAKEINTRESOURCEW(AVI_SEARCH)))
        SendMessageW(animation, ACM_PLAY, (WPARAM)-1, MAKELONG(0, 0xffff));
    EnableWindow(GetDlgItem(page, IDC_SEARCH_AGAIN), FALSE);
    EnableWindow(GetDlgItem(page, IDC_SEARCH_FOR), FALSE);
    SendDlgItemMessageW(page, IDC_PROGRESS, PBM_SETRANGE32, 0, SEARCH_UNITS * 128 / 10);
    SendDlgItemMessageW(page, IDC_PROGRESS, PBM_SETPOS, 0, 0);
    SendDlgItemMessageW(page, IDC_PROGRESS, PBM_SETSTEP, 1, 0);
    show(page, IDC_PROGRESS, TRUE);
    SetTimer(page, TIMER_PROGRESS, 100, NULL);
    search_buttons(page, wizard);
    if ((thread = CreateThread(NULL, 0, search_thread, page, 0, NULL))) CloseHandle(thread);
    else PostMessageW(page, WM_SEARCHED, 0, 0);
}

static void search_done(HWND page, struct wizard *wizard, struct found *found)
{
    HWND animation = GetDlgItem(page, IDC_ANIMATION);

    KillTimer(page, TIMER_PROGRESS);
    SendMessageW(animation, ACM_STOP, 0, 0);
    SendMessageW(animation, ACM_OPENW, 0, 0);
    ShowWindow(animation, SW_HIDE);
    show(page, IDC_PROGRESS, FALSE);
    EnableWindow(GetDlgItem(page, IDC_SEARCH_AGAIN), TRUE);
    EnableWindow(GetDlgItem(page, IDC_SEARCH_FOR), TRUE);
    HeapFree(GetProcessHeap(), 0, wizard->found);
    wizard->found = found ? found->infos : NULL;
    wizard->found_count = found ? found->count : 0;
    HeapFree(GetProcessHeap(), 0, found);
    wizard->searching = FALSE;
    search_results(page, wizard);
}

/* Measuring and drawing the owner-drawn list, for the Devices tab and the search. */
static BOOL list_message(struct devices *devices, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == WM_MEASUREITEM)
    {
        MEASUREITEMSTRUCT *measure = (MEASUREITEMSTRUCT *)lparam;

        if (measure->CtlID != IDC_LIST) return FALSE;
        measure->itemHeight = (int)measure->itemID < devices->count && devices->entries[measure->itemID].heading
                                  ? devices->heading_height : devices->tile_height;
        return TRUE;
    }
    if (message == WM_DRAWITEM && wparam == IDC_LIST)
    {
        draw_entry(devices, (const DRAWITEMSTRUCT *)lparam);
        return TRUE;
    }
    return FALSE;
}

/* Page 147: the search, with XP's flashlight while it runs. */
static INT_PTR CALLBACK search_page(HWND page, UINT message, WPARAM wparam, LPARAM lparam)
{
    struct wizard *wizard = wizard_of(page, message, lparam);
    int i;

    switch (message)
    {
    case WM_INITDIALOG:
        make_list(page, &wizard->list);
        for (i = 0; i <= GROUPS; i++)
        {
            WCHAR text[128];

            xp_string(STR_ALL_DEVICES + i, L"All devices", text, ARRAYSIZE(text));
            SendDlgItemMessageW(page, IDC_SEARCH_FOR, CB_ADDSTRING, 0, (LPARAM)text);
        }
        SendDlgItemMessageW(page, IDC_SEARCH_FOR, CB_SETCURSEL, 0, 0);
        show(page, IDC_ANIMATION, FALSE);
        show(page, IDC_NONE_FOUND, FALSE);
        show(page, IDC_PROGRESS, FALSE);
        return TRUE;
    case WM_MEASUREITEM:
    case WM_DRAWITEM:
        return list_message(&wizard->list, message, wparam, lparam);
    case WM_TIMER:
        if (wparam == TIMER_PROGRESS) SendDlgItemMessageW(page, IDC_PROGRESS, PBM_STEPIT, 0, 0);
        return TRUE;
    case WM_CTLCOLORSTATIC:
        /* The flashlight searches on the list's white, where the devices will be. */
        if ((HWND)lparam != GetDlgItem(page, IDC_ANIMATION)) break;
        SetBkColor((HDC)wparam, GetSysColor(COLOR_WINDOW));
        return (INT_PTR)GetSysColorBrush(COLOR_WINDOW);
    case WM_SEARCHED:
        search_done(page, wizard, (struct found *)lparam);
        return TRUE;
    case WM_COMMAND:
        switch (LOWORD(wparam))
        {
        case IDC_SEARCH_AGAIN:
            if (!wizard->searching) start_search(page, wizard);
            return TRUE;
        case IDC_SEARCH_FOR:
            if (HIWORD(wparam) == CBN_SELCHANGE && !wizard->searching) search_results(page, wizard);
            return TRUE;
        case IDC_LIST:
            if (HIWORD(wparam) == LBN_SELCHANGE) search_buttons(page, wizard);
            else if (HIWORD(wparam) == LBN_DBLCLK && !wizard->searching && selected(&wizard->list) &&
                     !selected(&wizard->list)->info.fAuthenticated)
                PropSheet_PressButton(GetParent(page), PSBTN_NEXT);
            return TRUE;
        }
        break;
    case WM_NOTIFY:
        switch (((NMHDR *)lparam)->code)
        {
        case PSN_SETACTIVE:
            if (!wizard->searched) start_search(page, wizard);
            else search_buttons(page, wizard);
            return TRUE;
        case PSN_WIZNEXT:
        {
            struct entry *entry = selected(&wizard->list);

            if (!entry)
            {
                SetWindowLongPtrW(page, DWLP_MSGRESULT, -1);
                return TRUE;
            }
            wizard->device = entry->info;
            /* XP's advice (strings 2120-2122): a keyboard takes a passkey chosen
             * for it, headsets and mice have no place to enter one. */
            wizard->choice = is_keyboard(entry->info.ulClassofDevice) ? CHOOSE_FOR_ME
                             : entry->group == AUDIO || entry->group == PERIPHERALS ? NO_PASSKEY : CHOOSE_FOR_ME;
            return TRUE;
        }
        }
        break;
    case WM_DESTROY:
        KillTimer(page, TIMER_PROGRESS);
        free_entries(&wizard->list);
        if (wizard->list.bold) DeleteObject(wizard->list.bold);
        if (wizard->list.font) DeleteObject(wizard->list.font);
        break;
    }
    return FALSE;
}

/* An edit's balloon with one of XP's strings, as XP's wizard warns of an empty
 * passkey; a message box where the edit has no balloons. */
static void warn(HWND page, UINT edit_id, UINT id, const WCHAR *otherwise)
{
    WCHAR text[256], title[64];
    EDITBALLOONTIP tip;

    ZeroMemory(&tip, sizeof(tip));
    tip.cbStruct = sizeof(tip);
    xp_string(id, otherwise, text, ARRAYSIZE(text));
    xp_string(STR_WIZARD, L"Add Bluetooth Device Wizard", title, ARRAYSIZE(title));
    tip.pszTitle = title;
    tip.pszText = text;
    tip.ttiIcon = TTI_WARNING;
    SetFocus(GetDlgItem(page, edit_id));
    if (!SendDlgItemMessageW(page, edit_id, EM_SHOWBALLOONTIP, 0, (LPARAM)&tip))
        MessageBoxW(GetParent(page), text, title, MB_OK | MB_ICONWARNING);
}

/* Page 144: the passkey. A device of Bluetooth 2.0 asks for a PIN (Wine L0011
 * passes BlueZ's RequestPinCode on): the one chosen for the user, the one from
 * its documentation or the user's own. Devices of 2.1 and later choose their
 * method themselves (a comparison, a passkey shown or typed), whatever is
 * chosen here; "Don't use a passkey" answers a PIN request with no. */
static void passkey_edits(HWND page)
{
    EnableWindow(GetDlgItem(page, IDC_DOCUMENTATION_PASSKEY), IsDlgButtonChecked(page, IDC_FROM_DOCUMENTATION));
    EnableWindow(GetDlgItem(page, IDC_OWN_PASSKEY), IsDlgButtonChecked(page, IDC_OWN));
}

static INT_PTR CALLBACK passkey_page(HWND page, UINT message, WPARAM wparam, LPARAM lparam)
{
    static const UINT radios[] = { IDC_CHOOSE_FOR_ME, IDC_FROM_DOCUMENTATION, IDC_OWN, IDC_NO_PASSKEY };
    struct wizard *wizard = wizard_of(page, message, lparam);
    unsigned int i;

    switch (message)
    {
    case WM_INITDIALOG:
        SendDlgItemMessageW(page, IDC_DOCUMENTATION_PASSKEY, EM_LIMITTEXT, BTH_MAX_PIN_SIZE, 0);
        SendDlgItemMessageW(page, IDC_OWN_PASSKEY, EM_LIMITTEXT, BTH_MAX_PIN_SIZE, 0);
        return TRUE;
    case WM_COMMAND:
        if (HIWORD(wparam) != BN_CLICKED) break;
        for (i = 0; i < ARRAYSIZE(radios); i++)
            if (LOWORD(wparam) == radios[i])
            {
                passkey_edits(page);
                if (radios[i] == IDC_FROM_DOCUMENTATION) SetFocus(GetDlgItem(page, IDC_DOCUMENTATION_PASSKEY));
                if (radios[i] == IDC_OWN) SetFocus(GetDlgItem(page, IDC_OWN_PASSKEY));
            }
        break;
    case WM_NOTIFY:
        switch (((NMHDR *)lparam)->code)
        {
        case PSN_SETACTIVE:
            for (i = 0; i < ARRAYSIZE(radios); i++)
                CheckDlgButton(page, radios[i], i == (unsigned int)wizard->choice ? BST_CHECKED : BST_UNCHECKED);
            passkey_edits(page);
            buttons(page, PSWIZB_BACK | PSWIZB_NEXT);
            return TRUE;
        case PSN_WIZNEXT:
        {
            UINT edit_id = 0;

            for (i = 0; i < ARRAYSIZE(radios); i++)
                if (IsDlgButtonChecked(page, radios[i]) == BST_CHECKED) wizard->choice = (enum passkey_choice)i;
            wizard->passkey[0] = 0;
            if (wizard->choice == FROM_DOCUMENTATION) edit_id = IDC_DOCUMENTATION_PASSKEY;
            if (wizard->choice == OWN_PASSKEY) edit_id = IDC_OWN_PASSKEY;
            if (edit_id)
            {
                GetDlgItemTextW(page, edit_id, wizard->passkey, ARRAYSIZE(wizard->passkey));
                if (!wizard->passkey[0])
                {
                    warn(page, edit_id, STR_ENTER_PASSKEY, L"Enter the passkey for the Bluetooth device.");
                    SetWindowLongPtrW(page, DWLP_MSGRESULT, -1);
                    return TRUE;
                }
            }
            else if (wizard->choice == CHOOSE_FOR_ME)
            {
                /* Eight digits, as XP's advice asks (2123: 8 to 16). */
                srand(GetTickCount() ^ (GetCurrentProcessId() << 16));
                for (i = 0; i < 8; i++) wizard->passkey[i] = L'0' + rand() % 10;
                wizard->passkey[8] = 0;
            }
            return TRUE;
        }
        }
        break;
    }
    return FALSE;
}

static DWORD WINAPI pairing_thread(void *data)
{
    /* Not in MinGW's import library for bluetoothapis (on Windows it is
     * bthprops.cpl's, this file's): taken from Wine's bluetoothapis.dll. */
    typedef DWORD (WINAPI *authenticate_function)(HWND, HANDLE, BLUETOOTH_DEVICE_INFO *,
                                                  PBLUETOOTH_OOB_DATA_INFO, AUTHENTICATION_REQUIREMENTS);
    authenticate_function authenticate =
        (authenticate_function)(void *)GetProcAddress(GetModuleHandleW(L"bluetoothapis.dll"),
                                                      "BluetoothAuthenticateDeviceEx");
    BLUETOOTH_FIND_RADIO_PARAMS params = { sizeof(params) };
    struct pairing *pairing = data;
    BLUETOOTH_DEVICE_INFO info = pairing->device;
    HBLUETOOTH_RADIO_FIND find;
    HANDLE own = NULL;
    DWORD error;

    /* BlueZ forgets a device it found but did not pair 30 s after the search
     * (its TemporaryTimeout): one that is gone is looked for again. */
    if ((find = BluetoothFindFirstRadio(&params, &own)))
    {
        BluetoothFindRadioClose(find);
        if (BluetoothGetDeviceInfo(own, &info) != ERROR_SUCCESS)
        {
            BLUETOOTH_DEVICE_INFO *infos;

            find_devices(own, FIND_AGAIN_UNITS, &infos);
            HeapFree(GetProcessHeap(), 0, infos);
        }
        CloseHandle(own);
    }
    error = authenticate ? authenticate(NULL, NULL, &pairing->device, NULL, pairing->requirements)
                         : ERROR_CALL_NOT_IMPLEMENTED;

    PostMessageW(pairing->page, WM_PAIRED, error, 0);
    if (!error || error == ERROR_NO_MORE_ITEMS)
    {
        const GUID *services[4];
        UINT icon;

        if (services_of(group_of(pairing->device.ulClassofDevice, &icon), services))
            PostMessageW(pairing->page, WM_INSTALLED, install_device(&pairing->device), 0);
    }
    HeapFree(GetProcessHeap(), 0, pairing);
    return 0;
}

/* Called by Wine's Bluetooth API on a thread of its own when the device asks
 * for a PIN, a passkey or a comparison: the page answers or asks the user. */
static BOOL CALLBACK pairing_request(void *data, BLUETOOTH_AUTHENTICATION_CALLBACK_PARAMS *params)
{
    PostMessageW(data, WM_REQUEST, params->authenticationMethod, params->Numeric_Value);
    return TRUE;
}

/* A step of page 143: an arrow while it runs, a check when done, a cross when
 * it failed (Marlett's glyphs), nothing before. */
static void mark(HWND page, UINT id, WCHAR glyph)
{
    WCHAR text[2] = { glyph, 0 };

    SetDlgItemTextW(page, id, text);
}

static void stop_pairing(struct wizard *wizard)
{
    if (wizard->registration)
    {
        BluetoothUnregisterAuthentication(wizard->registration);
        wizard->registration = NULL;
    }
}

static void start_pairing(HWND page, struct wizard *wizard)
{
    struct pairing *pairing = HeapAlloc(GetProcessHeap(), 0, sizeof(*pairing));
    HANDLE thread = NULL;

    mark(page, IDC_MARK_CONNECT, '4');
    mark(page, IDC_MARK_PASSKEY, 0);
    mark(page, IDC_MARK_INSTALL, 0);
    SetDlgItemTextW(page, IDC_EXPLAIN, L"");
    show(page, IDC_MARK_PASSKEY, FALSE);
    show(page, IDC_PASSKEY_TEXT, FALSE);
    show(page, IDC_PASSKEY_LABEL, FALSE);
    show(page, IDC_PASSKEY, FALSE);
    show(page, IDC_TYPED_PASSKEY, FALSE);
    show(page, IDC_KEYBOARD_NOTE, FALSE);
    buttons(page, 0);
    wizard->pairing = TRUE;
    wizard->compared = FALSE;
    wizard->typing = FALSE;
    BluetoothRegisterForAuthenticationEx(&wizard->device, &wizard->registration, pairing_request, page);
    if (pairing)
    {
        pairing->page = page;
        pairing->device = wizard->device;
        pairing->requirements = wizard->choice == NO_PASSKEY ? MITMProtectionNotRequired : MITMProtectionRequired;
        if (!(thread = CreateThread(NULL, 0, pairing_thread, pairing, 0, NULL))) HeapFree(GetProcessHeap(), 0, pairing);
    }
    if (thread) CloseHandle(thread);
    else PostMessageW(page, WM_PAIRED, ERROR_NOT_ENOUGH_MEMORY, 0);
}

static void respond(struct wizard *wizard, BLUETOOTH_AUTHENTICATION_METHOD method, ULONG value, BOOL negative)
{
    BLUETOOTH_AUTHENTICATE_RESPONSE response;

    ZeroMemory(&response, sizeof(response));
    response.bthAddressRemote = wizard->device.Address;
    response.authMethod = method;
    response.negativeResponse = negative;
    if (method == BLUETOOTH_AUTHENTICATION_METHOD_LEGACY)
        response.pinInfo.pinLength = (UCHAR)WideCharToMultiByte(CP_ACP, 0, wizard->passkey, -1,
                                                                (char *)response.pinInfo.pin,
                                                                sizeof(response.pinInfo.pin), NULL, NULL);
    if (method == BLUETOOTH_AUTHENTICATION_METHOD_LEGACY && response.pinInfo.pinLength)
        response.pinInfo.pinLength--; /* WideCharToMultiByte counted the null */
    else if (method == BLUETOOTH_AUTHENTICATION_METHOD_PASSKEY)
        response.passkeyInfo.passkey = value;
    else
        response.numericCompInfo.NumericValue = value;
    BluetoothSendAuthenticationResponseEx(NULL, &response);
}

/* The passkey step of page 143 with TEXT beside its mark and, where there is
 * one, the passkey in XP's "Passkey:" row. */
static void passkey_step(HWND page, const WCHAR *text, const WCHAR *passkey)
{
    SetDlgItemTextW(page, IDC_PASSKEY_TEXT, text);
    if (passkey) SetDlgItemTextW(page, IDC_PASSKEY, passkey);
    show(page, IDC_MARK_PASSKEY, TRUE);
    show(page, IDC_PASSKEY_TEXT, TRUE);
    show(page, IDC_PASSKEY_LABEL, passkey != NULL);
    show(page, IDC_PASSKEY, passkey != NULL);
    mark(page, IDC_MARK_PASSKEY, '4');
}

/* What the device asks for while pairing:
 * - a comparison (Secure Simple Pairing): the device shows a six-digit number
 *   and asks whether this computer shows the same. XP knew only passkeys, so the
 *   number takes the passkey's place on the page, and the question is ours.
 * - a passkey to type on the device (a keyboard): XP's own lines.
 * - a PIN (Bluetooth 2.0): page 144's passkey goes at once; one chosen for the
 *   user or the user's own is shown, to be typed on the device as on XP.
 * - a passkey the device shows: our line, and an edit in the "Passkey:" row;
 *   Next sends it. */
static void request(HWND page, struct wizard *wizard, BLUETOOTH_AUTHENTICATION_METHOD method, ULONG value)
{
    WCHAR number[16], text[256], title[64];
    const WCHAR *name = wizard->device.szName[0] ? wizard->device.szName : L"the device";
    BOOL same;

    wsprintfW(number, L"%06lu", value);
    switch (method)
    {
    case BLUETOOTH_AUTHENTICATION_METHOD_NUMERIC_COMPARISON:
        passkey_step(page, L"Check that your device shows the same passkey, and confirm it there.", number);
        wsprintfW(text, L"Does %s show the passkey %s?", name, number);
        xp_string(STR_WIZARD, L"Add Bluetooth Device Wizard", title, ARRAYSIZE(title));
        same = MessageBoxW(GetParent(page), text, title, MB_YESNO | MB_ICONQUESTION) == IDYES;
        respond(wizard, method, value, !same);
        wizard->compared = TRUE;
        mark(page, IDC_MARK_PASSKEY, same ? 'a' : 'r');
        break;
    case BLUETOOTH_AUTHENTICATION_METHOD_PASSKEY_NOTIFICATION:
        passkey_step(page, L"Please enter the passkey on your Bluetooth device now.", number);
        show(page, IDC_KEYBOARD_NOTE, is_keyboard(wizard->device.ulClassofDevice));
        respond(wizard, method, value, FALSE);
        wizard->compared = TRUE;
        break;
    case BLUETOOTH_AUTHENTICATION_METHOD_LEGACY:
        if (wizard->choice == NO_PASSKEY)
        {
            /* The device wants a PIN after all: no, and the failure page sends
             * the user Back to choose one. */
            respond(wizard, method, 0, TRUE);
            break;
        }
        if (wizard->choice == FROM_DOCUMENTATION)
            passkey_step(page, L"Using the passkey from the device's documentation.", NULL);
        else
        {
            passkey_step(page, L"Please enter the passkey on your Bluetooth device now.", wizard->passkey);
            show(page, IDC_KEYBOARD_NOTE, is_keyboard(wizard->device.ulClassofDevice));
        }
        respond(wizard, method, 0, FALSE);
        wizard->compared = TRUE;
        break;
    case BLUETOOTH_AUTHENTICATION_METHOD_PASSKEY:
        wsprintfW(text, L"Type the passkey that %s shows, then click Next.", name);
        passkey_step(page, text, NULL);
        show(page, IDC_PASSKEY_LABEL, TRUE);
        SetDlgItemTextW(page, IDC_TYPED_PASSKEY, L"");
        show(page, IDC_TYPED_PASSKEY, TRUE);
        SetFocus(GetDlgItem(page, IDC_TYPED_PASSKEY));
        wizard->typing = TRUE;
        buttons(page, PSWIZB_NEXT);
        break;
    default:
        respond(wizard, method, 0, TRUE);
        break;
    }
}

/* Next while a typed passkey is asked for: it goes to the device, and the page
 * waits for the pairing's end. */
static BOOL send_typed_passkey(HWND page, struct wizard *wizard)
{
    WCHAR typed[16];

    GetDlgItemTextW(page, IDC_TYPED_PASSKEY, typed, ARRAYSIZE(typed));
    if (!typed[0])
    {
        warn(page, IDC_TYPED_PASSKEY, STR_ENTER_PASSKEY, L"Enter the passkey for the Bluetooth device.");
        return FALSE;
    }
    wizard->typing = FALSE;
    respond(wizard, BLUETOOTH_AUTHENTICATION_METHOD_PASSKEY, wcstoul(typed, NULL, 10), FALSE);
    show(page, IDC_TYPED_PASSKEY, FALSE);
    SetDlgItemTextW(page, IDC_PASSKEY, typed);
    show(page, IDC_PASSKEY, TRUE);
    wizard->compared = TRUE;
    buttons(page, 0);
    return TRUE;
}

static void paired(HWND page, struct wizard *wizard, DWORD error)
{
    WCHAR title[128];

    stop_pairing(wizard);
    wizard->pairing = FALSE;
    wizard->typing = FALSE;
    show(page, IDC_TYPED_PASSKEY, FALSE);
    /* Already paired (BlueZ's AlreadyExists) counts as added. */
    if (error == ERROR_NO_MORE_ITEMS) error = ERROR_SUCCESS;
    wizard->error = error;
    wizard->outcome = error ? FAILED : ADDED;
    mark(page, IDC_MARK_CONNECT, error ? 'r' : 'a');
    if (!error)
    {
        const GUID *services[4];
        UINT icon;

        wizard->added = TRUE;
        if (wizard->compared) mark(page, IDC_MARK_PASSKEY, 'a');
        xp_string(STR_HEAD_INSTALLING, L"Windows is installing your device.", title, ARRAYSIZE(title));
        PropSheet_SetHeaderTitle(GetParent(page), PropSheet_HwndToIndex(GetParent(page), page), title);
        /* Installing: the pairing thread connects the device's audio or input
         * profile and says so with WM_INSTALLED; a device without one is done. */
        if (services_of(group_of(wizard->device.ulClassofDevice, &icon), services))
        {
            mark(page, IDC_MARK_INSTALL, '4');
            return;
        }
        mark(page, IDC_MARK_INSTALL, 'a');
    }
    /* A moment to see the marks, then the last page. */
    SetTimer(page, TIMER_NEXT, 700, NULL);
}

/* The device is paired either way; a profile that did not connect (the
 * device went out of range) leaves a cross, and the device can be connected
 * later. */
static void installed(HWND page, DWORD error)
{
    mark(page, IDC_MARK_INSTALL, error ? 'r' : 'a');
    SetTimer(page, TIMER_NEXT, 700, NULL);
}

/* Page 143: pairing. */
static INT_PTR CALLBACK connecting_page(HWND page, UINT message, WPARAM wparam, LPARAM lparam)
{
    static const UINT marks[] = { IDC_MARK_CONNECT, IDC_MARK_PASSKEY, IDC_MARK_INSTALL };
    struct wizard *wizard = wizard_of(page, message, lparam);
    unsigned int i;

    switch (message)
    {
    case WM_INITDIALOG:
    {
        RECT rect;

        GetWindowRect(GetDlgItem(page, IDC_MARK_CONNECT), &rect);
        wizard->mark_font = CreateFontW(rect.bottom - rect.top, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                                        SYMBOL_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY,
                                        DEFAULT_PITCH, L"Marlett");
        for (i = 0; i < ARRAYSIZE(marks); i++)
        {
            HWND control = GetDlgItem(page, marks[i]);

            SetWindowLongW(control, GWL_STYLE, (GetWindowLongW(control, GWL_STYLE) & ~SS_TYPEMASK) | SS_CENTER);
            SendMessageW(control, WM_SETFONT, (WPARAM)wizard->mark_font, FALSE);
        }
        show(page, IDC_KEYBOARD_NOTE, FALSE);
        /* The "Passkey:" row takes a typed passkey in an edit of the
         * template's static's place. */
        GetWindowRect(GetDlgItem(page, IDC_PASSKEY), &rect);
        MapWindowPoints(NULL, page, (POINT *)&rect, 2);
        CreateWindowExW(WS_EX_CLIENTEDGE, L"Edit", L"", WS_CHILD | WS_TABSTOP | ES_NUMBER | ES_AUTOHSCROLL,
                        rect.left, rect.top, 84 * (rect.right - rect.left) / 200, rect.bottom - rect.top, page,
                        (HMENU)IDC_TYPED_PASSKEY, NULL, NULL);
        SendDlgItemMessageW(page, IDC_TYPED_PASSKEY, WM_SETFONT,
                            SendMessageW(page, WM_GETFONT, 0, 0), FALSE);
        SendDlgItemMessageW(page, IDC_TYPED_PASSKEY, EM_LIMITTEXT, 6, 0);
        return TRUE;
    }
    case WM_REQUEST:
        request(page, wizard, (BLUETOOTH_AUTHENTICATION_METHOD)wparam, (ULONG)lparam);
        return TRUE;
    case WM_PAIRED:
        paired(page, wizard, (DWORD)wparam);
        return TRUE;
    case WM_INSTALLED:
        installed(page, (DWORD)wparam);
        return TRUE;
    case WM_TIMER:
        if (wparam != TIMER_NEXT) break;
        KillTimer(page, TIMER_NEXT);
        buttons(page, PSWIZB_NEXT);
        PropSheet_PressButton(GetParent(page), PSBTN_NEXT);
        return TRUE;
    case WM_NOTIFY:
        switch (((NMHDR *)lparam)->code)
        {
        case PSN_SETACTIVE:
        {
            WCHAR title[128];

            xp_string(STR_HEAD_EXCHANGING, L"Windows is exchanging passkeys.", title, ARRAYSIZE(title));
            PropSheet_SetHeaderTitle(GetParent(page), PropSheet_HwndToIndex(GetParent(page), page), title);
            start_pairing(page, wizard);
            return TRUE;
        }
        case PSN_WIZNEXT:
            /* Next is on during pairing only while a typed passkey is asked for;
             * the page moves on by itself once paired. */
            if (wizard->typing)
            {
                send_typed_passkey(page, wizard);
                SetWindowLongPtrW(page, DWLP_MSGRESULT, -1);
                return TRUE;
            }
            break;
        case PSN_QUERYCANCEL:
            /* Wine's API cannot stop a pairing; the device's own timeout ends it. */
            stop_pairing(wizard);
            break;
        }
        break;
    case WM_DESTROY:
        stop_pairing(wizard);
        break;
    }
    return FALSE;
}

/* XP's explanations of a failed passkey exchange, for the errors Wine's BlueZ
 * driver gives (winebth.sys's bluez_dbus_error_to_ntstatus). */
static UINT failure_text(DWORD error)
{
    switch (error)
    {
    case ERROR_TIMEOUT:
    case ERROR_SEM_TIMEOUT:
        return STR_FAILED_TIMEOUT;
    case ERROR_ACCESS_DENIED:
        return STR_FAILED_REFUSED;
    case ERROR_DEVICE_NOT_CONNECTED:
    case ERROR_NOT_READY:
        return STR_FAILED_NO_ANSWER;
    case ERROR_OPERATION_ABORTED:
        return STR_FAILED_TERMINATED;
    }
    return STR_FAILED_EXCHANGE;
}

/* Page 140: completing. No COM ports here (no serial profiles); the discovery
 * hint only while the computer can be found. */
static INT_PTR CALLBACK completing_page(HWND page, UINT message, WPARAM wparam, LPARAM lparam)
{
    static const UINT com_ports[] = { 1066, 1072, 1060, 1067, 1059, IDC_LINK };
    struct wizard *wizard = wizard_of(page, message, lparam);
    unsigned int i;

    (void)wparam;
    switch (message)
    {
    case WM_INITDIALOG:
        set_title(page, wizard);
        for (i = 0; i < ARRAYSIZE(com_ports); i++) show(page, com_ports[i], FALSE);
        show(page, IDC_TO_CANCEL, FALSE);
        return TRUE;
    case WM_NOTIFY:
        switch (((NMHDR *)lparam)->code)
        {
        case PSN_SETACTIVE:
        {
            BOOL discoverable = radio && BluetoothIsDiscoverable(radio);
            WCHAR details[512];

            show(page, IDC_SUCCESS, wizard->outcome == ADDED);
            show(page, IDC_FAILURE, wizard->outcome == FAILED);
            show(page, IDC_WARNING, wizard->outcome == FAILED);
            show(page, IDC_CANCELLED, wizard->outcome == CANCELLED);
            show(page, IDC_DETAILS, wizard->outcome == FAILED);
            if (wizard->outcome == FAILED)
            {
                xp_string(failure_text(wizard->error), L"The passkey exchange failed.", details, ARRAYSIZE(details));
                SetDlgItemTextW(page, IDC_DETAILS, details);
            }
            show(page, IDC_DISCOVERY_NOTE, wizard->outcome == ADDED && discoverable);
            show(page, IDC_DISCOVERY, wizard->outcome == ADDED && discoverable);
            buttons(page, PSWIZB_FINISH | (wizard->outcome == FAILED ? PSWIZB_BACK : 0));
            EnableWindow(GetDlgItem(GetParent(page), IDCANCEL), FALSE);
            return TRUE;
        }
        case PSN_WIZBACK:
            /* Back to the passkey, to try again. */
            EnableWindow(GetDlgItem(GetParent(page), IDCANCEL), TRUE);
            SetWindowLongPtrW(page, DWLP_MSGRESULT, DLG_PASSKEY);
            return TRUE;
        case PSN_WIZFINISH:
            if (IsDlgButtonChecked(page, IDC_DISCOVERY) == BST_CHECKED && radio) BluetoothEnableDiscovery(radio, FALSE);
            return TRUE;
        }
        break;
    }
    return FALSE;
}

/* Returns whether a device was added, for the Devices tab to list it. */
static BOOL add_device_wizard(HWND owner)
{
    struct wizard wizard;
    HPROPSHEETPAGE pages[5];
    PROPSHEETHEADERW header;
    HBITMAP watermark, banner;
    WCHAR caption[64];

    ZeroMemory(&wizard, sizeof(wizard));
    xp_string(STR_WIZARD, L"Add Bluetooth Device Wizard", caption, ARRAYSIZE(caption));
    pages[0] = make_page(DLG_WELCOME, welcome_page, PSP_HIDEHEADER, 0, (LPARAM)&wizard, caption);
    pages[1] = make_page(DLG_SEARCH, search_page, 0, STR_HEAD_SEARCH, (LPARAM)&wizard, caption);
    pages[2] = make_page(DLG_PASSKEY, passkey_page, 0, STR_HEAD_PASSKEY, (LPARAM)&wizard, caption);
    pages[3] = make_page(DLG_CONNECTING, connecting_page, 0, STR_HEAD_EXCHANGING, (LPARAM)&wizard, caption);
    pages[4] = make_page(DLG_COMPLETING, completing_page, PSP_HIDEHEADER, 0, (LPARAM)&wizard, caption);
    watermark = LoadImageW(xp_res, MAKEINTRESOURCEW(BMP_WATERMARK), IMAGE_BITMAP, 0, 0, LR_CREATEDIBSECTION);
    banner = LoadImageW(xp_res, MAKEINTRESOURCEW(BMP_HEADER), IMAGE_BITMAP, 0, 0, LR_CREATEDIBSECTION);
    ZeroMemory(&header, sizeof(header));
    header.dwSize = sizeof(header);
    header.dwFlags = PSH_WIZARD97 | PSH_WATERMARK | PSH_HEADER | PSH_USEHBMWATERMARK | PSH_USEHBMHEADER |
                     PSH_USEHICON;
    header.hwndParent = owner;
    header.hInstance = self;
    header.hIcon = logo(16);
    header.pszCaption = caption;
    header.nPages = ARRAYSIZE(pages);
    header.phpage = pages;
    header.hbmWatermark = watermark;
    header.hbmHeader = banner;
    PropertySheetW(&header);
    if (watermark) DeleteObject(watermark);
    if (banner) DeleteObject(banner);
    HeapFree(GetProcessHeap(), 0, wizard.found);
    if (wizard.title_font) DeleteObject(wizard.title_font);
    if (wizard.mark_font) DeleteObject(wizard.mark_font);
    return wizard.added;
}

/* A device's Properties: XP's General page (138), where the name can be
 * changed (BluetoothUpdateDeviceRecord, Wine L0012: BlueZ's Alias), and its
 * Services page (139): the services Wine says are installed, each with a check
 * box; unchecking one disconnects it (BluetoothSetServiceState). */
#define DLG_GENERAL 138
#define DLG_SERVICES 139
#define IDC_SERVICES_LIST 1036
#define IDC_SERVICES_ANIMATION 1056
#define IDC_GENERAL_ICON 1041
#define IDC_GENERAL_NAME 1042
#define IDC_GENERAL_TYPE 1038
#define IDC_GENERAL_ADDRESS 1049
#define IDC_GENERAL_LAST 1052
#define IDC_GENERAL_CONNECTION 1051
#define STR_UNKNOWN 1018
#define STR_PROPERTIES 1025
#define STR_NOT_CONNECTED 144
#define STR_DATE_AT_TIME 2064

/* XP's names of the classes of device (strings 2001-2044), by major and minor class. */
static UINT device_type(ULONG cod)
{
    static const UINT computers[] = { 2029, 2030, 2031, 2032, 2033, 2034, 2035 };
    static const UINT phones[] = { 2036, 2037, 2038, 2039, 2040 };
    static const UINT audio[] = { 2041, 2042, 2043, 0, 2001, 2002, 2003, 2004, 2005, 2006, 2007, 2008, 2009, 2010,
                                  2011, 2012, 2013, 0, 2014 };
    static const UINT pointing[] = { 2017, 2018, 2019, 2020, 2021 };
    UINT major = (cod >> 8) & 0x1f, minor = (cod >> 2) & 0x3f;

    switch (major)
    {
    case 0: return 2028;
    case 1: return minor < ARRAYSIZE(computers) ? computers[minor] : 2029;
    case 2: return minor < ARRAYSIZE(phones) ? phones[minor] : 2036;
    case 3: return 2026;
    case 4: return minor < ARRAYSIZE(audio) && audio[minor] ? audio[minor] : 2041;
    case 5:
        if ((minor >> 4) == 1) return 2015;
        if ((minor >> 4) == 2) return 2016;
        return (minor & 0xf) < ARRAYSIZE(pointing) ? pointing[minor & 0xf] : 2017;
    case 6:
        if (minor & 0x20) return 2025;
        if (minor & 0x10) return 2024;
        if (minor & 0x08) return 2023;
        if (minor & 0x04) return 2022;
        return 2027;
    }
    return 2027;
}

static BOOL known_time(const SYSTEMTIME *time)
{
    return time->wYear >= 1601;
}

/* "Last connected": when Wine says, or now for a device connected now (Wine
 * keeps no time of a device's last connection); else Unknown. Wine's times are
 * UTC, as Windows'. */
static void last_connected(const BLUETOOTH_DEVICE_INFO *info, WCHAR *text, int chars)
{
    SYSTEMTIME now, local;
    const SYSTEMTIME *when = NULL;
    WCHAR format[32], date[64], clock[64];
    const DWORD_PTR args[] = { (DWORD_PTR)date, (DWORD_PTR)clock };

    if (known_time(&info->stLastUsed)) when = &info->stLastUsed;
    else if (info->fConnected)
    {
        GetSystemTime(&now);
        when = &now;
    }
    if (!when || !SystemTimeToTzSpecificLocalTime(NULL, when, &local) ||
        !GetDateFormatW(LOCALE_USER_DEFAULT, DATE_SHORTDATE, &local, NULL, date, ARRAYSIZE(date)) ||
        !GetTimeFormatW(LOCALE_USER_DEFAULT, TIME_NOSECONDS, &local, NULL, clock, ARRAYSIZE(clock)))
    {
        xp_string(STR_UNKNOWN, L"Unknown", text, chars);
        return;
    }
    xp_string(STR_DATE_AT_TIME, L"%1 at %2", format, ARRAYSIZE(format));
    if (!FormatMessageW(FORMAT_MESSAGE_FROM_STRING | FORMAT_MESSAGE_ARGUMENT_ARRAY, format, 0, 0, text, chars,
                        (va_list *)args))
        wsprintfW(text, L"%s %s", date, clock);
}

typedef DWORD (WINAPI *update_record_function)(const BLUETOOTH_DEVICE_INFO *);
typedef DWORD (WINAPI *installed_services_function)(HANDLE, const BLUETOOTH_DEVICE_INFO *, DWORD *, GUID *);
typedef DWORD (WINAPI *service_state_function)(HANDLE, const BLUETOOTH_DEVICE_INFO *, const GUID *, DWORD);

static FARPROC bluetooth_function(const char *name)
{
    return GetProcAddress(GetModuleHandleW(L"bluetoothapis.dll"), name);
}

/* An error from Wine's Bluetooth API, in the system's words, on the sheet. */
static void show_error(HWND page, DWORD error)
{
    WCHAR caption[BLUETOOTH_MAX_NAME_SIZE + 64], text[512];

    GetWindowTextW(GetParent(page), caption, ARRAYSIZE(caption));
    if (!FormatMessageW(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, NULL, error, 0, text,
                        ARRAYSIZE(text), NULL))
        wsprintfW(text, L"Error %lu", error);
    MessageBoxW(page, text, caption, MB_OK | MB_ICONERROR);
}

/* The new name: BlueZ takes it, then Wine hears of it. An empty name gives the
 * device its own name back, which only Wine can say: wait up to 2 s for it. */
static BOOL rename_device(HWND page, struct entry *entry)
{
    update_record_function update = (update_record_function)(void *)bluetooth_function("BluetoothUpdateDeviceRecord");
    BLUETOOTH_DEVICE_INFO info = entry->info;
    WCHAR name[BLUETOOTH_MAX_NAME_SIZE];
    DWORD error;
    int i;

    GetDlgItemTextW(page, IDC_GENERAL_NAME, name, ARRAYSIZE(name));
    if (!update || !lstrcmpW(name, entry->text)) return TRUE;
    lstrcpynW(info.szName, name, ARRAYSIZE(info.szName));
    if ((error = update(&info)))
    {
        show_error(page, error);
        return FALSE;
    }
    for (i = 0; i < 20; i++)
    {
        BLUETOOTH_DEVICE_INFO now = entry->info;

        if (BluetoothGetDeviceInfo(radio, &now) == ERROR_SUCCESS && lstrcmpW(now.szName, entry->text) &&
            (!name[0] || !lstrcmpW(now.szName, name)))
        {
            lstrcpynW(info.szName, now.szName, ARRAYSIZE(info.szName));
            break;
        }
        Sleep(100);
    }
    if (!info.szName[0]) return TRUE;
    lstrcpynW(entry->text, info.szName, ARRAYSIZE(entry->text));
    lstrcpynW(entry->info.szName, info.szName, ARRAYSIZE(entry->info.szName));
    SetDlgItemTextW(page, IDC_GENERAL_NAME, entry->text);
    return TRUE;
}

static INT_PTR CALLBACK general_page(HWND page, UINT message, WPARAM wparam, LPARAM lparam)
{
    struct entry *entry = (struct entry *)GetWindowLongPtrW(page, DWLP_USER);
    WCHAR text[128];
    const BYTE *rgb;

    switch (message)
    {
    case WM_INITDIALOG:
        entry = (struct entry *)((PROPSHEETPAGEW *)lparam)->lParam;
        SetWindowLongPtrW(page, DWLP_USER, (LONG_PTR)entry);
        /* The entry's icon belongs to the list: the page gets its own. */
        SendDlgItemMessageW(page, IDC_GENERAL_ICON, STM_SETICON, (WPARAM)CopyIcon(entry->icon), 0);
        SetDlgItemTextW(page, IDC_GENERAL_NAME, entry->text);
        SendDlgItemMessageW(page, IDC_GENERAL_NAME, EM_LIMITTEXT, BLUETOOTH_MAX_NAME_SIZE - 1, 0);
        /* Without Wine's BluetoothUpdateDeviceRecord the name cannot change. */
        if (!bluetooth_function("BluetoothUpdateDeviceRecord"))
            SendDlgItemMessageW(page, IDC_GENERAL_NAME, EM_SETREADONLY, TRUE, 0);
        xp_string(device_type(entry->info.ulClassofDevice), L"Unclassified Device", text, ARRAYSIZE(text));
        SetDlgItemTextW(page, IDC_GENERAL_TYPE, text);
        rgb = entry->info.Address.rgBytes;
        wsprintfW(text, L"%02x:%02x:%02x:%02x:%02x:%02x", rgb[5], rgb[4], rgb[3], rgb[2], rgb[1], rgb[0]);
        SetDlgItemTextW(page, IDC_GENERAL_ADDRESS, text);
        last_connected(&entry->info, text, ARRAYSIZE(text));
        SetDlgItemTextW(page, IDC_GENERAL_LAST, text);
        if (entry->info.fConnected) xp_string(STR_CONNECTED, L"Connected", text, ARRAYSIZE(text));
        else xp_string(STR_NOT_CONNECTED, L"Not connected", text, ARRAYSIZE(text));
        SetDlgItemTextW(page, IDC_GENERAL_CONNECTION, text);
        return TRUE;
    case WM_COMMAND:
        if (LOWORD(wparam) == IDC_GENERAL_NAME && HIWORD(wparam) == EN_CHANGE)
            PropSheet_Changed(GetParent(page), page);
        break;
    case WM_NOTIFY:
        if (((NMHDR *)lparam)->code == PSN_APPLY && entry)
        {
            SetWindowLongPtrW(page, DWLP_MSGRESULT, rename_device(page, entry) ? PSNRET_NOERROR : PSNRET_INVALID);
            return TRUE;
        }
        break;
    case WM_DESTROY:
        DestroyIcon((HICON)SendDlgItemMessageW(page, IDC_GENERAL_ICON, STM_GETICON, 0, 0));
        break;
    }
    return FALSE;
}

/* The names of the services Wine reports as installed (bluetoothapis' list),
 * by their 16-bit UUIDs: XP named each from the device's own SDP record, which
 * BlueZ does not pass on. The wording is Windows'. */
static void service_name(const GUID *service, WCHAR *text, int chars)
{
    static const struct { USHORT uuid; const WCHAR *name; } names[] = {
        { 0x1108, L"Headset" },
        { 0x110a, L"Audio Source" },
        { 0x110b, L"Audio Sink" },
        { 0x110c, L"Remote Control Target" },
        { 0x110e, L"Remote Control" },
        { 0x110f, L"Remote Control" },
        { 0x1115, L"Personal Area Network User (PANU)" },
        { 0x1116, L"Network Access Point (NAP)" },
        { 0x1117, L"Group Ad-hoc Network (GN)" },
        { 0x111e, L"Handsfree Telephony" },
        { 0x1124, L"Drivers for keyboard, mice, etc. (HID)" },
    };
    int i;

    for (i = 0; i < (int)ARRAYSIZE(names); i++)
        if (service->Data1 == names[i].uuid)
        {
            lstrcpynW(text, names[i].name, chars);
            return;
        }
    wsprintfW(text, L"{%08lX-%04X-%04X-%02X%02X-%02X%02X%02X%02X%02X%02X}", service->Data1, service->Data2,
              service->Data3, service->Data4[0], service->Data4[1], service->Data4[2], service->Data4[3],
              service->Data4[4], service->Data4[5], service->Data4[6], service->Data4[7]);
}

struct services
{
    const struct entry *entry;
    GUID guids[32];
    BOOL enabled[32]; /* as last applied */
    DWORD row[32];    /* the service whose row this one shares: two UUIDs of one name (AVRCP's) are one row */
    DWORD count;
    BOOL filling;
};

static void fill_services(HWND page, struct services *services)
{
    installed_services_function enumerate =
        (installed_services_function)(void *)bluetooth_function("BluetoothEnumerateInstalledServices");
    HWND list = GetDlgItem(page, IDC_SERVICES_LIST);
    LVCOLUMNW column = { 0 };
    RECT rect;
    DWORD i;

    /* XP's template has an icon view; the services are one column of check boxes. */
    SetWindowLongW(list, GWL_STYLE, (GetWindowLongW(list, GWL_STYLE) & ~LVS_TYPEMASK) | LVS_REPORT |
                   LVS_NOCOLUMNHEADER | LVS_SINGLESEL);
    SendMessageW(list, LVM_SETEXTENDEDLISTVIEWSTYLE, LVS_EX_CHECKBOXES | LVS_EX_FULLROWSELECT,
                 LVS_EX_CHECKBOXES | LVS_EX_FULLROWSELECT);
    GetClientRect(list, &rect);
    column.mask = LVCF_WIDTH;
    column.cx = rect.right - GetSystemMetrics(SM_CXVSCROLL);
    SendMessageW(list, LVM_INSERTCOLUMNW, 0, (LPARAM)&column);

    services->count = ARRAYSIZE(services->guids);
    if (!enumerate || enumerate(radio, &services->entry->info, &services->count, services->guids) != ERROR_SUCCESS)
        services->count = 0;
    services->filling = TRUE;
    for (i = 0; i < services->count; i++)
    {
        LVITEMW item = { 0 };
        LVFINDINFOW find = { 0 };
        WCHAR name[64];
        int row;

        service_name(&services->guids[i], name, ARRAYSIZE(name));
        services->enabled[i] = TRUE;
        services->row[i] = i;
        find.flags = LVFI_STRING;
        find.psz = name;
        if ((row = (int)SendMessageW(list, LVM_FINDITEMW, -1, (LPARAM)&find)) >= 0)
        {
            item.mask = LVIF_PARAM;
            item.iItem = row;
            if (SendMessageW(list, LVM_GETITEMW, 0, (LPARAM)&item)) services->row[i] = (DWORD)item.lParam;
            continue;
        }
        item.mask = LVIF_TEXT | LVIF_PARAM;
        item.iItem = i;
        item.pszText = name;
        item.lParam = i;
        /* XP's list sorts its items: each keeps its service's index. */
        ListView_SetCheckState(list, (int)SendMessageW(list, LVM_INSERTITEMW, 0, (LPARAM)&item), TRUE);
    }
    services->filling = FALSE;
}

/* Each changed check box: the service connected or disconnected now, which
 * takes BlueZ a few seconds for a device in range. */
static BOOL apply_services(HWND page, struct services *services)
{
    service_state_function set_state =
        (service_state_function)(void *)bluetooth_function("BluetoothSetServiceState");
    HWND list = GetDlgItem(page, IDC_SERVICES_LIST);
    HCURSOR cursor = SetCursor(LoadCursorW(NULL, IDC_WAIT));
    BOOL ok = TRUE;
    int rows = (int)SendMessageW(list, LVM_GETITEMCOUNT, 0, 0), position;
    DWORD i, error;

    for (position = 0; position < rows && ok && set_state; position++)
    {
        LVITEMW item = { 0 };
        BOOL checked = ListView_GetCheckState(list, position) != 0;

        item.mask = LVIF_PARAM;
        item.iItem = position;
        if (!SendMessageW(list, LVM_GETITEMW, 0, (LPARAM)&item)) continue;
        /* Every service of the row. */
        for (i = 0; i < services->count; i++)
        {
            if (services->row[i] != (DWORD)item.lParam || checked == services->enabled[i]) continue;
            error = set_state(NULL, &services->entry->info, &services->guids[i],
                              checked ? BLUETOOTH_SERVICE_ENABLE : BLUETOOTH_SERVICE_DISABLE);
            if (error)
            {
                SetCursor(cursor);
                show_error(page, error);
                ok = FALSE;
                break;
            }
            services->enabled[i] = checked;
        }
    }
    SetCursor(cursor);
    return ok;
}

static INT_PTR CALLBACK services_page(HWND page, UINT message, WPARAM wparam, LPARAM lparam)
{
    struct services *services = (struct services *)GetWindowLongPtrW(page, DWLP_USER);
    NMHDR *header;

    (void)wparam;
    switch (message)
    {
    case WM_INITDIALOG:
        services = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*services));
        SetWindowLongPtrW(page, DWLP_USER, (LONG_PTR)services);
        /* XP played it while it read the device's records; Wine answers at once. */
        ShowWindow(GetDlgItem(page, IDC_SERVICES_ANIMATION), SW_HIDE);
        /* XP's help topics behind the link are not here. */
        ShowWindow(GetDlgItem(page, IDC_LINK), SW_HIDE);
        if (!services) return TRUE;
        services->entry = (const struct entry *)((PROPSHEETPAGEW *)lparam)->lParam;
        fill_services(page, services);
        return TRUE;
    case WM_NOTIFY:
        header = (NMHDR *)lparam;
        if (!services) break;
        if (header->idFrom == IDC_SERVICES_LIST && header->code == LVN_ITEMCHANGED && !services->filling &&
            (((NMLISTVIEW *)lparam)->uChanged & LVIF_STATE) &&
            ((((NMLISTVIEW *)lparam)->uNewState ^ ((NMLISTVIEW *)lparam)->uOldState) & LVIS_STATEIMAGEMASK))
            PropSheet_Changed(GetParent(page), page);
        else if (header->code == PSN_APPLY)
        {
            SetWindowLongPtrW(page, DWLP_MSGRESULT, apply_services(page, services) ? PSNRET_NOERROR : PSNRET_INVALID);
            return TRUE;
        }
        break;
    case WM_DESTROY:
        HeapFree(GetProcessHeap(), 0, services);
        SetWindowLongPtrW(page, DWLP_USER, 0);
        break;
    }
    return FALSE;
}

static void device_properties(HWND page, struct devices *devices)
{
    struct entry *entry = selected(devices);
    HPROPSHEETPAGE pages[2];
    PROPSHEETHEADERW header;
    WCHAR format[64], caption[BLUETOOTH_MAX_NAME_SIZE + 64];

    if (!entry) return;
    pages[0] = make_page(DLG_GENERAL, general_page, 0, 0, (LPARAM)entry, NULL);
    pages[1] = make_page(DLG_SERVICES, services_page, 0, 0, (LPARAM)entry, NULL);
    xp_string(STR_PROPERTIES, L"%s Properties", format, ARRAYSIZE(format));
    wsprintfW(caption, format, entry->text);
    ZeroMemory(&header, sizeof(header));
    header.dwSize = sizeof(header);
    header.dwFlags = PSH_NOCONTEXTHELP;
    header.hwndParent = GetParent(page);
    header.hInstance = self;
    header.pszCaption = caption;
    header.nPages = ARRAYSIZE(pages);
    header.phpage = pages;
    PropertySheetW(&header);
    /* A new name shows in the list at once (the General page changed the entry). */
    InvalidateRect(devices->list, NULL, TRUE);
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
    case WM_DRAWITEM:
        return devices && list_message(devices, message, wparam, lparam);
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
        else if (LOWORD(wparam) == IDC_LIST && HIWORD(wparam) == LBN_DBLCLK) device_properties(page, devices);
        else if (LOWORD(wparam) == IDC_PROPERTIES) device_properties(page, devices);
        else if (LOWORD(wparam) == IDC_REMOVE) remove_device(page, devices);
        else if (LOWORD(wparam) == IDC_ADD && add_device_wizard(GetParent(page)))
        {
            fill_list(devices);
            update_buttons(page, devices);
        }
        break;
    case WM_DESTROY:
        if (!devices) break;
        free_entries(devices);
        if (devices->bold) DeleteObject(devices->bold);
        if (devices->font) DeleteObject(devices->font);
        HeapFree(GetProcessHeap(), 0, devices);
        SetWindowLongPtrW(page, DWLP_USER, 0);
        break;
    }
    return FALSE;
}

/* xptray shows the Bluetooth icon (task 8): it reads the settings again. */
static void tell_tray(void)
{
    HWND tray = FindWindowW(L"XPTrayHelper", NULL);

    if (tray) PostMessageW(tray, RegisterWindowMessageW(L"win4wine-bluetooth-settings"), 0, 0);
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
    tell_tray();
    if (failed)
    {
        xp_string(STR_NAME, L"Bluetooth Devices", title, ARRAYSIZE(title));
        MessageBoxW(page, message, title, MB_OK | MB_ICONWARNING);
    }
    return !failed;
}

/* XP's template gives its check boxes the width XP's font needs; in Wine's the
 * text is a little wider, and Wine wraps it out of sight ("Alert me when a new
 * Bluetooth device wants to"). Widen a box that is too narrow, up to RIGHT
 * (dialog units: the group box's inner edge or the page's margin). */
static void fit_check_box(HWND page, UINT id, int right)
{
    HWND box = GetDlgItem(page, id);
    WCHAR text[128], plain[128];
    RECT rect, limit = { 0, 0, right, 0 };
    SIZE size;
    HFONT old;
    HDC dc;
    int i, j, needed;

    if (!box || !GetWindowTextW(box, text, ARRAYSIZE(text))) return;
    for (i = j = 0; text[i]; i++)
        if (text[i] != '&' || text[i + 1] == '&') plain[j++] = text[i];
    plain[j] = 0;
    dc = GetDC(box);
    old = SelectObject(dc, (HFONT)SendMessageW(box, WM_GETFONT, 0, 0));
    GetTextExtentPoint32W(dc, plain, j, &size);
    SelectObject(dc, old);
    ReleaseDC(box, dc);
    GetWindowRect(box, &rect);
    MapWindowPoints(NULL, page, (POINT *)&rect, 2);
    MapDialogRect(page, &limit);
    /* The box, the gap after it and a little to spare. */
    needed = GetSystemMetrics(SM_CXMENUCHECK) + 6 + size.cx;
    if (rect.right - rect.left >= needed) return;
    SetWindowPos(box, NULL, 0, 0, min(needed, limit.right - rect.left), rect.bottom - rect.top,
                 SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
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
        /* Inside the group boxes up to 217 dialog units; below them the page's margin, 220. */
        fit_check_box(page, IDC_DISCOVERY, 217);
        fit_check_box(page, IDC_CONNECT, 217);
        fit_check_box(page, IDC_ALERT, 217);
        fit_check_box(page, IDC_TRAY, 220);
        fit_check_box(page, IDC_RADIO_OFF, 220);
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

/* A page from XP's template; a wizard page's header title from XP's strings
 * (the page keeps a copy). */
static HPROPSHEETPAGE make_page(UINT template, DLGPROC procedure, DWORD flags, UINT title, LPARAM data,
                                const WCHAR *caption)
{
    PROPSHEETPAGEW page;
    WCHAR text[256];

    ZeroMemory(&page, sizeof(page));
    page.dwSize = sizeof(page);
    page.dwFlags = flags;
    page.hInstance = xp_res;
    page.pszTemplate = MAKEINTRESOURCEW(template);
    page.pfnDlgProc = procedure;
    page.lParam = data;
    /* XP's wizard templates have no caption: each page carries the wizard's. */
    if (caption)
    {
        page.dwFlags |= PSP_USETITLE;
        page.pszTitle = caption;
    }
    if (title)
    {
        xp_string(title, L"", text, ARRAYSIZE(text));
        page.dwFlags |= PSP_USEHEADERTITLE;
        page.pszHeaderTitle = text;
    }
    return CreatePropertySheetPageW(&page);
}

/* What both the sheet and the wizard on its own need; FALSE without XP's file. */
static BOOL prepare(HWND owner)
{
    INITCOMMONCONTROLSEX controls = { sizeof(controls), ICC_WIN95_CLASSES | ICC_LINK_CLASS };
    WCHAR text[256], caption[64];

    InitCommonControlsEx(&controls);
    load_xp_files();
    if (!xp_res)
    {
        MessageBoxW(owner, L"Bluetooth Devices needs xpsp2res.dll from the Windows XP CD.", L"Bluetooth Devices",
                    MB_OK | MB_ICONERROR);
        return FALSE;
    }
    if (!open_radio())
    {
        xp_string(STR_NO_RADIO, L"The Bluetooth radio is not currently plugged in.", text, ARRAYSIZE(text));
        xp_string(STR_NAME, L"Bluetooth Devices", caption, ARRAYSIZE(caption));
        MessageBoxW(owner, text, caption, MB_OK | MB_ICONINFORMATION);
    }
    return TRUE;
}

static void close_radio(void)
{
    if (radio)
    {
        CloseHandle(radio);
        radio = NULL;
    }
}

/* The sheet, on page START (0 Devices, 1 Options). */
static void show_sheet(HWND owner, UINT start)
{
    HPROPSHEETPAGE pages[2];
    PROPSHEETHEADERW header;
    WCHAR caption[64];

    if (!prepare(owner)) return;
    pages[0] = make_page(DLG_DEVICES, devices_page, 0, 0, 0, NULL);
    pages[1] = make_page(DLG_OPTIONS, options_page, 0, 0, 0, NULL);
    xp_string(STR_NAME, L"Bluetooth Devices", caption, ARRAYSIZE(caption));
    ZeroMemory(&header, sizeof(header));
    header.dwSize = sizeof(header);
    header.dwFlags = PSH_NOCONTEXTHELP | PSH_USEHICON;
    header.hwndParent = owner;
    header.hInstance = self;
    header.hIcon = logo(16);
    header.pszCaption = caption;
    header.nPages = ARRAYSIZE(pages);
    header.nStartPage = start < ARRAYSIZE(pages) ? start : 0;
    header.phpage = pages;
    PropertySheetW(&header);
    close_radio();
}

/* The notification area's "Add a Bluetooth Device": the wizard on its own, as
 * on XP; without a radio only XP's message. */
static void wizard_alone(HWND owner)
{
    if (!prepare(owner)) return;
    if (radio) add_device_wizard(owner);
    close_radio();
}

/* control.exe's window is hidden: then the sheet goes without an owner, and a
 * window of its own gets a taskbar button (Control Panel's window stays the
 * owner). */
static HWND owner_of(HWND window)
{
    return window && IsWindowVisible(window) ? window : NULL;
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
        show_sheet(owner_of(window), 0);
        return 0;
    case CPL_STARTWPARMSW:
    {
        /* control bthprops.cpl,,add (the wizard on its own) or ,,1 (the
         * Options page), as the notification area's menu starts it. */
        const WCHAR *parameters = (const WCHAR *)second;

        if (parameters && !lstrcmpiW(parameters, L"add")) wizard_alone(owner_of(window));
        else show_sheet(owner_of(window),
                        parameters && *parameters >= '0' && *parameters <= '9' ? *parameters - '0' : 0);
        return TRUE;
    }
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
