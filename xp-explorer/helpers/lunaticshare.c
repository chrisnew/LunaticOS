/* LunaticOS's share provider: XP's folder sharing over Samba's usershares.
 *
 * XP's Sharing tab (ntshrui.dll) shares folders with netapi32's NetShare*
 * functions, which Wine does not have for the local computer: Wine's
 * netapi32 passes them to this DLL (patch 0176), named by the value
 * ShareProvider of HKLM\Software\win4wine (w4w extras).
 *
 * A share is a Samba usershare, a file in /var/lib/samba/usershares that
 * Samba reads as it changes. Lists are read from those files here, since XP
 * asks for them again and again (its hand on a shared folder's icon). Shares
 * are made and removed by smb-share beside this DLL (session/smb-share.c),
 * which runs "net usershare" and starts and stops Samba.
 *
 * "Allow network users to change my files" is Everyone's access in the
 * share's security descriptor: full control with it, reading without. Visitors,
 * guests or with an account, act as lunatic-net (session/samba-setup.c).
 *
 * A usershare names a Linux folder; the Windows path it was shared by is kept
 * in HKLM\Software\win4wine\Shares, since several can lead to one folder, and
 * XP finds a share by its path.
 *
 * Who uses the shares (sessions, open files, a share's connections; Wine patch
 * L0034) is asked of smb-share too, and only when a program asks for that: it
 * costs a process that runs as root (session/shares-root.c).
 *
 * The DLL is also the class Shell.LocalMachine, XP's shgina.dll's, as far as
 * the tab needs it: ntshrui asks it whether guests may come in over the
 * network, and offers nothing without it. They may.
 *
 * Public Win32 APIs, and Wine's path functions. */
#ifndef UNICODE
#define UNICODE
#endif
#define WIN32_LEAN_AND_MEAN
#define COBJMACROS
#include <windows.h>
#include <lm.h>
#include <oaidl.h>
#include "linuxhelper.h"

#define USERSHARES L"Z:\\var\\lib\\samba\\usershares"
#define PATHS_KEY L"Software\\win4wine\\Shares"

/* Samba's and Windows' limit of a share name, and a comment's of ours. */
#define SHARE_CHARS 81
#define COMMENT_CHARS 257
/* A self-relative security descriptor with one ACE. */
#define SD_BYTES 128
/* More shares than anyone makes by hand. */
#define MAX_SHARES 256

struct share
{
    WCHAR name[SHARE_CHARS];
    WCHAR comment[COMMENT_CHARS];
    WCHAR path[MAX_PATH];  /* as Windows names it */
    BOOL writable;
    DWORD uses;            /* connections now, where the caller shows them */
};

static HINSTANCE module;

/* ---- The usershares ----------------------------------------------------- */

typedef WCHAR *(CDECL *dos_file_name)(const char *);

/* The Windows path of the folder UNIX_PATH that share NAME is of: the one it
 * was shared by, while that still names this folder, else Wine's. */
static BOOL windows_path(const WCHAR *name, const WCHAR *unix_path, WCHAR path[MAX_PATH])
{
    dos_file_name get = (dos_file_name)(void *)GetProcAddress(GetModuleHandleW(L"kernel32.dll"),
                                                              "wine_get_dos_file_name");
    WCHAR pair[2 * MAX_PATH + 2] = {0}, *dos;
    DWORD size = sizeof(pair) - 2 * sizeof(WCHAR);
    char utf8[4 * MAX_PATH];

    /* Two strings: the Windows path and the Linux folder it led to. */
    if (!RegGetValueW(HKEY_LOCAL_MACHINE, PATHS_KEY, name, RRF_RT_REG_MULTI_SZ, NULL, pair, &size) &&
        pair[0] && wcslen(pair) < MAX_PATH && !wcscmp(pair + wcslen(pair) + 1, unix_path))
    {
        wcscpy(path, pair);
        return TRUE;
    }
    if (!get || !WideCharToMultiByte(CP_UNIXCP, 0, unix_path, -1, utf8, sizeof(utf8), NULL, NULL) ||
        !(dos = get(utf8))) return FALSE;
    lstrcpynW(path, dos, MAX_PATH);
    HeapFree(GetProcessHeap(), 0, dos);
    return TRUE;
}

static void keep_path(const WCHAR *name, const WCHAR *path, const WCHAR *unix_path)
{
    WCHAR pair[2 * MAX_PATH + 2];
    size_t first = wcslen(path) + 1, second = wcslen(unix_path) + 1;
    HKEY key;

    if (first > MAX_PATH || second > MAX_PATH) return;
    memcpy(pair, path, first * sizeof(WCHAR));
    memcpy(pair + first, unix_path, second * sizeof(WCHAR));
    pair[first + second] = 0;
    if (RegCreateKeyExW(HKEY_LOCAL_MACHINE, PATHS_KEY, 0, NULL, 0, KEY_SET_VALUE, NULL, &key, NULL)) return;
    RegSetValueExW(key, name, 0, REG_MULTI_SZ, (const BYTE *)pair, (first + second + 1) * sizeof(WCHAR));
    RegCloseKey(key);
}

static void forget_path(const WCHAR *name)
{
    RegDeleteKeyValueW(HKEY_LOCAL_MACHINE, PATHS_KEY, name);
}

