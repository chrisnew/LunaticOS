/* What a Win32 program sees of Bluetooth (plans/bluetooth.md, task 2): the radios, with
 * BluetoothGetRadioInfo, and the devices each one knows, with BluetoothFindFirstDevice.
 *
 *   bluetooth-radio-test.exe [SECONDS]
 *
 * With SECONDS (1 to 48), the device search also runs an inquiry of about that long
 * (fIssueInquiry, cTimeoutMultiplier = SECONDS / 1.28), as XP's Add Bluetooth Device Wizard does.
 * Exit code: 0 with at least one radio, 1 with none, 2 on an error. Built by tests/build.sh. */
#include <windows.h>
#include <bluetoothapis.h>
#include <stdio.h>
#include <stdlib.h>

static void address(const BLUETOOTH_ADDRESS *a, char *out)
{
    sprintf(out, "%02X:%02X:%02X:%02X:%02X:%02X", a->rgBytes[5], a->rgBytes[4], a->rgBytes[3],
            a->rgBytes[2], a->rgBytes[1], a->rgBytes[0]);
}

static void time_of(const SYSTEMTIME *t, char *out)
{
    if (!t->wYear) strcpy(out, "-");
    else sprintf(out, "%04u-%02u-%02u %02u:%02u", t->wYear, t->wMonth, t->wDay, t->wHour, t->wMinute);
}

static void devices(HANDLE radio, int seconds)
{
    BLUETOOTH_DEVICE_SEARCH_PARAMS search = {0};
    BLUETOOTH_DEVICE_INFO info = {0};
    HBLUETOOTH_DEVICE_FIND find;
    DWORD start = GetTickCount();
    int count = 0;

    search.dwSize = sizeof(search);
    info.dwSize = sizeof(info);
    search.fReturnAuthenticated = search.fReturnRemembered = search.fReturnUnknown = search.fReturnConnected = TRUE;
    search.fIssueInquiry = seconds > 0;
    search.cTimeoutMultiplier = seconds > 0 ? (UCHAR)(seconds * 100 / 128 ? seconds * 100 / 128 : 1) : 0;
    search.hRadio = radio;
    find = BluetoothFindFirstDevice(&search, &info);
    if (!find)
    {
        DWORD error = GetLastError();
        printf("  devices: none (error %lu) after %lu ms\n", error, GetTickCount() - start);
        return;
    }
    do
    {
        char a[18], seen[20], used[20];
        address(&info.Address, a);
        time_of(&info.stLastSeen, seen);
        time_of(&info.stLastUsed, used);
        printf("  device %s \"%ls\" class 0x%06lx connected=%d remembered=%d authenticated=%d seen=%s used=%s\n",
               a, info.szName, info.ulClassofDevice, info.fConnected, info.fRemembered, info.fAuthenticated,
               seen, used);
        count++;
        info.dwSize = sizeof(info);
    } while (BluetoothFindNextDevice(find, &info));
    printf("  devices: %d after %lu ms (last error %lu)\n", count, GetTickCount() - start, GetLastError());
    BluetoothFindDeviceClose(find);
}

int main(int argc, char **argv)
{
    BLUETOOTH_FIND_RADIO_PARAMS params = {sizeof(params)};
    int seconds = argc > 1 ? atoi(argv[1]) : 0, radios = 0;
    HBLUETOOTH_RADIO_FIND find;
    HANDLE radio;

    setvbuf(stdout, NULL, _IONBF, 0);
    find = BluetoothFindFirstRadio(&params, &radio);
    if (!find)
    {
        DWORD error = GetLastError();
        printf("radios: none (error %lu)\n", error);
        return error == ERROR_NO_MORE_ITEMS ? 1 : 2;
    }
    do
    {
        BLUETOOTH_RADIO_INFO info = {0};
        DWORD error;
        char a[18];

        info.dwSize = sizeof(info);
        error = BluetoothGetRadioInfo(radio, &info);
        if (error)
        {
            printf("radio: BluetoothGetRadioInfo error %lu\n", error);
            CloseHandle(radio);
            continue;
        }
        address(&info.address, a);
        printf("radio %s \"%ls\" class 0x%06lx subversion 0x%04x manufacturer %u discoverable=%d connectable=%d\n",
               a, info.szName, info.ulClassofDevice, info.lmpSubversion, info.manufacturer,
               BluetoothIsDiscoverable(radio), BluetoothIsConnectable(radio));
        devices(radio, seconds);
        CloseHandle(radio);
        radios++;
    } while (BluetoothFindNextRadio(find, &radio));
    BluetoothFindRadioClose(find);
    printf("radios: %d\n", radios);
    return 0;
}
