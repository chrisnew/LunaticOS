/* LunaticOS's network providers, over gvfs: "Microsoft Windows Network" (SMB),
 * "Web Client Network" (WebDAV), "NFS Network", "SFTP Network" and "FTP Network".
 *
 * Wine's mpr.dll passes WNetAddConnection, WNetCancelConnection and the list
 * of connections to the providers of HKLM\System\CurrentControlSet\Control\
 * NetworkProvider\Order; w4w extras registers these. XP's own,
 * ntlanman.dll, talks to the LanMan redirector, which Wine does not have.
 *
 * mpr knows a provider by its DLL, so this file is built once for each, with
 * -DPROTOCOL=SMB (lunaticnp.dll), WEB, NFS, SFTP or FTP (lunaticnp-web.dll ...).
 * Each answers for its own names only (protocol_of), and mpr asks the next:
 *
 *   \\server\share                    SMB
 *   \\server[@SSL][@port]\DavWWWRoot\folder, or its address: https://, http://
 *   \\server@SFTP[@port]\folder       sftp://user@server:port/folder
 *   \\server@FTP[@port]\folder, \\server@NFS\folder, likewise
 *
 * They also answer XP's shell about the network: the workgroup, its computers
 * (those that session/network-shortcuts.c saw announce SMB, listed in
 * C:\xp\network-places\computers.txt), a computer's shares (listed by
 * net-connect), what a \\server\share name stands for and what holds it.
 * A connection to \\server alone logs on to it, for its list of shares; XP's
 * shell asks for one, and for one to a share it opens.
 *
 * A folder is mounted on the Linux side by net-connect beside this DLL
 * (session/net-connect.c), which links its UNC name to the mount
 * (dosdevices/unc/SERVER/share, where Wine resolves UNC paths). The drive
 * letter is then defined through mountmgr as a network drive on that path,
 * so Wine's WNetGetConnection names the share. mpr remembers the drives that
 * are to be reconnected at logon (HKCU\Network).
 *
 * The helper is asked through files in the user's runtime directory
 * (linuxhelper.h), which hold the password. A server that proves its identity
 * with a key or a certificate that is not known yet is never trusted without
 * the user's Yes (ask_trust).
 *
 * Exports for xptray.exe: ReconnectNetworkDrives, run at logon, of lunaticnp.dll.
 *
 * Every process that loads mpr.dll loads these DLLs, so they import no more than
 * kernel32. Public Win32 APIs, and Wine's mountmgr requests. */
#ifndef UNICODE
#define UNICODE
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <winioctl.h>
#include <winnetwk.h>
#include <npapi.h>
#include <shlobj.h>
#include <dbt.h>
#include <wincred.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <wchar.h>
#include "linuxhelper.h"

/* The protocols, and what differs: the name that XP shows for the provider, its
 * number, and where the computers are listed that offer it (network-shortcuts.c). */
#define SMB 0
#define WEB 1
#define NFS 2
#define SFTP 3
#define FTP 4
#ifndef PROTOCOL
#define PROTOCOL SMB
#endif
#define LISTS L"C:\\xp\\network-places\\"
#if PROTOCOL == SMB
#define PROVIDER L"Microsoft Windows Network"
#define NET_TYPE WNNC_NET_LANMAN
#define COMPUTERS LISTS L"computers.txt"
#elif PROTOCOL == WEB
#define PROVIDER L"Web Client Network"
#define NET_TYPE WNNC_NET_DAV
#define COMPUTERS LISTS L"web.txt"
#elif PROTOCOL == NFS
#define PROVIDER L"NFS Network"
#define NET_TYPE WNNC_NET_MS_NFS
#define COMPUTERS LISTS L"nfs.txt"
#elif PROTOCOL == SFTP
#define PROVIDER L"SFTP Network"
#define NET_TYPE 0x00f10000 /* nobody's: Windows has no such provider */
#define COMPUTERS LISTS L"sftp.txt"
#elif PROTOCOL == FTP
#define PROVIDER L"FTP Network"
#define NET_TYPE 0x00f20000
#define COMPUTERS LISTS L"ftp.txt"
#endif

/* net-connect's answers about a server whose key or certificate is not known
 * (its message is the fingerprint), and whose key is another than before. */
#define UNKNOWN_SERVER ERROR_MUTUAL_AUTH_FAILED
#define CHANGED_SERVER ERROR_WRONG_TARGET_NAME

/* Wine's own requests to mountmgr.sys (include/ddk/mountmgr.h). */
#define IOCTL_MOUNTMGR_DEFINE_UNIX_DRIVE CTL_CODE('m', 32, METHOD_BUFFERED, FILE_READ_ACCESS | FILE_WRITE_ACCESS)
#define IOCTL_MOUNTMGR_QUERY_UNIX_DRIVE CTL_CODE('m', 33, METHOD_BUFFERED, FILE_READ_ACCESS)
struct unix_drive
{
    ULONG size, type, fs_type;
    DWORD serial;
    ULONGLONG unix_dev;
    WCHAR letter;
    USHORT mount_point_offset, device_offset, label_offset;
};

/* A name of a server or a share, and a \\server\share path. */
#define NAME_MAX_CHARS 256
#define REMOTE_MAX_CHARS (2 * NAME_MAX_CHARS + 4)

/* The one workgroup that computers are listed in, as Wine's
 * NetGetJoinInformation names this computer's. */
#define WORKGROUP L"Workgroup"

static HINSTANCE module;

/* ---- Names -------------------------------------------------------------- */

static BOOL begins(const WCHAR *text, const WCHAR *start)
{
    return !_wcsnicmp(text, start, wcslen(start));
}

/* The protocol of REMOTE, a UNC name or an address; -1 for neither. */
static int protocol_of(const WCHAR *remote)
{
    static const struct { const WCHAR *name; int protocol; } schemes[] = {
        {L"sftp://", SFTP}, {L"ftp://", FTP}, {L"nfs://", NFS}, {L"http://", WEB}, {L"https://", WEB},
        {L"dav://", WEB}, {L"davs://", WEB}},
        tags[] = {{L"SFTP", SFTP}, {L"FTP", FTP}, {L"NFS", NFS}, {L"SSL", WEB}};
    const WCHAR *tag, *share;
    size_t length, i;

    if (!remote) return -1;
    if (remote[0] != '\\' || remote[1] != '\\')
    {
        for (i = 0; i < ARRAYSIZE(schemes); i++)
            if (begins(remote, schemes[i].name)) return schemes[i].protocol;
        return -1;
    }
    remote += 2;
    length = wcscspn(remote, L"\\");
    if (!(tag = wcschr(remote, '@')) || tag >= remote + length)
    {
        /* Without a tag it is SMB, or WebDAV without encryption. */
        share = remote + length;
        return *share && begins(share + 1, L"DavWWWRoot") && (!share[11] || share[11] == '\\') ? WEB : SMB;
    }
    length = wcscspn(++tag, L"@\\");
    for (i = 0; i < ARRAYSIZE(tags); i++)
        if (length == wcslen(tags[i].name) && begins(tag, tags[i].name)) return tags[i].protocol;
    return length && wcsspn(tag, L"0123456789") == length ? WEB : -1;
}

