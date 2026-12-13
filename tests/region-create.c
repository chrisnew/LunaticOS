/* ExtCreateRegion from a rectangle list must give the same region, rectangle for rectangle, as a union of the
 * rectangles one by one (CombineRgn RGN_OR), whatever form the list has: a region's own GetRegionData output, the
 * same with its bands split into touching bands of the same spans (not coalesced), with rectangles split into
 * touching pieces, and shuffled. Wine 0246 builds the region in one pass for banded lists (plans/rover-idle-cpu.md).
 * Usage: region-create-test.exe [ROUNDS]; prints PASS or FAIL lines, exit code 0 when all pass. Also runs on XP. */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>

static unsigned seed = 12345;
static int rnd(int n) { seed = seed * 1103515245 + 12345; return (int)((seed >> 16) % (unsigned)n); }

static RGNDATA *data_of(HRGN rgn)
{
    DWORD size = GetRegionData(rgn, 0, NULL);
    RGNDATA *data = malloc(size);
    GetRegionData(rgn, size, data);
    return data;
}

static RGNDATA *make_data(const RECT *rects, DWORD count)
{
    RGNDATA *data = calloc(1, sizeof(RGNDATAHEADER) + count * sizeof(RECT) + sizeof(RECT));
    DWORD i;
    data->rdh.dwSize = sizeof(RGNDATAHEADER);
    data->rdh.iType = RDH_RECTANGLES;
    data->rdh.nCount = count;
    data->rdh.nRgnSize = count * sizeof(RECT);
    SetRectEmpty(&data->rdh.rcBound);
    for (i = 0; i < count; i++) UnionRect(&data->rdh.rcBound, &data->rdh.rcBound, &rects[i]);
    memcpy(data->Buffer, rects, count * sizeof(RECT));
    return data;
}

static HRGN union_of(const RECT *rects, DWORD count)
{
    HRGN rgn = CreateRectRgn(0, 0, 0, 0), one;
    DWORD i;
    for (i = 0; i < count; i++)
    {
        if (IsRectEmpty(&rects[i])) continue;
        one = CreateRectRgnIndirect(&rects[i]);
        CombineRgn(rgn, rgn, one, RGN_OR);
        DeleteObject(one);
    }
    return rgn;
}

static int same(HRGN a, HRGN b)
{
    RGNDATA *x = data_of(a), *y = data_of(b);
    int ok = x->rdh.nCount == y->rdh.nCount && EqualRect(&x->rdh.rcBound, &y->rdh.rcBound) &&
             !memcmp(x->Buffer, y->Buffer, x->rdh.nCount * sizeof(RECT));
    free(x); free(y);
    return ok;
}

static int failures, checks;

static void check(const char *what, int round, const RECT *rects, DWORD count)
{
    RGNDATA *data = make_data(rects, count);
    HRGN made = ExtCreateRegion(NULL, sizeof(RGNDATAHEADER) + count * sizeof(RECT), data), ref = union_of(rects, count);
    checks++;
    if (!made || !same(made, ref))
    {
        if (failures++ < 10) printf("FAIL %s round %d (%lu rects)\n", what, round, (unsigned long)count);
    }
    if (made) DeleteObject(made);
    DeleteObject(ref);
    free(data);
}

static HRGN random_region(void)
{
    HRGN rgn = CreateRectRgn(0, 0, 0, 0), part;
    int i, n = 1 + rnd(6);
    for (i = 0; i < n; i++)
    {
        int x = rnd(120), y = rnd(120), w = 1 + rnd(80), h = 1 + rnd(80);
        switch (rnd(3))
        {
        case 0: part = CreateRectRgn(x, y, x + w, y + h); break;
        case 1: part = CreateEllipticRgn(x, y, x + w, y + h); break;
        default: part = CreateRoundRectRgn(x, y, x + w, y + h, 1 + rnd(20), 1 + rnd(20)); break;
        }
        CombineRgn(rgn, rgn, part, i ? (rnd(4) ? RGN_OR : rnd(2) ? RGN_DIFF : RGN_XOR) : RGN_OR);
        DeleteObject(part);
    }
    return rgn;
}

int main(int argc, char **argv)
{
    int rounds = argc > 1 ? atoi(argv[1]) : 2000, round;
    RECT *buf = malloc(sizeof(RECT) * 100000);

    for (round = 0; round < rounds; round++)
    {
        HRGN rgn = random_region();
        RGNDATA *data = data_of(rgn);
        RECT *rects = (RECT *)data->Buffer;
        DWORD n = data->rdh.nCount, i, m;

        check("as GetRegionData gives it", round, rects, n);

        /* every band of height > 1 split into two touching bands with the same spans */
        for (i = m = 0; i < n; )
        {
            DWORD j, k = i;
            while (k < n && rects[k].top == rects[i].top) k++;
            if (rects[i].bottom - rects[i].top > 1)
            {
                int mid = rects[i].top + 1 + rnd(rects[i].bottom - rects[i].top - 1);
                for (j = i; j < k; j++) { buf[m] = rects[j]; buf[m++].bottom = mid; }
                for (j = i; j < k; j++) { buf[m] = rects[j]; buf[m++].top = mid; }
            }
            else for (j = i; j < k; j++) buf[m++] = rects[j];
            i = k;
        }
        check("bands split (not coalesced)", round, buf, m);

        /* a rectangle split into two touching pieces in its band */
        for (i = m = 0; i < n; i++)
        {
            buf[m] = rects[i];
            if (rects[i].right - rects[i].left > 1 && !rnd(3))
            {
                int mid = rects[i].left + 1 + rnd(rects[i].right - rects[i].left - 1);
                buf[m].right = mid; m++;
                buf[m] = rects[i]; buf[m].left = mid;
            }
            m++;
        }
        check("rectangles split in a band", round, buf, m);

        /* shuffled, overlapping and empty rectangles */
        for (i = 0; i < n; i++) buf[i] = rects[i];
        for (i = n; i > 1; i--) { DWORD j = rnd(i); RECT t = buf[i - 1]; buf[i - 1] = buf[j]; buf[j] = t; }
        m = n;
        if (n) { buf[m] = buf[0]; OffsetRect(&buf[m], 3, 2); m++; SetRect(&buf[m++], 5, 5, 5, 9); }
        check("shuffled and overlapping", round, buf, m);

        free(data);
        DeleteObject(rgn);
    }
    printf("%s: %d of %d checks failed\n", failures ? "FAIL" : "PASS", failures, checks);
    return failures != 0;
}
