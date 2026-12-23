/* Which x86-64-v2 instructions trap on this CPU, and what a trap costs (plans/compatibility-tab.md, task 5).
 *
 * An emulator can only help with an instruction that the CPU refuses. This runs every SSE4.1 and SSE4.2
 * instruction and POPCNT once, with a register and with a memory operand, and says "traps" or "RUNS"; then it
 * times a trap that the handler answers and steps over. It changes nothing on the machine.
 *
 *   gcc -O2 -Wall -Wextra -o cpu-probe tools/eeepc/cpu-probe.c && ./cpu-probe [-v]    (-v: every form, with its bytes)
 *   x86_64-w64-mingw32-gcc -O2 -Wall -Wextra -o cpu-probe.exe tools/eeepc/cpu-probe.c    # only the time, in Wine
 *
 * "SELFTEST" lines check the probe itself: UD2 must trap, NOP must run. */
#define _GNU_SOURCE
#include <stdio.h>
#include <string.h>
#include <stdint.h>

#define TRAPS 100000
static volatile long trapped;

static void report(const char *what, double seconds)
{
    printf("%s: %d traps in %.3f s, %.2f us each%s\n", what, TRAPS, seconds, seconds * 1e6 / TRAPS,
           trapped == TRAPS ? "" : "  (WRONG COUNT)");
}

/* UD2 stands for any refused instruction: it traps on every CPU. The handler does POPCNT's work. */
static uint64_t trap_loop(void)
{
    uint64_t sum = 0, value = 0x123456789abcdef0ull, result;
    for (int i = 0; i < TRAPS; i++)
    {
        __asm__ volatile("ud2" : "=a"(result) : "D"(value + i) : "cc");
        sum += result;
    }
    return sum;
}

static uint64_t expected_sum(void)
{
    uint64_t sum = 0;
    for (int i = 0; i < TRAPS; i++) sum += __builtin_popcountll(0x123456789abcdef0ull + i);
    return sum;
}

#ifdef _WIN32
#include <windows.h>

static LONG CALLBACK handler(EXCEPTION_POINTERS *info)
{
    if (info->ExceptionRecord->ExceptionCode != EXCEPTION_ILLEGAL_INSTRUCTION) return EXCEPTION_CONTINUE_SEARCH;
    trapped++;
    info->ContextRecord->Rax = __builtin_popcountll(info->ContextRecord->Rdi);
    info->ContextRecord->Rip += 2;
    return EXCEPTION_CONTINUE_EXECUTION;
}

int main(void)
{
    LARGE_INTEGER start, end, frequency;
    uint64_t sum;

    AddVectoredExceptionHandler(1, handler);
    QueryPerformanceFrequency(&frequency);
    QueryPerformanceCounter(&start);
    sum = trap_loop();
    QueryPerformanceCounter(&end);
    report("Win32 exception handler", (double)(end.QuadPart - start.QuadPart) / frequency.QuadPart);
    if (sum != expected_sum()) { printf("WRONG RESULT\n"); return 1; }
    return trapped != TRAPS;
}

#else
#include <cpuid.h>
#include <setjmp.h>
#include <signal.h>
#include <sys/mman.h>
#include <time.h>
#include <ucontext.h>

static sigjmp_buf jump;
static unsigned char *code;
static unsigned char memory[256] __attribute__((aligned(64)));

static void on_trap(int sig) { siglongjmp(jump, sig); }

static void on_timed_trap(int sig, siginfo_t *info, void *context)
{
    greg_t *regs = ((ucontext_t *)context)->uc_mcontext.gregs;
    (void)sig; (void)info;
    trapped++;
    regs[REG_RAX] = __builtin_popcountll(regs[REG_RDI]);
    regs[REG_RIP] += 2;
}

/* Runs the bytes with rdi at "memory"; 0 if they ran, else the signal. */
static int run(const unsigned char *bytes, int count)
{
    int sig = sigsetjmp(jump, 1);
    if (sig) return sig;
    memcpy(code, bytes, count);
    code[count] = 0xc3; /* ret */
    __asm__ volatile("call *%0" : : "r"(code), "D"(memory)
                     : "rax", "rcx", "rdx", "rsi", "r8", "r9", "r10", "r11", "cc", "memory",
                       "xmm0", "xmm1", "xmm2", "xmm3", "xmm4", "xmm5", "xmm6", "xmm7");
    return 0;
}