/* Whether REMOTE is this provider's to answer for. */
static BOOL own_name(const WCHAR *remote)
{
    return protocol_of(remote) == PROTOCOL;
}

static BOOL is_unc(const WCHAR *remote)
{
    return remote && remote[0] == '\\' && remote[1] == '\\';
}

/* The computer that REMOTE names, for the user to read, and the user name and the
 * port in it, empty where it has none. */
static void name_parts(const WCHAR *remote, WCHAR host[NAME_MAX_CHARS], WCHAR user[NAME_MAX_CHARS],
                       WCHAR port[NAME_MAX_CHARS])
{
    BOOL unc = is_unc(remote);
    const WCHAR *start = unc ? remote + 2 : wcsstr(remote, L"://"), *end, *at, *p;

    host[0] = user[0] = port[0] = 0;
    if (!start) return;
    if (!unc) start += 3;
    end = start + wcscspn(start, unc ? L"\\" : L"/");
    if (!unc)
    {
        for (at = NULL, p = start; p < end; p++) if (*p == '@') at = p;
        if (at)
        {
            /* An address's %XX stay: the user corrects them, if there ever are any. */
            if (at - start < NAME_MAX_CHARS) lstrcpynW(user, start, at - start + 1);
            start = at + 1;
        }
    }
    p = start + wcscspn(start, unc ? L"@\\" : L":/");
    if (p > end) p = end;
    lstrcpynW(host, start, min(p - start + 1, NAME_MAX_CHARS));
    /* The port is what follows the last "@" or the ":", if that is a number. */
    for (at = NULL; p < end; p++) if (*p == (unc ? '@' : ':')) at = p;
    if (at && end - at > 1 && wcsspn(at + 1, L"0123456789") >= (size_t)(end - at - 1))
        lstrcpynW(port, at + 1, min(end - at, NAME_MAX_CHARS));
}

/* ---- Drive letters ------------------------------------------------------ */

static HANDLE open_mountmgr(DWORD access)
{
    return CreateFileW(L"\\\\.\\MountPointManager", access, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL,
                       OPEN_EXISTING, 0, NULL);
}

/* The share of drive LETTER, as \\server\share, if it is a network drive: one
 * on a path under dosdevices/unc. */
static BOOL network_drive(WCHAR letter, WCHAR remote[REMOTE_MAX_CHARS])
{
    union { struct unix_drive drive; char bytes[2048]; } out;
    struct unix_drive in = {0};
    const char *point;
    HANDLE manager;
    DWORD read;
    BOOL ok;
    WCHAR *p;

    if ((manager = open_mountmgr(GENERIC_READ)) == INVALID_HANDLE_VALUE) return FALSE;
    in.letter = letter;
    memset(&out, 0, sizeof(out));
    ok = DeviceIoControl(manager, IOCTL_MOUNTMGR_QUERY_UNIX_DRIVE, &in, sizeof(in), &out, sizeof(out) - 1, &read, NULL);
    CloseHandle(manager);
    if (!ok || !out.drive.mount_point_offset) return FALSE;
    point = out.bytes + out.drive.mount_point_offset;
    if (strncmp(point, "unc/", 4)) return FALSE;
    remote[0] = remote[1] = '\\';
    if (!MultiByteToWideChar(CP_UNIXCP, 0, point + 4, -1, remote + 2, REMOTE_MAX_CHARS - 2)) return FALSE;
    for (p = remote + 2; *p; p++)
        if (*p == '/') *p = '\\';
    return TRUE;
}

/* The same for the drives of this provider. */
static BOOL drive_share(WCHAR letter, WCHAR remote[REMOTE_MAX_CHARS])
{
    return network_drive(letter, remote) && own_name(remote);
}

/* Makes LETTER a network drive on MOUNT_POINT ("unc/server/share"), or with
 * NULL removes it. */
static BOOL define_drive(WCHAR letter, const char *mount_point)
{
    struct { struct unix_drive drive; char point[1024]; } in = {0};
    HANDLE manager;
    DWORD read;
    BOOL ok;

    in.drive.size = sizeof(in);
    in.drive.letter = letter;
    in.drive.type = mount_point ? DRIVE_REMOTE : DRIVE_NO_ROOT_DIR;
    if (mount_point)
    {
        if (strlen(mount_point) >= sizeof(in.point)) return FALSE;
        strcpy(in.point, mount_point);
        in.drive.mount_point_offset = offsetof(__typeof__(in), point);
    }
    if ((manager = open_mountmgr(GENERIC_READ | GENERIC_WRITE)) == INVALID_HANDLE_VALUE) return FALSE;
    ok = DeviceIoControl(manager, IOCTL_MOUNTMGR_DEFINE_UNIX_DRIVE, &in, sizeof(in), NULL, 0, &read, NULL);
    CloseHandle(manager);
    return ok;
}

/* Tells Explorer and the programs that drive LETTER came or went: mountmgr
 * says so only for the drives it finds itself. */
static void announce(WCHAR letter, BOOL arrived)
{
    DEV_BROADCAST_VOLUME volume = {.dbcv_size = sizeof(volume), .dbcv_devicetype = DBT_DEVTYP_VOLUME,
                                   .dbcv_flags = DBTF_NET, .dbcv_unitmask = 1u << (letter - 'A')};
    typedef void (WINAPI *change_notify)(LONG, UINT, LPCVOID, LPCVOID);
    typedef LONG (WINAPI *broadcast)(DWORD, LPDWORD, UINT, WPARAM, LPARAM);
    HMODULE shell32 = LoadLibraryW(L"shell32.dll"), user32 = LoadLibraryW(L"user32.dll");
    WCHAR root[] = {letter, ':', '\\', 0};
    change_notify notify;
    broadcast send;

    if (shell32 && (notify = (change_notify)(void *)GetProcAddress(shell32, "SHChangeNotify")))
        notify(arrived ? SHCNE_DRIVEADD : SHCNE_DRIVEREMOVED, SHCNF_PATHW | SHCNF_FLUSHNOWAIT, root, NULL);
    if (user32 && (send = (broadcast)(void *)GetProcAddress(user32, "BroadcastSystemMessageW")))
        /* As mountmgr.sys sends it: XP's Explorer, whose list of drives is
         * made at logon, takes no notice of BSM_APPLICATIONS with BSF_NOHANG. */
        send(BSF_FORCEIFHUNG | BSF_QUERY, NULL, WM_DEVICECHANGE,
             arrived ? DBT_DEVICEARRIVAL : DBT_DEVICEREMOVECOMPLETE, (LPARAM)&volume);
    if (user32) FreeLibrary(user32);
    if (shell32) FreeLibrary(shell32);
}

/* ---- Connections -------------------------------------------------------- */

