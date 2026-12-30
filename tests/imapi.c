/* What XP's shell asks an IMAPI 1 server, without the shell: our imapi.exe (xp-explorer/helpers/imapi.c).
 *
 *   imapi-test.exe rules                  the order of the calls and their errors: PASS or FAIL for each. Writes nothing;
 *                                         needs one burner with a blank disc in it
 *   imapi-test.exe info                   the recorders, their properties and discs
 *   imapi-test.exe write FOLDER LABEL [speed N] [cancel PERCENT] [wait SECONDS]
 *                                         write FOLDER to the disc, with every callback that comes. The server
 *                                         reads it through an IStorage on the folder, like that of XP's shell.
 *                                         wait: before the disc is written, for a test to put in another one
 *   imapi-test.exe erase quick|full
 *   imapi-test.exe eject
 *                                         with "watch" at the end of these three: while this program watches the folder
 *                                         of each CD drive, as Explorer's windows do. The server has to get the disc anyway
 *   imapi-test.exe leave                  end in the middle, without releasing anything: the server has to end too
 *
 * IT WRITES TO A REAL DISC if there is one: use it on the bench (skill bench, "A CD burner") or in the virtual machine.
 * Exit code 0: all as expected. */
#define COBJMACROS
#include <windows.h>
#include <ole2.h>
#include <shlwapi.h>
#include <stdlib.h>
#include <stdio.h>
#include "imapi.h"

static const CLSID class_master = {0x520cca63, 0x51a5, 0x11d3, {0x91, 0x44, 0x00, 0x10, 0x4b, 0xa1, 0x1c, 0x5e}};
static const IID redbook = {0xe3bc42cd, 0x4e5c, 0x11d3, {0x91, 0x44, 0x00, 0x10, 0x4b, 0xa1, 0x1c, 0x5e}};
static int failures;
static long cancel_at = -1, at;

static void check(const char *what, HRESULT got, HRESULT wanted)
{
    printf("%s %s: %08lx", got == wanted ? "PASS" : "FAIL", what, got);
    if (got != wanted) printf(", not %08lx", wanted), failures++;
    printf("\n");
    fflush(stdout);
}

/* ---- the callbacks ---- */

static HRESULT WINAPI events_QueryInterface(IDiscMasterProgressEvents *iface, REFIID iid, void **out)
{
    *out = NULL;
    if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IDiscMasterProgressEvents)) return E_NOINTERFACE;
    *out = iface;
    return S_OK;
}
static ULONG WINAPI events_AddRef(IDiscMasterProgressEvents *iface) { (void)iface; return 2; }
static ULONG WINAPI events_Release(IDiscMasterProgressEvents *iface) { (void)iface; return 1; }
static HRESULT say(const char *what, long a, long b)
{
    printf("  %s %ld %ld\n", what, a, b);
    fflush(stdout);
    return S_OK;
}
static HRESULT WINAPI events_QueryCancel(IDiscMasterProgressEvents *iface, boolean *cancel)
{
    (void)iface;
    *cancel = cancel_at >= 0 && at >= cancel_at;
    return S_OK;
}
static HRESULT WINAPI events_PnP(IDiscMasterProgressEvents *iface) { (void)iface; return say("PnP", 0, 0); }
static HRESULT WINAPI events_Add(IDiscMasterProgressEvents *iface, long a, long b) { (void)iface; return say("add", a, b); }
static HRESULT WINAPI events_Block(IDiscMasterProgressEvents *iface, long a, long b)
{
    (void)iface;
    if (b) at = a * 100 / b;
    return say("block", a, b);
}
static HRESULT WINAPI events_Track(IDiscMasterProgressEvents *iface, long a, long b) { (void)iface; return say("track", a, b); }
static HRESULT WINAPI events_Prepare(IDiscMasterProgressEvents *iface, long a) { (void)iface; return say("prepare", a, 0); }
static HRESULT WINAPI events_Closing(IDiscMasterProgressEvents *iface, long a) { (void)iface; return say("closing", a, 0); }
static HRESULT WINAPI events_Burned(IDiscMasterProgressEvents *iface, HRESULT hr)
{
    (void)iface;
    printf("  burned %08lx\n", hr);
    return S_OK;
}
static HRESULT WINAPI events_Erased(IDiscMasterProgressEvents *iface, HRESULT hr)
{
    (void)iface;
    printf("  erased %08lx\n", hr);
    return S_OK;
}
static IDiscMasterProgressEventsVtbl events_vtbl = {events_QueryInterface, events_AddRef, events_Release,
    events_QueryCancel, events_PnP, events_Add, events_Block, events_Track, events_Prepare, events_Closing,
    events_Burned, events_Erased};
