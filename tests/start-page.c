/* The start page of a property sheet by its name, PSH_USEPSTARTPAGE (Wine L0040).
 *
 * XP's Control Panel links open an applet on one of its tabs: "sysdm.cpl
 * ,@remotepg.dll,10000" is System Properties on Remote. The applet passes the
 * tab's name as pStartPage. Wine ignored it and opened the first page.
 *
 * Each case makes a modeless sheet of four pages and prints which one is
 * shown. The expected values are what XP's own comctl32.dll 5.82 does, measured
 * with it on the bench: the name is compared with the pages' titles as a whole,
 * without regard to case, "&" included, and may be the number of a string.
 * With the DLL beside the program, "native" for the program in
 * HKCU\Software\Wine\AppDefaults runs it under Wine again.
 * Runs on XP too. Exit code 0 when every case passes.
 *
 *   start-page-test.exe
 */
#include <windows.h>
#include <commctrl.h>
#include <stdio.h>
#include <string.h>

/* A string that every comctl32.dll has ("Properties for %s"). */
#define STRING_ID 4160

static DLGTEMPLATE *page_template(DWORD *buffer, const WCHAR *caption)
{
    DLGTEMPLATE *t = (DLGTEMPLATE *)buffer;
    WORD *p = (WORD *)(t + 1);

    t->style = WS_CHILD | WS_CAPTION | DS_CONTROL;
    t->cx = 200;
    t->cy = 100;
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

static int start_page(DWORD flags, const void *name, BOOL ansi)
{
    static DWORD buffers[4][64];
    PROPSHEETPAGEW pages[4];
    PROPSHEETHEADERW header;
    HPROPSHEETPAGE handles[4];
    HWND sheet;
    int i, page;

    memset(buffers, 0, sizeof(buffers));
    memset(pages, 0, sizeof(pages));
    for (i = 0; i < 4; i++)
    {
        pages[i].dwSize = PROPSHEETPAGEW_V1_SIZE; /* XP refuses later ones */
        pages[i].dwFlags = PSP_DLGINDIRECT;
        pages[i].pfnDlgProc = page_proc;
    }
    pages[0].pResource = page_template(buffers[0], L"First");
    pages[1].pResource = page_template(buffers[1], L"&Second");
    pages[2].pResource = page_template(buffers[2], L"Third");
    pages[2].dwFlags |= PSP_USETITLE;
    pages[2].pszTitle = L"Titled";
    pages[3].pResource = page_template(buffers[3], L"Fourth");
    pages[3].dwFlags |= PSP_USETITLE;
    pages[3].hInstance = GetModuleHandleW(L"comctl32.dll");
    pages[3].pszTitle = MAKEINTRESOURCEW(STRING_ID);

    memset(&header, 0, sizeof(header));
    header.dwSize = PROPSHEETHEADERW_V1_SIZE;
    header.dwFlags = PSH_MODELESS | flags;
    header.hInstance = GetModuleHandleW(L"comctl32.dll");
    header.pszCaption = L"Sheet";
    header.nPages = 4;
    header.pStartPage = name;
    for (i = 0; i < 4; i++) handles[i] = CreatePropertySheetPageW(&pages[i]);
    header.phpage = handles;
    if (ansi)
    {
        PROPSHEETHEADERA header_a;

        memcpy(&header_a, &header, sizeof(header_a));
        header_a.pszCaption = "Sheet";
        sheet = (HWND)PropertySheetA(&header_a);
    }
    else sheet = (HWND)PropertySheetW(&header);
    if (!sheet || sheet == (HWND)-1) return -1;
    page = SendMessageW((HWND)SendMessageW(sheet, PSM_GETTABCONTROL, 0, 0), TCM_GETCURSEL, 0, 0);
    DestroyWindow(sheet);
    return page;
}

static void check(const char *what, DWORD flags, const void *name, BOOL ansi, int expected)
{
    int page = start_page(flags, name, ansi);

    if (page != expected) failures++;
    printf("%s %-34s page %d, expected %d\n", page == expected ? "PASS" : "FAIL", what, page, expected);
}

int main(void)
{
    INITCOMMONCONTROLSEX init = { sizeof(init), ICC_TAB_CLASSES };
    WCHAR loaded[256] = L"", path[MAX_PATH];

    InitCommonControlsEx(&init);
    GetModuleFileNameW(GetModuleHandleW(L"comctl32.dll"), path, MAX_PATH);
    LoadStringW(GetModuleHandleW(L"comctl32.dll"), STRING_ID, loaded, 256);
    printf("%ls, string %d is \"%ls\"\n", path, STRING_ID, loaded);

    check("by number", 0, (void *)2, FALSE, 2);
    check("the template's caption", PSH_USEPSTARTPAGE, L"First", FALSE, 0);
    check("caption with &", PSH_USEPSTARTPAGE, L"&Second", FALSE, 1);
    check("caption with &, name without", PSH_USEPSTARTPAGE, L"Second", FALSE, 0);
    check("a title", PSH_USEPSTARTPAGE, L"Titled", FALSE, 2);
    check("a title in other letters", PSH_USEPSTARTPAGE, L"tITLED", FALSE, 2);
    check("the start of a title", PSH_USEPSTARTPAGE, L"Tit", FALSE, 0);
    check("the caption under a title", PSH_USEPSTARTPAGE, L"Third", FALSE, 0);
    check("a title from a resource", PSH_USEPSTARTPAGE, loaded, FALSE, 3);
    check("the name as a resource", PSH_USEPSTARTPAGE, MAKEINTRESOURCEW(STRING_ID), FALSE, 3);
    check("no such page", PSH_USEPSTARTPAGE, L"Other", FALSE, 0);
    check("a small number as the name", PSH_USEPSTARTPAGE, (void *)2, FALSE, 0);
    check("ANSI, a title", PSH_USEPSTARTPAGE, "Titled", TRUE, 2);
    check("ANSI, no such page", PSH_USEPSTARTPAGE, "Other", TRUE, 0);
    puts(failures ? "FAIL" : "PASS");
    return failures != 0;
}