static BOOL valid_name(const WCHAR *name, size_t length)
{
    size_t i;

    if (!length || length >= NAME_MAX_CHARS) return FALSE;
    if (name[0] == '.' && (length == 1 || (length == 2 && name[1] == '.'))) return FALSE;
    for (i = 0; i < length; i++)
        if (name[i] < 32 || wcschr(L"\\/:*?\"<>|", name[i])) return FALSE;
    return TRUE;
}

/* SERVER and SHARE of "\\server\share\rest"; SHARE is empty for "\\server".
 * *REST points at what follows the share, from its backslash on, if anything
 * but that backslash does. */
static BOOL split_path(const WCHAR *remote, WCHAR *server, WCHAR *share, const WCHAR **rest)
{
    const WCHAR *name, *end;
    size_t length;

    if (!remote || remote[0] != '\\' || remote[1] != '\\') return FALSE;
    name = remote + 2;
    end = wcschr(name, '\\');
    length = end ? (size_t)(end - name) : wcslen(name);
    if (!valid_name(name, length)) return FALSE;
    memcpy(server, name, length * sizeof(WCHAR));
    server[length] = 0;
    share[0] = 0;
    *rest = NULL;
    if (!end || !end[1]) return TRUE;
    name = end + 1;
    end = wcschr(name, '\\');
    length = end ? (size_t)(end - name) : wcslen(name);
    if (!valid_name(name, length)) return FALSE;
    memcpy(share, name, length * sizeof(WCHAR));
    share[length] = 0;
    if (end && end[1]) *rest = end;
    return TRUE;
}

/* The letter NAME stands for, "Z:" or "Z:\", in upper case; 0 for none. */
static WCHAR drive_letter(const WCHAR *name)
{
    WCHAR letter;

    if (!name || !name[0] || name[1] != ':' || (name[2] && (name[2] != '\\' || name[3]))) return 0;
    letter = name[0] >= 'a' && name[0] <= 'z' ? name[0] - 'a' + 'A' : name[0];
    return letter >= 'A' && letter <= 'Z' ? letter : 0;
}

/* Whether the share of drive LETTER can be reached. */
static BOOL reachable(WCHAR letter)
{
    WCHAR root[] = {letter, ':', '\\', 0};

    return GetFileAttributesW(root) != INVALID_FILE_ATTRIBUTES;
}

static BOOL letter_used(WCHAR letter)
{
    return (GetLogicalDrives() & (1u << (letter - 'A'))) != 0;
}

/* Whether drive LETTER is on REMOTE already. */
static BOOL letter_holds(WCHAR letter, const WCHAR *remote)
{
    WCHAR other[REMOTE_MAX_CHARS];

    return drive_share(letter, other) && !_wcsicmp(other, remote);
}

DWORD APIENTRY NPGetCaps(DWORD index)
{
    switch (index)
    {
    case WNNC_SPEC_VERSION: return WNNC_SPEC_VERSION51;
    case WNNC_NET_TYPE: return NET_TYPE;
    case WNNC_CONNECTION:
        return WNNC_CON_ADDCONNECTION | WNNC_CON_ADDCONNECTION3 | WNNC_CON_CANCELCONNECTION | WNNC_CON_GETCONNECTIONS;
    case WNNC_ENUMERATION: return WNNC_ENUM_LOCAL | WNNC_ENUM_GLOBAL;
    case WNNC_DIALOG:
        return WNNC_DLG_GETRESOURCEINFORMATION | WNNC_DLG_GETRESOURCEPARENT | WNNC_DLG_FORMATNETWORKNAME;
    case WNNC_START: return 0;
    default: return 0;
    }
}

/* Adds what REMOTE names to REQUEST: SMB's server and share, or the whole name. */
static void add_remote(struct request *request, const WCHAR *remote)
{
#if PROTOCOL == SMB
    WCHAR server[NAME_MAX_CHARS], share[NAME_MAX_CHARS];
    const WCHAR *rest;

    if (!split_path(remote, server, share, &rest)) return;
    add_line(request, "server", server);
    if (share[0]) add_line(request, "share", share);
#else
    add_line(request, "remote", remote);
#endif
}

/* One attempt to connect to REMOTE as USER ("name" or "DOMAIN\name"): mounts the
 * share, and REPLY says where. With LIST it lists the server's shares into REPLY,
 * lines of "name<TAB>comment". TRUST is the fingerprint the user accepted, or
 * empty; WHY gets what net-connect says about an error. */
static DWORD connect_to(const WCHAR *remote, BOOL list, const WCHAR *user, const WCHAR *password, const char *trust,
                        BOOL save, char *reply, size_t size, char why[WHY_BYTES])
{
    struct request request = {0};
    WCHAR wide[WHY_BYTES];
    DWORD error;
#if PROTOCOL == SMB
    WCHAR domain[NAME_MAX_CHARS];
    const WCHAR *backslash;
#else
    WCHAR host[NAME_MAX_CHARS], named[NAME_MAX_CHARS], port[NAME_MAX_CHARS];
    size_t length;
#endif

    request.length = sprintf(request.text, list ? "op=list\n" : "op=mount\n");
    add_remote(&request, remote);
#if PROTOCOL == SMB
    /* "DOMAIN\user" is two names to Samba. */
    if (user && *user && (backslash = wcschr(user, '\\')) && backslash - user < NAME_MAX_CHARS)
    {
        memcpy(domain, user, (backslash - user) * sizeof(WCHAR));
        domain[backslash - user] = 0;
        add_line(&request, "domain", domain);
        user = backslash + 1;
    }
#else
    /* XP's password dialog makes "nas\user" of "user": the computer's name is no part of it here. */
    name_parts(remote, host, named, port);
    length = wcslen(host);
    if (user && length && !_wcsnicmp(user, host, length) && user[length] == '\\') user += length + 1;
#endif
    if (user && *user) add_line(&request, "user", user);
    add_line(&request, "password", password);
    if (trust && *trust && MultiByteToWideChar(CP_UTF8, 0, trust, -1, wide, ARRAYSIZE(wide)))
        add_line(&request, "trust", wide);
    if (save) add_line(&request, "save", L"1");
    error = run_helper(module, L"net-connect", &request, reply, size);
    if (why) strcpy(why, request.why);
    SecureZeroMemory(&request, sizeof(request));
    /* The end of the line that says where a share is mounted. */
    if (!error && !list && reply) reply[strcspn(reply, "\n")] = 0;
    return error;
}

/* Asks for the user name and password of SERVER, as XP does ("Connect to
 * SERVER"); AGAIN says that the last ones were wrong. */