static IDiscMasterProgressEvents events = {&events_vtbl};

/* ---- what is written ---- */

static void add_file(IStorage *storage, const WCHAR *name, const void *data, ULONG size)
{
    IStream *stream;
    ULONG done;

    if (FAILED(IStorage_CreateStream(storage, name, STGM_CREATE | STGM_WRITE | STGM_SHARE_EXCLUSIVE, 0, 0, &stream))) exit(2);
    IStream_Write(stream, data, size, &done);
    IStream_Release(stream);
}

static IStorage *new_folder(IStorage *parent, const WCHAR *name)
{
    IStorage *folder;

    if (FAILED(IStorage_CreateStorage(parent, name, STGM_CREATE | STGM_READWRITE | STGM_SHARE_EXCLUSIVE, 0, 0, &folder)))
    {
        printf("cannot store %ls\n", name);
        exit(2);
    }
    return folder;
}

/* A folder as an IStorage, for reading: what the shell hands to AddData. */
struct folder { IStorage IStorage_iface; LONG refs; WCHAR path[MAX_PATH]; };
struct entries { IEnumSTATSTG IEnumSTATSTG_iface; LONG refs; HANDLE find; BOOL first; WIN32_FIND_DATAW found; };

static IStorage *open_folder(const WCHAR *path);

static HRESULT WINAPI entries_QueryInterface(IEnumSTATSTG *iface, REFIID iid, void **out)
{
    *out = NULL;
    if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IEnumSTATSTG)) return E_NOINTERFACE;
    *out = iface;
    IEnumSTATSTG_AddRef(iface);
    return S_OK;
}
static ULONG WINAPI entries_AddRef(IEnumSTATSTG *iface) { return InterlockedIncrement(&((struct entries *)iface)->refs); }
static ULONG WINAPI entries_Release(IEnumSTATSTG *iface)
{
    struct entries *entries = (struct entries *)iface;
    ULONG refs = InterlockedDecrement(&entries->refs);

    if (!refs)
    {
        FindClose(entries->find);
        free(entries);
    }
    return refs;
}
static HRESULT WINAPI entries_Next(IEnumSTATSTG *iface, ULONG count, STATSTG *out, ULONG *got)
{
    struct entries *entries = (struct entries *)iface;
    WIN32_FIND_DATAW *found = &entries->found;
    ULONG done = 0;

    while (done < count && (entries->first || FindNextFileW(entries->find, found)))
    {
        entries->first = FALSE;
        if (!wcscmp(found->cFileName, L".") || !wcscmp(found->cFileName, L"..")) continue;
        memset(&out[done], 0, sizeof(*out));
        out[done].pwcsName = CoTaskMemAlloc((wcslen(found->cFileName) + 1) * sizeof(WCHAR));
        wcscpy(out[done].pwcsName, found->cFileName);
        out[done].type = found->dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY ? STGTY_STORAGE : STGTY_STREAM;
        out[done].cbSize.LowPart = found->nFileSizeLow;
        out[done].cbSize.HighPart = found->nFileSizeHigh;
        out[done].mtime = found->ftLastWriteTime;
        done++;
    }
    if (got) *got = done;
    return done == count ? S_OK : S_FALSE;
}
static IEnumSTATSTGVtbl entries_vtbl = {.QueryInterface = entries_QueryInterface, .AddRef = entries_AddRef,
    .Release = entries_Release, .Next = entries_Next};

