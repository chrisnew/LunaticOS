/* imapi.exe: LunaticOS's IMAPI 1 server, through which XP's shell writes CDs and DVDs.
 *
 * On XP this is a service, "IMAPI CD-Burning COM Service", and Wine has none. XP's CD Writing Wizard
 * (shell32) makes the class MSDiscMasterObj and calls the interfaces of imapi.idl; its reference is
 * https://learn.microsoft.com/windows/win32/api/imapi/. COM starts this program for that (it has to
 * be one of its own: shell32 asks for a local server), and it ends IDLE_MS after its last object is
 * released, or at once when its callers are gone.
 *
 * It never touches a drive. C:\xp\bin\disc-burn (session/disc-burn.c) does, with xorriso, and checks
 * by itself that a drive is one for discs. What is to be written is first copied out of the shell's
 * IStorage to a folder of its own in ~/.cache/win4wine, as XP does with its stash file.
 *
 * The objects live in the multithreaded apartment: calls come in on any thread, and a long one
 * (AddData, RecordDisc, Erase) does not keep the others waiting. The caller's callbacks are called
 * from the thread of the long call, without the lock.
 *
 * WINEDEBUG=+debugstr shows each call. The proxies are imapips.dll's (imapips.c). */
#define COBJMACROS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <ole2.h>
#include <stdarg.h>
#include "imapi.h"
#include "linuxhelper.h"

/* MSDiscMasterObj */
static const CLSID class_master = {0x520cca63, 0x51a5, 0x11d3, {0x91, 0x44, 0x00, 0x10, 0x4b, 0xa1, 0x1c, 0x5e}};
/* The set that the properties are in; the callers go by the names in it. */
static const FMTID property_set = {0x2f0e0c5a, 0x6d8b, 0x4c1e, {0x9b, 0x57, 0x31, 0x7a, 0xe4, 0x0d, 0x66, 0x12}};

/* imapierror.h; the errors are in imapi.idl */
#define IMAPI_S_BUFFER_TO_SMALL 0x00040201

enum { MEDIA_CD_ROM_XA = 2 };                                       /* MEDIA_TYPES */
enum { MEDIA_BLANK = 1, MEDIA_RW = 2, MEDIA_WRITABLE = 4 };         /* MEDIA_FLAGS */
enum { RECORDER_CDR = 1, RECORDER_CDRW = 2 };
enum { RECORDER_DOING_NOTHING, RECORDER_OPENED, RECORDER_BURNING };

#define BLOCK_BYTES 2048
/* How long the program stays without an object. */
#define IDLE_MS 10000
/* A look at a disc: disc-burn's own limits are 120 s and 10 s. */
#define LOOK_MS 140000
/* How long what a look found is good for: the callers ask for it piece by piece. */
#define LOOK_GOOD_MS 5000
/* Writing a whole DVD at 1x takes an hour, and it may be a slow computer. */
#define WORK_MS (4 * 60 * 60 * 1000)
/* disc-burn tells of each block written. Without a word for so long it is dead. */
#define SILENCE_MS (30 * 60 * 1000)
/* What is left in the cache by a server that was killed goes after this time, which is longer than
 * any writing: disc-burn goes on without the server, and reads its files until the end. */
#define LEFT_OVER_HOURS 12
/* Room to be left on the hard disk. */
#define SPARE_BYTES (16 * 1024 * 1024)
#define PATH_CHARS 32768
#define DEPTH_MAX 100
/* A CD's fastest, for a drive that cannot say: it is not written faster than it can. */
#define FASTEST 52
/* What the wizard is told to expect, in seconds; only its "Estimated time left" goes by them. */
#define PREPARE_SECONDS 15
#define CLOSE_SECONDS 60

static CRITICAL_SECTION lock;
static HANDLE changed;                  /* the last object may have gone */
static LONG objects;                    /* that callers hold, and calls that must be finished */

static void trace(const char *format, ...)
{
    char text[512];
    va_list arguments;

    va_start(arguments, format);
    _vsnprintf(text, sizeof(text), format, arguments);
    va_end(arguments);
    text[sizeof(text) - 1] = 0;
    OutputDebugStringA(text);
}

static void hold(void)
{
    InterlockedIncrement(&objects);
}

static void let_go(void)
{
    if (!InterlockedDecrement(&objects)) SetEvent(changed);
}

static void *allocate(size_t size)
{
    return HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, size);
}

static void discard(void *memory)
{
    HeapFree(GetProcessHeap(), 0, memory);
}

/* ---- the callers ---------------------------------------------------------- */

/* Wine's COM does not notice that a program with our objects ended without releasing them: when the
 * shell is restarted, this program would stay for good. So it watches its callers itself. */
#define CALLERS 32
static struct { DWORD id; HANDLE process; } callers[CALLERS];
static BOOL unknown_caller;

/* The program whose call is being served. */
static void note_caller(void)
{
    ULONG id = 0;
    HANDLE process;
    int i, place = -1;

    if (I_RpcBindingInqLocalClientPID(NULL, &id) || !id || id == GetCurrentProcessId()) id = 0;
    process = id ? OpenProcess(SYNCHRONIZE, FALSE, id) : NULL;
    EnterCriticalSection(&lock);
    for (i = 0; i < CALLERS; i++)
    {
        BOOL alive = callers[i].process && WaitForSingleObject(callers[i].process, 0) == WAIT_TIMEOUT;

        if (alive && callers[i].id == id) break;
        if (!alive && place < 0) place = i;
    }
    if (i < CALLERS || !process || place < 0)
    {
        if (i == CALLERS) unknown_caller = TRUE;
        if (process) CloseHandle(process);
    }
    else
    {
        if (callers[place].process) CloseHandle(callers[place].process);
        callers[place].id = id;
        callers[place].process = process;
    }
    LeaveCriticalSection(&lock);
}

static BOOL callers_gone(void)
{
    BOOL gone = !unknown_caller, any = FALSE;
    int i;

    EnterCriticalSection(&lock);
    for (i = 0; gone && i < CALLERS; i++)
        if (callers[i].process)
        {
            any = TRUE;
            gone = WaitForSingleObject(callers[i].process, 0) == WAIT_OBJECT_0;
        }
    LeaveCriticalSection(&lock);
    return gone && any;
}

/* ---- property sets -------------------------------------------------------- */

/* A property set of its own for each call, as the callers change what they get and send it back. */
static HRESULT new_properties(IPropertyStorage **out)
{
    IStream *stream;
    HRESULT hr;

    *out = NULL;
    if (FAILED(hr = CreateStreamOnHGlobal(NULL, TRUE, &stream))) return hr;
    hr = StgCreatePropStg((IUnknown *)stream, &property_set, NULL, PROPSETFLAG_DEFAULT, 0, out);
    IStream_Release(stream);
    return hr;
}

static HRESULT put_property(IPropertyStorage *set, const WCHAR *name, const PROPVARIANT *value)
{
    PROPSPEC which = {.ulKind = PRSPEC_LPWSTR, .lpwstr = (WCHAR *)name};

    return IPropertyStorage_WriteMultiple(set, 1, &which, value, PID_FIRST_USABLE);
}

static HRESULT put_number(IPropertyStorage *set, const WCHAR *name, LONG number)
{
    PROPVARIANT value;

    PropVariantInit(&value);
    value.vt = VT_I4;
    value.lVal = number;
    return put_property(set, name, &value);
}

/* VALUE is the caller's to clear. */
static BOOL get_property(IPropertyStorage *set, const WCHAR *name, PROPVARIANT *value)
{
    PROPSPEC which = {.ulKind = PRSPEC_LPWSTR, .lpwstr = (WCHAR *)name};

    PropVariantInit(value);
    return IPropertyStorage_ReadMultiple(set, 1, &which, value) == S_OK;
}

/* ---- disc-burn ------------------------------------------------------------ */

static HRESULT error_of(DWORD error)
{
    switch (error)
    {
    case 0: return S_OK;
    case ERROR_NOT_READY: return IMAPI_E_MEDIUM_NOTPRESENT;
    case ERROR_WRITE_PROTECT:                   /* closed */
    case ERROR_NOT_SUPPORTED: return IMAPI_E_MEDIUM_INVALIDTYPE; /* not a disc that can be erased */
    case ERROR_DISK_FULL: return IMAPI_E_DISCFULL;
    case ERROR_CANCELLED: return IMAPI_E_USERABORT;
    case ERROR_ACCESS_DENIED: return IMAPI_E_DEVICE_NOTACCESSIBLE;
    case ERROR_BUSY:
    case ERROR_DRIVE_LOCKED: return IMAPI_E_DEVICE_STILL_IN_USE;
    case ERROR_CRC: return IMAPI_E_DISCINFO;    /* written, but it cannot be read again */
    case ERROR_PATH_NOT_FOUND: return IMAPI_E_FILEACCESS;
    }
    /* ERROR_WRITE_FAULT too: of IMAPI_E_CANNOT_WRITE_TO_MEDIA the wizard says that the drive is too slow for the disc. */
    return IMAPI_E_GENERIC;
}

static void start_request(struct request *request, const char *op, const WCHAR *device)
{
    memset(request, 0, sizeof(*request));
    request->length = sprintf(request->text, "op=%s\n", op);
    add_line(request, "device", device);
}

