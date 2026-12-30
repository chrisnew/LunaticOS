/* The raster font of XP's Command Prompt (Terminal, vgaoem.fon) has the OEM code page's
 * characters: it reports OEM_CHARSET, and Unicode text is drawn through that code page. Wine
 * took it for a Windows-1252 font, and "ä" showed as the character that has its 1252 code (E4)
 * in code page 437.
 * PASS or FAIL for each case; exit code 0 when all pass, 2 without the font. Runs on XP too. */
#include <windows.h>
#include <stdio.h>
#include <string.h>

#define CELL 32
static int failures;
static DWORD *bits;
static HDC dc;

static void check(const char *what, BOOL ok)
{
    printf("%s: %s\n", ok ? "PASS" : "FAIL", what);
    if (!ok) failures++;
}

/* The cell with WC, or with the byte CH where WC is 0; returns the pixels drawn. */
static int draw(WCHAR wc, char ch, DWORD *out)
{
    RECT all = {0, 0, CELL, CELL};
    int i, count = 0;
    FillRect(dc, &all, GetStockObject(BLACK_BRUSH));
    if (wc) TextOutW(dc, 0, 0, &wc, 1);
    else TextOutA(dc, 0, 0, &ch, 1);
    GdiFlush();
    memcpy(out, bits, CELL * CELL * sizeof(*out));
    for (i = 0; i < CELL * CELL; i++) count += (out[i] & 0xffffff) != 0;
    return count;
}

int main(void)
{
    static const BYTE charsets[] = {DEFAULT_CHARSET, OEM_CHARSET};
    static DWORD one[CELL * CELL], two[CELL * CELL];
    BITMAPINFO info = {.bmiHeader = {sizeof(info.bmiHeader), CELL, -CELL, 1, 32, BI_RGB}};
    TEXTMETRICA tm;
    char face[LF_FACESIZE], text[100];
    int i, row;

    setvbuf(stdout, NULL, _IONBF, 0);
    dc = CreateCompatibleDC(NULL);
    SelectObject(dc, CreateDIBSection(dc, &info, DIB_RGB_COLORS, (void **)&bits, NULL, 0));
    SetTextColor(dc, RGB(255, 255, 255));
    SetBkMode(dc, TRANSPARENT);
    for (i = 0; i < 2; i++)
    {
        SelectObject(dc, CreateFontA(12, 8, 0, 0, FW_NORMAL, 0, 0, 0, charsets[i], 0, 0, 0,
                                     FIXED_PITCH | FF_MODERN, "Terminal"));
        GetTextFaceA(dc, sizeof(face), face);
        GetTextMetricsA(dc, &tm);
        if (lstrcmpiA(face, "Terminal") || (tm.tmPitchAndFamily & TMPF_TRUETYPE))
        {
            printf("no Terminal raster font here (%s)\n", face);
            return 2;
        }
        sprintf(text, "charset %d asked for, %d reported", charsets[i], GetTextCharset(dc));
        check(text, GetTextCharset(dc) == OEM_CHARSET);

        /* An a with dots: from the letter's body down both are the same. */
        draw('a', 0, one);
        draw(0x00e4, 0, two);
        row = tm.tmAscent - 4;
        check("U+00E4 has the body of an a", !memcmp(one + row * CELL, two + row * CELL, (CELL - row) * CELL * sizeof(*one)));
        check("U+00E4 is not an a", memcmp(one, two, sizeof(one)));
        check("U+2588 fills its cell", draw(0x2588, 0, one) == tm.tmAveCharWidth * tm.tmHeight);
        if (GetOEMCP() == 437 || GetOEMCP() == 850)
        {
            draw(0, (char)0x84, one);
            check("the byte 84 is U+00E4 (TextOutA)", !memcmp(one, two, sizeof(one)));
        }
    }
    printf("%s\n", failures ? "FAIL" : "PASS");
    return failures != 0;
}
