/* Compares the emulator of SSE4.1, SSE4.2 and POPCNT (Wine patch L0021) with the CPU this runs on.
 *
 * Makes random instructions of every kind, with random operands, addressing modes, registers, flags and
 * rounding modes, runs each on the CPU and in the emulator from the same state, and compares every register,
 * the flags, MXCSR and the memory. A Linux program for a CPU that has the instructions:
 *
 *   U=.local/wine-upstream/dlls/ntdll/unix
 *   gcc -O2 -Wall -Wextra -I$U -o emulate-v2 tests/emulate-v2.c $U/emulate_v2.c
 *   ./emulate-v2 [CASES PER INSTRUCTION] [SEED]
 *
 * 64-bit code only; of 32-bit code it checks the decoding of a few instructions against known results. */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include "emulate_v2.h"

struct cpu_state
{
    uint64_t gpr[16];
    uint64_t eflags;
    uint32_t mxcsr, pad;
    union emu_xmm xmm[16];
} __attribute__((aligned(16)));

struct cpu_state cpu_in, cpu_out;
void *cpu_code;
uint64_t cpu_saved_rsp;
void run_on_cpu(void);
void run_on_cpu_back(void);

/* Loads cpu_in, jumps to the instruction, which jumps back, and stores cpu_out. rsp is random in between,
 * so nothing may use the stack there: no signal handler runs on it. */
#define EACH16(m) m(0) m(1) m(2) m(3) m(4) m(5) m(6) m(7) m(8) m(9) m(10) m(11) m(12) m(13) m(14) m(15)
#define LOAD_XMM(n) "movdqa cpu_in+144+16*" #n "(%rip),%xmm" #n "\n"
#define SAVE_XMM(n) "movdqa %xmm" #n ",cpu_out+144+16*" #n "(%rip)\n"
#define GPRS(m) m(rax,0) m(rcx,1) m(rdx,2) m(rbx,3) m(rsp,4) m(rbp,5) m(rsi,6) m(rdi,7) m(r8,8) m(r9,9) \
                m(r10,10) m(r11,11) m(r12,12) m(r13,13) m(r14,14) m(r15,15)
#define LOAD_GPR(r, n) "movq cpu_in+8*" #n "(%rip),%" #r "\n"
#define SAVE_GPR(r, n) "movq %" #r ",cpu_out+8*" #n "(%rip)\n"
__asm__(".text\n.globl run_on_cpu\n.globl run_on_cpu_back\nrun_on_cpu:\n"
        "pushq %rbx\npushq %rbp\npushq %r12\npushq %r13\npushq %r14\npushq %r15\n"
        "movq %rsp,cpu_saved_rsp(%rip)\n"
        "ldmxcsr cpu_in+136(%rip)\n"
        EACH16(LOAD_XMM)
        "pushq cpu_in+128(%rip)\npopfq\n"
        GPRS(LOAD_GPR)
        "jmp *cpu_code(%rip)\n"
        "run_on_cpu_back:\n"
        GPRS(SAVE_GPR)
        "movq cpu_saved_rsp(%rip),%rsp\n"
        "pushfq\npopq cpu_out+128(%rip)\n"
        EACH16(SAVE_XMM)
        "stmxcsr cpu_out+136(%rip)\n"
        "pushq $0x1f80\nldmxcsr (%rsp)\npopq %rax\n"
        "popq %r15\npopq %r14\npopq %r13\npopq %r12\npopq %rbp\npopq %rbx\nret\n");

static uint64_t seed = 1;
static uint64_t rnd(void) /* splitmix64 */
{
    uint64_t z = seed += 0x9e3779b97f4a7c15ull;
    z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ull;
    z = (z ^ (z >> 27)) * 0x94d049bb133111ebull;
    return z ^ (z >> 31);
}
static unsigned int below(unsigned int n) { return (rnd() >> 16) % n; }

/* What the operands look like: random bits, small strings, or floating point numbers with their odd cases. */
enum kind { BITS, STRING, FLOAT, DOUBLE };

