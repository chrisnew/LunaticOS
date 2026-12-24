/* Direct3D 9 and 11 for tests/d3d-renderer.c; tests/d3d-renderer-8.c compiles it for Direct3D 8. */
#include "d3d-renderer.h"
#ifdef USE_D3D8
#include <d3d8.h>
#define D3D IDirect3D8
#define DEVICE IDirect3DDevice8
#define IDENTIFIER D3DADAPTER_IDENTIFIER8
#define CAPS D3DCAPS8
#define VIEWPORT D3DVIEWPORT8
#define CREATE create8()
#define D3D_CALL(name) IDirect3D8_##name
#define CALL(name) IDirect3DDevice8_##name
#define SET_FVF IDirect3DDevice8_SetVertexShader
#define RUN d3d8_case
#else
#include <d3d9.h>
#include <d3d11.h>
#define D3D IDirect3D9
#define DEVICE IDirect3DDevice9
#define IDENTIFIER D3DADAPTER_IDENTIFIER9
#define CAPS D3DCAPS9
#define VIEWPORT D3DVIEWPORT9
#define CREATE Direct3DCreate9(D3D_SDK_VERSION)
#define D3D_CALL(name) IDirect3D9_##name
#define CALL(name) IDirect3DDevice9_##name
#define SET_FVF IDirect3DDevice9_SetFVF
#define RUN d3d9_case
#endif

#ifdef USE_D3D8  /* MinGW has no 64-bit import library for it */
static IDirect3D8 *create8(void)
{
    IDirect3D8 *(WINAPI *create)(UINT) = (void *)GetProcAddress(LoadLibraryA("d3d8.dll"), "Direct3DCreate8");
    return create ? create(D3D_SDK_VERSION) : NULL;
}
#endif

void RUN(void)
{
    struct { float x, y, z, rhw; DWORD color; } square[4] =
        {{160, 120, 0.5f, 1, GREEN}, {480, 120, 0.5f, 1, GREEN}, {160, 360, 0.5f, 1, GREEN}, {480, 360, 0.5f, 1, GREEN}};
    D3DPRESENT_PARAMETERS present = {0};
    D3DDISPLAYMODE mode = {0};
    HRESULT hr = S_OK, draw = S_OK;
    IDENTIFIER id;
    DEVICE *device;
    CAPS caps;
    D3D *d3d;

    make_window(WS_OVERLAPPEDWINDOW);
    if (!(d3d = CREATE))
    {
        say("create", "NO");
        loaded();
        return;
    }
    if (SUCCEEDED(D3D_CALL(GetAdapterIdentifier)(d3d, 0, 0, &id))) say("adapter", "%s", id.Description);
    memset(&caps, 0, sizeof(caps));
    if (result("caps", D3D_CALL(GetDeviceCaps)(d3d, 0, D3DDEVTYPE_HAL, &caps)))
        say("shaders", "vertex %lu.%lu, pixel %lu.%lu, textures up to %lu", D3DSHADER_VERSION_MAJOR(caps.VertexShaderVersion),
            D3DSHADER_VERSION_MINOR(caps.VertexShaderVersion), D3DSHADER_VERSION_MAJOR(caps.PixelShaderVersion),
            D3DSHADER_VERSION_MINOR(caps.PixelShaderVersion), caps.MaxTextureWidth);
    D3D_CALL(GetAdapterDisplayMode)(d3d, 0, &mode);
    result("type", D3D_CALL(CheckDeviceType)(d3d, 0, D3DDEVTYPE_HAL, mode.Format, mode.Format, TRUE));
    present.Windowed = TRUE;
    present.SwapEffect = D3DSWAPEFFECT_DISCARD;
    present.BackBufferFormat = mode.Format;
#ifndef USE_D3D8
    present.PresentationInterval = D3DPRESENT_INTERVAL_IMMEDIATE;
#endif
    hr = D3D_CALL(CreateDevice)(d3d, 0, D3DDEVTYPE_HAL, window, D3DCREATE_SOFTWARE_VERTEXPROCESSING, &present, &device);
    if (result("HAL", hr))
    {
        VIEWPORT viewport = {0, 0, WIDTH, HEIGHT, 0, 1};
        CALL(SetViewport)(device, &viewport);
        CALL(SetRenderState)(device, D3DRS_LIGHTING, FALSE);
        SET_FVF(device, D3DFVF_XYZRHW | D3DFVF_DIFFUSE);
        begin();
        do
        {
            CALL(Clear)(device, 0, NULL, D3DCLEAR_TARGET, BLUE, 1, 0);
            CALL(BeginScene)(device);
            draw = CALL(DrawPrimitiveUP)(device, D3DPT_TRIANGLESTRIP, 2, square, sizeof(square[0]));
            CALL(EndScene)(device);
            hr = CALL(Present)(device, NULL, NULL, NULL, NULL);
        } while (more());
        report();
        result("draw", draw);
        result("present", hr);
        loaded();
        shown(GREEN, BLUE);
    }
    else loaded();
}

#ifndef USE_D3D8
void d3d11_case(void)
{
    static const struct { D3D_DRIVER_TYPE type; const char *name; } types[] =
        {{D3D_DRIVER_TYPE_HARDWARE, "hardware"}, {D3D_DRIVER_TYPE_WARP, "WARP"}};
    static const D3D_FEATURE_LEVEL levels[] = {D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_1, D3D_FEATURE_LEVEL_10_0,
                                               D3D_FEATURE_LEVEL_9_3, D3D_FEATURE_LEVEL_9_1};
    ID3D11DeviceContext *context;
    D3D_FEATURE_LEVEL level;
    ID3D11Device *device;
    unsigned int i;

    for (i = 0; i < ARRAYSIZE(types); i++)
    {
        HRESULT hr = D3D11CreateDevice(NULL, types[i].type, NULL, 0, levels, ARRAYSIZE(levels), D3D11_SDK_VERSION, &device, &level, &context);
        if (result(types[i].name, hr)) say("level", "%d.%d", level >> 12, level >> 8 & 15);
    }
    loaded();
}
#endif