/* The letter of the CD drive that is a Unix device, or 0. */
static WCHAR letter_of(const WCHAR *device)
{
    WCHAR root[] = L"A:\\", other[256];
    DWORD drives = GetLogicalDrives();
    int i;

    for (i = 0; i < 26; i++)
    {
        root[0] = 'A' + i;
        if (drives & (1u << i) && GetDriveTypeW(root) == DRIVE_CDROM && unix_device(root[0], other, ARRAYSIZE(other)) &&
            !wcscmp(other, device))
            return root[0];
    }
    return 0;
}

/* Take the files of the disc in DEVICE from the Windows programs that have them open. Above all that is
 * Explorer: its window of the drive, where "Erase this CD-RW" was chosen, watches the folder. The window
 * stays as it is. On XP too the open files of a disc that is erased are of no use any more. */
static BOOL dismount(const WCHAR *device)
{
    WCHAR path[] = L"\\\\.\\A:";
    HANDLE volume;
    DWORD size;
    BOOL done;

    if (!(path[4] = letter_of(device))) return FALSE;
    volume = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    if (volume == INVALID_HANDLE_VALUE) return FALSE;
    done = DeviceIoControl(volume, FSCTL_DISMOUNT_VOLUME, NULL, 0, NULL, 0, &size, NULL);
    CloseHandle(volume);
    trace("dismount %lc: %d", path[4], done);
    return done;
}

static DWORD run(struct request *request, char *reply, size_t size, DWORD ms)
{
    DWORD error = run_helper_at(L"C:\\xp\\bin\\disc-burn", request, reply, size, ms);

    if (error) trace("disc-burn: error %lu", error);
    return error;
}

static HRESULT ask(struct request *request, char *reply, size_t size, DWORD ms)
{
    return error_of(run(request, reply, size, ms));
}

/* The same for what needs the disc unmounted: disc-burn has not touched it when it says that a program
 * uses it. If that is one of Linux's, the second answer is the same. */
static HRESULT ask_alone(struct request *request, const WCHAR *device, char *reply, size_t size, DWORD ms)
{
    size_t length = request->length;
    DWORD error = run(request, reply, size, ms);

    if (error == ERROR_DRIVE_LOCKED && dismount(device))
    {
        request->length = length;
        error = run(request, reply, size, ms);
    }
    return error_of(error);
}

/* The value of KEY among the "key=value" lines of TEXT, "" without one; up to the line's end. */
static const char *value_of(const char *text, const char *key)
{
    size_t length = strlen(key);

    while (text)
    {
        if (!strncmp(text, key, length) && text[length] == '=') return text + length + 1;
        if ((text = strchr(text, '\n'))) text++;
    }
    return "";
}

/* What a look at a disc finds. */
struct disc
{
    enum { NO_DISC, BLANK, OPEN, CLOSED } state;
    BOOL rewritable;
    LONG sessions, fastest;
    ULONG start, next, free;            /* blocks */
};

static HRESULT look(const WCHAR *device, struct disc *disc)
{
    struct request request;
    char reply[2048];
    const char *state, *speeds;
    HRESULT hr;

    memset(disc, 0, sizeof(*disc));
    start_request(&request, "query", device);
    if (FAILED(hr = ask(&request, reply, sizeof(reply), LOOK_MS))) return hr;
    state = value_of(reply, "state");
    disc->state = !strncmp(state, "blank", 5) ? BLANK : !strncmp(state, "open", 4) ? OPEN :
                  !strncmp(state, "closed", 6) ? CLOSED : NO_DISC;
    disc->rewritable = atoi(value_of(reply, "rewritable")) != 0;
    disc->sessions = atoi(value_of(reply, "sessions"));
    disc->start = strtoul(value_of(reply, "start"), NULL, 10);
    disc->next = strtoul(value_of(reply, "next"), NULL, 10);
    disc->free = strtoul(value_of(reply, "free"), NULL, 10);
    for (speeds = value_of(reply, "speeds"); *speeds >= '0' && *speeds <= '9'; speeds += *speeds == ',')
        disc->fastest = max(disc->fastest, (LONG)strtoul(speeds, (char **)&speeds, 10));
    return S_OK;
}

/* A long piece of disc-burn's work, on a thread of its own. */
struct work
{
    struct request request;
    WCHAR device[64];
    char reply[64];
    HRESULT result;
    LONG refs;                          /* the thread's and the caller's */
};

static void free_work(struct work *work)
{
    if (!InterlockedDecrement(&work->refs)) discard(work);
}

static DWORD WINAPI work_thread(void *data)
{
    struct work *work = data;

    work->result = ask_alone(&work->request, work->device, work->reply, sizeof(work->reply), WORK_MS);
    free_work(work);
    return 0;
}

struct progress
{
    char phase[16];
    long done, total;
};

static BOOL read_progress(const WCHAR *path, struct progress *progress)
{
    HANDLE file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL,
                              OPEN_EXISTING, 0, NULL);
    struct progress now;
    char text[80];
    DWORD done = 0;

    if (file == INVALID_HANDLE_VALUE) return FALSE;
    if (!ReadFile(file, text, sizeof(text) - 1, &done, NULL)) done = 0;
    CloseHandle(file);
    text[done] = 0;
    memset(&now, 0, sizeof(now));
    if (sscanf(text, "%15s %ld %ld", now.phase, &now.done, &now.total) != 3 || !memcmp(&now, progress, sizeof(now)))
        return FALSE;
    *progress = now;
    return TRUE;
}

/* Have disc-burn do WORK; TICK is called about twice a second with its progress and whether that is
 * news, and cancels the work by returning FALSE. */
static HRESULT do_work(struct work *work, BOOL (*tick)(void *, const struct progress *, BOOL), void *context)
{
    WCHAR progress_file[128], windows[128], stop[136], *c;
    struct progress progress;
    DWORD heard = GetTickCount();
    unsigned long uid;
    BOOL stopped = FALSE, news;
    HANDLE thread;
    HRESULT hr = IMAPI_E_GENERIC;

    work->refs = 2;
    if (!user_id(&uid)) goto failed;
    _snwprintf(progress_file, ARRAYSIZE(progress_file), L"/run/user/%lu/lunatic-burn-%lu-%lu", uid,
               GetCurrentProcessId(), GetTickCount());
    _snwprintf(windows, ARRAYSIZE(windows), L"Z:%ls", progress_file);
    for (c = windows; *c; c++)
        if (*c == '/') *c = '\\';
    _snwprintf(stop, ARRAYSIZE(stop), L"%ls.stop", windows);
    add_line(&work->request, "progress", progress_file);
    memset(&progress, 0, sizeof(progress));
    if (!(thread = CreateThread(NULL, 0, work_thread, work, 0, NULL))) goto failed;
    while (WaitForSingleObject(thread, 400) == WAIT_TIMEOUT)
    {
        if ((news = read_progress(windows, &progress))) heard = GetTickCount();
        if (!tick(context, &progress, news) && !stopped)
        {
            HANDLE file = CreateFileW(stop, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);

            trace("cancelling");
            if (file != INVALID_HANDLE_VALUE) CloseHandle(file);
            stopped = TRUE;
        }
        if (GetTickCount() - heard > SILENCE_MS)
        {
            trace("nothing heard from disc-burn: given up");
            hr = IMAPI_E_GENERIC;
            break;
        }
    }
    if (WaitForSingleObject(thread, 0) == WAIT_OBJECT_0) hr = work->result;
    CloseHandle(thread);
    DeleteFileW(windows);
    DeleteFileW(stop);
    free_work(work);
    return hr;

failed:
    discard(work);
    return hr;
}

/* ---- who is told of the progress ------------------------------------------ */

/* A registration belongs to a master's number, not to the object: a recorder outlives its master. */
#define LISTENERS 16
static struct { DWORD master; IDiscMasterProgressEvents *events; } listeners[LISTENERS];

struct told
{
    IDiscMasterProgressEvents *events[LISTENERS];
    int count;
};

/* The listeners of MASTER, with a reference each. */
static void get_listeners(DWORD master, struct told *told)
{
    int i;

    told->count = 0;
    EnterCriticalSection(&lock);
    for (i = 0; i < LISTENERS; i++)
        if (listeners[i].events && listeners[i].master == master)
        {
            told->events[told->count++] = listeners[i].events;
            IDiscMasterProgressEvents_AddRef(listeners[i].events);
        }
    LeaveCriticalSection(&lock);
}

static void free_listeners(struct told *told)
{
    int i;

    for (i = 0; i < told->count; i++) IDiscMasterProgressEvents_Release(told->events[i]);
    told->count = 0;
}

/* MASTER's listeners, or the one at PLACE (>= 0), hear nothing any more. */
static BOOL forget_listeners(DWORD master, int place)
{
    IDiscMasterProgressEvents *old[LISTENERS];
    int i, count = 0;

    EnterCriticalSection(&lock);
    for (i = 0; i < LISTENERS; i++)
        if (listeners[i].events && listeners[i].master == master && (place < 0 || place == i))
        {
            old[count++] = listeners[i].events;
            listeners[i].events = NULL;
        }
    LeaveCriticalSection(&lock);
    for (i = 0; i < count; i++) IDiscMasterProgressEvents_Release(old[i]);
    return count > 0;
}

