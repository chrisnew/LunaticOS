/* Linux Services: systemd's services in XP's Management Console (plans/mmc.md).
 *
 * A snap-in: MMC (mmc.exe of the user's XP media, C:\xp\mmc) loads this DLL for
 * the console C:\xp\bin\linux-services.msc. One node, whose list has a row for
 * each service: its name, description and status. A row's menu starts, stops and
 * restarts it.
 *
 * Nothing here is in Wine's service manager, nor asks it: Windows programs do
 * not see Linux services, and the names of the two mean different things. All
 * comes from "linux-services" beside this DLL (session/linux-services.c), which
 * runs systemctl. A change asks for an administrator's password there, in the
 * session's permission prompt, so it runs in a thread behind XP's "Service
 * Control" dialog: MMC goes on painting, and its window does not count as hung.
 *
 * MMC's interfaces are public (the Windows SDK's mmc.h). MinGW declares their
 * IDs without giving them values. */
#define COBJMACROS
#ifndef UNICODE
#define UNICODE
#endif
#define _UNICODE
#include <windows.h>
#include <commctrl.h>
#include <ole2.h>
#include <mmc.h>
#include <string.h>
#include "linuxhelper.h"
#include "lunaticsvc.h"

#define TITLE L"Linux Services"
#define HELPER L"linux-services"
/* The helper's own limits are 30 s and 400 s. */
#define LIST_MS 40000
#define CHANGE_MS 420000

#define GUID_OF(name, l, w1, w2, ...) static const GUID name = {l, w1, w2, {__VA_ARGS__}}
GUID_OF(IID_Data,    0x955ab28a, 0x5218, 0x11d0, 0xa9, 0x85, 0x00, 0xc0, 0x4f, 0xd8, 0xd5, 0x65);
GUID_OF(IID_Comp,    0x43136eb2, 0xd36c, 0x11cf, 0xad, 0xbc, 0x00, 0xaa, 0x00, 0xa8, 0x00, 0x33);
GUID_OF(IID_Header,  0x43136eb3, 0xd36c, 0x11cf, 0xad, 0xbc, 0x00, 0xaa, 0x00, 0xa8, 0x00, 0x33);
GUID_OF(IID_Result,  0x31da5fa0, 0xe0eb, 0x11cf, 0x9f, 0x21, 0x00, 0xaa, 0x00, 0x3c, 0xa9, 0xf6);
GUID_OF(IID_Menu,    0x4f3b7a4f, 0xcfac, 0x11cf, 0xb8, 0xe3, 0x00, 0xc0, 0x4f, 0xd8, 0xd5, 0xb0);
GUID_OF(IID_About,   0x1245208c, 0xa151, 0x11d0, 0xa7, 0xd7, 0x00, 0xc0, 0x4f, 0xd9, 0x09, 0xdd);
/* Ours (w4w/internal/extras registers them): the snap-in, its node and its "about" class. */
GUID_OF(CLSID_Services, 0x6d2a7f10, 0x3c0e, 0x4b7e, 0x9d, 0x55, 0x1f, 0x0e, 0x52, 0x8a, 0x77, 0x01);
GUID_OF(NODE_Services,  0x6d2a7f11, 0x3c0e, 0x4b7e, 0x9d, 0x55, 0x1f, 0x0e, 0x52, 0x8a, 0x77, 0x01);
GUID_OF(CLSID_About,    0x6d2a7f13, 0x3c0e, 0x4b7e, 0x9d, 0x55, 0x1f, 0x0e, 0x52, 0x8a, 0x77, 0x01);
static const WCHAR node_text[] = L"{6D2A7F11-3C0E-4B7E-9D55-1F0E528A7701}";

static HMODULE module;
static CLIPFORMAT cf_node, cf_sznode, cf_name, cf_class;

static void *allocate(size_t size)
{
    return HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, size);
}

static void release(void *memory)
{
    if (memory) HeapFree(GetProcessHeap(), 0, memory);
}

/* ---- the services ---- */

struct service
{
    const WCHAR *unit, *name, *description, *status; /* unit: with .service; name: without */
    BOOL active, busy, changeable;
};

/* A list as the helper gave it: the rows and the text they point into. */
struct list
{
    struct service *rows;
    int count;
    WCHAR *text, *names;
};

static void free_list(struct list *list)
{
    release(list->rows);
    release(list->text);
    release(list->names);
    memset(list, 0, sizeof(*list));
}

/* As XP words it: a service that is stopped has no status. */
static const WCHAR *status_text(const WCHAR *active, const WCHAR *sub)
{
    if (!lstrcmpW(active, L"active")) return lstrcmpW(sub, L"exited") ? L"Started" : L"Completed";
    if (!lstrcmpW(active, L"reloading")) return L"Started";
    if (!lstrcmpW(active, L"activating")) return L"Starting";
    if (!lstrcmpW(active, L"deactivating")) return L"Stopping";
    if (!lstrcmpW(active, L"failed")) return L"Failed";
    return L"";
}

