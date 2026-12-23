/* Emulation of the x86-64-v2 instructions that older CPUs lack: SSE4.1, SSE4.2 and POPCNT.
 *
 * Needs nothing but SSE2. Checked against a real CPU by tests/emulate-v2.c. Unmasked floating point
 * exceptions are not raised, only noted in MXCSR; no Windows program that we know unmasks them. */

#include <string.h>
#include <emmintrin.h>
#include "emulate_v2.h"

#define CF 0x001
#define PF 0x004
#define AF 0x010
#define ZF 0x040
#define SF 0x080
#define OF 0x800
#define ARITH_FLAGS (CF | PF | AF | ZF | SF | OF)

#define MXCSR_IE  0x0001
#define MXCSR_PE  0x0020
#define MXCSR_DAZ 0x0040
#define MXCSR_MASKS 0x1f80

struct operand
{
    int      is_reg;
    int      reg;            /* modrm.reg with REX.R */
    int      rm;             /* modrm.rm with REX.B, if is_reg */
    int      rex;            /* the REX prefix or 0 */
    int      size16;         /* 66 prefix */
    uint64_t addr;
    uint8_t  imm;
};

struct decoder
{
    struct emu_state *state;
    uint64_t pos;
    int      failed;
};

static uint8_t fetch( struct decoder *dec )
{
    uint8_t byte = 0;
    uint64_t fault;

    if (!dec->failed && !dec->state->read( &byte, dec->pos++, 1, &fault )) dec->failed = 1;
    return byte;
}

static int32_t fetch32( struct decoder *dec )
{
    uint32_t value = 0;
    int i;

    for (i = 0; i < 4; i++) value |= (uint32_t)fetch( dec ) << (8 * i);
    return value;
}

/* The operands; rip-relative addresses count from the end of the instruction, with its immediate. */
static void decode_modrm( struct decoder *dec, struct operand *op, int has_imm, int addr_size, uint64_t segment )
{
    const uint64_t *gpr = dec->state->gpr;
    uint8_t modrm = fetch( dec ), mod = modrm >> 6, rm = modrm & 7;
    uint64_t addr = 0;
    int rip_relative = 0;

    op->reg = ((modrm >> 3) & 7) | ((op->rex & 4) << 1);
    op->is_reg = mod == 3;
    if (op->is_reg) op->rm = rm | ((op->rex & 1) << 3);
    else
    {
        if (rm == 4)
        {
            uint8_t sib = fetch( dec ), base = sib & 7;
            int index = ((sib >> 3) & 7) | ((op->rex & 2) << 2);

            if (index != 4) addr = gpr[index] << (sib >> 6);
            if (base == 5 && !mod) addr += (int64_t)fetch32( dec );
            else addr += gpr[base | ((op->rex & 1) << 3)];
        }
        else if (rm == 5 && !mod)
        {
            addr = (int64_t)fetch32( dec );
            rip_relative = !dec->state->code32;
        }
        else addr = gpr[rm | ((op->rex & 1) << 3)];
        if (mod == 1) addr += (int64_t)(int8_t)fetch( dec );
        else if (mod == 2) addr += (int64_t)fetch32( dec );
    }
    if (has_imm) op->imm = fetch( dec );
    if (rip_relative) addr += dec->pos;
    if (addr_size == 4) addr = (uint32_t)addr;
    addr += segment;
    if (dec->state->code32) addr = (uint32_t)addr;
    op->addr = addr;
}

static int read_mem( struct emu_state *state, const struct operand *op, void *to, unsigned int size )
{
    if (state->read( to, op->addr, size, &state->fault )) return 1;
    state->fault_write = 0;
    return 0;
}

static int write_mem( struct emu_state *state, const struct operand *op, const void *from, unsigned int size )
{
    if (state->write( op->addr, from, size, &state->fault )) return 1;
    state->fault_write = 1;
    return 0;
}

/* A 32-bit write clears the upper half; 32-bit code has no upper half to care about. */
static void set_gpr( struct emu_state *state, int reg, uint64_t value, int size )
{
    if (size == 2) state->gpr[reg] = (state->gpr[reg] & ~(uint64_t)0xffff) | (uint16_t)value;
    else state->gpr[reg] = size == 8 ? value : (uint32_t)value;
}

