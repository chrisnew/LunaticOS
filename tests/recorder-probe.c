/* Lists the drives that write CDs, by the device interface that XP's shell finds them with (Wine patch L0101).
 *
 *   i686-w64-mingw32-gcc -O2 -o recorder-probe.exe tests/recorder-probe.c -lsetupapi
 *   wine recorder-probe.exe
 *
 * For each: its name, whether "imapi" is among its lower filters, the device number the interface's path gives when it
 * is opened as the shell does, and the drive letter with the same number. Ends with the number of drives as exit status.
 */
#define WINVER 0x0501
#define _WIN32_WINNT 0x0501
#include <windows.h>
#include <initguid.h>
#include <setupapi.h>
#include <winioctl.h>
#include <stdio.h>

DEFINE_GUID( recorder_class, 0x1186654d, 0x47b8, 0x48b9, 0xbe, 0xb9, 0x7d, 0xf1, 0x13, 0xae, 0x3c, 0x67 );

static int device_number( const char *path, DWORD access, STORAGE_DEVICE_NUMBER *number )
{
    DWORD size, ok;
    HANDLE file = CreateFileA( path, access, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, 0 );

    if (file == INVALID_HANDLE_VALUE) return 0;
    ok = DeviceIoControl( file, IOCTL_STORAGE_GET_DEVICE_NUMBER, NULL, 0, number, sizeof(*number), &size, NULL );
    CloseHandle( file );
    return ok;
}

int main(void)
{
    HDEVINFO set = SetupDiGetClassDevsA( &recorder_class, NULL, NULL, DIGCF_PRESENT | DIGCF_DEVICEINTERFACE );
    SP_DEVICE_INTERFACE_DATA interface_data = { sizeof(interface_data) };
    int count = 0;

    while (SetupDiEnumDeviceInterfaces( set, NULL, &recorder_class, count, &interface_data ))
    {
        union { SP_DEVICE_INTERFACE_DETAIL_DATA_A data; char buffer[512]; } detail;
        SP_DEVINFO_DATA device = { sizeof(device) };
        STORAGE_DEVICE_NUMBER number, other;
        char name[128] = "", filters[128] = "", *filter, letter[] = "\\\\.\\A:";
        int imapi = 0;

        count++;
        detail.data.cbSize = sizeof(detail.data);
        if (!SetupDiGetDeviceInterfaceDetailA( set, &interface_data, &detail.data, sizeof(detail), NULL, &device ))
        {
            printf( "%d: no detail, error %lu\n", count, GetLastError() );
            continue;
        }
        SetupDiGetDeviceRegistryPropertyA( set, &device, SPDRP_FRIENDLYNAME, NULL, (BYTE *)name, sizeof(name) - 1, NULL );
        SetupDiGetDeviceRegistryPropertyA( set, &device, SPDRP_LOWERFILTERS, NULL, (BYTE *)filters, sizeof(filters) - 2, NULL );
        for (filter = filters; *filter; filter += strlen( filter ) + 1) if (!lstrcmpiA( filter, "imapi" )) imapi = 1;
        printf( "%d: %s \"%s\", %s", count, detail.data.DevicePath, name, imapi ? "imapi" : "no imapi filter" );
        if (!device_number( detail.data.DevicePath, GENERIC_READ | GENERIC_WRITE, &number ))
        {
            printf( ", does not open: error %lu\n", GetLastError() );
            continue;
        }
        printf( ", device type %lu number %lu", number.DeviceType, number.DeviceNumber );
        for (letter[4] = 'A'; letter[4] <= 'Z'; letter[4]++)
            if (GetDriveTypeA( letter + 4 ) == DRIVE_CDROM && device_number( letter, 0, &other ) &&
                other.DeviceType == number.DeviceType && other.DeviceNumber == number.DeviceNumber) printf( ", %s", letter + 4 );
        printf( "\n" );
    }
    if (!count) printf( "no drive that writes\n" );
    SetupDiDestroyDeviceInfoList( set );
    return count;
}
