/* The Compatibility tab in the Properties of a program and of a shortcut to one, in
 * place of XP's: settings for one program (plans/compatibility-tab.md, task 3). They
 * are the version of Windows that the program finds, from Windows 95 to 11, a window
 * that is its screen (Wine patch L0022), no visual styles (L0024), drawing without
 * Direct3D (L0025), one processor (L0019) and emulated instructions (L0021).
 *
 * A property sheet handler (IShellExtInit and IShellPropSheetExt) that XP's own
 * shell32 loads from HKCR\exefile and lnkfile (w4w extras registers it). It
 * keeps the settings in HKCU\Software\win4wine\Compatibility, as words in a
 * value named by the program's full path, the form of Windows'
 * AppCompatFlags\Layers. Wine's ntdll reads both when the program starts (Wine
 * patches L0017 and L0018). What Layers has of them, from XP's tab or a program that
 * wrote it, is shown too, and is taken out there when this page saves, so that
 * what the page shows is what counts. Words that it does not know are kept. */
#ifndef UNICODE
#define UNICODE
#endif
#define WIN32_LEAN_AND_MEAN
#define COBJMACROS
#include <windows.h>
#include <shellapi.h>
#include <initguid.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <commctrl.h>
#include <prsht.h>
#include <cpuid.h>
#include <stdlib.h>
#include <wchar.h>

#include "lunaticcompat.h"

#define SETTINGS L"Software\\win4wine\\Compatibility"
#define LAYERS L"Software\\Microsoft\\Windows NT\\CurrentVersion\\AppCompatFlags\\Layers"
#define ONE_CPU L"ONECPU"
#define NEW_CPU L"CPU=v2"
#define NO_THEMES L"DISABLETHEMES" /* Windows' own word */
#define SOFT_DRAW L"SOFTDRAW"
#define DESKTOP L"DESKTOP=" /* and the size, 640x480 */
/* LunaticOS's own programs, which have no page. Most are linux-launch.exe, one for each
 * Linux program: a version or emulated instructions do nothing for that one, but it would
 * inherit the one processor, and an own screen would be an empty desktop. */
#define OWN_FOLDER L"C:\\xp\\"
#define WORDS 256 /* ntdll reads this many characters of a value */

/* w4w/internal/extras registers it. */
DEFINE_GUID(CLSID_LunaticCompat, 0x5a0c6b1e, 0x7d42, 0x4c39, 0x9e, 0x11, 0x3b, 0x8f, 0x6d, 0x20, 0xc4, 0x57);

static const struct { const WCHAR *word, *name; } versions[] =
{
    {L"WIN95", L"Windows 95"},
    {L"WIN98", L"Windows 98 / Windows Me"},
    {L"NT4SP5", L"Windows NT 4.0"},
    {L"WIN2000", L"Windows 2000"},
    {L"VISTARTM", L"Windows Vista"},
    {L"WIN7RTM", L"Windows 7"},
    {L"WIN8RTM", L"Windows 8"},
    {L"WIN10RTM", L"Windows 10"},
    {L"WIN11RTM", L"Windows 11"},
};
#define VERSIONS (int)(sizeof(versions) / sizeof(*versions))
#define FIRST_CHOICE 7 /* Windows 10, what programs that refuse XP mostly want */

/* The sizes offered for a program's own screen, where the window fits beside the taskbar
 * (800x600 does not on a screen of 1024x600); another one in the settings is offered too. */
static const WCHAR *const sizes[] = {L"640x480", L"800x600"};
#define SIZES (int)(sizeof(sizes) / sizeof(*sizes))

static HINSTANCE module;
static LONG references;

struct page
{
    IShellExtInit init;
    IShellPropSheetExt sheet;
    LONG references;
    WCHAR program[MAX_PATH]; /* empty: no page */
};

static struct page *from_init(IShellExtInit *iface)
{
    return CONTAINING_RECORD(iface, struct page, init);
}

static struct page *from_sheet(IShellPropSheetExt *iface)
{
    return CONTAINING_RECORD(iface, struct page, sheet);
}

