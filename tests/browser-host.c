/* What a program that shows web pages in Internet Explorer's browser control can count on (Wine patches L0085 to L0087).
 *
 * Outlook XP's page "Outlook Today" is such a page: XP's mshtml asks urlmon whether the page's controls may run, makes
 * them through urlmon, and asks the program around it for a security manager of its own. In Wine each of these failed.
 *
 * Runs on Windows XP too, 32-bit and 64-bit. The last check needs a page, so XP's mshtml: in a LunaticOS prefix run a
 * 32-bit copy named outlook.exe, which has it. It writes one key of a class nobody has below HKLM's "ActiveX
 * Compatibility" and removes it again; without the rights for that it skips the check. Prints PASS or FAIL lines. */
#define COBJMACROS
#include <initguid.h>
#include <windows.h>
#include <ole2.h>
#include <urlmon.h>
#include <exdisp.h>
#include <servprov.h>
#include <stdio.h>

static int failures;

#define check(condition, ...) \
    do { if (!(condition)) { failures++; printf("FAIL: "); printf(__VA_ARGS__); printf("\n"); fflush(stdout); } } while (0)

DEFINE_GUID(CLSID_nobody, 0x5b1f3c02, 0x7a3e, 0x4a55, 0x9d, 0x11, 0x3b, 0x5d, 0x0e, 0x6a, 0x41, 0x77);
DEFINE_GUID(CLSID_browser, 0x8856f961, 0x340a, 0x11d0, 0xa9, 0x6b, 0x00, 0xc0, 0x4f, 0xd7, 0x05, 0xa2);
DEFINE_GUID(CLSID_secmgr, 0x7b8a2d94, 0x0ac9, 0x11d1, 0x89, 0x6c, 0x00, 0xc0, 0x4f, 0xb6, 0xbf, 0xc4);
DEFINE_GUID(IID_secmgr, 0x79eac9ee, 0xbaf9, 0x11ce, 0x8c, 0x82, 0x00, 0xaa, 0x00, 0x4b, 0xa9, 0x0b);
DEFINE_GUID(IID_secmgr_ex, 0xf164edf1, 0xcc7c, 0x4f0d, 0x9a, 0x94, 0x34, 0x22, 0x26, 0x25, 0xc3, 0x93);

/* IInternetSecurityManagerEx: IInternetSecurityManager's eight methods and one more */
typedef HRESULT (WINAPI *process_ex)(void *, const WCHAR *, DWORD, BYTE *, DWORD, BYTE *, DWORD, DWORD, DWORD, DWORD *);

static void test_ordinals(void)
{
    HMODULE module = LoadLibraryA("shlwapi.dll");
    BOOL (WINAPI *stats)(REFCLSID, DWORD, DWORD) = (void *)GetProcAddress(module, (const char *)558);
    BOOL (WINAPI *allowed)(REFCLSID, DWORD) = (void *)GetProcAddress(module, (const char *)564);

    /* ordinals of Windows XP SP2 and SP3: later versions have others there, or none */
    if (LOBYTE(LOWORD(GetVersion())) != 5 && !GetProcAddress(GetModuleHandleA("ntdll.dll"), "wine_get_version")) { printf("not XP: ordinals 558 and 564 skipped\n"); return; }
    check(allowed && allowed(&CLSID_nobody, 0) == TRUE, "shlwapi 564 does not allow a class");
    check(stats && stats(&CLSID_nobody, 0, 0) == TRUE, "shlwapi 558 did not return TRUE");
}

