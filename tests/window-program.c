/* The program that a taskbar finds behind a window (Wine L0080, 32-bit).
 *
 * XP's taskbar groups its buttons by the path of each window's program, which
 * it reads from the loader data of the window's process: GetWindowThreadProcessId,
 * OpenProcess, ProcessBasicInformation, then PEB.Ldr, the first module and its
 * FullDllName. The proxy's frames stand for Linux programs: a window's property
 * Win4WineProgram points, in its process, to a pointer to another module list.
 *
 * This program makes two windows, one with the property, and reads their
 * programs from a second process, before and after that one registered for the
 * shell hook as a taskbar does. On a real XP (no property is read there) the
 * check marked * fails, and only that one. */
#include <windows.h>
#include <winternl.h>
#include <stdio.h>
#include <wchar.h>

#define FAKE L"C:\\xp\\linux-programs\\some-program.exe"
static int failures;

static BOOL program_of(HWND hwnd, WCHAR *path, BOOL other_window_last, HWND other)
{
    PROCESS_BASIC_INFORMATION info;
    BYTE *ldr = NULL, *entry = NULL, data[0x50] = {0};
    DWORD pid = 0;
    HANDLE process;
    BOOL ok;
    GetWindowThreadProcessId(hwnd, &pid);
    if (other_window_last) GetWindowThreadProcessId(other, &pid);
    if (!(process = OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_VM_READ, FALSE, pid))) return FALSE;
    ok = !NtQueryInformationProcess(process, ProcessBasicInformation, &info, sizeof(info), NULL) &&
         ReadProcessMemory(process, (BYTE *)info.PebBaseAddress + 0x0c, &ldr, sizeof(ldr), NULL) &&
         ReadProcessMemory(process, ldr + 0x14, &entry, sizeof(entry), NULL) && /* in memory order */
         ReadProcessMemory(process, entry - 8, data, sizeof(data), NULL) &&
         ReadProcessMemory(process, *(void **)(data + 0x28), path, *(USHORT *)(data + 0x26), NULL);
    CloseHandle(process);
    return ok;
}

static void check(const char *what, HWND hwnd, BOOL last, HWND other, BOOL fake)
{
    WCHAR path[MAX_PATH] = {0}, own[MAX_PATH];
    BOOL ok = program_of(hwnd, path, last, other);
    GetModuleFileNameW(NULL, own, MAX_PATH);
    ok = ok && !lstrcmpiW(path, fake ? FAKE : own);
    printf("%s: %s: %ls\n", ok ? "PASS" : "FAIL", what, path);
    if (!ok) ++failures;
}

int wmain(int argc, WCHAR **argv)
{
    static struct { BYTE *ldr; BYTE data[0x40], entry[0x80]; } program;
    static const unsigned lists[] = {0x0c, 0x14, 0x1c};
    WCHAR line[MAX_PATH + 64], self[MAX_PATH];
    STARTUPINFOW startup = {.cb = sizeof(startup)};
    PROCESS_BASIC_INFORMATION info;
    PROCESS_INFORMATION child;
    HWND with, without;
    DWORD code = 1;
    BYTE *own;
    MSG msg;
    unsigned i;

    if (argc == 3)
    {
        HWND mine;
        with = (HWND)(ULONG_PTR)wcstoul(argv[1], NULL, 16);
        without = (HWND)(ULONG_PTR)wcstoul(argv[2], NULL, 16);
        check("not a taskbar: the real program", with, FALSE, NULL, FALSE);
        mine = CreateWindowW(L"STATIC", L"", 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL);
        RegisterShellHookWindow(mine);
        check("a taskbar: the window's program *", with, FALSE, NULL, TRUE);
        check("a window without one", without, FALSE, NULL, FALSE);
        check("a window without one, asked after one with", with, TRUE, without, FALSE);
        DeregisterShellHookWindow(mine);
        printf("%s\n", failures ? "FAIL" : "PASS");
        return failures != 0;
    }
    if (NtQueryInformationProcess(GetCurrentProcess(), ProcessBasicInformation, &info, sizeof(info), NULL)) return 2;
    own = *(BYTE **)((BYTE *)info.PebBaseAddress + 0x0c);
    memcpy(program.data, own, 0x24);
    memcpy(program.entry, *(BYTE **)(own + 0x0c), sizeof(program.entry));
    for (i = 0; i < 3; ++i)
    {
        void **head = (void **)(program.data + lists[i]), **link = (void **)(program.entry + i * 8);
        head[0] = head[1] = link;
        link[0] = link[1] = head;
    }
    *(USHORT *)(program.entry + 0x24) = sizeof(FAKE) - sizeof(WCHAR);
    *(USHORT *)(program.entry + 0x26) = sizeof(FAKE);
    *(const WCHAR **)(program.entry + 0x28) = FAKE;
    program.ldr = program.data;
    with = CreateWindowW(L"STATIC", L"with", 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL);
    without = CreateWindowW(L"STATIC", L"without", 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL);
    SetPropW(with, L"Win4WineProgram", &program);
    GetModuleFileNameW(NULL, self, MAX_PATH);
    swprintf(line, MAX_PATH + 64, L"\"%ls\" %lx %lx", self, (unsigned long)(ULONG_PTR)with, (unsigned long)(ULONG_PTR)without);
    fflush(stdout);
    if (!CreateProcessW(self, line, NULL, NULL, TRUE, 0, NULL, NULL, &startup, &child)) return 2;
    while (MsgWaitForMultipleObjects(1, &child.hProcess, FALSE, 20000, QS_ALLINPUT) == WAIT_OBJECT_0 + 1)
        while (PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE)) DispatchMessageW(&msg);
    GetExitCodeProcess(child.hProcess, &code);
    return code;
}