static DWORD ask_password(HWND owner, const WCHAR *server, WCHAR *user, WCHAR *password, BOOL *save, BOOL again)
{
    typedef DWORD (WINAPI *prompt)(CREDUI_INFOW *, const WCHAR *, void *, DWORD, WCHAR *, ULONG, WCHAR *, ULONG,
                                   BOOL *, DWORD);
    CREDUI_INFOW info = {.cbSize = sizeof(info), .hwndParent = owner};
    HMODULE credui = LoadLibraryW(L"credui.dll");
    DWORD error = ERROR_NO_NETWORK;
    prompt ask;

    if (credui && (ask = (prompt)(void *)GetProcAddress(credui, "CredUIPromptForCredentialsW")))
        error = ask(&info, server, NULL, 0, user, CREDUI_MAX_USERNAME_LENGTH, password, CREDUI_MAX_PASSWORD_LENGTH,
                    save, CREDUI_FLAGS_GENERIC_CREDENTIALS | CREDUI_FLAGS_ALWAYS_SHOW_UI |
                    CREDUI_FLAGS_DO_NOT_PERSIST | CREDUI_FLAGS_SHOW_SAVE_CHECK_BOX |
                    (again ? CREDUI_FLAGS_INCORRECT_PASSWORD : 0));
    if (credui) FreeLibrary(credui);
    return error;
}

/* A question or a message about a server's identity; user32 only here. */
static int show_alert(HWND owner, const WCHAR *text, UINT buttons)
{
    typedef int (WINAPI *message_box)(HWND, const WCHAR *, const WCHAR *, UINT);
    HMODULE user32 = LoadLibraryW(L"user32.dll");
    message_box show;
    int answer = 0;

    if (user32 && (show = (message_box)(void *)GetProcAddress(user32, "MessageBoxW")))
        answer = show(owner, text, L"Security Alert", buttons | MB_ICONWARNING | MB_SETFOREGROUND);
    if (user32) FreeLibrary(user32);
    return answer;
}

/* Whether the user trusts HOST, which proves its identity with FINGERPRINT. */
static BOOL ask_trust(HWND owner, const WCHAR *host, const char *fingerprint)
{
    WCHAR text[1024];

    _snwprintf(text, ARRAYSIZE(text), PROTOCOL == SFTP
               ? L"This computer has not connected to \"%ls\" before and cannot tell whether it is the "
                 L"computer it claims to be.\n\nThe fingerprint of its key is:\n%hs\n\n"
                 L"Do you trust this computer and want to connect to it?"
               : L"There is a problem with the security certificate of \"%ls\". It was not issued by a "
                 L"company that this computer trusts, it has expired, or it belongs to another computer."
                 L"\n\nThe fingerprint of the certificate is:\n%hs\n\n"
                 L"Do you trust this computer and want to connect to it?", host, fingerprint);
    text[ARRAYSIZE(text) - 1] = 0;
    return show_alert(owner, text, MB_YESNO | MB_DEFBUTTON2) == IDYES;
}

/* Says that HOST has another key than before. ssh-keygen -R takes the old one away. */
static void tell_changed(HWND owner, const WCHAR *host, const WCHAR *port)
{
    WCHAR text[1024];

    _snwprintf(text, ARRAYSIZE(text),
               L"\"%ls\" does not have the key that it had when this computer last connected to it. It may "
               L"have been set up anew, or another computer may be pretending to be it. For your security, no "
               L"connection was made.\n\nIf you know why the key has changed, remove the old one with this "
               L"command in a Linux terminal, and then connect again:\n\nssh-keygen -R %ls%ls%ls%ls",
               host, *port ? L"\"[" : L"", host, *port ? L"]:" : L"", *port ? port : L"");
    text[ARRAYSIZE(text) - 1] = 0;
    if (*port) wcsncat(text, L"\"", ARRAYSIZE(text) - wcslen(text) - 1);
    show_alert(owner, text, MB_OK);
}

/* As whom the server of REMOTE was connected last, or nothing: SMB's is not kept. */
static void last_user(const WCHAR *remote, WCHAR *user, int size)
{
    struct request request = {0};
    char reply[1024];

    if (PROTOCOL == SMB) return;
    request.length = sprintf(request.text, "op=user\n");
    add_line(&request, "remote", remote);
    if (run_helper(module, L"net-connect", &request, reply, sizeof(reply))) return;
    reply[strcspn(reply, "\n")] = 0;
    if (!MultiByteToWideChar(CP_UTF8, 0, reply, -1, user, size)) user[0] = 0;
}

/* connect_to, asking the user, if FLAGS allow it: for another user name and
 * password while the server refuses those given, and whether to trust a server
 * whose identity nobody vouches for. */
static DWORD connect_asking(HWND owner, const WCHAR *remote, BOOL list, const WCHAR *user, const WCHAR *password,
                            DWORD flags, char *reply, size_t size)
{
    WCHAR asked_user[CREDUI_MAX_USERNAME_LENGTH + 1] = {0}, asked_password[CREDUI_MAX_PASSWORD_LENGTH + 1] = {0};
    WCHAR host[NAME_MAX_CHARS], named[NAME_MAX_CHARS], port[NAME_MAX_CHARS];
    BOOL persistent = (flags & CONNECT_UPDATE_PROFILE) != 0, remember = FALSE, again = password != NULL;
    char trust[WHY_BYTES] = {0}, why[WHY_BYTES];
    DWORD error;

    name_parts(remote, host, named, port);
    lstrcpynW(asked_user, user && *user ? user : named, ARRAYSIZE(asked_user));
    for (;;)
    {
        error = connect_to(remote, list, user, password, trust, persistent || remember, reply, size, why);
        if (!(flags & CONNECT_INTERACTIVE)) break;
        if (error == UNKNOWN_SERVER && strcmp(trust, why))
        {
            if (!ask_trust(owner, host, why))
            {
                error = WN_CANCEL;
                break;
            }
            strcpy(trust, why);
        }
        else if (error == CHANGED_SERVER)
        {
            tell_changed(owner, host, port);
            error = WN_CANCEL;
            break;
        }
        else if (error == ERROR_LOGON_FAILURE || error == ERROR_ACCESS_DENIED)
        {
            SecureZeroMemory(asked_password, sizeof(asked_password));
            if (!asked_user[0]) last_user(remote, asked_user, ARRAYSIZE(asked_user));
            if ((error = ask_password(owner, host, asked_user, asked_password, &remember, again))) break;
            user = asked_user;
            password = asked_password;
            again = TRUE;
        }
        else break;
    }
    SecureZeroMemory(asked_password, sizeof(asked_password));
    return error;
}

/* The UNC name of MOUNT_POINT ("unc/server/share"); FALSE if it is too long. */
static BOOL unc_name(const char *mount_point, WCHAR remote[REMOTE_MAX_CHARS])
{
    WCHAR *p;

    if (strncmp(mount_point, "unc/", 4) ||
        !MultiByteToWideChar(CP_UTF8, 0, mount_point + 4, -1, remote + 2, REMOTE_MAX_CHARS - 2)) return FALSE;
    remote[0] = remote[1] = '\\';
    for (p = remote + 2; *p; p++)
        if (*p == '/') *p = '\\';
    return TRUE;
}

/* The UNC name of the folder REMOTE, as the drive on it has: an address has
 * several forms. An address of a folder that is not connected has none yet. */