static uint32_t random_float(void)
{
    static const uint32_t odd[] = {0, 0x80000000, 0x3f800000, 0xbf800000, 0x3f000000, 0xbf000000, 0x3effffff, 0x3f000001,
        0x7f800000, 0xff800000, 0x7fc00000, 0xffc12345, 0x7f812345, 0xff800001, 1, 0x80000001, 0x007fffff, 0x00800000,
        0x4b000000, 0x4b800000, 0x4affffff, 0x7f7fffff, 0x3fc00000, 0x40200000, 0xc0200000, 0x3f7fffff};
    switch (below(4))
    {
    case 0: return odd[below(sizeof(odd) / sizeof(*odd))];
    case 1: return rnd();
    case 2: { float f = (int)below(4001) / 4.0f - 500; uint32_t v; memcpy(&v, &f, 4); return v; }
    default: return (rnd() & 0x807fffff) | (uint32_t)(120 + below(35)) << 23;
    }
}

static uint64_t random_double(void)
{
    static const uint64_t odd[] = {0, 1ull << 63, 0x3ff0000000000000, 0xbff0000000000000, 0x3fe0000000000000,
        0xbfe0000000000000, 0x3fdfffffffffffff, 0x3fe0000000000001, 0x7ff0000000000000, 0xfff0000000000000,
        0x7ff8000000000000, 0x7ff0000000000001, 0xfff4000000000000, 1, 0x800fffffffffffff, 0x0010000000000000,
        0x4330000000000000, 0x432fffffffffffff, 0x4340000000000000, 0x7fefffffffffffff, 0x3ff8000000000000,
        0x4004000000000000, 0xc004000000000000, 0x3fefffffffffffff};
    switch (below(4))
    {
    case 0: return odd[below(sizeof(odd) / sizeof(*odd))];
    case 1: return rnd();
    case 2: { double f = (int)below(4001) / 4.0 - 500; uint64_t v; memcpy(&v, &f, 8); return v; }
    default: return (rnd() & 0x800fffffffffffff) | (uint64_t)(1016 + below(64)) << 52;
    }
}

static void random_xmm(union emu_xmm *v, enum kind kind, int words)
{
    static const uint8_t letters[] = {'a', 'b', 'c', 0x80, 0xff, 'a', 'b', 'a'};
    int i, mode = below(4);

    switch (kind)
    {
    case FLOAT: for (i = 0; i < 4; i++) v->d[i] = random_float(); return;
    case DOUBLE: for (i = 0; i < 2; i++) v->q[i] = random_double(); return;
    case STRING:
        for (i = 0; i < 16; i++) v->b[i] = letters[below(mode ? 8 : 2)];
        if (words) for (i = 0; i < 8; i++) v->w[i] = letters[below(mode ? 8 : 2)] * (below(8) ? 1 : 0x101);
        if (mode == 2) { if (words) v->w[below(8)] = 0; else v->b[below(16)] = 0; }
        if (mode == 3 && !below(4)) { v->q[0] = rnd(); v->q[1] = rnd(); }
        return;
    default:
        v->q[0] = rnd(); v->q[1] = rnd();
        if (mode == 1) for (i = 0; i < 16; i++) v->b[i] = (int8_t)(below(5) - 2);
        if (mode == 2) for (i = 0; i < 4; i++) v->d[i] = (uint32_t)(below(5) - 2) * (below(2) ? 1 : 0x4000);
        if (mode == 3 && !below(3)) v->q[below(2)] = 0;
        return;
    }
}