static void test_policy(void)
{
    static const WCHAR url[] = L"file:///C:/page.htm";
    static const DWORD actions[] = { URLACTION_ACTIVEX_RUN, URLACTION_SCRIPT_RUN, URLACTION_SCRIPT_OVERRIDE_SAFETY };
    IInternetSecurityManager *manager;
    void *ex;
    unsigned int i;

    check(CoInternetCreateSecurityManager(NULL, &manager, 0) == S_OK, "no security manager");
    if (IInternetSecurityManager_QueryInterface(manager, &IID_secmgr_ex, &ex) != S_OK)
    {
        printf("no IInternetSecurityManagerEx: skipped\n");
        IInternetSecurityManager_Release(manager);
        return;
    }
    for (i = 0; i < ARRAYSIZE(actions); i++)
    {
        DWORD old = 0xdead, new = 0xdead, out = 0xdead;
        HRESULT old_result, new_result;

        old_result = IInternetSecurityManager_ProcessUrlAction(manager, url, actions[i], (BYTE *)&old, sizeof(old),
                                                               NULL, 0, PUAF_NOUI, 0);
        new_result = ((process_ex **)ex)[0][11](ex, url, actions[i], (BYTE *)&new, sizeof(new), NULL, 0, PUAF_NOUI, 0,
                                                &out);
        check(old_result == new_result && old == new, "action %lx: ProcessUrlAction gives %08lx, policy %lx; Ex %08lx, %lx",
              actions[i], old_result, old, new_result, new);
    }
    IUnknown_Release((IUnknown *)ex);
    IInternetSecurityManager_Release(manager);
}

static void test_compat_flags(void)
{
    static const WCHAR path[] = L"Software\\Microsoft\\Internet Explorer\\ActiveX Compatibility\\"
                                L"{5B1F3C02-7A3E-4A55-9D11-3B5D0E6A4177}";
    HRESULT (WINAPI *compat)(CLSID *, DWORD *, DWORD *) =
        (void *)GetProcAddress(LoadLibraryA("urlmon.dll"), "CompatFlagsFromClsid");
    DWORD flags = 0xdead, misc = 0xdead, value = 0x400;
    CLSID class = CLSID_nobody;
    HRESULT result;
    HKEY key;

    check(compat != NULL, "urlmon has no CompatFlagsFromClsid");
    if (!compat) return;
    compat(&class, &flags, &misc);
    check(flags == 0 && misc == 0, "a class without flags has %lx, %lx", flags, misc);

    if (RegCreateKeyExW(HKEY_LOCAL_MACHINE, path, 0, NULL, 0, KEY_ALL_ACCESS, NULL, &key, NULL))
    {
        printf("no rights for HKLM: the kill bit skipped\n");
        return;
    }
    RegSetValueExW(key, L"Compatibility Flags", 0, REG_DWORD, (BYTE *)&value, sizeof(value));
    RegCloseKey(key);
    result = compat(&class, &flags, &misc);
    check(result == S_OK && flags == 0x400, "the kill bit is not reported: %08lx, flags %lx", result, flags);
    RegDeleteKeyW(HKEY_LOCAL_MACHINE, path);
}

static void test_class_object(void)
{
    IClassFactory *factory = NULL;
    IBindCtx *context;
    HRESULT result;

    CreateBindCtx(0, &context);
    result = CoGetClassObjectFromURL(&CLSID_secmgr, NULL, 0, 0, NULL, context, CLSCTX_INPROC_SERVER, NULL,
                                     &IID_IClassFactory, (void **)&factory);
    check(result == S_OK && factory, "an installed class: %08lx", result);
    if (factory) IClassFactory_Release(factory);
    IBindCtx_Release(context);
}

/* A program around the browser control: a client site that has services. */
static int asked;
static HWND window;

