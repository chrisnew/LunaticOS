/* The LunaticOS tab in the Properties of a program and of a shortcut to one,
 * beside XP's Compatibility tab: settings of ours for one program
 * (plans/compatibility-tab.md, task 3). So far the Windows versions after XP,
 * which XP's tab does not offer.
 *
 * A property sheet handler (IShellExtInit and IShellPropSheetExt) that XP's own
 * shell32 loads from HKCR\exefile and lnkfile (w4w extras registers it). It
 * keeps the settings in HKCU\Software\win4wine\Compatibility, as words in a
 * value named by the program's full path, the form of Windows'
 * AppCompatFlags\Layers. Wine's ntdll reads them when the program starts (Wine
 * patch L0018). XP's tab drops the words that it does not know when it saves, so
 * they cannot be in its key. Words that this page does not know are kept. */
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
#include <prsht.h>
#include <stdlib.h>
#include <wchar.h>

#include "lunaticcompat.h"

#define SETTINGS L"Software\\win4wine\\Compatibility"
#define WORDS 256 /* ntdll reads this many characters of a value */

/* w4w/internal/extras registers it. */
DEFINE_GUID(CLSID_LunaticCompat, 0x5a0c6b1e, 0x7d42, 0x4c39, 0x9e, 0x11, 0x3b, 0x8f, 0x6d, 0x20, 0xc4, 0x57);

static const struct { const WCHAR *word, *name; } versions[] =
{
    {L"VISTARTM", L"Windows Vista"},
    {L"WIN7RTM", L"Windows 7"},
    {L"WIN8RTM", L"Windows 8"},
    {L"WIN10RTM", L"Windows 10"},
    {L"WIN11RTM", L"Windows 11"},
};
#define VERSIONS (int)(sizeof(versions) / sizeof(*versions))
#define FIRST_CHOICE 3 /* Windows 10, what programs that refuse XP mostly want */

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

/* The program's version (-1: none), and its other words in rest, if not NULL. */
static int read_settings(const WCHAR *program, WCHAR *rest)
{
    WCHAR text[WORDS], *word;
    DWORD size = sizeof(text);
    int version = -1, found;

    if (rest) rest[0] = 0;
    if (RegGetValueW(HKEY_CURRENT_USER, SETTINGS, program, RRF_RT_REG_SZ, NULL, text, &size)) return -1;
    for (word = wcstok(text, L" \t"); word; word = wcstok(NULL, L" \t"))
    {
        if ((found = find_version(word)) >= 0)
        {
            if (version < 0) version = found;
        }
        else if (rest)
        {
            if (rest[0]) wcscat(rest, L" ");
            wcscat(rest, word);
        }
    }
    return version;
}

static BOOL write_settings(const WCHAR *program, int version)
{
    WCHAR rest[WORDS], text[WORDS + 16];
    LSTATUS status;
    HKEY key;

    read_settings(program, rest);
    wcscpy(text, version >= 0 ? versions[version].word : L"");
    if (text[0] && rest[0]) wcscat(text, L" ");
    wcscat(text, rest);
    if ((status = RegCreateKeyExW(HKEY_CURRENT_USER, SETTINGS, 0, NULL, 0, KEY_SET_VALUE, NULL, &key, NULL)))
        return FALSE;
    if (text[0])
        status = RegSetValueExW(key, program, 0, REG_SZ, (const BYTE *)text, (wcslen(text) + 1) * sizeof(WCHAR));
    else if ((status = RegDeleteValueW(key, program)) == ERROR_FILE_NOT_FOUND)
        status = ERROR_SUCCESS;
    RegCloseKey(key);
    return !status;
}

static INT_PTR CALLBACK page_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    struct page *page = (struct page *)GetWindowLongPtrW(window, DWLP_USER);
    BOOL use;
    int i;

    switch (message)
    {
    case WM_INITDIALOG:
        page = (struct page *)((PROPSHEETPAGEW *)lparam)->lParam;
        SetWindowLongPtrW(window, DWLP_USER, (LONG_PTR)page);
        for (i = 0; i < VERSIONS; i++)
            SendDlgItemMessageW(window, IDC_VERSION, CB_ADDSTRING, 0, (LPARAM)versions[i].name);
        i = read_settings(page->program, NULL);
        CheckDlgButton(window, IDC_USE, i >= 0 ? BST_CHECKED : BST_UNCHECKED);
        SendDlgItemMessageW(window, IDC_VERSION, CB_SETCURSEL, i >= 0 ? i : FIRST_CHOICE, 0);
        EnableWindow(GetDlgItem(window, IDC_VERSION), i >= 0);
        return TRUE;

    case WM_COMMAND:
        if ((LOWORD(wparam) == IDC_USE && HIWORD(wparam) == BN_CLICKED) ||
            (LOWORD(wparam) == IDC_VERSION && HIWORD(wparam) == CBN_SELCHANGE))
        {
            EnableWindow(GetDlgItem(window, IDC_VERSION), IsDlgButtonChecked(window, IDC_USE));
            SendMessageW(GetParent(window), PSM_CHANGED, (WPARAM)window, 0);
            return TRUE;
        }
        return FALSE;

    case WM_NOTIFY:
        if (((NMHDR *)lparam)->code != PSN_APPLY) return FALSE;
        use = IsDlgButtonChecked(window, IDC_USE);
        i = use ? (int)SendDlgItemMessageW(window, IDC_VERSION, CB_GETCURSEL, 0, 0) : -1;
        if (write_settings(page->program, i))
            SetWindowLongPtrW(window, DWLP_MSGRESULT, PSNRET_NOERROR);
        else
        {
            MessageBoxW(window, L"The settings could not be saved.", L"LunaticOS", MB_OK | MB_ICONERROR);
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
    /* The path as ntdll and XP's tab have it. */
    length = GetLongPathNameW(path, target, MAX_PATH);
    wcscpy(page->program, length && length < MAX_PATH ? target : path);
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
    PROPSHEETPAGEW sheet = {.dwSize = sizeof(sheet)};
    HPROPSHEETPAGE handle;

    if (!page->program[0]) return S_OK;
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