enum { XMM_RM = 1, GPR_RM = 2, IMM = 4, WIDE = 8, WORD = 16, NO_REG = 32, ALIGN = 64, GPR_REG = 128 };
struct instruction { const char *name; uint8_t prefix, map, opcode; int flags; enum kind kind; };
#define V (XMM_RM | ALIGN)
static const struct instruction instructions[] =
{
    {"pblendvb", 0x66, 0x38, 0x10, V, BITS}, {"blendvps", 0x66, 0x38, 0x14, V, BITS},
    {"blendvpd", 0x66, 0x38, 0x15, V, BITS}, {"ptest", 0x66, 0x38, 0x17, V, BITS},
    {"pmovsxbw", 0x66, 0x38, 0x20, XMM_RM, BITS}, {"pmovsxbd", 0x66, 0x38, 0x21, XMM_RM, BITS},
    {"pmovsxbq", 0x66, 0x38, 0x22, XMM_RM, BITS}, {"pmovsxwd", 0x66, 0x38, 0x23, XMM_RM, BITS},
    {"pmovsxwq", 0x66, 0x38, 0x24, XMM_RM, BITS}, {"pmovsxdq", 0x66, 0x38, 0x25, XMM_RM, BITS},
    {"pmuldq", 0x66, 0x38, 0x28, V, BITS}, {"pcmpeqq", 0x66, 0x38, 0x29, V, BITS},
    {"movntdqa", 0x66, 0x38, 0x2a, V | NO_REG, BITS}, {"packusdw", 0x66, 0x38, 0x2b, V, BITS},
    {"pmovzxbw", 0x66, 0x38, 0x30, XMM_RM, BITS}, {"pmovzxbd", 0x66, 0x38, 0x31, XMM_RM, BITS},
    {"pmovzxbq", 0x66, 0x38, 0x32, XMM_RM, BITS}, {"pmovzxwd", 0x66, 0x38, 0x33, XMM_RM, BITS},
    {"pmovzxwq", 0x66, 0x38, 0x34, XMM_RM, BITS}, {"pmovzxdq", 0x66, 0x38, 0x35, XMM_RM, BITS},
    {"pcmpgtq", 0x66, 0x38, 0x37, V, BITS}, {"pminsb", 0x66, 0x38, 0x38, V, BITS},
    {"pminsd", 0x66, 0x38, 0x39, V, BITS}, {"pminuw", 0x66, 0x38, 0x3a, V, BITS},
    {"pminud", 0x66, 0x38, 0x3b, V, BITS}, {"pmaxsb", 0x66, 0x38, 0x3c, V, BITS},
    {"pmaxsd", 0x66, 0x38, 0x3d, V, BITS}, {"pmaxuw", 0x66, 0x38, 0x3e, V, BITS},
    {"pmaxud", 0x66, 0x38, 0x3f, V, BITS}, {"pmulld", 0x66, 0x38, 0x40, V, BITS},
    {"phminposuw", 0x66, 0x38, 0x41, V, BITS},
    {"roundps", 0x66, 0x3a, 0x08, V | IMM, FLOAT}, {"roundpd", 0x66, 0x3a, 0x09, V | IMM, DOUBLE},
    {"roundss", 0x66, 0x3a, 0x0a, XMM_RM | IMM, FLOAT}, {"roundsd", 0x66, 0x3a, 0x0b, XMM_RM | IMM, DOUBLE},
    {"blendps", 0x66, 0x3a, 0x0c, V | IMM, BITS}, {"blendpd", 0x66, 0x3a, 0x0d, V | IMM, BITS},
    {"pblendw", 0x66, 0x3a, 0x0e, V | IMM, BITS}, {"pextrb", 0x66, 0x3a, 0x14, GPR_RM | IMM | WIDE, BITS},
    {"pextrw", 0x66, 0x3a, 0x15, GPR_RM | IMM | WIDE, BITS}, {"pextrd/q", 0x66, 0x3a, 0x16, GPR_RM | IMM | WIDE, BITS},
    {"extractps", 0x66, 0x3a, 0x17, GPR_RM | IMM | WIDE, BITS}, {"pinsrb", 0x66, 0x3a, 0x20, GPR_RM | IMM | WIDE, BITS},
    {"insertps", 0x66, 0x3a, 0x21, XMM_RM | IMM, BITS}, {"pinsrd/q", 0x66, 0x3a, 0x22, GPR_RM | IMM | WIDE, BITS},
    {"dpps", 0x66, 0x3a, 0x40, V | IMM, FLOAT}, {"dppd", 0x66, 0x3a, 0x41, V | IMM, DOUBLE},
    {"mpsadbw", 0x66, 0x3a, 0x42, V | IMM, BITS},
    {"pcmpestrm", 0x66, 0x3a, 0x60, XMM_RM | IMM | WIDE, STRING}, {"pcmpestri", 0x66, 0x3a, 0x61, XMM_RM | IMM | WIDE, STRING},
    {"pcmpistrm", 0x66, 0x3a, 0x62, XMM_RM | IMM, STRING}, {"pcmpistri", 0x66, 0x3a, 0x63, XMM_RM | IMM, STRING},
    {"crc32 r/m8", 0xf2, 0x38, 0xf0, GPR_RM | GPR_REG | WIDE, BITS},
    {"crc32", 0xf2, 0x38, 0xf1, GPR_RM | GPR_REG | WIDE | WORD, BITS},
    {"popcnt", 0xf3, 0, 0xb8, GPR_RM | GPR_REG | WIDE | WORD, BITS},
};

