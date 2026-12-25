/* Do scheduled tasks start when they should (plans/control-panel.md, task 2)?
 *
 *   scheduled-tasks-test.exe             all of it, in one to two minutes
 *   scheduled-tasks-test.exe SKIP        the same without the kinds of tasks whose letters are in
 *                                        SKIP (w: weekly, m: monthly), for a scheduler that
 *                                        hangs on them
 *   scheduled-tasks-test.exe account [DLL] only the account a task runs as: what saving it answers
 *                                        for the user, no user and an unknown one, and which one it
 *                                        names. DLL is XP's mstask.dll (with WINEDLLOVERRIDES=
 *                                        mstask=n): Wine's own does not ask the scheduler
 *   scheduled-tasks-test.exe run PROGRAM PARAMETERS   the scheduler starts that at once
 *
 * Every task runs "cmd.exe /c echo x > \"FILE\"". Two rounds:
 *   running   the tasks are made while the scheduler runs, all for the same minute. Half of them
 *             are due today, the others look alike but are not.
 *   starting  the tasks are made while it is stopped: what it runs when it starts (and what a
 *             daily one does later, although nothing touches the tasks folder in between).
 * Removes its tasks (W4W*.job) and files again. Uses the documented Task Scheduler 1.0 API only
 * and runs on Windows XP too, where missed tasks (marked "Wine") are not made up for. */
#define INITGUID
#define COBJMACROS
#include <windows.h>
#include <initguid.h>
#include <mstask.h>
#include <stdio.h>
#include <string.h>

static ITaskScheduler *scheduler;
static WCHAR folder[MAX_PATH];
static SYSTEMTIME due;
static int failures;
static const char *skip = "";

struct task
{
    const char *name;
    TASK_TRIGGER_TYPE type;
    int begin;              /* days from today to the start date */
    int a, b, c;            /* what the type needs, see fill() */
    DWORD flags;            /* the task's */
    BOOL runs;
};

static SYSTEMTIME add(SYSTEMTIME time, int days, int minutes)
{
    ULARGE_INTEGER value;
    FILETIME file;
    SystemTimeToFileTime(&time, &file);
    value.LowPart = file.dwLowDateTime; value.HighPart = file.dwHighDateTime;
    value.QuadPart += ((LONGLONG)days * 1440 + minutes) * 600000000;
    file.dwLowDateTime = value.LowPart; file.dwHighDateTime = value.HighPart;
    FileTimeToSystemTime(&file, &time);
    return time;
}

static BOOL check(HRESULT hr, const char *what, const char *name)
{
    if (SUCCEEDED(hr)) return TRUE;
    printf("FAIL %s: %s: %08lx\n", name, what, (unsigned long)hr);
    failures++;
    return FALSE;
}

static void paths(const char *name, WCHAR *task, WCHAR *file)
{
    wsprintfW(task, L"W4W %hs", name);
    wsprintfW(file, L"%s\\%hs.txt", folder, name);
}