/* Which version a word names, or -1. */
static int find_version(const WCHAR *word)
{
    int i;
    for (i = 0; i < VERSIONS; i++)
        if (!lstrcmpiW(word, versions[i].word)) return i;
    return -1;
}

static void add_word(WCHAR *text, const WCHAR *word)
{
    if (!word[0]) return;
    if (text[0]) wcscat(text, L" ");
    wcscat(text, word);
}

struct settings
{
    int version; /* -1: none */
    BOOL one_cpu;
    BOOL new_cpu;
    BOOL no_themes;
    BOOL soft_draw;
    WCHAR size[16]; /* of its own screen; empty: none */
};

/* What a key has for the program, and its other words in rest, if not NULL. */
static struct settings read_words(const WCHAR *key_name, const WCHAR *program, WCHAR *rest)
{
    struct settings settings = {-1, FALSE, FALSE, FALSE, FALSE, L""};
    WCHAR text[WORDS + 1], *word;
    DWORD size = WORDS * sizeof(WCHAR), type;
    int found;
    LSTATUS status;
    HKEY key;

    if (rest) rest[0] = 0;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, key_name, 0, KEY_QUERY_VALUE | KEY_WOW64_64KEY, &key)) return settings;
    status = RegQueryValueExW(key, program, NULL, &type, (BYTE *)text, &size);
    RegCloseKey(key);
    if (status || type != REG_SZ) return settings;
    text[size / sizeof(WCHAR)] = 0;
    for (word = wcstok(text, L" \t"); word; word = wcstok(NULL, L" \t"))
    {
        if ((found = find_version(word)) >= 0)
        {
            if (settings.version < 0) settings.version = found;
        }
        else if (!lstrcmpiW(word, ONE_CPU)) settings.one_cpu = TRUE;
        else if (!lstrcmpiW(word, NEW_CPU)) settings.new_cpu = TRUE;
        else if (!lstrcmpiW(word, NO_THEMES)) settings.no_themes = TRUE;
        else if (!lstrcmpiW(word, SOFT_DRAW)) settings.soft_draw = TRUE;
        else if (!StrCmpNIW(word, DESKTOP, wcslen(DESKTOP)))
        {
            /* the last one counts, as in ntdll */
            lstrcpynW(settings.size, word + wcslen(DESKTOP), sizeof(settings.size) / sizeof(WCHAR));
        }
        else if (rest)
        {
            add_word(rest, word);
        }
    }
    return settings;
}

/* Give the program these settings in a key, beside its other words. */
static BOOL write_words(const WCHAR *key_name, const WCHAR *program, struct settings settings)
{
    WCHAR rest[WORDS + 1], text[WORDS + 32] = L"";
    LSTATUS status;
    HKEY key;

    read_words(key_name, program, rest);
    if (settings.version >= 0) add_word(text, versions[settings.version].word);
    if (settings.size[0])
    {
        add_word(text, DESKTOP);
        wcscat(text, settings.size);
    }
    if (settings.no_themes) add_word(text, NO_THEMES);
    if (settings.soft_draw) add_word(text, SOFT_DRAW);
    if (settings.one_cpu) add_word(text, ONE_CPU);
    if (settings.new_cpu) add_word(text, NEW_CPU);
    add_word(text, rest);
    if (RegCreateKeyExW(HKEY_CURRENT_USER, key_name, 0, NULL, 0, KEY_SET_VALUE | KEY_WOW64_64KEY, NULL, &key, NULL))
        return FALSE;
    if (text[0])
        status = RegSetValueExW(key, program, 0, REG_SZ, (const BYTE *)text, (wcslen(text) + 1) * sizeof(WCHAR));
    else if ((status = RegDeleteValueW(key, program)) == ERROR_FILE_NOT_FOUND)
        status = ERROR_SUCCESS;
    RegCloseKey(key);
    return !status;
}

/* As ntdll does: ours first, then Windows'. */
static struct settings read_settings(const WCHAR *program)
{
    struct settings ours = read_words(SETTINGS, program, NULL), layers = read_words(LAYERS, program, NULL);

