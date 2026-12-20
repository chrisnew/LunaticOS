/* Pairing a device that needs a PIN or a passkey (plans/bluetooth.md, task 6c): the
 * authentication callback and BluetoothSendAuthenticationResponseEx for the methods other
 * than numeric comparison.
 *
 *   bluetooth-auth-test.exe AA:BB:CC:DD:EE:FF METHOD [ANSWER] [paired|failed]
 *
 * METHOD is the authentication method the device should ask for: legacy (a PIN code),
 * passkey (the six digits the device shows, typed here), notification (six digits to type on
 * the device) or comparison. ANSWER is the PIN or the passkey; "-" reads it from the first
 * line of standard input (on the bench the mock prints the passkey only once pairing has
 * started). The last word is the expected outcome (default paired). The probe searches for
 * the device (about 5 s), registers for its authentication requests, pairs it with
 * BluetoothAuthenticateDeviceEx, answers the request it gets and prints a PASS or FAIL line
 * for each step (for a PIN or a passkey also that an empty PIN or a passkey over 999999 is
 * refused with ERROR_INVALID_PARAMETER first). With tools/bench/bluez-mock.py:
 *
 *   bench.sh bt NAME device add old --kind phone --pairing pin --pin 1234
 *   bluetooth-auth-test.exe ADDRESS legacy 1234            every line PASS
 *   bluetooth-auth-test.exe ADDRESS legacy 9999 failed     every line PASS (a wrong PIN)
 *   bench.sh bt NAME device add kb --kind keyboard --pairing display
 *   bluetooth-auth-test.exe ADDRESS notification           every line PASS, after the mock has "typed" it
 *
 * Exit code: 0 when all pass, 1 when one fails, 2 on an error (bad arguments, device not
 * found). Built by tests/build.sh. */
#include <windows.h>
#include <bluetoothapis.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;
static BLUETOOTH_AUTHENTICATION_METHOD expected_method;
static char answer[64];
static HANDLE answered;
static DWORD response_result = ~0u, invalid_result = ~0u;
static BLUETOOTH_AUTHENTICATION_METHOD got_method = -1;
static ULONG got_value;

static void check(const char *what, BOOL ok, const char *detail)
{
    printf("%s %s%s%s\n", ok ? "PASS" : "FAIL", what, detail ? ": " : "", detail ? detail : "");
    if (!ok) failures++;
}

static BOOL CALLBACK auth_callback(void *data, BLUETOOTH_AUTHENTICATION_CALLBACK_PARAMS *params)
{
    BLUETOOTH_AUTHENTICATE_RESPONSE response;

    (void)data;
    memset(&response, 0, sizeof(response));

    got_method = params->authenticationMethod;
    got_value = params->Numeric_Value;
    if (!strcmp(answer, "-"))
    {
        /* The device shows its passkey once pairing has started: its line comes now. */
        char line[64] = "";
        if (fgets(line, sizeof(line), stdin)) line[strcspn(line, "\r\n")] = 0;
        lstrcpynA(answer, line, sizeof(answer));
    }
    response.bthAddressRemote = params->deviceInfo.Address;
    response.authMethod = params->authenticationMethod;
    switch (params->authenticationMethod)
    {
    case BLUETOOTH_AUTHENTICATION_METHOD_LEGACY:
        response.pinInfo.pinLength = 0;
        invalid_result = BluetoothSendAuthenticationResponseEx(NULL, &response);
        response.pinInfo.pinLength = (UCHAR)strlen(answer);
        memcpy(response.pinInfo.pin, answer, response.pinInfo.pinLength);
        break;
    case BLUETOOTH_AUTHENTICATION_METHOD_PASSKEY:
        response.passkeyInfo.passkey = 1000000;
        invalid_result = BluetoothSendAuthenticationResponseEx(NULL, &response);
        response.passkeyInfo.passkey = strtoul(answer, NULL, 10);
        break;
    case BLUETOOTH_AUTHENTICATION_METHOD_PASSKEY_NOTIFICATION:
        printf("type %06lu on the device\n", params->Passkey);
        break;
    case BLUETOOTH_AUTHENTICATION_METHOD_NUMERIC_COMPARISON:
        response.numericCompInfo.NumericValue = params->Numeric_Value;
        break;
    default:
        break;
    }
    response_result = BluetoothSendAuthenticationResponseEx(NULL, &response);
    SetEvent(answered);
    return TRUE;
}