/* START: hour and minute of the task. */
static void make(const struct task *task, SYSTEMTIME start)
{
    WCHAR name[64], file[MAX_PATH], line[MAX_PATH + 32], cmd[MAX_PATH];
    SYSTEMTIME begin = add(due, task->begin, 0);
    TASK_TRIGGER trigger = {.cbTriggerSize = sizeof(trigger)};
    ITaskTrigger *item;
    IPersistFile *persist;
    ITask *object;
    WORD index;

    paths(task->name, name, file);
    DeleteFileW(file);
    ITaskScheduler_Delete(scheduler, name);
    if (!check(ITaskScheduler_NewWorkItem(scheduler, name, &CLSID_CTask, &IID_ITask, (IUnknown **)&object),
               "NewWorkItem", task->name)) return;
    GetSystemDirectoryW(cmd, MAX_PATH);
    lstrcatW(cmd, L"\\cmd.exe");
    wsprintfW(line, L"/c echo x > \"%s\"", file);
    check(ITask_SetApplicationName(object, cmd), "SetApplicationName", task->name);
    check(ITask_SetParameters(object, line), "SetParameters", task->name);
    check(ITask_SetFlags(object, task->flags), "SetFlags", task->name);

    trigger.wBeginYear = begin.wYear; trigger.wBeginMonth = begin.wMonth; trigger.wBeginDay = begin.wDay;
    trigger.wStartHour = start.wHour; trigger.wStartMinute = start.wMinute;
    trigger.TriggerType = task->type;
    switch (task->type)
    {
    case TASK_TIME_TRIGGER_DAILY:        /* a: every so many days; b, c: again every b minutes for c */
        trigger.Type.Daily.DaysInterval = task->a;
        trigger.MinutesInterval = task->b;
        trigger.MinutesDuration = task->c;
        break;
    case TASK_TIME_TRIGGER_WEEKLY:       /* a: every so many weeks, on b days after today's */
        trigger.Type.Weekly.WeeksInterval = task->a;
        trigger.Type.Weekly.rgfDaysOfTheWeek = 1 << ((due.wDayOfWeek + task->b) % 7);
        break;
    case TASK_TIME_TRIGGER_MONTHLYDATE:  /* a: days after today, b: months after this one */
        trigger.Type.MonthlyDate.rgfDays = 1u << (add(due, task->a, 0).wDay - 1);
        trigger.Type.MonthlyDate.rgfMonths = 1 << ((due.wMonth - 1 + task->b) % 12);
        break;
    case TASK_TIME_TRIGGER_MONTHLYDOW:   /* a: weeks after this one, b: months; a = -1: the last week */
        trigger.Type.MonthlyDOW.wWhichWeek = task->a < 0 ? TASK_LAST_WEEK : ((due.wDay - 1) / 7 + task->a) % 4 + 1;
        trigger.Type.MonthlyDOW.rgfDaysOfTheWeek = 1 << due.wDayOfWeek;
        trigger.Type.MonthlyDOW.rgfMonths = 1 << ((due.wMonth - 1 + task->b) % 12);
        break;
    default:
        break;
    }
    if (check(ITask_CreateTrigger(object, &index, &item), "CreateTrigger", task->name))
    {
        check(ITaskTrigger_SetTrigger(item, &trigger), "SetTrigger", task->name);
        ITaskTrigger_Release(item);
    }
    if (check(ITask_QueryInterface(object, &IID_IPersistFile, (void **)&persist), "IPersistFile", task->name))
    {
        check(IPersistFile_Save(persist, NULL, TRUE), "Save", task->name);
        IPersistFile_Release(persist);
    }
    ITask_Release(object);
}

static void result(const struct task *task)
{
    WCHAR name[64], file[MAX_PATH];
    BOOL ran;
    paths(task->name, name, file);
    ran = GetFileAttributesW(file) != INVALID_FILE_ATTRIBUTES;
    printf("%s %-22s %s\n", ran == task->runs ? "PASS" : "FAIL", task->name, ran ? "ran" : "did not run");
    if (ran != task->runs) failures++;
    DeleteFileW(file);
    ITaskScheduler_Delete(scheduler, name);
}

static BOOL skipped(const struct task *task)
{
    return (strchr(skip, 'w') && task->type == TASK_TIME_TRIGGER_WEEKLY) ||
           (strchr(skip, 'm') && (task->type == TASK_TIME_TRIGGER_MONTHLYDATE || task->type == TASK_TIME_TRIGGER_MONTHLYDOW));
}

static BOOL service(BOOL start)
{
    SC_HANDLE manager = OpenSCManagerW(NULL, NULL, SC_MANAGER_CONNECT);
    SC_HANDLE handle = OpenServiceW(manager, L"Schedule", SERVICE_START | SERVICE_STOP | SERVICE_QUERY_STATUS);
    SERVICE_STATUS status = {0};
    int i;
    if (start) StartServiceW(handle, 0, NULL);
    else ControlService(handle, SERVICE_CONTROL_STOP, &status);
    for (i = 0; i < 100; i++)
    {
        if (QueryServiceStatus(handle, &status) &&
            status.dwCurrentState == (start ? SERVICE_RUNNING : SERVICE_STOPPED)) break;
        Sleep(100);
    }
    CloseServiceHandle(handle);
    CloseServiceHandle(manager);
    if (i < 100) return TRUE;
    printf("FAIL the scheduler does not %s (state %lu)\n", start ? "start" : "stop", status.dwCurrentState);
    failures++;
    return FALSE;
}