/* The share in the usershare file NAME, a list of "key=value" lines. */
static BOOL read_share(const WCHAR *name, struct share *share)
{
    WCHAR file_name[MAX_PATH], unix_path[MAX_PATH] = {0};
    char text[4096], *line, *next, *value;
    DWORD done = 0;
    HANDLE file;

    if (_snwprintf(file_name, MAX_PATH, USERSHARES L"\\%ls", name) < 0) return FALSE;
    file_name[MAX_PATH - 1] = 0;
    file = CreateFileW(file_name, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL,
                       OPEN_EXISTING, 0, NULL);
    if (file == INVALID_HANDLE_VALUE) return FALSE;
    if (!ReadFile(file, text, sizeof(text) - 1, &done, NULL)) done = 0;
    CloseHandle(file);
    text[done] = 0;

    memset(share, 0, sizeof(*share));
    lstrcpynW(share->name, name, SHARE_CHARS);
    for (line = text; line && *line; line = next)
    {
        if ((next = strchr(line, '\n'))) *next++ = 0;
        if (!(value = strchr(line, '='))) continue;
        *value++ = 0;
        if (!strcmp(line, "path"))
            MultiByteToWideChar(CP_UTF8, 0, value, -1, unix_path, MAX_PATH - 1);
        else if (!strcmp(line, "comment"))
            MultiByteToWideChar(CP_UTF8, 0, value, -1, share->comment, COMMENT_CHARS - 1);
        else if (!strcmp(line, "sharename"))
            MultiByteToWideChar(CP_UTF8, 0, value, -1, share->name, SHARE_CHARS - 1);
        else if (!strcmp(line, "usershare_acl"))
            share->writable = strstr(value, ":F") || strstr(value, ":f");
    }
    return unix_path[0] && windows_path(name, unix_path, share->path);
}

/* All shares, in a list to be freed with HeapFree; none where Samba is not set
 * up for them. */
static struct share *read_shares(DWORD *count)
{
    struct share *shares = HeapAlloc(GetProcessHeap(), 0, MAX_SHARES * sizeof(*shares));
    WIN32_FIND_DATAW data;
    HANDLE find;

    *count = 0;
    if (!shares) return NULL;
    find = FindFirstFileW(USERSHARES L"\\*", &data);
    if (find == INVALID_HANDLE_VALUE) return shares;
    do
    {
        /* "net" writes a share into a file of its own, ":tmp...", first. */
        if (data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY || data.cFileName[0] == ':' ||
            data.cFileName[0] == '.' || wcslen(data.cFileName) >= SHARE_CHARS) continue;
        if (read_share(data.cFileName, &shares[*count])) (*count)++;
    } while (*count < MAX_SHARES && FindNextFileW(find, &data));
    FindClose(find);
    return shares;
}

/* The share NAME, whose case does not matter. */
static NET_API_STATUS find_share(const WCHAR *name, struct share *share)
{
    struct share *shares;
    DWORD count, i;
    NET_API_STATUS ret = NERR_NetNameNotFound;

    if (!name) return ERROR_INVALID_PARAMETER;
    if (!(shares = read_shares(&count))) return ERROR_NOT_ENOUGH_MEMORY;
    for (i = 0; i < count && ret; i++)
    {
        if (_wcsicmp(shares[i].name, name)) continue;
        *share = shares[i];
        ret = NERR_Success;
    }
    HeapFree(GetProcessHeap(), 0, shares);
    return ret;
}

/* ---- Access ------------------------------------------------------------- */

static BOOL everyone(BYTE sid[SECURITY_MAX_SID_SIZE])
{
    DWORD size = SECURITY_MAX_SID_SIZE;

    return CreateWellKnownSid(WinWorldSid, NULL, sid, &size);
}

/* A security descriptor that gives Everyone full control, or reading. */
static BOOL make_descriptor(BOOL writable, void *buffer)
{
    BYTE sid[SECURITY_MAX_SID_SIZE];
    DWORD acl_buffer[24], size = SD_BYTES;
    ACL *acl = (ACL *)acl_buffer;
    SECURITY_DESCRIPTOR descriptor;

    return everyone(sid) && InitializeAcl(acl, sizeof(acl_buffer), ACL_REVISION) &&
           AddAccessAllowedAce(acl, ACL_REVISION,
                               writable ? FILE_ALL_ACCESS : FILE_GENERIC_READ | FILE_GENERIC_EXECUTE, sid) &&
           InitializeSecurityDescriptor(&descriptor, SECURITY_DESCRIPTOR_REVISION) &&
           SetSecurityDescriptorDacl(&descriptor, TRUE, acl, FALSE) &&
           MakeSelfRelativeSD(&descriptor, buffer, &size);
}

/* What DESCRIPTOR lets Everyone do, in *WRITABLE. A usershare knows only Everyone,
 * who reads or also writes: a list that says something else (nobody, a user of
 * its own, "Deny") is refused, so that nobody gets more than it says.
 * Administrators may be in it, as the console's wizard puts them there: they come
 * in as everyone does. Without a descriptor the share is for reading. */
static NET_API_STATUS wanted_access(PSECURITY_DESCRIPTOR descriptor, BOOL *writable)
{
    BYTE world[SECURITY_MAX_SID_SIZE], administrators[SECURITY_MAX_SID_SIZE];
    DWORD size = sizeof(administrators), i;
    BOOL present, defaulted, reads = FALSE;
    ACCESS_ALLOWED_ACE *ace;
    ACL *acl;

    *writable = FALSE;
    if (!descriptor) return NERR_Success;
    if (!GetSecurityDescriptorDacl(descriptor, &present, &acl, &defaulted) || !everyone(world) ||
        !CreateWellKnownSid(WinBuiltinAdministratorsSid, NULL, administrators, &size))
        return ERROR_INVALID_PARAMETER;
    /* No list of access: everyone may do everything. */
    if (!present || !acl)
    {
        *writable = TRUE;
        return NERR_Success;
    }
    for (i = 0; i < acl->AceCount; i++)
    {
        if (!GetAce(acl, i, (void **)&ace)) return ERROR_INVALID_PARAMETER;
        if (ace->Header.AceType != ACCESS_ALLOWED_ACE_TYPE) return ERROR_NOT_SUPPORTED;
        if (EqualSid(&ace->SidStart, administrators)) continue;
        if (!EqualSid(&ace->SidStart, world)) return ERROR_NOT_SUPPORTED;
        if (ace->Mask & (FILE_READ_DATA | GENERIC_READ | GENERIC_ALL)) reads = TRUE;
        if (ace->Mask & (FILE_WRITE_DATA | GENERIC_WRITE | GENERIC_ALL)) *writable = TRUE;
    }
    return reads ? NERR_Success : ERROR_NOT_SUPPORTED;
}

