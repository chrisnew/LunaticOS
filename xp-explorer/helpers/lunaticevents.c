/* LunaticOS's event log provider: XP's Event Viewer over systemd's journal.
 *
 * XP's Event Viewer (els.dll) reads the logs with advapi32's OpenEventLog and
 * ReadEventLog, which are stubs in Wine: Wine's advapi32 passes them to this
 * DLL (patch L0035), named by the value EventLogProvider of
 * HKLM\Software\win4wine (w4w extras).
 *
 *   System       what the system wrote; Security: logons, sudo and the like
 *   Application  what the user's own programs wrote, and any other log or
 *                source, as on Windows
 *
 * The entries come from linux-events beside this DLL (session/linux-events.c),
 * the newest 2000, when a log is opened: an open log does not change, as the
 * Event Viewer reads it in one go and asks for a new one to refresh. It opens a
 * log several times in a row, so the entries are kept for a moment. System and
 * Security open only for members of the group systemd-journal or adm; others get
 * ERROR_ACCESS_DENIED.
 *
 * Every event is number 1 of the source that wrote it, and has one string, the
 * text. The DLL's own message table (lunaticevents.mc) shows it: the Event
 * Viewer looks for a source's message file in the registry, so each source gets
 * its key there when a log is read. Those keys are volatile: they are gone with
 * the session, and never written to the prefix.
 *
 * Public Win32 APIs, and Wine's path functions. */
#ifndef UNICODE
#define UNICODE
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
/* linux-events answers with 1000000 bytes at most, and a line. */
#define ANSWER_BYTES 1048576
#include "linuxhelper.h"

#define EVENT_JOURNAL 1       /* lunaticevents.mc */
#define RECORD_SIGNATURE 0x654c664c /* "LfLe" */
/* How long a log's entries serve the next one who opens it. */
#define KEPT_MS 3000

/* A log's entries, as records one behind the other. */
struct entries
{
    LONG refs;
    DWORD when;               /* GetTickCount() when they were read */
    BYTE *records;
    DWORD *offsets;           /* of each record, and the end */
    DWORD count;
};

/* An open log. */
struct log
{
    struct entries *entries;
    LONG next;                /* the record to read forwards; the one before it backwards */
    BOOL begun;
};

#define EVENTLOG_KEY L"System\\CurrentControlSet\\Services\\Eventlog\\"

static const WCHAR *const LOGS[] = {L"application", L"system", L"security"};
static struct entries *kept[ARRAYSIZE(LOGS)];
static CRITICAL_SECTION lock;
static HMODULE module;

static void *allocate(SIZE_T size)
{
    return HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, size);
}

static void release(struct entries *entries)
{
    if (!entries || InterlockedDecrement(&entries->refs)) return;
    HeapFree(GetProcessHeap(), 0, entries->records);
    HeapFree(GetProcessHeap(), 0, entries->offsets);
    HeapFree(GetProcessHeap(), 0, entries);
}

/* The end of the field at TEXT, which becomes a string; the next field is in NEXT. */
static char *take_field(char **next)
{
    char *text = *next, *end = strpbrk(text, "\t\n");

    if (!end || *end == '\n') return NULL;
    *end = 0;
    *next = end + 1;
    return text;
}

/* Undoes \n, \t and \\ in TEXT, in place; a new line becomes Windows' in the copy. */
static void unescape(char *text)
{
    char *out = text;

    for (; *text; text++)
    {
        if (*text != '\\' || !text[1]) *out++ = *text;
        else if (*++text == 'n')
        {
            /* Two characters for two, so it fits. */
            *out++ = '\r';
            *out++ = '\n';
        }
        else *out++ = *text == 't' ? '\t' : *text;
    }
    *out = 0;
}

/* Copies the UTF-8 TEXT to TO as UTF-16; returns its size in bytes, with the end.
 * Without TO, only the size. */
static DWORD put_text(BYTE *to, const char *text)
{
    int length = MultiByteToWideChar(CP_UTF8, 0, text, -1, NULL, 0);

    if (to) MultiByteToWideChar(CP_UTF8, 0, text, -1, (WCHAR *)to, length);
    return length * sizeof(WCHAR);
}

