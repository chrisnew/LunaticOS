/* CreateStdAccessibleProxy for a control that is a superclass of a standard
 * one (Wine 0245).
 *
 * MSDN: CreateStdAccessibleProxy "creates an accessible object that has the
 * properties and methods of the specified class of system-provided user
 * interface element", for a window whose own class name is not that class
 * (a superclassed control). XP's Search Companion (srchui.dll) calls it for
 * each of its controls, such as its "SA_Button", a superclassed Button; Wine
 * had only a stub, which raised an exception in every control's creation.
 *
 * The probe registers "ProbeEdit", a superclass of Edit, makes one with the
 * text "hello" and asks for its client object three ways: with
 * CreateStdAccessibleProxyW and "Edit", with CreateStdAccessibleProxyA and
 * "Edit", and with CreateStdAccessibleObject. The two proxies must succeed and
 * give the Edit object, whose value is the text; CreateStdAccessibleObject is
 * printed for comparison only. A NULL class name must fail. Runs on XP too.
 * Exit code 0 when every check passes.
 *
 *   std-accessible-proxy-test.exe
 */
#define COBJMACROS
#include <windows.h>
#include <oleacc.h>
#include <stdio.h>

/* IID_IAccessible, defined here: x86_64 MinGW's libraries give another value. */
static const GUID iid_accessible =
    { 0x618736e0, 0x3c3d, 0x11cf, { 0x81, 0x0c, 0x00, 0xaa, 0x00, 0x38, 0x9b, 0x71 } };

static int failures;

static void check(int ok, const char *what)
{
    printf("%s: %s\n", ok ? "PASS" : "FAIL", what);
    if (!ok)
        failures++;
}

/* The object's value and role for the window itself, printed; returns
 * whether the value is "hello". */
static int show(const char *name, HRESULT hr, IAccessible *acc)
{
    VARIANT self, role;
    BSTR value = NULL;
    int is_hello = 0;

    printf("%s: hr 0x%08lx", name, (unsigned long)hr);
    if (SUCCEEDED(hr) && acc)
    {
        V_VT(&self) = VT_I4;
        V_I4(&self) = CHILDID_SELF;
        VariantInit(&role);
        hr = IAccessible_get_accValue(acc, self, &value);
        printf(", value hr 0x%08lx %ls", (unsigned long)hr, value ? value : L"(null)");
        is_hello = SUCCEEDED(hr) && value && !lstrcmpW(value, L"hello");
        SysFreeString(value);
        if (SUCCEEDED(IAccessible_get_accRole(acc, self, &role)) && V_VT(&role) == VT_I4)
            printf(", role 0x%lx", (unsigned long)V_I4(&role));
        IAccessible_Release(acc);
    }
    printf("\n");
    return is_hello;
}

int wmain(void)
{
    WNDCLASSW edit, probe;
    IAccessible *acc;
    HWND hwnd;
    HRESULT hr;
    void *obj;

    CoInitialize(NULL);
    if (!GetClassInfoW(NULL, L"Edit", &edit))
    {
        printf("FAIL: no Edit class\n");
        return 1;
    }
    probe = edit;
    probe.hInstance = GetModuleHandleW(NULL);
    probe.lpszClassName = L"ProbeEdit";
    if (!RegisterClassW(&probe))
    {
        printf("FAIL: RegisterClass %lu\n", GetLastError());
        return 1;
    }
    hwnd = CreateWindowExW(0, L"ProbeEdit", L"hello", WS_OVERLAPPEDWINDOW, 0, 0, 200, 50,
                           NULL, NULL, probe.hInstance, NULL);
    if (!hwnd)
    {
        printf("FAIL: CreateWindow %lu\n", GetLastError());
        return 1;
    }

    acc = NULL;
    hr = CreateStdAccessibleProxyW(hwnd, L"Edit", OBJID_CLIENT, &iid_accessible, (void **)&acc);
    check(hr == S_OK && acc, "CreateStdAccessibleProxyW(\"Edit\") gives an object");
    check(show("  proxy W", hr, acc), "it is the Edit object: its value is the window text");

    acc = NULL;
    hr = CreateStdAccessibleProxyA(hwnd, "Edit", OBJID_CLIENT, &iid_accessible, (void **)&acc);
    check(hr == S_OK && acc, "CreateStdAccessibleProxyA(\"Edit\") gives an object");
    check(show("  proxy A", hr, acc), "it is the Edit object: its value is the window text");

    acc = NULL;
    hr = CreateStdAccessibleProxyW(hwnd, L"Edit", OBJID_WINDOW, &iid_accessible, (void **)&acc);
    check(hr == S_OK && acc, "CreateStdAccessibleProxyW(OBJID_WINDOW) gives an object");
    if (acc)
        IAccessible_Release(acc);

    acc = NULL;
    hr = CreateStdAccessibleObject(hwnd, OBJID_CLIENT, &iid_accessible, (void **)&acc);
    show("  CreateStdAccessibleObject (for comparison)", hr, acc);

    obj = (void *)1;
    hr = CreateStdAccessibleProxyW(hwnd, NULL, OBJID_CLIENT, &iid_accessible, &obj);
    printf("  NULL class name: hr 0x%08lx\n", (unsigned long)hr);
    check(FAILED(hr), "a NULL class name fails");

    DestroyWindow(hwnd);
    CoUninitialize();
    printf("%s\n", failures ? "FAILED" : "ALL PASSED");
    return failures ? 1 : 0;
}