static void set_flags( struct emu_state *state, uint32_t flags )
{
    state->eflags = (state->eflags & ~ARITH_FLAGS) | flags;
}

static uint64_t popcount( uint64_t v )
{
    v -= (v >> 1) & 0x5555555555555555ull;
    v = (v & 0x3333333333333333ull) + ((v >> 2) & 0x3333333333333333ull);
    v = (v + (v >> 4)) & 0x0f0f0f0f0f0f0f0full;
    return (v * 0x0101010101010101ull) >> 56;
}

/* ---- instructions on general registers ---- */

static int operand_size( const struct operand *op )
{
    return op->rex & 8 ? 8 : op->size16 ? 2 : 4;
}

static enum emu_result do_popcnt( struct emu_state *state, const struct operand *op )
{
    int size = operand_size( op );
    uint64_t value = 0;

    if (op->is_reg) memcpy( &value, &state->gpr[op->rm], size );
    else if (!read_mem( state, op, &value, size )) return EMU_FAULT;
    set_gpr( state, op->reg, popcount( value ), size );
    set_flags( state, value ? 0 : ZF );
    return EMU_DONE;
}

static enum emu_result do_crc32( struct emu_state *state, const struct operand *op, int byte )
{
    int i, size = byte ? 1 : operand_size( op );
    uint64_t value = 0;
    uint32_t crc = state->gpr[op->reg];

    if (!op->is_reg)
    {
        if (!read_mem( state, op, &value, size )) return EMU_FAULT;
    }
    else if (byte && !op->rex && op->rm >= 4) value = (uint8_t)(state->gpr[op->rm - 4] >> 8); /* ah, ch, dh, bh */
    else memcpy( &value, &state->gpr[op->rm], size );

    if (size < 8) value ^= crc;
    else value ^= (uint64_t)crc;
    /* Bit by bit over the value; a value shorter than the CRC leaves the CRC's upper bits to shift down. */
    if (size == 8)
    {
        for (i = 0; i < 64; i++) value = (value >> 1) ^ (value & 1 ? 0x82f63b78u : 0);
        crc = value;
    }
    else
    {
        crc = value;
        for (i = 0; i < size * 8; i++) crc = (crc >> 1) ^ (crc & 1 ? 0x82f63b78u : 0);
    }
    set_gpr( state, op->reg, crc, op->rex & 8 ? 8 : 4 );
    return EMU_DONE;
}

/* ---- floating point ---- */

enum { ROUND_NEAREST, ROUND_DOWN, ROUND_UP, ROUND_ZERO };

/* ROUNDSD's work on the bits of a number with mant_bits of mantissa and the exponent's bias. */
static uint64_t round_bits( uint64_t v, int mant_bits, int bias, uint8_t imm, uint32_t *mxcsr )
{
    const int exp_max = 2 * bias + 1;
    const uint64_t sign_bit = (uint64_t)(exp_max + 1) << mant_bits, mant_mask = ((uint64_t)1 << mant_bits) - 1;
    uint64_t sign = v & sign_bit, magnitude = v & (sign_bit - 1), fraction, unit, result;
    int exp = magnitude >> mant_bits, mode = imm & 4 ? (*mxcsr >> 13) & 3 : imm & 3, away;

    if (exp == exp_max)
    {
        const uint64_t quiet = (uint64_t)1 << (mant_bits - 1);

        if (!(magnitude & mant_mask) || (v & quiet)) return v;
        *mxcsr |= MXCSR_IE;
        return v | quiet;
    }
    if (!exp && (*mxcsr & MXCSR_DAZ)) return sign;
    if (!magnitude || exp >= bias + mant_bits) return v;

    if (exp < bias) /* less than 1: the result is 0 or 1 */
    {
        const uint64_t half = (uint64_t)(bias - 1) << mant_bits;

        away = mode == ROUND_NEAREST ? magnitude > half : mode == ROUND_DOWN ? !!sign : mode == ROUND_UP ? !sign : 0;
        result = away ? (uint64_t)bias << mant_bits : 0;
        fraction = 1;
    }
    else
    {
        unit = (uint64_t)1 << (mant_bits - (exp - bias));
        fraction = magnitude & (unit - 1);
        result = magnitude - fraction;
        if (mode == ROUND_NEAREST)
        {
            /* the lowest bit left tells odd from even; for 1.x that is the exponent's implied bit */
            int odd = exp == bias ? 1 : !!(result & unit);
            away = fraction > unit / 2 || (fraction == unit / 2 && odd);
        }
        else away = fraction && (mode == ROUND_DOWN ? !!sign : mode == ROUND_UP ? !sign : 0);
        if (away) result += unit; /* a carry goes into the exponent, as it should */
    }
    if (fraction && !(imm & 8)) *mxcsr |= MXCSR_PE;
    return sign | result;
}