/* The next field of a line, which ends at END (a tab or the line's 0). */
static WCHAR *next_field(WCHAR **text)
{
    WCHAR *field = *text, *tab = wcschr(field, '\t');

    if (tab) *tab++ = 0;
    else tab = field + wcslen(field);
    *text = tab;
    return field;
}

static DWORD parse_list(const char *utf8, struct list *list)
{
    int size = MultiByteToWideChar(CP_UTF8, 0, utf8, -1, NULL, 0), lines = 1;
    WCHAR *line, *next;

    memset(list, 0, sizeof(*list));
    if (size <= 0) return ERROR_INVALID_DATA;
    list->text = allocate(size * sizeof(WCHAR));
    list->names = allocate(size * sizeof(WCHAR));
    if (!list->text || !list->names) goto failed;
    MultiByteToWideChar(CP_UTF8, 0, utf8, -1, list->text, size);
    for (line = list->text; *line; line++) lines += *line == '\n';
    if (!(list->rows = allocate(lines * sizeof(*list->rows)))) goto failed;

    for (line = list->text; line && *line; line = next)
    {
        struct service *row = &list->rows[list->count];
        const WCHAR *active, *sub;
        WCHAR *name, *dot;

        if ((next = wcschr(line, '\n'))) *next++ = 0;
        row->unit = next_field(&line);
        active = next_field(&line);
        sub = next_field(&line);
        row->changeable = !lstrcmpW(next_field(&line), L"1");
        row->description = line;
        if (!*row->unit) continue;
        name = list->names + (row->unit - list->text);
        wcscpy(name, row->unit);
        if ((dot = wcsrchr(name, '.'))) *dot = 0;
        row->name = name;
        row->status = status_text(active, sub);
        row->active = !lstrcmpW(active, L"active");
        row->busy = !lstrcmpW(active, L"activating") || !lstrcmpW(active, L"deactivating") ||
                    !lstrcmpW(active, L"reloading");
        list->count++;
    }
    return 0;

failed:
    free_list(list);
    return ERROR_NOT_ENOUGH_MEMORY;
}

/* Whether the helper is there: a missing one would only be noticed by its silence. */
static BOOL have_helper(void)
{
    WCHAR path[MAX_PATH], *slash;
    DWORD size = GetModuleFileNameW(module, path, MAX_PATH);

    if (!size || size + ARRAYSIZE(HELPER) >= MAX_PATH || !(slash = wcsrchr(path, '\\'))) return FALSE;
    wcscpy(slash + 1, HELPER);
    return GetFileAttributesW(path) != INVALID_FILE_ATTRIBUTES;
}

/* VERB, for UNIT if there is one. Returns a Windows error. */
static DWORD ask_helper(const WCHAR *verb, const WCHAR *unit, char *reply, size_t size, DWORD ms)
{
    struct request *request;
    DWORD error;

    if (!have_helper()) return ERROR_NO_NETWORK;
    if (!(request = allocate(sizeof(*request)))) return ERROR_NOT_ENOUGH_MEMORY;
    add_line(request, "op", verb);
    add_line(request, "unit", unit);
    error = run_helper_for(module, HELPER, request, reply, size, ms);
    release(request);
    return error;
}

static DWORD load_list(struct list *list)
{
    HCURSOR old = SetCursor(LoadCursorW(NULL, (const WCHAR *)IDC_WAIT));
    char *reply = allocate(ANSWER_BYTES);
    DWORD error = ERROR_NOT_ENOUGH_MEMORY;

    memset(list, 0, sizeof(*list));
    if (reply && !(error = ask_helper(L"list", NULL, reply, ANSWER_BYTES, LIST_MS))) error = parse_list(reply, list);
    release(reply);
    SetCursor(old);
    return error;
}

/* What went wrong, in TEXT, after "WHAT\n\n" if there is a WHAT. */
static void error_text(DWORD error, const WCHAR *what, WCHAR *text, size_t size)
{
    WCHAR message[512] = L"";
    const WCHAR *own = NULL;

    switch (error)
    {
    case ERROR_NO_NETWORK: /* linuxhelper.h's word for a helper that cannot be run */
        own = L"Linux Services could not start its helper.";
        break;
    case ERROR_SERVICE_SPECIFIC_ERROR:
        own = L"systemd, which runs the Linux services, reported a failure.";
        break;
    case ERROR_SERVICE_REQUEST_TIMEOUT:
    case ERROR_SEM_TIMEOUT:
        own = L"There was no answer in time. The change may still happen: press F5 to see the current status.";
        break;
    default:
        if (!FormatMessageW(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, NULL, error, 0, message,
                            ARRAYSIZE(message), NULL))
            own = L"Unknown error.";
    }
    _snwprintf(text, size, L"%s%s%s%lu: %s", what ? what : L"", what ? L"\n\n" : L"", L"Error ", error,
               own ? own : message);
    text[size - 1] = 0;
}

/* ---- starting, stopping and restarting, behind XP's "Service Control" ---- */

