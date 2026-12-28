/* What a program that scans sees: the scanners (TWAIN sources) and a picture from one of them
 * (Wine's twaindsm.dll and sane.ds, plans/twain.md).
 *
 *   twain-probe.exe list                                  each source: maker | family | name
 *   twain-probe.exe select                                the Select Source window; prints the choice
 *   twain-probe.exe scan NAME OUT.bmp [gray|color|bw] [DPI] [TIMES]
 *                                                         scan without the scanner's own window
 *   twain-probe.exe ui NAME OUT.bmp [TIMES]               the same with it, until it is closed or has scanned
 *
 * NAME is a source's name from "list"; "-" is the first one. TIMES (default 1) enables the source so many
 * times in one session. Every step's time is printed, since looking for scanners can take seconds. Exit
 * code 0: done; 1: something failed; 2: no source; 3: closed without a picture.
 * MinGW has no twain.h: the structures and numbers are those of the TWAIN 1.9 specification. */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>

enum { DG_CONTROL = 1, DG_IMAGE = 2 };
enum { DAT_CAPABILITY = 1, DAT_EVENT = 2, DAT_IDENTITY = 3, DAT_PARENT = 4, DAT_PENDINGXFERS = 5, DAT_STATUS = 8,
       DAT_USERINTERFACE = 9, DAT_IMAGEINFO = 0x101, DAT_IMAGENATIVEXFER = 0x104 };
enum { MSG_GET = 1, MSG_GETFIRST = 4, MSG_GETNEXT = 5, MSG_SET = 6, MSG_XFERREADY = 0x101, MSG_CLOSEDSREQ = 0x102,
       MSG_OPENDSM = 0x301, MSG_CLOSEDSM = 0x302, MSG_OPENDS = 0x401, MSG_CLOSEDS = 0x402, MSG_USERSELECT = 0x403,
       MSG_DISABLEDS = 0x501, MSG_ENABLEDS = 0x502, MSG_PROCESSEVENT = 0x601, MSG_ENDXFER = 0x701 };
enum { RC_SUCCESS = 0, RC_CANCEL = 3, RC_DSEVENT = 4, RC_XFERDONE = 6 };
enum { CAP_XFERCOUNT = 1, ICAP_PIXELTYPE = 0x101, ICAP_XRESOLUTION = 0x1118, ICAP_YRESOLUTION = 0x1119, ICAP_BITDEPTH = 0x112b };
enum { TY_INT16 = 1, TY_UINT16 = 4, TY_FIX32 = 7 };

#pragma pack(push, 2)
typedef struct
{
    DWORD id;
    WORD major, minor, language, country;
    char info[34];
    WORD protocol_major, protocol_minor;
    DWORD groups;
    char maker[34], family[34], name[34];
} identity;
typedef struct { WORD cap, container; HANDLE data; } capability;
typedef struct { WORD type; DWORD item; } one_value;
typedef struct { MSG *msg; WORD message; } event;
typedef struct { WORD show, modal; HANDLE parent; } user_interface;
typedef struct { WORD count; DWORD reserved; } pending;
typedef struct
{
    DWORD xres, yres;
    LONG width, height;
    SHORT samples, bits[8], bpp;
    WORD planar;
    SHORT pixel_type;
    WORD compression;
} image_info;
#pragma pack(pop)

static WORD (WINAPI *dsm)(identity *, identity *, DWORD, WORD, WORD, void *);
static identity app = {.major = 1, .language = 13, .country = 1, .info = "probe", .protocol_major = 1, .protocol_minor = 9,
    .groups = DG_CONTROL | DG_IMAGE, .maker = "LunaticOS", .family = "probe", .name = "twain-probe"};
static identity source;
static HWND window;
static ULONGLONG started;

static void step(const char *what, WORD rc)
{
    WORD status[2] = {0};

    if (rc == 1) dsm(&app, source.id ? &source : NULL, DG_CONTROL, DAT_STATUS, MSG_GET, status);
    printf("%6lu ms  %s: %u%s", (DWORD)(GetTickCount64() - started), what, rc, rc == 1 ? "" : "\n");
    if (rc == 1) printf(" (failed, condition %u)\n", status[0]);
    fflush(stdout);
}