/* What the callbacks return is of no use: they may be missing (E_NOTIMPL), or their program gone. */
#define TELL(told, method, ...) \
    do { for (int i_ = 0; i_ < (told)->count; i_++) \
        IDiscMasterProgressEvents_##method((told)->events[i_], __VA_ARGS__); } while (0)

static BOOL wants_cancel(const struct told *told)
{
    int i;

    for (i = 0; i < told->count; i++)
    {
        boolean cancel = FALSE;

        if (SUCCEEDED(IDiscMasterProgressEvents_QueryCancel(told->events[i], &cancel)) && cancel) return TRUE;
    }
    return FALSE;
}

/* ---- a recorder ----------------------------------------------------------- */

struct recorder
{
    IDiscRecorder IDiscRecorder_iface;
    LONG refs;
    DWORD master;                       /* whose listeners hear of an erasing */
    WCHAR device[64], path[64];         /* /dev/sr0 and \Device\CdRom0 */
    WCHAR names[3][64];                 /* maker, model, revision */
    BOOL rewrites, exclusive;
    LONG busy;
    LONG speed;                         /* wanted, a multiple of a CD's; 0: the fastest */
    struct disc disc;
    DWORD looked;                       /* when; 0: what is in DISC is out of date */
};

static struct recorder *recorder_of(IDiscRecorder *iface)
{
    return CONTAINING_RECORD(iface, struct recorder, IDiscRecorder_iface);
}

/* The disc in the drive; from the last look if that was just now. */
static HRESULT recorder_disc(struct recorder *recorder, struct disc *disc, BOOL again)
{
    struct disc now;
    DWORD ticks = GetTickCount();
    HRESULT hr;

    EnterCriticalSection(&lock);
    if (!again && recorder->looked && ticks - recorder->looked < LOOK_GOOD_MS)
    {
        *disc = recorder->disc;
        LeaveCriticalSection(&lock);
        return S_OK;
    }
    LeaveCriticalSection(&lock);
    if (FAILED(hr = look(recorder->device, &now))) return hr;
    ticks = GetTickCount();
    EnterCriticalSection(&lock);
    recorder->disc = now;
    recorder->looked = ticks ? ticks : 1;
    LeaveCriticalSection(&lock);
    *disc = now;
    return S_OK;
}

static void forget_disc(struct recorder *recorder)
{
    EnterCriticalSection(&lock);
    recorder->looked = 0;
    LeaveCriticalSection(&lock);
}

static HRESULT WINAPI recorder_QueryInterface(IDiscRecorder *iface, REFIID iid, void **out)
{
    if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IDiscRecorder))
    {
        *out = NULL;
        return E_NOINTERFACE;
    }
    *out = iface;
    IDiscRecorder_AddRef(iface);
    return S_OK;
}

static ULONG WINAPI recorder_AddRef(IDiscRecorder *iface)
{
    return InterlockedIncrement(&recorder_of(iface)->refs);
}

static ULONG WINAPI recorder_Release(IDiscRecorder *iface)
{
    struct recorder *recorder = recorder_of(iface);
    ULONG refs = InterlockedDecrement(&recorder->refs);

    if (!refs)
    {
        discard(recorder);
        let_go();
    }
    return refs;
}

/* Not in Microsoft's reference: for the service's own use. */
static HRESULT WINAPI recorder_Init(IDiscRecorder *iface, byte *id, ULONG size, ULONG drive)
{
    (void)iface, (void)id, (void)size, (void)drive;
    return E_NOTIMPL;
}

/* The same for the same kind of drive at the same place: made of its names and its device. */
static HRESULT WINAPI recorder_GetRecorderGUID(IDiscRecorder *iface, byte *id, ULONG size, ULONG *needed)
{
    struct recorder *recorder = recorder_of(iface);
    const WCHAR *texts[] = {recorder->names[0], recorder->names[1], recorder->names[2], recorder->device};
    ULONGLONG hash[2] = {0xcbf29ce484222325ull, 0x84222325cbf29ce4ull};
    int i, half;

    trace("GetRecorderGUID %lu", size);
    if (!needed) return E_POINTER;
    *needed = sizeof(hash);
    if (!id) return size ? E_INVALIDARG : S_OK;
    if (size < sizeof(hash)) return IMAPI_S_BUFFER_TO_SMALL;
    for (half = 0; half < 2; half++)
        for (i = 0; i < 4; i++)
        {
            const WCHAR *c = texts[i];

            do hash[half] = (hash[half] ^ *c) * 0x100000001b3ull;
            while (*c++);
        }
    memcpy(id, hash, sizeof(hash));
    return S_OK;
}

static HRESULT WINAPI recorder_GetRecorderType(IDiscRecorder *iface, long *type)
{
    trace("GetRecorderType");
    if (!type) return E_POINTER;
    *type = recorder_of(iface)->rewrites ? RECORDER_CDRW : RECORDER_CDR;
    return S_OK;
}

static HRESULT WINAPI recorder_GetDisplayNames(IDiscRecorder *iface, BSTR *vendor, BSTR *product, BSTR *revision)
{
    struct recorder *recorder = recorder_of(iface);
    BSTR *out[] = {vendor, product, revision};
    HRESULT hr = S_OK;
    int i;

    trace("GetDisplayNames");
    for (i = 0; i < 3; i++)
        if (out[i] && !(*out[i] = SysAllocString(recorder->names[i]))) hr = E_OUTOFMEMORY;
    return hr;
}

static HRESULT WINAPI recorder_GetBasePnPID(IDiscRecorder *iface, BSTR *id)
{
    struct recorder *recorder = recorder_of(iface);
    WCHAR text[200];

    trace("GetBasePnPID");
    if (!id) return E_POINTER;
    _snwprintf(text, ARRAYSIZE(text), L"%ls%ls%ls", recorder->names[0], recorder->names[1], recorder->names[2]);
    text[ARRAYSIZE(text) - 1] = 0;
    return (*id = SysAllocString(text)) ? S_OK : E_OUTOFMEMORY;
}

static HRESULT WINAPI recorder_GetPath(IDiscRecorder *iface, BSTR *path)
{
    trace("GetPath: %ls", recorder_of(iface)->path);
    if (!path) return E_POINTER;
    return (*path = SysAllocString(recorder_of(iface)->path)) ? S_OK : E_OUTOFMEMORY;
}

static LONG fastest(struct recorder *recorder)
{
    struct disc disc;

    return SUCCEEDED(recorder_disc(recorder, &disc, FALSE)) && disc.fastest ? disc.fastest : FASTEST;
}

static HRESULT WINAPI recorder_GetRecorderProperties(IDiscRecorder *iface, IPropertyStorage **properties)
{
    struct recorder *recorder = recorder_of(iface);
    LONG most = fastest(recorder), speed = recorder->speed;
    HRESULT hr;

    trace("GetRecorderProperties: speed %ld of %ld", speed, most);
    if (!properties) return E_POINTER;
    if (FAILED(hr = new_properties(properties))) return hr;
    if (FAILED(hr = put_number(*properties, L"WriteSpeed", speed && speed < most ? speed : most)) ||
        FAILED(hr = put_number(*properties, L"MaxWriteSpeed", most)))
    {
        IPropertyStorage_Release(*properties);
        *properties = NULL;
    }
    return hr;
}

/* MaxWriteSpeed is only to be read, and what else there may be is not known: ignored, as documented. */
static HRESULT WINAPI recorder_SetRecorderProperties(IDiscRecorder *iface, IPropertyStorage *properties)
{
    struct recorder *recorder = recorder_of(iface);
    PROPVARIANT value;

    if (!properties) return E_POINTER;
    if (get_property(properties, L"WriteSpeed", &value))
    {
        if ((value.vt == VT_I4 || value.vt == VT_UI4) && value.lVal >= 0) recorder->speed = min(value.lVal, 999);
        PropVariantClear(&value);
    }
    trace("SetRecorderProperties: speed %ld", recorder->speed);
    return S_OK;
}

static HRESULT WINAPI recorder_GetRecorderState(IDiscRecorder *iface, ULONG *state)
{
    struct recorder *recorder = recorder_of(iface);

    trace("GetRecorderState");
    if (!state) return E_POINTER;
    *state = recorder->busy ? RECORDER_BURNING : recorder->exclusive ? RECORDER_OPENED : RECORDER_DOING_NOTHING;
    return S_OK;
}

/* On XP the disc disappears for the other programs until Close. Here disc-burn has the drive to
 * itself while it works, and unmounts the disc when it has to: nothing is locked in between, and
 * the methods that need OpenExclusive on XP work without it. */
static HRESULT WINAPI recorder_OpenExclusive(IDiscRecorder *iface)
{
    trace("OpenExclusive");
    recorder_of(iface)->exclusive = TRUE;
    forget_disc(recorder_of(iface));
    return S_OK;
}

static HRESULT WINAPI recorder_QueryMediaType(IDiscRecorder *iface, long *type, long *flags)
{
    struct disc disc;
    HRESULT hr;

    if (!type || !flags) return E_POINTER;
    *type = *flags = 0;
    if (FAILED(hr = recorder_disc(recorder_of(iface), &disc, FALSE))) return hr;
    if (disc.state == OPEN || disc.state == CLOSED) *type = MEDIA_CD_ROM_XA;
    if (disc.state == BLANK) *flags |= MEDIA_BLANK;
    if (disc.state == BLANK || disc.state == OPEN) *flags |= MEDIA_WRITABLE;
    if (disc.state != NO_DISC && disc.rewritable) *flags |= MEDIA_RW;
    trace("QueryMediaType: type %ld flags %ld", *type, *flags);
    return S_OK;
}

