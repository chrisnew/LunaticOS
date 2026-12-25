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
 * runs systemctl; what a service wrote comes from "linux-events"
 * (session/linux-events.c), which reads the journal for members of the group
 * systemd-journal. A change asks for an administrator's password there, in the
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
#define LOG_HELPER L"linux-events"
/* The helper's own limits are 30 s and 400 s. */
#define LIST_MS 40000
#define CHANGE_MS 420000

#define GUID_OF(name, l, w1, w2, ...) static const GUID name = {l, w1, w2, {__VA_ARGS__}}
GUID_OF(IID_Data,    0x955ab28a, 0x5218, 0x11d0, 0xa9, 0x85, 0x00, 0xc0, 0x4f, 0xd8, 0xd5, 0x65);
GUID_OF(IID_Comp,    0x43136eb2, 0xd36c, 0x11cf, 0xad, 0xbc, 0x00, 0xaa, 0x00, 0xa8, 0x00, 0x33);
GUID_OF(IID_Header,  0x43136eb3, 0xd36c, 0x11cf, 0xad, 0xbc, 0x00, 0xaa, 0x00, 0xa8, 0x00, 0x33);
GUID_OF(IID_Result,  0x31da5fa0, 0xe0eb, 0x11cf, 0x9f, 0x21, 0x00, 0xaa, 0x00, 0x3c, 0xa9, 0xf6);
GUID_OF(IID_Menu,    0x4f3b7a4f, 0xcfac, 0x11cf, 0xb8, 0xe3, 0x00, 0xc0, 0x4f, 0xd8, 0xd5, 0xb0);
GUID_OF(IID_Sheet,   0x85de64dc, 0xef21, 0x11cf, 0xa2, 0x85, 0x00, 0xc0, 0x4f, 0xd8, 0xdb, 0xe6);
GUID_OF(IID_Bar,     0x49506520, 0x6f40, 0x11d0, 0xa9, 0x8b, 0x00, 0xc0, 0x4f, 0xd8, 0xd5, 0x65);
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

/* The activation context of our manifest, or INVALID_HANDLE_VALUE. */
static HANDLE theme_context(void)
{
    static HANDLE context;
    WCHAR path[MAX_PATH];
    ACTCTXW actctx = {.cbSize = sizeof(actctx), .dwFlags = ACTCTX_FLAG_HMODULE_VALID | ACTCTX_FLAG_RESOURCE_NAME_VALID,
                      .lpSource = path, .lpResourceName = MAKEINTRESOURCEW(IDM_THEME), .hModule = module};
    HANDLE made;

    if (context) return context;
    if (!GetModuleFileNameW(module, path, MAX_PATH)) return INVALID_HANDLE_VALUE;
    made = CreateActCtxW(&actctx);
    /* The Properties windows have threads of their own. */
    if (InterlockedCompareExchangePointer(&context, made, NULL) && made != INVALID_HANDLE_VALUE) ReleaseActCtx(made);
    return context;
}

/* ---- the services ---- */

struct service
{
    const WCHAR *unit, *name, *description, *status, *startup; /* unit: with .service; name: without */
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

static const WCHAR *startup_text(const WCHAR *startup)
{
    return lstrcmpW(startup, L"auto") ? L"Manual" : L"Automatic";
}

static BOOL is_busy(const WCHAR *active)
{
    return !lstrcmpW(active, L"activating") || !lstrcmpW(active, L"deactivating") || !lstrcmpW(active, L"reloading");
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
        row->startup = startup_text(next_field(&line));
        row->description = line;
        if (!*row->unit) continue;
        name = list->names + (row->unit - list->text);
        wcscpy(name, row->unit);
        if ((dot = wcsrchr(name, '.'))) *dot = 0;
        row->name = name;
        row->status = status_text(active, sub);
        row->active = !lstrcmpW(active, L"active");
        row->busy = is_busy(active);
        list->count++;
    }
    return 0;

failed:
    free_list(list);
    return ERROR_NOT_ENOUGH_MEMORY;
}

/* Whether the helper is there: a missing one would only be noticed by its silence. */
static BOOL have_helper(const WCHAR *name)
{
    WCHAR path[MAX_PATH], *slash;
    DWORD size = GetModuleFileNameW(module, path, MAX_PATH);

    if (!size || size + wcslen(name) >= MAX_PATH || !(slash = wcsrchr(path, '\\'))) return FALSE;
    wcscpy(slash + 1, name);
    return GetFileAttributesW(path) != INVALID_FILE_ATTRIBUTES;
}

