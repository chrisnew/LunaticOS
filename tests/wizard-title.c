/* The title of a wizard with PSH_PROPTITLE (Wine 0213).
 *
 * XP's Create Shortcut wizard (appwiz.cpl's NewLinkHere) passes PSH_PROPTITLE
 * with PSH_WIZARD_LITE, and XP titles it with its page's caption, "Create
 * Shortcut". Wine formatted the page title into its wizard template's caption,
 * "Wizard", which has no %s, so every such wizard was called "Wizard".
 *
 * Each case makes a modeless sheet of one page, whose template's caption is
 * "Page Title", and reads the sheet's window text. A wizard's title is the
 * page's, with or without PSH_PROPTITLE; a property sheet with PSH_PROPTITLE
 * still gets the system's "Properties" wording around its pszCaption.
 * Runs on XP too. Exit code 0 when every case passes.
 *
 *   wizard-title-test.exe
 */
#include <windows.h>
#include <commctrl.h>
#include <stdio.h>
#include <string.h>

#ifndef PSH_WIZARD_LITE
#define PSH_WIZARD_LITE 0x00400000
#endif

/* A DLGTEMPLATE with no controls and CAPTION, DWORD-aligned. */
static DLGTEMPLATE *page_template(const WCHAR *caption)
{
    static DWORD buffer[64];
    DLGTEMPLATE *t = (DLGTEMPLATE *)buffer;
    WORD *p;

    memset(buffer, 0, sizeof(buffer));
    t->style = WS_CHILD | WS_CAPTION | DS_CONTROL;
    t->cx = 200;
    t->cy = 100;
    p = (WORD *)(t + 1);
    *p++ = 0; /* no menu */
    *p++ = 0; /* the dialog class */
    lstrcpyW((WCHAR *)p, caption);
    return t;
}

static INT_PTR CALLBACK page_proc(HWND dialog, UINT message, WPARAM wparam, LPARAM lparam)
{
    (void)dialog; (void)message; (void)wparam; (void)lparam;
    return FALSE;
}

static int failures;

/* The sheet's title with FLAGS (PSH_MODELESS is added), or "" if it did not open. */
static void check(const char *what, DWORD flags, const WCHAR *caption, BOOL exact, const WCHAR *expected)
{
    PROPSHEETPAGEW page = {0};
    PROPSHEETHEADERW header = {0};
    HPROPSHEETPAGE pages[1];
    WCHAR title[256] = L"";
    HWND sheet;
    BOOL good;

    page.dwSize = sizeof(page);
    page.dwFlags = PSP_DLGINDIRECT;
    page.hInstance = GetModuleHandleW(NULL);
    page.pResource = page_template(L"Page Title");
    page.pfnDlgProc = page_proc;
    pages[0] = CreatePropertySheetPageW(&page);

    header.dwSize = sizeof(header);
    header.dwFlags = flags | PSH_MODELESS;
    header.hInstance = GetModuleHandleW(NULL);
    header.pszCaption = caption;
    header.nPages = 1;
    header.phpage = pages;
    sheet = (HWND)PropertySheetW(&header);
    if (sheet && IsWindow(sheet))
    {
        GetWindowTextW(sheet, title, ARRAYSIZE(title));
        DestroyWindow(sheet);
    }
    good = exact ? !lstrcmpW(title, expected)
                 : wcsstr(title, expected) != NULL && lstrcmpW(title, expected);
    if (!good) failures++;
    printf("%s %s: \"%ls\" (expected %s\"%ls\")\n", good ? "PASS" : "FAIL", what, title,
           exact ? "" : "more than ", expected);
}

int wmain(void)
{
    INITCOMMONCONTROLSEX controls = {sizeof(controls), ICC_WIN95_CLASSES};

    InitCommonControlsEx(&controls);
    check("wizard", PSH_WIZARD, NULL, TRUE, L"Page Title");
    check("wizard with PSH_PROPTITLE", PSH_WIZARD | PSH_PROPTITLE, NULL, TRUE, L"Page Title");
    check("lite wizard with PSH_PROPTITLE", PSH_WIZARD_LITE | PSH_PROPTITLE, NULL, TRUE, L"Page Title");
    check("property sheet with PSH_PROPTITLE", PSH_PROPTITLE, L"Thing", FALSE, L"Thing");
    return failures ? 1 : 0;
}