static HRESULT WINAPI folder_QueryInterface(IStorage *iface, REFIID iid, void **out)
{
    *out = NULL;
    if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IStorage)) return E_NOINTERFACE;
    *out = iface;
    IStorage_AddRef(iface);
    return S_OK;
}
static ULONG WINAPI folder_AddRef(IStorage *iface) { return InterlockedIncrement(&((struct folder *)iface)->refs); }
static ULONG WINAPI folder_Release(IStorage *iface)
{
    ULONG refs = InterlockedDecrement(&((struct folder *)iface)->refs);

    if (!refs) free(iface);
    return refs;
}
static HRESULT WINAPI folder_OpenStream(IStorage *iface, const WCHAR *name, void *reserved, DWORD mode, DWORD more,
                                        IStream **out)
{
    WCHAR path[MAX_PATH];

    (void)reserved, (void)mode, (void)more;
    swprintf(path, MAX_PATH, L"%ls\\%ls", ((struct folder *)iface)->path, name);
    return SHCreateStreamOnFileEx(path, STGM_READ | STGM_SHARE_DENY_WRITE, 0, FALSE, NULL, out);
}
static HRESULT WINAPI folder_OpenStorage(IStorage *iface, const WCHAR *name, IStorage *priority, DWORD mode, SNB exclude,
                                         DWORD reserved, IStorage **out)
{
    WCHAR path[MAX_PATH];

    (void)priority, (void)mode, (void)exclude, (void)reserved;
    swprintf(path, MAX_PATH, L"%ls\\%ls", ((struct folder *)iface)->path, name);
    *out = open_folder(path);
    return S_OK;
}
static HRESULT WINAPI folder_EnumElements(IStorage *iface, DWORD a, void *b, DWORD c, IEnumSTATSTG **out)
{
    struct entries *entries = calloc(1, sizeof(*entries));
    WCHAR path[MAX_PATH];

    (void)a, (void)b, (void)c;
    swprintf(path, MAX_PATH, L"%ls\\*", ((struct folder *)iface)->path);
    entries->IEnumSTATSTG_iface.lpVtbl = &entries_vtbl;
    entries->refs = 1;
    entries->first = TRUE;
    if ((entries->find = FindFirstFileW(path, &entries->found)) == INVALID_HANDLE_VALUE)
    {
        free(entries);
        return STG_E_PATHNOTFOUND;
    }
    *out = &entries->IEnumSTATSTG_iface;
    return S_OK;
}
/* The rest is NULL: the server is not to call it. */
static IStorageVtbl folder_vtbl = {.QueryInterface = folder_QueryInterface, .AddRef = folder_AddRef,
    .Release = folder_Release, .OpenStream = folder_OpenStream, .OpenStorage = folder_OpenStorage,
    .EnumElements = folder_EnumElements};

static IStorage *open_folder(const WCHAR *path)
{
    struct folder *folder = calloc(1, sizeof(*folder));

    folder->IStorage_iface.lpVtbl = &folder_vtbl;
    folder->refs = 1;
    lstrcpynW(folder->path, path, MAX_PATH);
    return &folder->IStorage_iface;
}

static IStorage *new_storage(void)
{
    IStorage *storage;

    if (FAILED(StgCreateDocfile(NULL, STGM_CREATE | STGM_READWRITE | STGM_SHARE_EXCLUSIVE | STGM_DELETEONRELEASE, 0, &storage)))
        exit(2);
    return storage;
}

/* ---- the requests ---- */

static IDiscMaster *new_master(void)
{
    IDiscMaster *master;
    HRESULT hr = CoCreateInstance(&class_master, NULL, CLSCTX_LOCAL_SERVER, &IID_IDiscMaster, (void **)&master);

    if (SUCCEEDED(hr)) return master;
    printf("FAIL no server: %08lx\n", hr);
    exit(1);
}

static IDiscRecorder *first_recorder(IDiscMaster *master)
{
    IEnumDiscRecorders *list;
    IDiscRecorder *recorder = NULL;
    ULONG got = 0;
    HRESULT hr = IDiscMaster_EnumDiscRecorders(master, &list);

    if (SUCCEEDED(hr))
    {
        hr = IEnumDiscRecorders_Next(list, 1, &recorder, &got);
        IEnumDiscRecorders_Release(list);
    }
    if (got) return recorder;
    printf("FAIL no recorder: %08lx\n", hr);
    exit(1);
}

static HRESULT number(IPropertyStorage *set, const WCHAR *name, LONG *value, BOOL put)
{
    PROPSPEC which = {.ulKind = PRSPEC_LPWSTR, .lpwstr = (WCHAR *)name};
    PROPVARIANT variant = {.vt = VT_I4, .lVal = *value};
    HRESULT hr;

    if (put) return IPropertyStorage_WriteMultiple(set, 1, &which, &variant, 2);
    PropVariantInit(&variant);
    hr = IPropertyStorage_ReadMultiple(set, 1, &which, &variant);
    *value = variant.lVal;
    return hr;
}