enum { COMMAND_START, COMMAND_STOP, COMMAND_RESTART, COMMANDS };
static const struct
{
    const WCHAR *verb, *menu, *hint, *doing, *failed;
} commands[COMMANDS] = {
    {L"start", L"&Start", L"Start this service", L"LunaticOS is attempting to start the following service...",
     L"Could not start the %s service."},
    {L"stop", L"St&op", L"Stop this service", L"LunaticOS is attempting to stop the following service...",
     L"Could not stop the %s service."},
    {L"restart", L"R&estart", L"Stop and start this service",
     L"LunaticOS is attempting to restart the following service...", L"Could not restart the %s service."},
};

struct job
{
    int command;
    WCHAR unit[256], name[256];
    HWND dialog;
    HANDLE thread;
    DWORD error;
};

static DWORD WINAPI job_thread(void *context)
{
    struct job *job = context;

    job->error = ask_helper(commands[job->command].verb, job->unit, NULL, 0, CHANGE_MS);
    PostMessageW(job->dialog, WM_APP, 0, 0);
    return 0;
}

static INT_PTR CALLBACK control_proc(HWND dialog, UINT message, WPARAM wp, LPARAM lp)
{
    struct job *job = (struct job *)GetWindowLongPtrW(dialog, DWLP_USER);

    (void)wp;
    switch (message)
    {
    case WM_INITDIALOG:
        job = (struct job *)lp;
        SetWindowLongPtrW(dialog, DWLP_USER, lp);
        SetDlgItemTextW(dialog, IDC_WHAT, commands[job->command].doing);
        SetDlgItemTextW(dialog, IDC_SERVICE, job->name);
        SendDlgItemMessageW(dialog, IDC_BAR, PBM_SETRANGE, 0, MAKELPARAM(0, 40));
        SendDlgItemMessageW(dialog, IDC_BAR, PBM_SETSTEP, 1, 0);
        SetTimer(dialog, 1, 250, NULL);
        job->dialog = dialog;
        if (!(job->thread = CreateThread(NULL, 0, job_thread, job, 0, NULL)))
        {
            job->error = GetLastError();
            EndDialog(dialog, 0);
        }
        return TRUE;
    case WM_TIMER:
        SendDlgItemMessageW(dialog, IDC_BAR, PBM_STEPIT, 0, 0);
        return TRUE;
    case WM_COMMAND: /* Escape and Enter: it ends by itself */
        return TRUE;
    case WM_APP:
        EndDialog(dialog, 0);
        return TRUE;
    }
    return FALSE;
}

/* COMMAND for a service; a Windows error. */
static DWORD control(HWND parent, int command, const struct service *service)
{
    struct job *job = allocate(sizeof(*job));
    DWORD error;

    if (!job) return ERROR_NOT_ENOUGH_MEMORY;
    job->command = command;
    lstrcpynW(job->unit, service->unit, ARRAYSIZE(job->unit));
    lstrcpynW(job->name, service->name, ARRAYSIZE(job->name));
    if (DialogBoxParamW(module, MAKEINTRESOURCEW(IDD_CONTROL), parent, control_proc, (LPARAM)job) == -1)
        job->error = GetLastError();
    /* The thread has posted its last message, or the dialog went without it. */
    if (job->thread)
    {
        WaitForSingleObject(job->thread, INFINITE);
        CloseHandle(job->thread);
    }
    error = job->error;
    release(job);
    return error;
}

/* ---- the data object: which node or row, for MMC and for the menu ---- */

struct data
{
    IDataObject IDataObject_iface;
    LONG ref;
    MMC_COOKIE cookie;
};

static HRESULT WINAPI data_QueryInterface(IDataObject *iface, REFIID id, void **out)
{
    *out = NULL;
    if (!IsEqualGUID(id, &IID_IUnknown) && !IsEqualGUID(id, &IID_IDataObject)) return E_NOINTERFACE;
    *out = iface;
    IDataObject_AddRef(iface);
    return S_OK;
}

static ULONG WINAPI data_AddRef(IDataObject *iface)
{
    return InterlockedIncrement(&((struct data *)iface)->ref);
}

static ULONG WINAPI data_Release(IDataObject *iface)
{
    ULONG ref = InterlockedDecrement(&((struct data *)iface)->ref);

    if (!ref) release(iface);
    return ref;
}

static HRESULT WINAPI data_GetData(IDataObject *iface, FORMATETC *format, STGMEDIUM *medium)
{
    (void)iface, (void)format, (void)medium;
    return DV_E_FORMATETC;
}

static HRESULT WINAPI data_GetDataHere(IDataObject *iface, FORMATETC *format, STGMEDIUM *medium)
{
    const void *bytes;
    IStream *stream;
    HRESULT hr;
    ULONG size;

    (void)iface;
    if (format->cfFormat == cf_node) bytes = &NODE_Services, size = sizeof(NODE_Services);
    else if (format->cfFormat == cf_sznode) bytes = node_text, size = sizeof(node_text);
    else if (format->cfFormat == cf_name) bytes = TITLE, size = sizeof(TITLE);
    else if (format->cfFormat == cf_class) bytes = &CLSID_Services, size = sizeof(CLSID_Services);
    else return DV_E_FORMATETC;
    if (medium->tymed != TYMED_HGLOBAL) return DV_E_TYMED;
    if (FAILED(hr = CreateStreamOnHGlobal(medium->hGlobal, FALSE, &stream))) return hr;
    hr = IStream_Write(stream, bytes, size, NULL);
    IStream_Release(stream);
    return hr;
}

