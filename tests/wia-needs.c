/* What XP's camera service and camera folder need of COM and the wineserver (plans/webcam.md), without a camera:
 *
 *   wia-needs-test.exe      one line for each check; exit code: the number that failed
 *
 * thread    a thread has a DACL (XP's service reads its own thread's, and crashed on none)
 * blanket   CoQueryProxyBlanket, CoSetProxyBlanket and CoCopyProxy work on a proxy
 * enum      IEnumSTATPROPSTG goes from one apartment to another
 * stale     a proxy refuses another apartment's QueryInterface, also after its own apartment has ended
 * propset   vectors, floats and NULL strings survive a property set
 */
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

int main(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    check_thread();
    check_proxies();
    check_propset();
    CoUninitialize();
    return failed;
}