#define DATA_SIZE 256
static uint8_t *code, *data, data_before[DATA_SIZE], data_cpu[DATA_SIZE];

static int read_program(void *to, uint64_t from, unsigned int size, uint64_t *fault)
{
    if (from < 0x1000) { *fault = from; return 0; }
    memcpy(to, (void *)(uintptr_t)from, size);
    return 1;
}

static int write_program(uint64_t to, const void *from, unsigned int size, uint64_t *fault)
{
    if (to < 0x1000) { *fault = to; return 0; }
    memcpy((void *)(uintptr_t)to, from, size);
    return 1;
}

/* A random memory operand: sets the registers it uses so that it points to addr. Returns modrm's length. */
static int make_address(uint8_t *out, uint8_t *rex, int reg, uint64_t addr, int imm_size, uint64_t end_so_far, int *addr32)
{
    int n = 0, mod = below(3), base = below(16), index = below(16), scale = below(4), disp;
    int form = below(4); /* 0: base, 1: base and index, 2: rip-relative, 3: index and disp32 without a base */
    uint8_t modrm = (reg & 7) << 3;

    *rex |= (reg >> 3) << 2;
    *addr32 = 0;
    if (form == 2)
    {
        disp = addr - (end_so_far + 5 + imm_size);
        out[n++] = modrm | 5;
        memcpy(out + n, &disp, 4);
        return n + 4;
    }
    disp = mod == 1 ? (int8_t)rnd() : mod == 2 ? (int)(below(100000) - 50000) : 0;
    if (index == 4) index = 5;                          /* rsp cannot be an index */
    if (form == 3)
    {
        cpu_in.gpr[index] = below(64);
        disp = addr - (cpu_in.gpr[index] << scale);     /* the data is below 2 GB */
        *rex |= (index >> 3) << 1;
        out[n++] = modrm | 4;
        out[n++] = scale << 6 | (index & 7) << 3 | 5;
        memcpy(out + n, &disp, 4);
        *addr32 = below(4) == 0;
        return n + 4;
    }
    if ((base & 7) == 5 && !mod) { mod = 1; disp = (int8_t)rnd(); }
    *rex |= base >> 3;
    if (form == 1 && index != base)
    {
        cpu_in.gpr[index] = below(2) ? rnd() : (uint64_t)-(int64_t)below(1000);
        *rex |= (index >> 3) << 1;
        out[n++] = mod << 6 | modrm | 4;
        out[n++] = scale << 6 | (index & 7) << 3 | (base & 7);
        cpu_in.gpr[base] = addr - disp - (cpu_in.gpr[index] << scale);
    }
    else
    {
        cpu_in.gpr[base] = addr - disp;
        if ((base & 7) == 4) { out[n++] = mod << 6 | modrm | 4; out[n++] = 0x24; }
        else out[n++] = mod << 6 | modrm | (base & 7);
        if (!below(4)) { *addr32 = 1; cpu_in.gpr[base] |= rnd() << 32; }
    }
    if (mod == 1) out[n++] = disp;
    else if (mod == 2) { memcpy(out + n, &disp, 4); n += 4; }
    return n;
}