    if (ours.version < 0) ours.version = layers.version;
    ours.one_cpu |= layers.one_cpu;
    ours.new_cpu |= layers.new_cpu;
    ours.no_themes |= layers.no_themes;
    ours.soft_draw |= layers.soft_draw;
    if (!ours.size[0]) wcscpy(ours.size, layers.size);
    return ours;
}

static BOOL write_settings(const WCHAR *program, struct settings settings)
{
    static const struct settings none = {-1, FALSE, FALSE, FALSE, FALSE, L""};
    struct settings layers = read_words(LAYERS, program, NULL);

    if (!write_words(SETTINGS, program, settings)) return FALSE;
    return (layers.version < 0 && !layers.one_cpu && !layers.new_cpu && !layers.no_themes && !layers.soft_draw &&
            !layers.size[0]) ||
           write_words(LAYERS, program, none);
}

/* Wine emulates SSE4.1, SSE4.2 and POPCNT for 64-bit programs, where the processor lacks them. */
static BOOL can_emulate(const WCHAR *program)
{
    static const unsigned int features = bit_SSE4_1 | bit_SSE4_2 | bit_POPCNT;
    unsigned int eax, ebx, ecx, edx;
    DWORD type;

    __cpuid(1, eax, ebx, ecx, edx);
    return (ecx & features) != features && GetBinaryTypeW(program, &type) && type == SCS_64BIT_BINARY;
}

/* Fill the list of sizes, with the program's own one if it is another, and choose. */
static void show_size(HWND window, const WCHAR *size)
{
    LRESULT found = CB_ERR;
    RECT area = {0};
    int i;

    SystemParametersInfoW(SPI_GETWORKAREA, 0, &area, 0);
    for (i = 0; i < SIZES; i++)
    {
        RECT frame = {0, 0, _wtoi(sizes[i]), _wtoi(wcschr(sizes[i], 'x') + 1)};
        AdjustWindowRect(&frame, WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX, FALSE);
        if (i && (frame.right - frame.left > area.right - area.left || frame.bottom - frame.top > area.bottom - area.top))
            continue;
        SendDlgItemMessageW(window, IDC_SCREEN_SIZE, CB_ADDSTRING, 0, (LPARAM)sizes[i]);
    }
    if (size[0])
    {
        found = SendDlgItemMessageW(window, IDC_SCREEN_SIZE, CB_FINDSTRINGEXACT, -1, (LPARAM)size);
        if (found == CB_ERR) found = SendDlgItemMessageW(window, IDC_SCREEN_SIZE, CB_ADDSTRING, 0, (LPARAM)size);
    }
    CheckDlgButton(window, IDC_DESKTOP, size[0] ? BST_CHECKED : BST_UNCHECKED);
    SendDlgItemMessageW(window, IDC_SCREEN_SIZE, CB_SETCURSEL, found == CB_ERR ? 0 : found, 0);
    EnableWindow(GetDlgItem(window, IDC_SCREEN_SIZE), size[0] != 0);
}