static void wait_until(SYSTEMTIME time)
{
    FILETIME now, then;
    SYSTEMTIME local;
    SystemTimeToFileTime(&time, &then);
    do
    {
        Sleep(200);
        GetLocalTime(&local);
        SystemTimeToFileTime(&local, &now);
    } while (CompareFileTime(&now, &then) < 0);
}

/* The next full minute that leaves SECONDS to prepare, not over midnight. */
static void next_minute(int seconds)
{
    GetLocalTime(&due);
    if (due.wSecond > 60 - seconds) { Sleep((61 - due.wSecond) * 1000); GetLocalTime(&due); }
    due.wSecond = due.wMilliseconds = 0;
    due = add(due, 0, 1);
}

static HRESULT save_account(const WCHAR *account, const WCHAR *password, WCHAR **stored)
{
    WCHAR name[64], file[MAX_PATH];
    IPersistFile *persist;
    ITask *task;
    HRESULT hr;

    paths("account", name, file);
    ITaskScheduler_Delete(scheduler, name);
    *stored = NULL;
    if (FAILED(hr = ITaskScheduler_NewWorkItem(scheduler, name, &CLSID_CTask, &IID_ITask, (IUnknown **)&task))) return hr;
    ITask_SetApplicationName(task, L"cmd.exe");
    hr = ITask_SetAccountInformation(task, account, password);
    if (SUCCEEDED(hr) && SUCCEEDED(hr = ITask_QueryInterface(task, &IID_IPersistFile, (void **)&persist)))
    {
        hr = IPersistFile_Save(persist, NULL, TRUE);
        IPersistFile_Release(persist);
    }
    ITask_Release(task);
    if (SUCCEEDED(hr) && SUCCEEDED(ITaskScheduler_Activate(scheduler, name, &IID_ITask, (IUnknown **)&task)))
    {
        HRESULT read = ITask_GetAccountInformation(task, stored);
        if (FAILED(read)) printf("GetAccountInformation: %08lx\n", (unsigned long)read);
        ITask_Release(task);
    }
    ITaskScheduler_Delete(scheduler, name);
    return hr;
}

static int accounts(void)
{
    WCHAR user[256], *stored;
    DWORD size = ARRAYSIZE(user);
    HRESULT hr;
    int bad = 0;

    GetUserNameW(user, &size);
    hr = save_account(user, L"a password", &stored);
    printf("%s the user %ls: %08lx, stored as %ls\n", hr == S_OK && stored && wcsstr(stored, user) ? "PASS" : (bad++, "FAIL"),
           user, (unsigned long)hr, stored ? stored : L"(nothing)");
    hr = save_account(L"", NULL, &stored);
    printf("%s the system: %08lx\n", hr == S_OK ? "PASS" : (bad++, "FAIL"), (unsigned long)hr);
    hr = save_account(L"no such user", L"a password", &stored);
    printf("%s an unknown user: %08lx\n", FAILED(hr) && hr != SCHED_E_SERVICE_NOT_RUNNING ? "PASS" : (bad++, "FAIL"),
           (unsigned long)hr);
    return bad;
}

