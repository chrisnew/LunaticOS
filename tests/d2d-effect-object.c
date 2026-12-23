/* An effect of a program's own in Direct2D, whose factory hands out an IUnknown
 * that is not its ID2D1EffectImpl (as .NET's COM objects do). Direct2D has to ask
 * for the interface; Wine took the pointer as it was and called past the IUnknown's
 * methods. Needs Windows 7 with the platform update or later (XP has no Direct2D). */
#define COBJMACROS
#define INITGUID
#include <windows.h>
#include <d3d11.h>
#include <dxgi.h>
#include <d2d1_1.h>
#include <d2d1effectauthor.h>
#include <stdio.h>

static const GUID effect_id = {0x3c1a5f0e, 0x52d7, 0x4b7e, {0x9a, 0x61, 0x0d, 0x5e, 0x2f, 0x48, 0x7c, 0x13}};
static const WCHAR effect_xml[] =
    L"<?xml version='1.0'?><Effect>"
    L"<Property name='DisplayName' type='string' value='Probe'/>"
    L"<Property name='Author' type='string' value='LunaticOS'/>"
    L"<Property name='Category' type='string' value='Test'/>"
    L"<Property name='Description' type='string' value='Passes its input on'/>"
    L"<Inputs><Input name='Source'/></Inputs></Effect>";

static LONG refs, wrong_calls, initialized;
static BOOL has_impl = TRUE;

/* The IUnknown, with more methods behind it than it has, to catch wrong calls. */
struct unknown_vtbl
{
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(void *, REFIID, void **);
    ULONG (STDMETHODCALLTYPE *AddRef)(void *);
    ULONG (STDMETHODCALLTYPE *Release)(void *);
    HRESULT (STDMETHODCALLTYPE *beyond)(void *, void *, void *);
};
static const struct unknown_vtbl unknown_vtbl;
static ID2D1EffectImplVtbl impl_vtbl;
static const struct unknown_vtbl *unknown = &unknown_vtbl;
static const ID2D1EffectImplVtbl *impl = &impl_vtbl;

static HRESULT STDMETHODCALLTYPE object_QueryInterface(void *iface, REFIID iid, void **out)
{
    (void)iface;
    *out = NULL;
    if (IsEqualGUID(iid, &IID_IUnknown)) *out = &unknown;
    else if (has_impl && IsEqualGUID(iid, &IID_ID2D1EffectImpl)) *out = &impl;
    else return E_NOINTERFACE;
    InterlockedIncrement(&refs);
    return S_OK;
}

static ULONG STDMETHODCALLTYPE object_AddRef(void *iface)
{
    (void)iface;
    return InterlockedIncrement(&refs);
}

static ULONG STDMETHODCALLTYPE object_Release(void *iface)
{
    (void)iface;
    return InterlockedDecrement(&refs);
}

static HRESULT STDMETHODCALLTYPE unknown_beyond(void *iface, void *context, void *graph)
{
    (void)iface; (void)context; (void)graph;
    InterlockedIncrement(&wrong_calls);
    return S_OK;
}

static const struct unknown_vtbl unknown_vtbl =
    {object_QueryInterface, object_AddRef, object_Release, unknown_beyond};

/* MinGW's headers only name ID2D1TransformGraph: its methods in order, as documented. */
struct graph_vtbl
{
    void *QueryInterface, *AddRef, *Release, *GetInputCount, *SetSingleTransformNode, *AddNode, *RemoveNode,
            *SetOutputNode, *ConnectNode, *ConnectToEffectInput, *Clear;
    HRESULT (STDMETHODCALLTYPE *SetPassthroughGraph)(ID2D1TransformGraph *, UINT32);
};

static HRESULT pass_through(ID2D1TransformGraph *graph)
{
    return (*(const struct graph_vtbl **)graph)->SetPassthroughGraph(graph, 0);
}

static HRESULT STDMETHODCALLTYPE impl_Initialize(ID2D1EffectImpl *iface, ID2D1EffectContext *context,
        ID2D1TransformGraph *graph)
{
    (void)context;
    if ((void *)iface == (void *)&impl) InterlockedIncrement(&initialized);
    return pass_through(graph);
}

static HRESULT STDMETHODCALLTYPE impl_PrepareForRender(ID2D1EffectImpl *iface, D2D1_CHANGE_TYPE type)
{
    (void)iface; (void)type;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE impl_SetGraph(ID2D1EffectImpl *iface, ID2D1TransformGraph *graph)
{
    (void)iface;
    return pass_through(graph);
}

static HRESULT STDMETHODCALLTYPE create_object(IUnknown **object)
{
    InterlockedIncrement(&refs);
    *object = (IUnknown *)&unknown;
    return S_OK;
}

static int failures;
static void check(BOOL ok, const char *what)
{
    printf("%s: %s\n", ok ? "ok" : "FAILED", what);
    if (!ok) failures++;
}

#define NEED(call) do { HRESULT hr_ = (call); if (FAILED(hr_)) { \
    printf("SKIP: %s: %#lx\n", #call, (unsigned long)hr_); return 2; } } while (0)

int main(void)
{
    ID3D11Device *d3d;
    IDXGIDevice *dxgi;
    ID2D1Factory1 *factory;
    ID2D1Device *device;
    ID2D1DeviceContext *context;
    ID2D1Effect *effect = NULL;
    HRESULT hr;

    impl_vtbl.Base.QueryInterface = (void *)object_QueryInterface;
    impl_vtbl.Base.AddRef = (void *)object_AddRef;
    impl_vtbl.Base.Release = (void *)object_Release;
    impl_vtbl.Initialize = impl_Initialize;
    impl_vtbl.PrepareForRender = impl_PrepareForRender;
    impl_vtbl.SetGraph = impl_SetGraph;

    NEED(D3D11CreateDevice(NULL, D3D_DRIVER_TYPE_WARP, NULL, D3D11_CREATE_DEVICE_BGRA_SUPPORT, NULL, 0,
            D3D11_SDK_VERSION, &d3d, NULL, NULL));
    NEED(ID3D11Device_QueryInterface(d3d, &IID_IDXGIDevice, (void **)&dxgi));
    NEED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, &IID_ID2D1Factory1, NULL, (void **)&factory));
    NEED(factory->lpVtbl->CreateDevice(factory, dxgi, &device));
    NEED(device->lpVtbl->CreateDeviceContext(device, D2D1_DEVICE_CONTEXT_OPTIONS_NONE, &context));
    NEED(factory->lpVtbl->RegisterEffectFromString(factory, &effect_id, effect_xml, NULL, 0, create_object));

    hr = context->lpVtbl->CreateEffect(context, &effect_id, &effect);
    check(SUCCEEDED(hr) && effect, "the effect is created");
    check(!wrong_calls, "nothing is called behind the IUnknown's own methods");
    check(initialized == 1, "Initialize is called once, on the ID2D1EffectImpl");
    check(refs == 1, "Direct2D holds one reference");
    if (SUCCEEDED(hr) && effect) IUnknown_Release((IUnknown *)effect);
    check(!refs, "releasing the effect releases the object");

    has_impl = FALSE;
    refs = wrong_calls = 0;
    effect = NULL;
    hr = context->lpVtbl->CreateEffect(context, &effect_id, &effect);
    check(FAILED(hr) && !effect, "an object without ID2D1EffectImpl is refused");
    check(!wrong_calls && !refs, "and is released without a call");

    printf(failures ? "FAIL\n" : "PASS\n");
    return failures != 0;
}