/* ---- Lists -------------------------------------------------------------- */

static void count_uses(struct share *shares, DWORD count);

/* Whether LEVEL's connections are shown: by the Shared Folders console. XP's
 * Explorer asks for the shares again and again, and only for their folders. */
static BOOL wants_uses(DWORD level)
{
    return (level == 2 || level == 502) && GetModuleHandleW(L"filemgmt.dll");
}

static size_t level_size(DWORD level)
{
    switch (level)
    {
    case 0: return sizeof(SHARE_INFO_0);
    case 1: return sizeof(SHARE_INFO_1);
    case 2: return sizeof(SHARE_INFO_2);
    case 501: return sizeof(SHARE_INFO_501);
    case 502: return sizeof(SHARE_INFO_502);
    case 1005: return sizeof(SHARE_INFO_1005);
    default: return 0;
    }
}

/* The room the strings and the descriptor of one share take at most. */
#define EXTRA_BYTES ((SHARE_CHARS + COMMENT_CHARS + MAX_PATH) * sizeof(WCHAR) + SD_BYTES + 8)

static WCHAR *append(BYTE **end, const WCHAR *string)
{
    WCHAR *copy = (WCHAR *)*end;

    wcscpy(copy, string);
    *end += (wcslen(string) + 1) * sizeof(WCHAR);
    return copy;
}

/* SHARE as a structure of LEVEL at SLOT, with what it points to at *END. */
static void fill(DWORD level, const struct share *share, void *slot, BYTE **end)
{
    SHARE_INFO_502 *info = slot;  /* the levels' common beginning */

    if (level == 1005)
    {
        ((SHARE_INFO_1005 *)slot)->shi1005_flags = 0;
        return;
    }
    info->shi502_netname = append(end, share->name);
    if (level == 0) return;
    info->shi502_type = STYPE_DISKTREE;
    info->shi502_remark = append(end, share->comment);
    if (level == 501) ((SHARE_INFO_501 *)slot)->shi501_flags = 0;
    if (level != 2 && level != 502) return;
    info->shi502_permissions = 0;
    info->shi502_max_uses = SHI_USES_UNLIMITED;
    info->shi502_current_uses = share->uses;
    info->shi502_path = append(end, share->path);
    info->shi502_passwd = NULL;
    if (level == 2) return;
    info->shi502_reserved = 0;
    *end = (BYTE *)(((ULONG_PTR)*end + 7) & ~(ULONG_PTR)7);
    info->shi502_security_descriptor = NULL;
    if (make_descriptor(share->writable, *end))
    {
        info->shi502_security_descriptor = *end;
        info->shi502_reserved = GetSecurityDescriptorLength(*end);
        *end += info->shi502_reserved;
    }
}

/* COUNT shares as structures of LEVEL, in one buffer of NetApiBufferAllocate. */
static NET_API_STATUS give(DWORD level, const struct share *shares, DWORD count, BYTE **buffer)
{
    size_t size = level_size(level);
    NET_API_STATUS ret;
    BYTE *end;
    DWORD i;

    if ((ret = NetApiBufferAllocate(count * (size + EXTRA_BYTES) + 1, (void **)buffer))) return ret;
    memset(*buffer, 0, count * size);
    end = *buffer + count * size;
    for (i = 0; i < count; i++) fill(level, &shares[i], *buffer + i * size, &end);
    return NERR_Success;
}

NET_API_STATUS WINAPI ShareProviderEnum(DWORD level, BYTE **buffer, DWORD preferred, DWORD *entries,
                                        DWORD *total, DWORD *resume)
{
    struct share *shares;
    NET_API_STATUS ret;
    DWORD count;

    (void)preferred;
    if (!buffer || !entries || !total) return ERROR_INVALID_PARAMETER;
    if (!level_size(level) || level == 1005) return ERROR_INVALID_LEVEL;
    if (!(shares = read_shares(&count))) return ERROR_NOT_ENOUGH_MEMORY;
    if (wants_uses(level)) count_uses(shares, count);
    if (!(ret = give(level, shares, count, buffer)))
    {
        *entries = *total = count;
        if (resume) *resume = 0;
    }
    HeapFree(GetProcessHeap(), 0, shares);
    return ret;
}

NET_API_STATUS WINAPI ShareProviderGetInfo(const WCHAR *name, DWORD level, BYTE **buffer)
{
    struct share share;
    NET_API_STATUS ret;

    if (!buffer) return ERROR_INVALID_PARAMETER;
    if (!level_size(level)) return ERROR_INVALID_LEVEL;
    if ((ret = find_share(name, &share))) return ret;
    return give(level, &share, 1, buffer);
}

/* ---- Visitors ----------------------------------------------------------- */

/* A line of the helper's list (session/smb-share.c, op=visitors), its fields cut apart. */
struct line
{
    WCHAR *field[7];
    int fields;
};

struct visitors
{
    WCHAR *text;
    struct line *lines;
    DWORD count;
};

static void free_visitors(struct visitors *list)
{
    HeapFree(GetProcessHeap(), 0, list->text);
    HeapFree(GetProcessHeap(), 0, list->lines);
    memset(list, 0, sizeof(*list));
}