enum { REG = 1, MEM = 2, IMM = 4, W = 8 }; /* the forms it has, an immediate byte, a 64-bit form as well */
struct instruction { const char *name; unsigned char prefix, map, opcode, flags; };

#define M38 0x38
#define M3A 0x3a
#define BOTH (REG | MEM)
static const struct instruction instructions[] =
{
    /* SSE4.1 */
    {"pblendvb", 0x66, M38, 0x10, BOTH}, {"blendvps", 0x66, M38, 0x14, BOTH}, {"blendvpd", 0x66, M38, 0x15, BOTH},
    {"ptest", 0x66, M38, 0x17, BOTH},
    {"pmovsxbw", 0x66, M38, 0x20, BOTH}, {"pmovsxbd", 0x66, M38, 0x21, BOTH}, {"pmovsxbq", 0x66, M38, 0x22, BOTH},
    {"pmovsxwd", 0x66, M38, 0x23, BOTH}, {"pmovsxwq", 0x66, M38, 0x24, BOTH}, {"pmovsxdq", 0x66, M38, 0x25, BOTH},
    {"pmuldq", 0x66, M38, 0x28, BOTH}, {"pcmpeqq", 0x66, M38, 0x29, BOTH}, {"movntdqa", 0x66, M38, 0x2a, MEM},
    {"packusdw", 0x66, M38, 0x2b, BOTH},
    {"pmovzxbw", 0x66, M38, 0x30, BOTH}, {"pmovzxbd", 0x66, M38, 0x31, BOTH}, {"pmovzxbq", 0x66, M38, 0x32, BOTH},
    {"pmovzxwd", 0x66, M38, 0x33, BOTH}, {"pmovzxwq", 0x66, M38, 0x34, BOTH}, {"pmovzxdq", 0x66, M38, 0x35, BOTH},
    {"pminsb", 0x66, M38, 0x38, BOTH}, {"pminsd", 0x66, M38, 0x39, BOTH}, {"pminuw", 0x66, M38, 0x3a, BOTH},
    {"pminud", 0x66, M38, 0x3b, BOTH}, {"pmaxsb", 0x66, M38, 0x3c, BOTH}, {"pmaxsd", 0x66, M38, 0x3d, BOTH},
    {"pmaxuw", 0x66, M38, 0x3e, BOTH}, {"pmaxud", 0x66, M38, 0x3f, BOTH}, {"pmulld", 0x66, M38, 0x40, BOTH},
    {"phminposuw", 0x66, M38, 0x41, BOTH},
    {"roundps", 0x66, M3A, 0x08, BOTH | IMM}, {"roundpd", 0x66, M3A, 0x09, BOTH | IMM},
    {"roundss", 0x66, M3A, 0x0a, BOTH | IMM}, {"roundsd", 0x66, M3A, 0x0b, BOTH | IMM},
    {"blendps", 0x66, M3A, 0x0c, BOTH | IMM}, {"blendpd", 0x66, M3A, 0x0d, BOTH | IMM},
    {"pblendw", 0x66, M3A, 0x0e, BOTH | IMM}, {"pextrb", 0x66, M3A, 0x14, BOTH | IMM},
    {"pextrw (0F3A)", 0x66, M3A, 0x15, BOTH | IMM}, {"pextrd/q", 0x66, M3A, 0x16, BOTH | IMM | W},
    {"extractps", 0x66, M3A, 0x17, BOTH | IMM}, {"pinsrb", 0x66, M3A, 0x20, BOTH | IMM},
    {"insertps", 0x66, M3A, 0x21, BOTH | IMM}, {"pinsrd/q", 0x66, M3A, 0x22, BOTH | IMM | W},
    {"dpps", 0x66, M3A, 0x40, BOTH | IMM}, {"dppd", 0x66, M3A, 0x41, BOTH | IMM},
    {"mpsadbw", 0x66, M3A, 0x42, BOTH | IMM},
    /* SSE4.2 */
    {"pcmpgtq", 0x66, M38, 0x37, BOTH}, {"pcmpestrm", 0x66, M3A, 0x60, BOTH | IMM},
    {"pcmpestri", 0x66, M3A, 0x61, BOTH | IMM}, {"pcmpistrm", 0x66, M3A, 0x62, BOTH | IMM},
    {"pcmpistri", 0x66, M3A, 0x63, BOTH | IMM}, {"crc32 r/m8", 0xf2, M38, 0xf0, BOTH | W},
    {"crc32 r/m32", 0xf2, M38, 0xf1, BOTH | W},
    /* POPCNT */
    {"popcnt", 0xf3, 0, 0xb8, BOTH | W},
};