static void dump(const char *name, const struct cpu_state *s)
{
    printf(" %s: rax %016lx rcx %016lx rdx %016lx flags %03lx mxcsr %04x\n", name, (long)s->gpr[0], (long)s->gpr[1],
           (long)s->gpr[2], (long)s->eflags & 0x8d5, s->mxcsr);
}

static int run_case(const struct instruction *in)
{
    static const uint32_t arith = 0x8d5;
    struct cpu_state emu;
    struct emu_state state = {0};
    uint8_t modrm[8], *p = code, rex = 0, prefix67;
    int i, modrm_len = 1, mem, reg = below(16), size, imm = -1, addr32 = 0, ok = 1;
    uint64_t addr, back;
    enum emu_result result;

    /* the state */
    for (i = 0; i < 16; i++) cpu_in.gpr[i] = below(4) ? rnd() : below(8);
    for (i = 0; i < 16; i++) random_xmm(&cpu_in.xmm[i], in->kind, 0);
    if (in->flags & IMM) imm = (uint8_t)rnd();
    if (in->kind == STRING)
    {
        for (i = 0; i < 16; i++) random_xmm(&cpu_in.xmm[i], STRING, imm & 1);
        cpu_in.gpr[0] = below(8) ? (uint64_t)(int64_t)((int)below(41) - 20) : rnd();
        cpu_in.gpr[2] = below(8) ? (uint64_t)(int64_t)((int)below(41) - 20) : rnd();
        if (!below(50)) cpu_in.gpr[0] = below(2) ? 0x80000000 : 1ull << 63;
    }
    cpu_in.eflags = 0x202 | (rnd() & arith);
    cpu_in.mxcsr = 0x1f80 | (rnd() & 0xe07f); /* any rounding, FTZ, DAZ and flags; every exception masked */
    for (i = 0; i < DATA_SIZE; i += 16) random_xmm((union emu_xmm *)(data + i), in->kind, in->kind == STRING && (imm & 1));

    /* the instruction */
    size = below(3);
    if (size == 1 && (in->flags & WIDE)) rex |= 0x48;
    mem = (in->flags & NO_REG) || below(2);
    addr = (uint64_t)(uintptr_t)data + 64 + (in->flags & ALIGN ? 16 * below(4) : below(64));
    prefix67 = 0;
    if (mem)
    {
        /* made twice: a rip-relative address needs the length of what comes before */
        uint8_t first_rex = rex;
        uint64_t keep = seed;
        int before = (size == 2 && (in->flags & WORD)) + 1 + 1 + 1 + !!in->map + 1; /* with a REX prefix always */

        make_address(modrm, &rex, reg, addr, imm >= 0, (uint64_t)(uintptr_t)code + before, &addr32);
        rex = first_rex;
        seed = keep;
        prefix67 = addr32;
        modrm_len = make_address(modrm, &rex, reg, addr, imm >= 0,
                                 (uint64_t)(uintptr_t)code + before + prefix67, &addr32);
        rex |= 0x40;
    }
    else
    {
        int rm = below(16);
        modrm[0] = 0xc0 | (reg & 7) << 3 | (rm & 7);
        rex |= (reg >> 3) << 2 | rm >> 3;
        if (rex) rex |= 0x40;
    }
    if (size == 2 && (in->flags & WORD)) *p++ = 0x66;
    if (prefix67) *p++ = 0x67;
    *p++ = in->prefix;
    if (rex) *p++ = rex;
    *p++ = 0x0f;
    if (in->map) *p++ = in->map;
    *p++ = in->opcode;
    memcpy(p, modrm, modrm_len); p += modrm_len;
    if (imm >= 0) *p++ = imm;
    size = p - code;
    memcpy(p, "\xff\x25\0\0\0\0", 6); /* jmp *0(%rip) */
    back = (uint64_t)(uintptr_t)run_on_cpu_back;
    memcpy(p + 6, &back, 8);

    /* the CPU, then the emulator from the same state */
    memcpy(data_before, data, DATA_SIZE);
    cpu_code = code;
    run_on_cpu();
    memcpy(data_cpu, data, DATA_SIZE);
    memcpy(data, data_before, DATA_SIZE);

    emu = cpu_in;
    memcpy(state.gpr, cpu_in.gpr, sizeof(state.gpr));
    state.rip = (uint64_t)(uintptr_t)code;
    state.eflags = cpu_in.eflags;
    state.mxcsr = cpu_in.mxcsr;
    state.xmm = emu.xmm;
    state.read = read_program;
    state.write = write_program;
    result = emulate_v2(&state);
    memcpy(emu.gpr, state.gpr, sizeof(emu.gpr));
    emu.eflags = state.eflags;
    emu.mxcsr = state.mxcsr;

    if (result != EMU_DONE || state.rip != (uint64_t)(uintptr_t)code + size) ok = 0;
    if (memcmp(emu.gpr, cpu_out.gpr, sizeof(emu.gpr)) || memcmp(emu.xmm, cpu_out.xmm, sizeof(emu.xmm))) ok = 0;
    if ((emu.eflags ^ cpu_out.eflags) & arith) ok = 0;
    if (emu.mxcsr != cpu_out.mxcsr) ok = 0;
    if (memcmp(data, data_cpu, DATA_SIZE)) ok = 0;
    if (ok) return 1;

    printf("DIFFERENT %s:", in->name);
    for (i = 0; i < size; i++) printf(" %02x", code[i]);
    printf("  result %d, rip %+ld of %d\n", result, (long)(state.rip - (uint64_t)(uintptr_t)code), size);
    dump("before", &cpu_in); dump("cpu   ", &cpu_out); dump("emu   ", &emu);
    for (i = 0; i < 16; i++)
    {
        if (emu.gpr[i] != cpu_out.gpr[i])
            printf(" r%d: cpu %016lx, emu %016lx\n", i, (long)cpu_out.gpr[i], (long)emu.gpr[i]);
        if (memcmp(&emu.xmm[i], &cpu_out.xmm[i], 16))
            printf(" xmm%d: before %016lx%016lx, cpu %016lx%016lx, emu %016lx%016lx\n", i,
                   (long)cpu_in.xmm[i].q[1], (long)cpu_in.xmm[i].q[0], (long)cpu_out.xmm[i].q[1], (long)cpu_out.xmm[i].q[0],
                   (long)emu.xmm[i].q[1], (long)emu.xmm[i].q[0]);
    }
    return 0;
}