static HRESULT label(IJolietDiscMaster *joliet, const WCHAR *put, WCHAR *got)
{
    PROPSPEC which = {.ulKind = PRSPEC_LPWSTR, .lpwstr = (WCHAR *)L"VolumeName"};
    IPropertyStorage *set;
    PROPVARIANT value;
    HRESULT hr;

    if (FAILED(hr = IJolietDiscMaster_GetJolietProperties(joliet, &set))) return hr;
    if (put)
    {
        value.vt = VT_BSTR;
        value.bstrVal = SysAllocString(put);
        if (SUCCEEDED(hr = IPropertyStorage_WriteMultiple(set, 1, &which, &value, 2)))
            hr = IJolietDiscMaster_SetJolietProperties(joliet, set);
    }
    else if ((hr = IPropertyStorage_ReadMultiple(set, 1, &which, &value)) == S_OK)
        wcscpy(got, value.vt == VT_BSTR && value.bstrVal ? value.bstrVal : L"(none)");
    IPropertyStorage_Release(set);
    return hr;
}

static void set_speed(IDiscRecorder *recorder, LONG speed)
{
    IPropertyStorage *set;

    if (FAILED(IDiscRecorder_GetRecorderProperties(recorder, &set))) return;
    number(set, L"WriteSpeed", &speed, TRUE);
    IDiscRecorder_SetRecorderProperties(recorder, set);
    IPropertyStorage_Release(set);
}

static void info(IDiscMaster *master)
{
    IEnumDiscRecorders *list;
    IDiscRecorder *recorder;
    ULONG got, start, next, room, size = 0;
    byte id[16], sessions, track;
    long kind, type, flags;
    HRESULT hr;

    if (FAILED(IDiscMaster_EnumDiscRecorders(master, &list))) return;
    while (IEnumDiscRecorders_Next(list, 1, &recorder, &got) == S_OK)
    {
        BSTR vendor = NULL, product = NULL, revision = NULL, path = NULL, pnp = NULL;
        IPropertyStorage *set;
        LONG speed = 0, most = 0;

        IDiscRecorder_GetDisplayNames(recorder, &vendor, &product, &revision);
        IDiscRecorder_GetPath(recorder, &path);
        IDiscRecorder_GetBasePnPID(recorder, &pnp);
        IDiscRecorder_GetRecorderType(recorder, &kind);
        printf("%ls | %ls | %ls at %ls, type %ld, %ls\n", vendor, product, revision, path, kind, pnp);
        IDiscRecorder_GetRecorderGUID(recorder, NULL, 0, &size);
        hr = IDiscRecorder_GetRecorderGUID(recorder, id, sizeof(id), &size);
        printf("  GUID %08lx, %lu bytes, %02x%02x...\n", hr, size, id[0], id[1]);
        if (SUCCEEDED(hr = IDiscRecorder_GetRecorderProperties(recorder, &set)))
        {
            number(set, L"WriteSpeed", &speed, FALSE);
            number(set, L"MaxWriteSpeed", &most, FALSE);
            IPropertyStorage_Release(set);
        }
        printf("  speed %ld of %ld (%08lx)\n", speed, most, hr);
        IDiscRecorder_OpenExclusive(recorder);
        hr = IDiscRecorder_QueryMediaType(recorder, &type, &flags);
        printf("  disc %08lx: type %ld, flags %ld\n", hr, type, flags);
        hr = IDiscRecorder_QueryMediaInfo(recorder, &sessions, &track, &start, &next, &room);
        if (SUCCEEDED(hr)) printf("  %d sessions, track %d, start %lu, next %lu, free %lu\n", sessions, track, start, next, room);
        else printf("  %08lx\n", hr);
        IDiscRecorder_Close(recorder);
        IDiscRecorder_Release(recorder);
    }
    IEnumDiscRecorders_Release(list);
}

