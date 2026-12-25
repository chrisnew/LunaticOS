/* Control Panel's Security Center: XP's own window, with a service of ours.
 *
 * XP's window (wscui.cpl) knows nothing by itself: it asks XP's service wscsvc
 * over local RPC. That service rests on undocumented functions of XP's firewall
 * and on WMI events, which Wine does not have (plans/control-panel.md, task 6). This
 * wscui.cpl stands in the system directory. Opened, it answers the window's calls
 * inside the window's own process, and hands over to XP's file, unmodified, in
 * C:\xp\wsc. So nothing runs, and nothing is in memory, while the window is closed.
 *
 * What it answers is read from Linux by the helper "security" (session/security.c):
 * UFW, APT's automatic updates and ClamAV. "Turn on Windows Firewall" goes through the
 * helper "firewall", "Turn on Automatic Updates" through "security" itself; both ask for
 * an administrator's password.
 *
 * The calls were seen with Wine's +rpc trace and by trying answers; nothing of
 * XP's file was disassembled. Numbers are 32 bits wide; "result" is 0 or an error:
 *
 *   0  begin     in: event, process, 1        out: context (20 bytes), result
 *   1  end       in: context                  out: context, all zero, result
 *   2  flags     in: context                  out: flags (security.h), 0, result
 *   3  alert     in: context, flag, value     out: result
 *   4  monitor   in: context, flag, value     out: result
 *   5  updates   in: context                  out: 1 off, 2 asks before downloading,
 *                                                  3 asks before installing, 4 on; result
 *   6  turn on Automatic Updates              out: result
 *   7  firewalls                              out: list, result
 *   8  turn on Windows Firewall               out: result
 *   9  virus protection                       out: list, result
 *
 * A list is a count and an array of {state, name}. The window asks everything
 * again when its event is set.
 *
 * Built as wscui.cpl (bridge-wm/build.sh). Public Win32 APIs, and Wine's path functions. */
#ifndef UNICODE
#define UNICODE
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cpl.h>
#include <rpc.h>
#include <rpcdcep.h>
#include "security.h"

#define XP_WINDOW L"C:\\xp\\wsc\\wscui.cpl"
#define XP_STRINGS L"C:\\xp\\tray\\xpsp2res.dll"
#define FIREWALL_HELPER L"C:\\xp\\bin\\firewall"
#define STR_NAME 6103
#define STR_INFO 6104
#define ICON_XP 200

/* Milliseconds: a password is typed meanwhile; how long an
 * answer from Linux is used; and how often the watcher looks at the settings' files. */
#define CHANGE_MS 300000
#define FRESH_MS 5000
#define WATCH_MS 2000

static LONG (WINAPI *xp_applet)(HWND, UINT, LPARAM, LPARAM);
static CRITICAL_SECTION lock;       /* held around what follows */
static HANDLE changed;              /* the window's event, between procedures 0 and 1 */
static struct security linux_side;
static BOOL known;                  /* LINUX_SIDE was read, at READ_AT */
static ULONGLONG read_at;
static HANDLE stop_watching;

/* ---- What Linux says ---------------------------------------------------- */

/* Read again unless the last answer is fresh: the window asks for the three
 * sections one after the other. With LOCK held. */
static BOOL read_linux(void)
{
    if (known && GetTickCount64() - read_at < FRESH_MS) return TRUE;
    known = read_security(&linux_side);
    read_at = GetTickCount64();
    return known;
}

static void ask_again(void)
{
    EnterCriticalSection(&lock);
    known = FALSE;
    if (changed) SetEvent(changed);
    LeaveCriticalSection(&lock);
}

static DWORD turn_on_firewall(void)
{
    struct request request = {.length = 0};
    DWORD error;

    add_line(&request, "op", L"apply");
    add_line(&request, "words", L"1");
    add_line(&request, "word1", L"on");
    error = run_helper_at(FIREWALL_HELPER, &request, NULL, 0, CHANGE_MS);
    if (!error) ask_again();
    return error;
}

