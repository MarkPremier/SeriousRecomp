/*
 * native_lifts.c -- the game's busiest functions, translated once more.
 *
 * The recompiler keeps every guest register and x87 slot in a thread-local
 * global. For the functions listed below (tools/find_lifts.py writes the
 * list, from the addresses a profile names) tools/x86_lift.py makes C from
 * the same instructions with registers and x87 slots in locals. That code is
 * made from the disc's default.xbe by tools/generate_native.py into
 * src/native, like src/recomp/gen, and is not kept in the repository; without
 * it the generated code runs.
 *
 * RECOMP_NATIVE_LIFTED=0: the generated code for all of them.
 * RECOMP_LIFT_VERIFY=<n>: the 1st, 2nd, 4th, 8th... and every nth call of
 * each runs both from the same guest RAM and registers and reports what
 * differs ([LIFTED] lines; another thread writing RAM in that moment shows
 * up too). _AFTER=<s>, _ONLY=<names>, _SELF=1 as below.
 */
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "recomp/gen/recomp_types.h"

extern ptrdiff_t g_xbox_mem_offset;
extern RECOMP_TLS uint32_t g_eax, g_ecx, g_edx, g_ebx, g_esi, g_edi, g_esp, g_ebp, g_seh_ebp;

static int lifts_wanted(void)
{
    const char *value = getenv("RECOMP_NATIVE_LIFTED");
    return !value || atoi(value) != 0;
}

#define LIFTED_RAM (128u << 20)

typedef struct LiftedRegs {
    uint32_t r[8];
    uint32_t ebp, seh_ebp;   /* the published frame: not compared, but each run starts from the same one */
    int top;
    double stack[8];
    uint16_t cc;
    RecompXmm xmm0;          /* the one XMM register a lifted function uses (sub_00076760) */
} LiftedRegs;

static void lifted_save(LiftedRegs *s)
{
    s->r[0] = g_eax; s->r[1] = g_ecx; s->r[2] = g_edx; s->r[3] = g_ebx;
    s->r[4] = g_esi; s->r[5] = g_edi; s->r[6] = g_esp; s->r[7] = 0;
    s->ebp = g_ebp; s->seh_ebp = g_seh_ebp;
    s->top = g_fp_top & 7; memcpy(s->stack, g_fp_stack, sizeof s->stack); s->cc = g_fp_cc;
    s->xmm0 = g_xmm0;
}

static void lifted_load(const LiftedRegs *s)
{
    g_eax = s->r[0]; g_ecx = s->r[1]; g_edx = s->r[2]; g_ebx = s->r[3];
    g_esi = s->r[4]; g_edi = s->r[5]; g_esp = s->r[6];
    g_ebp = s->ebp; g_seh_ebp = s->seh_ebp;
    g_fp_top = s->top; memcpy(g_fp_stack, s->stack, sizeof s->stack); g_fp_cc = s->cc;
    g_xmm0 = s->xmm0;
}

/* 1 once lifted bodies run with nothing checked: each LIFTED_LEAF then
 * calls its body straight away (this function was 2% of the game thread). */
static int s_lifted_direct = -1;
static int s_lift_checking;
extern unsigned xbox_KernelCallsMade(void);