static HRESULT WINAPI site_QueryInterface(IOleClientSite *iface, REFIID riid, void **out);
static ULONG WINAPI site_AddRef(IOleClientSite *iface) { (void)iface; return 2; }
static ULONG WINAPI site_Release(IOleClientSite *iface) { (void)iface; return 1; }
static HRESULT WINAPI site_SaveObject(IOleClientSite *iface) { (void)iface; return E_NOTIMPL; }
static HRESULT WINAPI site_GetMoniker(IOleClientSite *iface, DWORD a, DWORD b, IMoniker **m)
{ (void)iface; (void)a; (void)b; *m = NULL; return E_NOTIMPL; }
static HRESULT WINAPI site_GetContainer(IOleClientSite *iface, IOleContainer **c) { (void)iface; *c = NULL; return E_NOINTERFACE; }
static HRESULT WINAPI site_ShowObject(IOleClientSite *iface) { (void)iface; return S_OK; }
static HRESULT WINAPI site_OnShowWindow(IOleClientSite *iface, BOOL show) { (void)iface; (void)show; return S_OK; }
static HRESULT WINAPI site_RequestNewLayout(IOleClientSite *iface) { (void)iface; return E_NOTIMPL; }
static IOleClientSiteVtbl site_vtbl = { site_QueryInterface, site_AddRef, site_Release, site_SaveObject,
    site_GetMoniker, site_GetContainer, site_ShowObject, site_OnShowWindow, site_RequestNewLayout };
static IOleClientSite site = { &site_vtbl };

static HRESULT WINAPI services_QueryInterface(IServiceProvider *iface, REFIID riid, void **out)
{ (void)iface; return site_QueryInterface(&site, riid, out); }
static ULONG WINAPI services_AddRef(IServiceProvider *iface) { (void)iface; return 2; }
static ULONG WINAPI services_Release(IServiceProvider *iface) { (void)iface; return 1; }
static HRESULT WINAPI services_QueryService(IServiceProvider *iface, REFGUID service, REFIID riid, void **out)
{
    (void)iface; (void)riid;
    if (IsEqualGUID(service, &IID_secmgr)) asked++;
    *out = NULL;
    return E_NOINTERFACE;
}
static IServiceProviderVtbl services_vtbl = { services_QueryInterface, services_AddRef, services_Release,
    services_QueryService };
static IServiceProvider services = { &services_vtbl };

static HRESULT WINAPI place_QueryInterface(IOleInPlaceSite *iface, REFIID riid, void **out)
{ (void)iface; return site_QueryInterface(&site, riid, out); }
static ULONG WINAPI place_AddRef(IOleInPlaceSite *iface) { (void)iface; return 2; }
static ULONG WINAPI place_Release(IOleInPlaceSite *iface) { (void)iface; return 1; }
static HRESULT WINAPI place_GetWindow(IOleInPlaceSite *iface, HWND *hwnd) { (void)iface; *hwnd = window; return S_OK; }
static HRESULT WINAPI place_Help(IOleInPlaceSite *iface, BOOL enter) { (void)iface; (void)enter; return E_NOTIMPL; }
static HRESULT WINAPI place_ok(IOleInPlaceSite *iface) { (void)iface; return S_OK; }
static HRESULT WINAPI place_GetWindowContext(IOleInPlaceSite *iface, IOleInPlaceFrame **frame, IOleInPlaceUIWindow **doc,
                                             RECT *pos, RECT *clip, OLEINPLACEFRAMEINFO *info)
{
    (void)iface;
    *frame = NULL;
    *doc = NULL;
    SetRect(pos, 0, 0, 200, 100);
    *clip = *pos;
    info->fMDIApp = FALSE;
    info->hwndFrame = window;
    info->haccel = NULL;
    info->cAccelEntries = 0;
    return S_OK;
}
static HRESULT WINAPI place_Scroll(IOleInPlaceSite *iface, SIZE extent) { (void)iface; (void)extent; return E_NOTIMPL; }
static HRESULT WINAPI place_OnUIDeactivate(IOleInPlaceSite *iface, BOOL undo) { (void)iface; (void)undo; return S_OK; }
static HRESULT WINAPI place_OnPosRectChange(IOleInPlaceSite *iface, const RECT *rect) { (void)iface; (void)rect; return S_OK; }
static IOleInPlaceSiteVtbl place_vtbl = { place_QueryInterface, place_AddRef, place_Release, place_GetWindow,
    place_Help, place_ok, place_ok, place_ok, place_GetWindowContext, place_Scroll, place_OnUIDeactivate, place_ok,
    place_ok, place_ok, place_OnPosRectChange };
