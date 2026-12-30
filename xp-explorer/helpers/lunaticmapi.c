/* The Linux mail programs for Windows programs that send mail: a provider of Simple MAPI
 * (https://learn.microsoft.com/windows/win32/api/mapi/), which session/linux-clients.c enters as the DLLPath
 * of every Linux mail program under HKLM\Software\Clients\Mail.
 *
 * So whoever sends mail as Windows programs do gets the program that is "E-mail" in the Start menu: XP's
 * sendmail.dll (Send To, "Mail Recipient", and "E-mail this file" in a folder's task pane), and through Wine's
 * mapi32.dll any other, such as Word's "Send To". If that is a Windows program (Outlook), its own DLL is asked
 * and this one is not loaded.
 *
 * MAPISendMail and MAPISendDocuments open a new message, with everything filled in, and return at once:
 * nothing is ever sent without the user, also when a program asks for it. compose-mail beside this DLL
 * (session/compose-mail.c) starts the program; file names reach it in a file (linuxhelper.h), never in a command
 * line. Reading mail and the address book are not supported. Public Win32 APIs only. */
#ifndef UNICODE
#define UNICODE
#endif
#define WIN32_LEAN_AND_MEAN
/* Many files, with their names, and a text */
#define REQUEST_BYTES (512 * 1024)
#include <windows.h>
#include "linuxhelper.h"

/* mapi.h's, whose structures are the same for ANSI and Unicode but for the texts. */
#define SUCCESS_SUCCESS 0
#define MAPI_E_FAILURE 2
#define MAPI_E_INSUFFICIENT_MEMORY 5
#define MAPI_E_ATTACHMENT_NOT_FOUND 11
#define MAPI_E_TOO_MANY_FILES 9
#define MAPI_E_NOT_SUPPORTED 26
enum { MAPI_TO = 1, MAPI_CC, MAPI_BCC };

struct recipient
{
    ULONG reserved, class;
    const void *name, *address;
    ULONG id_size;
    void *id;
};

struct file
{
    ULONG reserved, flags, position;
    const void *path, *name;
    void *type;
};

struct message
{
    ULONG reserved;
    const void *subject, *text, *type, *date, *conversation;
    ULONG flags;
    struct recipient *originator;
    ULONG recipient_count;
    struct recipient *recipients;
    ULONG file_count;
    struct file *files;
};

#define TITLE L"Send Mail"

static HINSTANCE module;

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

/* A copy of TEXT, ANSI or WIDE; NULL for NULL. */
static WCHAR *wide_text(const void *text, BOOL wide)
{
    WCHAR *copy;
    int count;

    if (!text) return NULL;
    if (wide) return _wcsdup(text);
    count = MultiByteToWideChar(CP_ACP, 0, text, -1, NULL, 0);
    if ((copy = malloc(count * sizeof(WCHAR)))) MultiByteToWideChar(CP_ACP, 0, text, -1, copy, count);
    return copy;
}

/* The key of the standard mail program below Software\Clients\Mail: the user's choice, then the computer's. */
static void standard_program(WCHAR *key, DWORD count)
{
    static const WCHAR path[] = L"Software\\Clients\\Mail";
    DWORD size = count * sizeof(WCHAR);

    if (!RegGetValueW(HKEY_CURRENT_USER, path, NULL, RRF_RT_REG_SZ, NULL, key, &size) && *key) return;
    size = count * sizeof(WCHAR);
    if (RegGetValueW(HKEY_LOCAL_MACHINE, path, NULL, RRF_RT_REG_SZ, NULL, key, &size)) *key = 0;
}

/* TEXT as it comes out of the ANSI code page: a character that it lacks becomes a similar one ("Za" + z with a dot
 * is "Zaz") or a question mark. */
static BOOL through_ansi(const WCHAR *text, WCHAR *result, int count)
{
    char ansi[2 * MAX_PATH];

    return WideCharToMultiByte(CP_ACP, 0, text, -1, ansi, sizeof(ansi), NULL, NULL) &&
           MultiByteToWideChar(CP_ACP, 0, ansi, -1, result, count);
}

/* A folder on the way to a file: its path as the caller gave it and as it is, and the names in it that the
 * ANSI code page changes (most often none). Read once for all the files of a message. */
struct folder
{
    struct folder *next;
    WCHAR given[MAX_PATH], path[MAX_PATH];
    WCHAR (*changed)[MAX_PATH];
    int changed_count;
};