static INT_PTR CALLBACK page_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    struct page *page = (struct page *)GetWindowLongPtrW(window, DWLP_USER);
    struct settings settings;
    int i;

    switch (message)
    {
    case WM_INITDIALOG:
        page = (struct page *)((PROPSHEETPAGEW *)lparam)->lParam;
        SetWindowLongPtrW(window, DWLP_USER, (LONG_PTR)page);
        for (i = 0; i < VERSIONS; i++)
            SendDlgItemMessageW(window, IDC_VERSION, CB_ADDSTRING, 0, (LPARAM)versions[i].name);
        settings = read_settings(page->program);
        i = settings.version;
        CheckDlgButton(window, IDC_USE, i >= 0 ? BST_CHECKED : BST_UNCHECKED);
        SendDlgItemMessageW(window, IDC_VERSION, CB_SETCURSEL, i >= 0 ? i : FIRST_CHOICE, 0);
        EnableWindow(GetDlgItem(window, IDC_VERSION), i >= 0);
        show_size(window, settings.size);
        CheckDlgButton(window, IDC_NO_THEMES, settings.no_themes ? BST_CHECKED : BST_UNCHECKED);
        CheckDlgButton(window, IDC_SOFT_DRAW, settings.soft_draw ? BST_CHECKED : BST_UNCHECKED);
        CheckDlgButton(window, IDC_ONE_CPU, settings.one_cpu ? BST_CHECKED : BST_UNCHECKED);
        CheckDlgButton(window, IDC_NEW_CPU, settings.new_cpu ? BST_CHECKED : BST_UNCHECKED);
        i = settings.new_cpu || can_emulate(page->program);
        EnableWindow(GetDlgItem(window, IDC_NEW_CPU), i);
        EnableWindow(GetDlgItem(window, IDC_NEW_CPU_NOTE), i);
        return TRUE;

    case WM_COMMAND:
        if (((LOWORD(wparam) == IDC_USE || LOWORD(wparam) == IDC_DESKTOP || LOWORD(wparam) == IDC_NO_THEMES ||
              LOWORD(wparam) == IDC_SOFT_DRAW || LOWORD(wparam) == IDC_ONE_CPU || LOWORD(wparam) == IDC_NEW_CPU) && HIWORD(wparam) == BN_CLICKED) ||
            ((LOWORD(wparam) == IDC_VERSION || LOWORD(wparam) == IDC_SCREEN_SIZE) && HIWORD(wparam) == CBN_SELCHANGE))
        {
            EnableWindow(GetDlgItem(window, IDC_SCREEN_SIZE), IsDlgButtonChecked(window, IDC_DESKTOP));
            EnableWindow(GetDlgItem(window, IDC_VERSION), IsDlgButtonChecked(window, IDC_USE));
            SendMessageW(GetParent(window), PSM_CHANGED, (WPARAM)window, 0);
            return TRUE;
        }
        return FALSE;

    case WM_NOTIFY:
        if (((NMHDR *)lparam)->idFrom == IDC_LEARN &&
            (((NMHDR *)lparam)->code == NM_CLICK || ((NMHDR *)lparam)->code == NM_RETURN))
        {
            /* Help and Support, on its page about this (helpctr.c). */
            ShellExecuteW(window, NULL, L"C:\\windows\\system32\\helpctr.exe", L"compatibility_tab", NULL, SW_SHOWNORMAL);
            return TRUE;
        }
        if (((NMHDR *)lparam)->code != PSN_APPLY) return FALSE;
        settings.version = IsDlgButtonChecked(window, IDC_USE) ?
                           (int)SendDlgItemMessageW(window, IDC_VERSION, CB_GETCURSEL, 0, 0) : -1;
        settings.size[0] = 0;
        if (IsDlgButtonChecked(window, IDC_DESKTOP))
            GetDlgItemTextW(window, IDC_SCREEN_SIZE, settings.size, sizeof(settings.size) / sizeof(WCHAR));
        settings.no_themes = IsDlgButtonChecked(window, IDC_NO_THEMES);
        settings.soft_draw = IsDlgButtonChecked(window, IDC_SOFT_DRAW);
        settings.one_cpu = IsDlgButtonChecked(window, IDC_ONE_CPU);
        settings.new_cpu = IsDlgButtonChecked(window, IDC_NEW_CPU);
        if (write_settings(page->program, settings))
            SetWindowLongPtrW(window, DWLP_MSGRESULT, PSNRET_NOERROR);
        else
        {
            MessageBoxW(window, L"The settings could not be saved.", L"Compatibility", MB_OK | MB_ICONERROR);
            SetWindowLongPtrW(window, DWLP_MSGRESULT, PSNRET_INVALID_NOCHANGEPAGE);
        }
        return TRUE;
    }
    return FALSE;
}

/* The page keeps its object until the sheet is closed. */
static UINT CALLBACK page_callback(HWND window, UINT message, PROPSHEETPAGEW *sheet)
{
    (void)window;
    if (message == PSPCB_RELEASE) IShellPropSheetExt_Release(&((struct page *)sheet->lParam)->sheet);
    return 1;
}