static BOOL known_name(const WCHAR *remote, WCHAR name[REMOTE_MAX_CHARS])
{
    struct request request = {0};
    char mount_point[1024];
    size_t length;

    if (is_unc(remote))
    {
        if ((length = wcslen(remote)) >= REMOTE_MAX_CHARS) return FALSE;
        wcscpy(name, remote);
        while (length > 2 && name[length - 1] == '\\') name[--length] = 0;
        return TRUE;
    }
    request.length = sprintf(request.text, "op=name\n");
    add_line(&request, "remote", remote);
    if (run_helper(module, L"net-connect", &request, mount_point, sizeof(mount_point))) return FALSE;
    mount_point[strcspn(mount_point, "\n")] = 0;
    return unc_name(mount_point, name);
}

/* For linux-launch.exe --open-folder: known_name, of any provider's folder. A
 * server that offers a list rather than one folder (NFS) is its list. */
BOOL WINAPI NetworkFolderName(const WCHAR *remote, WCHAR *name, DWORD size)
{
    WCHAR known[REMOTE_MAX_CHARS];

    if (!known_name(remote, known) || wcslen(known) >= size) return FALSE;
    wcscpy(name, known);
    return TRUE;
}

DWORD APIENTRY NPAddConnection3(HWND owner, NETRESOURCEW *resource, WCHAR *password, WCHAR *user, DWORD flags)
{
    WCHAR server[NAME_MAX_CHARS], share[NAME_MAX_CHARS] = {0}, name[REMOTE_MAX_CHARS], letter = 0, *remote;
    const WCHAR *rest = NULL;
    char mount_point[1024];
    BOOL to_letter;
    DWORD error;

    if (!resource) return ERROR_INVALID_PARAMETER;
    remote = resource->lpRemoteName;
    /* mpr asks the next provider. */
    if (!own_name(remote)) return ERROR_BAD_NET_NAME;
    if (resource->dwType != RESOURCETYPE_ANY && resource->dwType != RESOURCETYPE_DISK) return ERROR_BAD_DEV_TYPE;
    if (is_unc(remote) && !split_path(remote, server, share, &rest)) return ERROR_BAD_NET_NAME;
    to_letter = resource->lpLocalName && resource->lpLocalName[0];
    /* SMB has shares, and XP maps no folders in them. */
    if (PROTOCOL == SMB && (rest || (to_letter && !share[0]))) return ERROR_BAD_NET_NAME;
    /* A server, to log on to it: by its name, or its share of the same use. */
    if (is_unc(remote) && !to_letter && !share[0])
        return connect_asking(owner, remote, TRUE, user, password, flags, NULL, 0);
    if (!_wcsicmp(share, L"IPC$") && !rest)
    {
        if (to_letter) return ERROR_BAD_NET_NAME;
        swprintf(name, REMOTE_MAX_CHARS, L"\\\\%ls", server);
        return connect_asking(owner, name, TRUE, user, password, flags, NULL, 0);
    }
    if (to_letter)
    {
        if (!(letter = drive_letter(resource->lpLocalName))) return ERROR_BAD_DEVICE;
        /* A letter left on the share while it was gone is connected anew. Where that
         * share is by an address may show only once it is connected again. */
        if (letter_used(letter) && (!drive_share(letter, name) || reachable(letter) ||
                                    (known_name(remote, name) && !letter_holds(letter, name))))
            return WN_ALREADY_CONNECTED;
    }

    error = connect_asking(owner, remote, FALSE, user, password, flags, mount_point, sizeof(mount_point));
    if (error || !letter) return error;

    if (!unc_name(mount_point, name)) return ERROR_BAD_NET_NAME;
    /* Another program may have taken the letter in the meantime. */
    if (letter_used(letter) && !letter_holds(letter, name)) return WN_ALREADY_CONNECTED;
    if (!define_drive(letter, mount_point)) return ERROR_UNEXP_NET_ERR;
    announce(letter, TRUE);
    return WN_SUCCESS;
}

DWORD APIENTRY NPAddConnection(NETRESOURCEW *resource, WCHAR *password, WCHAR *user)
{
    return NPAddConnection3(NULL, resource, password, user, 0);
}

#if PROTOCOL == SMB
/* SERVER and SHARE of "\\server\share", with or without a backslash at the
 * end. Nothing deeper: XP maps shares, not folders in them. */
static BOOL split_remote(const WCHAR *remote, WCHAR *server, WCHAR *share)
{
    const WCHAR *rest;

    return split_path(remote, server, share, &rest) && share[0] && !rest;
}

/* Whether a drive letter other than EXCEPT is connected to REMOTE. */
static BOOL share_in_use(const WCHAR *remote, WCHAR except)
{
    WCHAR other[REMOTE_MAX_CHARS], letter;
    DWORD drives = GetLogicalDrives();

    for (letter = 'A'; letter <= 'Z'; letter++)
        if (letter != except && (drives & (1u << (letter - 'A'))) && drive_share(letter, other) &&
            !_wcsicmp(other, remote)) return TRUE;
    return FALSE;
}
#endif

/* Whether the folder REMOTE is to be unmounted when LETTER (0 for none) leaves it.
 * net-connect sees for itself which folders of the others share a mount. */
static BOOL last_use(const WCHAR *remote, WCHAR letter)
{
#if PROTOCOL == SMB
    WCHAR server[NAME_MAX_CHARS], share[NAME_MAX_CHARS];

    return split_remote(remote, server, share) && !share_in_use(remote, letter);
#else
    (void)remote;
    (void)letter;
    return TRUE;
#endif
}

DWORD APIENTRY NPCancelConnection(WCHAR *name, BOOL force)
{
    WCHAR remote[REMOTE_MAX_CHARS], letter = drive_letter(name), drive[] = {letter, 0};
    struct request request = {0};
    DWORD error;

    if (!name) return ERROR_INVALID_PARAMETER;
    if (letter)
    {
        if (!drive_share(letter, remote)) return WN_NOT_CONNECTED;
    }
    else
    {
        /* A connection without a letter: \\server\share by name. */
        if (!own_name(name) || !last_use(name, 0)) return WN_NOT_CONNECTED;
        lstrcpynW(remote, name, REMOTE_MAX_CHARS);
    }
    /* The share is unmounted when no other letter uses it. */
    if (last_use(remote, letter))
    {
        request.length = sprintf(request.text, "op=unmount\n");
        add_remote(&request, remote);
        if (letter) add_line(&request, "letter", drive);
        if (force) add_line(&request, "force", L"1");
        error = run_helper(module, L"net-connect", &request, NULL, 0);
        /* A letter goes when its mount already is gone, and when forced
         * whatever became of the mount. */
        if (error && !(letter && (force || error == ERROR_NOT_CONNECTED))) return error;
    }
    if (letter)
    {
        if (!define_drive(letter, NULL)) return ERROR_UNEXP_NET_ERR;
        announce(letter, FALSE);
    }
    return WN_SUCCESS;
}