static void free_folders(struct folder *folders)
{
    while (folders)
    {
        struct folder *next = folders->next;

        free(folders->changed);
        free(folders);
        folders = next;
    }
}

static BOOL real_path(struct folder **folders, const WCHAR *given, WCHAR *path);

/* The folder GIVEN, which ends with a backslash; NULL if there is none. */
static struct folder *open_folder(struct folder **folders, const WCHAR *given)
{
    WCHAR inner[MAX_PATH], ansi[MAX_PATH];
    WIN32_FIND_DATAW data;
    struct folder *folder;
    size_t length = wcslen(given);
    HANDLE search;

    for (folder = *folders; folder; folder = folder->next) if (!wcscmp(folder->given, given)) return folder;
    wcscpy(inner, given);
    inner[length - 1] = 0;
    if (!(folder = calloc(1, sizeof(*folder)))) return NULL;
    wcscpy(folder->given, given);
    if (!real_path(folders, inner, folder->path) || wcslen(folder->path) + 2 >= MAX_PATH)
    {
        free(folder);
        return NULL;
    }
    wcscat(folder->path, L"\\*");
    if ((search = FindFirstFileW(folder->path, &data)) != INVALID_HANDLE_VALUE)
    {
        do
            if (!through_ansi(data.cFileName, ansi, ARRAYSIZE(ansi)) || wcscmp(ansi, data.cFileName))
            {
                void *more = realloc(folder->changed, (folder->changed_count + 1) * sizeof(*folder->changed));

                if (!more) break;
                folder->changed = more;
                wcscpy(folder->changed[folder->changed_count++], data.cFileName);
            }
        while (FindNextFileW(search, &data));
        FindClose(search);
    }
    folder->path[wcslen(folder->path) - 1] = 0;
    folder->next = *folders;
    return *folders = folder;
}

/* The file or folder that GIVEN, a path that came through the ANSI code page, stands for: PATH, of MAX_PATH
 * characters. FALSE if there is none, or if it could be more than one: never the wrong file in a message. */
static BOOL real_path(struct folder **folders, const WCHAR *given, WCHAR *path)
{
    WCHAR parent[MAX_PATH], ansi[MAX_PATH];
    const WCHAR *name = wcsrchr(given, '\\');
    const struct folder *folder;
    int matches = 0;

    if (wcslen(given) >= MAX_PATH) return FALSE;
    /* A drive, or a network share */
    if (!name || !name[1] || (given[0] == '\\' && given[1] == '\\' && wcschr(given + 2, '\\') == name))
    {
        wcscpy(path, given);
        return TRUE;
    }
    name++;
    wmemcpy(parent, given, name - given);
    parent[name - given] = 0;
    if (!(folder = open_folder(folders, parent))) return FALSE;
    if (wcslen(folder->path) + wcslen(name) < MAX_PATH)
    {
        wcscpy(path, folder->path);
        wcscat(path, name);
        if (!wcspbrk(name, L"?*") && GetFileAttributesW(path) != INVALID_FILE_ATTRIBUTES) matches++;
    }
    for (int i = 0; i < folder->changed_count; i++)
    {
        if (!through_ansi(folder->changed[i], ansi, ARRAYSIZE(ansi)) || wcscmp(ansi, name)) continue;
        if (matches++ || wcslen(folder->path) + wcslen(folder->changed[i]) >= MAX_PATH) return FALSE;
        wcscpy(path, folder->path);
        wcscat(path, folder->changed[i]);
    }
    return matches == 1;
}

/* Whether PATH is in Windows' folder for temporary files: whoever put it there deletes it when we return. */
static BOOL temporary(const WCHAR *path)
{
    WCHAR folder[MAX_PATH], name[MAX_PATH];
    DWORD length = GetTempPathW(ARRAYSIZE(folder), folder);

    if (!length || length >= ARRAYSIZE(folder)) return FALSE;
    length = GetLongPathNameW(folder, folder, ARRAYSIZE(folder));
    if (!length || length >= ARRAYSIZE(folder)) return FALSE;
    if (!(length = GetLongPathNameW(path, name, ARRAYSIZE(name))) || length >= ARRAYSIZE(name)) return FALSE;
    return !_wcsnicmp(name, folder, wcslen(folder));
}

static void add_numbered(struct request *request, const char *key, ULONG number, const WCHAR *value)
{
    char numbered[32];

    snprintf(numbered, sizeof(numbered), "%s%lu", key, number);
    add_line(request, numbered, value);
}