static HRESULT WINAPI data_QueryGetData(IDataObject *iface, FORMATETC *format)
{
    (void)iface, (void)format;
    return DV_E_FORMATETC;
}

static HRESULT WINAPI data_GetCanonicalFormatEtc(IDataObject *iface, FORMATETC *in, FORMATETC *out)
{
    (void)iface, (void)in, (void)out;
    return E_NOTIMPL;
}

static HRESULT WINAPI data_SetData(IDataObject *iface, FORMATETC *format, STGMEDIUM *medium, BOOL own)
{
    (void)iface, (void)format, (void)medium, (void)own;
    return E_NOTIMPL;
}

static HRESULT WINAPI data_EnumFormatEtc(IDataObject *iface, DWORD direction, IEnumFORMATETC **out)
{
    (void)iface, (void)direction, (void)out;
    return E_NOTIMPL;
}

static HRESULT WINAPI data_DAdvise(IDataObject *iface, FORMATETC *format, DWORD flags, IAdviseSink *sink, DWORD *cookie)
{
    (void)iface, (void)format, (void)flags, (void)sink, (void)cookie;
    return OLE_E_ADVISENOTSUPPORTED;
}

static HRESULT WINAPI data_DUnadvise(IDataObject *iface, DWORD cookie)
{
    (void)iface, (void)cookie;
    return OLE_E_ADVISENOTSUPPORTED;
}

static HRESULT WINAPI data_EnumDAdvise(IDataObject *iface, IEnumSTATDATA **out)
{
    (void)iface, (void)out;
    return OLE_E_ADVISENOTSUPPORTED;
}

static IDataObjectVtbl data_vtbl = {
    data_QueryInterface, data_AddRef, data_Release, data_GetData, data_GetDataHere, data_QueryGetData,
    data_GetCanonicalFormatEtc, data_SetData, data_EnumFormatEtc, data_DAdvise, data_DUnadvise, data_EnumDAdvise,
};

static HRESULT new_data(MMC_COOKIE cookie, IDataObject **out)
{
    struct data *data = allocate(sizeof(*data));

    *out = NULL;
    if (!data) return E_OUTOFMEMORY;
    data->IDataObject_iface.lpVtbl = &data_vtbl;
    data->ref = 1;
    data->cookie = cookie;
    *out = &data->IDataObject_iface;
    return S_OK;
}

/* The cookie of one of our data objects: a row's index plus one, 0 for the node
 * and for everything else MMC passes (NULL and its special values too). */
static MMC_COOKIE cookie_of(IDataObject *object)
{
    if (!object || IS_SPECIAL_DATAOBJECT(object) || object->lpVtbl != &data_vtbl) return 0;
    return ((struct data *)object)->cookie;
}

/* ---- IComponent and IExtendContextMenu: the list ---- */

struct component
{
    IComponent IComponent_iface;
    IExtendContextMenu IExtendContextMenu_iface;
    LONG ref;
    IConsole *console;
    IHeaderCtrl *header;
    IResultData *result;
    struct list list;
    int selected; /* the selected row's index plus one, or 0 */
};

static struct component *from_component(IComponent *iface)
{
    return CONTAINING_RECORD(iface, struct component, IComponent_iface);
}

static struct component *from_menu(IExtendContextMenu *iface)
{
    return CONTAINING_RECORD(iface, struct component, IExtendContextMenu_iface);
}

static struct service *row_of(struct component *this, LPARAM cookie)
{
    return cookie >= 1 && cookie <= this->list.count ? &this->list.rows[cookie - 1] : NULL;
}

static void show_error(struct component *this, DWORD error, const WCHAR *what)
{
    WCHAR text[1024];
    int button;

    error_text(error, what, text, ARRAYSIZE(text));
    IConsole_MessageBox(this->console, text, TITLE, MB_OK | MB_ICONERROR, &button);
}

/* Help and Support, on its page about this (helpctr.c). */
static void open_help(void)
{
    ShellExecuteW(NULL, NULL, L"C:\\windows\\system32\\helpctr.exe", L"linux_services", NULL, SW_SHOWNORMAL);
}

static BOOL same_rows(const struct list *a, const struct list *b)
{
    if (a->count != b->count) return FALSE;
    for (int i = 0; i < a->count; i++)
        if (lstrcmpW(a->rows[i].unit, b->rows[i].unit)) return FALSE;
    return TRUE;
}

