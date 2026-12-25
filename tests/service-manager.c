/* What XP's Services console asks Wine's service manager (Wine patches L0032 and
 * L0033): the failure actions behind the Recovery tab, and that the services
 * everything else rests on refuse to be stopped.
 *
 *   service-manager-test.exe
 *
 * Prints PASS or FAIL for each check; the exit code is the number of failures.
 * It starts the three services if they do not run, and stops them only if a check
 * fails. Run it in the bench's session: in a new prefix the services cannot be
 * started for a while (error 1055). The checks hold on a real XP too. */
#include <windows.h>
#include <stdio.h>

static int failures;

static void check(BOOL ok, const char *what)
{
    printf("%s %s (error %lu)\n", ok ? "PASS" : "FAIL", what, GetLastError());
    failures += !ok;
}

int main(void)
{
    static const char *const fixed[] = {"RpcSs", "PlugPlay", "Eventlog"};
    SC_HANDLE manager = OpenSCManagerA(NULL, NULL, SC_MANAGER_CONNECT), service;
    SERVICE_FAILURE_ACTIONSW *wide;
    SERVICE_FAILURE_ACTIONSA *ansi;
    BYTE buffer[1024];
    SERVICE_STATUS status;
    char text[80];
    DWORD size;

    wide = (void *)buffer;
    ansi = (void *)buffer;
    service = OpenServiceA(manager, "Spooler", SERVICE_QUERY_CONFIG);
    check(service != NULL, "open Spooler");
    SetLastError(0);
    size = 0;
    check(!QueryServiceConfig2W(service, SERVICE_CONFIG_FAILURE_ACTIONS, NULL, 0, &size) &&
          GetLastError() == ERROR_INSUFFICIENT_BUFFER && size >= sizeof(*wide), "the size of the failure actions");
    memset(buffer, 0xaa, sizeof(buffer));
    SetLastError(0);
    check(QueryServiceConfig2W(service, SERVICE_CONFIG_FAILURE_ACTIONS, buffer, sizeof(buffer), &size) &&
          (wide->cActions || !wide->lpsaActions) && wide->dwResetPeriod != 0xaaaaaaaa, "the failure actions");
    memset(buffer, 0xaa, sizeof(buffer));
    SetLastError(0);
    check(QueryServiceConfig2A(service, SERVICE_CONFIG_FAILURE_ACTIONS, buffer, sizeof(buffer), &size) &&
          (ansi->cActions || !ansi->lpsaActions) && ansi->dwResetPeriod != 0xaaaaaaaa, "the failure actions, ANSI");
    CloseServiceHandle(service);
    service = OpenServiceA(manager, "Spooler", SERVICE_QUERY_STATUS);
    SetLastError(0);
    check(!QueryServiceConfig2W(service, SERVICE_CONFIG_FAILURE_ACTIONS, buffer, sizeof(buffer), &size) &&
          GetLastError() == ERROR_ACCESS_DENIED, "refused without the right to read the configuration");
    CloseServiceHandle(service);

    for (unsigned int i = 0; i < ARRAYSIZE(fixed); i++)
    {
        service = OpenServiceA(manager, fixed[i], SERVICE_START | SERVICE_STOP | SERVICE_QUERY_STATUS);
        /* Wine starts some of them only when they are needed. */
        for (int wait = 0; wait < 100; wait++, Sleep(100))
        {
            StartServiceA(service, 0, NULL); /* the database is locked while Wine starts */
            if (!QueryServiceStatus(service, &status) || status.dwCurrentState == SERVICE_RUNNING) break;
        }
        snprintf(text, sizeof(text), "%s runs and accepts no stop", fixed[i]);
        check(service && status.dwCurrentState == SERVICE_RUNNING &&
              !(status.dwControlsAccepted & SERVICE_ACCEPT_STOP), text);
        SetLastError(0);
        snprintf(text, sizeof(text), "%s refuses to stop", fixed[i]);
        check(!ControlService(service, SERVICE_CONTROL_STOP, &status) &&
              GetLastError() == ERROR_INVALID_SERVICE_CONTROL, text);
        CloseServiceHandle(service);
    }
    CloseServiceHandle(manager);
    return failures;
}