static DWORD turn_on_updates(void)
{
    struct request request = {.length = 0};
    DWORD error;

    add_line(&request, "op", L"updates");
    add_line(&request, "on", L"1");
    error = run_helper_at(SECURITY_HELPER, &request, NULL, 0, CHANGE_MS);
    if (!error) ask_again();
    return error;
}

/* Windows Firewall or a terminal may change something while the window is open. */
static DWORD WINAPI watch(void *unused)
{
    FILETIME last[SECURITY_FILES] = {{0}};

    (void)unused;
    security_files_changed(last);
    while (WaitForSingleObject(stop_watching, WATCH_MS) == WAIT_TIMEOUT)
        if (security_files_changed(last)) ask_again();
    return 0;
}

/* ---- The user's choices ------------------------------------------------- */

static DWORD set_flag(DWORD flag, BOOL value)
{
    DWORD flags = security_flags(), error;

    if (!(flag & FLAGS)) return ERROR_INVALID_PARAMETER;
    flags = value ? flags | (flag & FLAGS) : flags & ~flag;
    error = RegSetKeyValueW(HKEY_CURRENT_USER, SECURITY_KEY, L"Flags", REG_DWORD, &flags, sizeof(flags));
    if (!error) PostMessageW(HWND_BROADCAST, RegisterWindowMessageW(SECURITY_MESSAGE), 0, 0);
    return error;
}

/* ---- The service -------------------------------------------------------- */

#define ANSWER_WORDS 96

struct answer
{
    DWORD words[ANSWER_WORDS];
    int count;
};

static void put(struct answer *answer, DWORD word)
{
    if (answer->count < ANSWER_WORDS) answer->words[answer->count++] = word;
}

/* A list of one product, or of none (NAME is NULL). */
static void put_list(struct answer *answer, DWORD state, const WCHAR *name)
{
    DWORD length;

    put(answer, name != NULL);
    put(answer, name ? 0x20000 : 0);            /* the array's reference */
    if (!name) return;
    length = wcslen(name) + 1;
    put(answer, 1);                             /* its size */
    put(answer, state);
    put(answer, 0x20004);                       /* the name's reference */
    put(answer, length);
    put(answer, 0);
    put(answer, length);
    for (DWORD i = 0; i < length; i += 2)
        put(answer, MAKELONG(name[i], i + 1 < length ? name[i + 1] : 0));
}

static void put_context(struct answer *answer, BOOL open)
{
    put(answer, 0);
    for (int i = 0; i < 4; i++) put(answer, open ? 0x4c554e41 + i : 0);
}

static void __stdcall serve_call(RPC_MESSAGE *message)
{
    static const DWORD context_words = 5;
    const DWORD *in = message->Buffer;
    DWORD words = message->BufferLength / sizeof(DWORD), error = 0;
    struct answer answer = {.count = 0};

    switch (message->ProcNum)
    {
    case 0:
        EnterCriticalSection(&lock);
        /* A handle means something only in the process that opened it. */
        changed = words >= 2 && in[1] == GetCurrentProcessId() ? (HANDLE)(ULONG_PTR)in[0] : NULL;
        LeaveCriticalSection(&lock);
        put_context(&answer, TRUE);
        break;
    case 1:
        EnterCriticalSection(&lock);
        changed = NULL;
        LeaveCriticalSection(&lock);
        put_context(&answer, FALSE);
        break;
    case 2:
        put(&answer, security_flags());
        put(&answer, 0);
        break;
    case 3:
    case 4:
        error = words >= context_words + 2 ? set_flag(in[context_words], in[context_words + 1] != 0)
              : words >= 2 ? set_flag(in[words - 2], in[words - 1] != 0) : ERROR_INVALID_PARAMETER;
        if (!error) ask_again();
        break;
    case 5:
        EnterCriticalSection(&lock);
        put(&answer, read_linux() ? linux_side.updates : 1);
        LeaveCriticalSection(&lock);
        break;
    case 6:
        error = turn_on_updates();
        break;
    case 7:
        EnterCriticalSection(&lock);
        if (read_linux() && linux_side.firewall != NOT_THERE)
            put_list(&answer, linux_side.firewall, L"Windows Firewall");
        else put_list(&answer, 0, NULL);
        LeaveCriticalSection(&lock);
        break;
    case 8:
        error = turn_on_firewall();
        break;
    case 9:
        EnterCriticalSection(&lock);
        if (read_linux() && linux_side.virus != NOT_THERE) put_list(&answer, linux_side.virus, L"ClamAV");
        else put_list(&answer, 0, NULL);
        LeaveCriticalSection(&lock);
        break;
    default:
        error = ERROR_CALL_NOT_IMPLEMENTED;
    }
    put(&answer, error);
    message->BufferLength = answer.count * sizeof(DWORD);
    if (!I_RpcGetBuffer(message)) memcpy(message->Buffer, answer.words, message->BufferLength);
}

