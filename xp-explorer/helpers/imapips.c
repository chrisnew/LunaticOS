/* imapips.dll: what carries the calls between XP's shell and our IMAPI server (imapi.c), which are
 * programs of their own. widl writes nearly all of it, from imapi.idl and from Wine's propidl.idl
 * (bridge-wm/build.sh): IMAPI hands out IPropertyStorage, for which Wine has no proxy.
 *
 * Written here is what the .idl files leave to the DLL: AddData, which reads the caller's files in the
 * caller, and propidl.idl's Next. */
#define COBJMACROS
#include <windows.h>
#include <objidl.h>
#include <propidl.h>
#include <stdarg.h>
#include <stdio.h>
#include "imapi.h"

#define BLOCK_BYTES 2048
#define COPY_BYTES (256 * 1024)
#define PATH_CHARS 32768
#define DEPTH_MAX 100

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

/* ---- IJolietDiscMaster's AddData ------------------------------------------ */

/* Copying an IStorage into the server's folder: once through it to measure, once to copy. */
struct copy
{
    ILunaticStash *stash;
    BOOL overwrite;
    ULONGLONG blocks, done;             /* in all, and copied so far */
    DWORD told;                         /* when the server was told last */
    char *buffer;
    WCHAR path[PATH_CHARS];             /* the file at hand */
};

/* Now and then the server, and through it the listeners, hear how far it is; they may cancel. */
static HRESULT tell(struct copy *copy)
{
    DWORD ticks = GetTickCount();

    if (ticks - copy->told < 300) return S_OK;
    copy->told = ticks;
    return ILunaticStash_Copied(copy->stash, min(copy->done, copy->blocks), copy->blocks);
}

/* A name in the folder, not one that leads out of it. */
static BOOL good_name(const WCHAR *name)
{
    return name && *name && wcscmp(name, L".") && wcscmp(name, L"..") && !wcspbrk(name, L"\\/:*?\"<>|");
}

/* A stream's contents to copy->path. */
static HRESULT copy_stream(struct copy *copy, IStream *stream, const FILETIME *time)
{
    HANDLE file = CreateFileW(copy->path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    ULONGLONG bytes = 0, before = copy->done;
    ULONG read;
    DWORD written;
    HRESULT hr;

    if (file == INVALID_HANDLE_VALUE)
    {
        trace("%ls: error %lu", copy->path, GetLastError());
        return IMAPI_E_FILEACCESS;
    }
    for (;;)
    {
        read = 0;
        if (FAILED(hr = IStream_Read(stream, copy->buffer, COPY_BYTES, &read)) || !read) break;
        if (!WriteFile(file, copy->buffer, read, &written, NULL) || written != read)
        {
            hr = GetLastError() == ERROR_DISK_FULL ? IMAPI_E_NOTENOUGHDISKFORSTASH : IMAPI_E_FILEACCESS;
            break;
        }
        bytes += read;
        copy->done = before + (bytes + BLOCK_BYTES - 1) / BLOCK_BYTES;
        if (FAILED(hr = tell(copy))) break;
    }
    if (SUCCEEDED(hr) && (time->dwLowDateTime || time->dwHighDateTime)) SetFileTime(file, NULL, NULL, time);
    CloseHandle(file);
    return FAILED(hr) ? hr : S_OK;
}

static void set_folder_time(const WCHAR *path, const FILETIME *time)
{
    HANDLE folder;

    if (!time->dwLowDateTime && !time->dwHighDateTime) return;
    folder = CreateFileW(path, FILE_WRITE_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING,
                         FILE_FLAG_BACKUP_SEMANTICS, NULL);
    if (folder == INVALID_HANDLE_VALUE) return;
    SetFileTime(folder, NULL, NULL, time);
    CloseHandle(folder);
}

/* STORAGE's contents, to the folder copy->path: only counted, or copied. */
static HRESULT walk(struct copy *copy, IStorage *storage, BOOL count, int depth)
{
    size_t length = wcslen(copy->path);
    IEnumSTATSTG *list;
    STATSTG item;
    HRESULT hr, next;

    if (depth > DEPTH_MAX) return IMAPI_E_BADJOLIETNAME;
    if (FAILED(hr = IStorage_EnumElements(storage, 0, NULL, 0, &list))) return hr;
    while (SUCCEEDED(hr) && (next = IEnumSTATSTG_Next(list, 1, &item, NULL)) == S_OK)
    {
        BOOL folder = item.type == STGTY_STORAGE;
        DWORD there;

        if ((!folder && item.type != STGTY_STREAM) || !good_name(item.pwcsName) ||
            length + wcslen(item.pwcsName) + 2 > PATH_CHARS)
        {
            trace("cannot be written: %ls", item.pwcsName);
            hr = IMAPI_E_BADJOLIETNAME;
            CoTaskMemFree(item.pwcsName);
            break;
        }
        copy->path[length] = '\\';
        wcscpy(copy->path + length + 1, item.pwcsName);
        there = GetFileAttributesW(copy->path);
        if (there != INVALID_FILE_ATTRIBUTES && (!folder || !(there & FILE_ATTRIBUTE_DIRECTORY)))
        {
            /* A file in the place of a folder cannot be told apart by overwriting. */
            if (!copy->overwrite || folder || (there & FILE_ATTRIBUTE_DIRECTORY)) hr = IMAPI_E_FILEEXISTS;
        }
        if (FAILED(hr)) ;
        else if (folder)
        {
            IStorage *inner;

            if (count) copy->blocks++;
            else if (!CreateDirectoryW(copy->path, NULL) && GetLastError() != ERROR_ALREADY_EXISTS)
                hr = IMAPI_E_FILEACCESS;
            if (SUCCEEDED(hr) &&
                SUCCEEDED(hr = IStorage_OpenStorage(storage, item.pwcsName, NULL, STGM_READ | STGM_SHARE_EXCLUSIVE, NULL,
                                                    0, &inner)))
            {
                hr = walk(copy, inner, count, depth + 1);
                IStorage_Release(inner);
            }
            if (!count)
            {
                copy->done++;
                set_folder_time(copy->path, &item.mtime);
            }
        }
        else if (count) copy->blocks += (item.cbSize.QuadPart + BLOCK_BYTES - 1) / BLOCK_BYTES;
        else
        {
            IStream *stream;

            if (SUCCEEDED(hr = IStorage_OpenStream(storage, item.pwcsName, NULL, STGM_READ | STGM_SHARE_EXCLUSIVE, 0,
                                                   &stream)))
            {
                hr = copy_stream(copy, stream, &item.mtime);
                IStream_Release(stream);
            }
        }
        if (FAILED(hr)) trace("%ls: %08lx", copy->path, hr);
        CoTaskMemFree(item.pwcsName);
        copy->path[length] = 0;
    }
    if (SUCCEEDED(hr) && FAILED(next)) hr = next;
    copy->path[length] = 0;
    IEnumSTATSTG_Release(list);
    return hr;
}

static HRESULT copy_storage(struct copy *copy, IStorage *storage)
{
    WCHAR *folder;
    HRESULT hr;

    if (FAILED(hr = ILunaticStash_Begin(copy->stash, &folder))) return hr;
    lstrcpynW(copy->path, folder, PATH_CHARS);
    CoTaskMemFree(folder);
    /* What cannot fit is refused before anything is copied. */
    if (SUCCEEDED(hr = walk(copy, storage, TRUE, 0)) &&
        SUCCEEDED(hr = ILunaticStash_Copied(copy->stash, 0, copy->blocks)))
    {
        copy->told = GetTickCount();
        if (SUCCEEDED(hr = walk(copy, storage, FALSE, 0)) && copy->blocks)
            hr = ILunaticStash_Copied(copy->stash, copy->blocks, copy->blocks);
    }
    return ILunaticStash_End(copy->stash, hr);
}

/* The files are copied now; the disc is only touched in RecordDisc. */
HRESULT CALLBACK IJolietDiscMaster_AddData_Proxy(IJolietDiscMaster *iface, IStorage *storage, long overwrite)
{
    struct copy *copy;
    HRESULT hr;

    if (!storage) return E_POINTER;
    if (!(copy = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*copy) + COPY_BYTES))) return E_OUTOFMEMORY;
    copy->buffer = (char *)(copy + 1);
    copy->overwrite = overwrite != 0;
    if (SUCCEEDED(hr = IJolietDiscMaster_QueryInterface(iface, &IID_ILunaticStash, (void **)&copy->stash)))
    {
        hr = copy_storage(copy, storage);
        ILunaticStash_Release(copy->stash);
    }
    HeapFree(GetProcessHeap(), 0, copy);
    return hr;
}

