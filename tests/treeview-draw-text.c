/* A tree view's label whose text the program gives on demand (LPSTR_TEXTCALLBACKW),
 * and asks for again while the item is drawn (custom draw), as XP's Management
 * Console does (Wine patch U0011).
 *
 *   treeview-draw-text-test.exe [plain]
 *
 * Draws one item into a white bitmap and counts the pixels of its text beyond
 * the first 12 of the label: Wine drew only the first letter. Prints PASS (exit
 * code 0) or FAIL (1). With "plain" the handler asks for nothing, which works
 * on any Wine and shows that the probe itself does. */
#ifndef UNICODE
#define UNICODE
#endif
#include <windows.h>
#include <commctrl.h>
#include <stdio.h>
#include <string.h>

static HWND tree;
static BOOL ask = TRUE;
static int asked;

static LRESULT CALLBACK parent_proc(HWND window, UINT message, WPARAM wp, LPARAM lp)
{
    const NMHDR *header = (const NMHDR *)lp;

    if (message == WM_NOTIFY && header->code == TVN_GETDISPINFOW)
    {
        NMTVDISPINFOW *info = (NMTVDISPINFOW *)lp;
        if (info->item.mask & TVIF_TEXT) lstrcpynW(info->item.pszText, L"Linux Services", info->item.cchTextMax);
        return 0;
    }
    if (message == WM_NOTIFY && header->code == NM_CUSTOMDRAW)
    {
        const NMTVCUSTOMDRAW *draw = (const NMTVCUSTOMDRAW *)lp;
        if (draw->nmcd.dwDrawStage == CDDS_PREPAINT) return CDRF_NOTIFYITEMDRAW;
        if (draw->nmcd.dwDrawStage == CDDS_ITEMPREPAINT && ask)
        {
            WCHAR text[64];
            TVITEMW item = {.mask = TVIF_TEXT, .hItem = (HTREEITEM)draw->nmcd.dwItemSpec, .pszText = text,
                            .cchTextMax = ARRAYSIZE(text)};
            SendMessageW(tree, TVM_GETITEMW, 0, (LPARAM)&item);
            asked++;
        }
        return CDRF_DODEFAULT;
    }
    return DefWindowProcW(window, message, wp, lp);
}

int wmain(int argc, WCHAR **argv)
{
    INITCOMMONCONTROLSEX controls = {sizeof(controls), ICC_TREEVIEW_CLASSES};
    WNDCLASSW class = {.lpfnWndProc = parent_proc, .hInstance = GetModuleHandleW(NULL), .lpszClassName = L"probe"};
    TVINSERTSTRUCTW insert = {.hInsertAfter = TVI_LAST, .item = {.mask = TVIF_TEXT, .pszText = LPSTR_TEXTCALLBACKW}};
    RECT all = {0, 0, 300, 60}, label;
    HTREEITEM item;
    HBITMAP bitmap;
    HWND parent;
    HDC screen, dc;
    int count = 0;

    if (argc > 1 && !lstrcmpW(argv[1], L"plain")) ask = FALSE;
    InitCommonControlsEx(&controls);
    RegisterClassW(&class);
    parent = CreateWindowW(L"probe", L"probe", WS_OVERLAPPEDWINDOW, 0, 0, 340, 120, NULL, NULL, class.hInstance, NULL);
    tree = CreateWindowW(WC_TREEVIEWW, L"", WS_CHILD | WS_VISIBLE, 0, 0, 300, 60, parent, NULL, class.hInstance, NULL);
    ShowWindow(parent, SW_SHOWNA);
    item = (HTREEITEM)SendMessageW(tree, TVM_INSERTITEMW, 0, (LPARAM)&insert);
    memcpy(&label, &item, sizeof(item)); /* how TVM_GETITEMRECT takes the item */
    if (!item || !SendMessageW(tree, TVM_GETITEMRECT, TRUE, (LPARAM)&label))
    {
        printf("FAIL: no item\n");
        return 1;
    }

    screen = GetDC(NULL);
    dc = CreateCompatibleDC(screen);
    bitmap = CreateCompatibleBitmap(screen, 300, 60);
    SelectObject(dc, bitmap);
    FillRect(dc, &all, GetStockObject(WHITE_BRUSH));
    asked = 0;
    SendMessageW(tree, WM_PRINTCLIENT, (WPARAM)dc, PRF_CLIENT);
    for (int y = label.top; y < label.bottom; y++)
        for (int x = label.left + 12; x < 300; x++)
            if (GetPixel(dc, x, y) != RGB(255, 255, 255)) count++;
    printf("%s: %d pixels of text after the first 12 (label %ld to %ld, text asked for %d times)\n",
           count && !asked == !ask ? "PASS" : "FAIL", count, label.left, label.right, asked);
    return count && !asked == !ask ? 0 : 1;
}