static HRESULT WINAPI recorder_QueryMediaInfo(IDiscRecorder *iface, byte *sessions, byte *last_track, ULONG *start,
                                              ULONG *next, ULONG *free_blocks)
{
    struct disc disc;
    HRESULT hr;

    if (!sessions || !last_track || !start || !next || !free_blocks) return E_POINTER;
    *sessions = *last_track = 0;
    *start = *next = *free_blocks = 0;
    if (FAILED(hr = recorder_disc(recorder_of(iface), &disc, FALSE))) return hr;
    if (disc.state == NO_DISC) return IMAPI_E_MEDIUM_NOTPRESENT;
    /* xorriso writes one track into each session. */
    *sessions = *last_track = min(disc.sessions, 99);
    *start = disc.start;
    *next = disc.next;
    *free_blocks = disc.free;
    trace("QueryMediaInfo: %d sessions, next %lu, free %lu", *sessions, *next, *free_blocks);
    return S_OK;
}

static HRESULT WINAPI recorder_Eject(IDiscRecorder *iface)
{
    struct recorder *recorder = recorder_of(iface);
    struct request request;

    trace("Eject");
    if (recorder->busy) return IMAPI_E_DEVICE_STILL_IN_USE;
    start_request(&request, "eject", recorder->device);
    forget_disc(recorder);
    return ask_alone(&request, recorder->device, NULL, 0, LOOK_MS);
}

/* The disc in DEVICE is another one now, though it did not come out: without this XP's shell keeps the
 * name and the free space it had before it was erased. */
static void tell_shell(const WCHAR *device)
{
    WCHAR line[] = L"C:\\xp\\bin\\xptray.exe --disc A:";
    STARTUPINFOW startup = {.cb = sizeof(startup)};
    PROCESS_INFORMATION process;

    if (!(line[ARRAYSIZE(line) - 3] = letter_of(device))) return;
    if (!CreateProcessW(NULL, line, NULL, NULL, FALSE, 0, NULL, NULL, &startup, &process))
    {
        trace("xptray: error %lu", GetLastError());
        return;
    }
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
}

/* Erasing cannot be cancelled, and nobody hears how far it is: IMAPI has no callback for that. */
static BOOL erase_tick(void *context, const struct progress *progress, BOOL news)
{
    (void)context;
    if (news) trace("%s %ld of %ld", progress->phase, progress->done, progress->total);
    return TRUE;
}

static HRESULT WINAPI recorder_Erase(IDiscRecorder *iface, boolean full)
{
    struct recorder *recorder = recorder_of(iface);
    struct work *work;
    struct told told;
    HRESULT hr;

    trace("Erase: full %d", full);
    if (InterlockedCompareExchange(&recorder->busy, 1, 0)) return IMAPI_E_DEVICE_STILL_IN_USE;
    hold();
    if ((work = allocate(sizeof(*work))))
    {
        start_request(&work->request, "erase", wcscpy(work->device, recorder->device));
        add_line(&work->request, "full", full ? L"1" : L"0");
        /* The disc stays in, to be written next. */
        add_line(&work->request, "eject", L"0");
        hr = do_work(work, erase_tick, NULL);
    }
    else hr = E_OUTOFMEMORY;
    forget_disc(recorder);
    recorder->busy = 0;
    get_listeners(recorder->master, &told);
    TELL(&told, NotifyEraseComplete, hr);
    free_listeners(&told);
    if (SUCCEEDED(hr)) tell_shell(recorder->device);
    trace("Erase: %08lx", hr);
    let_go();
    return hr;
}

static HRESULT WINAPI recorder_Close(IDiscRecorder *iface)
{
    trace("Recorder.Close");
    recorder_of(iface)->exclusive = FALSE;
    return S_OK;
}

static IDiscRecorderVtbl recorder_vtbl =
{
    recorder_QueryInterface, recorder_AddRef, recorder_Release, recorder_Init, recorder_GetRecorderGUID,
    recorder_GetRecorderType, recorder_GetDisplayNames, recorder_GetBasePnPID, recorder_GetPath,
    recorder_GetRecorderProperties, recorder_SetRecorderProperties, recorder_GetRecorderState,
    recorder_OpenExclusive, recorder_QueryMediaType, recorder_QueryMediaInfo, recorder_Eject, recorder_Erase,
    recorder_Close
};

/* The drive's device as Windows programs know it, \Device\CdRom0, for a Unix device. */
static BOOL windows_device(const WCHAR *device, WCHAR *path, DWORD count)
{
    WCHAR name[] = L"A:";

    return (name[0] = letter_of(device)) && QueryDosDeviceW(name, path, count) != 0;
}

/* The recorder that LINE of disc-burn's op=list describes, or NULL: device, maker, model, revision
 * and the kinds of discs, with tabs between them. */
static struct recorder *new_recorder(char *line, DWORD master)
{
    struct recorder *recorder = allocate(sizeof(*recorder));
    char *words[5] = {line};
    int i;

    if (!recorder) return NULL;
    for (i = 1; i < 5; i++)
    {
        if (!words[i - 1] || !(words[i] = strchr(words[i - 1], '\t'))) break;
        *words[i]++ = 0;
    }
    if (i < 5 || !MultiByteToWideChar(CP_UTF8, 0, words[0], -1, recorder->device, ARRAYSIZE(recorder->device)) ||
        !windows_device(recorder->device, recorder->path, ARRAYSIZE(recorder->path)))
    {
        trace("%s has no drive letter", line);
        discard(recorder);
        return NULL;
    }
    for (i = 0; i < 3; i++)
        if (!MultiByteToWideChar(CP_UTF8, 0, words[i + 1], -1, recorder->names[i], ARRAYSIZE(recorder->names[i])))
            recorder->names[i][ARRAYSIZE(recorder->names[i]) - 1] = 0;
    recorder->IDiscRecorder_iface.lpVtbl = &recorder_vtbl;
    recorder->refs = 1;
    recorder->master = master;
    recorder->rewrites = strstr(words[4], "optical_cd_rw") != NULL;
    hold();
    return recorder;
}

/* ---- the enumerators ------------------------------------------------------ */

#define RECORDERS 8

struct enum_recorders
{
    IEnumDiscRecorders IEnumDiscRecorders_iface;
    LONG refs;
    ULONG count, at;
    struct recorder *recorders[RECORDERS];
};

static struct enum_recorders *enum_recorders_of(IEnumDiscRecorders *iface)
{
    return CONTAINING_RECORD(iface, struct enum_recorders, IEnumDiscRecorders_iface);
}

static HRESULT WINAPI enum_recorders_QueryInterface(IEnumDiscRecorders *iface, REFIID iid, void **out)
{
    if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IEnumDiscRecorders))
    {
        *out = NULL;
        return E_NOINTERFACE;
    }
    *out = iface;
    IEnumDiscRecorders_AddRef(iface);
    return S_OK;
}

static ULONG WINAPI enum_recorders_AddRef(IEnumDiscRecorders *iface)
{
    return InterlockedIncrement(&enum_recorders_of(iface)->refs);
}

static ULONG WINAPI enum_recorders_Release(IEnumDiscRecorders *iface)
{
    struct enum_recorders *list = enum_recorders_of(iface);
    ULONG refs = InterlockedDecrement(&list->refs), i;

    if (!refs)
    {
        for (i = 0; i < list->count; i++) IDiscRecorder_Release(&list->recorders[i]->IDiscRecorder_iface);
        discard(list);
        let_go();
    }
    return refs;
}

static HRESULT WINAPI enum_recorders_Next(IEnumDiscRecorders *iface, ULONG count, IDiscRecorder **recorders,
                                          ULONG *fetched)
{
    struct enum_recorders *list = enum_recorders_of(iface);
    ULONG done;

    if (!recorders || (!fetched && count != 1)) return E_POINTER;
    EnterCriticalSection(&lock);
    for (done = 0; done < count && list->at < list->count; done++)
    {
        recorders[done] = &list->recorders[list->at++]->IDiscRecorder_iface;
        IDiscRecorder_AddRef(recorders[done]);
    }
    LeaveCriticalSection(&lock);
    if (fetched) *fetched = done;
    return done == count ? S_OK : S_FALSE;
}

static HRESULT WINAPI enum_recorders_Skip(IEnumDiscRecorders *iface, ULONG count)
{
    struct enum_recorders *list = enum_recorders_of(iface);
    BOOL all;

    EnterCriticalSection(&lock);
    all = count <= list->count - list->at;
    list->at = all ? list->at + count : list->count;
    LeaveCriticalSection(&lock);
    return all ? S_OK : S_FALSE;
}

static HRESULT WINAPI enum_recorders_Reset(IEnumDiscRecorders *iface)
{
    enum_recorders_of(iface)->at = 0;
    return S_OK;
}

static HRESULT WINAPI enum_recorders_Clone(IEnumDiscRecorders *iface, IEnumDiscRecorders **out);

static IEnumDiscRecordersVtbl enum_recorders_vtbl =
{
    enum_recorders_QueryInterface, enum_recorders_AddRef, enum_recorders_Release, enum_recorders_Next,
    enum_recorders_Skip, enum_recorders_Reset, enum_recorders_Clone
};

static struct enum_recorders *new_enum_recorders(void)
{
    struct enum_recorders *list = allocate(sizeof(*list));

    if (!list) return NULL;
    list->IEnumDiscRecorders_iface.lpVtbl = &enum_recorders_vtbl;
    list->refs = 1;
    hold();
    return list;
}

