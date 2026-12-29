/* lx: a Linux program in the Command Prompt.
 *
 *   lx PROGRAM [ARGUMENTS...]
 *
 *   lx ls -l              lx uname -a > system.txt
 *   dir /b | lx sort -r   lx python3
 *
 * PROGRAM is looked up in Linux's PATH and starts in the current folder. What
 * it writes appears in the window or goes where cmd.exe sends it, it reads what
 * is typed or piped, cmd.exe waits for it, and its exit code is errorlevel.
 *
 * Wine starts a Linux program that CreateProcess names, but gives it only
 * handles that are files for Linux: consoles and Wine's pipes are not, sockets
 * are. So lx-run beside this program (session/lx-run.c) gets one end of a
 * socket, starts PROGRAM and passes everything on in frames (session/lx.h).
 *
 * The console is a pseudo-terminal for PROGRAM. It echoes what is typed and
 * edits the line, so the keys are read here one by one and passed on as a Linux
 * terminal sends them. Public Win32 APIs only. */
#ifndef UNICODE
#define UNICODE
#endif
#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <windows.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#include "lx.h"

#define HELPER L"lx-run"

static SOCKET sock = INVALID_SOCKET;
static HANDLE in, out, err;
static HANDLE stopped;  /* the program has ended: no more input */
static HANDLE taken;    /* it took some */
static LONG on_way;     /* bytes of input that it did not take yet */
static CRITICAL_SECTION sending;
static LONG writes;     /* to a file or a pipe: odd while one is under way */

static void say(const WCHAR *text)
{
    DWORD mode, n;
    char bytes[1024];
    if (GetConsoleMode(err, &mode)) WriteConsoleW(err, text, wcslen(text), &n, NULL);
    else if ((n = WideCharToMultiByte(CP_OEMCP, 0, text, -1, bytes, sizeof(bytes), NULL, NULL)))
        WriteFile(err, bytes, n - 1, &n, NULL);
}

static BOOL send_all(const char *data, int size)
{
    int n;
    for (; size > 0; data += n, size -= n) if ((n = send(sock, data, size, 0)) <= 0) return FALSE;
    return TRUE;
}

static BOOL send_frame(char type, const char *data, DWORD size)
{
    char bytes[LX_HEADER + LX_FRAME];
    BOOL done;

    bytes[0] = type;
    memcpy(bytes + 1, &size, 4);
    if (size) memcpy(bytes + LX_HEADER, data, size);
    EnterCriticalSection(&sending);
    done = send_all(bytes, LX_HEADER + size);
    LeaveCriticalSection(&sending);
    return done;
}

static BOOL receive_all(char *data, int size)
{
    int n;
    for (; size > 0; data += n, size -= n) if ((n = recv(sock, data, size, 0)) <= 0) return FALSE;
    return TRUE;
}

/* The console's size, as the program is told it: the buffer's width, as lines
 * wrap there, and the window's height. */
static BOOL console_size(char *text)
{
    CONSOLE_SCREEN_BUFFER_INFO info;
    if (!GetConsoleScreenBufferInfo(out, &info) && !GetConsoleScreenBufferInfo(err, &info)) return FALSE;
    wsprintfA(text, "%dx%d", info.dwSize.X, info.srWindow.Bottom - info.srWindow.Top + 1);
    return TRUE;
}