/* TEXT as text0, text1 ...: pieces that fit in a line of the request. One that ends a line of the text
 * begins with "=", one that goes on in the next piece with "+". */
static void add_text(struct request *request, const WCHAR *text)
{
    WCHAR piece[402];
    ULONG number = 0;

    while (*text)
    {
        size_t length = wcscspn(text, L"\r\n");

        if (length > 400)
        {
            length = 400;
            if (text[length - 1] >= 0xd800 && text[length - 1] < 0xdc00) length--;
            *piece = '+';
        }
        else *piece = '=';
        wmemcpy(piece + 1, text, length);
        piece[length + 1] = 0;
        add_numbered(request, "text", number++, piece);
        text += length;
        if (*piece == '=')
        {
            if (*text == '\r' && text[1] == '\n') text++;
            if (*text) text++;
        }
    }
}

static void add_recipient(struct request *request, const struct recipient *recipient, ULONG number, BOOL wide)
{
    static const char *const keys[] = {NULL, "to", "cc", "bcc"};
    WCHAR *address, *start;

    if (recipient->class < MAPI_TO || recipient->class > MAPI_BCC) return;
    if (!(address = wide_text(recipient->address ? recipient->address : recipient->name, wide))) return;
    start = _wcsnicmp(address, L"smtp:", 5) ? address : address + 5;
    /* A name alone, which our missing address book would have to look up, is of no use. */
    if (wcschr(start, '@')) add_numbered(request, keys[recipient->class], number, start);
    free(address);
}

/* File NUMBER of the message; FALSE if there is no such file. */
static BOOL add_file(struct request *request, const struct file *file, ULONG number, BOOL wide,
                     struct folder **folders)
{
    WCHAR path[MAX_PATH], shown[MAX_PATH], unix_wide[1024], *given = wide_text(file->path, wide), *name = NULL, *base;
    char *unix_path = NULL;
    BOOL ok = FALSE;

    if (given && wcslen(given) < ARRAYSIZE(path))
    {
        DWORD attributes;

        if (wide) wcscpy(path, given);
        ok = (wide || real_path(folders, given, path)) &&
             (attributes = GetFileAttributesW(path)) != INVALID_FILE_ATTRIBUTES &&
             !(attributes & FILE_ATTRIBUTE_DIRECTORY) &&
             (unix_path = unix_name(path)) &&
             MultiByteToWideChar(CP_UNIXCP, 0, unix_path, -1, unix_wide, ARRAYSIZE(unix_wide));
    }
    if (ok)
    {
        add_numbered(request, "file", number, unix_wide);
        /* The name that the message is to show, if it is another than the file's own. */
        base = wcsrchr(path, '\\');
        base = base ? base + 1 : path;
        if (wide || !through_ansi(base, shown, ARRAYSIZE(shown))) wcscpy(shown, base);
        name = wide_text(file->name, wide);
        if (name && *name && !wcspbrk(name, L"?\\/") && _wcsicmp(name, shown))
            add_numbered(request, "name", number, name);
        if (temporary(path)) add_numbered(request, "copy", number, L"1");
    }
    if (unix_path) HeapFree(GetProcessHeap(), 0, unix_path);
    free(name);
    free(given);
    return ok;
}

static ULONG refuse(HWND owner, const WCHAR *text, ULONG error)
{
    MessageBoxW(IsWindow(owner) ? owner : NULL, text, TITLE, MB_OK | MB_ICONEXCLAMATION | MB_SETFOREGROUND);
    return error;
}

