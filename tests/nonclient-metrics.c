/* The non-client metrics and the system metrics that come from their fonts,
 * and what a call costs (Wine L0004, plans/gui-costs.md task 12). Every move
 * or resize of a window with a sizing border asks for them: Wine's
 * get_min_max_info calls SPI_GETNONCLIENTMETRICS and GetSystemMetrics.
 * Usage: nonclient-metrics [CALLS [change]]   CALLS default 2000. Prints the
 * values (the same before and after a change of how they are computed), the
 * microseconds per SystemParametersInfoW(SPI_GETNONCLIENTMETRICS) and per
 * GetSystemMetrics(SM_CYMENUCHECK), and PASS when every call answered and
 * gave the same values as the first. With "change" it then sets a 40 px
 * caption font for the session only (no SPIF_UPDATEINIFILE), checks that the
 * caption height and SM_CYCAPTION grow with it, and sets the old metrics
 * back: a value kept from before must not survive a new font. Runs on XP as
 * well. */
#ifndef UNICODE
#define UNICODE
#endif
#include <windows.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static double now_us(void)
{
    static LARGE_INTEGER frequency;
    LARGE_INTEGER counter;
    if (!frequency.QuadPart) QueryPerformanceFrequency(&frequency);
    QueryPerformanceCounter(&counter);
    return counter.QuadPart * 1e6 / frequency.QuadPart;
}

int main(int argc, char **argv)
{
    static const struct { int index; const char *name; } metrics[] = {
        {SM_CYCAPTION, "SM_CYCAPTION"}, {SM_CYSMCAPTION, "SM_CYSMCAPTION"}, {SM_CYMENU, "SM_CYMENU"},
        {SM_CXMIN, "SM_CXMIN"}, {SM_CYMIN, "SM_CYMIN"}, {SM_CXMENUCHECK, "SM_CXMENUCHECK"},
        {SM_CYMENUCHECK, "SM_CYMENUCHECK"}, {SM_CXMINTRACK, "SM_CXMINTRACK"}, {SM_CYMINTRACK, "SM_CYMINTRACK"},
    };
    int calls = argc > 1 ? atoi(argv[1]) : 2000, i, bad = 0, first[9];
    NONCLIENTMETRICSW ncm, again;
    double start, spi_us, metric_us;

    if (calls < 1) calls = 1;
    /* XP's size: without iPaddedBorderWidth (Vista's). */
    memset(&ncm, 0, sizeof(ncm));
    ncm.cbSize = offsetof(NONCLIENTMETRICSW, lfMessageFont) + sizeof(LOGFONTW);
    if (!SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, ncm.cbSize, &ncm, 0))
    {
        printf("SPI_GETNONCLIENTMETRICS failed: %lu\nFAIL\n", GetLastError());
        return 1;
    }
    printf("iBorderWidth %d iScrollWidth %d iScrollHeight %d\n", ncm.iBorderWidth, ncm.iScrollWidth, ncm.iScrollHeight);
    printf("iCaptionWidth %d iCaptionHeight %d caption font %ls %ld\n", ncm.iCaptionWidth, ncm.iCaptionHeight,
           ncm.lfCaptionFont.lfFaceName, ncm.lfCaptionFont.lfHeight);
    printf("iSmCaptionWidth %d iSmCaptionHeight %d small caption font %ls %ld\n", ncm.iSmCaptionWidth,
           ncm.iSmCaptionHeight, ncm.lfSmCaptionFont.lfFaceName, ncm.lfSmCaptionFont.lfHeight);
    printf("iMenuWidth %d iMenuHeight %d menu font %ls %ld\n", ncm.iMenuWidth, ncm.iMenuHeight,
           ncm.lfMenuFont.lfFaceName, ncm.lfMenuFont.lfHeight);
    for (i = 0; i < 9; i++)
    {
        first[i] = GetSystemMetrics(metrics[i].index);
        printf("%s %d\n", metrics[i].name, first[i]);
    }

    start = now_us();
    for (i = 0; i < calls; i++)
    {
        again.cbSize = ncm.cbSize;
        if (!SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, again.cbSize, &again, 0) ||
            memcmp(&again, &ncm, ncm.cbSize))
            bad++;
    }
    spi_us = (now_us() - start) / calls;
    start = now_us();
    for (i = 0; i < calls; i++)
        if (GetSystemMetrics(SM_CYMENUCHECK) != first[6]) bad++;
    metric_us = (now_us() - start) / calls;

    printf("%d calls each: SPI_GETNONCLIENTMETRICS %.2f us, GetSystemMetrics(SM_CYMENUCHECK) %.2f us\n",
           calls, spi_us, metric_us);

    if (argc > 2 && !strcmp(argv[2], "change"))
    {
        NONCLIENTMETRICSW big = ncm;
        int caption;
        big.lfCaptionFont.lfHeight = -40;
        if (!SystemParametersInfoW(SPI_SETNONCLIENTMETRICS, big.cbSize, &big, 0)) bad++;
        again.cbSize = ncm.cbSize;
        SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, again.cbSize, &again, 0);
        caption = GetSystemMetrics(SM_CYCAPTION);
        printf("with a 40 px caption font: iCaptionHeight %d SM_CYCAPTION %d\n", again.iCaptionHeight, caption);
        if (again.iCaptionHeight <= ncm.iCaptionHeight || caption <= first[0]) bad++;
        if (!SystemParametersInfoW(SPI_SETNONCLIENTMETRICS, ncm.cbSize, &ncm, 0)) bad++;
        again.cbSize = ncm.cbSize;
        SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, again.cbSize, &again, 0);
        caption = GetSystemMetrics(SM_CYCAPTION);
        printf("set back: iCaptionHeight %d SM_CYCAPTION %d\n", again.iCaptionHeight, caption);
        if (memcmp(&again, &ncm, ncm.cbSize) || caption != first[0]) bad++;
    }
    if (bad) printf("%d calls failed or differed\n", bad);
    printf("%s\n", bad ? "FAIL" : "PASS");
    return bad ? 1 : 0;
}
