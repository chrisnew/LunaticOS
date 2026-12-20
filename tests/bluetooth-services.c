/* A paired device's installed services and its name (plans/bluetooth.md, task 7b):
 * BluetoothEnumerateInstalledServices, as XP's Services page lists them, and
 * BluetoothUpdateDeviceRecord, as XP's General page renames a device.
 *
 *   bluetooth-services-test.exe AA:BB:CC:DD:EE:FF [COUNT]
 *
 * For the paired device with that address it asks for the number of installed
 * services (count 0: ERROR_MORE_DATA when there are any), then for the services
 * themselves (each printed), checks a bad buffer and an unknown device, then
 * renames the device (a name with an umlaut, as Bluetooth names are UTF-8),
 * waits up to 5 s for BluetoothGetDeviceInfo to give the new name, and gives the
 * device its own name back with an empty name. COUNT, if given, is the number of
 * installed services expected (tools/bench/bluez-mock.py's speaker: 4; its phone: 0).
 * Exit code: 0 when all pass, 1 when one fails, 2 on an error (no such paired
 * device). Built by tests/build.sh. */
#include <windows.h>
#include <bluetoothapis.h>
#include <stdio.h>
#include <stdlib.h>

static int failures;

static void check(const char *what, DWORD got, DWORD expected)
{
    printf("%s %s: %lu (expected %lu)\n", got == expected ? "PASS" : "FAIL", what, got, expected);
    if (got != expected) failures++;
}

static BOOL get_info(BLUETOOTH_DEVICE_INFO *info)
{
    BLUETOOTH_FIND_RADIO_PARAMS params = { sizeof(params) };
    HBLUETOOTH_RADIO_FIND find;
    HANDLE radio;
    BOOL found = FALSE;

    if (!(find = BluetoothFindFirstRadio(&params, &radio))) return FALSE;
    do {
        found = BluetoothGetDeviceInfo(radio, info) == ERROR_SUCCESS;
        CloseHandle(radio);
    } while (!found && BluetoothFindNextRadio(find, &radio));
    BluetoothFindRadioClose(find);
    return found;
}

/* Waits up to 5 s for the device's name to become NAME. */
static BOOL name_becomes(BLUETOOTH_DEVICE_INFO *info, const WCHAR *name)
{
    int i;

    for (i = 0; i < 50; i++)
    {
        if (get_info(info) && !lstrcmpW(info->szName, name)) return TRUE;
        Sleep(100);
    }
    return FALSE;
}

int main(int argc, char **argv)
{
    static const WCHAR new_name[] = L"Probe Lautsprecher \x00e4";
    BLUETOOTH_DEVICE_INFO info = {0}, other = {0}, renamed;
    WCHAR own_name[BLUETOOTH_MAX_NAME_SIZE];
    GUID services[32];
    DWORD count, needed, i;
    unsigned int b[6];

    if (argc < 2 || sscanf(argv[1], "%x:%x:%x:%x:%x:%x", &b[5], &b[4], &b[3], &b[2], &b[1], &b[0]) != 6)
    {
        fprintf(stderr, "usage: bluetooth-services-test.exe AA:BB:CC:DD:EE:FF [COUNT]\n");
        return 2;
    }
    info.dwSize = sizeof(info);
    for (i = 0; i < 6; i++) info.Address.rgBytes[i] = (BYTE)b[i];
    if (!get_info(&info) || !info.fAuthenticated)
    {
        fprintf(stderr, "no paired device %s\n", argv[1]);
        return 2;
    }
    lstrcpyW(own_name, info.szName);
    printf("device %ls\n", own_name);

    count = 0;
    needed = BluetoothEnumerateInstalledServices(NULL, &info, &count, NULL);
    check("count 0 asks for more when there are services", needed, count ? ERROR_MORE_DATA : ERROR_SUCCESS);
    printf("installed services: %lu\n", count);
    if (argc > 2) check("the number of installed services", count, strtoul(argv[2], NULL, 10));

    needed = count;
    count = ARRAYSIZE(services);
    check("the services", BluetoothEnumerateInstalledServices(NULL, &info, &count, services), ERROR_SUCCESS);
    check("as many as counted", count, needed);
    for (i = 0; i < count && i < ARRAYSIZE(services); i++)
        printf("  {%08lx-%04x-%04x-%02x%02x-%02x%02x%02x%02x%02x%02x}\n", services[i].Data1, services[i].Data2,
               services[i].Data3, services[i].Data4[0], services[i].Data4[1], services[i].Data4[2],
               services[i].Data4[3], services[i].Data4[4], services[i].Data4[5], services[i].Data4[6],
               services[i].Data4[7]);

    count = 1;
    check("a count without a buffer", BluetoothEnumerateInstalledServices(NULL, &info, &count, NULL),
          ERROR_INVALID_PARAMETER);
    other = info;
    other.Address.ullLong = 0x0000123456789abcULL;
    count = ARRAYSIZE(services);
    check("an unknown device", BluetoothEnumerateInstalledServices(NULL, &other, &count, services), ERROR_SUCCESS);
    check("has none", count, 0);
    other.dwSize = 0;
    check("a wrong size", BluetoothEnumerateInstalledServices(NULL, &other, &count, services),
          ERROR_REVISION_MISMATCH);

    check("UpdateDeviceRecord(NULL)", BluetoothUpdateDeviceRecord(NULL), ERROR_INVALID_PARAMETER);
    check("UpdateDeviceRecord, a wrong size", BluetoothUpdateDeviceRecord(&other), ERROR_REVISION_MISMATCH);
    renamed = info;
    lstrcpyW(renamed.szName, new_name);
    check("rename the device", BluetoothUpdateDeviceRecord(&renamed), ERROR_SUCCESS);
    check("its new name is read back", name_becomes(&renamed, new_name), TRUE);
    printf("name now %ls\n", renamed.szName);
    renamed.szName[0] = 0;
    check("an empty name", BluetoothUpdateDeviceRecord(&renamed), ERROR_SUCCESS);
    check("gives the device's own name back", name_becomes(&renamed, own_name), TRUE);
    printf("name now %ls\n", renamed.szName);
    return failures ? 1 : 0;
}