/* Asks the helper who uses the shares now. */
static NET_API_STATUS read_visitors(struct visitors *list)
{
    struct request request = {0};
    char *reply = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, ANSWER_BYTES);
    NET_API_STATUS ret = ERROR_NOT_ENOUGH_MEMORY;
    DWORD size, count = 0;
    WCHAR *p, *next;

    memset(list, 0, sizeof(*list));
    if (!reply) return ret;
    request.length = sprintf(request.text, "op=visitors\n");
    if ((ret = run_helper(module, L"smb-share", &request, reply, ANSWER_BYTES))) goto done;
    ret = ERROR_NOT_ENOUGH_MEMORY;
    size = MultiByteToWideChar(CP_UTF8, 0, reply, -1, NULL, 0);
    if (!(list->text = HeapAlloc(GetProcessHeap(), 0, (size + 1) * sizeof(WCHAR)))) goto done;
    MultiByteToWideChar(CP_UTF8, 0, reply, -1, list->text, size);
    for (p = list->text; *p; p++) count += *p == '\n';
    if (!(list->lines = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, (count + 1) * sizeof(*list->lines)))) goto done;
    for (p = list->text; p && *p; p = next)
    {
        struct line *line = &list->lines[list->count];

        if ((next = wcschr(p, '\n'))) *next++ = 0;
        line->fields = 0;
        while (p && line->fields < (int)ARRAYSIZE(line->field))
        {
            line->field[line->fields++] = p;
            if ((p = wcschr(p, '\t'))) *p++ = 0;
        }
        /* S and T lines are complete with seven and six fields, F lines with six. */
        if (line->fields >= 6) list->count++;
    }
    ret = NERR_Success;
done:
    if (ret) free_visitors(list);
    HeapFree(GetProcessHeap(), 0, reply);
    return ret;
}

static DWORD number(const WCHAR *text)
{
    return wcstoul(text, NULL, 0);
}

/* A computer's name without the backslashes that Windows' names of them start with. */
static const WCHAR *bare(const WCHAR *computer)
{
    while (computer && *computer == '\\') computer++;
    return computer;
}

/* Whether WANTED, a filter that may be left out, is VALUE. */
static BOOL matches(const WCHAR *wanted, const WCHAR *value)
{
    return !wanted || !*wanted || !_wcsicmp(wanted, value);
}

/* The lines that WANTED takes from LIST as structures of SIZE in one buffer:
 * what the enumerations below have in common. */
typedef BOOL (*row_filter)(const struct line *line, const WCHAR *first, const WCHAR *second);
typedef void (*row_filler)(DWORD level, const struct visitors *list, DWORD index, void *slot, BYTE **end);

static NET_API_STATUS give_rows(const struct visitors *list, row_filter wanted, const WCHAR *first, const WCHAR *second,
                                row_filler fill_row, DWORD level, size_t size, BYTE **buffer, DWORD *entries,
                                DWORD *total)
{
    size_t strings = 0;
    DWORD count = 0, i, done = 0;
    NET_API_STATUS ret;
    BYTE *end;
    int j;

    for (i = 0; i < list->count; i++)
    {
        if (!wanted(&list->lines[i], first, second)) continue;
        count++;
        for (j = 0; j < list->lines[i].fields; j++) strings += wcslen(list->lines[i].field[j]) + MAX_PATH;
    }
    if ((ret = NetApiBufferAllocate(count * size + (strings + 1) * sizeof(WCHAR), (void **)buffer))) return ret;
    memset(*buffer, 0, count * size);
    end = *buffer + count * size;
    for (i = 0; i < list->count; i++)
        if (wanted(&list->lines[i], first, second)) fill_row(level, list, i, *buffer + done++ * size, &end);
    *entries = *total = count;
    return NERR_Success;
}

static DWORD count_lines(const struct visitors *list, WCHAR kind, int field, const WCHAR *value)
{
    DWORD count = 0, i;

    for (i = 0; i < list->count; i++)
        count += list->lines[i].field[0][0] == kind && !_wcsicmp(list->lines[i].field[field], value);
    return count;
}

static void count_uses(struct share *shares, DWORD count)
{
    struct visitors list;
    DWORD i;

    if (!count || read_visitors(&list)) return;
    for (i = 0; i < count; i++) shares[i].uses = count_lines(&list, 'T', 1, shares[i].name);
    free_visitors(&list);
}

/* S PID USER COMPUTER GUEST SECONDS PROTOCOL */
static BOOL is_session(const struct line *line, const WCHAR *computer, const WCHAR *user)
{
    return line->field[0][0] == 'S' && line->fields == 7 && matches(bare(computer), line->field[3]) &&
           matches(user, line->field[2]);
}

static void fill_session(DWORD level, const struct visitors *list, DWORD index, void *slot, BYTE **end)
{
    const struct line *line = &list->lines[index];
    SESSION_INFO_502 *info = slot;  /* levels 0, 1 and 2 are its beginning */
    WCHAR *computer = append(end, line->field[3]), *user;

    info->sesi502_cname = computer;
    if (level == 0) return;
    user = append(end, line->field[2]);
    if (level == 10)
    {
        ((SESSION_INFO_10 *)slot)->sesi10_username = user;
        ((SESSION_INFO_10 *)slot)->sesi10_time = number(line->field[5]);
        return;
    }
    info->sesi502_username = user;
    info->sesi502_num_opens = count_lines(list, 'F', 1, line->field[1]);
    info->sesi502_time = number(line->field[5]);
    info->sesi502_idle_time = 0;  /* Samba does not say */
    info->sesi502_user_flags = number(line->field[4]) ? SESS_GUEST : 0;
    if (level >= 2) info->sesi502_cltype_name = append(end, line->field[6]);
    if (level == 502) info->sesi502_transport = append(end, L"");
}