DWORD APIENTRY NPGetConnection(WCHAR *local, WCHAR *remote, DWORD *length)
{
    WCHAR share[REMOTE_MAX_CHARS], letter = drive_letter(local);
    DWORD needed;

    if (!length) return ERROR_INVALID_PARAMETER;
    if (!letter) return ERROR_BAD_DEVICE;
    if (!drive_share(letter, share)) return WN_NOT_CONNECTED;
    needed = wcslen(share) + 1;
    if (!remote || *length < needed)
    {
        *length = needed;
        return WN_MORE_DATA;
    }
    wcscpy(remote, share);
    return WN_SUCCESS;
}

/* ---- Lists: connections, computers, shares ------------------------------ */

/* A computer or a share, or the workgroup. */
struct item
{
    DWORD display;  /* RESOURCEDISPLAYTYPE_* */
    WCHAR *remote, *comment;
};

struct enumeration
{
    DWORD scope;
    WCHAR next;  /* connected drives: the next letter to look at */
    struct item *items;  /* the others: the list, and the next to give */
    unsigned int count, room, given;
};

static WCHAR *copy_string(const WCHAR *string)
{
    size_t size = (wcslen(string) + 1) * sizeof(WCHAR);
    WCHAR *copy = HeapAlloc(GetProcessHeap(), 0, size);

    if (copy) memcpy(copy, string, size);
    return copy;
}

static void free_enumeration(struct enumeration *enumeration)
{
    unsigned int i;

    for (i = 0; i < enumeration->count; i++)
    {
        HeapFree(GetProcessHeap(), 0, enumeration->items[i].remote);
        HeapFree(GetProcessHeap(), 0, enumeration->items[i].comment);
    }
    HeapFree(GetProcessHeap(), 0, enumeration->items);
    HeapFree(GetProcessHeap(), 0, enumeration);
}

static BOOL add_item(struct enumeration *enumeration, DWORD display, const WCHAR *remote, const WCHAR *comment)
{
    struct item *items = enumeration->items, *item;

    if (enumeration->count == enumeration->room)
    {
        unsigned int room = enumeration->room ? 2 * enumeration->room : 16;

        items = items ? HeapReAlloc(GetProcessHeap(), 0, items, room * sizeof(*items))
                      : HeapAlloc(GetProcessHeap(), 0, room * sizeof(*items));
        if (!items) return FALSE;
        enumeration->items = items;
        enumeration->room = room;
    }
    item = &items[enumeration->count];
    item->display = display;
    item->comment = comment && *comment ? copy_string(comment) : NULL;
    if (!(item->remote = copy_string(remote)))
    {
        HeapFree(GetProcessHeap(), 0, item->comment);
        return FALSE;
    }
    enumeration->count++;
    return TRUE;
}

/* Adds the items of LINES, "name<TAB>comment" and perhaps "<TAB>folder" in UTF-8,
 * which it takes apart: a computer \\name each, or with SERVER a share
 * \\SERVER\name. With FOLDERS the lines are of computers, and of those that are
 * SERVER their folder is added, \\SERVER\folder. */
static BOOL add_lines(struct enumeration *enumeration, char *lines, const WCHAR *server, BOOL folders)
{
    WCHAR name[NAME_MAX_CHARS], comment[NAME_MAX_CHARS], folder[NAME_MAX_CHARS], remote[REMOTE_MAX_CHARS];
    char *line, *next, *tab, *second, *end;

    for (line = lines; line && *line; line = next)
    {
        if ((next = strchr(line, '\n'))) *next++ = 0;
        if ((end = strchr(line, '\r'))) *end = 0;
        if ((tab = strchr(line, '\t'))) *tab++ = 0;
        if ((second = tab ? strchr(tab, '\t') : NULL)) *second++ = 0;
        if (!MultiByteToWideChar(CP_UTF8, 0, line, -1, name, ARRAYSIZE(name)) || !valid_name(name, wcslen(name)))
            continue;
        if (!tab || !MultiByteToWideChar(CP_UTF8, 0, tab, -1, comment, ARRAYSIZE(comment))) comment[0] = 0;
        if (folders)
        {
            if (_wcsicmp(name, server) || !second ||
                !MultiByteToWideChar(CP_UTF8, 0, second, -1, folder, ARRAYSIZE(folder)) || !folder[0]) continue;
            /* Only the first of its names is one to connect to (net-connect knows the rest):
             * a share of two crashes XP's shell when it cannot be connected. */
            folder[wcscspn(folder, L"\\")] = 0;
            swprintf(remote, REMOTE_MAX_CHARS, L"\\\\%ls\\%ls", server, folder);
        }
        else if (server) swprintf(remote, REMOTE_MAX_CHARS, L"\\\\%ls\\%ls", server, name);
        else swprintf(remote, REMOTE_MAX_CHARS, L"\\\\%ls", name);
        /* A computer with several folders has as many lines, one after the other. */
        if (enumeration->count && !_wcsicmp(enumeration->items[enumeration->count - 1].remote, remote))
            continue;
        if (!add_item(enumeration, server ? RESOURCEDISPLAYTYPE_SHARE : RESOURCEDISPLAYTYPE_SERVER, remote, comment))
            return FALSE;
    }
    return TRUE;
}

/* The computers that offer this protocol, or with SERVER the folders that it
 * announced: what network-shortcuts last wrote. */
static DWORD list_computers(struct enumeration *enumeration, const WCHAR *server)
{
    HANDLE file = CreateFileW(COMPUTERS, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE, NULL, OPEN_EXISTING,
                              0, NULL);
    DWORD done = 0, error = 0;
    char *text;

    /* None announced themselves, or My Network Places' scan is off. */
    if (file == INVALID_HANDLE_VALUE) return 0;
    if ((text = HeapAlloc(GetProcessHeap(), 0, ANSWER_BYTES)))
    {
        if (!ReadFile(file, text, ANSWER_BYTES - 1, &done, NULL)) done = 0;
        text[done] = 0;
        if (!add_lines(enumeration, text, server, server != NULL)) error = WN_OUT_OF_MEMORY;
        HeapFree(GetProcessHeap(), 0, text);
    }
    else error = WN_OUT_OF_MEMORY;
    CloseHandle(file);
    return error;
}

static DWORD list_shares(struct enumeration *enumeration, const WCHAR *server)
{
    char *reply;
    WCHAR remote[REMOTE_MAX_CHARS];
    DWORD error;

    /* The folders a server announced; without any it is asked, which WebDAV and NFS
     * servers answer with none. */
    if (PROTOCOL != SMB && ((error = list_computers(enumeration, server)) || enumeration->count)) return error;
    if (!(reply = HeapAlloc(GetProcessHeap(), 0, ANSWER_BYTES))) return WN_OUT_OF_MEMORY;
    /* As a guest, or with a password the keyring has: asking for one is
     * NPAddConnection3's. */
    swprintf(remote, REMOTE_MAX_CHARS, L"\\\\%ls", server);
    error = connect_to(remote, TRUE, NULL, NULL, NULL, FALSE, reply, ANSWER_BYTES, NULL);
    /* XP's shell then connects to the server, where NPAddConnection3 asks: it does so for
     * a wrong logon only. */
    if (error == UNKNOWN_SERVER || error == CHANGED_SERVER) error = ERROR_LOGON_FAILURE;
    if (!error && !add_lines(enumeration, reply, server, FALSE)) error = WN_OUT_OF_MEMORY;
    HeapFree(GetProcessHeap(), 0, reply);
    return error;
}

