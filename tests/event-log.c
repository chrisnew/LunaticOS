/* XP's event log functions (Wine patch L0035) on LunaticOS's provider
 * (xp-explorer/helpers/lunaticevents.c), as XP's Event Viewer calls them: a log
 * read backwards and forwards, record by record and in big pieces, a seek, a
 * buffer that is too small, and the text behind an event.
 *
 *   event-log-test.exe [LOG]      (default Application)
 *
 * Prints PASS or FAIL for each check and the newest three events; the exit code
 * is the number of failures. In the session's prefix, with entries in the
 * journal (the bench has made-up ones). */
#include <windows.h>
#include <stdio.h>

static int failures;

static void check(BOOL ok, const char *what)
{
    printf("%s %s (error %lu)\n", ok ? "PASS" : "FAIL", what, GetLastError());
    failures += !ok;
}

/* Reads the whole log with FLAGS and a buffer of SIZE; the number of records, or
 * -1 if one of them is not right. */
static int read_all(HANDLE log, DWORD flags, DWORD start, DWORD size, DWORD first)
{
    BYTE *buffer = malloc(0x80000);
    DWORD read, needed, number = first;
    int count = 0;

    while (ReadEventLogW(log, flags | (count || !start ? EVENTLOG_SEQUENTIAL_READ : EVENTLOG_SEEK_READ), start, buffer,
                         size, &read, &needed) || (GetLastError() == ERROR_INSUFFICIENT_BUFFER && (size = needed)))
        for (DWORD at = 0; at < read;)
        {
            EVENTLOGRECORD *record = (EVENTLOGRECORD *)(buffer + at);

            if (record->Length < sizeof(*record) || record->Reserved != 0x654c664c || record->RecordNumber != number ||
                *(DWORD *)(buffer + at + record->Length - 4) != record->Length || record->NumStrings != 1) return -1;
            number += flags & EVENTLOG_BACKWARDS_READ ? -1 : 1;
            at += record->Length;
            count++;
        }
    free(buffer);
    return GetLastError() == ERROR_HANDLE_EOF ? count : -1;
}

int main(int argc, char **argv)
{
    const char *name = argc > 1 ? argv[1] : "Application";
    WCHAR wide[64];
    DWORD count = 0, oldest = 0, read, needed, start = GetTickCount();
    BYTE buffer[0x10000];
    HANDLE log;

    MultiByteToWideChar(CP_ACP, 0, name, -1, wide, ARRAYSIZE(wide));
    log = OpenEventLogW(NULL, wide);
    check(log != NULL, "open");
    printf("     opened in %lu ms\n", GetTickCount() - start);
    if (!log) return failures;
    check(GetNumberOfEventLogRecords(log, &count) && count, "number of records");
    check(GetOldestEventLogRecord(log, &oldest) && oldest == 1, "oldest record");
    printf("     %lu records\n", count);
    check(read_all(log, EVENTLOG_BACKWARDS_READ, 0, 0x10000, count) == (int)count, "backwards");
    check(read_all(log, EVENTLOG_FORWARDS_READ, 1, 0x10000, 1) == (int)count, "forwards from the oldest");
    check(read_all(log, EVENTLOG_FORWARDS_READ, count, 64, count) == 1, "the newest one, with a small buffer first");
    SetLastError(0);
    check(!ReadEventLogW(log, EVENTLOG_SEEK_READ | EVENTLOG_FORWARDS_READ, count + 1, buffer, sizeof(buffer), &read,
                         &needed) && GetLastError() == ERROR_INVALID_PARAMETER, "a record that is not there");
    SetLastError(0);
    check(!ClearEventLogW(log, NULL) && GetLastError() == ERROR_NOT_SUPPORTED, "cannot be cleared");
    for (DWORD i = 0; i < 3 && i < count; i++)
    {
        EVENTLOGRECORD *record = (EVENTLOGRECORD *)buffer;
        FILETIME time;
        SYSTEMTIME shown;
        ULONGLONG ticks;

        if (!ReadEventLogW(log, EVENTLOG_SEEK_READ | EVENTLOG_BACKWARDS_READ, count - i, buffer, sizeof(buffer), &read,
                           &needed)) break;
        ticks = record->TimeGenerated * 10000000ull + 116444736000000000ull;
        time.dwLowDateTime = (DWORD)ticks;
        time.dwHighDateTime = ticks >> 32;
        FileTimeToSystemTime(&time, &shown);
        printf("     %lu type %u %02u:%02u:%02u UTC %ls on %ls: %.100ls\n", record->RecordNumber, record->EventType,
               shown.wHour, shown.wMinute, shown.wSecond, (WCHAR *)(record + 1),
               (WCHAR *)(record + 1) + wcslen((WCHAR *)(record + 1)) + 1, (WCHAR *)(buffer + record->StringOffset));
    }
    check(CloseEventLog(log), "close");
    return failures;
}