static uint32_t round_float( uint32_t v, uint8_t imm, uint32_t *mxcsr )
{
    return round_bits( v, 23, 127, imm, mxcsr );
}

static uint64_t round_double( uint64_t v, uint8_t imm, uint32_t *mxcsr )
{
    return round_bits( v, 52, 1023, imm, mxcsr );
}

/* As inline assembly: the compiler would swap the operands, which decides between two NaNs, and move the
 * arithmetic past the changes of MXCSR. */
#define SSE_OP(op, a, b) __asm__ __volatile__( op " %1,%0" : "+x" (a) : "x" (b) )

/* The dot products use the CPU's own SSE arithmetic, with the program's rounding and every exception masked. */
static void dot_product( struct emu_state *state, union emu_xmm *dst, const union emu_xmm *src, uint8_t imm, int is_double )
{
    const uint32_t saved = _mm_getcsr();
    union emu_xmm mask, value;
    int i;

    _mm_setcsr( state->mxcsr | MXCSR_MASKS );
    if (is_double)
    {
        __m128d product, factor;

        for (i = 0; i < 2; i++) mask.q[i] = imm & (0x10 << i) ? ~(uint64_t)0 : 0;
        /* an element that is not selected must not raise anything, so it is cleared before */
        factor  = _mm_and_pd( _mm_loadu_pd( (const double *)src->b ), _mm_loadu_pd( (const double *)mask.b ));
        product = _mm_and_pd( _mm_loadu_pd( (const double *)dst->b ), _mm_loadu_pd( (const double *)mask.b ));
        SSE_OP( "mulpd", product, factor );
        factor = _mm_unpackhi_pd( product, product );
        SSE_OP( "addsd", product, factor );
        _mm_storeu_pd( (double *)value.b, product );
        for (i = 0; i < 2; i++) dst->q[i] = imm & (1 << i) ? value.q[0] : 0;
    }
    else
    {
        __m128 product, factor;

        for (i = 0; i < 4; i++) mask.d[i] = imm & (0x10 << i) ? ~0u : 0;
        factor  = _mm_and_ps( _mm_loadu_ps( (const float *)src->b ), _mm_loadu_ps( (const float *)mask.b ));
        product = _mm_and_ps( _mm_loadu_ps( (const float *)dst->b ), _mm_loadu_ps( (const float *)mask.b ));
        SSE_OP( "mulps", product, factor );
        factor  = _mm_shuffle_ps( product, product, _MM_SHUFFLE( 3, 3, 1, 1 ));
        product = _mm_shuffle_ps( product, product, _MM_SHUFFLE( 2, 2, 0, 0 ));
        SSE_OP( "addps", product, factor );                         /* 0+1, 0+1, 2+3, 2+3 */
        factor  = _mm_movehl_ps( product, product );
        SSE_OP( "addss", product, factor );
        _mm_storeu_ps( (float *)value.b, product );
        for (i = 0; i < 4; i++) dst->d[i] = imm & (1 << i) ? value.d[0] : 0;
    }
    state->mxcsr |= _mm_getcsr() & 0x3f;
    _mm_setcsr( saved );
}

/* ---- PCMPESTRI and its family ---- */

static int string_length( uint64_t reg, int is64, int count )
{
    int64_t len = is64 ? (int64_t)reg : (int32_t)reg;

    if (len < 0) len = -(uint64_t)len;
    return len < 0 || len > count ? count : len; /* the smallest number stays negative */
}

static int element( const union emu_xmm *v, int i, uint8_t imm )
{
    switch (imm & 3)
    {
    case 0:  return v->b[i];
    case 1:  return v->w[i];
    case 2:  return (int8_t)v->b[i];
    default: return (int16_t)v->w[i];
    }
}

