/* What XP's camera service and camera folder need of COM and the wineserver (plans/webcam.md), without a camera:
 *
 *   wia-needs-test.exe      one line for each check; exit code: the number that failed
 *
 * thread    a thread has a DACL (XP's service reads its own thread's, and crashed on none)
 * blanket   CoQueryProxyBlanket, CoSetProxyBlanket and CoCopyProxy work on a proxy
 * enum      IEnumSTATPROPSTG goes from one apartment to another
 * stale     a proxy refuses another apartment's QueryInterface, also after its own apartment has ended
 * propset   vectors, floats and NULL strings survive a property set
 * context   an object that serves a call from another apartment can take on the caller's rights (CoImpersonateClient),
 *           and no longer after the call (the wizard could not copy a picture)
 * medium    a file name in a STGMEDIUM leaves room for what follows it, and the file outlives the call's copy (the same)
 * limit     shell32's SHLimitInputCombo (748) keeps the characters no file name has out of a combo box
 *           (XP's Scanner and Camera Wizard; Wine ended the program); typed and pasted
 */
/* The interfaces here do not use all their arguments; tests/build.sh compiles with -Wextra -Werror. */
#pragma GCC diagnostic ignored "-Wunused-parameter"
#pragma GCC diagnostic ignored "-Wmissing-field-initializers"
#define COBJMACROS
#include <windows.h>
#include <objbase.h>
#include <propidl.h>
#include <aclapi.h>
#include <stdio.h>

static int failed;
static void check(const char *name, BOOL ok, HRESULT hr)
{
    printf("%-8s %s (%#lx)\n", name, ok ? "ok" : "FAILED", hr);
    if (!ok) failed++;
}

static void check_thread(void)
{
    PSECURITY_DESCRIPTOR sd = NULL;
    ACL *dacl = NULL;
    DWORD err = GetSecurityInfo(GetCurrentThread(), SE_KERNEL_OBJECT, DACL_SECURITY_INFORMATION, NULL, NULL, &dacl, NULL, &sd);

    check("thread", !err && dacl && dacl->AceCount, HRESULT_FROM_WIN32(err));
    LocalFree(sd);
}

/* A property storage in an apartment of its own */
struct host { IStream *storage, *props; HANDLE ready, done; HRESULT hr; };

static DWORD CALLBACK host_thread(void *arg)
{
    struct host *host = arg;
    IPropertySetStorage *sets = NULL;
    IPropertyStorage *props = NULL;
    IEnumSTATPROPSTG *names = NULL;
    IStorage *storage = NULL;
    HANDLE done = host->done;
    MSG msg;

    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    host->hr = StgCreateDocfile(NULL, STGM_CREATE | STGM_READWRITE | STGM_SHARE_EXCLUSIVE | STGM_DELETEONRELEASE, 0, &storage);
    if (SUCCEEDED(host->hr)) host->hr = IStorage_QueryInterface(storage, &IID_IPropertySetStorage, (void **)&sets);
    if (SUCCEEDED(host->hr)) host->hr = IPropertySetStorage_Create(sets, &FMTID_SummaryInformation, NULL, PROPSETFLAG_DEFAULT,
            STGM_CREATE | STGM_READWRITE | STGM_SHARE_EXCLUSIVE, &props);
    if (SUCCEEDED(host->hr)) host->hr = IPropertyStorage_Enum(props, &names);
    if (SUCCEEDED(host->hr)) host->hr = CoMarshalInterThreadInterfaceInStream(&IID_IStorage, (IUnknown *)storage, &host->storage);
    if (SUCCEEDED(host->hr)) host->hr = CoMarshalInterThreadInterfaceInStream(&IID_IEnumSTATPROPSTG, (IUnknown *)names, &host->props);
    SetEvent(host->ready);
    while (MsgWaitForMultipleObjects(1, &done, FALSE, INFINITE, QS_ALLINPUT) == WAIT_OBJECT_0 + 1)
        while (PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE)) DispatchMessageW(&msg);
    if (names) IEnumSTATPROPSTG_Release(names);
    if (props) IPropertyStorage_Release(props);
    if (sets) IPropertySetStorage_Release(sets);
    if (storage) IStorage_Release(storage);
    CoUninitialize();
    return 0;
}