static ULONG compose(HWND owner, const struct message *message, BOOL wide)
{
    struct folder *folders = NULL;
    struct request *request;
    WCHAR program[256], *text;
    ULONG missing = 0;
    DWORD error;

    if (!message || (message->recipient_count && !message->recipients) || (message->file_count && !message->files))
        return MAPI_E_FAILURE;
    if (!(request = calloc(1, sizeof(*request)))) return MAPI_E_INSUFFICIENT_MEMORY;
    standard_program(program, ARRAYSIZE(program));
    add_line(request, "op", L"compose");
    add_line(request, "program", program);
    for (ULONG i = 0; i < message->recipient_count; i++) add_recipient(request, &message->recipients[i], i, wide);
    if ((text = wide_text(message->subject, wide)))
    {
        for (WCHAR *c = text; *c; c++) if (*c == '\r' || *c == '\n') *c = ' ';
        add_line(request, "subject", text);
        free(text);
    }
    if ((text = wide_text(message->text, wide)))
    {
        add_text(request, text);
        free(text);
    }
    for (ULONG i = 0; i < message->file_count; i++)
        if (!add_file(request, &message->files[i], i, wide, &folders)) missing++;
    free_folders(folders);
    if (missing)
    {
        free(request);
        return refuse(owner, missing == 1 ? L"One of the files cannot be attached. It may have been moved or deleted."
                                          : L"Some of the files cannot be attached. They may have been moved or deleted.",
                      MAPI_E_ATTACHMENT_NOT_FOUND);
    }
    if (request->overflow)
    {
        free(request);
        return refuse(owner, L"These are too many files for one message. Select fewer files and try again.",
                      MAPI_E_TOO_MANY_FILES);
    }
    error = run_helper(module, L"compose-mail", request, NULL, 0);
    free(request);
    if (!error) return SUCCESS_SUCCESS;
    if (error == ERROR_NOT_FOUND)
        return refuse(owner, L"There is no e-mail program installed.", MAPI_E_NOT_SUPPORTED);
    if (error == ERROR_FILE_NOT_FOUND)
        return refuse(owner, L"One of the files cannot be attached. You may not have permission to read it.",
                      MAPI_E_ATTACHMENT_NOT_FOUND);
    return refuse(owner, L"The e-mail program could not be started.", MAPI_E_FAILURE);
}

ULONG WINAPI MAPISendMail(ULONG_PTR session, ULONG_PTR owner, const struct message *message, ULONG flags, ULONG reserved)
{
    (void)session; (void)flags; (void)reserved;
    return compose((HWND)owner, message, FALSE);
}

ULONG WINAPI MAPISendMailW(ULONG_PTR session, ULONG_PTR owner, const struct message *message, ULONG flags, ULONG reserved)
{
    (void)session; (void)flags; (void)reserved;
    return compose((HWND)owner, message, TRUE);
}

/* PATHS and NAMES are lists of files, separated by DELIMITER's first character. */
ULONG WINAPI MAPISendDocuments(ULONG_PTR owner, const char *delimiter, const char *paths, const char *names, ULONG reserved)
{
    struct message message = {0};
    struct file *files;
    char *path_list, *name_list, *path, *name;
    char separator = delimiter && *delimiter ? *delimiter : ';';
    ULONG count = 1, result;

    (void)reserved;
    path_list = _strdup(paths ? paths : "");
    name_list = _strdup(names ? names : "");
    for (path = path_list; path && *path; path = CharNextA(path)) if (*path == separator) count++;
    files = calloc(count, sizeof(*files));
    if (!path_list || !name_list || !files) result = MAPI_E_INSUFFICIENT_MEMORY;
    else
    {
        path = path_list;
        name = name_list;
        while (path)
        {
            char *next = path, *next_name = name;

            while (*next && *next != separator) next = CharNextA(next);
            if (*next) *next++ = 0;
            else next = NULL;
            if (next_name)
            {
                while (*next_name && *next_name != separator) next_name = CharNextA(next_name);
                if (*next_name) *next_name++ = 0;
                else next_name = NULL;
            }
            if (*path)
            {
                files[message.file_count].path = path;
                files[message.file_count++].name = name;
            }
            path = next;
            name = next_name;
        }
        message.files = files;
        result = compose((HWND)owner, &message, FALSE);
    }
    free(files);
    free(name_list);
    free(path_list);
    return result;
}

/* There is nothing to log on to; some programs do it before they send. */
ULONG WINAPI MAPILogon(ULONG_PTR owner, const char *profile, const char *password, ULONG flags, ULONG reserved,
                       ULONG_PTR *session)
{
    (void)owner; (void)profile; (void)password; (void)flags; (void)reserved;
    if (session) *session = 1;
    return SUCCESS_SUCCESS;
}

ULONG WINAPI MAPILogoff(ULONG_PTR session, ULONG_PTR owner, ULONG flags, ULONG reserved)
{
    (void)session; (void)owner; (void)flags; (void)reserved;
    return SUCCESS_SUCCESS;
}

/* We hand out no buffers. */
ULONG WINAPI MAPIFreeBuffer(void *buffer)
{
    (void)buffer;
    return SUCCESS_SUCCESS;
}