static RPC_DISPATCH_FUNCTION functions[] = { serve_call, serve_call, serve_call, serve_call, serve_call,
                                             serve_call, serve_call, serve_call, serve_call, serve_call };
static RPC_DISPATCH_TABLE table = { ARRAYSIZE(functions), functions, 0 };
static RPC_SERVER_INTERFACE security_center =
{
    sizeof(RPC_SERVER_INTERFACE),
    {{0x06bba54a, 0xbe05, 0x49f9, {0xb0, 0xa0, 0x30, 0xf7, 0x90, 0x26, 0x10, 0x23}}, {1, 0}},
    {{0x8a885d04, 0x1ceb, 0x11c9, {0x9f, 0xe8, 0x08, 0x00, 0x2b, 0x10, 0x48, 0x60}}, {2, 0}}, /* NDR */
    &table, 0, NULL, NULL, NULL, 0
};
static RPC_BINDING_VECTOR *bindings;

static BOOL start_service(void)
{
    WCHAR protocol[] = L"ncalrpc", nothing[] = L"";

    /* Without the window's object ID: Wine's endpoint mapper looks it up without one. */
    return !RpcServerUseProtseqW(protocol, RPC_C_PROTSEQ_MAX_REQS_DEFAULT, NULL) &&
           !RpcServerRegisterIfEx(&security_center, NULL, NULL, RPC_IF_AUTOLISTEN,
                                  RPC_C_LISTEN_MAX_CALLS_DEFAULT, NULL) &&
           !RpcServerInqBindings(&bindings) &&
           !RpcEpRegisterW(&security_center, bindings, NULL, nothing) &&
           !RpcServerListen(1, RPC_C_LISTEN_MAX_CALLS_DEFAULT, TRUE);
}

static void end_service(void)
{
    if (!bindings) return;
    RpcEpUnregister(&security_center, bindings, NULL);
    RpcBindingVectorFree(&bindings);
    RpcServerUnregisterIf(&security_center, NULL, FALSE);
}

/* ---- The applet --------------------------------------------------------- */

static void xp_text(UINT id, const WCHAR *otherwise, WCHAR *buffer, int size)
{
    HMODULE module = LoadLibraryExW(XP_STRINGS, NULL, LOAD_LIBRARY_AS_DATAFILE);

    if (!module || !LoadStringW(module, id, buffer, size)) lstrcpynW(buffer, otherwise, size);
    if (module) FreeLibrary(module);
}

static HICON xp_icon(void)
{
    HMODULE module = LoadLibraryExW(XP_WINDOW, NULL, LOAD_LIBRARY_AS_DATAFILE);
    HICON icon = module ? LoadImageW(module, MAKEINTRESOURCEW(ICON_XP), IMAGE_ICON, 32, 32, 0) : NULL;

    if (module) FreeLibrary(module);
    return icon ? icon : LoadIconW(NULL, (const WCHAR *)IDI_SHIELD);
}

/* The window puts its own buttons over those of Common Controls 6, which does not work
 * with XP's (Wine lacks what they ask of a window). C:\windows\rundll32.exe, which a
 * double-click and Run take, has XP's beside it; the one in the system directory
 * has Wine's. TRUE when that one has been started instead. */
