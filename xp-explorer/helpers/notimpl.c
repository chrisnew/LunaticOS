/* Stand-ins for the XP programs LunaticOS does not have (plans/dead-ends.md).
 *
 * One source, built under five names by bridge-wm/build.sh and installed into
 * the 32-bit system directory (w4w extras) only where XP's own file is
 * missing:
 *   hnetwiz.dll   "Set up a home or small office network" (HomeNetWizardRunDll)
 *   wzcdlg.dll    "Set up a wireless network ..." (FlashConfigCreateNetwork)
 *   netshell.dll  "Create a connection to the network at your workplace" (StartNCW)
 *   ncpa.cpl      Network Connections, Properties of My Network Places, and the
 *                 server of XP's Network Connections folder (see below)
 *   telephon.cpl  Phone and Modem Options: no modem is installed
 * and, in all of them, the in-process servers of the drop targets that "E-mail
 * this file" and "Print pictures" ask for (see below).
 * What it does depends on the file's own name (see "programs"): it says "Not
 * implemented yet.", or what it knows better, in an information box, or, where a Linux program does the
 * job, starts that through /usr/bin/env, as iexplore.exe does, and says it only
 * when the program is not installed. As a control panel item it takes its
 * icon from XP's files below C:\xp, when there. Public Win32 APIs only. */
#ifndef UNICODE
#define UNICODE
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cpl.h>
#include <shellapi.h>
#include <objbase.h>
#include <oleidl.h>
#include <stdio.h>
#include <wchar.h>

static HINSTANCE module;

static const struct
{
    const WCHAR *file;      /* this file's name without its extension */
    const WCHAR *title;     /* the entry's name */
    const WCHAR *info;      /* the control panel item's description */
    const WCHAR *program;   /* the Linux program that does it, or NULL */
    const WCHAR *icons;     /* XP's file with the icon (icon 0), or NULL */
    const WCHAR *answer;    /* what it says, or NULL: not implemented yet */
} programs[] = {
    {L"hnetwiz", L"Network Setup", L"", NULL, NULL, NULL},
    {L"wzcdlg", L"Wireless Network Setup", L"", NULL, NULL, NULL},
    {L"netshell", L"New Connection Wizard", L"", NULL, NULL, NULL},
    {L"ncpa", L"Network Connections", L"Connect to other computers, networks and the Internet.",
     L"nm-connection-editor", L"C:\\xp\\tray\\netshell.dll", NULL},
    {L"telephon", L"Phone and Modem Options", L"Modems and dialing rules.", NULL, L"C:\\xp\\telephon.cpl",
     L"No modem is installed on this computer."},
};

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, void *reserved)
{
    (void)reserved;
    if (reason == DLL_PROCESS_ATTACH)
    {
        module = instance;
        DisableThreadLibraryCalls(instance);
    }
    return TRUE;
}

static int which(void)
{
    WCHAR path[MAX_PATH], *name, *dot;
    GetModuleFileNameW(module, path, MAX_PATH);
    name = wcsrchr(path, '\\');
    name = name ? name + 1 : path;
    if ((dot = wcsrchr(name, '.'))) *dot = 0;
    for (int i = 0; i < (int)ARRAYSIZE(programs); i++)
        if (!_wcsicmp(name, programs[i].file)) return i;
    return 0;
}

/* Run "/usr/bin/env -u WINEDEBUG -u WINEDLLOVERRIDES /bin/sh -c SCRIPT", as iexplore.exe does. */
static BOOL sh(const WCHAR *script)
{
    STARTUPINFOW startup = {.cb = sizeof(startup)};
    PROCESS_INFORMATION process;
    WCHAR line[512];
    swprintf(line, ARRAYSIZE(line), L"/usr/bin/env -u WINEDEBUG -u WINEDLLOVERRIDES /bin/sh -c \"%ls\"", script);
    if (!CreateProcessW(L"Z:\\usr\\bin\\env", line, NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, NULL,
                        &startup, &process))
        return FALSE;
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    return TRUE;
}

/* Is the Linux program PROGRAM installed? Looked up in the usual directories, as the Unix
 * PATH is not what a Windows process sees. */
static BOOL installed(const WCHAR *program)
{
    static const WCHAR *const directories[] = {L"Z:\\usr\\bin\\", L"Z:\\usr\\local\\bin\\", L"Z:\\bin\\"};
    for (int i = 0; i < (int)ARRAYSIZE(directories); i++)
    {
        WCHAR path[MAX_PATH];
        swprintf(path, ARRAYSIZE(path), L"%ls%ls", directories[i], program);
        if (GetFileAttributesW(path) != INVALID_FILE_ATTRIBUTES) return TRUE;
    }
    return FALSE;
}