struct ask { IUnknown *proxy; HRESULT hr; };

static DWORD CALLBACK ask_thread(void *arg)
{
    struct ask *ask = arg;
    IUnknown *same = NULL;

    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    ask->hr = IUnknown_QueryInterface(ask->proxy, &IID_IStorage, (void **)&same);
    if (SUCCEEDED(ask->hr)) IUnknown_Release(same);
    CoUninitialize();
    return 0;
}

static DWORD CALLBACK keep_thread(void *arg)
{
    void **stream_and_proxy = arg;

    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    CoGetInterfaceAndReleaseStream(stream_and_proxy[0], &IID_IStorage, &stream_and_proxy[1]);
    CoUninitialize();
    return 0;
}

static void run(LPTHREAD_START_ROUTINE proc, void *arg)
{
    HANDLE thread = CreateThread(NULL, 0, proc, arg, 0, NULL);
    DWORD index;
    CoWaitForMultipleHandles(0, 10000, 1, &thread, &index);
    CloseHandle(thread);
}

static void check_proxies(void)
{
    struct host host = { .hr = E_FAIL };
    IUnknown *proxy = NULL, *copy = NULL;
    IEnumSTATPROPSTG *names = NULL;
    void *keep[2] = { NULL, NULL };
    struct ask ask;
    DWORD authn = 0, index;
    HANDLE thread;
    HRESULT hr;

    host.ready = CreateEventW(NULL, TRUE, FALSE, NULL);
    host.done = CreateEventW(NULL, TRUE, FALSE, NULL);
    thread = CreateThread(NULL, 0, host_thread, &host, 0, NULL);
    WaitForSingleObject(host.ready, 10000);

    hr = host.storage ? CoGetInterfaceAndReleaseStream(host.storage, &IID_IStorage, (void **)&proxy) : host.hr;
    if (proxy)
    {
        hr = CoQueryProxyBlanket(proxy, &authn, NULL, NULL, NULL, NULL, NULL, NULL);
        if (SUCCEEDED(hr)) hr = CoSetProxyBlanket(proxy, RPC_C_AUTHN_WINNT, RPC_C_AUTHZ_NONE, NULL, RPC_C_AUTHN_LEVEL_CALL,
                RPC_C_IMP_LEVEL_IMPERSONATE, NULL, EOAC_NONE);
        if (SUCCEEDED(hr)) hr = CoCopyProxy(proxy, &copy);
    }
    check("blanket", hr == S_OK && copy && authn, hr);
    if (copy) IUnknown_Release(copy);

    hr = host.props ? CoGetInterfaceAndReleaseStream(host.props, &IID_IEnumSTATPROPSTG, (void **)&names) : host.hr;
    if (names)
    {
        STATPROPSTG stat;
        ULONG count = 0;
        hr = IEnumSTATPROPSTG_Next(names, 1, &stat, &count);
        IEnumSTATPROPSTG_Release(names);
    }
    check("enum", names && SUCCEEDED(hr), hr);

    if (proxy)
    {
        ask.proxy = proxy; ask.hr = E_FAIL;
        run(ask_thread, &ask);
        check("stale", ask.hr == RPC_E_WRONG_THREAD, ask.hr);
        if (SUCCEEDED(CoMarshalInterThreadInterfaceInStream(&IID_IStorage, proxy, (IStream **)&keep[0]))) run(keep_thread, keep);
        ask.proxy = keep[1]; ask.hr = E_FAIL;
        if (keep[1]) run(ask_thread, &ask);
        check("stale", ask.hr == RPC_E_WRONG_THREAD, ask.hr);
        IUnknown_Release(proxy);
    }
    SetEvent(host.done);
    CoWaitForMultipleHandles(0, 10000, 1, &thread, &index);
}

