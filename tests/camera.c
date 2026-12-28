/* What a Win32 program gets from a camera through DirectShow (plans/webcam.md): the cameras of
 * CLSID_VideoInputDeviceCategory with the sizes they offer, and the pictures of one of them.
 *
 *   camera-test.exe                                    list the cameras
 *   camera-test.exe N SECONDS [WIDTHxHEIGHT] [OUT.bmp] run camera N (0 is the first) into a sample
 *                                                      grabber and a null renderer
 *
 * Running prints the frames per second, the CPU time this process used per second (all of Wine's
 * capture runs in it) and how many frames differ from the one before; OUT.bmp gets the last one.
 * The time the camera takes to stop is printed too: it must not hang when the camera sends nothing.
 * Exit code: 0 with cameras (list) or changing frames (run), 1 without, 2 on another error.
 * The bench's pretend camera: tools/bench/camera.sh. Built by tests/build.sh. */
#define COBJMACROS
#include <windows.h>
#include <initguid.h>
#include <dshow.h>
#include <stdio.h>
#include <stdlib.h>

/* qedit.h is not in every MinGW */
DEFINE_GUID(clsid_sample_grabber, 0xc1f400a0, 0x3f08, 0x11d3, 0x9f, 0x0b, 0x00, 0x60, 0x08, 0x03, 0x9e, 0x37);
DEFINE_GUID(clsid_null_renderer, 0xc1f400a4, 0x3f08, 0x11d3, 0x9f, 0x0b, 0x00, 0x60, 0x08, 0x03, 0x9e, 0x37);
DEFINE_GUID(iid_sample_grabber, 0x6b652fff, 0x11fe, 0x4fce, 0x92, 0xad, 0x02, 0x66, 0xb5, 0xd7, 0xc7, 0x8f);

typedef struct grabber_cb { const struct grabber_cb_vtbl *vtbl; } grabber_cb;
struct grabber_cb_vtbl
{
    HRESULT (WINAPI *QueryInterface)(grabber_cb *, REFIID, void **);
    ULONG (WINAPI *AddRef)(grabber_cb *);
    ULONG (WINAPI *Release)(grabber_cb *);
    HRESULT (WINAPI *SampleCB)(grabber_cb *, double, IMediaSample *);
    HRESULT (WINAPI *BufferCB)(grabber_cb *, double, BYTE *, LONG);
};
typedef struct grabber { const struct grabber_vtbl *vtbl; } grabber;
struct grabber_vtbl
{
    HRESULT (WINAPI *QueryInterface)(grabber *, REFIID, void **);
    ULONG (WINAPI *AddRef)(grabber *);
    ULONG (WINAPI *Release)(grabber *);
    HRESULT (WINAPI *SetOneShot)(grabber *, BOOL);
    HRESULT (WINAPI *SetMediaType)(grabber *, const AM_MEDIA_TYPE *);
    HRESULT (WINAPI *GetConnectedMediaType)(grabber *, AM_MEDIA_TYPE *);
    HRESULT (WINAPI *SetBufferSamples)(grabber *, BOOL);
    HRESULT (WINAPI *GetCurrentBuffer)(grabber *, LONG *, LONG *);
    HRESULT (WINAPI *GetCurrentSample)(grabber *, IMediaSample **);
    HRESULT (WINAPI *SetCallback)(grabber *, grabber_cb *, LONG);
};

static volatile LONG frames, changes;
static DWORD last_sum;
static BYTE *last_frame;
static LONG last_size;

static HRESULT WINAPI cb_qi(grabber_cb *iface, REFIID iid, void **out)
{
    (void)iid;
    *out = iface; /* asked only for itself */
    return S_OK;
}
static ULONG WINAPI cb_ref(grabber_cb *iface) { (void)iface; return 1; }
static HRESULT WINAPI cb_sample(grabber_cb *iface, double time, IMediaSample *sample)
{
    (void)iface; (void)time; (void)sample;
    return S_OK;
}
static HRESULT WINAPI cb_buffer(grabber_cb *iface, double time, BYTE *data, LONG size)
{
    DWORD sum = 2166136261u;
    LONG i;

    (void)iface; (void)time;
    /* every 61st byte: enough to see a change, and next to no CPU time */
    for (i = 0; i < size; i += 61) sum = (sum ^ data[i]) * 16777619u;
    if (frames && sum != last_sum) changes++;
    last_sum = sum;
    if (size != last_size)
    {
        free(last_frame);
        last_frame = malloc(size);
        last_size = last_frame ? size : 0;
    }
    if (last_frame) memcpy(last_frame, data, size);
    InterlockedIncrement(&frames);
    return S_OK;
}
static const struct grabber_cb_vtbl cb_vtbl = {cb_qi, cb_ref, cb_ref, cb_sample, cb_buffer};
static grabber_cb callback = {&cb_vtbl};

static int failed(const char *what, HRESULT hr)
{
    printf("%s failed: %#lx\n", what, (unsigned long)hr);
    return 2;
}