/* Keys that are no characters, as xterm sends them. */
static const char *key_sequence(WORD key, BOOL shift)
{
    switch (key)
    {
    case VK_UP: return "\x1b[A";
    case VK_DOWN: return "\x1b[B";
    case VK_RIGHT: return "\x1b[C";
    case VK_LEFT: return "\x1b[D";
    case VK_HOME: return "\x1b[H";
    case VK_END: return "\x1b[F";
    case VK_INSERT: return "\x1b[2~";
    case VK_DELETE: return "\x1b[3~";
    case VK_PRIOR: return "\x1b[5~";
    case VK_NEXT: return "\x1b[6~";
    case VK_F1: return "\x1bOP";
    case VK_F2: return "\x1bOQ";
    case VK_F3: return "\x1bOR";
    case VK_F4: return "\x1bOS";
    case VK_F5: return "\x1b[15~";
    case VK_F6: return "\x1b[17~";
    case VK_F7: return "\x1b[18~";
    case VK_F8: return "\x1b[19~";
    case VK_F9: return "\x1b[20~";
    case VK_F10: return "\x1b[21~";
    case VK_F11: return "\x1b[23~";
    case VK_F12: return "\x1b[24~";
    case VK_TAB: return shift ? "\x1b[Z" : NULL;
    }
    return NULL;
}

/* What a Linux terminal sends for the key: the number of bytes, 0 for none. */
static int key_bytes(const KEY_EVENT_RECORD *key, char *bytes)
{
    static WCHAR high; /* the first half of a character beyond U+FFFF */
    DWORD state = key->dwControlKeyState;
    WCHAR text[2], c = key->uChar.UnicodeChar;
    const char *sequence;
    int size = 0, length = 0;

    /* A key that goes up types nothing, but for Alt after a number on the keypad. */
    if (!key->bKeyDown && !(key->wVirtualKeyCode == VK_MENU && c)) return 0;
    if ((sequence = key_sequence(key->wVirtualKeyCode, state & SHIFT_PRESSED)))
    {
        strcpy(bytes, sequence);
        return strlen(sequence);
    }
    if (!c) return 0;
    if (c >= 0xd800 && c < 0xdc00)
    {
        high = c;
        return 0;
    }
    if (c >= 0xdc00 && c < 0xe000 && high) text[length++] = high;
    high = 0;
    text[length++] = c;
    /* Alt, but not AltGr, which types characters such as @ */
    if (key->bKeyDown && (state & LEFT_ALT_PRESSED) && !(state & RIGHT_ALT_PRESSED)) bytes[size++] = 0x1b;
    if (c == '\b' && key->wVirtualKeyCode == VK_BACK) bytes[size++] = 0x7f;
    else size += WideCharToMultiByte(CP_UTF8, 0, text, length, bytes + size, 8, NULL, NULL);
    return size;
}

/* The keyboard, until the program ends. */
static DWORD WINAPI read_keys(void *unused)
{
    HANDLE handles[2] = {stopped, in};
    INPUT_RECORD records[64];
    char bytes[LX_FRAME], key[16], size[32];
    DWORD count, i, repeat;
    int n, used;
    (void)unused;

    /* Never in ReadConsole: a read that is still waiting when this program ends
     * takes the next line from cmd.exe. */
    while (WaitForMultipleObjects(2, handles, FALSE, INFINITE) == WAIT_OBJECT_0 + 1)
    {
        if (!ReadConsoleInputW(in, records, ARRAYSIZE(records), &count)) break;
        for (i = used = 0; i < count; i++)
        {
            if (records[i].EventType == WINDOW_BUFFER_SIZE_EVENT && console_size(size))
                send_frame(LX_SIZE, size, strlen(size));
            if (records[i].EventType != KEY_EVENT) continue;
            /* Ctrl+Break, where Wine's console does not make an event of it (see control) */
            if (records[i].Event.KeyEvent.wVirtualKeyCode == VK_CANCEL)
            {
                if (records[i].Event.KeyEvent.bKeyDown) send_frame(LX_BREAK, NULL, 0);
                continue;
            }
            n = key_bytes(&records[i].Event.KeyEvent, key);
            for (repeat = max(records[i].Event.KeyEvent.wRepeatCount, 1); n && repeat; repeat--)
            {
                if (used + n > LX_FRAME)
                {
                    send_frame(LX_INPUT, bytes, used);
                    used = 0;
                }
                memcpy(bytes + used, key, n);
                used += n;
            }
        }
        if (used && !send_frame(LX_INPUT, bytes, used)) break;
    }
    return 0;
}

