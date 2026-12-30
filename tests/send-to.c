/* Drop files on the targets of XP's Send To menu, as the menu and "E-mail this file" do, without the menu.
 *
 *   send-to-test.exe mail|desktop|documents FOLDER NAME...
 *
 * NAMEs are files or folders in FOLDER (a Windows path), all dropped at once; "*" stands for all files (not
 * folders). Run it as startmenu.exe in the session's prefix, so that XP's shell32 gives the data object
 * (AppDefaults). Mail: tools/bench/mail-program.py shows what came of it; with another mail program a new message
 * opens. Ends 4 s after the drop.
 * Exit code 0 when the target took the drop. */
#define COBJMACROS
#ifndef UNICODE
#define UNICODE
#endif
#include <initguid.h>
#include <windows.h>
#include <shlobj.h>
#include <stdio.h>

DEFINE_GUID(target_mail, 0x9E56BE60, 0xC50F, 0x11CF, 0x9A, 0x2C, 0x00, 0xA0, 0xC9, 0x0A, 0x90, 0xCE);
DEFINE_GUID(target_desktop, 0x9E56BE61, 0xC50F, 0x11CF, 0x9A, 0x2C, 0x00, 0xA0, 0xC9, 0x0A, 0x90, 0xCE);
DEFINE_GUID(target_documents, 0xECF03A32, 0x103D, 0x11D2, 0x85, 0x4D, 0x00, 0x60, 0x08, 0x05, 0x93, 0x67);

static void pump(DWORD ms)
{
    DWORD end = GetTickCount() + ms;
    MSG message;
    while ((LONG)(end - GetTickCount()) > 0)
    {
        MsgWaitForMultipleObjects(0, NULL, FALSE, 50, QS_ALLINPUT);
        while (PeekMessageW(&message, NULL, 0, 0, PM_REMOVE)) DispatchMessageW(&message);
    }
}

int wmain(int argc, WCHAR **argv)
{
    LPITEMIDLIST folder_id = NULL, items[512];
    IShellFolder *desktop, *folder;
    IDataObject *data;
    IDropTarget *target;
    const GUID *class;
    POINTL point = {0, 0};
    DWORD effect = DROPEFFECT_COPY | DROPEFFECT_MOVE | DROPEFFECT_LINK;
    UINT count = 0;
    HRESULT hr;

    if (argc < 4) return 2;
    class = !wcscmp(argv[1], L"mail") ? &target_mail : !wcscmp(argv[1], L"desktop") ? &target_desktop : &target_documents;
    OleInitialize(NULL);
    SHGetDesktopFolder(&desktop);
    if (FAILED(hr = IShellFolder_ParseDisplayName(desktop, NULL, NULL, argv[2], NULL, &folder_id, NULL)) ||
        FAILED(hr = IShellFolder_BindToObject(desktop, folder_id, NULL, &IID_IShellFolder, (void **)&folder)))
    {
        printf("no folder %ls: %08lx\n", argv[2], hr);
        return 2;
    }
    if (!wcscmp(argv[3], L"*"))
    {
        IEnumIDList *list;
        if (IShellFolder_EnumObjects(folder, NULL, SHCONTF_NONFOLDERS, &list) == S_OK)
            while (count < ARRAYSIZE(items) && IEnumIDList_Next(list, 1, &items[count], NULL) == S_OK) count++;
    }
    else for (int i = 3; i < argc && count < ARRAYSIZE(items); i++, count++)
        if (FAILED(hr = IShellFolder_ParseDisplayName(folder, NULL, NULL, argv[i], NULL, &items[count], NULL)))
        {
            printf("no file %ls: %08lx\n", argv[i], hr);
            return 2;
        }
    hr = IShellFolder_GetUIObjectOf(folder, NULL, count, (LPCITEMIDLIST *)items, &IID_IDataObject, NULL, (void **)&data);
    if (SUCCEEDED(hr)) hr = CoCreateInstance(class, NULL, CLSCTX_INPROC_SERVER, &IID_IDropTarget, (void **)&target);
    if (FAILED(hr))
    {
        printf("no data object or target: %08lx\n", hr);
        return 1;
    }
    hr = IDropTarget_DragEnter(target, data, MK_LBUTTON, point, &effect);
    printf("%u items: enter %08lx effect %lu", count, hr, effect);
    if (hr == S_OK && effect)
    {
        hr = IDropTarget_Drop(target, data, MK_LBUTTON, point, &effect);
        printf(", drop %08lx effect %lu", hr, effect);
    }
    printf("\n");
    fflush(stdout);
    pump(hr == S_OK ? 4000 : 0); /* mail is sent from a thread of its own */
    return hr == S_OK ? 0 : 1;
}