static BOOL find_device(BLUETOOTH_DEVICE_INFO *wanted)
{
    BLUETOOTH_DEVICE_SEARCH_PARAMS search;
    BLUETOOTH_DEVICE_INFO info;
    BLUETOOTH_FIND_RADIO_PARAMS radio_params;
    HBLUETOOTH_RADIO_FIND radio_find;
    HBLUETOOTH_DEVICE_FIND find;
    BOOL found = FALSE;

    memset(&search, 0, sizeof(search));
    memset(&info, 0, sizeof(info));
    search.dwSize = sizeof(search);
    info.dwSize = sizeof(info);

    search.fReturnUnknown = search.fReturnRemembered = search.fReturnConnected = TRUE;
    search.fReturnAuthenticated = TRUE;
    search.fIssueInquiry = TRUE;
    search.cTimeoutMultiplier = 4;
    /* Wine searches only on a given radio (hRadio NULL is a semi-stub there). */
    radio_params.dwSize = sizeof(radio_params);
    if (!(radio_find = BluetoothFindFirstRadio(&radio_params, &search.hRadio))) return FALSE;
    BluetoothFindRadioClose(radio_find);
    find = BluetoothFindFirstDevice(&search, &info);
    CloseHandle(search.hRadio);
    if (!find) return FALSE;
    do {
        if (info.Address.ullLong == wanted->Address.ullLong)
        {
            *wanted = info;
            found = TRUE;
        }
    } while (!found && BluetoothFindNextDevice(find, &info));
    BluetoothFindDeviceClose(find);
    return found;
}

int main(int argc, char **argv)
{
    static const char *methods[] = { "legacy", "oob", "comparison", "notification", "passkey" };
    BLUETOOTH_DEVICE_INFO info;
    HBLUETOOTH_AUTHENTICATION_REGISTRATION registration;
    BOOL expect_paired = TRUE;
    unsigned int b[6];
    char detail[128];
    DWORD ret;
    int i;

    if (argc < 3 || sscanf(argv[1], "%x:%x:%x:%x:%x:%x", &b[5], &b[4], &b[3], &b[2], &b[1], &b[0]) != 6)
    {
        fprintf(stderr, "usage: bluetooth-auth-test.exe AA:BB:CC:DD:EE:FF legacy|passkey|notification|comparison "
                "[ANSWER|-] [paired|failed]\n");
        return 2;
    }
    memset(&info, 0, sizeof(info));
    info.dwSize = sizeof(info);
    for (i = 0; i < 6; i++) info.Address.rgBytes[i] = (BYTE)b[i];
    for (i = 0; i < 5; i++)
        if (!strcmp(argv[2], methods[i])) break;
    if (i == 5 || i == 1)
    {
        fprintf(stderr, "unknown method %s\n", argv[2]);
        return 2;
    }
    expected_method = (BLUETOOTH_AUTHENTICATION_METHOD)(BLUETOOTH_AUTHENTICATION_METHOD_LEGACY + i);
    if (argc > 3) lstrcpynA(answer, argv[3], sizeof(answer));
    if (argc > 4) expect_paired = strcmp(argv[4], "failed") != 0;

    if (!find_device(&info))
    {
        fprintf(stderr, "device %s not found\n", argv[1]);
        return 2;
    }
    printf("device %ls\n", info.szName);
    answered = CreateEventW(NULL, TRUE, FALSE, NULL);
    ret = BluetoothRegisterForAuthenticationEx(&info, &registration, auth_callback, NULL);
    sprintf(detail, "%lu", ret);
    check("BluetoothRegisterForAuthenticationEx", ret == ERROR_SUCCESS, detail);
    if (ret) return 1;

    ret = BluetoothAuthenticateDeviceEx(NULL, NULL, &info, NULL, MITMProtectionRequired);

    i = got_method - BLUETOOTH_AUTHENTICATION_METHOD_LEGACY;
    sprintf(detail, "%s, value %lu", i >= 0 && i < 5 ? methods[i] : "(none)", got_value);
    check("the request's method", got_method == expected_method, detail);
    if (expected_method == BLUETOOTH_AUTHENTICATION_METHOD_LEGACY || expected_method == BLUETOOTH_AUTHENTICATION_METHOD_PASSKEY)
    {
        sprintf(detail, "%lu", invalid_result);
        check(expected_method == BLUETOOTH_AUTHENTICATION_METHOD_LEGACY ? "an empty PIN is refused"
              : "a passkey over 999999 is refused", invalid_result == ERROR_INVALID_PARAMETER, detail);
    }
    sprintf(detail, "%lu", response_result);
    check("BluetoothSendAuthenticationResponseEx", response_result == ERROR_SUCCESS, detail);
    sprintf(detail, "%lu", ret);
    check(expect_paired ? "BluetoothAuthenticateDeviceEx paired it" : "BluetoothAuthenticateDeviceEx failed",
          expect_paired ? ret == ERROR_SUCCESS : ret != ERROR_SUCCESS, detail);
    BluetoothUnregisterAuthentication(registration);
    return failures ? 1 : 0;
}
