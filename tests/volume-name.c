/* GetVolumeNameForVolumeMountPointW for a volume that is given by its device,
 * \\?\GLOBALROOT\Device\CdRom0\: the same name as for its drive letter. XP's
 * shell asks this way which drive a CD recorder is.
 *
 *   volume-name-test.exe        every drive letter; exit code 0 and PASS when all pass
 *
 * The errors are checked for being errors only: Windows' own were not measured. */
#include <windows.h>
#include <stdio.h>
#include <wchar.h>

static int failures;

static void check(int ok, const char *what, const WCHAR *path)
{
    DWORD error = GetLastError();

    if (ok) return;
    failures++;
    printf("FAIL %s %ls (error %lu)\n", what, path, error);
}

static void refused(const WCHAR *path)
{
    WCHAR volume[64];
    BOOL ret;

    SetLastError(0xdeadbeef);
    ret = GetVolumeNameForVolumeMountPointW(path, volume, 64);
    check(!ret && GetLastError() != 0xdeadbeef, "not refused with an error:", path);
}

int main(void)
{
    static WCHAR longer[2000];
    WCHAR root[] = L"A:\\", drive[] = L"A:", device[MAX_PATH], path[MAX_PATH + 32], by_letter[64], by_device[64];
    int drives = 0;
    size_t i;

    for (; root[0] <= 'Z'; root[0]++, drive[0]++)
    {
        /* a network drive or a folder has no volume name */
        if (!QueryDosDeviceW(drive, device, MAX_PATH)) continue;
        if (!GetVolumeNameForVolumeMountPointW(root, by_letter, 64)) continue;
        drives++;
        swprintf(path, ARRAYSIZE(path), L"\\\\?\\GLOBALROOT%ls\\", device);
        by_device[0] = 0;
        check(GetVolumeNameForVolumeMountPointW(path, by_device, 64) && !wcscmp(by_letter, by_device),
              "not the drive's volume:", path);
        printf("%ls %ls type %u: %ls\n", drive, device, GetDriveTypeW(root), by_device);

        /* names of devices have no case */
        _wcsupr(path);
        by_device[0] = 0;
        check(GetVolumeNameForVolumeMountPointW(path, by_device, 64) && !wcscmp(by_letter, by_device),
              "in capitals, not the drive's volume:", path);

        /* the end that is missing, and no room for the name */
        path[wcslen(path) - 1] = 0;
        refused(path);
        wcscat(path, L"\\");
        check(!GetVolumeNameForVolumeMountPointW(path, by_device, 10) && GetLastError() == ERROR_FILENAME_EXCED_RANGE,
              "10 characters are enough for", path);
    }
    check(drives > 0, "no drive with a volume", L"");

    refused(L"\\\\?\\GLOBALROOT\\Device\\CdRom99\\");
    refused(L"\\\\?\\GLOBALROOT\\Device\\");
    refused(L"\\\\?\\GLOBALROOT\\");
    refused(L"C:\\windows\\");
    wcscpy(longer, L"\\\\?\\GLOBALROOT\\Device\\");
    for (i = wcslen(longer); i < ARRAYSIZE(longer) - 2; i++) longer[i] = 'x';
    longer[i] = '\\';
    refused(longer);

    printf("%s: %d drives, %d failures\n", failures ? "FAIL" : "PASS", drives, failures);
    return failures != 0;
}