static void check_propset(void)
{
    LONG numbers[] = { 1, -2, 3 };
    WCHAR odd[] = L"ab", even[] = L"abc", *strings[] = { odd, even, odd };
    PROPVARIANT mixed[2], in[6], out[6];
    PROPSPEC specs[6];
    IPropertySetStorage *sets = NULL;
    IPropertyStorage *props = NULL;
    IStorage *storage = NULL;
    HRESULT hr;
    BOOL ok = FALSE;
    int i;

    memset(in, 0, sizeof(in)); memset(out, 0, sizeof(out)); memset(mixed, 0, sizeof(mixed));
    for (i = 0; i < 6; i++) { specs[i].ulKind = PRSPEC_PROPID; specs[i].propid = PID_FIRST_USABLE + i; }
    mixed[0].vt = VT_I2; mixed[0].iVal = 7; mixed[1].vt = VT_LPWSTR; mixed[1].pwszVal = even;
    in[0].vt = VT_VECTOR | VT_I4; in[0].cal.cElems = 3; in[0].cal.pElems = numbers;
    in[1].vt = VT_VECTOR | VT_LPWSTR; in[1].calpwstr.cElems = 3; in[1].calpwstr.pElems = strings;
    in[2].vt = VT_VECTOR | VT_VARIANT; in[2].capropvar.cElems = 2; in[2].capropvar.pElems = mixed;
    in[3].vt = VT_R4; in[3].fltVal = 1.5f;
    in[4].vt = VT_LPWSTR;     /* NULL */
    in[5].vt = VT_I4; in[5].lVal = 42;   /* what follows is still found */

    hr = StgCreateDocfile(NULL, STGM_CREATE | STGM_READWRITE | STGM_SHARE_EXCLUSIVE | STGM_DELETEONRELEASE, 0, &storage);
    if (SUCCEEDED(hr)) hr = IStorage_QueryInterface(storage, &IID_IPropertySetStorage, (void **)&sets);
    if (SUCCEEDED(hr)) hr = IPropertySetStorage_Create(sets, &FMTID_UserDefinedProperties, NULL, PROPSETFLAG_DEFAULT,
            STGM_CREATE | STGM_READWRITE | STGM_SHARE_EXCLUSIVE, &props);
    if (SUCCEEDED(hr)) hr = IPropertyStorage_WriteMultiple(props, 6, specs, in, PID_FIRST_USABLE);
    if (SUCCEEDED(hr)) hr = IPropertyStorage_Commit(props, STGC_DEFAULT);
    if (props) IPropertyStorage_Release(props);
    props = NULL;
    if (SUCCEEDED(hr)) hr = IPropertySetStorage_Open(sets, &FMTID_UserDefinedProperties, STGM_READ | STGM_SHARE_EXCLUSIVE, &props);
    if (SUCCEEDED(hr)) hr = IPropertyStorage_ReadMultiple(props, 6, specs, out);
    if (SUCCEEDED(hr))
        ok = out[0].vt == in[0].vt && out[0].cal.cElems == 3 && !memcmp(out[0].cal.pElems, numbers, sizeof(numbers))
            && out[1].vt == in[1].vt && out[1].calpwstr.cElems == 3 && !wcscmp(out[1].calpwstr.pElems[0], odd)
            && !wcscmp(out[1].calpwstr.pElems[1], even) && !wcscmp(out[1].calpwstr.pElems[2], odd)
            && out[2].vt == in[2].vt && out[2].capropvar.cElems == 2 && out[2].capropvar.pElems[0].iVal == 7
            && out[2].capropvar.pElems[1].vt == VT_LPWSTR && !wcscmp(out[2].capropvar.pElems[1].pwszVal, even)
            && out[3].vt == VT_R4 && out[3].fltVal == 1.5f && out[4].vt == VT_LPWSTR && out[4].pwszVal && !*out[4].pwszVal
            && out[5].vt == VT_I4 && out[5].lVal == 42;
    check("propset", ok, hr);
    if (props) IPropertyStorage_Release(props);
    if (sets) IPropertySetStorage_Release(sets);
    if (storage) IStorage_Release(storage);
}

