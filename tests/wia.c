/* What a Win32 program sees of cameras through Windows Image Acquisition (plans/webcam.md): the
 * devices of the WIA service with their properties, a video camera's preview and a picture it takes.
 *
 *   wia-test.exe                       list the devices, open each and list its pictures
 *   wia-test.exe preview SECONDS       the first one's live picture in a window (IWiaVideo, as XP's own
 *                                      folder shows it), and a picture taken after half of that time
 *   wia-test.exe command               the device's own "take a picture" command, by the WIA service
 *
 * Exit code: 0 with at least one device (and a picture, for the last two), 1 with none, 2 on an error.
 * Needs XP's own WIA files in the prefix: Wine's service knows no devices. Built by tests/build.sh. */
#define COBJMACROS
#include <windows.h>
#include <initguid.h>
#include <wia.h>
#include <wiavideo.h>
#include <stdio.h>
#include <stdlib.h>

DEFINE_GUID(clsid_dev_mgr, 0xa1f4e726, 0x8cf1, 0x11d1, 0xbf, 0x92, 0x00, 0x60, 0x08, 0x1e, 0xd8, 0x11);
DEFINE_GUID(iid_dev_mgr, 0x5eb2502a, 0x8cf1, 0x11d1, 0xbf, 0x92, 0x00, 0x60, 0x08, 0x1e, 0xd8, 0x11);
DEFINE_GUID(iid_storage, 0x98b5e8a0, 0x29cc, 0x491a, 0xaa, 0xc0, 0xe6, 0xdb, 0x4f, 0xdc, 0xce, 0xb6);
DEFINE_GUID(clsid_video, 0x3908c3cd, 0x4478, 0x4536, 0xaf, 0x2f, 0x10, 0xc2, 0x5d, 0x4e, 0xf8, 0x9a);
DEFINE_GUID(iid_video, 0xd52920aa, 0xdb88, 0x41f0, 0x94, 0x6c, 0xe0, 0x0d, 0xc0, 0xa1, 0x9c, 0xfa);
DEFINE_GUID(cmd_take_picture, 0xaf933cac, 0xacad, 0x11d2, 0xa0, 0x93, 0x00, 0xc0, 0x4f, 0x72, 0xdc, 0x3c);

static int failed(const char *what, HRESULT hr)
{
    printf("%s failed: %#lx\n", what, (unsigned long)hr);
    return 2;
}

static BOOL read_property(IWiaPropertyStorage *storage, PROPID id, PROPVARIANT *value)
{
    PROPSPEC spec;

    spec.ulKind = PRSPEC_PROPID;
    spec.propid = id;
    PropVariantInit(value);
    return IWiaPropertyStorage_ReadMultiple(storage, 1, &spec, value) == S_OK;
}

static void print_properties(IWiaPropertyStorage *storage, const char *indent)
{
    IEnumSTATPROPSTG *properties;
    STATPROPSTG property;
    PROPVARIANT value;
    HRESULT hr;

    if (FAILED(hr = IWiaPropertyStorage_Enum(storage, &properties))) { failed("Enum", hr); return; }
    while (IEnumSTATPROPSTG_Next(properties, 1, &property, NULL) == S_OK)
    {
        printf("%s%lu %ls = ", indent, property.propid, property.lpwstrName ? property.lpwstrName : L"");
        if (!read_property(storage, property.propid, &value)) printf("(cannot be read)\n");
        else if (value.vt == VT_BSTR) printf("\"%ls\"\n", value.bstrVal ? value.bstrVal : L"");
        else if (value.vt == VT_I4) printf("%ld\n", value.lVal);
        else printf("(type %u)\n", value.vt);
        PropVariantClear(&value);
        CoTaskMemFree(property.lpwstrName);
    }
    IEnumSTATPROPSTG_Release(properties);
}

static void print_children(IWiaItem *item)
{
    IEnumWiaItem *children;
    IWiaItem *child;
    int count = 0;

    if (IWiaItem_EnumChildItems(item, &children) != S_OK) { printf("  no pictures\n"); return; }
    while (IEnumWiaItem_Next(children, 1, &child, NULL) == S_OK)
    {
        IWiaPropertyStorage *storage;
        PROPVARIANT name;
        if (SUCCEEDED(IWiaItem_QueryInterface(child, &iid_storage, (void **)&storage)))
        {
            if (read_property(storage, 4098 /* WIA_IPA_ITEM_NAME */, &name)) printf("  picture %ls\n", name.bstrVal);
            PropVariantClear(&name);
            IWiaPropertyStorage_Release(storage);
        }
        IWiaItem_Release(child);
        count++;
    }
    IEnumWiaItem_Release(children);
    printf("  %d pictures\n", count);
}