/* The row for the unit that OLD had selected, or the one now in its place. */
static int selected_again(const struct list *old, int selected, const struct list *new)
{
    if (!selected || selected > old->count) return 0;
    for (int i = 0; i < new->count; i++)
        if (!lstrcmpW(new->rows[i].unit, old->rows[selected - 1].unit)) return i + 1;
    return min(selected, new->count);
}

/* Asks for the services and shows them; the old ones stay if there is no answer.
 * With the same services as before the rows stay too, and with them the
 * selection and the scroll position. */
static void load(struct component *this)
{
    struct list old, new;
    int selected;
    HRESULTITEM id;
    DWORD error;

    if (!this->result) return;
    if ((error = load_list(&new)))
    {
        show_error(this, error, L"The Linux services could not be listed.");
        return;
    }
    old = this->list;
    if (old.count && same_rows(&old, &new))
    {
        this->list = new;
        for (int i = 0; i < new.count; i++)
            if (SUCCEEDED(IResultData_FindItemByLParam(this->result, i + 1, &id)))
                IResultData_UpdateItem(this->result, id);
        free_list(&old);
        return;
    }
    selected = selected_again(&old, this->selected, &new);
    /* MMC asks for a row's texts until the row is gone. */
    IResultData_DeleteAllRsltItems(this->result);
    this->list = new;
    this->selected = 0;
    free_list(&old);
    for (int i = 0; i < new.count; i++)
    {
        RESULTDATAITEM item = {.mask = RDI_STR | RDI_IMAGE | RDI_PARAM, .str = MMC_CALLBACK, .lParam = i + 1};
        IResultData_InsertItem(this->result, &item);
    }
    /* With nothing selected MMC would take Refresh away. */
    if (selected && SUCCEEDED(IResultData_FindItemByLParam(this->result, selected, &id)))
        IResultData_ModifyItemState(this->result, 0, id, LVIS_SELECTED | LVIS_FOCUSED, 0);
}

static HRESULT WINAPI component_QueryInterface(IComponent *iface, REFIID id, void **out)
{
    struct component *this = from_component(iface);

    *out = NULL;
    if (IsEqualGUID(id, &IID_IUnknown) || IsEqualGUID(id, &IID_Comp)) *out = &this->IComponent_iface;
    else if (IsEqualGUID(id, &IID_Menu)) *out = &this->IExtendContextMenu_iface;
    else return E_NOINTERFACE;
    IComponent_AddRef(iface);
    return S_OK;
}

static ULONG WINAPI component_AddRef(IComponent *iface)
{
    return InterlockedIncrement(&from_component(iface)->ref);
}

static ULONG WINAPI component_Release(IComponent *iface)
{
    struct component *this = from_component(iface);
    ULONG ref = InterlockedDecrement(&this->ref);

    if (!ref)
    {
        free_list(&this->list);
        release(this);
    }
    return ref;
}

static HRESULT WINAPI component_Initialize(IComponent *iface, IConsole *console)
{
    struct component *this = from_component(iface);
    HRESULT hr;

    this->console = console;
    IConsole_AddRef(console);
    if (FAILED(hr = IConsole_QueryInterface(console, &IID_Header, (void **)&this->header))) return hr;
    IConsole_SetHeader(console, this->header);
    return IConsole_QueryInterface(console, &IID_Result, (void **)&this->result);
}

static void add_images(IImageList *images)
{
    HICON icon = LoadImageW(module, MAKEINTRESOURCEW(IDI_SERVICE), IMAGE_ICON, 16, 16, 0);
    HICON large = LoadImageW(module, MAKEINTRESOURCEW(IDI_SERVICE), IMAGE_ICON, 32, 32, 0);

    /* Both sizes first: MMC refuses one alone for an index that has none yet. */
    if (large) IImageList_ImageListSetIcon(images, (LONG_PTR *)large, 0);
    if (icon) IImageList_ImageListSetIcon(images, (LONG_PTR *)icon, ILSI_SMALL_ICON(0));
    if (icon) DestroyIcon(icon);
    if (large) DestroyIcon(large);
}

static HRESULT WINAPI component_Notify(IComponent *iface, IDataObject *object, MMC_NOTIFY_TYPE event, LPARAM arg,
                                       LPARAM param)
{
    struct component *this = from_component(iface);
    IConsoleVerb *verbs;

    (void)param;
    switch (event)
    {
    case MMCN_SHOW:
        if (!arg) return S_OK;
        /* MMC takes the columns away with the view. */
        IHeaderCtrl_InsertColumn(this->header, 0, L"Name", LVCFMT_LEFT, 160);
        IHeaderCtrl_InsertColumn(this->header, 1, L"Description", LVCFMT_LEFT, 300);
        IHeaderCtrl_InsertColumn(this->header, 2, L"Status", LVCFMT_LEFT, 80);
        /* It has taken the rows away too. */
        free_list(&this->list);
        this->selected = 0;
        load(this);
        return S_OK;
    case MMCN_ADD_IMAGES:
        add_images((IImageList *)arg);
        return S_OK;
    case MMCN_SELECT:
        if (!LOWORD(arg)) this->selected = HIWORD(arg) ? cookie_of(object) : 0;
        if (HIWORD(arg) && SUCCEEDED(IConsole_QueryConsoleVerb(this->console, &verbs)))
        {
            IConsoleVerb_SetVerbState(verbs, MMC_VERB_REFRESH, ENABLED, TRUE);
            IConsoleVerb_Release(verbs);
        }
        return S_OK;
    case MMCN_REFRESH:
        load(this);
        return S_OK;
    case MMCN_CONTEXTHELP: /* F1, and Help in a menu */
    case MMCN_SNAPINHELP:
        open_help();
        return S_OK;
    default:
        return S_FALSE;
    }
}