#define ALIGNED(n) (((n) + 3) & ~3u)

/* An event's record at TO; returns its size. Without TO, only the size. */
static DWORD put_record(BYTE *to, DWORD number, DWORD time, WORD type, const char *source, const WCHAR *computer,
                        const SID *user, const char *text)
{
    DWORD sid_size = user ? GetLengthSid((SID *)user) : 0;
    DWORD computer_at = sizeof(EVENTLOGRECORD) + put_text(NULL, source);
    DWORD sid_at = ALIGNED(computer_at + (wcslen(computer) + 1) * sizeof(WCHAR));
    DWORD text_at = sid_at + ALIGNED(sid_size);
    DWORD end = text_at + put_text(NULL, text), size = ALIGNED(end) + sizeof(DWORD);
    EVENTLOGRECORD *record = (EVENTLOGRECORD *)to;

    if (!to) return size;
    record->Length = size;
    record->Reserved = RECORD_SIGNATURE;
    record->RecordNumber = number;
    record->TimeGenerated = record->TimeWritten = time;
    record->EventID = EVENT_JOURNAL;
    record->EventType = type;
    record->NumStrings = 1;
    record->StringOffset = text_at;
    record->UserSidLength = sid_size;
    record->UserSidOffset = sid_at;
    record->DataOffset = end;
    put_text(to + sizeof(*record), source);
    wcscpy((WCHAR *)(to + computer_at), computer);
    if (user) CopySid(sid_size, to + sid_at, (SID *)user);
    put_text(to + text_at, text);
    *(DWORD *)(to + size - sizeof(DWORD)) = size;
    return size;
}

static WORD event_type(char letter)
{
    switch (letter)
    {
    case 'E': return EVENTLOG_ERROR_TYPE;
    case 'W': return EVENTLOG_WARNING_TYPE;
    case 'S': return EVENTLOG_AUDIT_SUCCESS;
    case 'F': return EVENTLOG_AUDIT_FAILURE;
    default: return EVENTLOG_INFORMATION_TYPE;
    }
}

/* Whom this process runs as, in BUFFER; NULL if that is not to be had. */
static const SID *current_user(BYTE *buffer, DWORD size)
{
    HANDLE token;
    BOOL ok;

    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token)) return NULL;
    ok = GetTokenInformation(token, TokenUser, buffer, size, &size);
    CloseHandle(token);
    return ok ? ((TOKEN_USER *)buffer)->User.Sid : NULL;
}

/* Makes records of the helper's lines in TEXT, which it changes. */
static struct entries *parse(char *text)
{
    WCHAR computer[MAX_COMPUTERNAME_LENGTH + 1] = L"";
    BYTE user[sizeof(TOKEN_USER) + SECURITY_MAX_SID_SIZE];
    const SID *self = current_user(user, sizeof(user));
    DWORD size = ARRAYSIZE(computer), lines = 1, used = 0, room;
    struct entries *entries = allocate(sizeof(*entries));
    char *next;

    GetComputerNameW(computer, &size);
    for (next = text; *next; next++) lines += *next == '\n';
    /* A line's bytes become at most as many characters. */
    room = (next - text) * sizeof(WCHAR) + lines * (sizeof(EVENTLOGRECORD) + sizeof(computer) + sizeof(user) + 16);
    if (entries)
    {
        entries->refs = 1;
        entries->records = allocate(room);
        entries->offsets = allocate((lines + 1) * sizeof(DWORD));
    }
    if (!entries || !entries->records || !entries->offsets)
    {
        release(entries);
        return NULL;
    }
    for (next = text; *next;)
    {
        char *time = take_field(&next), *type = time ? take_field(&next) : NULL;
        char *own = type ? take_field(&next) : NULL, *source = own ? take_field(&next) : NULL, *message = next;

        next += strcspn(next, "\n");
        if (*next) *next++ = 0;
        if (!source) continue;
        unescape(source);
        unescape(message);
        entries->offsets[entries->count] = used;
        used += put_record(entries->records + used, entries->count + 1, strtoul(time, NULL, 10), event_type(*type),
                           source, computer, *own == '1' ? self : NULL, message);
        entries->offsets[++entries->count] = used;
    }
    return entries;
}