NET_API_STATUS WINAPI ShareProviderSessionEnum(const WCHAR *computer, const WCHAR *user, DWORD level, BYTE **buffer,
                                               DWORD preferred, DWORD *entries, DWORD *total, DWORD *resume)
{
    size_t size = level == 0 ? sizeof(SESSION_INFO_0) : level == 1 ? sizeof(SESSION_INFO_1) :
                  level == 2 ? sizeof(SESSION_INFO_2) : level == 10 ? sizeof(SESSION_INFO_10) :
                  level == 502 ? sizeof(SESSION_INFO_502) : 0;
    struct visitors list;
    NET_API_STATUS ret;

    (void)preferred;
    if (!buffer || !entries || !total) return ERROR_INVALID_PARAMETER;
    if (!size) return ERROR_INVALID_LEVEL;
    if ((ret = read_visitors(&list))) return ret;
    ret = give_rows(&list, is_session, computer, user, fill_session, level, size, buffer, entries, total);
    if (resume) *resume = 0;
    free_visitors(&list);
    return ret;
}

NET_API_STATUS WINAPI ShareProviderSessionDel(const WCHAR *computer, const WCHAR *user)
{
    NET_API_STATUS ret, found = NERR_ClientNameNotFound;
    struct request request;
    struct visitors list;
    DWORD i;

    if ((ret = read_visitors(&list))) return ret;
    for (i = 0; i < list.count; i++)
    {
        if (!is_session(&list.lines[i], computer, user)) continue;
        memset(&request, 0, sizeof(request));
        request.length = sprintf(request.text, "op=end\n");
        add_line(&request, "pid", list.lines[i].field[1]);
        if ((ret = run_helper(module, L"smb-share", &request, NULL, 0))) break;
        found = NERR_Success;
    }
    free_visitors(&list);
    return ret ? ret : found;
}

/* F PID USER COMPUTER ACCESS PATH */
static BOOL is_file(const struct line *line, const WCHAR *folder, const WCHAR *user)
{
    (void)folder;  /* compared by the caller's program: Shared Folders asks for all */
    return line->field[0][0] == 'F' && line->fields == 6 && matches(user, line->field[2]);
}

static void fill_file(DWORD level, const struct visitors *list, DWORD index, void *slot, BYTE **end)
{
    dos_file_name get = (dos_file_name)(void *)GetProcAddress(GetModuleHandleW(L"kernel32.dll"),
                                                              "wine_get_dos_file_name");
    const struct line *line = &list->lines[index];
    FILE_INFO_3 *info = slot;  /* level 2 is its beginning */
    DWORD mask = number(line->field[4]);
    char utf8[4 * MAX_PATH];
    WCHAR *dos = NULL;

    info->fi3_id = index + 1;
    if (level == 2) return;
    if (mask & (FILE_READ_DATA | FILE_EXECUTE)) info->fi3_permissions |= PERM_FILE_READ;
    if (mask & (FILE_WRITE_DATA | FILE_APPEND_DATA)) info->fi3_permissions |= PERM_FILE_WRITE;
    if (mask & DELETE) info->fi3_permissions |= PERM_FILE_CREATE;
    info->fi3_num_locks = 0;  /* Samba does not say */
    if (get && WideCharToMultiByte(CP_UNIXCP, 0, line->field[5], -1, utf8, sizeof(utf8), NULL, NULL)) dos = get(utf8);
    info->fi3_pathname = append(end, dos && wcslen(dos) < wcslen(line->field[5]) + MAX_PATH ? dos : line->field[5]);
    HeapFree(GetProcessHeap(), 0, dos);
    info->fi3_username = append(end, line->field[2]);
}

NET_API_STATUS WINAPI ShareProviderFileEnum(const WCHAR *folder, const WCHAR *user, DWORD level, BYTE **buffer,
                                            DWORD preferred, DWORD *entries, DWORD *total, DWORD_PTR *resume)
{
    size_t size = level == 2 ? sizeof(FILE_INFO_2) : level == 3 ? sizeof(FILE_INFO_3) : 0;
    struct visitors list;
    NET_API_STATUS ret;

    (void)preferred;
    if (!buffer || !entries || !total) return ERROR_INVALID_PARAMETER;
    if (!size) return ERROR_INVALID_LEVEL;
    if ((ret = read_visitors(&list))) return ret;
    ret = give_rows(&list, is_file, folder, user, fill_file, level, size, buffer, entries, total);
    if (resume) *resume = 0;
    free_visitors(&list);
    return ret;
}

/* Samba cannot close one file of a visitor, only disconnect the visitor. */
NET_API_STATUS WINAPI ShareProviderFileClose(DWORD id)
{
    (void)id;
    return ERROR_NOT_SUPPORTED;
}

/* T SHARE PID USER COMPUTER SECONDS: QUALIFIER is a share, or \\computer. */
static BOOL is_connection(const struct line *line, const WCHAR *qualifier, const WCHAR *unused)
{
    (void)unused;
    return line->field[0][0] == 'T' && line->fields == 6 &&
           !_wcsicmp(bare(qualifier), line->field[qualifier[0] == '\\' ? 4 : 1]);
}

static void fill_connection(DWORD level, const struct visitors *list, DWORD index, void *slot, BYTE **end)
{
    const struct line *line = &list->lines[index];
    CONNECTION_INFO_1 *info = slot;  /* level 0 is its beginning */

    info->coni1_id = index + 1;
    if (level == 0) return;
    info->coni1_type = STYPE_DISKTREE;
    info->coni1_num_opens = count_lines(list, 'F', 1, line->field[2]);
    info->coni1_num_users = 1;
    info->coni1_time = number(line->field[5]);
    info->coni1_username = append(end, line->field[3]);
    info->coni1_netname = append(end, line->field[1]);
}

