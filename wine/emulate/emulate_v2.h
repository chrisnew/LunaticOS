/* Emulation of the x86-64-v2 instructions that older CPUs lack: SSE4.1, SSE4.2 and POPCNT. */
#ifndef EMULATE_V2_H
#define EMULATE_V2_H

#include <stdint.h>

union emu_xmm
{
    uint8_t  b[16];
    uint16_t w[8];
    uint32_t d[4];
    uint64_t q[2];
};

struct emu_state
{
    uint64_t gpr[16];        /* rax, rcx, rdx, rbx, rsp, rbp, rsi, rdi, r8 to r15 */
    uint64_t rip;
    uint32_t eflags;
    uint32_t mxcsr;
    union emu_xmm *xmm;      /* 16 of them, 8 in 32-bit code; changed in place */
    uint64_t fs_base, gs_base;
    int      code32;         /* 32-bit code */
    uint64_t fault;          /* the address of an EMU_FAULT */
    int      fault_write;
    /* Copy to and from the program's memory; 0 if it cannot be accessed, with *fault set to where. */
    int    (*read)( void *to, uint64_t from, unsigned int size, uint64_t *fault );
    int    (*write)( uint64_t to, const void *from, unsigned int size, uint64_t *fault );
};

enum emu_result
{
    EMU_UNKNOWN,             /* not one of these instructions: nothing changed */
    EMU_DONE,                /* done, rip is behind it */
    EMU_FAULT,               /* its memory operand cannot be accessed: nothing changed */
    EMU_ALIGNMENT            /* its memory operand is not aligned: nothing changed (#GP on a CPU) */
};

enum emu_result emulate_v2( struct emu_state *state );

#endif