static HRESULT WINAPI component_Destroy(IComponent *iface, MMC_COOKIE cookie)
{
    struct component *this = from_component(iface);

    (void)cookie;
    if (this->result) IResultData_Release(this->result);
    if (this->console) IConsole_SetHeader(this->console, NULL);
    if (this->header) IHeaderCtrl_Release(this->header);
    if (this->console) IConsole_Release(this->console);
    this->result = NULL;
    this->header = NULL;
    this->console = NULL;
    return S_OK;
}

static HRESULT WINAPI component_QueryDataObject(IComponent *iface, MMC_COOKIE cookie, DATA_OBJECT_TYPES type,
                                                IDataObject **out)
{
    (void)iface;
    return new_data(type == CCT_RESULT ? cookie : 0, out);
}

static HRESULT WINAPI component_GetResultViewType(IComponent *iface, MMC_COOKIE cookie, LPOLESTR *type, LONG *options)
{
    (void)iface, (void)cookie;
    *type = NULL;
    *options = MMC_VIEW_OPTIONS_NONE;
    return S_FALSE; /* the standard list */
}

static HRESULT WINAPI component_GetDisplayInfo(IComponent *iface, RESULTDATAITEM *item)
{
    const struct service *row;

    if (item->mask & RDI_IMAGE) item->nImage = 0;
    if (!(item->mask & RDI_STR)) return S_OK;
    item->str = (WCHAR *)L"";
    if (item->bScopeItem) item->str = (WCHAR *)TITLE;
    else if ((row = row_of(from_component(iface), item->lParam)))
        item->str = (WCHAR *)(item->nCol == 0 ? row->name : item->nCol == 1 ? row->description : row->status);
    return S_OK;
}

static HRESULT WINAPI component_CompareObjects(IComponent *iface, IDataObject *a, IDataObject *b)
{
    (void)iface;
    return cookie_of(a) == cookie_of(b) ? S_OK : S_FALSE;
}

static IComponentVtbl component_vtbl = {
    component_QueryInterface, component_AddRef, component_Release, component_Initialize, component_Notify,
    component_Destroy, component_QueryDataObject, component_GetResultViewType, component_GetDisplayInfo,
    component_CompareObjects,
};

static HRESULT WINAPI menu_QueryInterface(IExtendContextMenu *iface, REFIID id, void **out)
{
    return component_QueryInterface(&from_menu(iface)->IComponent_iface, id, out);
}

static ULONG WINAPI menu_AddRef(IExtendContextMenu *iface)
{
    return component_AddRef(&from_menu(iface)->IComponent_iface);
}

static ULONG WINAPI menu_Release(IExtendContextMenu *iface)
{
    return component_Release(&from_menu(iface)->IComponent_iface);
}

static BOOL can(const struct service *row, int command)
{
    if (!row->changeable || row->busy) return FALSE;
    return command == COMMAND_START ? !row->active : row->active;
}

static HRESULT WINAPI menu_AddMenuItems(IExtendContextMenu *iface, IDataObject *object, IContextMenuCallback *callback,
                                        LONG *allowed)
{
    const struct service *row = row_of(from_menu(iface), cookie_of(object));

    if (!row || !(*allowed & CCM_INSERTIONALLOWED_TOP)) return S_OK;
    for (int i = 0; i < COMMANDS; i++)
    {
        CONTEXTMENUITEM item = {.strName = (WCHAR *)commands[i].menu, .strStatusBarText = (WCHAR *)commands[i].hint,
                                .lCommandID = i, .lInsertionPointID = CCM_INSERTIONPOINTID_PRIMARY_TOP,
                                .fFlags = can(row, i) ? MF_ENABLED : MF_GRAYED};
        IContextMenuCallback_AddItem(callback, &item);
    }
    return S_OK;
}

static HRESULT WINAPI menu_Command(IExtendContextMenu *iface, LONG command, IDataObject *object)
{
    struct component *this = from_menu(iface);
    const struct service *row = row_of(this, cookie_of(object));
    WCHAR what[320];
    HWND window = NULL;
    DWORD error;

    /* The list may have changed since the menu opened. */
    if (!row || command < 0 || command >= COMMANDS || !can(row, command)) return S_OK;
    _snwprintf(what, ARRAYSIZE(what), commands[command].failed, row->name);
    what[ARRAYSIZE(what) - 1] = 0;
    IExtendContextMenu_AddRef(iface);
    IConsole_GetMainWindow(this->console, &window);
    error = control(window, command, row);
    if (this->console) /* MMC has not gone meanwhile */
    {
        /* Not for a user who cancelled the permission prompt. */
        if (error && error != ERROR_CANCELLED) show_error(this, error, what);
        load(this);
    }
    IExtendContextMenu_Release(iface);
    return S_OK;
}