static HRESULT WINAPI enum_recorders_Clone(IEnumDiscRecorders *iface, IEnumDiscRecorders **out)
{
    struct enum_recorders *list = enum_recorders_of(iface), *copy;

    if (!out) return E_POINTER;
    *out = NULL;
    if (!(copy = new_enum_recorders())) return E_OUTOFMEMORY;
    for (; copy->count < list->count; copy->count++)
    {
        copy->recorders[copy->count] = list->recorders[copy->count];
        IDiscRecorder_AddRef(&copy->recorders[copy->count]->IDiscRecorder_iface);
    }
    copy->at = list->at;
    *out = &copy->IEnumDiscRecorders_iface;
    return S_OK;
}

/* One format, files (Joliet). Audio CDs would be the other. */
struct enum_formats
{
    IEnumDiscMasterFormats IEnumDiscMasterFormats_iface;
    LONG refs;
    ULONG at;
};

static struct enum_formats *enum_formats_of(IEnumDiscMasterFormats *iface)
{
    return CONTAINING_RECORD(iface, struct enum_formats, IEnumDiscMasterFormats_iface);
}

static HRESULT WINAPI enum_formats_QueryInterface(IEnumDiscMasterFormats *iface, REFIID iid, void **out)
{
    if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IEnumDiscMasterFormats))
    {
        *out = NULL;
        return E_NOINTERFACE;
    }
    *out = iface;
    IEnumDiscMasterFormats_AddRef(iface);
    return S_OK;
}

static ULONG WINAPI enum_formats_AddRef(IEnumDiscMasterFormats *iface)
{
    return InterlockedIncrement(&enum_formats_of(iface)->refs);
}

static ULONG WINAPI enum_formats_Release(IEnumDiscMasterFormats *iface)
{
    struct enum_formats *list = enum_formats_of(iface);
    ULONG refs = InterlockedDecrement(&list->refs);

    if (!refs)
    {
        discard(list);
        let_go();
    }
    return refs;
}

static HRESULT WINAPI enum_formats_Next(IEnumDiscMasterFormats *iface, ULONG count, IID *formats, ULONG *fetched)
{
    struct enum_formats *list = enum_formats_of(iface);
    ULONG done = 0;

    if (!formats || (!fetched && count != 1)) return E_POINTER;
    if (count && !list->at)
    {
        formats[done++] = IID_IJolietDiscMaster;
        list->at = 1;
    }
    if (fetched) *fetched = done;
    return done == count ? S_OK : S_FALSE;
}

static HRESULT WINAPI enum_formats_Skip(IEnumDiscMasterFormats *iface, ULONG count)
{
    struct enum_formats *list = enum_formats_of(iface);
    BOOL all = count + list->at <= 1;

    if (count) list->at = 1;
    return all ? S_OK : S_FALSE;
}

static HRESULT WINAPI enum_formats_Reset(IEnumDiscMasterFormats *iface)
{
    enum_formats_of(iface)->at = 0;
    return S_OK;
}

static HRESULT new_enum_formats(ULONG at, IEnumDiscMasterFormats **out);

static HRESULT WINAPI enum_formats_Clone(IEnumDiscMasterFormats *iface, IEnumDiscMasterFormats **out)
{
    return new_enum_formats(enum_formats_of(iface)->at, out);
}

static IEnumDiscMasterFormatsVtbl enum_formats_vtbl =
{
    enum_formats_QueryInterface, enum_formats_AddRef, enum_formats_Release, enum_formats_Next,
    enum_formats_Skip, enum_formats_Reset, enum_formats_Clone
};

static HRESULT new_enum_formats(ULONG at, IEnumDiscMasterFormats **out)
{
    struct enum_formats *list;

    if (!out) return E_POINTER;
    *out = NULL;
    if (!(list = allocate(sizeof(*list)))) return E_OUTOFMEMORY;
    list->IEnumDiscMasterFormats_iface.lpVtbl = &enum_formats_vtbl;
    list->refs = 1;
    list->at = at;
    hold();
    *out = &list->IEnumDiscMasterFormats_iface;
    return S_OK;
}

/* ---- the folder with what is to be written -------------------------------- */

/* Its name begins with this, in ~/.cache/win4wine. */
#define FOLDER_PREFIX L"burn-"

/* PATH and everything in it. Links are removed, not followed. */
static void delete_tree(WCHAR *path, int depth)
{
    size_t length = wcslen(path);
    WIN32_FIND_DATAW found;
    HANDLE find;

    if (depth > DEPTH_MAX || length + 3 > PATH_CHARS) return;
    wcscpy(path + length, L"\\*");
    find = FindFirstFileW(path, &found);
    if (find != INVALID_HANDLE_VALUE)
    {
        do
        {
            if (!wcscmp(found.cFileName, L".") || !wcscmp(found.cFileName, L"..") ||
                length + wcslen(found.cFileName) + 2 > PATH_CHARS) continue;
            path[length] = '\\';
            wcscpy(path + length + 1, found.cFileName);
            if (!(found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
            {
                if (!DeleteFileW(path) && SetFileAttributesW(path, FILE_ATTRIBUTE_NORMAL)) DeleteFileW(path);
            }
            else if (found.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) RemoveDirectoryW(path);
            else delete_tree(path, depth + 1);
        } while (FindNextFileW(find, &found));
        FindClose(find);
    }
    path[length] = 0;
    RemoveDirectoryW(path);
}

/* ~/.cache/win4wine, made if it is not there: "\\?\unix\home\NAME\.cache\win4wine". */
static BOOL cache_folder(WCHAR *path)
{
    WCHAR home[MAX_PATH], *at;
    DWORD length = GetEnvironmentVariableW(L"WINE_HOST_HOME", home, ARRAYSIZE(home));

    if (!length || length >= ARRAYSIZE(home) || home[0] != '/') return FALSE;
    for (at = home; *at; at++) if (*at == '/') *at = '\\';
    wsprintfW(path, L"\\\\?\\unix%ls\\.cache", home);
    CreateDirectoryW(path, NULL);
    wcscat(path, L"\\win4wine");
    return CreateDirectoryW(path, NULL) || GetLastError() == ERROR_ALREADY_EXISTS;
}

/* What servers that were killed have left there. */
static void delete_left_overs(const WCHAR *cache)
{
    WCHAR *path = allocate(PATH_CHARS * sizeof(WCHAR));
    WIN32_FIND_DATAW found;
    ULARGE_INTEGER now, then;
    FILETIME time;
    HANDLE find;

    if (!path) return;
    GetSystemTimeAsFileTime(&time);
    now.LowPart = time.dwLowDateTime;
    now.HighPart = time.dwHighDateTime;
    wsprintfW(path, L"%ls\\" FOLDER_PREFIX L"*", cache);
    find = FindFirstFileW(path, &found);
    if (find != INVALID_HANDLE_VALUE)
    {
        do
        {
            then.LowPart = found.ftLastWriteTime.dwLowDateTime;
            then.HighPart = found.ftLastWriteTime.dwHighDateTime;
            if (!(found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) ||
                (found.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) ||
                now.QuadPart < then.QuadPart + LEFT_OVER_HOURS * 3600 * 10000000ull) continue;
            wsprintfW(path, L"%ls\\%ls", cache, found.cFileName);
            trace("left over: %ls", path);
            delete_tree(path, 0);
        } while (FindNextFileW(find, &found));
        FindClose(find);
    }
    discard(path);
}

/* The Linux name of a path of cache_folder(). */
static void linux_path(const WCHAR *path, WCHAR *out)
{
    path += wcslen(L"\\\\?\\unix");
    do *out++ = *path == '\\' ? '/' : *path;
    while (*path++);
}

/* ---- the master ----------------------------------------------------------- */

struct master
{
    IDiscMaster IDiscMaster_iface;
    LONG refs;
    DWORD number;
    BOOL open;
    LONG busy;                          /* AddData or RecordDisc is at work */
    HANDLE only;                        /* the mutex of the one master that is open */
    struct recorder *recorder;          /* the active one */
    struct disc disc;                   /* that was in it when it became that */
    WCHAR folder[MAX_PATH + 80];        /* what is to be written */
    ULONG used;                         /* blocks; 0: nothing */
    BOOL client_adds;                   /* between ILunaticStash's Begin and End: */
    struct told told;                   /* ... who hears of it */
    ULONG adding;                       /* ... its blocks, once it was said that they fit */
    WCHAR label[128];
};

/* The one that is open: the files to be written are one image, as on XP. */
static struct master *open_master;

static struct master *master_of(IDiscMaster *iface)
{
    return CONTAINING_RECORD(iface, struct master, IDiscMaster_iface);
}

static void clear_image(struct master *master)
{
    WCHAR *path;

    master->used = 0;
    if (!master->folder[0] || !(path = allocate(PATH_CHARS * sizeof(WCHAR)))) return;
    wcscpy(path, master->folder);
    delete_tree(path, 0);
    discard(path);
}

static HRESULT close_master(struct master *master)
{
    struct recorder *recorder;
    HANDLE only;

    EnterCriticalSection(&lock);
    if (!master->open)
    {
        LeaveCriticalSection(&lock);
        return S_OK;
    }
    if (master->busy)
    {
        LeaveCriticalSection(&lock);
        return IMAPI_E_DEVICE_STILL_IN_USE;
    }
    master->open = FALSE;
    recorder = master->recorder;
    master->recorder = NULL;
    only = master->only;
    master->only = NULL;
    LeaveCriticalSection(&lock);

    clear_image(master);
    master->folder[0] = master->label[0] = 0;
    if (recorder) IDiscRecorder_Release(&recorder->IDiscRecorder_iface);
    EnterCriticalSection(&lock);
    if (open_master == master) open_master = NULL;
    LeaveCriticalSection(&lock);
    CloseHandle(only);
    return S_OK;
}

/* Claim the master for a long call. */
static HRESULT start_long(struct master *master)
{
    HRESULT hr = S_OK;

    EnterCriticalSection(&lock);
    if (!master->open) hr = IMAPI_E_NOTOPENED;
    else if (!master->recorder) hr = IMAPI_E_NOACTIVERECORDER;
    else if (master->busy) hr = IMAPI_E_DEVICE_STILL_IN_USE;
    else master->busy = 1;
    LeaveCriticalSection(&lock);
    if (SUCCEEDED(hr)) hold();
    return hr;
}

static HRESULT end_long(struct master *master, HRESULT hr)
{
    EnterCriticalSection(&lock);
    master->busy = 0;
    LeaveCriticalSection(&lock);
    let_go();
    return hr;
}

/* ---- IJolietDiscMaster: the files ----------------------------------------- */

struct joliet
{
    IJolietDiscMaster IJolietDiscMaster_iface;
    ILunaticStash ILunaticStash_iface;
    LONG refs;
    struct master *master;
};

static struct joliet *joliet_of(IJolietDiscMaster *iface)
{
    return CONTAINING_RECORD(iface, struct joliet, IJolietDiscMaster_iface);
}

static HRESULT WINAPI joliet_QueryInterface(IJolietDiscMaster *iface, REFIID iid, void **out)
{
    if (IsEqualGUID(iid, &IID_ILunaticStash)) *out = &joliet_of(iface)->ILunaticStash_iface;
    else if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IJolietDiscMaster)) *out = iface;
    else
    {
        *out = NULL;
        return E_NOINTERFACE;
    }
    IJolietDiscMaster_AddRef(iface);
    return S_OK;
}

