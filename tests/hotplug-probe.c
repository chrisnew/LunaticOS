/* Removable drives as a Windows program sees them: USB sticks, memory cards and
 * mounted disc images (Wine patches 0163, 0168-0170), floppy drives and floppy disk images (L0026, L0027, L0028; the XP shell's hotplug UI).
 *
 *   hotplug-probe.exe list [OUT]            every drive but C: and Z:: type, label, file
 *                                           system, size and storage descriptor.
 *                                           Prints PASS when every DRIVE_REMOVABLE
 *                                           drive says its media is removable and
 *                                           that it is on a USB or SD bus (or, for
 *                                           A: and B:, a file), and when
 *                                           a removable drive or CD drive without a
 *                                           disk says ERROR_NOT_READY everywhere
 *   hotplug-probe.exe watch SECONDS [OUT]   the WM_DEVICECHANGE messages a top-level
 *                                           window gets, as they come
 *   hotplug-probe.exe eject LETTER [OUT] [watch] [disk]
 *                                           IOCTL_STORAGE_EJECT_MEDIA to the volume,
 *                                           as the Safely Remove Hardware icon sends. watch: with
 *                                           the drive's folder watched, as by a window of Explorer.
 *                                           disk: IOCTL_DISK_EJECT_MEDIA, as XP's shell sends for a CD
 *   hotplug-probe.exe held LETTER [OUT]     ejects a writable stick that this program watches
 *                                           for changes (as Explorer's windows do), first with
 *                                           a file open on it: PASS when lock, dismount and
 *                                           eject are refused then, the file stays usable and
 *                                           the watch goes on, and the eject works with the
 *                                           watch alone (Wine patch L0113). On a real XP the
 *                                           dismount is not refused
 *
 *   hotplug-probe.exe refused LETTER [OUT]  the same for a stick that a Linux program uses: PASS
 *                                           when the eject is refused and the watch goes on
 *
 * OUT is a file for the output, which a program started without a console loses.
 * It uses public APIs only, so it also runs on a real XP. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <winioctl.h>
#include <dbt.h>
#include <shellapi.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>

static FILE *out;
static ULONGLONG started;

static void say(const char *format, ...)
{
    va_list args;
    va_start(args, format);
    vfprintf(out, format, args);
    va_end(args);
    fflush(out);
}

/* The volume's device, \\?\Volume{GUID}, which XP's Eject opens too. */
static HANDLE open_volume(WCHAR letter, DWORD access)
{
    WCHAR root[] = L"A:\\", name[64];
    root[0] = letter;
    if (!GetVolumeNameForVolumeMountPointW(root, name, ARRAYSIZE(name))) return INVALID_HANDLE_VALUE;
    name[wcslen(name) - 1] = 0;
    return CreateFileW(name, access, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
}

static DWORD ask(HANDLE volume, DWORD code)
{
    DWORD done;
    return DeviceIoControl(volume, code, NULL, 0, NULL, 0, &done, NULL) ? 0 : GetLastError();
}

static BOOL check(const char *what, BOOL ok)
{
    say("%s %s (error %lu)\n", ok ? "ok  " : "FAIL", what, GetLastError());
    return ok;
}

static BOOL touch(const WCHAR *path)
{
    HANDLE file = CreateFileW(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    if (file == INVALID_HANDLE_VALUE) return FALSE;
    return CloseHandle(file);
}

static BOOL held(WCHAR letter)
{
    WCHAR root[] = L"A:\\", path[] = L"A:\\held.txt", other[] = L"A:\\other.txt";
    HANDLE watch, file, volume = open_volume(letter, GENERIC_READ);
    DWORD done, error;
    BOOL ok = TRUE;

    root[0] = path[0] = other[0] = letter;
    DeleteFileW(path);
    watch = FindFirstChangeNotificationW(root, FALSE, FILE_NOTIFY_CHANGE_FILE_NAME);
    ok &= check("the volume opens and can be watched", volume != INVALID_HANDLE_VALUE && watch != INVALID_HANDLE_VALUE);
    file = CreateFileW(path, GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_ALWAYS, 0, NULL);
    ok &= check("a file on it opens", file != INVALID_HANDLE_VALUE);
    ok &= check("the watch tells of it", !WaitForSingleObject(watch, 2000) && FindNextChangeNotification(watch));

    error = ask(volume, FSCTL_LOCK_VOLUME);
    ok &= check("lock with a file open: refused", error == ERROR_ACCESS_DENIED);
    error = ask(volume, FSCTL_DISMOUNT_VOLUME);
    ok &= check("dismount with a file open: refused", error == ERROR_ACCESS_DENIED);
    error = ask(volume, IOCTL_STORAGE_EJECT_MEDIA);
    ok &= check("eject with a file open: refused", error == ERROR_BUSY);
    ok &= check("the file can still be written", WriteFile(file, "held", 4, &done, NULL) && done == 4);
    CloseHandle(file);

    while (!WaitForSingleObject(watch, 300)) FindNextChangeNotification(watch);
    ok &= check("another file is made", touch(other));
    ok &= check("the watch still tells of it", !WaitForSingleObject(watch, 2000) && FindNextChangeNotification(watch));
    ok &= check("and of its end", DeleteFileW(other) && !WaitForSingleObject(watch, 2000));
    FindNextChangeNotification(watch);

    error = ask(volume, FSCTL_LOCK_VOLUME);
    ok &= check("lock with only the watch: granted", !error);
    ask(volume, FSCTL_UNLOCK_VOLUME);
    error = ask(volume, IOCTL_STORAGE_EJECT_MEDIA);
    ok &= check("eject with only the watch: done", !error);
    CloseHandle(volume);
    FindCloseChangeNotification(watch);
    say("%s\n", ok ? "PASS" : "FAIL");
    return ok;
}

static BOOL refused(WCHAR letter)
{
    WCHAR root[] = L"A:\\", other[] = L"A:\\other.txt";
    HANDLE watch, volume = open_volume(letter, GENERIC_READ);
    DWORD error;
    BOOL ok = TRUE;

    root[0] = other[0] = letter;
    watch = FindFirstChangeNotificationW(root, FALSE, FILE_NOTIFY_CHANGE_FILE_NAME);
    error = ask(volume, IOCTL_STORAGE_EJECT_MEDIA);
    ok &= check("eject: refused", error == ERROR_BUSY);
    ok &= check("a file is made", touch(other));
    ok &= check("the watch still tells of it", !WaitForSingleObject(watch, 2000) && FindNextChangeNotification(watch));
    ok &= check("and of its end", DeleteFileW(other) && !WaitForSingleObject(watch, 2000));
    CloseHandle(volume);
    FindCloseChangeNotification(watch);
    say("%s\n", ok ? "PASS" : "FAIL");
    return ok;
}

/* Prints a drive; returns FALSE for a removable drive described as something else. */
static BOOL describe(WCHAR letter)
{
    static const char *types[] = {"unknown", "no root", "removable", "fixed", "remote", "cdrom", "ramdisk"};
    WCHAR root[] = L"A:\\", label[64] = L"", fs[32] = L"";
    DWORD serial = 0, done, type;
    ULARGE_INTEGER free_bytes, total;
    BOOL ok = TRUE, ready = TRUE;
    HANDLE volume;

    root[0] = letter;
    type = GetDriveTypeW(root);
    say("%c: %s", (char)letter, type < ARRAYSIZE(types) ? types[type] : "?");
    if (GetVolumeInformationW(root, label, ARRAYSIZE(label), &serial, NULL, NULL, fs, ARRAYSIZE(fs)))
        say(", label '%ls', volume serial %08lx, %ls", label, serial, fs);
    else
    {
        DWORD error = GetLastError(), root_error, file_error, new_error;
        WCHAR path[] = L"A:\\folder\\file.txt";
        path[0] = letter;
        root_error = GetFileAttributesW(root) == INVALID_FILE_ATTRIBUTES ? GetLastError() : 0;
        file_error = GetFileAttributesW(path) == INVALID_FILE_ATTRIBUTES ? GetLastError() : 0;
        wcscpy(path + 3, L"new.txt");
        volume = CreateFileW(path, GENERIC_WRITE, 0, NULL, CREATE_NEW, 0, NULL);
        new_error = volume == INVALID_HANDLE_VALUE ? GetLastError() : 0;
        if (volume != INVALID_HANDLE_VALUE) CloseHandle(volume);
        say(", no volume (error %lu; its root %lu, a file %lu, a new file %lu)", error, root_error, file_error,
            new_error);
        if (type == DRIVE_REMOVABLE || type == DRIVE_CDROM)
            ready = error == ERROR_NOT_READY && root_error == ERROR_NOT_READY && file_error == ERROR_NOT_READY &&
                    new_error == ERROR_NOT_READY;
    }
    if (GetDiskFreeSpaceExW(root, NULL, &total, &free_bytes))
        say(", %llu of %llu MB free", free_bytes.QuadPart >> 20, total.QuadPart >> 20);
    say("\n");

    volume = open_volume(letter, 0);
    if (volume != INVALID_HANDLE_VALUE)
    {
        STORAGE_PROPERTY_QUERY query = {StorageDeviceProperty, PropertyStandardQuery, {0}};
        union { STORAGE_DEVICE_DESCRIPTOR d; char bytes[1024]; } answer;
        memset(&answer, 0, sizeof(answer));
        if (DeviceIoControl(volume, IOCTL_STORAGE_QUERY_PROPERTY, &query, sizeof(query), &answer, sizeof(answer),
                            &done, NULL))
        {
            STORAGE_DEVICE_DESCRIPTOR *d = &answer.d;
#define TEXT_AT(offset) ((offset) && (offset) < sizeof(answer) ? answer.bytes + (offset) : "")
            say("    removable media %d, bus %d, vendor '%s', product '%s', serial '%s'\n", d->RemovableMedia,
                d->BusType, TEXT_AT(d->VendorIdOffset), TEXT_AT(d->ProductIdOffset),
                TEXT_AT(d->SerialNumberOffset));
            if (type == DRIVE_REMOVABLE) ok = d->RemovableMedia && (d->BusType == 7 || d->BusType == 12 ||
                                                                  (letter < 'C' && d->BusType == 15));
        }
        else say("    no storage descriptor (error %lu)\n", GetLastError());
        CloseHandle(volume);
    }
    else
    {
        say("    the volume cannot be opened (error %lu)\n", GetLastError());
        ok = type != DRIVE_REMOVABLE;
    }
    return ok && ready;
}

static LRESULT CALLBACK window_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == WM_DEVICECHANGE)
    {
        const DEV_BROADCAST_HDR *header = (const DEV_BROADCAST_HDR *)lparam;
        say("%6.2f ", (GetTickCount64() - started) / 1000.0);
        if (wparam == DBT_DEVICEARRIVAL) say("arrival");
        else if (wparam == DBT_DEVICEREMOVECOMPLETE) say("removed");
        else say("event %#x", (unsigned)wparam);
        if ((wparam == DBT_DEVICEARRIVAL || wparam == DBT_DEVICEREMOVECOMPLETE) && header &&
            header->dbch_devicetype == DBT_DEVTYP_VOLUME)
        {
            const DEV_BROADCAST_VOLUME *volume = (const DEV_BROADCAST_VOLUME *)header;
            say(" volume mask %#lx flags %#x:", volume->dbcv_unitmask, volume->dbcv_flags);
            for (int i = 0; i < 26; i++)
                if (volume->dbcv_unitmask & (1u << i)) say(" %c", 'A' + i);
            say("\n");
        }
        else say("\n");
        return TRUE;
    }
    if (message == WM_TIMER)
    {
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(window, message, wparam, lparam);
}

int main(void)
{
    int argc;
    WCHAR **argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    const WCHAR *verb = argc > 1 ? argv[1] : L"list";
    int out_at = wcscmp(verb, L"list") ? 3 : 2;

    SetErrorMode(SEM_FAILCRITICALERRORS);
    out = argc > out_at ? _wfopen(argv[out_at], L"w") : stdout;
    if (!out) return 2;
    started = GetTickCount64();

    if (!wcscmp(verb, L"watch") && argc > 2)
    {
        WNDCLASSW cls = {.lpfnWndProc = window_proc, .lpszClassName = L"HotplugProbe",
                         .hInstance = GetModuleHandleW(NULL)};
        MSG message;
        HWND window;
        RegisterClassW(&cls);
        window = CreateWindowW(cls.lpszClassName, L"Hotplug probe", WS_POPUP, 0, 0, 0, 0, NULL, NULL,
                               cls.hInstance, NULL);
        SetTimer(window, 1, _wtoi(argv[2]) * 1000, NULL);
        say("watching\n");
        while (GetMessageW(&message, NULL, 0, 0)) DispatchMessageW(&message);
        say("done\n");
        return 0;
    }
    if (!wcscmp(verb, L"held") && argc > 2) return !held(argv[2][0]);
    if (!wcscmp(verb, L"refused") && argc > 2) return !refused(argv[2][0]);
    if (!wcscmp(verb, L"eject") && argc > 2)
    {
        HANDLE volume = open_volume(argv[2][0], GENERIC_READ), watch = NULL;
        DWORD done, error = 0, code = IOCTL_STORAGE_EJECT_MEDIA;
        WCHAR root[] = L"A:\\";

        root[0] = argv[2][0];
        for (int i = 4; i < argc; i++)
        {
            if (!wcscmp(argv[i], L"disk")) code = IOCTL_DISK_EJECT_MEDIA;
            else if ((watch = FindFirstChangeNotificationW(root, TRUE, FILE_NOTIFY_CHANGE_FILE_NAME)) == INVALID_HANDLE_VALUE)
                say("cannot watch %ls\n", root);
        }
        if (volume == INVALID_HANDLE_VALUE)
        {
            say("open: error %lu\n", GetLastError());
            return 1;
        }
        if (!DeviceIoControl(volume, code, NULL, 0, NULL, 0, &done, NULL)) error = GetLastError();
        say("eject: error %lu after %.2f s\n", error, (GetTickCount64() - started) / 1000.0);
        return error != 0;
    }
    {
        DWORD drives = GetLogicalDrives();
        BOOL ok = TRUE;
        for (int i = 0; i < 26; i++)
            if (drives & (1u << i) && i != 2 && i != 'Z' - 'A') ok &= describe(L'A' + i);
        say("%s\n", ok ? "PASS" : "FAIL");
        return !ok;
    }
}