static int run(const char *program, const char *parameters)
{
    WCHAR name[64], file[MAX_PATH], text[1024];
    TASK_TRIGGER trigger = {.cbTriggerSize = sizeof(trigger), .wBeginYear = 2099, .wBeginMonth = 1, .wBeginDay = 1,
                            .TriggerType = TASK_TIME_TRIGGER_ONCE};
    ITaskTrigger *item;
    WORD index;
    IPersistFile *persist;
    ITask *task;
    HRESULT hr;

    paths("run", name, file);
    ITaskScheduler_Delete(scheduler, name);
    if (!check(ITaskScheduler_NewWorkItem(scheduler, name, &CLSID_CTask, &IID_ITask, (IUnknown **)&task), "NewWorkItem", program))
        return 1;
    MultiByteToWideChar(CP_ACP, 0, program, -1, text, ARRAYSIZE(text));
    ITask_SetApplicationName(task, text);
    MultiByteToWideChar(CP_ACP, 0, parameters, -1, text, ARRAYSIZE(text));
    ITask_SetParameters(task, text);
    /* One without a time cannot be started by hand either. */
    if (SUCCEEDED(ITask_CreateTrigger(task, &index, &item)))
    {
        ITaskTrigger_SetTrigger(item, &trigger);
        ITaskTrigger_Release(item);
    }
    hr = ITask_QueryInterface(task, &IID_IPersistFile, (void **)&persist);
    if (SUCCEEDED(hr)) hr = IPersistFile_Save(persist, NULL, TRUE);
    if (SUCCEEDED(hr)) hr = ITask_Run(task);
    check(hr, "Run", program);
    Sleep(2000);
    ITaskScheduler_Delete(scheduler, name);
    return failures;
}

static const struct task running[] =
{
    {"once", TASK_TIME_TRIGGER_ONCE, 0, 0, 0, 0, 0, TRUE},
    {"once tomorrow", TASK_TIME_TRIGGER_ONCE, 1, 0, 0, 0, 0, FALSE},
    {"once yesterday", TASK_TIME_TRIGGER_ONCE, -1, 0, 0, 0, 0, FALSE},
    {"once disabled", TASK_TIME_TRIGGER_ONCE, 0, 0, 0, 0, TASK_FLAG_DISABLED, FALSE},
    {"daily", TASK_TIME_TRIGGER_DAILY, -1, 1, 0, 0, 0, TRUE},
    {"daily from tomorrow", TASK_TIME_TRIGGER_DAILY, 1, 1, 0, 0, 0, FALSE},
    {"2 days", TASK_TIME_TRIGGER_DAILY, -2, 2, 0, 0, 0, TRUE},
    {"2 days other", TASK_TIME_TRIGGER_DAILY, -1, 2, 0, 0, 0, FALSE},
    {"weekly", TASK_TIME_TRIGGER_WEEKLY, -7, 1, 0, 0, 0, TRUE},
    {"weekly other day", TASK_TIME_TRIGGER_WEEKLY, -7, 1, 1, 0, 0, FALSE},
    {"2 weeks", TASK_TIME_TRIGGER_WEEKLY, -14, 2, 0, 0, 0, TRUE},
    {"2 weeks other", TASK_TIME_TRIGGER_WEEKLY, -7, 2, 0, 0, 0, FALSE},
    {"monthly date", TASK_TIME_TRIGGER_MONTHLYDATE, -1, 0, 0, 0, 0, TRUE},
    {"monthly other date", TASK_TIME_TRIGGER_MONTHLYDATE, -1, 1, 0, 0, 0, FALSE},
    {"monthly other month", TASK_TIME_TRIGGER_MONTHLYDATE, -1, 0, 1, 0, 0, FALSE},
    {"monthly weekday", TASK_TIME_TRIGGER_MONTHLYDOW, -1, 0, 0, 0, 0, TRUE},
    {"monthly other week", TASK_TIME_TRIGGER_MONTHLYDOW, -1, 1, 0, 0, 0, FALSE},
};