static ULONG WINAPI joliet_AddRef(IJolietDiscMaster *iface)
{
    return InterlockedIncrement(&joliet_of(iface)->refs);
}

static ULONG WINAPI joliet_Release(IJolietDiscMaster *iface)
{
    struct joliet *joliet = joliet_of(iface);
    ULONG refs = InterlockedDecrement(&joliet->refs);

    if (!refs)
    {
        IDiscMaster_Release(&joliet->master->IDiscMaster_iface);
        discard(joliet);
        let_go();
    }
    return refs;
}

static HRESULT needs_recorder(struct master *master)
{
    return !master->open ? IMAPI_E_NOTOPENED : !master->recorder ? IMAPI_E_NOACTIVERECORDER : S_OK;
}

/* All of the disc, with the sessions it has: the used blocks count those too. */
static HRESULT WINAPI joliet_GetTotalDataBlocks(IJolietDiscMaster *iface, long *blocks)
{
    struct master *master = joliet_of(iface)->master;
    HRESULT hr = needs_recorder(master);

    trace("GetTotalDataBlocks");
    if (!blocks) return E_POINTER;
    *blocks = FAILED(hr) ? 0 : master->disc.next + master->disc.free;
    return hr;
}

static HRESULT WINAPI joliet_GetUsedDataBlocks(IJolietDiscMaster *iface, long *blocks)
{
    struct master *master = joliet_of(iface)->master;
    HRESULT hr = needs_recorder(master);

    trace("GetUsedDataBlocks");
    if (!blocks) return E_POINTER;
    *blocks = FAILED(hr) ? 0 : master->disc.next + master->used;
    return hr;
}

static HRESULT WINAPI joliet_GetDataBlockSize(IJolietDiscMaster *iface, long *bytes)
{
    (void)iface;
    if (!bytes) return E_POINTER;
    *bytes = BLOCK_BYTES;
    return S_OK;
}

/* What copying is allowed to do is asked here; the copying itself is done by the caller's side of
 * AddData, in imapips.dll. */
static HRESULT WINAPI joliet_AddData(IJolietDiscMaster *iface, IStorage *storage, long overwrite)
{
    (void)iface, (void)storage, (void)overwrite;
    return E_NOTIMPL;
}

static HRESULT WINAPI joliet_GetJolietProperties(IJolietDiscMaster *iface, IPropertyStorage **properties)
{
    struct master *master = joliet_of(iface)->master;
    PROPVARIANT value;
    HRESULT hr;

    trace("GetJolietProperties");
    if (!properties) return E_POINTER;
    *properties = NULL;
    if (!master->open) return IMAPI_E_NOTOPENED;
    if (FAILED(hr = new_properties(properties))) return hr;
    PropVariantInit(&value);
    value.vt = VT_BSTR;
    if (!(value.bstrVal = SysAllocString(master->label))) hr = E_OUTOFMEMORY;
    else hr = put_property(*properties, L"VolumeName", &value);
    SysFreeString(value.bstrVal);
    if (FAILED(hr))
    {
        IPropertyStorage_Release(*properties);
        *properties = NULL;
    }
    return hr;
}

static HRESULT WINAPI joliet_SetJolietProperties(IJolietDiscMaster *iface, IPropertyStorage *properties)
{
    struct master *master = joliet_of(iface)->master;
    PROPVARIANT value;
    const WCHAR *text;
    WCHAR *c;

    if (!properties) return E_POINTER;
    if (!master->open) return IMAPI_E_NOTOPENED;
    if (get_property(properties, L"VolumeName", &value))
    {
        text = value.vt == VT_BSTR ? value.bstrVal : value.vt == VT_LPWSTR ? value.pwszVal : NULL;
        if (text)
        {
            lstrcpynW(master->label, text, ARRAYSIZE(master->label));
            /* It becomes a line of a request. */
            for (c = master->label; *c; c++)
                if (*c < ' ') *c = ' ';
        }
        PropVariantClear(&value);
    }
    trace("SetJolietProperties: name %ls", master->label);
    return S_OK;
}

static IJolietDiscMasterVtbl joliet_vtbl =
{
    joliet_QueryInterface, joliet_AddRef, joliet_Release, joliet_GetTotalDataBlocks, joliet_GetUsedDataBlocks,
    joliet_GetDataBlockSize, joliet_AddData, joliet_GetJolietProperties, joliet_SetJolietProperties
};

/* ---- ILunaticStash: AddData, as imapips.dll does it in the caller ---------- */

static struct joliet *joliet_of_stash(ILunaticStash *iface)
{
    return CONTAINING_RECORD(iface, struct joliet, ILunaticStash_iface);
}

static HRESULT WINAPI stash_QueryInterface(ILunaticStash *iface, REFIID iid, void **out)
{
    return IJolietDiscMaster_QueryInterface(&joliet_of_stash(iface)->IJolietDiscMaster_iface, iid, out);
}

static ULONG WINAPI stash_AddRef(ILunaticStash *iface)
{
    return IJolietDiscMaster_AddRef(&joliet_of_stash(iface)->IJolietDiscMaster_iface);
}

static ULONG WINAPI stash_Release(ILunaticStash *iface)
{
    return IJolietDiscMaster_Release(&joliet_of_stash(iface)->IJolietDiscMaster_iface);
}

/* The folder for the files. Nothing else is done with the master until End. */
static HRESULT WINAPI stash_Begin(ILunaticStash *iface, WCHAR **folder)
{
    struct master *master = joliet_of_stash(iface)->master;
    HRESULT hr;

    trace("AddData");
    if (!folder) return E_POINTER;
    *folder = NULL;
    if (FAILED(hr = start_long(master))) return hr;
    /* The disc may have been erased since the recorder was chosen. */
    if (SUCCEEDED(hr = recorder_disc(master->recorder, &master->disc, FALSE)))
        hr = master->disc.state == NO_DISC ? IMAPI_E_MEDIUM_NOTPRESENT :
             master->disc.state == CLOSED ? IMAPI_E_MEDIUM_INVALIDTYPE : S_OK;
    if (SUCCEEDED(hr) && !CreateDirectoryW(master->folder, NULL) && GetLastError() != ERROR_ALREADY_EXISTS)
    {
        trace("%ls: error %lu", master->folder, GetLastError());
        hr = IMAPI_E_FILEACCESS;
    }
    if (SUCCEEDED(hr) && !(*folder = CoTaskMemAlloc((wcslen(master->folder) + 1) * sizeof(WCHAR)))) hr = E_OUTOFMEMORY;
    if (FAILED(hr))
    {
        trace("AddData: %08lx", hr);
        return end_long(master, hr);
    }
    wcscpy(*folder, master->folder);
    master->adding = 0;
    get_listeners(master->number, &master->told);
    master->client_adds = TRUE;
    return S_OK;
}