static IOleInPlaceSite place = { &place_vtbl };

static HRESULT WINAPI site_QueryInterface(IOleClientSite *iface, REFIID riid, void **out)
{
    (void)iface;
    *out = NULL;
    if (IsEqualGUID(riid, &IID_IUnknown) || IsEqualGUID(riid, &IID_IOleClientSite)) *out = &site;
    else if (IsEqualGUID(riid, &IID_IServiceProvider)) *out = &services;
    else if (IsEqualGUID(riid, &IID_IOleWindow) || IsEqualGUID(riid, &IID_IOleInPlaceSite)) *out = &place;
    return *out ? S_OK : E_NOINTERFACE;
}

static void test_host(void)
{
    IWebBrowser2 *browser;
    IOleObject *object;
    IOleClientSite *inner = NULL;
    VARIANT empty;
    RECT rect = { 0, 0, 200, 100 };
    DWORD end = GetTickCount() + 8000;
    BSTR url = SysAllocString(L"about:blank");
    HRESULT result;
    MSG msg;

    result = CoCreateInstance(&CLSID_browser, NULL, CLSCTX_INPROC_SERVER, &IID_IWebBrowser2, (void **)&browser);
    if (result != S_OK) { check(0, "no browser control: %08lx", result); return; }
    window = CreateWindowA("static", "browser-host", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 0, 0, 220, 140, NULL, NULL, NULL, NULL);
    IWebBrowser2_QueryInterface(browser, &IID_IOleObject, (void **)&object);
    IOleObject_SetClientSite(object, &site);
    result = IOleObject_DoVerb(object, OLEIVERB_INPLACEACTIVATE, NULL, &site, 0, window, &rect);
    check(result == S_OK, "the control does not start: %08lx", result);
    VariantInit(&empty);
    IWebBrowser2_Navigate(browser, url, &empty, &empty, &empty, &empty);
    /* the page's site, which mshtml asks: on the document as soon as there is one */
    while (!inner && (LONG)(end - GetTickCount()) > 0)
    {
        IDispatch *document = NULL;
        IOleObject *page;

        MsgWaitForMultipleObjects(0, NULL, FALSE, 50, QS_ALLINPUT);
        while (PeekMessageA(&msg, NULL, 0, 0, PM_REMOVE)) DispatchMessageA(&msg);
        if (IWebBrowser2_get_Document(browser, &document) != S_OK || !document) continue;
        if (IDispatch_QueryInterface(document, &IID_IOleObject, (void **)&page) == S_OK)
        {
            IOleObject_GetClientSite(page, &inner);
            IOleObject_Release(page);
        }
        IDispatch_Release(document);
    }
    check(inner != NULL, "the page has no site");
    if (inner)
    {
        IServiceProvider *provider = NULL;
        IUnknown *manager = NULL;

        IOleClientSite_QueryInterface(inner, &IID_IServiceProvider, (void **)&provider);
        asked = 0;
        result = provider ? IServiceProvider_QueryService(provider, &IID_secmgr, &IID_secmgr, (void **)&manager) : E_FAIL;
        check(asked == 1, "the page's request for a security manager did not reach the program: %08lx", result);
        if (provider) IServiceProvider_Release(provider);
        IOleClientSite_Release(inner);
    }
    IOleObject_Close(object, OLECLOSE_NOSAVE);
    IOleObject_SetClientSite(object, NULL);
    IOleObject_Release(object);
    IWebBrowser2_Release(browser);
    DestroyWindow(window);
    SysFreeString(url);
}

int main(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    OleInitialize(NULL);
    test_ordinals();
    test_policy();
    test_compat_flags();
    test_class_object();
    test_host();
    OleUninitialize();
    printf("%s\n", failures ? "FAIL" : "PASS");
    return failures != 0;
}