static void check_limit(void)
{
    static const WCHAR pasted[] = L"a:b|c";
    HRESULT (WINAPI *limit)(HWND, void *) = (void *)GetProcAddress(LoadLibraryW(L"shell32.dll"), (char *)748);
    HWND combo = CreateWindowW(L"COMBOBOX", NULL, WS_POPUP | CBS_DROPDOWN, 0, 0, 100, 100, NULL, NULL, NULL, NULL);
    HWND edit = GetWindow(combo, GW_CHILD);
    HGLOBAL text = GlobalAlloc(GMEM_MOVEABLE, sizeof(pasted));
    WCHAR result[32];
    HRESULT hr;

    /* Wine gives a stub's address for an ordinal that is missing only to programs that import it. */
    if (!limit) { check("limit", FALSE, HRESULT_FROM_WIN32(GetLastError())); return; }
    hr = limit(combo, NULL);
    for (const WCHAR *c = L"x\\y/?z*\"<>"; *c; c++) SendMessageW(edit, WM_CHAR, *c, 0);
    memcpy(GlobalLock(text), pasted, sizeof(pasted));
    GlobalUnlock(text);
    if (OpenClipboard(combo)) { EmptyClipboard(); SetClipboardData(CF_UNICODETEXT, text); CloseClipboard(); }
    SendMessageW(edit, WM_PASTE, 0, 0);
    GetWindowTextW(edit, result, ARRAYSIZE(result));
    if (wcscmp(result, L"xyzabc")) printf("limit    \"%ls\"\n", result);
    check("limit", hr == S_OK && limit(combo, NULL) == S_OK && !wcscmp(result, L"xyzabc") && limit(NULL, NULL) == E_FAIL, hr);
    DestroyWindow(combo);
}

/* A class factory whose CreateInstance looks at the call it serves */
static HRESULT in_call[4];
static DWORD in_token;
static IServerSecurity *kept;

static HRESULT WINAPI fac_QueryInterface(IClassFactory *iface, REFIID iid, void **out)
{
    *out = IsEqualIID(iid, &IID_IUnknown) || IsEqualIID(iid, &IID_IClassFactory) ? iface : NULL;
    return *out ? S_OK : E_NOINTERFACE;
}
static ULONG WINAPI fac_AddRef(IClassFactory *iface) { return 2; }
static ULONG WINAPI fac_Release(IClassFactory *iface) { return 1; }
static HRESULT WINAPI fac_CreateInstance(IClassFactory *iface, IUnknown *outer, REFIID iid, void **out)
{
    HANDLE token = NULL;

    in_call[0] = CoImpersonateClient();
    in_token = OpenThreadToken(GetCurrentThread(), TOKEN_QUERY, TRUE, &token) ? 0 : GetLastError();
    if (token) CloseHandle(token);
    in_call[1] = CoRevertToSelf();
    in_call[2] = OpenThreadToken(GetCurrentThread(), TOKEN_QUERY, TRUE, &token) ? S_OK : HRESULT_FROM_WIN32(GetLastError());
    in_call[3] = CoGetCallContext(&IID_IServerSecurity, (void **)&kept);
    CoImpersonateClient(); /* the end of the call takes this back */
    return E_NOTIMPL;
}
static HRESULT WINAPI fac_LockServer(IClassFactory *iface, BOOL lock) { return S_OK; }
static IClassFactoryVtbl fac_vtbl = { fac_QueryInterface, fac_AddRef, fac_Release, fac_CreateInstance, fac_LockServer };
static IClassFactory factory = { &fac_vtbl };

struct served { DWORD model; IStream *stream; HANDLE ready, done; HRESULT hr, after, late; DWORD left; };

static DWORD CALLBACK serve_thread(void *arg)
{
    struct served *served = arg;
    HANDLE token;
    MSG msg;

    CoInitializeEx(NULL, served->model);
    served->hr = CoMarshalInterThreadInterfaceInStream(&IID_IClassFactory, (IUnknown *)&factory, &served->stream);
    SetEvent(served->ready);
    while (MsgWaitForMultipleObjects(1, &served->done, FALSE, INFINITE, QS_ALLINPUT) == WAIT_OBJECT_0 + 1)
        while (PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE)) DispatchMessageW(&msg);
    served->after = CoImpersonateClient();
    served->left = OpenThreadToken(GetCurrentThread(), TOKEN_QUERY, TRUE, &token) ? 0 : GetLastError();
    served->late = kept ? IServerSecurity_ImpersonateClient(kept) : E_FAIL;
    CoUninitialize();
    return 0;
}