/* DONE of BLOCKS are copied; the first call, with 0, asks whether they fit. */
static HRESULT WINAPI stash_Copied(ILunaticStash *iface, hyper done, hyper blocks)
{
    struct master *master = joliet_of_stash(iface)->master;
    ULARGE_INTEGER room;

    if (!master->client_adds || done < 0 || blocks < done) return E_UNEXPECTED;
    if (!done)
    {
        trace("AddData: %I64d blocks, %lu used, %lu free", blocks, master->used, master->disc.free);
        if ((ULONGLONG)blocks + master->used >= master->disc.free) return IMAPI_E_DISCFULL;
        if (GetDiskFreeSpaceExW(master->folder, &room, NULL, NULL) &&
            room.QuadPart < (ULONGLONG)blocks * BLOCK_BYTES + SPARE_BYTES) return IMAPI_E_NOTENOUGHDISKFORSTASH;
        master->adding = max(blocks, 1);
    }
    TELL(&master->told, NotifyAddProgress, blocks ? (long)(done * 1000 / blocks) : 1000, 1000);
    return wants_cancel(&master->told) ? IMAPI_E_USERABORT : S_OK;
}

/* RESULT is how the copying went. */
static HRESULT WINAPI stash_End(ILunaticStash *iface, HRESULT result)
{
    struct master *master = joliet_of_stash(iface)->master;

    if (!master->client_adds) return E_UNEXPECTED;
    if (SUCCEEDED(result)) master->used += master->adding;
    /* Half of it is not to be written. What was refused before leaves the image as it was. */
    else if (master->adding) clear_image(master);
    free_listeners(&master->told);
    master->client_adds = FALSE;
    trace("AddData: %08lx", result);
    return end_long(master, result);
}

static ILunaticStashVtbl stash_vtbl =
{
    stash_QueryInterface, stash_AddRef, stash_Release, stash_Begin, stash_Copied, stash_End
};

/* ---- IDiscMaster ---------------------------------------------------------- */

static HRESULT WINAPI master_QueryInterface(IDiscMaster *iface, REFIID iid, void **out)
{
    /* The formats' interfaces come from SetActiveDiscMasterFormat. */
    if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IDiscMaster))
    {
        *out = NULL;
        return E_NOINTERFACE;
    }
    *out = iface;
    IDiscMaster_AddRef(iface);
    return S_OK;
}

static ULONG WINAPI master_AddRef(IDiscMaster *iface)
{
    return InterlockedIncrement(&master_of(iface)->refs);
}

static ULONG WINAPI master_Release(IDiscMaster *iface)
{
    struct master *master = master_of(iface);
    ULONG refs = InterlockedDecrement(&master->refs);

    if (!refs)
    {
        close_master(master);
        forget_listeners(master->number, -1);
        discard(master);
        let_go();
    }
    return refs;
}

static HRESULT WINAPI master_Open(IDiscMaster *iface)
{
    struct master *master = master_of(iface);
    WCHAR cache[MAX_PATH + 40];
    HRESULT hr = S_OK;

    trace("Open");
    if (!cache_folder(cache)) return IMAPI_E_FILEACCESS;
    EnterCriticalSection(&lock);
    if (master->open) hr = IMAPI_E_ALREADYOPEN;
    else if (open_master) hr = IMAPI_E_STASHINUSE;
    else
    {
        /* COM may have started a second server. */
        master->only = CreateMutexW(NULL, FALSE, L"Local\\LunaticOS.IMAPI");
        if (!master->only) hr = E_OUTOFMEMORY;
        else if (GetLastError() == ERROR_ALREADY_EXISTS)
        {
            CloseHandle(master->only);
            master->only = NULL;
            hr = IMAPI_E_STASHINUSE;
        }
        else
        {
            wsprintfW(master->folder, L"%ls\\" FOLDER_PREFIX L"%lu-%lu", cache, GetCurrentProcessId(), GetTickCount());
            master->open = TRUE;
            open_master = master;
        }
    }
    LeaveCriticalSection(&lock);
    if (SUCCEEDED(hr)) delete_left_overs(cache);
    else trace("Open: %08lx", hr);
    return hr;
}

static HRESULT WINAPI master_EnumDiscMasterFormats(IDiscMaster *iface, IEnumDiscMasterFormats **out)
{
    trace("EnumDiscMasterFormats");
    if (!master_of(iface)->open) return IMAPI_E_NOTOPENED;
    return new_enum_formats(0, out);
}

static HRESULT WINAPI master_GetActiveDiscMasterFormat(IDiscMaster *iface, IID *format)
{
    trace("GetActiveDiscMasterFormat");
    if (!format) return E_POINTER;
    if (!master_of(iface)->open) return IMAPI_E_NOTOPENED;
    /* "If there is no format set, the default is Joliet format." */
    *format = IID_IJolietDiscMaster;
    return S_OK;
}

static HRESULT WINAPI master_SetActiveDiscMasterFormat(IDiscMaster *iface, REFIID format, void **out)
{
    struct master *master = master_of(iface);
    struct joliet *joliet;

    trace("SetActiveDiscMasterFormat: {%08lx}", format->Data1);
    if (!out) return E_POINTER;
    *out = NULL;
    if (!master->open) return IMAPI_E_NOTOPENED;
    if (master->busy) return IMAPI_E_DEVICE_STILL_IN_USE;
    if (!IsEqualGUID(format, &IID_IJolietDiscMaster)) return E_NOINTERFACE;
    if (!(joliet = allocate(sizeof(*joliet)))) return E_OUTOFMEMORY;
    clear_image(master);
    joliet->IJolietDiscMaster_iface.lpVtbl = &joliet_vtbl;
    joliet->ILunaticStash_iface.lpVtbl = &stash_vtbl;
    joliet->refs = 1;
    joliet->master = master;
    IDiscMaster_AddRef(iface);
    hold();
    *out = &joliet->IJolietDiscMaster_iface;
    return S_OK;
}

static HRESULT WINAPI master_EnumDiscRecorders(IDiscMaster *iface, IEnumDiscRecorders **out)
{
    struct master *master = master_of(iface);
    struct enum_recorders *list;
    struct request request;
    char reply[4096], *line, *next;
    HRESULT hr;

    if (!out) return E_POINTER;
    *out = NULL;
    if (!master->open) return IMAPI_E_NOTOPENED;
    start_request(&request, "list", NULL);
    if (FAILED(hr = ask(&request, reply, sizeof(reply), LOOK_MS))) return hr;
    if (!(list = new_enum_recorders())) return E_OUTOFMEMORY;
    for (line = reply; line && *line && list->count < RECORDERS; line = next)
    {
        if ((next = strchr(line, '\n'))) *next++ = 0;
        if (*line && (list->recorders[list->count] = new_recorder(line, master->number))) list->count++;
    }
    trace("EnumDiscRecorders: %lu", list->count);
    *out = &list->IEnumDiscRecorders_iface;
    return S_OK;
}

static HRESULT WINAPI master_GetActiveDiscRecorder(IDiscMaster *iface, IDiscRecorder **out)
{
    struct master *master = master_of(iface);
    HRESULT hr;

    trace("GetActiveDiscRecorder");
    if (!out) return E_POINTER;
    *out = NULL;
    EnterCriticalSection(&lock);
    if (SUCCEEDED(hr = needs_recorder(master)))
    {
        *out = &master->recorder->IDiscRecorder_iface;
        IDiscRecorder_AddRef(*out);
    }
    LeaveCriticalSection(&lock);
    return hr;
}

/* Also the beginning of a new image. The disc has to be in: it says how much fits. Whether it can
 * be written is asked in AddData, as a rewritable one may be erased before. */
static HRESULT WINAPI master_SetActiveDiscRecorder(IDiscMaster *iface, IDiscRecorder *recorder)
{
    struct master *master = master_of(iface);
    struct recorder *next, *old;
    struct disc disc;
    HRESULT hr;

    if (!recorder) return E_POINTER;
    if (!master->open) return IMAPI_E_NOTOPENED;
    if (master->busy) return IMAPI_E_DEVICE_STILL_IN_USE;
    /* Ours comes back from the caller as itself. */
    if (recorder->lpVtbl != &recorder_vtbl) return E_INVALIDARG;
    next = recorder_of(recorder);
    hr = recorder_disc(next, &disc, TRUE);
    if (SUCCEEDED(hr) && disc.state == NO_DISC) hr = IMAPI_E_MEDIUM_NOTPRESENT;
    trace("SetActiveDiscRecorder: %ls, disc %d, %lu free: %08lx", next->path, disc.state, disc.free, hr);
    if (FAILED(hr)) return hr;
    clear_image(master);
    IDiscRecorder_AddRef(recorder);
    EnterCriticalSection(&lock);
    old = master->recorder;
    master->recorder = next;
    master->disc = disc;
    LeaveCriticalSection(&lock);
    if (old) IDiscRecorder_Release(&old->IDiscRecorder_iface);
    return S_OK;
}

static HRESULT WINAPI master_ClearFormatContent(IDiscMaster *iface)
{
    struct master *master = master_of(iface);

    trace("ClearFormatContent");
    if (!master->open) return IMAPI_E_NOTOPENED;
    if (master->busy) return IMAPI_E_DEVICE_STILL_IN_USE;
    clear_image(master);
    return S_OK;
}

/* The cookie is the place in the list, from 1. */
static HRESULT WINAPI master_ProgressAdvise(IDiscMaster *iface, IDiscMasterProgressEvents *events, UINT_PTR *cookie)
{
    struct master *master = master_of(iface);
    int i;

    trace("ProgressAdvise");
    if (!events || !cookie) return E_POINTER;
    *cookie = 0;
    EnterCriticalSection(&lock);
    for (i = 0; i < LISTENERS && listeners[i].events; i++) ;
    if (i < LISTENERS)
    {
        IDiscMasterProgressEvents_AddRef(events);
        listeners[i].events = events;
        listeners[i].master = master->number;
        *cookie = i + 1;
    }
    LeaveCriticalSection(&lock);
    return i < LISTENERS ? S_OK : E_OUTOFMEMORY;
}