NET_API_STATUS WINAPI ShareProviderConnectionEnum(const WCHAR *qualifier, DWORD level, BYTE **buffer,
                                                  DWORD preferred, DWORD *entries, DWORD *total, DWORD *resume)
{
    struct visitors list;
    NET_API_STATUS ret;

    (void)preferred;
    if (!qualifier || !buffer || !entries || !total) return ERROR_INVALID_PARAMETER;
    if (level > 1) return ERROR_INVALID_LEVEL;
    if ((ret = read_visitors(&list))) return ret;
    ret = give_rows(&list, is_connection, qualifier, NULL, fill_connection, level,
                    level ? sizeof(CONNECTION_INFO_1) : sizeof(CONNECTION_INFO_0), buffer, entries, total);
    if (resume) *resume = 0;
    free_visitors(&list);
    return ret;
}

/* ---- Changes ------------------------------------------------------------ */

/* Makes SHARE, or makes it anew over the one of its name. */
static NET_API_STATUS save_share(const struct share *share)
{
    WCHAR comment[COMMENT_CHARS], unix_path[MAX_PATH], *p;
    struct request request = {0};
    char reply[4 * MAX_PATH], *name;
    DWORD ret;

    if (!(name = unix_name(share->path))) return NERR_UnknownDevDir;
    ret = MultiByteToWideChar(CP_UNIXCP, 0, name, -1, unix_path, MAX_PATH);
    HeapFree(GetProcessHeap(), 0, name);
    if (!ret) return NERR_UnknownDevDir;
    /* A request is lines. */
    wcscpy(comment, share->comment);
    for (p = comment; *p; p++)
        if (*p < 32) *p = ' ';

    request.length = sprintf(request.text, "op=add\n");
    add_line(&request, "name", share->name);
    add_line(&request, "path", unix_path);
    add_line(&request, "comment", comment);
    if (share->writable) add_line(&request, "writable", L"1");
    reply[0] = 0;
    if ((ret = run_helper(module, L"smb-share", &request, reply, sizeof(reply)))) return ret;
    reply[strcspn(reply, "\n")] = 0;
    if (MultiByteToWideChar(CP_UTF8, 0, reply, -1, unix_path, MAX_PATH))
        keep_path(share->name, share->path, unix_path);
    return NERR_Success;
}

/* Copies SOURCE into a field of SIZE characters, if it fits. */
static BOOL take(WCHAR *field, size_t size, const WCHAR *source)
{
    if (!source) source = L"";
    if (wcslen(source) >= size) return FALSE;
    wcscpy(field, source);
    return TRUE;
}

static BOOL folder(const WCHAR *path)
{
    DWORD attributes = GetFileAttributesW(path);

    return attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY);
}

/* As XP's Server service does, let file sharing through the firewall when a folder
 * is shared; an administrator's password is asked for, only if it is closed
 * (session/firewall.c). The folder is shared even when it stays closed: the
 * Sharing tab says so. */
static void open_firewall(void)
{
    struct request request = {0};

    add_line(&request, "op", L"let");
    add_line(&request, "service", L"sharing");
    run_helper_for(module, L"firewall", &request, NULL, 0, 300000);
}

NET_API_STATUS WINAPI ShareProviderAdd(DWORD level, BYTE *buffer, DWORD *error)
{
    SHARE_INFO_502 *info = (SHARE_INFO_502 *)buffer;  /* level 2 is its beginning */
    struct share share, other;
    NET_API_STATUS ret;

    if (error) *error = 0;
    if (level != 2 && level != 502) return ERROR_INVALID_LEVEL;
    if (!info || !info->shi502_netname || !info->shi502_netname[0] || !info->shi502_path)
        return ERROR_INVALID_PARAMETER;
    /* Folders only: no printers or pipes. */
    if (info->shi502_type & 0xff) return ERROR_NOT_SUPPORTED;
    memset(&share, 0, sizeof(share));
    if (!take(share.name, SHARE_CHARS, info->shi502_netname)) return ERROR_INVALID_NAME;
    if (!take(share.path, MAX_PATH, info->shi502_path) || !folder(share.path)) return NERR_UnknownDevDir;
    if (!take(share.comment, COMMENT_CHARS, info->shi502_remark)) return ERROR_INVALID_PARAMETER;
    if ((ret = wanted_access(level == 502 ? info->shi502_security_descriptor : NULL, &share.writable))) return ret;
    if (!find_share(share.name, &other)) return NERR_DuplicateShare;
    if (!(ret = save_share(&share))) open_firewall();
    return ret;
}

NET_API_STATUS WINAPI ShareProviderSetInfo(const WCHAR *name, DWORD level, BYTE *buffer, DWORD *error)
{
    SHARE_INFO_502 *info = (SHARE_INFO_502 *)buffer;
    struct share share;
    NET_API_STATUS ret;

    if (error) *error = 0;
    if (level != 2 && level != 502 && level != 1004 && level != 1005 && level != 1006 && level != 1501)
        return ERROR_INVALID_LEVEL;
    if (!buffer) return ERROR_INVALID_PARAMETER;
    if ((ret = find_share(name, &share))) return ret;
    switch (level)
    {
    case 2:
    case 502:
        if (info->shi502_path && info->shi502_path[0] &&
            (!take(share.path, MAX_PATH, info->shi502_path) || !folder(share.path))) return NERR_UnknownDevDir;
        if (!take(share.comment, COMMENT_CHARS, info->shi502_remark)) return ERROR_INVALID_PARAMETER;
        if (level == 502 && info->shi502_security_descriptor &&
            (ret = wanted_access(info->shi502_security_descriptor, &share.writable))) return ret;
        break;
    case 1004:
        if (!take(share.comment, COMMENT_CHARS, ((SHARE_INFO_1004 *)buffer)->shi1004_remark))
            return ERROR_INVALID_PARAMETER;
        break;
    case 1501:
        if ((ret = wanted_access(((SHARE_INFO_1501 *)buffer)->shi1501_security_descriptor, &share.writable)))
            return ret;
        break;
    default:
        /* Flags and a limit of users, which a usershare does not have. */
        return NERR_Success;
    }
    return save_share(&share);
}