static int failures;
static void check(int ok, const char *what)
{
    if (!ok) { printf("FAILED: %s\n", what); failures++; }
}

/* What the CPU cannot show in this program: refused instructions, bad addresses, 32-bit code. */
static void special_cases(void)
{
    static const struct { const char *what; uint8_t bytes[12]; } unknown[] = {
        {"ud2", {0x0f, 0x0b}}, {"movbe", {0x0f, 0x38, 0xf0, 0x00}}, {"pshufb (SSSE3)", {0x66, 0x0f, 0x38, 0x00, 0xc0}},
        {"palignr (SSSE3)", {0x66, 0x0f, 0x3a, 0x0f, 0xc0, 0}}, {"aesenc", {0x66, 0x0f, 0x38, 0xdc, 0xc0}},
        {"pclmulqdq", {0x66, 0x0f, 0x3a, 0x44, 0xc0, 0}}, {"0f b8 without f3", {0x0f, 0xb8, 0xc0}},
        {"movntdqa with a register", {0x66, 0x0f, 0x38, 0x2a, 0xc0}}, {"vptest (AVX)", {0xc4, 0xe2, 0x79, 0x17, 0xc0}},
        {"pmulld without 66", {0x0f, 0x38, 0x40, 0xc0}}};
    union emu_xmm xmm[16], xmm_before[16];
    struct emu_state state = {0}, before;
    uint8_t text[] = {0xf3, 0x0f, 0xb8, 0x05, 0, 0, 0, 0};
    uint32_t addr;

    memset(xmm, 0x5a, sizeof(xmm)); memcpy(xmm_before, xmm, sizeof(xmm));
    state.xmm = xmm; state.read = read_program; state.write = write_program; state.mxcsr = 0x1f80;
    state.rip = (uint64_t)(uintptr_t)code;
    state.gpr[0] = 16;
    before = state;
    for (size_t i = 0; i < sizeof(unknown) / sizeof(*unknown); i++)
    {
        memcpy(code, unknown[i].bytes, sizeof(unknown[i].bytes));
        check(emulate_v2(&state) == EMU_UNKNOWN && !memcmp(&state, &before, sizeof(state)), unknown[i].what);
    }
    memcpy(code, "\xf3\x0f\xb8\x48\x08", 5); /* popcnt 8(%rax),%ecx */
    check(emulate_v2(&state) == EMU_FAULT && state.fault == 24 && !state.fault_write && state.rip == before.rip, "bad read");
    memcpy(code, "\x66\x0f\x3a\x14\x00\x00", 6); /* pextrb $0,%xmm0,(%rax) */
    check(emulate_v2(&state) == EMU_FAULT && state.fault == 16 && state.fault_write && state.rip == before.rip, "bad write");
    memcpy(code, "\x66\x0f\x38\x40\x00", 5); /* pmulld (%rax),%xmm0 */
    state.gpr[0] = (uint64_t)(uintptr_t)data + 1;
    check(emulate_v2(&state) == EMU_ALIGNMENT && state.rip == before.rip, "unaligned operand");
    check(!memcmp(xmm, xmm_before, sizeof(xmm)), "nothing changed by them");
    memcpy(code, "\x65\xf3\x0f\xb8\x48\x10", 6); /* popcnt %gs:16(%rax),%ecx */
    memset(data, 0xff, 32);
    state.gs_base = (uint64_t)(uintptr_t)data;
    state.gpr[0] = 0;
    check(emulate_v2(&state) == EMU_DONE && state.gpr[1] == 32, "gs segment");

    /* 32-bit code: 48 is "dec eax" there, mod 0 rm 5 an absolute address, and addresses wrap at 4 GB */
    state.code32 = 1;
    state.rip = (uint64_t)(uintptr_t)code;
    memcpy(code, "\xf3\x48\x0f\xb8\xc0", 5);
    check(emulate_v2(&state) == EMU_UNKNOWN, "32-bit code has no REX prefix");
    addr = (uint32_t)(uintptr_t)data;
    memcpy(text + 4, &addr, 4);
    memcpy(code, text, 8);
    state.gpr[0] = ~(uint64_t)0;
    check(emulate_v2(&state) == EMU_DONE && state.gpr[0] == 32 && state.rip == (uint64_t)(uintptr_t)code + 8,
          "absolute address in 32-bit code");
    state.rip = (uint64_t)(uintptr_t)code;
    memcpy(code, "\xf3\x0f\xb8\x4b\x10", 5); /* popcnt 16(%ebx),%ecx */
    state.gpr[3] = (uint32_t)(addr - 16);
    state.gpr[1] = 0;
    check(emulate_v2(&state) == EMU_DONE && state.gpr[1] == 32, "base and displacement in 32-bit code");
}

int main(int argc, char **argv)
{
    int cases = argc > 1 ? atoi(argv[1]) : 100000;

    if (argc > 2) seed = strtoull(argv[2], NULL, 0);
    if (!__builtin_cpu_supports("sse4.2") || !__builtin_cpu_supports("popcnt"))
    {
        printf("SKIP: this CPU lacks the instructions\n");
        return 2;
    }
    /* below 2 GB, for absolute addresses and those of 32-bit code */
    code = mmap(NULL, 8192, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_PRIVATE | MAP_ANONYMOUS | MAP_32BIT, -1, 0);
    if (code == MAP_FAILED) { perror("mmap"); return 2; }
    data = code + 4096;
    for (size_t i = 0; i < sizeof(instructions) / sizeof(*instructions); i++)
    {
        int bad = 0;
        for (int j = 0; j < cases && bad < 2; j++) if (!run_case(&instructions[i])) bad++;
        failures += bad;
    }
    special_cases();
    printf("%zu instructions, %d cases each: %s\n", sizeof(instructions) / sizeof(*instructions), cases,
           failures ? "FAIL" : "PASS");
    return failures != 0;
}