static void rules(IDiscMaster *master)
{
    IDiscMaster *other = new_master();
    IEnumDiscMasterFormats *formats;
    IJolietDiscMaster *joliet;
    IDiscRecorder *recorder, *active = NULL;
    IStorage *storage = new_storage(), *folder;
    WCHAR text[128] = L"";
    long before, after, type, flags;
    LONG speed = 0;
    IPropertyStorage *set;
    IUnknown *unknown;
    UINT_PTR cookie;
    ULONG got;
    IID iid;

    check("Close before Open", IDiscMaster_Close(master), S_OK);
    check("RecordDisc before Open", IDiscMaster_RecordDisc(master, FALSE, FALSE), 0x8004020b);
    check("Open", IDiscMaster_Open(master), S_OK);
    check("Open again", IDiscMaster_Open(master), 0x80040222);
    check("another's Open", IDiscMaster_Open(other), 0x80040225);
    IDiscMaster_EnumDiscMasterFormats(master, &formats);
    check("one format", IEnumDiscMasterFormats_Next(formats, 1, &iid, &got), S_OK);
    check("which is Joliet", IsEqualGUID(&iid, &IID_IJolietDiscMaster), TRUE);
    check("no other", IEnumDiscMasterFormats_Next(formats, 1, &iid, &got), S_FALSE);
    IEnumDiscMasterFormats_Release(formats);
    check("audio", IDiscMaster_SetActiveDiscMasterFormat(master, &redbook, (void **)&unknown), E_NOINTERFACE);
    check("Joliet", IDiscMaster_SetActiveDiscMasterFormat(master, &IID_IJolietDiscMaster, (void **)&joliet), S_OK);
    check("AddData without a recorder", IJolietDiscMaster_AddData(joliet, storage, 0), 0x80040220);
    check("RecordDisc without a recorder", IDiscMaster_RecordDisc(master, FALSE, FALSE), 0x80040220);
    check("no active recorder", IDiscMaster_GetActiveDiscRecorder(master, &active), 0x80040220);
    recorder = first_recorder(master);
    check("SetActiveDiscRecorder", IDiscMaster_SetActiveDiscRecorder(master, recorder), S_OK);
    check("GetActiveDiscRecorder", IDiscMaster_GetActiveDiscRecorder(master, &active), S_OK);
    if (active) IDiscRecorder_Release(active);
    IDiscRecorder_QueryMediaType(recorder, &type, &flags);
    check("a blank disc that can be written", flags & ~2, 5);
    check("RecordDisc without files", IDiscMaster_RecordDisc(master, FALSE, FALSE), 0x8004021e);
    check("ProgressAdvise", IDiscMaster_ProgressAdvise(master, &events, &cookie), S_OK);

    add_file(storage, L"one.txt", "one", 3);
    folder = new_folder(storage, L"folder");
    add_file(folder, L"two.txt", "two", 3);
    IStorage_Release(folder);
    IJolietDiscMaster_GetUsedDataBlocks(joliet, &before);
    check("AddData", IJolietDiscMaster_AddData(joliet, storage, 0), S_OK);
    IJolietDiscMaster_GetUsedDataBlocks(joliet, &after);
    check("three blocks more", after - before, 3);
    check("the same files again", IJolietDiscMaster_AddData(joliet, storage, 0), 0x80040224);
    check("overwriting them", IJolietDiscMaster_AddData(joliet, storage, 1), S_OK);
    at = 0, cancel_at = 0;
    check("AddData cancelled", IJolietDiscMaster_AddData(joliet, storage, 1), 0x8004020d);
    cancel_at = -1;
    check("a trial run", IDiscMaster_RecordDisc(master, TRUE, FALSE), 0x80040214);

    check("a name", label(joliet, L"Größe 1", NULL), S_OK);
    label(joliet, NULL, text);
    check("which is kept", wcscmp(text, L"Größe 1"), 0);
    set_speed(recorder, 4);
    if (SUCCEEDED(IDiscRecorder_GetRecorderProperties(recorder, &set)))
    {
        number(set, L"WriteSpeed", &speed, FALSE);
        IPropertyStorage_Release(set);
    }
    check("a speed, which is kept", speed, 4);
    check("ClearFormatContent", IDiscMaster_ClearFormatContent(master), S_OK);
    check("RecordDisc after it", IDiscMaster_RecordDisc(master, FALSE, FALSE), 0x8004021e);
    check("ProgressUnadvise", IDiscMaster_ProgressUnadvise(master, cookie), S_OK);
    check("ProgressUnadvise again", IDiscMaster_ProgressUnadvise(master, cookie), E_INVALIDARG);
    check("Close", IDiscMaster_Close(master), S_OK);
    check("another's Open now", IDiscMaster_Open(other), S_OK);
    IDiscRecorder_Release(recorder);
    IJolietDiscMaster_Release(joliet);
    IStorage_Release(storage);
    IDiscMaster_Release(other);
}

