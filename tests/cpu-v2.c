/* A program that asked for a newer x86-64 processor (the word CPU=v2 among its layers, Wine patch
 * L0021) on one without SSE4.1, SSE4.2 and POPCNT: CPUID and Windows say it has them, and they work,
 * with the faults a real processor would give. 64-bit only.
 *
 *   __COMPAT_LAYER=CPU=v2 wine cpu-v2-test.exe        all checks
 *   wine cpu-v2-test.exe without                      without the word: they are refused
 *
 * On a processor that has them it passes too, and says so: nothing is emulated then. */
#include <windows.h>
#include <intrin.h>
#include <stdio.h>
#include <stdint.h>

static int failures;
static volatile DWORD code;
static volatile ULONG_PTR info[2];
static LONG handled;

static void check(BOOL ok, const char *what)
{
    printf("%s: %s\n", ok ? "ok" : "FAILED", what);
    if (!ok) failures++;
}

/* Steps over the instruction that faulted; its length is in r15. */
static LONG CALLBACK handler(EXCEPTION_POINTERS *exc)
{
    if (exc->ExceptionRecord->ExceptionCode != EXCEPTION_ACCESS_VIOLATION &&
        exc->ExceptionRecord->ExceptionCode != STATUS_GUARD_PAGE_VIOLATION &&
        exc->ExceptionRecord->ExceptionCode != EXCEPTION_ILLEGAL_INSTRUCTION) return EXCEPTION_CONTINUE_SEARCH;
    if (exc->ContextRecord->R15 > 15) return EXCEPTION_CONTINUE_SEARCH;
    code = exc->ExceptionRecord->ExceptionCode;
    info[0] = exc->ExceptionRecord->NumberParameters > 0 ? exc->ExceptionRecord->ExceptionInformation[0] : 99;
    info[1] = exc->ExceptionRecord->NumberParameters > 1 ? exc->ExceptionRecord->ExceptionInformation[1] : 99;
    exc->ContextRecord->Rip += exc->ContextRecord->R15;
    InterlockedIncrement(&handled);
    return EXCEPTION_CONTINUE_EXECUTION;
}

static uint64_t popcnt(uint64_t value)
{
    uint64_t result = 99;
    __asm__ volatile("mov $5,%%r15\n\tpopcntq %1,%0" : "+a"(result) : "D"(value) : "r15", "cc");
    return result;
}

static uint64_t popcnt_at(const void *p)
{
    uint64_t result = 99;
    __asm__ volatile("mov $5,%%r15\n\tpopcntq (%1),%0" : "+a"(result) : "D"(p) : "r15", "cc");
    return result;
}

static void pextrd_to(void *p, uint32_t value)
{
    __asm__ volatile("mov $6,%%r15\n\tmovd %1,%%xmm0\n\tpextrd $0,%%xmm0,(%0)" : : "D"(p), "a"(value) : "r15", "xmm0", "memory");
}

static void pmulld_from(const void *p)
{
    __asm__ volatile("mov $5,%%r15\n\tpmulld (%0),%%xmm0" : : "D"(p) : "r15", "xmm0");
}

/* the bytes of CPUID in a constant, which must stay */
static __attribute__((noinline)) uint32_t constant(void)
{
    uint32_t value;
    __asm__ volatile("movl $0x11a20f22,%0" : "=r"(value));
    return value;
}

static DWORD WINAPI thread(void *arg)
{
    uint64_t sum = 0, seed = (uint64_t)(ULONG_PTR)arg;
    for (int i = 0; i < 20000; i++) sum += popcnt(~(uint64_t)0 >> ((seed + i) & 63)) - (64 - ((seed + i) & 63));
    return sum != 0;
}