NET_API_STATUS WINAPI ShareProviderDel(const WCHAR *name, DWORD reserved)
{
    struct request request = {0};
    struct share share;
    NET_API_STATUS ret;

    (void)reserved;
    if ((ret = find_share(name, &share))) return ret;
    request.length = sprintf(request.text, "op=delete\n");
    add_line(&request, "name", share.name);
    if ((ret = run_helper(module, L"smb-share", &request, NULL, 0))) return ret;
    forget_path(share.name);
    return NERR_Success;
}

/* ---- Shell.LocalMachine -------------------------------------------------- */

/* shgina.dll's CLSID_CLocalMachine and ILocalMachine, laid out as its type
 * library describes the interface. */
static const GUID class_local_machine = {0x60664caf, 0xaf0d, 0x0005, {0xa3, 0x00, 0x5c, 0x7d, 0x25, 0xff, 0x22, 0xa0}};
static const GUID interface_local_machine = {0x60664caf, 0xaf0d, 0x1005,
                                             {0xa3, 0x00, 0x5c, 0x7d, 0x25, 0xff, 0x22, 0xa0}};

typedef struct machine machine;
struct machine_methods
{
    HRESULT (WINAPI *QueryInterface)(machine *, REFIID, void **);
    ULONG (WINAPI *AddRef)(machine *);
    ULONG (WINAPI *Release)(machine *);
    HRESULT (WINAPI *GetTypeInfoCount)(machine *, UINT *);
    HRESULT (WINAPI *GetTypeInfo)(machine *, UINT, LCID, void **);
    HRESULT (WINAPI *GetIDsOfNames)(machine *, REFIID, LPOLESTR *, UINT, LCID, DISPID *);
    HRESULT (WINAPI *Invoke)(machine *, DISPID, REFIID, LCID, WORD, DISPPARAMS *, VARIANT *, EXCEPINFO *, UINT *);
    HRESULT (WINAPI *get_MachineName)(machine *, VARIANT *);
    HRESULT (WINAPI *get_isGuestEnabled)(machine *, int, VARIANT_BOOL *);
    HRESULT (WINAPI *get_isFriendlyUIEnabled)(machine *, VARIANT_BOOL *);
    HRESULT (WINAPI *put_isFriendlyUIEnabled)(machine *, VARIANT_BOOL);
    HRESULT (WINAPI *get_isMultipleUsersEnabled)(machine *, VARIANT_BOOL *);
    HRESULT (WINAPI *put_isMultipleUsersEnabled)(machine *, VARIANT_BOOL);
    HRESULT (WINAPI *get_isRemoteConnectionsEnabled)(machine *, VARIANT_BOOL *);
    HRESULT (WINAPI *put_isRemoteConnectionsEnabled)(machine *, VARIANT_BOOL);
    HRESULT (WINAPI *get_AccountName)(machine *, VARIANT, VARIANT *);
    HRESULT (WINAPI *get_isUndockEnabled)(machine *, VARIANT_BOOL *);
    HRESULT (WINAPI *get_isShutdownAllowed)(machine *, VARIANT_BOOL *);
    HRESULT (WINAPI *get_isGuestAccessMode)(machine *, VARIANT_BOOL *);
    HRESULT (WINAPI *get_isOfflineFilesEnabled)(machine *, VARIANT_BOOL *);
    HRESULT (WINAPI *TurnOffComputer)(machine *);
    HRESULT (WINAPI *SignalUIHostFailure)(machine *);
    HRESULT (WINAPI *AllowExternalCredentials)(machine *);
    HRESULT (WINAPI *RequestExternalCredentials)(machine *);
    HRESULT (WINAPI *LogonWithExternalCredentials)(machine *, BSTR, BSTR, BSTR, VARIANT_BOOL *);
    HRESULT (WINAPI *InitiateInteractiveLogon)(machine *, BSTR, BSTR, BSTR, DWORD, VARIANT_BOOL *);
    HRESULT (WINAPI *UndockComputer)(machine *);
    HRESULT (WINAPI *EnableGuest)(machine *, int);
    HRESULT (WINAPI *DisableGuest)(machine *, int);
};
struct machine
{
    const struct machine_methods *methods;
    LONG references;
};

static LONG objects;

static HRESULT WINAPI machine_QueryInterface(machine *self, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IDispatch) &&
        !IsEqualGUID(iid, &interface_local_machine)) return E_NOINTERFACE;
    InterlockedIncrement(&self->references);
    *out = self;
    return S_OK;
}

static ULONG WINAPI machine_AddRef(machine *self)
{
    return InterlockedIncrement(&self->references);
}

static ULONG WINAPI machine_Release(machine *self)
{
    ULONG references = InterlockedDecrement(&self->references);

    if (!references)
    {
        HeapFree(GetProcessHeap(), 0, self);
        InterlockedDecrement(&objects);
    }
    return references;
}

/* Not for scripts: C and C++ call the methods. */
static HRESULT WINAPI machine_GetTypeInfoCount(machine *self, UINT *count)
{
    (void)self;
    if (!count) return E_POINTER;
    *count = 0;
    return S_OK;
}

static HRESULT WINAPI machine_GetTypeInfo(machine *self, UINT index, LCID locale, void **info)
{
    (void)self; (void)index; (void)locale; (void)info;
    return E_NOTIMPL;
}

static HRESULT WINAPI machine_GetIDsOfNames(machine *self, REFIID iid, LPOLESTR *names, UINT count, LCID locale,
                                            DISPID *ids)
{
    (void)self; (void)iid; (void)names; (void)count; (void)locale; (void)ids;
    return E_NOTIMPL;
}