static int preview(IWiaPropertyStorage *root, BSTR id, int seconds)
{
    BSTR file = NULL;
    IWiaVideo *video;
    PROPVARIANT folder;
    WIAVIDEO_STATE state;
    DWORD start;
    HWND window;
    HRESULT hr;
    int result = 1, i;
    MSG msg;

    window = CreateWindowW(L"Static", L"wia-test", WS_OVERLAPPEDWINDOW | WS_VISIBLE | WS_CLIPCHILDREN, 100, 60, 500, 420,
                           NULL, NULL, NULL, NULL);
    if (FAILED(hr = CoCreateInstance(&clsid_video, NULL, CLSCTX_INPROC_SERVER, &iid_video, (void **)&video)))
        return failed("WiaVideo", hr);
    if (read_property(root, WIA_DPV_IMAGES_DIRECTORY, &folder))
    {
        printf("pictures go to %ls\n", folder.bstrVal);
        if (FAILED(hr = IWiaVideo_put_ImagesDirectory(video, folder.bstrVal))) failed("put_ImagesDirectory", hr);
    }
    start = GetTickCount();
    if (FAILED(hr = IWiaVideo_CreateVideoByWiaDevID(video, id, window, TRUE, TRUE))) return failed("CreateVideoByWiaDevID", hr);
    printf("preview after %lu ms\n", GetTickCount() - start);
    for (i = 0; i < seconds * 20; i++)
    {
        while (PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE)) { TranslateMessage(&msg); DispatchMessageW(&msg); }
        Sleep(50);
        if (i != seconds * 10) continue;
        IWiaVideo_GetCurrentState(video, &state);
        start = GetTickCount();
        if (FAILED(hr = IWiaVideo_TakePicture(video, &file))) result = failed("TakePicture", hr);
        else { printf("picture %ls after %lu ms (state %d)\n", file, GetTickCount() - start, state); result = 0; }
    }
    IWiaVideo_DestroyVideo(video);
    IWiaVideo_Release(video);
    return result;
}

int main(int argc, char **argv)
{
    IEnumWIA_DEV_INFO *devices;
    IWiaPropertyStorage *info, *storage;
    IWiaDevMgr *manager;
    int count = 0, result = 0;
    IWiaItem *root, *item;
    PROPVARIANT id;
    HRESULT hr;

    setvbuf(stdout, NULL, _IONBF, 0);
    CoInitialize(NULL);
    hr = CoCreateInstance(&clsid_dev_mgr, NULL, CLSCTX_LOCAL_SERVER, &iid_dev_mgr, (void **)&manager);
    if (FAILED(hr)) return failed("the WIA device manager", hr);
    hr = IWiaDevMgr_EnumDeviceInfo(manager, WIA_DEVINFO_ENUM_LOCAL, &devices);
    if (FAILED(hr)) return failed("EnumDeviceInfo", hr);
    while (IEnumWIA_DEV_INFO_Next(devices, 1, &info, NULL) == S_OK)
    {
        printf("device %d\n", count++);
        if (argc < 2) print_properties(info, "  ");
        if (!read_property(info, WIA_DIP_DEV_ID, &id)) return failed("  its ID", E_FAIL);
        if (FAILED(hr = IWiaDevMgr_CreateDevice(manager, id.bstrVal, &root))) { result = failed("  CreateDevice", hr); continue; }
        IWiaItem_QueryInterface(root, &iid_storage, (void **)&storage);
        if (argc < 2) { print_properties(storage, "    "); print_children(root); }
        else if (!strcmp(argv[1], "preview")) return preview(storage, id.bstrVal, argc > 2 ? atoi(argv[2]) : 6);
        else
        {
            hr = IWiaItem_DeviceCommand(root, 0, &cmd_take_picture, &item);
            if (hr != S_OK) return failed("  taking a picture", hr);
            print_children(root);
            return 0;
        }
    }
    if (!count) printf("no devices\n");
    return count ? result : 1;
}