static IExtendContextMenuVtbl menu_vtbl = {
    menu_QueryInterface, menu_AddRef, menu_Release, menu_AddMenuItems, menu_Command,
};

/* ---- IComponentData: the tree, which has the one node ---- */

struct tree
{
    IComponentData IComponentData_iface;
    LONG ref;
};

static HRESULT WINAPI tree_QueryInterface(IComponentData *iface, REFIID id, void **out)
{
    *out = NULL;
    if (!IsEqualGUID(id, &IID_IUnknown) && !IsEqualGUID(id, &IID_Data)) return E_NOINTERFACE;
    *out = iface;
    IComponentData_AddRef(iface);
    return S_OK;
}

static ULONG WINAPI tree_AddRef(IComponentData *iface)
{
    return InterlockedIncrement(&((struct tree *)iface)->ref);
}

static ULONG WINAPI tree_Release(IComponentData *iface)
{
    ULONG ref = InterlockedDecrement(&((struct tree *)iface)->ref);

    if (!ref) release(iface);
    return ref;
}

static HRESULT WINAPI tree_Initialize(IComponentData *iface, IUnknown *console)
{
    (void)iface, (void)console;
    return S_OK;
}

static HRESULT WINAPI tree_CreateComponent(IComponentData *iface, IComponent **out)
{
    struct component *this = allocate(sizeof(*this));

    (void)iface;
    *out = NULL;
    if (!this) return E_OUTOFMEMORY;
    this->IComponent_iface.lpVtbl = &component_vtbl;
    this->IExtendContextMenu_iface.lpVtbl = &menu_vtbl;
    this->ref = 1;
    *out = &this->IComponent_iface;
    return S_OK;
}

static HRESULT WINAPI tree_Notify(IComponentData *iface, IDataObject *object, MMC_NOTIFY_TYPE event, LPARAM arg,
                                  LPARAM param)
{
    (void)iface, (void)object, (void)event, (void)arg, (void)param;
    return S_FALSE;
}

static HRESULT WINAPI tree_Destroy(IComponentData *iface)
{
    (void)iface;
    return S_OK;
}

static HRESULT WINAPI tree_QueryDataObject(IComponentData *iface, MMC_COOKIE cookie, DATA_OBJECT_TYPES type,
                                           IDataObject **out)
{
    (void)iface, (void)cookie, (void)type;
    return new_data(0, out);
}

static HRESULT WINAPI tree_GetDisplayInfo(IComponentData *iface, SCOPEDATAITEM *item)
{
    (void)iface;
    if (item->mask & SDI_STR) item->displayname = (WCHAR *)TITLE;
    return S_OK;
}

static HRESULT WINAPI tree_CompareObjects(IComponentData *iface, IDataObject *a, IDataObject *b)
{
    (void)iface;
    return cookie_of(a) == cookie_of(b) ? S_OK : S_FALSE;
}

static IComponentDataVtbl tree_vtbl = {
    tree_QueryInterface, tree_AddRef, tree_Release, tree_Initialize, tree_CreateComponent, tree_Notify, tree_Destroy,
    tree_QueryDataObject, tree_GetDisplayInfo, tree_CompareObjects,
};

/* ---- ISnapinAbout: the node's picture, and the words of Add/Remove Snap-in ---- */

static HRESULT WINAPI about_QueryInterface(ISnapinAbout *iface, REFIID id, void **out)
{
    *out = NULL;
    if (!IsEqualGUID(id, &IID_IUnknown) && !IsEqualGUID(id, &IID_About)) return E_NOINTERFACE;
    *out = iface;
    return S_OK;
}

static ULONG WINAPI about_AddRef(ISnapinAbout *iface)
{
    (void)iface;
    return 2;
}

static ULONG WINAPI about_Release(ISnapinAbout *iface)
{
    (void)iface;
    return 1;
}

static HRESULT copy_text(const WCHAR *text, LPOLESTR *out)
{
    size_t size = (wcslen(text) + 1) * sizeof(WCHAR);

    if (!(*out = CoTaskMemAlloc(size))) return E_OUTOFMEMORY;
    memcpy(*out, text, size);
    return S_OK;
}

static HRESULT WINAPI about_GetSnapinDescription(ISnapinAbout *iface, LPOLESTR *out)
{
    (void)iface;
    return copy_text(L"Starts and stops the services of the Linux system that LunaticOS runs on.", out);
}

static HRESULT WINAPI about_GetProvider(ISnapinAbout *iface, LPOLESTR *out)
{
    (void)iface;
    return copy_text(L"LunaticOS", out);
}