static void write_disc(IDiscMaster *master, int argc, WCHAR **argv)
{
    IDiscRecorder *recorder = first_recorder(master);
    IStorage *storage = open_folder(argv[2]);
    IJolietDiscMaster *joliet;
    UINT_PTR cookie;
    DWORD ticks;
    int i, wait = 0;

    for (i = 4; i + 1 < argc; i += 2)
        if (!wcscmp(argv[i], L"speed")) set_speed(recorder, _wtoi(argv[i + 1]));
        else if (!wcscmp(argv[i], L"cancel")) cancel_at = _wtoi(argv[i + 1]);
        else if (!wcscmp(argv[i], L"wait")) wait = _wtoi(argv[i + 1]);
    IDiscMaster_SetActiveDiscMasterFormat(master, &IID_IJolietDiscMaster, (void **)&joliet);
    label(joliet, argv[3], NULL);
    IDiscMaster_ProgressAdvise(master, &events, &cookie);
    check("SetActiveDiscRecorder", IDiscMaster_SetActiveDiscRecorder(master, recorder), S_OK);
    ticks = GetTickCount();
    check("AddData", IJolietDiscMaster_AddData(joliet, storage, 1), S_OK);
    printf("  %lu ms\n", GetTickCount() - ticks);
    fflush(stdout);
    Sleep(wait * 1000);
    at = 0;
    check("RecordDisc", IDiscMaster_RecordDisc(master, FALSE, TRUE), cancel_at < 0 ? S_OK : (HRESULT)0x8004020d);
    IDiscMaster_ProgressUnadvise(master, cookie);
    IDiscMaster_Close(master);
    IJolietDiscMaster_Release(joliet);
    IDiscRecorder_Release(recorder);
    IStorage_Release(storage);
}

static void watch_drives(void)
{
    WCHAR root[] = L"A:\\";
    DWORD drives = GetLogicalDrives();

    for (; *root <= 'Z'; ++*root)
        if (drives & (1u << (*root - 'A')) && GetDriveTypeW(root) == DRIVE_CDROM)
        {
            HANDLE watch = FindFirstChangeNotificationW(root, FALSE, FILE_NOTIFY_CHANGE_FILE_NAME);

            if (watch != INVALID_HANDLE_VALUE) printf("%lc: is watched\n", *root);
            else check("watching a disc", HRESULT_FROM_WIN32(GetLastError()), S_OK);
        }
    fflush(stdout);
}

int wmain(int argc, WCHAR **argv)
{
    const WCHAR *what = argc > 1 ? argv[1] : L"";
    IDiscMaster *master;
    IDiscRecorder *recorder;

    CoInitializeEx(NULL, COINIT_MULTITHREADED);
    if (argc > 2 && !wcscmp(argv[argc - 1], L"watch")) watch_drives();
    master = new_master();
    if (!wcscmp(what, L"rules")) rules(master);
    else
    {
        check("Open", IDiscMaster_Open(master), S_OK);
        if (!wcscmp(what, L"info")) info(master);
        else if (!wcscmp(what, L"write") && argc > 3) write_disc(master, argc, argv);
        else if (!wcscmp(what, L"leave")) ExitProcess(0);
        else if ((!wcscmp(what, L"erase") && argc > 2) || !wcscmp(what, L"eject"))
        {
            UINT_PTR cookie;

            recorder = first_recorder(master);
            IDiscMaster_ProgressAdvise(master, &events, &cookie);
            IDiscRecorder_OpenExclusive(recorder);
            if (*what == 'e' && what[1] == 'r') check("Erase", IDiscRecorder_Erase(recorder, !wcscmp(argv[2], L"full")), S_OK);
            else check("Eject", IDiscRecorder_Eject(recorder), S_OK);
            IDiscRecorder_Close(recorder);
            IDiscMaster_ProgressUnadvise(master, cookie);
            IDiscRecorder_Release(recorder);
        }
        else
        {
            printf("rules, info, write FOLDER LABEL, erase quick|full, eject or leave\n");
            failures++;
        }
        IDiscMaster_Close(master);
    }
    IDiscMaster_Release(master);
    CoUninitialize();
    return failures != 0;
}