/* The one selected file; FALSE when there are more or it is none. */
static BOOL selected_path(IDataObject *data, WCHAR path[MAX_PATH])
{
    FORMATETC format = {CF_HDROP, NULL, DVASPECT_CONTENT, -1, TYMED_HGLOBAL};
    STGMEDIUM medium;
    BOOL found;

    if (IDataObject_GetData(data, &format, &medium) != S_OK) return FALSE;
    found = DragQueryFileW(medium.hGlobal, 0xffffffff, NULL, 0) == 1 &&
            DragQueryFileW(medium.hGlobal, 0, NULL, 0) < MAX_PATH &&
            DragQueryFileW(medium.hGlobal, 0, path, MAX_PATH);
    ReleaseStgMedium(&medium);
    return found;
}

/* A shortcut's target, read without looking for it when it has moved. */
static BOOL shortcut_target(const WCHAR *shortcut, WCHAR target[MAX_PATH])
{
    IShellLinkW *link;
    IPersistFile *file;
    BOOL found = FALSE;

    if (FAILED(CoCreateInstance(&CLSID_ShellLink, NULL, CLSCTX_INPROC_SERVER, &IID_IShellLinkW, (void **)&link)))
        return FALSE;
    if (SUCCEEDED(IShellLinkW_QueryInterface(link, &IID_IPersistFile, (void **)&file)))
    {
        found = SUCCEEDED(IPersistFile_Load(file, shortcut, STGM_READ)) &&
                IShellLinkW_GetPath(link, target, MAX_PATH, NULL, 0) == S_OK && target[0];
        IPersistFile_Release(file);
    }
    IShellLinkW_Release(link);
    return found;
}

static HRESULT query_interface(struct page *page, REFIID riid, void **out)
{
    if (IsEqualIID(riid, &IID_IUnknown) || IsEqualIID(riid, &IID_IShellExtInit)) *out = &page->init;
    else if (IsEqualIID(riid, &IID_IShellPropSheetExt)) *out = &page->sheet;
    else
    {
        *out = NULL;
        return E_NOINTERFACE;
    }
    InterlockedIncrement(&page->references);
    return S_OK;
}

static ULONG release(struct page *page)
{
    ULONG left = InterlockedDecrement(&page->references);
    if (!left)
    {
        free(page);
        InterlockedDecrement(&references);
    }
    return left;
}

static HRESULT WINAPI init_QueryInterface(IShellExtInit *iface, REFIID riid, void **out)
{
    return query_interface(from_init(iface), riid, out);
}

static ULONG WINAPI init_AddRef(IShellExtInit *iface)
{
    return InterlockedIncrement(&from_init(iface)->references);
}

static ULONG WINAPI init_Release(IShellExtInit *iface)
{
    return release(from_init(iface));
}

static HRESULT WINAPI init_Initialize(IShellExtInit *iface, LPCITEMIDLIST folder, IDataObject *data, HKEY key)
{
    struct page *page = from_init(iface);
    WCHAR path[MAX_PATH], target[MAX_PATH];
    DWORD length;

    (void)folder;
    (void)key;
    page->program[0] = 0;
    if (!data || !selected_path(data, path)) return S_OK;
    if (!lstrcmpiW(PathFindExtensionW(path), L".lnk"))
    {
        if (!shortcut_target(path, target)) return S_OK;
        wcscpy(path, target);
    }
    if (lstrcmpiW(PathFindExtensionW(path), L".exe") || PathIsDirectoryW(path)) return S_OK;
    /* The path as ntdll has it. */
    length = GetLongPathNameW(path, target, MAX_PATH);
    wcscpy(page->program, length && length < MAX_PATH ? target : path);
    if (!StrCmpNIW(page->program, OWN_FOLDER, lstrlenW(OWN_FOLDER))) page->program[0] = 0;
    return S_OK;
}

static IShellExtInitVtbl init_vtbl =
{
    init_QueryInterface,
    init_AddRef,
    init_Release,
    init_Initialize,
};

static HRESULT WINAPI sheet_QueryInterface(IShellPropSheetExt *iface, REFIID riid, void **out)
{
    return query_interface(from_sheet(iface), riid, out);
}

static ULONG WINAPI sheet_AddRef(IShellPropSheetExt *iface)
{
    return InterlockedIncrement(&from_sheet(iface)->references);
}

static ULONG WINAPI sheet_Release(IShellPropSheetExt *iface)
{
    return release(from_sheet(iface));
}