/* A file or a pipe, to its end. */
static DWORD WINAPI read_file(void *unused)
{
    char bytes[LX_FRAME];
    DWORD n;
    (void)unused;

    while (ReadFile(in, bytes, sizeof(bytes), &n, NULL) && n)
    {
        InterlockedExchangeAdd(&on_way, n);
        if (!send_frame(LX_INPUT, bytes, n)) return 0;
        while (on_way > LX_WINDOW) WaitForSingleObject(taken, INFINITE);
    }
    send_frame(LX_INPUT_END, NULL, 0);
    return 0;
}

/* Ctrl+C where the keyboard is not read here, and Ctrl+Break. */
static BOOL WINAPI control(DWORD event)
{
    LONG before;

    /* The window closes: this ends, and lx-run hangs up. */
    if (event != CTRL_C_EVENT && event != CTRL_BREAK_EVENT) return FALSE;
    if (!send_frame(event == CTRL_C_EVENT ? LX_INTERRUPT : LX_BREAK, NULL, 0)) return FALSE;
    /* In "lx seq 1 100000 | more", which has got the same Ctrl+C, nobody may
     * read the pipe any more: then this would wait in WriteFile for good. */
    before = writes;
    if (before & 1)
    {
        Sleep(500);
        if (writes == before) ExitProcess((DWORD)STATUS_CONTROL_C_EXIT);
    }
    return TRUE;
}

/* The program's bytes, to a file or a pipe as they are. */
static void write_file(HANDLE handle, const char *data, DWORD size)
{
    DWORD n;
    InterlockedIncrement(&writes);
    for (; size && WriteFile(handle, data, size, &n, NULL); data += n, size -= n) {}
    InterlockedIncrement(&writes);
}

/* What the pseudo-terminal shows, UTF-8. */
static void write_console(HANDLE handle, const char *data, DWORD size)
{
    static char rest[8]; /* the start of a character whose end did not come yet */
    static DWORD rest_size;
    static char bytes[LX_FRAME + 8];
    static WCHAR text[LX_FRAME + 8];
    DWORD n, length, keep = 0, back;

    memcpy(bytes, rest, rest_size);
    memcpy(bytes + rest_size, data, size);
    size += rest_size;
    for (back = 1; back <= 3 && back <= size; back++)
    {
        unsigned char c = bytes[size - back];
        if ((c & 0xc0) == 0x80) continue;
        if (c >= 0xc0 && back < (c >= 0xf0 ? 4u : c >= 0xe0 ? 3u : 2u)) keep = back;
        break;
    }
    memcpy(rest, bytes + size - keep, keep);
    rest_size = keep;
    length = MultiByteToWideChar(CP_UTF8, 0, bytes, size - keep, text, ARRAYSIZE(text));
    if (length) WriteConsoleW(handle, text, length, &n, NULL);
}

/* The keys that the program did not read, back to the console, ahead of those
 * typed since. cmd.exe finds them, as it does when a Windows program ends. */
static void return_keys(const char *data, int size)
{
    INPUT_RECORD *records;
    WCHAR *text;
    DWORD later = 0, count = 0, n, i;
    int length;

    if (!size) return;
    text = malloc(size * sizeof(*text));
    GetNumberOfConsoleInputEvents(in, &later);
    records = calloc(size * 2 + later, sizeof(*records));
    if (!text || !records) return;
    length = MultiByteToWideChar(CP_UTF8, 0, data, size, text, size);
    for (i = 0; (int)i < length; i++)
    {
        KEY_EVENT_RECORD *key = &records[count].Event.KeyEvent;
        WCHAR c = text[i] == '\n' ? '\r' : text[i] == 0x7f ? '\b' : text[i];
        records[count].EventType = KEY_EVENT;
        key->bKeyDown = TRUE;
        key->wRepeatCount = 1;
        key->uChar.UnicodeChar = c;
        key->wVirtualKeyCode = c == '\r' ? VK_RETURN : c == '\b' ? VK_BACK : c == '\t' ? VK_TAB : 0;
        records[count + 1] = records[count];
        records[count + 1].Event.KeyEvent.bKeyDown = FALSE;
        count += 2;
    }
    if (later && ReadConsoleInputW(in, records + count, later, &n)) count += n;
    WriteConsoleInputW(in, records, count, &n);
}

