/* Format a drive through fmifs.dll, as XP's shell32 does, without its dialog
 * (xp-explorer/helpers/fmifs.c, plans/floppy.md).
 *
 *   format-probe.exe query DRIVE              the media QuerySupportedMedia offers
 *   format-probe.exe erase DRIVE LABEL [full] format it: IT ERASES THE DISK
 *
 * It prints each packet the callback gets; with LABEL "CANCEL" the callback asks
 * to stop at once. For the bench and tools/floppy-vm.sh only. */
#include <windows.h>
#include <stdio.h>

static const char *const packets[] = {"PercentCompleted", "FormatReport", "InsertDisk", "IncompatibleFileSystem",
    "FormattingDestination", "IncompatibleMedia", "AccessDenied", "MediaWriteProtected", "CantLock", "CantQuickFormat",
    "IoError", "Finished", "BadLabel"};
static BOOL cancel;

static BOOLEAN WINAPI callback(DWORD type, ULONG size, void *data)
{
    static ULONG last = ~0u;
    ULONG value = size >= 4 ? *(ULONG *)data : size ? *(BYTE *)data : 0;

    if (type || value != last) printf("%s %lu\n", type < ARRAYSIZE(packets) ? packets[type] : "?", value);
    if (!type) last = value;
    fflush(stdout);
    return !cancel;
}

int wmain(int argc, WCHAR **argv)
{
    HMODULE fmifs = LoadLibraryW(L"fmifs.dll");
    BOOLEAN (WINAPI *query)(WCHAR *, DWORD *, ULONG, ULONG *) = (void *)GetProcAddress(fmifs, "QuerySupportedMedia");
    void (WINAPI *format)(WCHAR *, DWORD, const WCHAR *, WCHAR *, BOOLEAN, ULONG, void *) =
        (void *)GetProcAddress(fmifs, "FormatEx");
    DWORD media[16] = {0}, count = 0, serial = 0;
    WCHAR label[32] = L"";

    if (!query || !format || argc < 3) return printf("no fmifs.dll, or no arguments\n"), 1;
    if (!wcscmp(argv[1], L"query"))
    {
        BOOLEAN ret = query(argv[2], media, ARRAYSIZE(media), &count);
        return printf("%ls: %d, %lu media, the first %lu\n", argv[2], ret, count, media[0]), 0;
    }
    if (wcscmp(argv[1], L"erase") || argc < 4) return 1;
    cancel = !wcscmp(argv[3], L"CANCEL");
    format(argv[2], 8, L"FAT", argv[3], argc < 5, 0, callback);
    if (GetVolumeInformationW(argv[2], label, ARRAYSIZE(label), &serial, NULL, NULL, NULL, 0))
        printf("%ls is '%ls', %08lx\n", argv[2], label, serial);
    else printf("%ls: error %lu\n", argv[2], GetLastError());
    return 0;
}
