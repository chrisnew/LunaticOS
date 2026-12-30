/* What binding a URL of a protocol without a handler gives: INET_E_UNKNOWN_PROTOCOL,
 * by which a browser knows to run the program registered for it (Wine L0095); and
 * that an FTP folder is one in the XP session (L0096, WIN4WINE_EXTERNAL_SHELL=1),
 * a file and a program's own download not. No server is needed: an address that
 * is handled fails later, with another error.
 *
 *   i686-w64-mingw32-gcc -municode -o url-unknown-protocol.exe url-unknown-protocol.c -lurlmon -lole32 -luuid
 *   (x86_64-w64-mingw32-gcc likewise) */
#define COBJMACROS
#include <windows.h>
#include <urlmon.h>
#include <stdio.h>

static HRESULT stopped;
static DWORD flags;

static HRESULT WINAPI query(IBindStatusCallback *iface, REFIID riid, void **out)
{
    *out = IsEqualGUID(riid, &IID_IUnknown) || IsEqualGUID(riid, &IID_IBindStatusCallback) ? iface : NULL;
    return *out ? S_OK : E_NOINTERFACE;
}
static ULONG WINAPI add_ref(IBindStatusCallback *iface) { (void)iface; return 2; }
static ULONG WINAPI release(IBindStatusCallback *iface) { (void)iface; return 1; }
static HRESULT WINAPI on_start(IBindStatusCallback *iface, DWORD reserved, IBinding *binding)
{ (void)iface; (void)reserved; (void)binding; return S_OK; }
static HRESULT WINAPI priority(IBindStatusCallback *iface, LONG *value) { (void)iface; (void)value; return E_NOTIMPL; }
static HRESULT WINAPI low(IBindStatusCallback *iface, DWORD reserved) { (void)iface; (void)reserved; return S_OK; }
static HRESULT WINAPI progress(IBindStatusCallback *iface, ULONG at, ULONG max, ULONG code, LPCWSTR text)
{ (void)iface; (void)at; (void)max; (void)code; (void)text; return S_OK; }
static HRESULT WINAPI on_stop(IBindStatusCallback *iface, HRESULT result, LPCWSTR text)
{ (void)iface; (void)text; stopped = result; return S_OK; }
static HRESULT WINAPI bind_info(IBindStatusCallback *iface, DWORD *bindf, BINDINFO *info)
{
    DWORD size = info->cbSize;
    (void)iface;
    memset(info, 0, size);
    info->cbSize = size;
    *bindf = flags;
    return S_OK;
}
static HRESULT WINAPI data(IBindStatusCallback *iface, DWORD bscf, DWORD size, FORMATETC *format, STGMEDIUM *medium)
{ (void)iface; (void)bscf; (void)size; (void)format; (void)medium; return S_OK; }
static HRESULT WINAPI object(IBindStatusCallback *iface, REFIID riid, IUnknown *unknown)
{ (void)iface; (void)riid; (void)unknown; return S_OK; }

static IBindStatusCallbackVtbl vtbl = {query, add_ref, release, on_start, priority, low, progress, on_stop,
                                       bind_info, data, object};
static IBindStatusCallback callback = {&vtbl};

/* What binding URL with BINDF gives at once. */
static HRESULT bind_url(const WCHAR *url, DWORD bindf)
{
    IMoniker *moniker;
    IBindCtx *context;
    IUnknown *stream = NULL;
    HRESULT hr;

    flags = bindf;
    stopped = S_FALSE;
    if (FAILED(hr = CreateURLMonikerEx(NULL, url, &moniker, URL_MK_UNIFORM))) return hr;
    CreateAsyncBindCtx(0, &callback, NULL, &context);
    hr = IMoniker_BindToStorage(moniker, context, NULL, &IID_IStream, (void **)&stream);
    if (stream) IUnknown_Release(stream);
    IBindCtx_Release(context);
    IMoniker_Release(moniker);
    return hr;
}

int wmain(void)
{
    /* As a browser window binds, and as URLDownloadToFile does. */
    enum { VIEW = BINDF_ASYNCHRONOUS | BINDF_NEEDFILE, DOWNLOAD = BINDF_ASYNCHRONOUS | BINDF_PULLDATA | BINDF_NEEDFILE };
    BOOL session = GetEnvironmentVariableW(L"WIN4WINE_EXTERNAL_SHELL", NULL, 0) != 0;
    const struct { const WCHAR *url; DWORD bindf; BOOL unknown; } cases[] = {
        {L"w4wtest://host/path", VIEW, TRUE}, {L"w4wtest:something", VIEW, TRUE}, {L"w4wtest://host/a.txt", DOWNLOAD, TRUE},
        {L"ftp://127.0.0.1", VIEW, session}, {L"ftp://127.0.0.1/pub/", VIEW, session}, {L"ftp://127.0.0.1/a.b/pub", VIEW, session},
        {L"ftp://127.0.0.1/pub/file.zip", VIEW, FALSE}, {L"ftp://127.0.0.1/pub/README", DOWNLOAD, FALSE},
        {L"http://127.0.0.1:9/pub/", VIEW, FALSE},
    };
    int failures = 0;
    size_t i;

    CoInitialize(NULL);
    for (i = 0; i < sizeof(cases) / sizeof(*cases); i++)
    {
        HRESULT hr = bind_url(cases[i].url, cases[i].bindf);
        BOOL ok = (hr == INET_E_UNKNOWN_PROTOCOL) == cases[i].unknown &&
                  (!cases[i].unknown || stopped == INET_E_UNKNOWN_PROTOCOL);
        printf("%s %ls (%lx): %08lx, OnStopBinding %08lx\n", ok ? "ok  " : "FAIL", cases[i].url, cases[i].bindf, hr, stopped);
        failures += !ok;
    }
    printf("%s\n", failures ? "FAIL" : "PASS");
    fflush(stdout);
    ExitProcess(failures);   /* not waiting for what still binds */
}