static HRESULT WINAPI about_GetSnapinVersion(ISnapinAbout *iface, LPOLESTR *out)
{
    (void)iface;
    return copy_text(L"1.0", out);
}

static HRESULT WINAPI about_GetSnapinImage(ISnapinAbout *iface, HICON *out)
{
    (void)iface;
    *out = LoadImageW(module, MAKEINTRESOURCEW(IDI_SERVICE), IMAGE_ICON, 32, 32, 0);
    return *out ? S_OK : E_FAIL;
}

/* The icon on MASK, the color that MMC makes transparent. */
static HBITMAP icon_bitmap(int size, COLORREF mask)
{
    HICON icon = LoadImageW(module, MAKEINTRESOURCEW(IDI_SERVICE), IMAGE_ICON, size, size, 0);
    HDC screen = GetDC(NULL), dc = CreateCompatibleDC(screen);
    HBITMAP bitmap = CreateCompatibleBitmap(screen, size, size);
    HGDIOBJ old = SelectObject(dc, bitmap);
    HBRUSH brush = CreateSolidBrush(mask);
    RECT all = {0, 0, size, size};

    FillRect(dc, &all, brush);
    if (icon) DrawIconEx(dc, 0, 0, icon, size, size, 0, NULL, DI_NORMAL);
    SelectObject(dc, old);
    DeleteObject(brush);
    DeleteDC(dc);
    ReleaseDC(NULL, screen);
    if (icon) DestroyIcon(icon);
    return bitmap;
}

static HRESULT WINAPI about_GetStaticFolderImage(ISnapinAbout *iface, HBITMAP *image, HBITMAP *open, HBITMAP *large,
                                                 COLORREF *mask)
{
    (void)iface;
    /* The tree's white: what the icon's soft edges are blended with. */
    *mask = RGB(255, 255, 255);
    *image = icon_bitmap(16, *mask);
    *open = icon_bitmap(16, *mask);
    *large = icon_bitmap(32, *mask);
    return S_OK;
}

static ISnapinAboutVtbl about_vtbl = {
    about_QueryInterface, about_AddRef, about_Release, about_GetSnapinDescription, about_GetProvider,
    about_GetSnapinVersion, about_GetSnapinImage, about_GetStaticFolderImage,
};
static ISnapinAbout about = {&about_vtbl};

/* ---- the class factories ---- */

static HRESULT WINAPI factory_QueryInterface(IClassFactory *iface, REFIID id, void **out)
{
    *out = NULL;
    if (!IsEqualGUID(id, &IID_IUnknown) && !IsEqualGUID(id, &IID_IClassFactory)) return E_NOINTERFACE;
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

static HRESULT WINAPI services_CreateInstance(IClassFactory *iface, IUnknown *outer, REFIID id, void **out)
{
    struct tree *this;
    HRESULT hr;

    (void)iface;
    *out = NULL;
    if (outer) return CLASS_E_NOAGGREGATION;
    if (!(this = allocate(sizeof(*this)))) return E_OUTOFMEMORY;
    this->IComponentData_iface.lpVtbl = &tree_vtbl;
    this->ref = 1;
    cf_node = RegisterClipboardFormatW(CCF_NODETYPE);
    cf_sznode = RegisterClipboardFormatW(CCF_SZNODETYPE);
    cf_name = RegisterClipboardFormatW(CCF_DISPLAY_NAME);
    cf_class = RegisterClipboardFormatW(CCF_SNAPIN_CLASSID);
    hr = IComponentData_QueryInterface(&this->IComponentData_iface, id, out);
    IComponentData_Release(&this->IComponentData_iface);
    return hr;
}

static HRESULT WINAPI about_CreateInstance(IClassFactory *iface, IUnknown *outer, REFIID id, void **out)
{
    (void)iface;
    *out = NULL;
    if (outer) return CLASS_E_NOAGGREGATION;
    return ISnapinAbout_QueryInterface(&about, id, out);
}

static HRESULT WINAPI factory_LockServer(IClassFactory *iface, BOOL lock)
{
    (void)iface, (void)lock;
    return S_OK;
}

static IClassFactoryVtbl services_vtbl = {
    factory_QueryInterface, factory_AddRef, factory_Release, services_CreateInstance, factory_LockServer,
};
static IClassFactoryVtbl about_factory_vtbl = {
    factory_QueryInterface, factory_AddRef, factory_Release, about_CreateInstance, factory_LockServer,
};
static IClassFactory services_factory = {&services_vtbl}, about_factory = {&about_factory_vtbl};

HRESULT WINAPI DllGetClassObject(REFCLSID class, REFIID id, void **out)
{
    *out = NULL;
    if (IsEqualGUID(class, &CLSID_Services)) return IClassFactory_QueryInterface(&services_factory, id, out);
    if (IsEqualGUID(class, &CLSID_About)) return IClassFactory_QueryInterface(&about_factory, id, out);
    return CLASS_E_CLASSNOTAVAILABLE;
}

HRESULT WINAPI DllCanUnloadNow(void)
{
    return S_FALSE;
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