HRESULT __RPC_STUB IJolietDiscMaster_AddData_Stub(IJolietDiscMaster *iface)
{
    (void)iface;
    return E_NOTIMPL;
}

/* ---- Next, as the caller sees it (FETCHED may be NULL) and as it crosses (it may not) ---- */

HRESULT CALLBACK IEnumSTATPROPSTG_RemoteNext_Proxy(IEnumSTATPROPSTG *, ULONG, STATPROPSTG *, ULONG *);
HRESULT CALLBACK IEnumSTATPROPSETSTG_RemoteNext_Proxy(IEnumSTATPROPSETSTG *, ULONG, STATPROPSETSTG *, ULONG *);

HRESULT CALLBACK IEnumSTATPROPSTG_Next_Proxy(IEnumSTATPROPSTG *iface, ULONG count, STATPROPSTG *out, ULONG *fetched)
{
    ULONG ignored;

    return IEnumSTATPROPSTG_RemoteNext_Proxy(iface, count, out, fetched ? fetched : &ignored);
}

HRESULT __RPC_STUB IEnumSTATPROPSTG_Next_Stub(IEnumSTATPROPSTG *iface, ULONG count, STATPROPSTG *out, ULONG *fetched)
{
    *fetched = 0;
    return IEnumSTATPROPSTG_Next(iface, count, out, fetched);
}

HRESULT CALLBACK IEnumSTATPROPSETSTG_Next_Proxy(IEnumSTATPROPSETSTG *iface, ULONG count, STATPROPSETSTG *out,
                                                ULONG *fetched)
{
    ULONG ignored;

    return IEnumSTATPROPSETSTG_RemoteNext_Proxy(iface, count, out, fetched ? fetched : &ignored);
}

HRESULT __RPC_STUB IEnumSTATPROPSETSTG_Next_Stub(IEnumSTATPROPSETSTG *iface, ULONG count, STATPROPSETSTG *out,
                                                 ULONG *fetched)
{
    *fetched = 0;
    return IEnumSTATPROPSETSTG_Next(iface, count, out, fetched);
}