int main(int argc, char **argv)
{
    /* Made while the scheduler is stopped. The daily one is due a minute later. */
    static const struct task logon = {"logon", TASK_EVENT_TRIGGER_AT_LOGON, 0, 0, 0, 0, 0, TRUE},
        start = {"system start", TASK_EVENT_TRIGGER_AT_SYSTEMSTART, 0, 0, 0, 0, 0, TRUE},
        logon_disabled = {"logon disabled", TASK_EVENT_TRIGGER_AT_LOGON, 0, 0, 0, 0, TASK_FLAG_DISABLED, FALSE},
        missed = {"missed (Wine)", TASK_TIME_TRIGGER_ONCE, 0, 0, 0, 0, 0, TRUE},
        later = {"daily after a start", TASK_TIME_TRIGGER_DAILY, -1, 1, 0, 0, 0, TRUE},
        repeat = {"repeated", TASK_TIME_TRIGGER_DAILY, 0, 1, 3, 60, 0, TRUE};
    WCHAR task[MAX_PATH], name[64], file[MAX_PATH];
    SYSTEMTIME local, passed;
    FILETIME stamp;
    HANDLE handle;
    unsigned int i;

    if (argc > 1) skip = argv[1];
    setvbuf(stdout, NULL, _IONBF, 0);
    lstrcpyW(folder, L"C:\\w4w-tasks");
    CreateDirectoryW(folder, NULL);
    CoInitialize(NULL);
    if (!service(TRUE)) return 1;
    Sleep(500);
    if (argc > 2 && !strcmp(argv[1], "account"))
    {
        HRESULT (WINAPI *get_class)(REFCLSID, REFIID, void **) =
            (void *)GetProcAddress(LoadLibraryA(argv[2]), "DllGetClassObject");
        IClassFactory *factory;
        if (!get_class || !check(get_class(&CLSID_CTaskScheduler, &IID_IClassFactory, (void **)&factory), argv[2], "class")) return 1;
        if (!check(IClassFactory_CreateInstance(factory, NULL, &IID_ITaskScheduler, (void **)&scheduler),
                   "CreateInstance", "scheduler")) return 1;
    }
    else if (!check(CoCreateInstance(&CLSID_CTaskScheduler, NULL, CLSCTX_INPROC_SERVER, &IID_ITaskScheduler,
                                     (void **)&scheduler), "CoCreateInstance", "scheduler")) return 1;
    if (argc > 1 && !strcmp(argv[1], "account")) return accounts();
    if (argc > 3 && !strcmp(argv[1], "run")) return run(argv[2], argv[3]);

    next_minute(25);
    /* The last of its weekday in this month? Then "monthly weekday" is also this one. */
    for (i = 0; i < ARRAYSIZE(running); i++)
        if (!skipped(&running[i])) make(&running[i], due);
    /* Every 3 minutes since 3 minutes before. */
    make(&repeat, add(due, 0, -3));
    printf("%u tasks for %02u:%02u\n", (unsigned)ARRAYSIZE(running) + 1, due.wHour, due.wMinute);
    wait_until(add(due, 0, 0));
    Sleep(5000);
    for (i = 0; i < ARRAYSIZE(running); i++)
        if (!skipped(&running[i])) result(&running[i]);
    result(&repeat);

    if (!service(FALSE)) return 1;
    next_minute(20);
    passed = add(due, 0, -5);
    make(&logon, due); make(&start, due); make(&logon_disabled, due); make(&later, due);
    make(&missed, passed);
    /* As if made an hour ago. */
    paths(missed.name, name, file);
    GetWindowsDirectoryW(task, MAX_PATH);
    lstrcatW(task, L"\\Tasks\\"); lstrcatW(task, name); lstrcatW(task, L".job");
    GetSystemTime(&local);
    local = add(local, 0, -60);
    SystemTimeToFileTime(&local, &stamp);
    handle = CreateFileW(task, GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL);
    SetFileTime(handle, NULL, NULL, &stamp);
    CloseHandle(handle);
    if (!service(TRUE)) return 1;
    Sleep(3000);
    result(&logon); result(&start); result(&logon_disabled); result(&missed);
    /* Deleting tasks touches the folder. Stop and start, so that nothing does until it is due. */
    if (!service(FALSE) || !service(TRUE)) return 1;
    wait_until(due);
    Sleep(5000);
    result(&later);

    RemoveDirectoryW(folder);
    ITaskScheduler_Release(scheduler);
    printf(failures ? "FAIL: %d\n" : "PASS\n", failures);
    return failures != 0;
}