/* VERB of the helper NAME, for UNIT if there is one. Returns a Windows error. */
static DWORD ask_helper(const WCHAR *name, const WCHAR *verb, const WCHAR *unit, char *reply, size_t size, DWORD ms)
{
    struct request *request;
    DWORD error;

    if (!have_helper(name)) return ERROR_NO_NETWORK;
    if (!(request = allocate(sizeof(*request)))) return ERROR_NOT_ENOUGH_MEMORY;
    add_line(request, "op", verb);
    add_line(request, "unit", unit);
    error = run_helper_for(module, name, request, reply, size, ms);
    release(request);
    return error;
}

static DWORD load_list(struct list *list)
{
    HCURSOR old = SetCursor(LoadCursorW(NULL, (const WCHAR *)IDC_WAIT));
    char *reply = allocate(ANSWER_BYTES);
    DWORD error = ERROR_NOT_ENOUGH_MEMORY;

    memset(list, 0, sizeof(*list));
    if (reply && !(error = ask_helper(HELPER, L"list", NULL, reply, ANSWER_BYTES, LIST_MS))) error = parse_list(reply, list);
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

    job->error = ask_helper(HELPER, commands[job->command].verb, job->unit, NULL, 0, CHANGE_MS);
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
static DWORD control(HWND parent, int command, const WCHAR *unit, const WCHAR *name)
{
    struct job *job = allocate(sizeof(*job));
    ULONG_PTR cookie;
    BOOL themed;
    DWORD error;

    if (!job) return ERROR_NOT_ENOUGH_MEMORY;
    job->command = command;
    lstrcpynW(job->unit, unit, ARRAYSIZE(job->unit));
    lstrcpynW(job->name, name, ARRAYSIZE(job->name));
    themed = theme_context() != INVALID_HANDLE_VALUE && ActivateActCtx(theme_context(), &cookie);
    if (DialogBoxParamW(module, MAKEINTRESOURCEW(IDD_CONTROL), parent, control_proc, (LPARAM)job) == -1)
        job->error = GetLastError();
    if (themed) DeactivateActCtx(0, cookie);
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
    WCHAR unit[256]; /* the row's service, or empty for the node: the rows' cookies change with the list */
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
    const struct data *data = (const struct data *)iface;
    const void *bytes;
    IStream *stream;
    HRESULT hr;
    ULONG size;

    if (format->cfFormat == cf_node) bytes = &NODE_Services, size = sizeof(NODE_Services);
    else if (format->cfFormat == cf_sznode) bytes = node_text, size = sizeof(node_text);
    else if (format->cfFormat == cf_name && *data->unit) bytes = data->unit, size = (wcslen(data->unit) + 1) * sizeof(WCHAR);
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

static HRESULT new_data(const WCHAR *unit, IDataObject **out)
{
    struct data *data = allocate(sizeof(*data));

    *out = NULL;
    if (!data) return E_OUTOFMEMORY;
    data->IDataObject_iface.lpVtbl = &data_vtbl;
    data->ref = 1;
    lstrcpynW(data->unit, unit, ARRAYSIZE(data->unit));
    *out = &data->IDataObject_iface;
    return S_OK;
}

/* The service of one of our data objects: empty for the node and for everything
 * else MMC passes (NULL and its special values too). */
static const WCHAR *unit_of(IDataObject *object)
{
    if (!object || IS_SPECIAL_DATAOBJECT(object) || object->lpVtbl != &data_vtbl) return L"";
    return ((struct data *)object)->unit;
}

/* ---- the list: IComponent, and what extends its menu, toolbar and Properties ---- */

struct component
{
    IComponent IComponent_iface;
    IExtendContextMenu IExtendContextMenu_iface;
    IExtendControlbar IExtendControlbar_iface;
    IExtendPropertySheet IExtendPropertySheet_iface;
    LONG ref;
    HWND window; /* for LOAD_AGAIN from the Properties windows, which have threads of their own */
    IConsole *console;
    IControlbar *controlbar;
    IToolbar *toolbar;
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

static struct component *from_bar(IExtendControlbar *iface)
{
    return CONTAINING_RECORD(iface, struct component, IExtendControlbar_iface);
}

static struct component *from_sheet(IExtendPropertySheet *iface)
{
    return CONTAINING_RECORD(iface, struct component, IExtendPropertySheet_iface);
}

/* A row's cookie is its index plus one. */
static struct service *row_of(struct component *this, LPARAM cookie)
{
    return cookie >= 1 && cookie <= this->list.count ? &this->list.rows[cookie - 1] : NULL;
}

/* The cookie of a data object's row in today's list, or 0. */
static int cookie_of(struct component *this, IDataObject *object)
{
    const WCHAR *unit = unit_of(object);

    for (int i = 0; *unit && i < this->list.count; i++)
        if (!lstrcmpW(this->list.rows[i].unit, unit)) return i + 1;
    return 0;
}

static BOOL can(const struct service *row, int command)
{
    if (!row || !row->changeable || row->busy) return FALSE;
    return command == COMMAND_START ? !row->active : row->active;
}

static void set_buttons(struct component *this)
{
    for (int i = 0; this->toolbar && i < COMMANDS; i++)
        IToolbar_SetButtonState(this->toolbar, i, ENABLED, can(row_of(this, this->selected), i));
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
        set_buttons(this);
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
    set_buttons(this);
}

#define LOAD_AGAIN WM_APP

static LRESULT CALLBACK window_proc(HWND window, UINT message, WPARAM wp, LPARAM lp)
{
    struct component *this = (struct component *)GetWindowLongPtrW(window, GWLP_USERDATA);

    if (message != LOAD_AGAIN || !this) return DefWindowProcW(window, message, wp, lp);
    load(this);
    return 0;
}

static void make_window(struct component *this)
{
    WNDCLASSW class = {.lpfnWndProc = window_proc, .hInstance = module, .lpszClassName = L"LunaticServices"};

    RegisterClassW(&class);
    if ((this->window = CreateWindowExW(0, class.lpszClassName, NULL, 0, 0, 0, 0, 0, HWND_MESSAGE, NULL, module, NULL)))
        SetWindowLongPtrW(this->window, GWLP_USERDATA, (LONG_PTR)this);
}

static HRESULT WINAPI component_QueryInterface(IComponent *iface, REFIID id, void **out)
{
    struct component *this = from_component(iface);

    *out = NULL;
    if (IsEqualGUID(id, &IID_IUnknown) || IsEqualGUID(id, &IID_Comp)) *out = &this->IComponent_iface;
    else if (IsEqualGUID(id, &IID_Menu)) *out = &this->IExtendContextMenu_iface;
    else if (IsEqualGUID(id, &IID_Bar)) *out = &this->IExtendControlbar_iface;
    else if (IsEqualGUID(id, &IID_Sheet)) *out = &this->IExtendPropertySheet_iface;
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
    make_window(this);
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
        IHeaderCtrl_InsertColumn(this->header, 0, L"Name", LVCFMT_LEFT, 150);
        IHeaderCtrl_InsertColumn(this->header, 1, L"Description", LVCFMT_LEFT, 255);
        IHeaderCtrl_InsertColumn(this->header, 2, L"Status", LVCFMT_LEFT, 75);
        IHeaderCtrl_InsertColumn(this->header, 3, L"Startup Type", LVCFMT_LEFT, 85);
        /* It has taken the rows away too. */
        free_list(&this->list);
        this->selected = 0;
        load(this);
        return S_OK;
    case MMCN_ADD_IMAGES:
        add_images((IImageList *)arg);
        return S_OK;
    case MMCN_SELECT:
        if (!LOWORD(arg)) this->selected = HIWORD(arg) ? cookie_of(this, object) : 0;
        if (HIWORD(arg) && SUCCEEDED(IConsole_QueryConsoleVerb(this->console, &verbs)))
        {
            IConsoleVerb_SetVerbState(verbs, MMC_VERB_REFRESH, ENABLED, TRUE);
            if (*unit_of(object))
            {
                IConsoleVerb_SetVerbState(verbs, MMC_VERB_PROPERTIES, ENABLED, TRUE);
                IConsoleVerb_SetDefaultVerb(verbs, MMC_VERB_PROPERTIES); /* a double click */
            }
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
    if (this->window) DestroyWindow(this->window);
    this->window = NULL;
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
    const struct service *row = type == CCT_RESULT ? row_of(from_component(iface), cookie) : NULL;

    return new_data(row ? row->unit : L"", out);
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
        item->str = (WCHAR *)(item->nCol == 0 ? row->name : item->nCol == 1 ? row->description :
                              item->nCol == 2 ? row->status : row->startup);
    return S_OK;
}

static HRESULT WINAPI component_CompareObjects(IComponent *iface, IDataObject *a, IDataObject *b)
{
    (void)iface;
    return lstrcmpW(unit_of(a), unit_of(b)) ? S_FALSE : S_OK;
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

static HRESULT WINAPI menu_AddMenuItems(IExtendContextMenu *iface, IDataObject *object, IContextMenuCallback *callback,
                                        LONG *allowed)
{
    struct component *this = from_menu(iface);
    const struct service *row = row_of(this, cookie_of(this, object));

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

/* COMMAND for the service of OBJECT, from the menu or the toolbar. */
static void run_command(struct component *this, int command, IDataObject *object)
{
    const struct service *row = row_of(this, cookie_of(this, object));
    WCHAR what[320];
    HWND window = NULL;
    DWORD error;

    /* The list may have changed since the menu opened. */
    if (command < 0 || command >= COMMANDS || !can(row, command)) return;
    _snwprintf(what, ARRAYSIZE(what), commands[command].failed, row->name);
    what[ARRAYSIZE(what) - 1] = 0;
    IComponent_AddRef(&this->IComponent_iface);
    IConsole_GetMainWindow(this->console, &window);
    error = control(window, command, row->unit, row->name);
    if (this->console) /* MMC has not gone meanwhile */
    {
        /* Not for a user who cancelled the permission prompt. */
        if (error && error != ERROR_CANCELLED) show_error(this, error, what);
        load(this);
    }
    IComponent_Release(&this->IComponent_iface);
}

static HRESULT WINAPI menu_Command(IExtendContextMenu *iface, LONG command, IDataObject *object)
{
    run_command(from_menu(iface), command, object);
    return S_OK;
}

static IExtendContextMenuVtbl menu_vtbl = {
    menu_QueryInterface, menu_AddRef, menu_Release, menu_AddMenuItems, menu_Command,
};

/* ---- the toolbar: Start, Stop and Restart, as in XP's Services ---- */

/* Three pictures of 16x16 on MASK: a triangle, a square, and both. */
static HBITMAP button_bitmap(COLORREF mask)
{
    static const POINT start[] = {{5, 3}, {5, 12}, {10, 8}, {10, 7}}, restart[] = {{41, 3}, {41, 12}, {46, 8}, {46, 7}};
    HDC screen = GetDC(NULL), dc = CreateCompatibleDC(screen);
    HBITMAP bitmap = CreateCompatibleBitmap(screen, 48, 16);
    HGDIOBJ old = SelectObject(dc, bitmap);
    HBRUSH brush = CreateSolidBrush(mask);
    RECT all = {0, 0, 48, 16}, stop = {20, 4, 28, 12}, stop_small = {34, 4, 39, 12};

    FillRect(dc, &all, brush);
    DeleteObject(brush);
    SelectObject(dc, GetStockObject(BLACK_BRUSH));
    SelectObject(dc, GetStockObject(BLACK_PEN));
    Polygon(dc, start, ARRAYSIZE(start));
    Polygon(dc, restart, ARRAYSIZE(restart));
    FillRect(dc, &stop, GetStockObject(BLACK_BRUSH));
    FillRect(dc, &stop_small, GetStockObject(BLACK_BRUSH));
    SelectObject(dc, old);
    DeleteDC(dc);
    ReleaseDC(NULL, screen);
    return bitmap;
}

static HRESULT WINAPI bar_QueryInterface(IExtendControlbar *iface, REFIID id, void **out)
{
    return component_QueryInterface(&from_bar(iface)->IComponent_iface, id, out);
}

static ULONG WINAPI bar_AddRef(IExtendControlbar *iface)
{
    return component_AddRef(&from_bar(iface)->IComponent_iface);
}

static ULONG WINAPI bar_Release(IExtendControlbar *iface)
{
    return component_Release(&from_bar(iface)->IComponent_iface);
}

/* MMC gives its toolbars here, and takes them back with NULL. */
static HRESULT WINAPI bar_SetControlbar(IExtendControlbar *iface, IControlbar *controlbar)
{
    static const WCHAR *const names[COMMANDS] = {L"Start Service", L"Stop Service", L"Restart Service"};
    struct component *this = from_bar(iface);
    const COLORREF mask = RGB(255, 0, 255);
    HBITMAP bitmap;
    HRESULT hr;

    if (this->toolbar) IToolbar_Release(this->toolbar);
    if (this->controlbar) IControlbar_Release(this->controlbar);
    this->toolbar = NULL;
    if (!(this->controlbar = controlbar)) return S_OK;
    IControlbar_AddRef(controlbar);
    if (FAILED(hr = IControlbar_Create(controlbar, TOOLBAR, iface, (IUnknown **)&this->toolbar)))
    {
        this->toolbar = NULL;
        return hr;
    }
    bitmap = button_bitmap(mask);
    IToolbar_AddBitmap(this->toolbar, COMMANDS, bitmap, 16, 16, mask);
    DeleteObject(bitmap);
    for (int i = 0; i < COMMANDS; i++)
    {
        MMCBUTTON button = {i, i, 0, TBSTYLE_BUTTON, (WCHAR *)L"", (WCHAR *)names[i]};
        IToolbar_InsertButton(this->toolbar, i, &button);
    }
    return S_OK;
}

static HRESULT WINAPI bar_ControlbarNotify(IExtendControlbar *iface, MMC_NOTIFY_TYPE event, LPARAM arg, LPARAM param)
{
    struct component *this = from_bar(iface);

    if (event == MMCN_BTN_CLICK) run_command(this, param, (IDataObject *)arg);
    if (event != MMCN_SELECT || !this->toolbar) return S_OK;
    /* It stays while the node or a row is selected. */
    if (HIWORD(arg)) IControlbar_Attach(this->controlbar, TOOLBAR, (IUnknown *)this->toolbar);
    else if (LOWORD(arg)) IControlbar_Detach(this->controlbar, (IUnknown *)this->toolbar);
    if (!LOWORD(arg)) this->selected = HIWORD(arg) ? cookie_of(this, (IDataObject *)param) : 0;
    set_buttons(this);
    return S_OK;
}

static IExtendControlbarVtbl bar_vtbl = {
    bar_QueryInterface, bar_AddRef, bar_Release, bar_SetControlbar, bar_ControlbarNotify,
};

/* ---- Properties: General, Dependencies and Log ---- */

/* What the pages of one window share. MMC shows it in a thread of its own. */
struct properties
{
    LONG ref;
    WCHAR unit[256], name[256];
    HWND window;    /* the component's, for LOAD_AGAIN */
    WCHAR *details; /* the helper's lines, each ended by a 0, and an empty one */
};

static void release_properties(struct properties *this)
{
    if (InterlockedDecrement(&this->ref)) return;
    release(this->details);
    release(this);
}

static const WCHAR *detail(const struct properties *this, const WCHAR *key)
{
    size_t length = wcslen(key);

    for (const WCHAR *line = this->details; line && *line; line += wcslen(line) + 1)
        if (!wcsncmp(line, key, length) && line[length] == '=') return line + length + 1;
    return L"";
}

static DWORD load_details(struct properties *this)
{
    HCURSOR old = SetCursor(LoadCursorW(NULL, (const WCHAR *)IDC_WAIT));
    char *reply = allocate(ANSWER_BYTES);
    DWORD error = ERROR_NOT_ENOUGH_MEMORY;
    WCHAR *text = NULL;
    int size;

    if (reply && !(error = ask_helper(HELPER, L"show", this->unit, reply, ANSWER_BYTES, LIST_MS)))
    {
        size = MultiByteToWideChar(CP_UTF8, 0, reply, -1, NULL, 0);
        if ((text = allocate((size + 1) * sizeof(WCHAR))))
        {
            MultiByteToWideChar(CP_UTF8, 0, reply, -1, text, size);
            for (WCHAR *c = text; *c; c++)
                if (*c == '\n') *c = 0;
            release(this->details);
            this->details = text;
        }
        else error = ERROR_NOT_ENOUGH_MEMORY;
    }
    release(reply);
    SetCursor(old);
    return error;
}

/* SECONDS since 1970 in the user's time zone and form, or FALSE. */
static BOOL date_text(ULONGLONG seconds, DWORD time_flags, WCHAR *text, int size)
{
    WCHAR date[80], time[80];
    ULARGE_INTEGER ticks;
    FILETIME file;
    SYSTEMTIME utc, local;

    ticks.QuadPart = (seconds + 11644473600ULL) * 10000000;
    file.dwLowDateTime = ticks.LowPart;
    file.dwHighDateTime = ticks.HighPart;
    if (!FileTimeToSystemTime(&file, &utc) || !SystemTimeToTzSpecificLocalTime(NULL, &utc, &local) ||
        !GetDateFormatW(LOCALE_USER_DEFAULT, DATE_SHORTDATE, &local, NULL, date, ARRAYSIZE(date)) ||
        !GetTimeFormatW(LOCALE_USER_DEFAULT, time_flags, &local, NULL, time, ARRAYSIZE(time)))
        return FALSE;
    _snwprintf(text, size, L"%s %s", date, time);
    text[size - 1] = 0;
    return TRUE;
}

/* "Started, since 12/25/2026 1:00 PM" */
static void status_since(const struct properties *this, WCHAR *text, int size)
{
    const WCHAR *status = status_text(detail(this, L"active"), detail(this, L"sub"));
    ULONGLONG since = _wcstoui64(detail(this, L"since"), NULL, 10);
    WCHAR when[160];

    lstrcpynW(text, *status ? status : L"Stopped", size);
    if (!since || !date_text(since, TIME_NOSECONDS, when, ARRAYSIZE(when))) return;
    _snwprintf(text, size, L"%s, since %s", status, when);
    text[size - 1] = 0;
}

static void fill_general(HWND dialog, const struct properties *this)
{
    ULONGLONG memory = _wcstoui64(detail(this, L"memory"), NULL, 10);
    const WCHAR *active = detail(this, L"active"), *user = detail(this, L"user");
    const struct service row = {.active = !lstrcmpW(active, L"active"), .busy = is_busy(active),
                                .changeable = !lstrcmpW(detail(this, L"changeable"), L"1")};
    WCHAR text[256] = L"";

    SetDlgItemTextW(dialog, IDC_SERVICE, this->name);
    SetDlgItemTextW(dialog, IDC_DESCRIPTION, detail(this, L"description"));
    SetDlgItemTextW(dialog, IDC_COMMAND, detail(this, L"command"));
    SetDlgItemTextW(dialog, IDC_STARTUP, this->details ? startup_text(detail(this, L"startup")) : L"");
    SetDlgItemTextW(dialog, IDC_USER, *user || !this->details ? user : L"root (the administrator)");
    if (memory >= 1 << 20) _snwprintf(text, ARRAYSIZE(text), L"%I64u.%I64u MB", memory >> 20, (memory % (1 << 20)) * 10 >> 20);
    else if (memory) _snwprintf(text, ARRAYSIZE(text), L"%I64u KB", memory >> 10);
    SetDlgItemTextW(dialog, IDC_MEMORY, text);
    if (this->details) status_since(this, text, ARRAYSIZE(text));
    SetDlgItemTextW(dialog, IDC_STATUS, text);
    for (int i = 0; i < COMMANDS; i++) EnableWindow(GetDlgItem(dialog, IDC_START + i), can(&row, i));
    if (this->details && !row.changeable)
        SetDlgItemTextW(dialog, IDC_NOTE, L"The computer or your session needs this service, so it cannot be started or stopped here.");
}

static struct properties *page_data(HWND dialog, UINT message, LPARAM lp)
{
    if (message == WM_INITDIALOG) SetWindowLongPtrW(dialog, DWLP_USER, ((PROPSHEETPAGEW *)lp)->lParam);
    return (struct properties *)GetWindowLongPtrW(dialog, DWLP_USER);
}

static void page_error(HWND dialog, DWORD error, const WCHAR *what)
{
    WCHAR text[1024];

    error_text(error, what, text, ARRAYSIZE(text));
    MessageBoxW(GetParent(dialog), text, TITLE, MB_OK | MB_ICONERROR);
}

static INT_PTR CALLBACK general_proc(HWND dialog, UINT message, WPARAM wp, LPARAM lp)
{
    struct properties *this = page_data(dialog, message, lp);
    WCHAR what[320];
    DWORD error;
    int command;

    switch (message)
    {
    case WM_INITDIALOG:
        fill_general(dialog, this);
        return TRUE;
    case WM_CLOSE: /* Escape in the description: a multi-line edit control closes its parent, which is only the page. */
        PostMessageW(GetParent(dialog), PSM_PRESSBUTTON, PSBTN_CANCEL, 0);
        return TRUE;
    case WM_COMMAND:
        command = LOWORD(wp) - IDC_START;
        if (HIWORD(wp) != BN_CLICKED || command < 0 || command >= COMMANDS) return FALSE;
        if ((error = control(GetParent(dialog), command, this->unit, this->name)) && error != ERROR_CANCELLED)
        {
            _snwprintf(what, ARRAYSIZE(what), commands[command].failed, this->name);
            what[ARRAYSIZE(what) - 1] = 0;
            page_error(dialog, error, what);
        }
        PostMessageW(this->window, LOAD_AGAIN, 0, 0);
        load_details(this);
        fill_general(dialog, this);
        /* The button that had the focus may be grey now. */
        if (!IsWindowEnabled(GetDlgItem(dialog, IDC_START + command)))
            SendMessageW(GetParent(dialog), WM_NEXTDLGCTL, (WPARAM)GetDlgItem(GetParent(dialog), IDOK), TRUE);
        return TRUE;
    }
    return FALSE;
}

/* The names in the helper's list for KEY, one a row, without .service. */
static void fill_names(HWND box, const struct properties *this, const WCHAR *key)
{
    const WCHAR *names = detail(this, key), *end;
    WCHAR name[256];

    for (; *names; names = *end ? end + 1 : end)
    {
        WCHAR *dot;
        end = names + wcscspn(names, L" ");
        lstrcpynW(name, names, min((size_t)(end - names) + 1, ARRAYSIZE(name)));
        if ((dot = wcsrchr(name, '.')) && !lstrcmpW(dot, L".service")) *dot = 0;
        if (*name && SendMessageW(box, LB_FINDSTRINGEXACT, -1, (LPARAM)name) == LB_ERR)
            SendMessageW(box, LB_ADDSTRING, 0, (LPARAM)name);
    }
    if (SendMessageW(box, LB_GETCOUNT, 0, 0)) return;
    SendMessageW(box, LB_ADDSTRING, 0, (LPARAM)L"<None>");
    EnableWindow(box, FALSE);
}

static INT_PTR CALLBACK dependencies_proc(HWND dialog, UINT message, WPARAM wp, LPARAM lp)
{
    struct properties *this = page_data(dialog, message, lp);

    (void)wp;
    if (message != WM_INITDIALOG) return FALSE;
    fill_names(GetDlgItem(dialog, IDC_NEEDS), this, L"needs");
    fill_names(GetDlgItem(dialog, IDC_NEEDED), this, L"needed");
    return TRUE;
}

/* The log of UNIT as text for an edit control, from the lines of linux-events
 * (session/linux-events.c says what they are). */
static WCHAR *read_log(const WCHAR *unit, DWORD *error)
{
    char *reply = allocate(ANSWER_BYTES);
    WCHAR *lines = NULL, *text = NULL, *line, *out;
    size_t size, count = 1;

    *error = ERROR_NOT_ENOUGH_MEMORY;
    if (reply && !(*error = ask_helper(LOG_HELPER, L"unit", unit, reply, ANSWER_BYTES, LIST_MS)))
    {
        size = MultiByteToWideChar(CP_UTF8, 0, reply, -1, NULL, 0);
        for (const char *c = reply; *c; c++) count += *c == '\n';
        /* Each line gets a date, ": " and a line break. */
        if ((lines = allocate(size * sizeof(WCHAR)))) text = allocate((size + count * 170) * sizeof(WCHAR));
        if (text) MultiByteToWideChar(CP_UTF8, 0, reply, -1, lines, size);
        else *error = ERROR_NOT_ENOUGH_MEMORY;
    }
    for (line = lines, out = text; text && *line;)
    {
        WCHAR *fields[4], *next = line + wcscspn(line, L"\n");
        int i;

        if (*next) *next++ = 0;
        for (i = 0; i < 4 && wcschr(line, '\t'); i++) fields[i] = next_field(&line);
        if (i == 4)
        {
            if (out != text)
            {
                *out++ = '\r';
                *out++ = '\n';
            }
            if (date_text(_wcstoui64(fields[0], NULL, 10), 0, out, 160))
            {
                out += wcslen(out);
                *out++ = ' ';
            }
            wcscat(wcscpy(out, fields[3]), L": ");
            out += wcslen(out);
            for (; *line; line++)
            {
                if (*line != '\\' || !line[1]) *out++ = *line;
                else if (*++line == 'n')
                {
                    *out++ = '\r';
                    *out++ = '\n';
                }
                else *out++ = *line == 't' ? ' ' : *line;
            }
        }
        line = next;
    }
    release(lines);
    release(reply);
    return text;
}

static void fill_log(HWND box, const struct properties *this)
{
    HCURSOR old = SetCursor(LoadCursorW(NULL, (const WCHAR *)IDC_WAIT));
    WCHAR message[1024], user[256] = L"NAME";
    DWORD error, size = ARRAYSIZE(user);
    WCHAR *text = read_log(this->unit, &error);

    if (error == ERROR_ACCESS_DENIED)
    {
        GetUserNameW(user, &size);
        _snwprintf(message, ARRAYSIZE(message), L"Only members of the group systemd-journal can read what the services "
                   L"write.\r\n\r\nAn administrator can add you to it. In a terminal, type\r\n\r\n"
                   L"    sudo usermod -aG systemd-journal %s\r\n\r\nThen log off and on again.", user);
        message[ARRAYSIZE(message) - 1] = 0;
    }
    else if (error) error_text(error, L"The log could not be read.", message, ARRAYSIZE(message));
    else wcscpy(message, L"It has written nothing yet.");
    SetWindowTextW(box, text && *text ? text : message);
    /* To the newest line. */
    SendMessageW(box, EM_SETSEL, text && *text ? 0x7fffffff : 0, text && *text ? 0x7fffffff : 0);
    SendMessageW(box, EM_SCROLLCARET, 0, 0);
    release(text);
    SetCursor(old);
}

/* The page is to be filled: posted, so that it shows before the log is read. */
#define FILL_LOG WM_APP

static INT_PTR CALLBACK log_proc(HWND dialog, UINT message, WPARAM wp, LPARAM lp)
{
    struct properties *this = page_data(dialog, message, lp);

    (void)wp;
    switch (message)
    {
    case WM_INITDIALOG:
        return TRUE;
    case WM_CLOSE: /* as in general_proc */
        PostMessageW(GetParent(dialog), PSM_PRESSBUTTON, PSBTN_CANCEL, 0);
        return TRUE;
    case WM_NOTIFY: /* Read again each time: a restart on the first page writes something. */
        if (((NMHDR *)lp)->code == PSN_SETACTIVE)
        {
            if (!GetWindowTextLengthW(GetDlgItem(dialog, IDC_LOG)))
                SetDlgItemTextW(dialog, IDC_LOG, L"Reading the log...");
            PostMessageW(dialog, FILL_LOG, 0, 0);
        }
        return FALSE;
    case FILL_LOG:
        /* The first time takes up to 3 s on the EeePC's hard disk. */
        RedrawWindow(GetParent(dialog), NULL, NULL, RDW_UPDATENOW | RDW_ALLCHILDREN);
        fill_log(GetDlgItem(dialog, IDC_LOG), this);
        return TRUE;
    }
    return FALSE;
}

static UINT CALLBACK page_callback(HWND window, UINT message, PROPSHEETPAGEW *page)
{
    (void)window;
    if (message == PSPCB_RELEASE) release_properties((struct properties *)page->lParam);
    return 1;
}

static HRESULT WINAPI sheet_QueryInterface(IExtendPropertySheet *iface, REFIID id, void **out)
{
    return component_QueryInterface(&from_sheet(iface)->IComponent_iface, id, out);
}

static ULONG WINAPI sheet_AddRef(IExtendPropertySheet *iface)
{
    return component_AddRef(&from_sheet(iface)->IComponent_iface);
}

static ULONG WINAPI sheet_Release(IExtendPropertySheet *iface)
{
    return component_Release(&from_sheet(iface)->IComponent_iface);
}

/* HANDLE is for MMCPropertyChangeNotify, which is only in Microsoft's mmc.lib;
 * the pages tell our window instead, and the handle's few bytes stay. */
static HRESULT WINAPI sheet_CreatePropertyPages(IExtendPropertySheet *iface, IPropertySheetCallback *sheet, LONG_PTR handle,
                                                IDataObject *object)
{
    static const struct { int id; DLGPROC proc; } pages[] = {{IDD_GENERAL, general_proc},
                                                             {IDD_DEPENDENCIES, dependencies_proc},
                                                             {IDD_LOG, log_proc}};
    struct component *this = from_sheet(iface);
    const struct service *row = row_of(this, cookie_of(this, object));
    struct properties *properties;
    WCHAR what[320];
    DWORD error;

    (void)handle;
    if (!row) return S_FALSE;
    if (!(properties = allocate(sizeof(*properties)))) return E_OUTOFMEMORY;
    properties->ref = 1;
    properties->window = this->window;
    lstrcpynW(properties->unit, row->unit, ARRAYSIZE(properties->unit));
    lstrcpynW(properties->name, row->name, ARRAYSIZE(properties->name));
    if ((error = load_details(properties)))
    {
        _snwprintf(what, ARRAYSIZE(what), L"The properties of the %s service could not be read.", properties->name);
        what[ARRAYSIZE(what) - 1] = 0;
        show_error(this, error, what);
        release_properties(properties);
        return S_FALSE;
    }
    for (size_t i = 0; i < ARRAYSIZE(pages); i++)
    {
        PROPSHEETPAGEW page = {.dwSize = sizeof(page), .dwFlags = PSP_USECALLBACK, .hInstance = module,
                               .pszTemplate = MAKEINTRESOURCEW(pages[i].id), .pfnDlgProc = pages[i].proc,
                               .lParam = (LPARAM)properties, .pfnCallback = page_callback};
        HPROPSHEETPAGE handle;

        if (theme_context() != INVALID_HANDLE_VALUE)
        {
            page.dwFlags |= PSP_USEFUSIONCONTEXT;
            page.hActCtx = theme_context();
        }
        InterlockedIncrement(&properties->ref); /* page_callback's */
        if (!(handle = CreatePropertySheetPageW(&page))) release_properties(properties);
        else if (FAILED(IPropertySheetCallback_AddPage(sheet, handle))) DestroyPropertySheetPage(handle);
    }
    release_properties(properties);
    return S_OK;
}

static HRESULT WINAPI sheet_QueryPagesFor(IExtendPropertySheet *iface, IDataObject *object)
{
    (void)iface;
    return *unit_of(object) ? S_OK : S_FALSE;
}

static IExtendPropertySheetVtbl sheet_vtbl = {
    sheet_QueryInterface, sheet_AddRef, sheet_Release, sheet_CreatePropertyPages, sheet_QueryPagesFor,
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
    this->IExtendControlbar_iface.lpVtbl = &bar_vtbl;
    this->IExtendPropertySheet_iface.lpVtbl = &sheet_vtbl;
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
    return new_data(L"", out);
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
    return lstrcmpW(unit_of(a), unit_of(b)) ? S_FALSE : S_OK;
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