static void check_context(DWORD model)
{
    struct served served = { model };
    IClassFactory *proxy = NULL;
    IUnknown *none = NULL;
    HANDLE thread;
    HRESULT hr;

    kept = NULL;
    in_call[0] = in_call[1] = in_call[2] = in_call[3] = E_UNEXPECTED;
    served.ready = CreateEventW(NULL, FALSE, FALSE, NULL);
    served.done = CreateEventW(NULL, FALSE, FALSE, NULL);
    thread = CreateThread(NULL, 0, serve_thread, &served, 0, NULL);
    WaitForSingleObject(served.ready, INFINITE);
    hr = served.hr;
    if (SUCCEEDED(hr)) hr = CoGetInterfaceAndReleaseStream(served.stream, &IID_IClassFactory, (void **)&proxy);
    if (SUCCEEDED(hr)) hr = IClassFactory_CreateInstance(proxy, NULL, &IID_IUnknown, (void **)&none);
    if (proxy) IClassFactory_Release(proxy);
    SetEvent(served.done);
    WaitForSingleObject(thread, INFINITE);
    if (kept) IServerSecurity_Release(kept);
    check("context", hr == E_NOTIMPL && in_call[0] == S_OK && !in_token && in_call[1] == S_OK
            && in_call[2] == HRESULT_FROM_WIN32(ERROR_NO_TOKEN) && in_call[3] == S_OK
            && served.after == RPC_E_CALL_COMPLETE && served.left == ERROR_NO_TOKEN && served.late == RPC_E_CALL_COMPLETE,
            FAILED(in_call[0]) ? in_call[0] : hr);
}

/* As the RPC runtime does it for IWiaDataTransfer::idtGetData. The real functions want a USER_MARSHAL_CB, of which
 * only the flags are looked at for a file name. */
ULONG __stdcall STGMEDIUM_UserSize(ULONG *, ULONG, STGMEDIUM *);
unsigned char * __stdcall STGMEDIUM_UserMarshal(ULONG *, unsigned char *, STGMEDIUM *);
unsigned char * __stdcall STGMEDIUM_UserUnmarshal(ULONG *, unsigned char *, STGMEDIUM *);
void __stdcall STGMEDIUM_UserFree(ULONG *, STGMEDIUM *);

static void check_medium(void)
{
    ULONG flags[64] = { MAKELONG(MSHCTX_LOCAL, NDR_LOCAL_DATA_REPRESENTATION) };
    unsigned char buffer[1024];
    WCHAR dir[MAX_PATH], name[MAX_PATH];
    STGMEDIUM medium = { TYMED_FILE }, back = { TYMED_NULL };
    ULONG size, written, read;
    BOOL same;

    GetTempPathW(MAX_PATH, dir);
    GetTempFileNameW(dir, L"wia", 0, name);
    medium.lpszFileName = name;
    size = STGMEDIUM_UserSize(flags, 0, &medium);
    written = STGMEDIUM_UserMarshal(flags, buffer, &medium) - buffer;
    read = STGMEDIUM_UserUnmarshal(flags, buffer, &back) - buffer;
    same = back.lpszFileName && !wcscmp(back.lpszFileName, name);
    check("medium", size == written && read == written && same, written);
    STGMEDIUM_UserFree(flags, &back);
    check("medium", GetFileAttributesW(name) != INVALID_FILE_ATTRIBUTES, HRESULT_FROM_WIN32(GetLastError()));
    DeleteFileW(name);
}

int main(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    check_thread();
    check_proxies();
    check_propset();
    check_context(COINIT_APARTMENTTHREADED);
    check_context(COINIT_MULTITHREADED);
    check_medium();
    check_limit();
    CoUninitialize();
    return failed;
}