/* The log with KEY gets the list of its sources, which the filter of the Event
 * Viewer offers. Without the value the column Source stays empty. */
static void list_sources(HKEY key, const WCHAR *const *names, DWORD count)
{
    DWORD size = sizeof(WCHAR), type, old_size, i;
    WCHAR *list, *old, *out;

    for (i = 0; i < count; i++) size += (wcslen(names[i]) + 1) * sizeof(WCHAR);
    if (count && (list = allocate(size)))
    {
        for (i = 0, out = list; i < count; i++) out += wcslen(wcscpy(out, names[i])) + 1;
        old_size = size;
        /* It is kept in the prefix: written only when it changes. */
        if ((old = allocate(size)) && (RegQueryValueExW(key, L"Sources", NULL, &type, (BYTE *)old, &old_size) ||
                                       old_size != size || memcmp(old, list, size)))
            RegSetValueExW(key, L"Sources", 0, REG_MULTI_SZ, (const BYTE *)list, size);
        HeapFree(GetProcessHeap(), 0, old);
        HeapFree(GetProcessHeap(), 0, list);
    }
}

static int __cdecl by_name(const void *a, const void *b)
{
    return lstrcmpiW(*(const WCHAR *const *)a, *(const WCHAR *const *)b);
}

/* The source NAME of the log with KEY gets our text. */
static void register_source(HKEY key, const WCHAR *name, const WCHAR *file)
{
    DWORD types = EVENTLOG_ERROR_TYPE | EVENTLOG_WARNING_TYPE | EVENTLOG_INFORMATION_TYPE | EVENTLOG_AUDIT_SUCCESS |
                  EVENTLOG_AUDIT_FAILURE, made;
    HKEY source;

    /* A key that is there may be a Windows program's own. */
    if (wcschr(name, '\\') || RegCreateKeyExW(key, name, 0, NULL, REG_OPTION_VOLATILE, KEY_SET_VALUE, NULL, &source,
                                              &made)) return;
    if (made == REG_CREATED_NEW_KEY)
    {
        RegSetValueExW(source, L"EventMessageFile", 0, REG_SZ, (const BYTE *)file, (wcslen(file) + 1) * sizeof(WCHAR));
        RegSetValueExW(source, L"TypesSupported", 0, REG_DWORD, (const BYTE *)&types, sizeof(types));
    }
    RegCloseKey(source);
}

static void register_sources(int index, const struct entries *entries)
{
    const WCHAR **seen = allocate((entries->count + 1) * sizeof(*seen));
    WCHAR path[128], file[MAX_PATH];
    DWORD count = 0, i, j;
    HKEY key;

    if (!seen) return;
    _snwprintf(path, ARRAYSIZE(path), L"%s%s", EVENTLOG_KEY, LOGS[index]);
    GetModuleFileNameW(module, file, ARRAYSIZE(file));
    if (!RegOpenKeyExW(HKEY_LOCAL_MACHINE, path, 0, KEY_CREATE_SUB_KEY | KEY_QUERY_VALUE | KEY_SET_VALUE, &key))
    {
        for (i = 0; i < entries->count; i++)
        {
            const WCHAR *name = (WCHAR *)(entries->records + entries->offsets[i] + sizeof(EVENTLOGRECORD));

            for (j = 0; j < count && wcscmp(seen[j], name); j++) {}
            if (j < count) continue;
            seen[count++] = name;
            register_source(key, name, file);
        }
        qsort(seen, count, sizeof(*seen), by_name);
        list_sources(key, seen, count);
        RegCloseKey(key);
    }
    HeapFree(GetProcessHeap(), 0, seen);
}