static void lifted_run(const char *name, void (*native)(void), void (*original)(void),
                       unsigned *calls /* made, compared, wanted */)
{
    static int on = -1, every = -1;
    static uint8_t *before, *after;
    uint8_t *ram = (uint8_t *)(uintptr_t)g_xbox_mem_offset;
    LiftedRegs entry, native_regs, original_regs;
    uint32_t page, differ = 0;
    unsigned kernel;
    if (on < 0) on = lifts_wanted();
    if (every < 0) { const char *v = getenv("RECOMP_LIFT_VERIFY"); every = v ? atoi(v) : 0; }
    if (s_lifted_direct < 0) s_lifted_direct = on && every <= 0;
    if (!on || !native) { original(); return; }
    if (every > 0) {   /* RECOMP_LIFT_VERIFY_AFTER=<s>: from that many seconds after the first call */
        static time_t from;
        if (!from) { const char *after = getenv("RECOMP_LIFT_VERIFY_AFTER"); from = time(NULL) + (after ? atoi(after) : 0); }
        if (time(NULL) < from) { native(); return; }
        if (!calls[2]) {   /* RECOMP_LIFT_VERIFY_ONLY=<names>: these alone */
            const char *only = getenv("RECOMP_LIFT_VERIFY_ONLY");
            calls[2] = !only || strstr(only, name) ? 1u : 2u;
        }
        if (calls[2] == 2u) { native(); return; }
    }
    /* A checked call's own calls are not checked again: there is one pair of
     * snapshots. The 1st, 2nd, 4th, 8th... call are checked besides every nth,
     * for the functions that seldom run. */
    if (every <= 0 || s_lift_checking || (++*calls % (unsigned)every && (*calls & (*calls - 1u)))) { native(); return; }
    {   /* RECOMP_LIFT_VERIFY_SELF=1: the generated code against itself, the background's differences */
        static int self = -1;
        if (self < 0) self = getenv("RECOMP_LIFT_VERIFY_SELF") && *getenv("RECOMP_LIFT_VERIFY_SELF") == '1';
        if (self) native = original;
    }
    if (!before) {
        before = (uint8_t *)malloc(LIFTED_RAM);
        after = (uint8_t *)malloc(LIFTED_RAM);
        if (!before || !after) { every = 0; native(); return; }
    }
    s_lift_checking = 1;
    kernel = xbox_KernelCallsMade();
    lifted_save(&entry);
    memcpy(before, ram, LIFTED_RAM);
    native();
    s_lift_checking = 0;
    /* It called the kernel: a file read or memory given out cannot be undone. */
    if (xbox_KernelCallsMade() != kernel) return;
    s_lift_checking = 1;
    if (!(calls[1]++)) fprintf(stderr, "[LIFTED] %s: compared\n", name);
    lifted_save(&native_regs);
    memcpy(after, ram, LIFTED_RAM);
    for (page = 0; page < LIFTED_RAM; page += 4096u)   /* back as it was */
        if (memcmp(ram + page, before + page, 4096u)) memcpy(ram + page, before + page, 4096u);
    lifted_load(&entry);
    original();
    lifted_save(&original_regs);
    for (page = 0; page < LIFTED_RAM; page += 4096u) {
        uint32_t i;
        if (!memcmp(ram + page, after + page, 4096u)) continue;
        for (i = 0; i < 4096u; i += 4) {
            uint32_t a, b;
            memcpy(&a, after + page + i, 4); memcpy(&b, ram + page + i, 4);
            if (a == b) continue;
            /* other threads' stacks, the D3D device's counters, the kernel's clock */
            if ((page + i >= 0x00F80000u && page + i < 0x00FC0000u) || (page + i >= 0x01000000u && page + i < 0x01110000u) ||
                (page + i >= 0x003143E0u && page + i < 0x00317100u) || page + i == 0x00740020u || page + i < 0x4000u) continue;
            if (differ++ < 4)
                fprintf(stderr, "[LIFTED] %s: %08X lifted %08X, generated %08X\n", name, page + i, a, b);
        }
    }
    s_lift_checking = 0;
    native_regs.top &= 7; original_regs.top &= 7;
    if (memcmp(native_regs.r, original_regs.r, sizeof native_regs.r) || native_regs.top != original_regs.top ||
            native_regs.cc != original_regs.cc || memcmp(&native_regs.xmm0, &original_regs.xmm0, sizeof native_regs.xmm0) ||
            (native_regs.top != entry.top && memcmp(&native_regs.stack[native_regs.top],
                                                    &original_regs.stack[original_regs.top], sizeof(double)))) {
        differ++;
        fprintf(stderr, "[LIFTED] %s registers: eax %08X/%08X ecx %08X/%08X edx %08X/%08X esp %08X/%08X top %d/%d\n",
                name, native_regs.r[0], original_regs.r[0], native_regs.r[1], original_regs.r[1], native_regs.r[2],
                original_regs.r[2], native_regs.r[6], original_regs.r[6], native_regs.top, original_regs.top);
    }
    {
        static unsigned checks, mismatches;
        checks++;
        if (differ) mismatches++;
        if ((checks & 0xFFu) == 0)
            fprintf(stderr, "[LIFTED] %u checks, %u with a difference\n", checks, mismatches);
    }
}


#ifdef RECOMP_HAVE_LIFTED_SHARED
#define SHARED_NATIVE(addr) sub_##addr##_native
#else
#define SHARED_NATIVE(addr) NULL
#endif
#define LIFTED_AS(addr, name)                                                                \
    extern void sub_##addr##_gen(void);                                                      \
    extern void sub_##addr##_native(void);                                                   \
    void name(void)                                                                          \
    {                                                                                        \
        static unsigned calls[3];                                                            \
        void (*native)(void) = SHARED_NATIVE(addr);                                          \
        if (native && s_lifted_direct > 0) { native(); return; }                             \
        lifted_run("sub_" #addr, native, sub_##addr##_gen, calls);                           \
    }
#define LIFTED_SHARED(addr) LIFTED_AS(addr, sub_##addr)
/* find_lifts.py: */
/* find_lifts.py ends */