/* Returns the mask IntRes2 and sets the flags. "a" is the first operand (the set, ranges or needle). */
static unsigned int compare_strings( struct emu_state *state, const union emu_xmm *a, const union emu_xmm *b,
                                     int len_a, int len_b, uint8_t imm )
{
    const int count = imm & 1 ? 8 : 16;
    const unsigned int all = (1u << count) - 1;
    unsigned int res = 0;
    uint32_t flags = 0;
    int i, j;

    switch ((imm >> 2) & 3)
    {
    case 0: /* equal any */
        for (j = 0; j < len_b; j++)
            for (i = 0; i < len_a; i++)
                if (element( a, i, imm ) == element( b, j, imm )) res |= 1u << j;
        break;
    case 1: /* ranges */
        for (j = 0; j < len_b; j++)
            for (i = 0; i + 1 < len_a; i += 2)
                if (element( a, i, imm ) <= element( b, j, imm ) && element( b, j, imm ) <= element( a, i + 1, imm ))
                    res |= 1u << j;
        break;
    case 2: /* equal each: two ended strings are equal behind their ends */
        for (j = 0; j < count; j++)
            if (j < len_a && j < len_b ? element( a, j, imm ) == element( b, j, imm ) : j >= len_a && j >= len_b)
                res |= 1u << j;
        break;
    case 3: /* equal ordered: a found in b at j; what is over b's edge counts as found */
        for (j = 0; j < count; j++)
        {
            for (i = 0; i < len_a && i + j < count; i++)
                if (i + j >= len_b || element( a, i, imm ) != element( b, i + j, imm )) break;
            if (i >= len_a || i + j >= count) res |= 1u << j;
        }
        break;
    }
    if (imm & 0x10)
    {
        if (imm & 0x20) res ^= (1u << len_b) - 1; /* only what is in the string */
        else res ^= all;
    }
    res &= all;

    if (res) flags |= CF;
    if (len_b < count) flags |= ZF;
    if (len_a < count) flags |= SF;
    if (res & 1) flags |= OF;
    set_flags( state, flags );
    return res;
}

static void compare_string_instruction( struct emu_state *state, const struct operand *op, uint8_t opcode,
                                        const union emu_xmm *src )
{
    const union emu_xmm *dst = &state->xmm[op->reg];
    const int count = op->imm & 1 ? 8 : 16;
    unsigned int res;
    int i, len_a, len_b;

    if (opcode & 2) /* PCMPISTRx: the strings end with a zero */
    {
        for (len_a = 0; len_a < count; len_a++) if (!element( dst, len_a, op->imm )) break;
        for (len_b = 0; len_b < count; len_b++) if (!element( src, len_b, op->imm )) break;
    }
    else
    {
        len_a = string_length( state->gpr[0], op->rex & 8, count );
        len_b = string_length( state->gpr[2], op->rex & 8, count );
    }
    res = compare_strings( state, dst, src, len_a, len_b, op->imm );

    if (opcode & 1) /* PCMPxSTRI: an index in ecx */
    {
        int index = count;

        for (i = 0; i < count; i++)
        {
            if (!(res & (1u << i))) continue;
            index = i;
            if (!(op->imm & 0x40)) break;
        }
        state->gpr[1] = index;
    }
    else /* PCMPxSTRM: a mask in xmm0 */
    {
        union emu_xmm mask = {{ 0 }};

        if (!(op->imm & 0x40)) mask.d[0] = res;
        else if (op->imm & 1) for (i = 0; i < 8; i++) mask.w[i] = res & (1u << i) ? 0xffff : 0;
        else for (i = 0; i < 16; i++) mask.b[i] = res & (1u << i) ? 0xff : 0;
        state->xmm[0] = mask;
    }
}

/* ---- 66 0F 38 xx and 66 0F 3A xx ---- */

#define EACH(n) for (i = 0; i < (n); i++)
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define MAX(a, b) ((a) > (b) ? (a) : (b))