/* The entries of LOGS[INDEX], with a reference for the caller. */
static DWORD get_entries(int index, struct entries **ret)
{
    struct request request = {0};
    struct entries *entries;
    char *text;
    DWORD error;

    EnterCriticalSection(&lock);
    if ((entries = kept[index]) && GetTickCount() - entries->when < KEPT_MS)
    {
        InterlockedIncrement(&entries->refs);
        LeaveCriticalSection(&lock);
        *ret = entries;
        return 0;
    }
    add_line(&request, "op", L"log");
    add_line(&request, "log", LOGS[index]);
    if (!(text = HeapAlloc(GetProcessHeap(), 0, ANSWER_BYTES))) error = ERROR_NOT_ENOUGH_MEMORY;
    else if (!(error = run_helper(module, L"linux-events", &request, text, ANSWER_BYTES)))
    {
        if (!(entries = parse(text))) error = ERROR_NOT_ENOUGH_MEMORY;
        else
        {
            register_sources(index, entries);
            entries->when = GetTickCount();
            release(kept[index]);
            kept[index] = entries;
            InterlockedIncrement(&entries->refs);
            *ret = entries;
        }
    }
    HeapFree(GetProcessHeap(), 0, text);
    LeaveCriticalSection(&lock);
    return error;
}

DWORD WINAPI EventLogProviderOpen(const WCHAR *name, HANDLE *ret)
{
    struct log *log;
    DWORD error;
    int index = 0;

    for (int i = 1; i < (int)ARRAYSIZE(LOGS); i++)
        if (!lstrcmpiW(name, LOGS[i])) index = i;
    if (!(log = allocate(sizeof(*log)))) return ERROR_NOT_ENOUGH_MEMORY;
    if ((error = get_entries(index, &log->entries)))
    {
        HeapFree(GetProcessHeap(), 0, log);
        return error;
    }
    *ret = log;
    return 0;
}

DWORD WINAPI EventLogProviderClose(HANDLE handle)
{
    struct log *log = handle;

    release(log->entries);
    HeapFree(GetProcessHeap(), 0, log);
    return 0;
}

/* The number of the oldest record, 0 without any, and how many there are. */
DWORD WINAPI EventLogProviderRecords(HANDLE handle, DWORD *oldest, DWORD *count)
{
    struct log *log = handle;

    *count = log->entries->count;
    *oldest = *count ? 1 : 0;
    return 0;
}

DWORD WINAPI EventLogProviderRead(HANDLE handle, DWORD flags, DWORD record, void *buffer, DWORD size, DWORD *read,
                                  DWORD *needed)
{
    struct log *log = handle;
    const struct entries *entries = log->entries;
    BOOL back = flags & EVENTLOG_BACKWARDS_READ, seek = flags & EVENTLOG_SEEK_READ;
    BYTE *out = buffer;

    if (!read || !needed || !buffer || !back == !(flags & EVENTLOG_FORWARDS_READ) ||
        !seek == !(flags & EVENTLOG_SEQUENTIAL_READ)) return ERROR_INVALID_PARAMETER;
    *read = *needed = 0;
    if (seek)
    {
        if (!record || record > entries->count) return ERROR_INVALID_PARAMETER;
        log->next = back ? record : record - 1;
    }
    else if (!log->begun) log->next = back ? entries->count : 0;
    log->begun = TRUE;
    for (;;)
    {
        DWORD index = back ? log->next - 1 : log->next, length;

        if (back ? !log->next : (DWORD)log->next >= entries->count) return *read ? 0 : ERROR_HANDLE_EOF;
        length = entries->offsets[index + 1] - entries->offsets[index];
        if (length > size - *read)
        {
            if (*read) return 0;
            *needed = length;
            return ERROR_INSUFFICIENT_BUFFER;
        }
        memcpy(out + *read, entries->records + entries->offsets[index], length);
        *read += length;
        log->next += back ? -1 : 1;
    }
}

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, void *reserved __attribute__((unused)))
{
    if (reason == DLL_PROCESS_ATTACH)
    {
        module = instance;
        InitializeCriticalSection(&lock);
        DisableThreadLibraryCalls(instance);
    }
    return TRUE;
}
