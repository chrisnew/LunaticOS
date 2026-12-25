/* Asking a Linux helper from a window that goes on being painted meanwhile: Windows
 * Firewall (lunaticfw.c) and Automatic Updates (lunaticwu.c). After linuxhelper.h. */
struct call
{
    const WCHAR *helper;
    struct request *request;
    char *reply;
    size_t size;
    DWORD ms, error;
};

static DWORD WINAPI call_thread(void *data)
{
    struct call *call = data;

    call->error = run_helper_at(call->helper, call->request, call->reply, call->size, call->ms);
    return 0;
}

/* Run the Linux program HELPER (linuxhelper.h) and keep OWNER's windows painted, but closed to input, as someone
 * may be typing a password meanwhile. */
static DWORD run_waiting(HWND owner, const WCHAR *helper, struct request *request, char *reply, size_t size, DWORD ms)
{
    struct call call = { helper, request, reply, size, ms, ERROR_NOT_ENOUGH_MEMORY };
    HWND top = owner ? GetAncestor(owner, GA_ROOT) : NULL;
    BOOL was_enabled = top && !EnableWindow(top, FALSE);
    HCURSOR cursor = SetCursor(LoadCursorW(NULL, (const WCHAR *)IDC_WAIT));
    HANDLE thread = CreateThread(NULL, 0, call_thread, &call, 0, NULL);
    MSG msg;

    if (!thread) call_thread(&call);
    while (thread && MsgWaitForMultipleObjects(1, &thread, FALSE, INFINITE, QS_ALLINPUT) == WAIT_OBJECT_0 + 1)
        while (PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE))
        {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    if (thread) CloseHandle(thread);
    SetCursor(cursor);
    if (was_enabled)
    {
        EnableWindow(top, TRUE);
        SetForegroundWindow(top);
    }
    return call.error;
}