static IPin *pin_of(IBaseFilter *filter, PIN_DIRECTION wanted)
{
    IEnumPins *pins;
    IPin *pin;

    if (FAILED(IBaseFilter_EnumPins(filter, &pins))) return NULL;
    while (IEnumPins_Next(pins, 1, &pin, NULL) == S_OK)
    {
        PIN_DIRECTION direction;
        if (SUCCEEDED(IPin_QueryDirection(pin, &direction)) && direction == wanted) break;
        IPin_Release(pin);
        pin = NULL;
    }
    IEnumPins_Release(pins);
    return pin;
}

static void free_type(AM_MEDIA_TYPE *type)
{
    CoTaskMemFree(type->pbFormat);
    CoTaskMemFree(type);
}

/* Prints the sizes, or sets the one that is asked for. */
static HRESULT sizes(IPin *pin, LONG width, LONG height)
{
    HRESULT hr, result = width ? VFW_E_INVALIDMEDIATYPE : S_OK;
    IAMStreamConfig *config;
    int count = 0, size = 0, i;
    BYTE caps[256];

    if (FAILED(hr = IPin_QueryInterface(pin, &IID_IAMStreamConfig, (void **)&config))) return hr;
    hr = IAMStreamConfig_GetNumberOfCapabilities(config, &count, &size);
    if (SUCCEEDED(hr) && size > (int)sizeof(caps)) hr = E_FAIL;
    for (i = 0; SUCCEEDED(hr) && i < count; i++)
    {
        AM_MEDIA_TYPE *type;
        if (IAMStreamConfig_GetStreamCaps(config, i, &type, caps) != S_OK) continue;
        if (IsEqualGUID(&type->formattype, &FORMAT_VideoInfo))
        {
            const BITMAPINFOHEADER *h = &((VIDEOINFOHEADER *)type->pbFormat)->bmiHeader;
            const VIDEO_STREAM_CONFIG_CAPS *c = (VIDEO_STREAM_CONFIG_CAPS *)caps;
            if (!width)
                printf("  %ldx%ld, %u bits, up to %.0f frames/s\n", h->biWidth, h->biHeight, h->biBitCount,
                        c->MinFrameInterval ? 1e7 / c->MinFrameInterval : 0.0);
            else if (h->biWidth == width && h->biHeight == height && FAILED(result))
                result = IAMStreamConfig_SetFormat(config, type);
        }
        free_type(type);
    }
    IAMStreamConfig_Release(config);
    return FAILED(hr) ? hr : result;
}

static void write_bmp(const char *path, const BITMAPINFOHEADER *header)
{
    BITMAPFILEHEADER file = {0};
    FILE *out = fopen(path, "wb");

    if (!out) { printf("cannot write %s\n", path); return; }
    file.bfType = 0x4d42;
    file.bfOffBits = sizeof(file) + sizeof(*header);
    file.bfSize = file.bfOffBits + last_size;
    fwrite(&file, sizeof(file), 1, out);
    fwrite(header, sizeof(*header), 1, out);
    fwrite(last_frame, last_size, 1, out);
    fclose(out);
}

static double cpu_seconds(void)
{
    FILETIME created, ended, kernel, user;

    GetProcessTimes(GetCurrentProcess(), &created, &ended, &kernel, &user);
    return ((((ULONGLONG)kernel.dwHighDateTime + user.dwHighDateTime) << 32)
            + kernel.dwLowDateTime + user.dwLowDateTime) / 1e7;
}

