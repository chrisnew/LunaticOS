/* LunaticOS's fmifs.dll: what XP's Format dialog formats a disk through.
 *
 * XP's shell32 loads fmifs.dll by name when Format... is chosen in a drive's
 * menu. Wine has none, and XP's own writes to the raw volume, which Wine does not
 * have either. This one (w4w extras puts it in the system directory) formats
 * floppy disks, A: and B:, with UDisks2, through the Linux helper floppy-format
 * in C:\xp\bin (session/floppy-format.c). Every other drive is refused: C: is the
 * Wine prefix, H: the user's home folder and Z: all of Linux.
 *
 * The functions, but for one, and their packets are those of Microsoft's fmifs.h, published
 * with File Manager under the MIT license
 * (https://github.com/microsoft/winfile, src/fmifs.h). */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <winioctl.h>
#include <stdio.h>
#include "linuxhelper.h"

/* A whole disk takes a minute or two; one with bad sectors longer. */
#define FORMAT_MS (15 * 60 * 1000)
#define QUERY_MS 10000
/* How long mountmgr gets to see the new file system. */
#define SETTLE_MS 5000

enum packet
{
    PercentCompleted, FormatReport, InsertDisk, IncompatibleFileSystem, FormattingDestination, IncompatibleMedia,
    AccessDenied, MediaWriteProtected, CantLock, CantQuickFormat, IoError, Finished, BadLabel,
};

/* FmMediaF3_720_512, FmMediaF3_1Pt44_512, FmMediaF3_2Pt88_512, FmMediaRemovable and FmMediaFixed */
enum media { Fm720 = 6, Fm1440 = 8, Fm2880 = 9, FmRemovable = 11, FmFixed = 12 };

typedef BOOLEAN (WINAPI *format_callback)(enum packet, ULONG, void *);

/* Wine's own request to mountmgr.sys (include/ddk/mountmgr.h): what a drive letter stands for. */
#define IOCTL_MOUNTMGR_QUERY_UNIX_DRIVE CTL_CODE('m', 33, METHOD_BUFFERED, FILE_READ_ACCESS)
struct unix_drive
{
    ULONG size, type, fs_type;
    DWORD serial;
    ULONGLONG unix_dev;
    WCHAR letter;
    USHORT mount_point_offset, device_offset, label_offset;
};

/* A request with the Unix device of the floppy drive NAME ("A:\") in it, or a Windows error. */
static DWORD start_request(struct request *request, const char *op, const WCHAR *name)
{
    union
    {
        struct unix_drive drive;
        char bytes[1024];
    } out;
    struct unix_drive in = {.size = sizeof(in)};
    WCHAR device[256];
    HANDLE manager;
    DWORD read;
    BOOL found;

    if (!name || !name[0] || name[1] != ':' || (name[2] && wcscmp(name + 2, L"\\"))) return ERROR_ACCESS_DENIED;
    in.letter = towupper(name[0]);
    if (in.letter != 'A' && in.letter != 'B') return ERROR_ACCESS_DENIED;
    manager = CreateFileW(L"\\\\.\\MountPointManager", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL,
                          OPEN_EXISTING, 0, NULL);
    if (manager == INVALID_HANDLE_VALUE) return ERROR_NOT_READY;
    memset(&out, 0, sizeof(out));
    found = DeviceIoControl(manager, IOCTL_MOUNTMGR_QUERY_UNIX_DRIVE, &in, sizeof(in), &out, sizeof(out) - 1, &read, NULL);
    CloseHandle(manager);
    if (!found || !out.drive.device_offset || out.drive.device_offset >= sizeof(out)) return ERROR_NOT_READY;
    if (!MultiByteToWideChar(CP_UNIXCP, 0, out.bytes + out.drive.device_offset, -1, device, ARRAYSIZE(device)))
        return ERROR_NOT_READY;
    memset(request, 0, sizeof(*request));
    request->length = sprintf(request->text, "op=%s\n", op);
    add_line(request, "device", device);
    return 0;
}

static DWORD run(struct request *request, char *reply, size_t size, DWORD ms)
{
    return run_helper_at(L"C:\\xp\\bin\\floppy-format", request, reply, size, ms);
}

/* The formats of the disk in the drive: the one it has. An empty drive offers
 * the usual one; formatting then fails. The drives that FormatEx refuses are
 * hard disks here, or the dialog would be empty and Start do nothing. */
BOOLEAN WINAPI QuerySupportedMedia(WCHAR *drive, enum media *types, ULONG size, ULONG *count)
{
    enum media type = Fm1440;
    struct request request;
    char reply[64] = "";
    DWORD error = start_request(&request, "query", drive);

    if (count) *count = 0;
    if (!error) error = run(&request, reply, sizeof(reply), QUERY_MS);
    if (error == ERROR_ACCESS_DENIED && drive)
        type = GetDriveTypeW(drive) == DRIVE_REMOVABLE ? FmRemovable : FmFixed;
    if (!error && atoi(reply) == 1440) type = Fm720;
    if (!error && atoi(reply) == 5760) type = Fm2880;
    if (types && size) types[0] = type;
    if (count) *count = 1;
    return TRUE;
}

/* What is special about the drive, in SIZE bytes: flags first, which tell of
 * Memory Sticks, and since Vista its size in sectors. Nothing is, for a floppy
 * drive. shell32 offers no Format without this function. (Not in Microsoft's
 * header; ReactOS's sdk/include/reactos/libs/fmifs/fmifs.h describes it.) */
BOOLEAN WINAPI QueryDeviceInformation(const WCHAR *drive, void *information, ULONG size)
{
    (void)drive;
    if (!information || size < sizeof(ULONG)) return FALSE;
    memset(information, 0, min(size, 16));
    return TRUE;
}