static HRESULT WINAPI machine_Invoke(machine *self, DISPID id, REFIID iid, LCID locale, WORD flags,
                                     DISPPARAMS *parameters, VARIANT *result, EXCEPINFO *exception, UINT *argument)
{
    (void)self; (void)id; (void)iid; (void)locale; (void)flags; (void)parameters; (void)result; (void)exception;
    (void)argument;
    return E_NOTIMPL;
}

static HRESULT WINAPI machine_MachineName(machine *self, VARIANT *name)
{
    WCHAR buffer[MAX_COMPUTERNAME_LENGTH + 1];
    DWORD size = MAX_COMPUTERNAME_LENGTH + 1;

    (void)self;
    if (!name) return E_POINTER;
    VariantInit(name);
    if (!GetComputerNameW(buffer, &size)) return E_FAIL;
    if (!(name->bstrVal = SysAllocString(buffer))) return E_OUTOFMEMORY;
    name->vt = VT_BSTR;
    return S_OK;
}

static HRESULT answer(VARIANT_BOOL *out, VARIANT_BOOL value)
{
    if (!out) return E_POINTER;
    *out = value;
    return S_OK;
}

/* Visitors are guests (Samba's), for any kind of logon asked about. */
static HRESULT WINAPI machine_isGuestEnabled(machine *self, int kind, VARIANT_BOOL *enabled)
{
    (void)self; (void)kind;
    return answer(enabled, VARIANT_TRUE);
}

static HRESULT WINAPI machine_yes(machine *self, VARIANT_BOOL *enabled)
{
    (void)self;
    return answer(enabled, VARIANT_TRUE);
}

static HRESULT WINAPI machine_no(machine *self, VARIANT_BOOL *enabled)
{
    (void)self;
    return answer(enabled, VARIANT_FALSE);
}

static HRESULT WINAPI machine_put(machine *self, VARIANT_BOOL enabled)
{
    (void)self; (void)enabled;
    return E_NOTIMPL;
}

static HRESULT WINAPI machine_AccountName(machine *self, VARIANT account, VARIANT *name)
{
    (void)self; (void)account; (void)name;
    return E_NOTIMPL;
}

static HRESULT WINAPI machine_action(machine *self)
{
    (void)self;
    return E_NOTIMPL;
}

static HRESULT WINAPI machine_LogonWithExternalCredentials(machine *self, BSTR user, BSTR domain, BSTR password,
                                                           VARIANT_BOOL *done)
{
    (void)self; (void)user; (void)domain; (void)password; (void)done;
    return E_NOTIMPL;
}

static HRESULT WINAPI machine_InitiateInteractiveLogon(machine *self, BSTR user, BSTR domain, BSTR password,
                                                       DWORD timeout, VARIANT_BOOL *done)
{
    (void)self; (void)user; (void)domain; (void)password; (void)timeout; (void)done;
    return E_NOTIMPL;
}

/* Guests come and go with the shares (session/smb-share.c): nothing to do. */
static HRESULT WINAPI machine_guest(machine *self, int kind)
{
    (void)self; (void)kind;
    return S_OK;
}

static const struct machine_methods machine_methods =
{
    machine_QueryInterface, machine_AddRef, machine_Release,
    machine_GetTypeInfoCount, machine_GetTypeInfo, machine_GetIDsOfNames, machine_Invoke,
    machine_MachineName, machine_isGuestEnabled,
    machine_yes, machine_put,   /* the Welcome screen */
    machine_yes, machine_put,   /* several users */
    machine_no, machine_put,    /* remote desktop */
    machine_AccountName,
    machine_no,                 /* undocking */
    machine_yes,                /* shutting down */
    machine_yes,                /* Simple File Sharing: network users are guests */
    machine_no,                 /* offline files */
    machine_action, machine_action, machine_action, machine_action,
    machine_LogonWithExternalCredentials, machine_InitiateInteractiveLogon, machine_action,
    machine_guest, machine_guest,
};

static HRESULT WINAPI factory_QueryInterface(IClassFactory *self, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IClassFactory)) return E_NOINTERFACE;
    *out = self;
    return S_OK;
}

/* One static factory: nothing to count. */
static ULONG WINAPI factory_AddRef(IClassFactory *self)
{
    (void)self;
    return 2;
}

static ULONG WINAPI factory_Release(IClassFactory *self)
{
    (void)self;
    return 1;
}

static HRESULT WINAPI factory_CreateInstance(IClassFactory *self, IUnknown *outer, REFIID iid, void **out)
{
    machine *object;
    HRESULT hr;

    (void)self;
    if (out) *out = NULL;
    if (outer) return CLASS_E_NOAGGREGATION;
    if (!(object = HeapAlloc(GetProcessHeap(), 0, sizeof(*object)))) return E_OUTOFMEMORY;
    object->methods = &machine_methods;
    object->references = 1;
    InterlockedIncrement(&objects);
    hr = machine_QueryInterface(object, iid, out);
    machine_Release(object);
    return hr;
}

static HRESULT WINAPI factory_LockServer(IClassFactory *self, BOOL lock)
{
    (void)self;
    if (lock) InterlockedIncrement(&objects);
    else InterlockedDecrement(&objects);
    return S_OK;
}

static IClassFactoryVtbl factory_methods =
{
    factory_QueryInterface, factory_AddRef, factory_Release, factory_CreateInstance, factory_LockServer
};
static IClassFactory factory = {&factory_methods};

HRESULT WINAPI DllGetClassObject(REFCLSID clsid, REFIID iid, void **out)
{
    if (!IsEqualGUID(clsid, &class_local_machine)) return CLASS_E_CLASSNOTAVAILABLE;
    return factory_QueryInterface(&factory, iid, out);
}

HRESULT WINAPI DllCanUnloadNow(void)
{
    return objects ? S_FALSE : S_OK;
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