static HRESULT WINAPI master_ProgressUnadvise(IDiscMaster *iface, UINT_PTR cookie)
{
    trace("ProgressUnadvise");
    if (!cookie || cookie > LISTENERS) return E_INVALIDARG;
    return forget_listeners(master_of(iface)->number, cookie - 1) ? S_OK : E_INVALIDARG;
}

struct burn
{
    struct told told;
    BOOL writing, closing, cancelled;
    long total;                         /* blocks, once writing has begun */
};

/* All blocks are on the disc. */
static void burn_closing(struct burn *burn)
{
    if (burn->closing) return;
    burn->closing = TRUE;
    if (!burn->writing) TELL(&burn->told, NotifyBlockProgress, 0, burn->total);
    TELL(&burn->told, NotifyBlockProgress, burn->total, burn->total);
    TELL(&burn->told, NotifyClosingDisc, CLOSE_SECONDS);
}

static BOOL burn_tick(void *context, const struct progress *progress, BOOL news)
{
    struct burn *burn = context;
    BOOL write = !strcmp(progress->phase, "write"), close = !strcmp(progress->phase, "close");

    if (news) trace("%s %ld of %ld", progress->phase, progress->done, progress->total);
    if (progress->total) burn->total = progress->total;
    if (news && write && !burn->closing)
    {
        /* Told of the first block too. */
        if (!burn->writing && progress->done) TELL(&burn->told, NotifyBlockProgress, 0, progress->total);
        burn->writing = TRUE;
        TELL(&burn->told, NotifyBlockProgress, progress->done, progress->total);
    }
    if (close || !strcmp(progress->phase, "check")) burn_closing(burn);
    /* All of it is on the disc then: cancelling would only spoil that. */
    if (!burn->closing && !burn->cancelled) burn->cancelled = wants_cancel(&burn->told);
    return !burn->cancelled;
}

/* The same disc as when the recorder was chosen: nothing is to be added to another one. */
static HRESULT same_disc(struct master *master)
{
    struct disc disc;
    HRESULT hr = recorder_disc(master->recorder, &disc, TRUE);

    if (FAILED(hr)) return hr;
    if (disc.state == NO_DISC) return IMAPI_E_MEDIUM_NOTPRESENT;
    if (disc.state != master->disc.state || disc.sessions != master->disc.sessions || disc.next != master->disc.next)
        return IMAPI_E_WRONGDISC;
    return S_OK;
}

/* Returns when the disc is written, and always ejects it: the kernel and UDisks2 go on calling a
 * disc blank after it was written, until it comes out. */
static HRESULT WINAPI master_RecordDisc(IDiscMaster *iface, boolean simulate, boolean eject)
{
    struct master *master = master_of(iface);
    struct recorder *recorder;
    WCHAR folder[MAX_PATH + 80], speed[16];
    struct burn burn = {.total = master->used};
    struct work *work;
    HRESULT hr;

    trace("RecordDisc: simulate %d, eject %d", simulate, eject);
    if (FAILED(hr = start_long(master))) return hr;
    recorder = master->recorder;
    get_listeners(master->number, &burn.told);
    if (simulate) hr = IMAPI_E_DEVICE_INVALIDTYPE;      /* no trial run, and above all no real one instead */
    else if (!master->used) hr = IMAPI_E_INVALIDIMAGE;
    else if (InterlockedCompareExchange(&recorder->busy, 1, 0)) hr = IMAPI_E_DEVICE_STILL_IN_USE;
    else
    {
        TELL(&burn.told, NotifyPreparingBurn, PREPARE_SECONDS);
        if (SUCCEEDED(hr = same_disc(master)))
        {
            if (!(work = allocate(sizeof(*work)))) hr = E_OUTOFMEMORY;
            else
            {
                start_request(&work->request, "record", wcscpy(work->device, recorder->device));
                linux_path(master->folder, folder);
                add_line(&work->request, "folder", folder);
                add_line(&work->request, "label", master->label);
                if (recorder->speed && recorder->speed < (recorder->disc.fastest ? recorder->disc.fastest : FASTEST))
                {
                    wsprintfW(speed, L"%ld", recorder->speed);
                    add_line(&work->request, "speed", speed);
                }
                add_line(&work->request, "eject", L"1");
                hr = do_work(work, burn_tick, &burn);
                if (SUCCEEDED(hr)) burn_closing(&burn);         /* too quick for a tick */
            }
        }
        /* "The staged image data is not valid after a call to RecordDisc." */
        clear_image(master);
        forget_disc(recorder);
        recorder->busy = 0;
    }
    trace("RecordDisc: %08lx", hr);
    TELL(&burn.told, NotifyBurnComplete, hr);
    free_listeners(&burn.told);
    return end_long(master, hr);
}

static HRESULT WINAPI master_Close(IDiscMaster *iface)
{
    trace("Close");
    return close_master(master_of(iface));
}

static IDiscMasterVtbl master_vtbl =
{
    master_QueryInterface, master_AddRef, master_Release, master_Open, master_EnumDiscMasterFormats,
    master_GetActiveDiscMasterFormat, master_SetActiveDiscMasterFormat, master_EnumDiscRecorders,
    master_GetActiveDiscRecorder, master_SetActiveDiscRecorder, master_ClearFormatContent, master_ProgressAdvise,
    master_ProgressUnadvise, master_RecordDisc, master_Close
};

/* ---- the class ------------------------------------------------------------ */

static HRESULT WINAPI factory_QueryInterface(IClassFactory *iface, REFIID iid, void **out)
{
    if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IClassFactory))
    {
        *out = NULL;
        return E_NOINTERFACE;
    }
    *out = iface;
    return S_OK;
}

static ULONG WINAPI factory_AddRef(IClassFactory *iface)
{
    (void)iface;
    return 2;
}

static ULONG WINAPI factory_Release(IClassFactory *iface)
{
    (void)iface;
    return 1;
}

static HRESULT WINAPI factory_CreateInstance(IClassFactory *iface, IUnknown *outer, REFIID iid, void **out)
{
    static LONG number;
    struct master *master;
    HRESULT hr;

    (void)iface;
    *out = NULL;
    if (outer) return CLASS_E_NOAGGREGATION;
    if (!(master = allocate(sizeof(*master)))) return E_OUTOFMEMORY;
    note_caller();
    master->IDiscMaster_iface.lpVtbl = &master_vtbl;
    master->refs = 1;
    master->number = InterlockedIncrement(&number);
    hold();
    hr = IDiscMaster_QueryInterface(&master->IDiscMaster_iface, iid, out);
    IDiscMaster_Release(&master->IDiscMaster_iface);
    return hr;
}

static HRESULT WINAPI factory_LockServer(IClassFactory *iface, BOOL locked)
{
    (void)iface;
    if (locked) hold();
    else let_go();
    return S_OK;
}

static IClassFactoryVtbl factory_vtbl =
{
    factory_QueryInterface, factory_AddRef, factory_Release, factory_CreateInstance, factory_LockServer
};
static IClassFactory factory = {&factory_vtbl};

/* No caller is left to release the open master: the files to be written go now. */
static void abandon(void)
{
    struct master *master;

    EnterCriticalSection(&lock);
    master = open_master;
    LeaveCriticalSection(&lock);
    if (master && (!master->busy || master->client_adds)) clear_image(master);
}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE previous, WCHAR *line, int show)
{
    DWORD registered = 0, idle = GetTickCount();
    HRESULT hr;

    (void)instance, (void)previous, (void)line, (void)show;
    InitializeCriticalSection(&lock);
    changed = CreateEventW(NULL, FALSE, FALSE, NULL);
    if (!changed || FAILED(CoInitializeEx(NULL, COINIT_MULTITHREADED))) return 1;
    hr = CoRegisterClassObject(&class_master, (IUnknown *)&factory, CLSCTX_LOCAL_SERVER, REGCLS_MULTIPLEUSE, &registered);
    trace("imapi.exe: %08lx", hr);
    if (FAILED(hr)) return 1;
    for (;;)
    {
        if (WaitForSingleObject(changed, 1000) == WAIT_OBJECT_0 || objects) idle = GetTickCount();
        if (objects)
        {
            struct master *master;
            BOOL busy;

            EnterCriticalSection(&lock);
            master = open_master;
            /* Copying is the caller's work, and ends with it. */
            busy = master && master->busy && !master->client_adds;
            LeaveCriticalSection(&lock);
            if (busy || !callers_gone()) continue;
            trace("imapi.exe: the callers are gone");
            /* Else rpcss would go on sending new callers here. */
            CoRevokeClassObject(registered);
            abandon();
            /* Their objects cannot be released any more. */
            TerminateProcess(GetCurrentProcess(), 0);
        }
        if (GetTickCount() - idle < IDLE_MS) continue;
        CoRevokeClassObject(registered);
        if (!objects) break;
        /* Somebody came in at the last moment. */
        if (FAILED(CoRegisterClassObject(&class_master, (IUnknown *)&factory, CLSCTX_LOCAL_SERVER, REGCLS_MULTIPLEUSE,
                                         &registered))) registered = 0;
    }
    trace("imapi.exe: ends");
    CoUninitialize();
    return 0;
}