static BOOL set_cap(const char *what, WORD cap, WORD type, DWORD value)
{
    capability c = {cap, 5 /* one value */, GlobalAlloc(GHND, sizeof(one_value))};
    one_value *v = GlobalLock(c.data);
    WORD rc;

    v->type = type;
    v->item = value;
    GlobalUnlock(c.data);
    rc = dsm(&app, &source, DG_CONTROL, DAT_CAPABILITY, MSG_SET, &c);
    GlobalFree(c.data);
    step(what, rc);
    return rc == RC_SUCCESS;
}

static BOOL save(HANDLE dib, const WCHAR *path)
{
    BITMAPINFOHEADER *info = GlobalLock(dib);
    DWORD colors, size, written;
    BITMAPFILEHEADER file = {.bfType = 0x4d42};
    HANDLE out;
    BOOL ret;

    if (!info) return FALSE;
    colors = info->biBitCount <= 8 ? (info->biClrUsed ? info->biClrUsed : 1u << info->biBitCount) : 0;
    size = info->biSize + colors * 4 + (info->biWidth * info->biBitCount + 31) / 32 * 4 * abs(info->biHeight);
    printf("           picture: %ld x %ld, %u bits, %ld dots per metre\n", info->biWidth, info->biHeight,
           info->biBitCount, info->biXPelsPerMeter);
    if (GlobalSize(dib) < size) printf("           but only %lu of %lu bytes\n", (DWORD)GlobalSize(dib), size);
    file.bfOffBits = sizeof(file) + info->biSize + colors * 4;
    file.bfSize = sizeof(file) + size;
    out = CreateFileW(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    ret = out != INVALID_HANDLE_VALUE && GlobalSize(dib) >= size && WriteFile(out, &file, sizeof(file), &written, NULL) &&
          WriteFile(out, info, size, &written, NULL) && written == size;
    if (out != INVALID_HANDLE_VALUE) CloseHandle(out);
    GlobalUnlock(dib);
    return ret;
}

/* One picture: 0 saved, 1 failed, 3 cancelled */
static int transfer(const WCHAR *path)
{
    image_info info = {0};
    pending left = {0};
    HANDLE dib = NULL;
    int ret = 1;
    WORD rc;

    step("image info", rc = dsm(&app, &source, DG_IMAGE, DAT_IMAGEINFO, MSG_GET, &info));
    if (!rc) printf("           %ld x %ld, %d bits, type %d, %d dpi\n", info.width, info.height, info.bpp,
                    info.pixel_type, LOWORD(info.xres));
    step("native transfer", rc = dsm(&app, &source, DG_IMAGE, DAT_IMAGENATIVEXFER, MSG_GET, &dib));
    if (rc == RC_XFERDONE) ret = save(dib, path) ? 0 : 1;
    else if (rc == RC_CANCEL) ret = 3;
    if (dib) GlobalFree(dib);
    step("end of transfer", dsm(&app, &source, DG_CONTROL, DAT_PENDINGXFERS, MSG_ENDXFER, &left));
    return ret;
}

static int acquire(BOOL ui, const WCHAR *path)
{
    user_interface show = {ui, FALSE, window};
    int ret = -1;
    MSG msg;

    step("enable", dsm(&app, &source, DG_CONTROL, DAT_USERINTERFACE, MSG_ENABLEDS, &show));
    while (ret < 0 && GetMessageW(&msg, NULL, 0, 0) > 0)
    {
        event e = {&msg, 0};
        WORD rc = dsm(&app, &source, DG_CONTROL, DAT_EVENT, MSG_PROCESSEVENT, &e);

        if (e.message == MSG_XFERREADY) ret = transfer(path);
        else if (e.message == MSG_CLOSEDSREQ) step("closed by the user", 0), ret = 3;
        else if (rc != RC_DSEVENT) TranslateMessage(&msg), DispatchMessageW(&msg);
    }
    step("disable", dsm(&app, &source, DG_CONTROL, DAT_USERINTERFACE, MSG_DISABLEDS, &show));
    return ret;
}

static int list(void)
{
    WORD rc = dsm(&app, NULL, DG_CONTROL, DAT_IDENTITY, MSG_GETFIRST, &source);
    int count = 0;

    for (; !rc; rc = dsm(&app, NULL, DG_CONTROL, DAT_IDENTITY, MSG_GETNEXT, &source), count++)
        printf("%s | %s | %s\n", source.maker, source.family, source.name);
    printf("%6lu ms  %d sources\n", (DWORD)(GetTickCount64() - started), count);
    return count ? 0 : 2;
}

static int scan(int argc, WCHAR **argv, BOOL ui)
{
    char name[34] = {0};
    WORD rc;
    int i, times, ret = 1;

    WideCharToMultiByte(CP_ACP, 0, argv[2], -1, name, sizeof(name) - 1, NULL, NULL);
    for (rc = dsm(&app, NULL, DG_CONTROL, DAT_IDENTITY, MSG_GETFIRST, &source); !rc && strcmp(name, "-") && strcmp(name, source.name);)
        rc = dsm(&app, NULL, DG_CONTROL, DAT_IDENTITY, MSG_GETNEXT, &source);
    if (rc) return printf("no such source: %s\n", name), 2;
    step("open the source", rc = dsm(&app, NULL, DG_CONTROL, DAT_IDENTITY, MSG_OPENDS, &source));
    if (rc) return 1;
    if (!ui)
    {
        const WCHAR *mode = argc > 4 ? argv[4] : L"color";
        DWORD dpi = argc > 5 ? _wtoi(argv[5]) : 0;

        if (!wcscmp(mode, L"bw"))
        {
            /* A scanner without such a mode may still have gray with 1 bit */
            if (!set_cap("black and white", ICAP_PIXELTYPE, TY_UINT16, 0))
                set_cap("gray", ICAP_PIXELTYPE, TY_UINT16, 1), set_cap("1 bit", ICAP_BITDEPTH, TY_UINT16, 1);
        }
        else set_cap("mode", ICAP_PIXELTYPE, TY_UINT16, wcscmp(mode, L"gray") ? 2 : 1);
        if (dpi) set_cap("x resolution", ICAP_XRESOLUTION, TY_FIX32, dpi), set_cap("y resolution", ICAP_YRESOLUTION, TY_FIX32, dpi);
    }
    set_cap("one picture", CAP_XFERCOUNT, TY_INT16, 1);
    times = ui ? (argc > 4 ? _wtoi(argv[4]) : 1) : (argc > 6 ? _wtoi(argv[6]) : 1);
    for (i = 0; i < times; i++) ret = acquire(ui, argv[3]);
    step("close the source", dsm(&app, NULL, DG_CONTROL, DAT_IDENTITY, MSG_CLOSEDS, &source));
    return ret;
}

int wmain(int argc, WCHAR **argv)
{
    /* 64-bit programs have no twain_32.dll */
    HMODULE module = LoadLibraryW(sizeof(void *) == 8 ? L"twaindsm.dll" : L"twain_32.dll");
    int ret = 1;
    WORD rc;

    dsm = module ? (void *)GetProcAddress(module, "DSM_Entry") : NULL;
    if (!dsm) return printf("no TWAIN manager\n"), 1;
    if (argc < 2 || ((!wcscmp(argv[1], L"scan") || !wcscmp(argv[1], L"ui")) && argc < 4))
        return printf("list | select | scan NAME OUT.bmp [gray|color|bw] [DPI] [TIMES] | ui NAME OUT.bmp [TIMES]\n"), 1;
    window = CreateWindowW(L"static", L"twain-probe", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 40, 40, 300, 120, NULL, NULL, NULL, NULL);
    started = GetTickCount64();
    rc = dsm(&app, NULL, DG_CONTROL, DAT_PARENT, MSG_OPENDSM, &window);
    if (rc) return printf("the TWAIN manager does not open: %u\n", rc), 1;

    if (!wcscmp(argv[1], L"list")) ret = list();
    else if (!wcscmp(argv[1], L"select"))
    {
        step("select", rc = dsm(&app, NULL, DG_CONTROL, DAT_IDENTITY, MSG_USERSELECT, &source));
        if (!rc) printf("chosen: %s | %s | %s\n", source.maker, source.family, source.name);
        ret = rc == RC_CANCEL ? 3 : rc;
    }
    else ret = scan(argc, argv, !wcscmp(argv[1], L"ui"));

    source.id = 0;
    step("close the manager", dsm(&app, NULL, DG_CONTROL, DAT_PARENT, MSG_CLOSEDSM, &window));
    printf("exit %d\n", ret);
    return ret;
}
