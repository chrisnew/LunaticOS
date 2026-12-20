/* BluetoothSetServiceState on a paired device (plans/bluetooth.md, task 6b): connecting and
 * disconnecting one of its services, as XP's Add Bluetooth Device Wizard does after pairing.
 *
 *   bluetooth-service-test.exe AA:BB:CC:DD:EE:FF
 *
 * For the paired device with that address it enables the A2DP audio sink service twice,
 * disables it twice, and enables a service it has no reason to offer (OBEX Object Push on a
 * speaker; Microsoft documents ERROR_SERVICE_DOES_NOT_EXIST for that), then prints each
 * result. On the bench with tools/bench/bluez-mock.py's speaker every line says PASS. Exit code: 0 when all pass, 1 when one fails, 2 on an error (no such
 * paired device). Built by tests/build.sh. */
#include <windows.h>
#include <bluetoothapis.h>
#include <stdio.h>

static const GUID audio_sink = { 0x0000110b, 0x0000, 0x1000, { 0x80, 0x00, 0x00, 0x80, 0x5f, 0x9b, 0x34, 0xfb } };
static const GUID object_push = { 0x00001105, 0x0000, 0x1000, { 0x80, 0x00, 0x00, 0x80, 0x5f, 0x9b, 0x34, 0xfb } };

static int failures;

static void check(const char *what, DWORD got, DWORD expected)
{
    printf("%s %s: %lu (expected %lu)\n", got == expected ? "PASS" : "FAIL", what, got, expected);
    if (got != expected) failures++;
}

int main(int argc, char **argv)
{
    BLUETOOTH_DEVICE_INFO info = {0};
    unsigned int b[6];
    int i;

    if (argc < 2 || sscanf(argv[1], "%x:%x:%x:%x:%x:%x", &b[5], &b[4], &b[3], &b[2], &b[1], &b[0]) != 6)
    {
        fprintf(stderr, "usage: bluetooth-service-test.exe AA:BB:CC:DD:EE:FF\n");
        return 2;
    }
    info.dwSize = sizeof(info);
    for (i = 0; i < 6; i++) info.Address.rgBytes[i] = (BYTE)b[i];
    if (BluetoothGetDeviceInfo(NULL, &info) != ERROR_SUCCESS || !info.fAuthenticated)
    {
        HANDLE radio;
        BLUETOOTH_FIND_RADIO_PARAMS params = { sizeof(params) };
        HBLUETOOTH_RADIO_FIND find = BluetoothFindFirstRadio(&params, &radio);

        if (!find || BluetoothGetDeviceInfo(radio, &info) != ERROR_SUCCESS || !info.fAuthenticated)
        {
            fprintf(stderr, "no paired device %s\n", argv[1]);
            return 2;
        }
        BluetoothFindRadioClose(find);
        CloseHandle(radio);
    }
    printf("device %ls\n", info.szName);

    check("enable the audio sink", BluetoothSetServiceState(NULL, &info, &audio_sink, BLUETOOTH_SERVICE_ENABLE),
          ERROR_SUCCESS);
    check("enable it again (already connected)",
          BluetoothSetServiceState(NULL, &info, &audio_sink, BLUETOOTH_SERVICE_ENABLE), ERROR_SUCCESS);
    check("disable it", BluetoothSetServiceState(NULL, &info, &audio_sink, BLUETOOTH_SERVICE_DISABLE), ERROR_SUCCESS);
    check("disable it again (not connected)",
          BluetoothSetServiceState(NULL, &info, &audio_sink, BLUETOOTH_SERVICE_DISABLE), ERROR_SUCCESS);
    check("enable a service the device does not offer",
          BluetoothSetServiceState(NULL, &info, &object_push, BLUETOOTH_SERVICE_ENABLE), ERROR_SERVICE_DOES_NOT_EXIST);
    check("an unknown flag", BluetoothSetServiceState(NULL, &info, &audio_sink, 0x10), ERROR_INVALID_PARAMETER);
    return failures ? 1 : 0;
}