/* What is in CONTAINER: the network holds the workgroup, which holds the
 * computers, which hold their shares. Only SMB has a workgroup. */
static DWORD list_container(struct enumeration *enumeration, const WCHAR *container)
{
    WCHAR server[NAME_MAX_CHARS], share[NAME_MAX_CHARS];
    const WCHAR *rest;

    if (!container || !*container || !_wcsicmp(container, PROVIDER))
    {
        if (PROTOCOL != SMB) return list_computers(enumeration, NULL);
        return add_item(enumeration, RESOURCEDISPLAYTYPE_DOMAIN, WORKGROUP, NULL) ? 0 : WN_OUT_OF_MEMORY;
    }
    if (PROTOCOL == SMB && !_wcsicmp(container, WORKGROUP)) return list_computers(enumeration, NULL);
    if (!own_name(container)) return WN_BAD_NETNAME;
    if (!split_path(container, server, share, &rest)) return WN_BAD_NETNAME;
    if (share[0]) return WN_NOT_CONTAINER;
    return list_shares(enumeration, server);
}

DWORD APIENTRY NPOpenEnum(DWORD scope, DWORD type, DWORD usage, NETRESOURCEW *resource, HANDLE *handle)
{
    struct enumeration *enumeration;
    DWORD error = 0;

    if (scope != RESOURCE_CONNECTED && scope != RESOURCE_GLOBALNET) return WN_NOT_SUPPORTED;
    /* Printers are not shared with this provider. */
    if (type != RESOURCETYPE_ANY && !(type & RESOURCETYPE_DISK)) return WN_NOT_SUPPORTED;
    if (!handle) return ERROR_INVALID_PARAMETER;
    if (!(enumeration = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*enumeration))))
        return WN_OUT_OF_MEMORY;
    enumeration->scope = scope;
    enumeration->next = 'A';
    if (scope == RESOURCE_GLOBALNET) error = list_container(enumeration, resource ? resource->lpRemoteName : NULL);
    /* A caller who wants only one kind: shares connect, the rest contain. */
    if (!error && usage && enumeration->count &&
        !(usage & (enumeration->items[0].display == RESOURCEDISPLAYTYPE_SHARE
                   ? RESOURCEUSAGE_CONNECTABLE : RESOURCEUSAGE_CONTAINER)))
        enumeration->given = enumeration->count;
    if (error)
    {
        free_enumeration(enumeration);
        return error;
    }
    *handle = enumeration;
    return WN_SUCCESS;
}

/* Puts STRING at the end of the free space, which ends at *END. */
static WCHAR *put_string(WCHAR **end, const WCHAR *string)
{
    *end -= wcslen(string) + 1;
    return wcscpy(*end, string);
}

/* The bytes a NETRESOURCE with these strings takes. */
static size_t resource_size(const WCHAR *local, const WCHAR *remote, const WCHAR *comment)
{
    size_t chars = wcslen(PROVIDER) + 1;

    if (local) chars += wcslen(local) + 1;
    if (remote) chars += wcslen(remote) + 1;
    if (comment) chars += wcslen(comment) + 1;
    return sizeof(NETRESOURCEW) + chars * sizeof(WCHAR);
}

/* Fills RESOURCE, with its strings before *END. */
static void put_resource(NETRESOURCEW *resource, WCHAR **end, DWORD scope, DWORD display, const WCHAR *local,
                         const WCHAR *remote, const WCHAR *comment)
{
    BOOL share = display == RESOURCEDISPLAYTYPE_SHARE;

    memset(resource, 0, sizeof(*resource));
    resource->dwScope = scope;
    resource->dwType = share ? RESOURCETYPE_DISK : RESOURCETYPE_ANY;
    resource->dwDisplayType = display;
    resource->dwUsage = share ? RESOURCEUSAGE_CONNECTABLE : RESOURCEUSAGE_CONTAINER;
    if (local) resource->lpLocalName = put_string(end, local);
    if (remote) resource->lpRemoteName = put_string(end, remote);
    if (comment) resource->lpComment = put_string(end, comment);
    resource->lpProvider = put_string(end, PROVIDER);
}

DWORD APIENTRY NPEnumResource(HANDLE handle, DWORD *count, void *buffer, DWORD *size)
{
    struct enumeration *enumeration = handle;
    NETRESOURCEW *next = buffer;
    WCHAR remote[REMOTE_MAX_CHARS] = {0}, local[] = L"A:", *end;
    DWORD wanted, found = 0, drives;
    size_t needed = 0, room;

    if (!enumeration || !count || !buffer || !size) return ERROR_INVALID_PARAMETER;
    wanted = *count;
    room = *size;
    end = (WCHAR *)((char *)buffer + (*size & ~1u));
    if (enumeration->scope == RESOURCE_CONNECTED)
    {
        drives = GetLogicalDrives();
        for (; found < wanted && enumeration->next <= 'Z'; enumeration->next++)
        {
            local[0] = enumeration->next;
            if (!(drives & (1u << (local[0] - 'A'))) || !drive_share(local[0], remote) || !reachable(local[0]))
                continue;
            needed = resource_size(local, remote, NULL);
            if (needed > room) break;
            room -= needed;
            put_resource(next++, &end, RESOURCE_CONNECTED, RESOURCEDISPLAYTYPE_SHARE, local, remote, NULL);
            found++;
        }
        if (!found && enumeration->next <= 'Z') needed = resource_size(local, remote, NULL);
        else needed = 0;
    }
    else
    {
        for (; found < wanted && enumeration->given < enumeration->count; enumeration->given++)
        {
            struct item *item = &enumeration->items[enumeration->given];

            needed = resource_size(NULL, item->remote, item->comment);
            if (needed > room) break;
            room -= needed;
            put_resource(next++, &end, RESOURCE_GLOBALNET, item->display, NULL, item->remote, item->comment);
            found++;
        }
        if (found || enumeration->given >= enumeration->count) needed = 0;
    }
    *count = found;
    if (found) return WN_SUCCESS;
    if (!needed) return WN_NO_MORE_ENTRIES;
    *size = needed;
    return WN_MORE_DATA;
}

DWORD APIENTRY NPCloseEnum(HANDLE handle)
{
    if (!handle) return WN_BAD_HANDLE;
    free_enumeration(handle);
    return WN_SUCCESS;
}

/* ---- What a name stands for --------------------------------------------- */