static void run(HWND owner)
{
    int i = which();
    WCHAR script[256];
    if (programs[i].program && installed(programs[i].program))
    {
        swprintf(script, ARRAYSIZE(script), L"exec %ls", programs[i].program);
        if (sh(script)) return;
    }
    MessageBoxW(owner, programs[i].answer ? programs[i].answer : L"Not implemented yet.", programs[i].title,
                MB_OK | MB_ICONINFORMATION);
}

/* rundll32's entry points: void CALLBACK Entry(HWND, HINSTANCE, LPSTR, int) */
void CALLBACK HomeNetWizardRunDll(HWND owner, HINSTANCE instance, LPSTR line, int show)
{
    (void)instance; (void)line; (void)show;
    run(owner);
}

void CALLBACK FlashConfigCreateNetwork(HWND owner, HINSTANCE instance, LPSTR line, int show)
{
    (void)instance; (void)line; (void)show;
    run(owner);
}

void CALLBACK StartNCW(HWND owner, HINSTANCE instance, LPSTR line, int show)
{
    (void)instance; (void)line; (void)show;
    run(owner);
}

LONG APIENTRY CPlApplet(HWND owner, UINT message, LPARAM param1, LPARAM param2)
{
    int i = which();
    (void)param1;
    switch (message)
    {
    case CPL_INIT:
        return TRUE;
    case CPL_GETCOUNT:
        return 1;
    case CPL_INQUIRE:
    {
        CPLINFO *info = (CPLINFO *)param2;
        info->idIcon = CPL_DYNAMIC_RES;
        info->idName = CPL_DYNAMIC_RES;
        info->idInfo = CPL_DYNAMIC_RES;
        info->lData = 0;
        return TRUE;
    }
    case CPL_NEWINQUIRE:
    {
        NEWCPLINFOW *info = (NEWCPLINFOW *)param2;
        memset(info, 0, sizeof(*info));
        info->dwSize = sizeof(*info);
        if (programs[i].icons) info->hIcon = ExtractIconW(module, programs[i].icons, 0);
        wcsncpy(info->szName, programs[i].title, ARRAYSIZE(info->szName) - 1);
        wcsncpy(info->szInfo, programs[i].info, ARRAYSIZE(info->szInfo) - 1);
        return TRUE;
    }
    case CPL_DBLCLK:
        run(owner);
        return TRUE;
    }
    return 0;
}

/* The Network Connections folder, {7007ACC7-3202-11D1-AAD2-00805FC1270E}, which
 * "View network connections" in My Network Places browses to: XP's netshell.dll
 * serves it and is not here, so the class had no server and the task did
 * nothing. This server makes no folder: asked to create one it runs the same
 * as the control panel item (the connection editor) and fails, as before, so
 * the folder window does not open. Once per second at most: Explorer asks
 * again when it retries. Only for a thread with a visible window, that is a
 * folder window browsing to it: the Start menu creates the class from a
 * background thread while it builds "Connect To", and the editor then opened at
 * every login (dead-ends.md task 10). */
static const GUID CLSID_NetworkConnections =
    {0x7007ACC7, 0x3202, 0x11D1, {0xAA, 0xD2, 0x00, 0x80, 0x5F, 0xC1, 0x27, 0x0E}};

/* Drop targets that the folder tasks create (asking for IDropTarget) and drop the
 * selected files on, which here answer the drop with "Not implemented yet.":
 * the Mail Recipient, {9E56BE60-C50F-11CF-9A2C-00A0C90A90CE}, of "E-mail this
 * file" (XP's is sendmail.dll, not registered), and the Photo Printing Wizard,
 * {60FD46DE-F830-4894-A628-6FA81BC0190D}, of "Print pictures" when XP's
 * photowiz.dll was not extracted (w4w extras registers it over this). */
static const GUID CLSID_MailRecipient =
    {0x9E56BE60, 0xC50F, 0x11CF, {0x9A, 0x2C, 0x00, 0xA0, 0xC9, 0x0A, 0x90, 0xCE}};
static const GUID CLSID_PhotoPrinting =
    {0x60FD46DE, 0xF830, 0x4894, {0xA6, 0x28, 0x6F, 0xA8, 0x1B, 0xC0, 0x19, 0x0D}};

struct target
{
    IDropTarget iface;
    const WCHAR *title;
};