int main(int argc, char **argv)
{
    static const uint32_t a[4] __attribute__((aligned(16))) = {3, 0xffffffff, 7, 100000}, b[4] = {5, 6, 0x10000000, 100000};
    BOOL without = argc > 1 && !strcmp(argv[1], "without");
    uint32_t r[4] __attribute__((aligned(16)));
    uint64_t crc = 0xffffffff;
    LARGE_INTEGER start, end, freq;
    HANDLE threads[4];
    int regs[4], text = 0;
    DWORD ret;
    double d;

    AddVectoredExceptionHandler(1, handler);
    __cpuid(regs, 1);
    printf("CPUID 1: ecx %08x\n", regs[2]);
    if (without)
    {
        BOOL has = regs[2] >> 23 & 1;
        ret = popcnt(0xff);
        check(has ? ret == 8 : code == EXCEPTION_ILLEGAL_INSTRUCTION && ret == 99, has ? "the processor has POPCNT" : "POPCNT is refused");
        check(has || !IsProcessorFeaturePresent(38), "and Windows does not claim SSE4.2");
        printf(failures ? "FAIL\n" : "PASS\n");
        return failures;
    }
    check((regs[2] & 0x980000) == 0x980000, "CPUID says SSE4.1, SSE4.2 and POPCNT");
    check(IsProcessorFeaturePresent(37) && IsProcessorFeaturePresent(38), "IsProcessorFeaturePresent says SSE4.1 and SSE4.2");
    __cpuid(regs, 0);
    memcpy(&text, &regs[1], 4);
    check(text == 0x756e6547 || text == 0x68747541, "CPUID's other answers are the processor's");
    check(constant() == 0x11a20f22, "the bytes of CPUID in a constant are left alone");

    code = 0;
    check(popcnt(0xff00ff00ff) == 24 && popcnt(0) == 0 && !code, "POPCNT");
    __asm__ volatile("crc32q %1,%0" : "+r"(crc) : "r"((uint64_t)0x3837363534333231));
    __asm__ volatile("crc32b %1,%0" : "+r"(crc) : "r"((uint8_t)'9'));
    check((uint32_t)~crc == 0xe3069283, "CRC32 of \"123456789\"");
    __asm__ volatile("movdqu %1,%%xmm3\n\tpmulld %2,%%xmm3\n\tmovdqu %%xmm3,%0" : "=m"(r) : "m"(b), "m"(a) : "xmm3");
    check(r[0] == 15 && r[1] == (uint32_t)-6 && r[2] == 0x70000000 && r[3] == 1410065408, "PMULLD");
    d = -2.5;
    __asm__ volatile("roundsd $1,%0,%0" : "+x"(d));
    check(d == -3.0, "ROUNDSD");

    code = 0;
    check(popcnt_at((void *)0x18) == 99 && code == EXCEPTION_ACCESS_VIOLATION && !info[0] && info[1] == 0x18,
          "reading a bad address is an access violation there");
    code = 0;
    pextrd_to((void *)0x28, 1);
    check(code == EXCEPTION_ACCESS_VIOLATION && info[0] == 1 && info[1] == 0x28, "writing one, too");
    code = 0;
    pmulld_from((const char *)a + 4);
    check(code == EXCEPTION_ACCESS_VIOLATION && info[1] == ~(ULONG_PTR)0, "an operand that is not aligned is one without an address");
    code = 0;
    popcnt_at((void *)0x1234567812345678);
    check(code == EXCEPTION_ACCESS_VIOLATION && info[1] == ~(ULONG_PTR)0, "an address that cannot be one, too");
    code = 0;
    __asm__ volatile("mov $2,%%r15\n\tud2" : : : "r15");
    check(code == EXCEPTION_ILLEGAL_INSTRUCTION, "the program's own UD2 stays an illegal instruction");

    {
        char *watched = VirtualAlloc(NULL, 0x10000, MEM_RESERVE | MEM_COMMIT | MEM_WRITE_WATCH, PAGE_READWRITE);
        void *pages[16];
        ULONG_PTR count = 16;
        DWORD size;

        code = 0;
        pextrd_to(watched + 0x3010, 77);
        GetWriteWatch(0, watched, 0x10000, pages, &count, &size);
        check(!code && *(int *)(watched + 0x3010) == 77 && count == 1 && pages[0] == watched + 0x3000, "a watched page is written and noted");
    }
    {
        char *jit = VirtualAlloc(NULL, 0x1000, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE);

        memcpy(jit, "\xf3\x48\x0f\xb8\xc1\xc3", 6); /* popcnt %rcx,%rax; ret */
        check(((uint64_t (*)(uint64_t))jit)(0x7f) == 7, "in code made at run time");
    }
    {
        char *guarded = VirtualAlloc(NULL, 0x1000, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE | PAGE_GUARD);

        code = 0;
        pextrd_to(guarded + 8, 5);
        check(code == STATUS_GUARD_PAGE_VIOLATION, "a guard page says so once");
        code = 0;
        pextrd_to(guarded + 8, 5);
        check(!code && *(int *)(guarded + 8) == 5, "and is an ordinary page then");
    }

    for (int i = 0; i < 4; i++) threads[i] = CreateThread(NULL, 0, thread, (void *)(ULONG_PTR)(i * 7), 0, NULL);
    for (int i = 0; i < 4; i++)
    {
        WaitForSingleObject(threads[i], INFINITE);
        GetExitCodeThread(threads[i], &ret);
        failures += ret != 0;
        if (ret) printf("FAILED: thread %d\n", i);
    }

    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&start);
    for (int i = 0; i < 100000; i++) popcnt(i);
    QueryPerformanceCounter(&end);
    d = (double)(end.QuadPart - start.QuadPart) / freq.QuadPart * 10;
    printf("a POPCNT takes %.2f us%s\n", d, d < 0.1 ? ": this processor has it, nothing was emulated" : "");
    printf(failures ? "FAIL\n" : "PASS\n");
    return failures != 0;
}