static int encode(unsigned char *out, const struct instruction *in, int operand16, int wide, int form)
{
    int n = 0;
    if (operand16) out[n++] = 0x66;
    if (in->prefix) out[n++] = in->prefix;
    if (wide) out[n++] = 0x48;
    out[n++] = 0x0f;
    if (in->map) out[n++] = in->map;
    out[n++] = in->opcode;
    out[n++] = form == REG ? 0xc7 : 0x07; /* xmm0/eax and xmm7/edi, or [rdi] */
    if (in->flags & IMM) out[n++] = 0;
    return n;
}

int main(int argc, char **argv)
{
    static const unsigned char ud2[] = {0x0f, 0x0b}, nop[] = {0x90};
    static const unsigned char movbe[] = {0x0f, 0x38, 0xf0, 0x07}, lzcnt[] = {0xf3, 0x0f, 0xbd, 0x07},
                               tzcnt[] = {0xf3, 0x0f, 0xbc, 0x07};
    int verbose = argc > 1 && !strcmp(argv[1], "-v"), ran = 0, traps = 0, bad = 0;
    unsigned int a, b, c = 0, d;
    struct sigaction action = {.sa_handler = on_trap};
    struct timespec start, end;
    uint64_t sum;

    code = mmap(NULL, 4096, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (code == MAP_FAILED) { perror("mmap"); return 2; }
    memset(memory, 1, sizeof(memory));
    sigaction(SIGILL, &action, NULL);
    sigaction(SIGSEGV, &action, NULL);
    sigaction(SIGBUS, &action, NULL);

    __get_cpuid(1, &a, &b, &c, &d);
    printf("CPUID: ssse3 %d, sse4.1 %d, sse4.2 %d, popcnt %d, movbe %d, cx16 %d\n", c >> 9 & 1, c >> 19 & 1,
           c >> 20 & 1, c >> 23 & 1, c >> 22 & 1, c >> 13 & 1);
    if (run(ud2, 2) != SIGILL || run(nop, 1)) { printf("SELFTEST failed\n"); return 2; }
    printf("SELFTEST ok\n");

    for (size_t i = 0; i < sizeof(instructions) / sizeof(*instructions); i++)
    {
        const struct instruction *in = &instructions[i];
        int crc32_or_popcnt = in->prefix != 0x66 && in->opcode != 0xf0;
        for (int form = REG; form <= MEM; form++)
        {
            if (!(in->flags & form)) continue;
            for (int size = 0; size < 3; size++) /* 32-bit (or the only one), 64-bit, 16-bit */
            {
                unsigned char bytes[16];
                int count, sig;
                if (size == 1 && !(in->flags & W)) continue;
                if (size == 2 && !crc32_or_popcnt) continue;
                count = encode(bytes, in, size == 2, size == 1, form);
                sig = run(bytes, count);
                if (sig == SIGILL) traps++;
                else if (sig) bad++;
                else ran++;
                if (verbose || sig != SIGILL)
                {
                    printf("  %-14s %-8s %-6s %-12s", in->name, form == REG ? "register" : "memory",
                           size == 1 ? "64-bit" : size == 2 ? "16-bit" : "",
                           sig == SIGILL ? "traps" : sig ? "OTHER SIGNAL" : "RUNS");
                    for (int j = 0; j < count; j++) printf(" %02x", bytes[j]);
                    printf("\n");
                }
            }
        }
    }
    printf("%d forms trap, %d run, %d end in another signal\n", traps, ran, bad);
    printf("For comparison: movbe %s, lzcnt %s, tzcnt %s (without a trap, the last two may run as BSR and BSF)\n",
           run(movbe, 4) ? "traps" : "runs", run(lzcnt, 4) ? "traps" : "runs", run(tzcnt, 4) ? "traps" : "runs");

    memset(&action, 0, sizeof(action));
    action.sa_sigaction = on_timed_trap;
    action.sa_flags = SA_SIGINFO;
    sigaction(SIGILL, &action, NULL);
    clock_gettime(CLOCK_MONOTONIC, &start);
    sum = trap_loop();
    clock_gettime(CLOCK_MONOTONIC, &end);
    report("Linux signal handler", end.tv_sec - start.tv_sec + (end.tv_nsec - start.tv_nsec) / 1e9);
    if (sum != expected_sum()) { printf("WRONG RESULT\n"); return 1; }
    return bad != 0;
}
#endif