/* The size of a 0F 38 instruction's memory operand; 0 if it is not one of ours. */
static unsigned int size_0f38( uint8_t opcode )
{
    switch (opcode)
    {
    case 0x20: case 0x23: case 0x25: case 0x30: case 0x33: case 0x35: return 8;
    case 0x21: case 0x24: case 0x31: case 0x34: return 4;
    case 0x22: case 0x32: return 2;
    case 0x10: case 0x14: case 0x15: case 0x17: case 0x28: case 0x29: case 0x2a: case 0x2b: case 0x37:
    case 0x38: case 0x39: case 0x3a: case 0x3b: case 0x3c: case 0x3d: case 0x3e: case 0x3f: case 0x40: case 0x41:
        return 16;
    }
    return 0;
}

static void execute_0f38( struct emu_state *state, uint8_t opcode, int reg, const union emu_xmm *src )
{
    const union emu_xmm s = *src, d = state->xmm[reg], mask = state->xmm[0];
    union emu_xmm r = d;
    int i;

    switch (opcode)
    {
    case 0x10: EACH(16) if (mask.b[i] & 0x80) r.b[i] = s.b[i]; break;
    case 0x14: EACH(4) if (mask.d[i] >> 31) r.d[i] = s.d[i]; break;
    case 0x15: EACH(2) if (mask.q[i] >> 63) r.q[i] = s.q[i]; break;
    case 0x17:
        set_flags( state, (!((s.q[0] & d.q[0]) | (s.q[1] & d.q[1])) ? ZF : 0) |
                          (!((s.q[0] & ~d.q[0]) | (s.q[1] & ~d.q[1])) ? CF : 0) );
        return;
    case 0x20: EACH(8) r.w[i] = (int8_t)s.b[i]; break;
    case 0x21: EACH(4) r.d[i] = (int8_t)s.b[i]; break;
    case 0x22: EACH(2) r.q[i] = (int8_t)s.b[i]; break;
    case 0x23: EACH(4) r.d[i] = (int16_t)s.w[i]; break;
    case 0x24: EACH(2) r.q[i] = (int16_t)s.w[i]; break;
    case 0x25: EACH(2) r.q[i] = (int32_t)s.d[i]; break;
    case 0x28: EACH(2) r.q[i] = (int64_t)(int32_t)s.d[2 * i] * (int32_t)d.d[2 * i]; break;
    case 0x29: EACH(2) r.q[i] = s.q[i] == d.q[i] ? ~(uint64_t)0 : 0; break;
    case 0x2a: r = s; break;
    case 0x2b:
        EACH(4) r.w[i] = MIN( MAX( (int32_t)d.d[i], 0 ), 0xffff );
        EACH(4) r.w[i + 4] = MIN( MAX( (int32_t)s.d[i], 0 ), 0xffff );
        break;
    case 0x30: EACH(8) r.w[i] = s.b[i]; break;
    case 0x31: EACH(4) r.d[i] = s.b[i]; break;
    case 0x32: EACH(2) r.q[i] = s.b[i]; break;
    case 0x33: EACH(4) r.d[i] = s.w[i]; break;
    case 0x34: EACH(2) r.q[i] = s.w[i]; break;
    case 0x35: EACH(2) r.q[i] = s.d[i]; break;
    case 0x37: EACH(2) r.q[i] = (int64_t)d.q[i] > (int64_t)s.q[i] ? ~(uint64_t)0 : 0; break;
    case 0x38: EACH(16) r.b[i] = MIN( (int8_t)d.b[i], (int8_t)s.b[i] ); break;
    case 0x39: EACH(4) r.d[i] = MIN( (int32_t)d.d[i], (int32_t)s.d[i] ); break;
    case 0x3a: EACH(8) r.w[i] = MIN( d.w[i], s.w[i] ); break;
    case 0x3b: EACH(4) r.d[i] = MIN( d.d[i], s.d[i] ); break;
    case 0x3c: EACH(16) r.b[i] = MAX( (int8_t)d.b[i], (int8_t)s.b[i] ); break;
    case 0x3d: EACH(4) r.d[i] = MAX( (int32_t)d.d[i], (int32_t)s.d[i] ); break;
    case 0x3e: EACH(8) r.w[i] = MAX( d.w[i], s.w[i] ); break;
    case 0x3f: EACH(4) r.d[i] = MAX( d.d[i], s.d[i] ); break;
    case 0x40: EACH(4) r.d[i] = d.d[i] * s.d[i]; break;
    case 0x41:
    {
        int best = 0;

        EACH(8) if (s.w[i] < s.w[best]) best = i;
        r.q[0] = s.w[best] | (uint32_t)best << 16;
        r.q[1] = 0;
        break;
    }
    }
    state->xmm[reg] = r;
}