static int run(IBaseFilter *camera, int seconds, LONG width, LONG height, const char *bmp)
{
    IPin *from, *to, *next, *end;
    IBaseFilter *grabber_filter, *renderer;
    IGraphBuilder *graph;
    IMediaControl *control;
    BITMAPINFOHEADER header;
    AM_MEDIA_TYPE type;
    grabber *grab;
    double cpu, elapsed;
    DWORD start;
    HRESULT hr;
    int i;

    if (FAILED(hr = CoCreateInstance(&CLSID_FilterGraph, NULL, CLSCTX_INPROC_SERVER, &IID_IGraphBuilder, (void **)&graph)))
        return failed("the filter graph", hr);
    if (FAILED(hr = CoCreateInstance(&clsid_sample_grabber, NULL, CLSCTX_INPROC_SERVER, &IID_IBaseFilter, (void **)&grabber_filter)))
        return failed("the sample grabber", hr);
    if (FAILED(hr = CoCreateInstance(&clsid_null_renderer, NULL, CLSCTX_INPROC_SERVER, &IID_IBaseFilter, (void **)&renderer)))
        return failed("the null renderer", hr);
    IGraphBuilder_AddFilter(graph, camera, L"camera");
    IGraphBuilder_AddFilter(graph, grabber_filter, L"grabber");
    IGraphBuilder_AddFilter(graph, renderer, L"renderer");
    from = pin_of(camera, PINDIR_OUTPUT);
    to = pin_of(grabber_filter, PINDIR_INPUT);
    next = pin_of(grabber_filter, PINDIR_OUTPUT);
    end = pin_of(renderer, PINDIR_INPUT);
    if (!from || !to || !next || !end) return failed("a pin", E_FAIL);
    if (width && FAILED(hr = sizes(from, width, height))) return failed("setting the size", hr);
    IBaseFilter_QueryInterface(grabber_filter, &iid_sample_grabber, (void **)&grab);
    memset(&type, 0, sizeof(type));
    type.majortype = MEDIATYPE_Video;
    type.subtype = MEDIASUBTYPE_RGB24;
    grab->vtbl->SetMediaType(grab, &type);
    grab->vtbl->SetCallback(grab, &callback, 1);
    if (FAILED(hr = IGraphBuilder_Connect(graph, from, to))) return failed("connecting the camera", hr);
    if (FAILED(hr = IGraphBuilder_Connect(graph, next, end))) return failed("connecting the renderer", hr);
    if (FAILED(hr = grab->vtbl->GetConnectedMediaType(grab, &type))) return failed("the format", hr);
    header = ((VIDEOINFOHEADER *)type.pbFormat)->bmiHeader;
    IGraphBuilder_QueryInterface(graph, &IID_IMediaControl, (void **)&control);

    if (FAILED(hr = IMediaControl_Run(control))) return failed("starting", hr);
    for (i = 0; !frames && i < 50; i++) Sleep(100); /* a camera takes a moment for its first picture */
    printf("first frame after %d ms at most\n", (i + 1) * 100);
    InterlockedExchange(&frames, 0);
    changes = 0;
    start = GetTickCount();
    cpu = cpu_seconds();
    Sleep(seconds * 1000);
    elapsed = (GetTickCount() - start) / 1000.0;
    cpu = cpu_seconds() - cpu;
    printf("%ldx%ld: %ld frames in %.1f s, %.1f/s; %ld differ from the one before; CPU %.0f ms per second\n",
            header.biWidth, header.biHeight, frames, elapsed, frames / elapsed, changes, cpu * 1000 / elapsed);
    fflush(stdout);
    start = GetTickCount();
    IMediaControl_Stop(control);
    printf("stopped after %lu ms\n", GetTickCount() - start);
    if (bmp && last_frame) write_bmp(bmp, &header);
    return changes ? 0 : 1;
}

int main(int argc, char **argv)
{
    int wanted = argc > 1 ? atoi(argv[1]) : -1, seconds = argc > 2 ? atoi(argv[2]) : 5, index = 0, result = 1;
    LONG width = 0, height = 0;
    const char *bmp = NULL;
    ICreateDevEnum *devices;
    IEnumMoniker *monikers;
    IMoniker *moniker;
    HRESULT hr;
    int i;

    for (i = 3; i < argc; i++)
        if (sscanf(argv[i], "%ldx%ld", &width, &height) != 2) { width = height = 0; bmp = argv[i]; }
    setvbuf(stdout, NULL, _IONBF, 0);
    CoInitializeEx(NULL, COINIT_MULTITHREADED);
    hr = CoCreateInstance(&CLSID_SystemDeviceEnum, NULL, CLSCTX_INPROC_SERVER, &IID_ICreateDevEnum, (void **)&devices);
    if (FAILED(hr)) return failed("the device enumerator", hr);
    hr = ICreateDevEnum_CreateClassEnumerator(devices, &CLSID_VideoInputDeviceCategory, &monikers, 0);
    if (hr != S_OK) { printf("no cameras (%#lx)\n", (unsigned long)hr); return 1; }
    for (; IEnumMoniker_Next(monikers, 1, &moniker, NULL) == S_OK; index++, IMoniker_Release(moniker))
    {
        IBaseFilter *camera;
        IPropertyBag *bag;
        VARIANT name;

        if (wanted >= 0 && index != wanted) continue;
        VariantInit(&name);
        if (SUCCEEDED(IMoniker_BindToStorage(moniker, NULL, NULL, &IID_IPropertyBag, (void **)&bag)))
        {
            IPropertyBag_Read(bag, L"FriendlyName", &name, NULL);
            IPropertyBag_Release(bag);
        }
        printf("camera %d: %ls\n", index, V_VT(&name) == VT_BSTR ? V_BSTR(&name) : L"(no name)");
        VariantClear(&name);
        hr = IMoniker_BindToObject(moniker, NULL, NULL, &IID_IBaseFilter, (void **)&camera);
        if (FAILED(hr)) { result = failed("  opening it", hr); continue; }
        if (wanted >= 0) return run(camera, seconds, width, height, bmp);
        {
            IPin *pin = pin_of(camera, PINDIR_OUTPUT);
            if (!pin || FAILED(hr = sizes(pin, 0, 0))) result = failed("  its sizes", hr);
            else result = 0;
            if (pin) IPin_Release(pin);
        }
        IBaseFilter_Release(camera);
    }
    if (!index || wanted >= index) printf("no such camera\n");
    return result;
}