static BOOL open_in_other_rundll32(void)
{
    WCHAR program[MAX_PATH], windows[MAX_PATH], line[] = L"rundll32.exe shell32.dll,Control_RunDLL wscui.cpl";
    STARTUPINFOW startup = {.cb = sizeof(startup)};
    PROCESS_INFORMATION process;

    if (!GetModuleFileNameW(NULL, program, MAX_PATH) || !GetWindowsDirectoryW(windows, MAX_PATH - 14)) return FALSE;
    lstrcatW(windows, L"\\rundll32.exe");
    if (lstrcmpiW(program, windows) || !GetSystemDirectoryW(program, MAX_PATH - 14)) return FALSE;
    lstrcatW(program, L"\\rundll32.exe");
    if (!CreateProcessW(program, line, NULL, NULL, FALSE, 0, NULL, NULL, &startup, &process)) return FALSE;
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    return TRUE;
}

/* XP's window, until it is closed. */
static LONG open_window(HWND owner, UINT message, LPARAM first, LPARAM second)
{
    HMODULE module = xp_applet ? NULL : LoadLibraryW(XP_WINDOW);
    HANDLE thread;
    LONG result;

    if (module) xp_applet = (void *)GetProcAddress(module, "CPlApplet");
    if (!xp_applet || !start_service())
    {
        WCHAR title[64];

        end_service();
        xp_text(STR_NAME, L"Security Center", title, ARRAYSIZE(title));
        MessageBoxW(owner, xp_applet ? L"Security Center could not be started." :
                    L"Security Center is not installed. Run LunaticOS's setup again to add it.", title,
                    MB_OK | MB_ICONINFORMATION);
        return 0;
    }
    stop_watching = CreateEventW(NULL, TRUE, FALSE, NULL);
    thread = CreateThread(NULL, 0, watch, NULL, 0, NULL);
    xp_applet(owner, CPL_INIT, 0, 0);
    xp_applet(owner, CPL_GETCOUNT, 0, 0);
    result = xp_applet(owner, message, first, second);
    xp_applet(owner, CPL_STOP, 0, 0);
    xp_applet(owner, CPL_EXIT, 0, 0);
    SetEvent(stop_watching);
    if (thread)
    {
        WaitForSingleObject(thread, INFINITE);
        CloseHandle(thread);
    }
    CloseHandle(stop_watching);
    end_service();
    return result;
}

LONG CALLBACK CPlApplet(HWND window, UINT message, LPARAM first, LPARAM second)
{
    switch (message)
    {
    case CPL_INIT:
        return TRUE;
    case CPL_GETCOUNT:
        return 1;
    case CPL_INQUIRE:
    {
        CPLINFO *info = (CPLINFO *)second;

        /* The resources are not in this file: CPL_NEWINQUIRE has them. */
        info->idIcon = info->idName = info->idInfo = CPL_DYNAMIC_RES;
        info->lData = 0;
        return 0;
    }
    case CPL_NEWINQUIRE:
    {
        NEWCPLINFOW *info = (NEWCPLINFOW *)second;

        ZeroMemory(info, sizeof(*info));
        info->dwSize = sizeof(*info);
        xp_text(STR_NAME, L"Security Center", info->szName, ARRAYSIZE(info->szName));
        xp_text(STR_INFO, L"View your current security status and access important settings to help protect your PC.",
                info->szInfo, ARRAYSIZE(info->szInfo));
        info->hIcon = xp_icon();
        return 0;
    }
    case CPL_DBLCLK:
    case CPL_STARTWPARMSW:
        return open_in_other_rundll32() ? 0 : open_window(window, message, first, second);
    }
    return 0;
}

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, void *reserved)
{
    (void)reserved;
    if (reason == DLL_PROCESS_ATTACH)
    {
        DisableThreadLibraryCalls(instance);
        InitializeCriticalSection(&lock);
    }
    return TRUE;
}