static enum emu_result do_0f38( struct emu_state *state, const struct operand *op, uint8_t opcode )
{
    const unsigned int size = size_0f38( opcode );
    union emu_xmm mem = {{ 0 }};

    if (opcode == 0x2a && op->is_reg) return EMU_UNKNOWN;
    if (op->is_reg) mem = state->xmm[op->rm];
    else
    {
        if (size == 16 && (op->addr & 15)) return EMU_ALIGNMENT;
        if (!read_mem( state, op, &mem, size )) return EMU_FAULT;
    }
    execute_0f38( state, opcode, op->reg, &mem );
    return EMU_DONE;
}

/* PEXTRB, PEXTRW, PEXTRD, PEXTRQ, EXTRACTPS */
static enum emu_result do_extract( struct emu_state *state, const struct operand *op, uint8_t opcode )
{
    const union emu_xmm *src = &state->xmm[op->reg];
    uint64_t value;
    int size;

    switch (opcode)
    {
    case 0x14: value = src->b[op->imm & 15]; size = 1; break;
    case 0x15: value = src->w[op->imm & 7]; size = 2; break;
    default:
        if (opcode == 0x16 && (op->rex & 8)) { value = src->q[op->imm & 1]; size = 8; }
        else { value = src->d[op->imm & 3]; size = 4; }
        break;
    }
    if (op->is_reg) state->gpr[op->rm] = value;
    else if (!write_mem( state, op, &value, size )) return EMU_FAULT;
    return EMU_DONE;
}

/* PINSRB, PINSRD, PINSRQ */
static enum emu_result do_insert( struct emu_state *state, const struct operand *op, uint8_t opcode )
{
    const int size = opcode == 0x20 ? 1 : op->rex & 8 ? 8 : 4;
    uint64_t value = 0;

    if (op->is_reg) value = state->gpr[op->rm];
    else if (!read_mem( state, op, &value, size )) return EMU_FAULT;
    if (size == 1) state->xmm[op->reg].b[op->imm & 15] = value;
    else if (size == 4) state->xmm[op->reg].d[op->imm & 3] = value;
    else state->xmm[op->reg].q[op->imm & 1] = value;
    return EMU_DONE;
}

/* The size of a 0F 3A instruction's memory operand; 0 if it is not one of ours. */
static unsigned int size_0f3a( uint8_t opcode )
{
    switch (opcode)
    {
    case 0x08: case 0x09: case 0x0c: case 0x0d: case 0x0e: case 0x40: case 0x41: case 0x42:
    case 0x60: case 0x61: case 0x62: case 0x63:
        return 16;
    case 0x0b: return 8;
    case 0x0a: case 0x21: return 4;
    case 0x14: case 0x15: case 0x16: case 0x17: case 0x20: case 0x22: return 1; /* they see to it themselves */
    }
    return 0;
}

static enum emu_result do_0f3a( struct emu_state *state, const struct operand *op, uint8_t opcode )
{
    union emu_xmm s = {{ 0 }}, d, r;
    const uint8_t imm = op->imm;
    int i, j;

    if (opcode >= 0x14 && opcode <= 0x17) return do_extract( state, op, opcode );
    if (opcode == 0x20 || opcode == 0x22) return do_insert( state, op, opcode );

    if (op->is_reg) s = state->xmm[op->rm];
    else
    {
        const unsigned int size = size_0f3a( opcode );

        if (size == 16 && opcode < 0x60 && (op->addr & 15)) return EMU_ALIGNMENT;
        if (!read_mem( state, op, &s, size )) return EMU_FAULT;
    }
    if (opcode >= 0x60)
    {
        compare_string_instruction( state, op, opcode, &s );
        return EMU_DONE;
    }