/* A connected pair of sockets, the second for the Linux program to inherit. */
static BOOL socket_pair(SOCKET *mine, SOCKET *other)
{
    struct sockaddr_in address = {.sin_family = AF_INET}, peer, own;
    SOCKET listener = WSASocketW(AF_INET, SOCK_STREAM, 0, NULL, 0, 0);
    int size = sizeof(address), on = 1;

    *mine = INVALID_SOCKET;
    *other = WSASocketW(AF_INET, SOCK_STREAM, 0, NULL, 0, 0);
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    if (listener == INVALID_SOCKET || *other == INVALID_SOCKET ||
        bind(listener, (struct sockaddr *)&address, size) || listen(listener, 4) ||
        getsockname(listener, (struct sockaddr *)&address, &size) ||
        connect(*other, (struct sockaddr *)&address, size) || getsockname(*other, (struct sockaddr *)&own, &size))
        return FALSE;
    /* Any program of this computer can connect to it: only our own end counts. */
    for (;;)
    {
        size = sizeof(peer);
        if ((*mine = accept(listener, (struct sockaddr *)&peer, &size)) == INVALID_SOCKET) return FALSE;
        if (peer.sin_port == own.sin_port && peer.sin_addr.s_addr == own.sin_addr.s_addr) break;
        closesocket(*mine);
    }
    closesocket(listener);
    setsockopt(*mine, IPPROTO_TCP, TCP_NODELAY, (char *)&on, sizeof(on));
    setsockopt(*other, IPPROTO_TCP, TCP_NODELAY, (char *)&on, sizeof(on));
    return SetHandleInformation((HANDLE)*mine, HANDLE_FLAG_INHERIT, 0) &&
           SetHandleInformation((HANDLE)*other, HANDLE_FLAG_INHERIT, HANDLE_FLAG_INHERIT);
}

/* The command line after the first argument, by the rules CommandLineToArgvW uses for it. */
static WCHAR *arguments(WCHAR *line)
{
    BOOL quoted = FALSE;
    for (; *line && (quoted || (*line != ' ' && *line != '\t')); line++)
        if (*line == '"') quoted = !quoted;
    while (*line == ' ' || *line == '\t') line++;
    return line;
}

static BOOL start(const WCHAR *rest, const char *streams, const char *size, SOCKET other)
{
    STARTUPINFOW startup = {.cb = sizeof(startup), .dwFlags = STARTF_USESTDHANDLES};
    PROCESS_INFORMATION process;
    WCHAR helper[MAX_PATH], *line, *name;
    DWORD length = GetModuleFileNameW(NULL, helper, MAX_PATH);

    if (!length || length >= MAX_PATH - 16 || !(name = wcsrchr(helper, '\\'))) return FALSE;
    wcscpy(name + 1, HELPER);
    if (!(line = malloc((wcslen(rest) + 64) * sizeof(*line)))) return FALSE;
    wsprintfW(line, HELPER L" %S %S ", streams, size);
    wcscat(line, rest);
    startup.hStdInput = startup.hStdOutput = startup.hStdError = (HANDLE)other;
    if (!CreateProcessW(helper, line, NULL, NULL, TRUE, 0, NULL, NULL, &startup, &process)) return FALSE;
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    free(line);
    return TRUE;
}