struct job
{
    struct request request;
    char reply[64];
    DWORD error;
};

static DWORD WINAPI format_thread(void *data)
{
    struct job *job = data;

    job->error = run(&job->request, job->reply, sizeof(job->reply), FORMAT_MS);
    return 0;
}

/* The percentage in the file PATH, or LAST. */
static ULONG read_progress(const WCHAR *path, ULONG last)
{
    HANDLE file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL,
                              OPEN_EXISTING, 0, NULL);
    char text[16];
    DWORD done = 0;

    if (file == INVALID_HANDLE_VALUE) return last;
    if (!ReadFile(file, text, sizeof(text) - 1, &done, NULL)) done = 0;
    CloseHandle(file);
    text[done] = 0;
    return done ? min(strtoul(text, NULL, 10), 99) : last;
}

static BOOL format(const WCHAR *drive, const WCHAR *filesystem, const WCHAR *label, BOOL quick, format_callback callback)
{
    WCHAR progress[128], windows[128], stop[136], root[] = L"A:\\", *c;
    enum packet problem = IoError;
    ULONG percent = 0, shown = 0, report[2] = {0};
    BOOL stopped = FALSE;
    unsigned long uid;
    struct job *job;
    HANDLE thread;
    DWORD error, waited, serial;

    if (!(job = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*job)))) return FALSE;
    error = start_request(&job->request, "format", drive);
    if (!error && filesystem && *filesystem && _wcsicmp(filesystem, L"FAT")) error = ERROR_UNRECOGNIZED_VOLUME;
    if (!error && !user_id(&uid)) error = ERROR_GEN_FAILURE;
    if (!error)
    {
        _snwprintf(progress, ARRAYSIZE(progress), L"/run/user/%lu/lunatic-format-%lu-%lu", uid, GetCurrentThreadId(),
                   GetTickCount());
        _snwprintf(windows, ARRAYSIZE(windows), L"Z:%ls", progress);
        for (c = windows; *c; c++)
            if (*c == '/') *c = '\\';
        _snwprintf(stop, ARRAYSIZE(stop), L"%ls.stop", windows);
        add_line(&job->request, "label", label ? label : L"");
        add_line(&job->request, "full", quick ? L"0" : L"1");
        add_line(&job->request, "progress", progress);
        callback(PercentCompleted, sizeof(shown), &shown);
        if ((thread = CreateThread(NULL, 0, format_thread, job, 0, NULL)))
        {
            while (WaitForSingleObject(thread, 200) == WAIT_TIMEOUT)
            {
                percent = read_progress(windows, shown);
                if (percent > shown) shown = percent;
                /* also without news: the dialog's Cancel is told by what this returns */
                if (!callback(PercentCompleted, sizeof(shown), &shown) && !stopped)
                {
                    HANDLE file = CreateFileW(stop, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
                    if (file != INVALID_HANDLE_VALUE) CloseHandle(file);
                    stopped = TRUE;
                }
            }
            CloseHandle(thread);
            error = job->error;
        }
        else error = ERROR_GEN_FAILURE;
        DeleteFileW(windows);
        DeleteFileW(stop);
    }
    if (!error)
    {
        /* A: has the new disk once mountmgr has heard of it. */
        root[0] = drive[0];
        for (waited = 0; waited < SETTLE_MS; waited += 100, Sleep(100))
            if (GetVolumeInformationW(root, NULL, 0, &serial, NULL, NULL, NULL, 0)) break;
        shown = 100;
        callback(PercentCompleted, sizeof(shown), &shown);
        if (sscanf(job->reply, "%lu %lu", &report[0], &report[1]) == 2) callback(FormatReport, sizeof(report), report);
    }
    HeapFree(GetProcessHeap(), 0, job);

    switch (error)
    {
    case 0: return TRUE;
    case ERROR_CANCELLED: return FALSE;
    case ERROR_NOT_READY: return FALSE; /* no disk: "Windows was unable to complete the format." */
    case ERROR_ACCESS_DENIED: problem = AccessDenied; break;
    case ERROR_UNRECOGNIZED_VOLUME: problem = IncompatibleFileSystem; break;
    case ERROR_WRITE_PROTECT: problem = MediaWriteProtected; break;
    case ERROR_DRIVE_LOCKED: problem = CantLock; break;
    case ERROR_LABEL_TOO_LONG: problem = BadLabel; break;
    }
    if (problem == IoError)
    {
        ULONG where[3] = {0};
        callback(problem, sizeof(where), where);
    }
    else callback(problem, 0, NULL);
    return FALSE;
}

/* FILESYSTEM is what the dialog offers, FAT for a floppy disk; MEDIA is the disk's own size anyway. */
void WINAPI FormatEx(WCHAR *drive, enum media media, WCHAR *filesystem, WCHAR *label, BOOLEAN quick,
                     ULONG cluster_size, format_callback callback)
{
    BOOLEAN success;

    (void)media, (void)cluster_size;
    success = format(drive, filesystem, label, quick, callback);
    callback(Finished, sizeof(success), &success);
}

/* Nothing is checked: the file system is Linux's. */
void WINAPI ChkdskEx(WCHAR *drive, WCHAR *filesystem, BOOLEAN fix, void *param, format_callback callback)
{
    BOOLEAN success = FALSE;

    (void)drive, (void)filesystem, (void)fix, (void)param;
    callback(AccessDenied, 0, NULL);
    callback(Finished, sizeof(success), &success);
}

BOOLEAN WINAPI EnableVolumeCompression(WCHAR *drive, USHORT format)
{
    (void)drive, (void)format;
    return FALSE;
}

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, void *reserved)
{
    (void)reserved;
    if (reason == DLL_PROCESS_ATTACH) DisableThreadLibraryCalls(instance);
    return TRUE;
}