    r = d = state->xmm[op->reg];
    switch (opcode)
    {
    case 0x08: EACH(4) r.d[i] = round_float( s.d[i], imm, &state->mxcsr ); break;
    case 0x09: EACH(2) r.q[i] = round_double( s.q[i], imm, &state->mxcsr ); break;
    case 0x0a: r.d[0] = round_float( s.d[0], imm, &state->mxcsr ); break;
    case 0x0b: r.q[0] = round_double( s.q[0], imm, &state->mxcsr ); break;
    case 0x0c: EACH(4) if (imm & (1 << i)) r.d[i] = s.d[i]; break;
    case 0x0d: EACH(2) if (imm & (1 << i)) r.q[i] = s.q[i]; break;
    case 0x0e: EACH(8) if (imm & (1 << i)) r.w[i] = s.w[i]; break;
    case 0x21: /* INSERTPS; from memory it has only the one element */
        r.d[(imm >> 4) & 3] = s.d[op->is_reg ? imm >> 6 : 0];
        EACH(4) if (imm & (1 << i)) r.d[i] = 0;
        break;
    case 0x40: dot_product( state, &r, &s, imm, 0 ); break;
    case 0x41: dot_product( state, &r, &s, imm, 1 ); break;
    case 0x42: /* MPSADBW */
        EACH(8)
        {
            const uint8_t *a = d.b + (imm & 4) + i, *b = s.b + 4 * (imm & 3);
            unsigned int sum = 0;

            for (j = 0; j < 4; j++) sum += a[j] > b[j] ? a[j] - b[j] : b[j] - a[j];
            r.w[i] = sum;
        }
        break;
    }
    state->xmm[op->reg] = r;
    return EMU_DONE;
}

/* Emulates the instruction at state->rip, if it is one of ours. */
enum emu_result emulate_v2( struct emu_state *state )
{
    struct decoder dec = { state, state->rip, 0 };
    struct operand op = { 0 };
    int f2 = 0, f3 = 0, addr_size = state->code32 ? 4 : 8, map;
    enum emu_result ret;
    uint64_t segment = 0;
    uint8_t byte;

    for (;;)
    {
        byte = fetch( &dec );
        if (dec.failed || dec.pos - state->rip > 15) return EMU_UNKNOWN;
        if (!state->code32 && (byte & 0xf0) == 0x40)
        {
            op.rex = byte;
            byte = fetch( &dec );
            break; /* a REX prefix counts only right before the opcode */
        }
        if (byte == 0x66) op.size16 = 1;
        else if (byte == 0xf2) { f2 = 1; f3 = 0; }
        else if (byte == 0xf3) { f3 = 1; f2 = 0; }
        else if (byte == 0x67)
        {
            if (state->code32) return EMU_UNKNOWN; /* 16-bit addresses */
            addr_size = 4;
        }
        else if (byte == 0x64) segment = state->fs_base;
        else if (byte == 0x65) segment = state->gs_base;
        else if (byte == 0x2e || byte == 0x36 || byte == 0x3e || byte == 0x26)
        {
            if (state->code32) segment = 0; /* flat; 64-bit code ignores them */
        }
        else break;
    }
    if (byte != 0x0f) return EMU_UNKNOWN;
    map = fetch( &dec );

    if (map == 0xb8 && f3)
    {
        decode_modrm( &dec, &op, 0, addr_size, segment );
        if (dec.failed) return EMU_UNKNOWN;
        ret = do_popcnt( state, &op );
    }
    else if (map == 0x38)
    {
        byte = fetch( &dec );
        if (f2 && (byte == 0xf0 || byte == 0xf1))
        {
            decode_modrm( &dec, &op, 0, addr_size, segment );
            if (dec.failed) return EMU_UNKNOWN;
            ret = do_crc32( state, &op, byte == 0xf0 );
        }
        else
        {
            if (!op.size16 || f2 || f3 || !size_0f38( byte )) return EMU_UNKNOWN;
            decode_modrm( &dec, &op, 0, addr_size, segment );
            if (dec.failed) return EMU_UNKNOWN;
            ret = do_0f38( state, &op, byte );
        }
    }
    else if (map == 0x3a)
    {
        byte = fetch( &dec );
        if (!op.size16 || f2 || f3 || !size_0f3a( byte )) return EMU_UNKNOWN;
        decode_modrm( &dec, &op, 1, addr_size, segment );
        if (dec.failed) return EMU_UNKNOWN;
        ret = do_0f3a( state, &op, byte );
    }
    else return EMU_UNKNOWN;

    if (ret == EMU_DONE) state->rip = state->code32 ? (uint32_t)dec.pos : dec.pos;
    return ret;
}