int wmain(void)
{
    static char data[LX_FRAME];
    WCHAR *rest = arguments(GetCommandLineW());
    char streams[4] = "ppp", size[32] = "80x25", header[LX_HEADER], *unread = NULL, *larger;
    DWORD in_mode, out_mode, err_mode, length, number, unread_size = 0, status = 1;
    HANDLE reader = NULL, terminal;
    SOCKET other;
    WSADATA wsa;
    BOOL keys;

    in = GetStdHandle(STD_INPUT_HANDLE);
    out = GetStdHandle(STD_OUTPUT_HANDLE);
    err = GetStdHandle(STD_ERROR_HANDLE);
    if (!*rest)
    {
        say(L"Runs a Linux program in the Command Prompt.\r\n\r\nLX program [arguments]\r\n\r\n"
            L"  lx ls -l              lists the current folder\r\n"
            L"  lx uname -a > a.txt   writes what the program says to a file\r\n"
            L"  dir /b | lx sort -r   passes a Windows program's output on\r\n");
        return 2;
    }
    if (GetConsoleMode(out, &out_mode)) streams[1] = 't';
    if (GetConsoleMode(err, &err_mode)) streams[2] = 't';
    keys = GetConsoleMode(in, &in_mode);
    if (keys) streams[0] = 't';
    /* In "lx ls | more" the keys are for more. */
    if (keys && streams[1] == 'p' && GetFileType(out) == FILE_TYPE_PIPE) keys = FALSE, streams[0] = 'n';
    if (!in || in == INVALID_HANDLE_VALUE) streams[0] = 'n';
    console_size(size);
    /* "lx sort > a.txt" still shows what is typed. */
    terminal = streams[1] == 't' ? out : streams[2] == 't' ? err :
               CreateFileW(L"CONOUT$", GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL,
                           OPEN_EXISTING, 0, NULL);

    InitializeCriticalSection(&sending);
    stopped = CreateEventW(NULL, TRUE, FALSE, NULL);
    taken = CreateEventW(NULL, FALSE, FALSE, NULL);
    if (WSAStartup(MAKEWORD(2, 2), &wsa) || !socket_pair(&sock, &other) || !start(rest, streams, size, other))
    {
        say(L"The Linux program could not be started.\r\n");
        return 1;
    }
    closesocket(other);
    SetConsoleCtrlHandler(control, TRUE);
    if (keys)
    {
        SetConsoleMode(in, (in_mode & ~(ENABLE_PROCESSED_INPUT | ENABLE_LINE_INPUT | ENABLE_ECHO_INPUT)) |
                           ENABLE_WINDOW_INPUT);
        reader = CreateThread(NULL, 0, read_keys, NULL, 0, NULL);
    }
    else if (streams[0] == 'p') CloseHandle(CreateThread(NULL, 0, read_file, NULL, 0, NULL));

    while (receive_all(header, LX_HEADER))
    {
        memcpy(&length, header + 1, 4);
        if (length > LX_FRAME || !receive_all(data, length)) break;
        memcpy(&number, data, 4);
        if (header[0] == LX_TERMINAL) write_console(terminal, data, length);
        else if (header[0] == LX_OUTPUT) write_file(out, data, length);
        else if (header[0] == LX_ERROR) write_file(err, data, length);
        else if (header[0] == LX_TAKEN && length == 4)
        {
            InterlockedExchangeAdd(&on_way, -(LONG)number);
            SetEvent(taken);
        }
        else if (header[0] == LX_ENDED)
        {
            SetEvent(stopped);
            if (reader) WaitForSingleObject(reader, INFINITE);
            send_frame(LX_QUIET, NULL, 0);
        }
        else if (header[0] == LX_UNREAD && (larger = realloc(unread, unread_size + length)))
        {
            memcpy((unread = larger) + unread_size, data, length);
            unread_size += length;
        }
        else if (header[0] == LX_STATUS && length == 4)
        {
            status = number;
            break;
        }
    }
    if (keys)
    {
        SetConsoleMode(in, in_mode);
        return_keys(unread, unread_size);
    }
    /* Ended by Ctrl+C: cmd.exe then asks whether to end the batch file. */
    ExitProcess(status == 128 + 2 ? (DWORD)STATUS_CONTROL_C_EXIT : status);
}