static HRESULT WINAPI sheet_AddPages(IShellPropSheetExt *iface, LPFNADDPROPSHEETPAGE add, LPARAM lparam)
{
    struct page *page = from_sheet(iface);
    INITCOMMONCONTROLSEX controls = {sizeof(controls), ICC_LINK_CLASS};
    PROPSHEETPAGEW sheet = {.dwSize = sizeof(sheet)};
    HPROPSHEETPAGE handle;

    if (!page->program[0]) return S_OK;
    InitCommonControlsEx(&controls);
    sheet.dwFlags = PSP_USECALLBACK;
    sheet.hInstance = module;
    sheet.pszTemplate = MAKEINTRESOURCEW(DLG_PAGE);
    sheet.pfnDlgProc = page_proc;
    sheet.pfnCallback = page_callback;
    sheet.lParam = (LPARAM)page;
    sheet_AddRef(iface);
    if (!(handle = CreatePropertySheetPageW(&sheet)))
    {
        sheet_Release(iface);
        return E_OUTOFMEMORY;
    }
    /* Destroying a page that was not taken calls page_callback, which releases. */
    if (!add(handle, lparam)) DestroyPropertySheetPage(handle);
    return S_OK;
}

static HRESULT WINAPI sheet_ReplacePage(IShellPropSheetExt *iface, EXPPS id, LPFNADDPROPSHEETPAGE replace,
                                        LPARAM lparam)
{
    (void)iface;
    (void)id;
    (void)replace;
    (void)lparam;
    return E_NOTIMPL;
}

static IShellPropSheetExtVtbl sheet_vtbl =
{
    sheet_QueryInterface,
    sheet_AddRef,
    sheet_Release,
    sheet_AddPages,
    sheet_ReplacePage,
};

static HRESULT WINAPI factory_QueryInterface(IClassFactory *iface, REFIID riid, void **out)
{
    if (!IsEqualIID(riid, &IID_IUnknown) && !IsEqualIID(riid, &IID_IClassFactory))
    {
        *out = NULL;
        return E_NOINTERFACE;
    }
    *out = iface;
    return S_OK;
}

/* The factory is static. */
static ULONG WINAPI factory_AddRef(IClassFactory *iface)
{
    (void)iface;
    return 2;
}

static ULONG WINAPI factory_Release(IClassFactory *iface)
{
    (void)iface;
    return 1;
}

static HRESULT WINAPI factory_CreateInstance(IClassFactory *iface, IUnknown *outer, REFIID riid, void **out)
{
    struct page *page;
    HRESULT result;

    (void)iface;
    *out = NULL;
    if (outer) return CLASS_E_NOAGGREGATION;
    if (!(page = calloc(1, sizeof(*page)))) return E_OUTOFMEMORY;
    page->init.lpVtbl = &init_vtbl;
    page->sheet.lpVtbl = &sheet_vtbl;
    page->references = 1;
    InterlockedIncrement(&references);
    result = query_interface(page, riid, out);
    release(page);
    return result;
}

static HRESULT WINAPI factory_LockServer(IClassFactory *iface, BOOL keep)
{
    (void)iface;
    if (keep) InterlockedIncrement(&references);
    else InterlockedDecrement(&references);
    return S_OK;
}

static IClassFactoryVtbl factory_vtbl =
{
    factory_QueryInterface,
    factory_AddRef,
    factory_Release,
    factory_CreateInstance,
    factory_LockServer,
};

static IClassFactory factory = {&factory_vtbl};

STDAPI DllGetClassObject(REFCLSID clsid, REFIID riid, LPVOID *out)
{
    if (!IsEqualCLSID(clsid, &CLSID_LunaticCompat))
    {
        *out = NULL;
        return CLASS_E_CLASSNOTAVAILABLE;
    }
    return IClassFactory_QueryInterface(&factory, riid, out);
}

STDAPI DllCanUnloadNow(void)
{
    return references ? S_FALSE : S_OK;
}

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, LPVOID reserved)
{
    (void)reserved;
    if (reason == DLL_PROCESS_ATTACH)
    {
        module = instance;
        DisableThreadLibraryCalls(instance);
    }
    return TRUE;
}