/* One resource into BUFFER, with REST copied behind it for *SYSTEM. */
static DWORD give_resource(void *buffer, DWORD *size, DWORD display, const WCHAR *remote, const WCHAR *rest,
                           WCHAR **system)
{
    size_t needed = resource_size(NULL, remote, NULL);
    WCHAR *end;

    if (rest) needed += (wcslen(rest) + 1) * sizeof(WCHAR);
    if (!buffer || *size < needed)
    {
        *size = needed;
        return WN_MORE_DATA;
    }
    end = (WCHAR *)((char *)buffer + (*size & ~1u));
    if (system) *system = rest ? put_string(&end, rest) : NULL;
    put_resource(buffer, &end, RESOURCE_GLOBALNET, display, NULL, remote, NULL);
    return WN_SUCCESS;
}

/* NAME, a UNC name of ours, or its spelling in SPELLED if XP changed its case: a
 * shortcut has the path in capitals ("\\\\NAS@FTP\\FTPROOT"), which the shell then
 * makes pretty ("\\\\Nas@ftp\\ftproot"). net-connect knows the folders' own. */
static const WCHAR *in_own_case(const WCHAR *name, WCHAR spelled[REMOTE_MAX_CHARS])
{
#if PROTOCOL != SMB
    static const WCHAR *const canonical[] = {L"@SFTP", L"@FTP", L"@NFS", L"@SSL", L"\\SftpRoot", L"\\FtpRoot",
                                             L"\\DavWWWRoot"};
    struct request request = {0};
    char reply[1024];
    const WCHAR *at;
    BOOL changed = TRUE;
    size_t i;

    for (at = name; *at; at++) if (IsCharLowerW(*at)) changed = FALSE;
    for (i = 0; i < ARRAYSIZE(canonical) && !changed; i++)
        for (at = name; *at && !changed; at++)
            changed = begins(at, canonical[i]) && wcsncmp(at, canonical[i], wcslen(canonical[i]));
    if (!changed || !is_unc(name)) return name;
    request.length = sprintf(request.text, "op=spell\n");
    add_remote(&request, name);
    if (run_helper(module, L"net-connect", &request, reply, sizeof(reply))) return name;
    reply[strcspn(reply, "\n")] = 0;
    return unc_name(reply, spelled) ? spelled : name;
#else
    (void)spelled;
    return name;
#endif
}

/* XP's shell asks it about a name typed or browsed to. Nothing is looked up on
 * the network: a computer that is not there shows when it is opened. */
DWORD APIENTRY NPGetResourceInformation(NETRESOURCEW *resource, void *buffer, DWORD *size, WCHAR **system)
{
    WCHAR server[NAME_MAX_CHARS], share[NAME_MAX_CHARS], remote[REMOTE_MAX_CHARS], spelled[REMOTE_MAX_CHARS];
    const WCHAR *name, *rest;

    if (!resource || !size) return ERROR_INVALID_PARAMETER;
    if (!(name = resource->lpRemoteName)) return WN_BAD_NETNAME;
    if (!_wcsicmp(name, PROVIDER))
        return give_resource(buffer, size, RESOURCEDISPLAYTYPE_NETWORK, PROVIDER, NULL, system);
    if (PROTOCOL == SMB && !_wcsicmp(name, WORKGROUP))
        return give_resource(buffer, size, RESOURCEDISPLAYTYPE_DOMAIN, WORKGROUP, NULL, system);
    if (own_name(name)) name = in_own_case(name, spelled);
    if (!own_name(name) || !split_path(name, server, share, &rest)) return WN_BAD_NETNAME;
    if (share[0]) swprintf(remote, REMOTE_MAX_CHARS, L"\\\\%ls\\%ls", server, share);
    else swprintf(remote, REMOTE_MAX_CHARS, L"\\\\%ls", server);
    return give_resource(buffer, size, share[0] ? RESOURCEDISPLAYTYPE_SHARE : RESOURCEDISPLAYTYPE_SERVER,
                         remote, rest, system);
}

DWORD APIENTRY NPGetResourceParent(NETRESOURCEW *resource, void *buffer, DWORD *size)
{
    WCHAR server[NAME_MAX_CHARS], share[NAME_MAX_CHARS], remote[REMOTE_MAX_CHARS];
    const WCHAR *name, *rest;

    if (!resource || !size) return ERROR_INVALID_PARAMETER;
    if (!(name = resource->lpRemoteName)) return WN_BAD_NETNAME;
    if (PROTOCOL == SMB && !_wcsicmp(name, WORKGROUP))
        return give_resource(buffer, size, RESOURCEDISPLAYTYPE_NETWORK, PROVIDER, NULL, NULL);
    if (!own_name(name) || !split_path(name, server, share, &rest)) return WN_BAD_NETNAME;
    if (!share[0] && PROTOCOL != SMB)
        return give_resource(buffer, size, RESOURCEDISPLAYTYPE_NETWORK, PROVIDER, NULL, NULL);
    if (!share[0]) return give_resource(buffer, size, RESOURCEDISPLAYTYPE_DOMAIN, WORKGROUP, NULL, NULL);
    swprintf(remote, REMOTE_MAX_CHARS, L"\\\\%ls", server);
    return give_resource(buffer, size, RESOURCEDISPLAYTYPE_SERVER, remote, NULL, NULL);
}

/* A name for a list: in the list of what holds it, the last part of the path. */
DWORD APIENTRY NPFormatNetworkName(WCHAR *remote, WCHAR *formatted, DWORD *length, DWORD flags,
                                   DWORD chars_per_line)
{
    const WCHAR *name = remote, *slash;
    DWORD needed;

    (void)chars_per_line;
    if (!remote || !length) return ERROR_INVALID_PARAMETER;
    if ((flags & WNFMT_INENUM) && (slash = wcsrchr(remote, '\\')) && slash[1]) name = slash + 1;
    needed = wcslen(name) + 1;
    if (!formatted || *length < needed)
    {
        *length = needed;
        return WN_MORE_DATA;
    }
    wcscpy(formatted, name);
    return WN_SUCCESS;
}

/* ---- At logon ----------------------------------------------------------- */

/* For xptray.exe, at logon: drops the network drives, of all providers, whose mount is gone (they
 * outlive the session), then connects the ones to be reconnected. Returns what
 * WNetRestoreConnection does. Takes as long as the servers do. */
DWORD WINAPI ReconnectNetworkDrives(void)
{
    typedef DWORD (WINAPI *restore)(HWND, LPCWSTR);
    WCHAR remote[REMOTE_MAX_CHARS], letter;
    DWORD drives = GetLogicalDrives();
    restore connect;
    HMODULE mpr;

    for (letter = 'A'; letter <= 'Z'; letter++)
    {
        if ((drives & (1u << (letter - 'A'))) && network_drive(letter, remote) && !reachable(letter) &&
            define_drive(letter, NULL))
            announce(letter, FALSE);
    }
    if (!(mpr = LoadLibraryW(L"mpr.dll")) ||
        !(connect = (restore)(void *)GetProcAddress(mpr, "WNetRestoreConnectionW"))) return ERROR_NO_NETWORK;
    return connect(NULL, NULL);
}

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