static HRESULT WINAPI target_query(IDropTarget *iface, REFIID riid, void **out)
{
    if (IsEqualIID(riid, &IID_IUnknown) || IsEqualIID(riid, &IID_IDropTarget))
    {
        *out = iface;
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI target_ref(IDropTarget *iface)
{
    (void)iface;
    return 2;
}

static HRESULT WINAPI target_enter(IDropTarget *iface, IDataObject *data, DWORD keys, POINTL point, DWORD *effect)
{
    (void)iface; (void)data; (void)keys; (void)point;
    *effect = DROPEFFECT_COPY;
    return S_OK;
}

static HRESULT WINAPI target_over(IDropTarget *iface, DWORD keys, POINTL point, DWORD *effect)
{
    (void)iface; (void)keys; (void)point;
    *effect = DROPEFFECT_COPY;
    return S_OK;
}

static HRESULT WINAPI target_leave(IDropTarget *iface)
{
    (void)iface;
    return S_OK;
}

static HRESULT WINAPI target_drop(IDropTarget *iface, IDataObject *data, DWORD keys, POINTL point, DWORD *effect)
{
    (void)data; (void)keys; (void)point;
    MessageBoxW(NULL, L"Not implemented yet.", CONTAINING_RECORD(iface, struct target, iface)->title,
                MB_OK | MB_ICONINFORMATION);
    *effect = DROPEFFECT_NONE;
    return S_OK;
}

static IDropTargetVtbl target_vtbl = {target_query, target_ref, target_ref, target_enter, target_over,
                                      target_leave, target_drop};
static struct target mail_target = {{&target_vtbl}, L"E-mail this file"};
static struct target print_target = {{&target_vtbl}, L"Print Pictures"};

static HRESULT WINAPI factory_query(IClassFactory *iface, REFIID riid, void **out)
{
    if (IsEqualIID(riid, &IID_IUnknown) || IsEqualIID(riid, &IID_IClassFactory))
    {
        *out = iface;
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI factory_ref(IClassFactory *iface)
{
    (void)iface;
    return 2;
}

static HRESULT WINAPI mail_create(IClassFactory *iface, IUnknown *outer, REFIID riid, void **out)
{
    (void)iface;
    *out = NULL;
    if (outer) return CLASS_E_NOAGGREGATION;
    return target_query(&mail_target.iface, riid, out);
}

static HRESULT WINAPI print_create(IClassFactory *iface, IUnknown *outer, REFIID riid, void **out)
{
    (void)iface;
    *out = NULL;
    if (outer) return CLASS_E_NOAGGREGATION;
    return target_query(&print_target.iface, riid, out);
}

static BOOL CALLBACK find_visible(HWND window, LPARAM found)
{
    if (!IsWindowVisible(window)) return TRUE;
    *(BOOL *)found = TRUE;
    return FALSE;
}

static BOOL thread_has_window(void)
{
    BOOL found = FALSE;
    EnumThreadWindows(GetCurrentThreadId(), find_visible, (LPARAM)&found);
    return found;
}

static HRESULT WINAPI factory_create(IClassFactory *iface, IUnknown *outer, REFIID riid, void **out)
{
    static DWORD last;
    DWORD now = GetTickCount();
    (void)iface; (void)riid;
    *out = NULL;
    if (outer) return CLASS_E_NOAGGREGATION;
    if (!thread_has_window()) return E_FAIL;
    if (!last || now - last > 1000) run(NULL);
    last = now ? now : 1;
    return E_FAIL;
}

static HRESULT WINAPI factory_lock(IClassFactory *iface, BOOL lock)
{
    (void)iface; (void)lock;
    return S_OK;
}

static IClassFactoryVtbl factory_vtbl = {factory_query, factory_ref, factory_ref, factory_create, factory_lock};
static IClassFactory factory = {&factory_vtbl};
static IClassFactoryVtbl mail_vtbl = {factory_query, factory_ref, factory_ref, mail_create, factory_lock};
static IClassFactory mail_factory = {&mail_vtbl};
static IClassFactoryVtbl print_vtbl = {factory_query, factory_ref, factory_ref, print_create, factory_lock};
static IClassFactory print_factory = {&print_vtbl};

HRESULT WINAPI DllGetClassObject(REFCLSID clsid, REFIID riid, void **out)
{
    *out = NULL;
    if (IsEqualCLSID(clsid, &CLSID_NetworkConnections)) return factory_query(&factory, riid, out);
    if (IsEqualCLSID(clsid, &CLSID_MailRecipient)) return factory_query(&mail_factory, riid, out);
    if (IsEqualCLSID(clsid, &CLSID_PhotoPrinting)) return factory_query(&print_factory, riid, out);
    return CLASS_E_CLASSNOTAVAILABLE;
}

HRESULT WINAPI DllCanUnloadNow(void)
{
    return S_FALSE;
}
