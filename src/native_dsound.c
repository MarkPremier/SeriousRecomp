/*
 * native_dsound.c -- DirectSound without the sound chip.
 *
 * After Turok Evolution's (nearly the same library): the addresses and the
 * places in its objects are this game's, and so are the sounds held for a
 * synchronised start (SynchPlayback), which Turok's library does not have.
 * recomp_manual.c lists these functions for the recompiler.
 */
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <xbox/xboxrecomp.h>
#if defined(_MSC_VER)
#include <intrin.h>
#endif

typedef void (*recomp_func_t)(void);
extern recomp_func_t recomp_lookup(uint32_t va), recomp_lookup_manual(uint32_t va);
extern RECOMP_TLS uint32_t g_eax, g_ecx, g_edx, g_ebx, g_esi, g_edi, g_esp, g_ebp, g_seh_ebp;
extern ptrdiff_t g_xbox_mem_offset;
extern size_t g_xbox_total_ram;
#define M32(va) (*(uint32_t *)((uintptr_t)(uint32_t)(va) + g_xbox_mem_offset))
#define M16(va) (*(uint16_t *)((uintptr_t)(uint32_t)(va) + g_xbox_mem_offset))
#define M8(va)  (*(uint8_t *)((uintptr_t)(uint32_t)(va) + g_xbox_mem_offset))

static uint32_t s_dsound;                /* DirectSound itself */

/* In RAM, or in its kernel mirror at 0x80000000 (where DirectSound's own
 * allocations sit). */
static int dsound_link_ok(uint32_t link)
{
    uint32_t ram = (uint32_t)g_xbox_total_ram, low = link & 0x7FFFFFFFu;
    return !(link & 3u) && low >= 0x10000u && low < ram && (link < ram || link >= 0x80000000u);
}

static void guest_push(uint32_t value) { g_esp -= 4u; M32(g_esp) = value; }

/* ── The sound without the sound chip ────────────────────────────────
 *
 * DirectSound's own arithmetic (volumes, pitch, 3D, which filters place a
 * sound) is compiled code and stays. Below it are some twenty-five functions
 * that write the chip's registers, its lists and page tables, or wait for it;
 * they are written here for the toolkit's mixer (native_sound.h) instead, each
 * with the same effect on DirectSound's objects:
 *
 * - A buffer or a packet is played from the title's own memory: no page table.
 * - A stop is over when it returns, so there is no "stopping" (flag 0x8000),
 *   no wait for it and no timeout.
 * - The chip's interrupt is sam_sound_service: a stream's slot that has been
 *   played, a sound that has come to its end. What follows from either is
 *   DirectSound's own again, on its DPC.
 * - The disc's effects program has only its fixed way from the mix to the
 *   speakers here (measured; in the mixer), and is not loaded.
 *
 * RECOMP_NATIVE_SOUND=0: the original functions, on the emulated chip. */
typedef struct XboxSoundFormat { uint8_t adpcm, bits, channels, interleaved; } XboxSoundFormat;   /* native_sound.h */
extern void xbox_SoundFormat(int voice, const XboxSoundFormat *format);
extern void xbox_SoundSubmix(int voice, int bin, int clear);
extern void xbox_SoundBins(int voice, const uint8_t bin[8]);
extern void xbox_SoundVolumes(int voice, const uint16_t volume[8]);
extern void xbox_SoundPitch(int voice, int pitch);
extern void xbox_SoundLowPass(int voice, int on, const int16_t cutoff[2], const uint16_t damping[2]);
extern void xbox_SoundPlace(int voice, const uint8_t *left, const uint8_t *right, int delay);
extern void xbox_SoundHeadroom(int bin, int halvings);
extern void xbox_SoundBuffer(int voice, const uint8_t *data, uint32_t end, int32_t loop);
extern void xbox_SoundStream(int voice);
extern int  xbox_SoundPacket(int voice, int slot, const uint8_t *data, uint32_t samples);
extern void xbox_SoundCommit(const uint16_t *voices, int count, int slot);
extern void xbox_SoundDrop(int voice, int slot);
extern void xbox_SoundStart(const uint16_t *voices, int count, uint32_t position, int paused, int before);
extern void xbox_SoundStop(const uint16_t *voices, int count);
extern void xbox_SoundRelease(const uint16_t *voices, int count, int blocks);
extern void xbox_SoundPause(const uint16_t *voices, int count, int paused);
extern void xbox_SoundSeek(const uint16_t *voices, int count, uint32_t position);
extern uint32_t xbox_SoundPosition(int voice);
extern void xbox_SoundFree(int voice);
extern uint32_t xbox_SoundEvents(int voice);
extern void xbox_SoundHeard(int voice, uint32_t events);
#define SOUND_SLOT0    1u
#define SOUND_FINISHED 4u

extern void sub_003640C1_gen(void);
extern void sub_003671EE_gen(void);
extern void sub_00367358_gen(void);
extern void sub_00367401_gen(void);
extern void sub_00367574_gen(void);
extern void sub_003676DE_gen(void);
extern void sub_00367E54_gen(void);
extern void sub_003680DC_gen(void);
extern void sub_003685B5_gen(void);
extern void sub_003686C8_gen(void);
extern void sub_00368D78_gen(void);
extern void sub_00368E56_gen(void);
extern void sub_00367C31_gen(void);
extern void sub_00367BF9(void), sub_00367C20(void);
extern void sub_00368F3C_gen(void);
extern void sub_003695EC_gen(void);
extern void sub_00369295_gen(void);
extern void sub_00363E00(void), sub_00367465(void), sub_00367498(void), sub_00367741(void), sub_0036882B(void), sub_00368494(void);
extern void sub_00369041_gen(void);
extern void sub_0036919F_gen(void);
extern void sub_003693AF_gen(void);
extern void sub_0036952B_gen(void);
extern void sub_00369684_gen(void);
extern void sub_00369802_gen(void);
extern void sub_00369A09_gen(void);
extern void sub_00369CBF_gen(void);
extern void sub_00369E00_gen(void);
extern void sub_0036A294_gen(void);
extern void sub_0036A2FC_gen(void);
extern void sub_0036A57B_gen(void);
extern void sub_0036AA63_gen(void);
extern void sub_0036ABC4_gen(void);
extern void sub_0036AFA4_gen(void);
extern recomp_func_t recomp_lookup_kernel(uint32_t xbox_va);
extern void sub_00363FDC(void), sub_00366376(void), sub_0036743B(void), sub_003675D7(void), sub_0036766B(void), sub_00368478(void);
extern void sub_00368750(void), sub_00368A47(void), sub_00368AC9(void), sub_0036933E(void), sub_00369932(void);
extern void sub_00369BEE(void), sub_0036A34E(void), sub_0036A43B(void), sub_0036A4EB(void), sub_0036AED7(void);
void sub_00368F3C(void);
void sub_00369684(void);
void sub_00369802(void);
void sub_00369A09(void);
void sub_00368E56(void);

/* A voice object's fields, and DirectSound's own. */
#define V_SOUND      0x08u   /* DirectSound */
#define V_HANDLES    0x0Cu   /* up to three: a pair of channels each */
#define V_FLAGS      0x12u
#define   VF_ALLOCATED 0x0001u
#define   VF_PLAYING   0x0002u
#define   VF_PAUSED    0x0444u
#define   VF_RELEASING 0x0008u
#define   VF_PERSIST   0x0010u
#define   VF_MAPPED    0x0100u
#define   VF_LOOPING   0x0200u
#define V_FORMAT     0x14u   /* the chip's word: two bins, layout, stream, loop */
#define   FMT_SUBMIX   0x00200000u
#define   FMT_PERSIST  0x00800000u
#define   FMT_STREAM   0x01000000u
#define   FMT_LOOP     0x02000000u
#define   FMT_CLEAR    0x04000000u
#define   FMT_STEREO   0x08000000u
#define V_LIST       0x4Cu   /* its place in the list of its kind */
#define V_FINISHED   0x54u
#define V_COUNT      0x64u   /* handles */
#define V_KIND       0x65u   /* 0xFF: in no list */
#define V_NOTIFIER   0x68u   /* 16 bytes a slot, the state last; 3: finished */
#define V_SETTINGS   0x78u
#define   S_FLAGS      0x08u
#define     SF_3D        0x10u
#define     SF_SUBMIX    0x182000u
#define V_BUFFER     0x88u   /* its settings again, as a buffer's or a stream's */
#define V_DATA       0x15Cu
#define DS_BUSY      0x324u
#define DS_VOICES    0x328u
#define DS_LISTS     0x728u
#define DS_FINISHED  0x740u
#define DS_PENDING   0x758u  /* what its DPC is to do; 0x40: look at the voices */
#define DS_DPC       0x768u
#define DS_HELD      0x7DCu  /* voices held for a synchronised start */
#define NOTIFIERS    0x381670u

int sam_native_sound(void)
{
    static int on = -1;
    if (on < 0) {
        const char *value = getenv("RECOMP_NATIVE_SOUND");
        on = !value || atoi(value) != 0;
    }
    return on;
}

/* A word of DirectSound's that its interrupt and its DPC share. */
static uint32_t pending_exchange(uint32_t ds, uint32_t to)
{
    volatile uint32_t *word = (volatile uint32_t *)((uintptr_t)(ds + DS_PENDING) + g_xbox_mem_offset);
#if defined(_MSC_VER)
    return (uint32_t)_InterlockedExchange((volatile long *)word, (long)to);
#else
    return __atomic_exchange_n(word, to, __ATOMIC_SEQ_CST);
#endif
}

static void pending_add(uint32_t ds, uint32_t what)
{
    volatile uint32_t *word = (volatile uint32_t *)((uintptr_t)(ds + DS_PENDING) + g_xbox_mem_offset);
#if defined(_MSC_VER)
    _InterlockedOr((volatile long *)word, (long)what);
#else
    __atomic_fetch_or(word, what, __ATOMIC_SEQ_CST);
#endif
}

/* A guest function from here, with the registers it may keep put back. */
static uint32_t sound_call(recomp_func_t function, uint32_t self, int count, uint32_t a, uint32_t b, uint32_t c, uint32_t d)
{
    const uint32_t esp = g_esp, ebx = g_ebx, esi = g_esi, edi = g_edi, ebp = g_ebp, seh = g_seh_ebp;
    const uint32_t argument[4] = {a, b, c, d};
    if (!function) return 0;
    while (count > 0) guest_push(argument[--count]);
    guest_push(0);
    g_ecx = self;
    function();
    g_esp = esp; g_ebx = ebx; g_esi = esi; g_edi = edi; g_ebp = ebp; g_seh_ebp = seh;
    return g_eax;
}

static recomp_func_t sound_function(uint32_t va)
{
    recomp_func_t function = recomp_lookup_manual(va);
    if (!function) function = recomp_lookup(va);
    return function ? function : recomp_lookup_kernel(va);
}

#define CALL0(f, self)             sound_call(f, self, 0, 0, 0, 0, 0)
#define CALL1(f, self, a)          sound_call(f, self, 1, a, 0, 0, 0)
#define CALL2(f, self, a, b)       sound_call(f, self, 2, a, b, 0, 0)
#define KERNEL(thunk, n, a, b, c)  sound_call(sound_function(M32(thunk)), 0, n, a, b, c, 0)
#define VIRTUAL(self, slot, n, a, b, c, d) \
    sound_call(sound_function(M32(M32(self) + (slot))), self, n, a, b, c, d)
#define NATIVE_OR(original) do { if (!sam_native_sound()) { original(); return; } } while (0)

static uint32_t sound_argument(int index) { return M32(g_esp + 4u + (uint32_t)index * 4u); }
static void sound_return(uint32_t value, uint32_t arguments) { g_eax = value; g_esp += 4u + arguments * 4u; }

/* DirectSound's lock, the IRQL raised: eight bytes of the guest's stack. */
static uint32_t sound_raise(void)
{
    const uint32_t at = g_esp -= 8u;
    CALL0(sub_00367465, at);
    return at;
}
static void sound_lower(uint32_t at) { CALL0(sub_00367498, at); g_esp = at + 8u; }

static uint32_t sound_flags(uint32_t self) { return M16(self + V_FLAGS); }
static int sound_playing(uint32_t self) { return (sound_flags(self) & 3u) == 3u; }
static uint32_t sound_settings_flags(uint32_t self) { return M32(M32(self + V_SETTINGS) + S_FLAGS); }

static int sound_handles(uint32_t self, uint16_t handles[3])
{
    int count = M8(self + V_COUNT), i;
    if (count > 3) count = 3;
    for (i = 0; i < count; i++) handles[i] = M16(self + V_HANDLES + (uint32_t)i * 2u);
    return count;
}

/* The bytes of one voice's channels: where the next one's begin. */
static uint32_t sound_pair_bytes(uint32_t self) { return M8(M32(self + V_BUFFER) + 0xFu) * 2u / 8u; }
static uint32_t sound_samples(uint32_t self, uint32_t bytes) { return CALL1(sub_00369BEE, self, bytes); }
static uint32_t sound_bytes(uint32_t self, uint32_t samples) { return CALL1(sub_00368494, self, samples); }

/* The title's memory, if all of it is there. */
static const uint8_t *sound_data(uint32_t va, uint32_t bytes)
{
    const uint32_t low = va & 0x7FFFFFFFu, ram = (uint32_t)g_xbox_total_ram;
    if (low < 0x10000u || low >= ram || bytes > ram - low) {
        static int reported;
        if (va && reported++ < 8) fprintf(stderr, "[SOUND] data at %08X + %X is not memory: silence\n", va, bytes);
        return NULL;
    }
    return (const uint8_t *)((uintptr_t)va + g_xbox_mem_offset);
}

/* ---- a voice's settings, from DirectSound's object to the mixer ---- */

static void sound_set_format(uint32_t self)
{
    static const uint8_t k_bits[4] = {8, 16, 24, 32};
    const uint32_t word = M32(self + V_FORMAT);
    XboxSoundFormat format;
    uint16_t v[3];
    int n = sound_handles(self, v), i;
    format.adpcm = word >> 30 == 2u;
    format.bits = k_bits[word >> 28 & 3u];
    format.channels = word & FMT_STEREO ? 2 : 1;
    format.interleaved = (uint8_t)((word >> 16 & 0x1Fu) + 1u);
    for (i = 0; i < n; i++) {
        if (!(word & FMT_SUBMIX)) xbox_SoundFormat(v[i], &format);
        xbox_SoundSubmix(v[i], word & FMT_SUBMIX ? (int)(word >> 16 & 0x1Fu) : -1, (word & FMT_CLEAR) != 0);
        if (word & FMT_STREAM) xbox_SoundStream(v[i]);
    }
}

static void sound_set_volumes(uint32_t self)
{
    const uint32_t esp = g_esp, words = g_esp -= 9u * 4u;
    uint16_t v[3];
    int n = sound_handles(self, v), i;
    CALL1(sub_0036882B, self, words);                      /* three words a voice, as the chip packs eight volumes */
    for (i = 0; i < n; i++) {
        const uint32_t a = M32(words + (uint32_t)i * 4u), b = M32(words + 0xCu + (uint32_t)i * 4u);
        const uint32_t c = M32(words + 0x18u + (uint32_t)i * 4u);
        uint16_t volume[8];
        volume[0] = a >> 4 & 0xFFFu; volume[1] = (uint16_t)(a >> 20);
        volume[2] = b >> 4 & 0xFFFu; volume[3] = (uint16_t)(b >> 20);
        volume[4] = c >> 4 & 0xFFFu; volume[5] = (uint16_t)(c >> 20);
        volume[6] = (uint16_t)((a & 0xFu) | (b & 0xFu) << 4 | (c & 0xFu) << 8);
        volume[7] = (uint16_t)((a >> 16 & 0xFu) | (b >> 16 & 0xFu) << 4 | (c >> 16 & 0xFu) << 8);
        xbox_SoundVolumes(v[i], volume);
    }
    g_esp = esp;
}

static void sound_set_bins(uint32_t self)                   /* and so the volumes, which go with them */
{
    const uint32_t esp = g_esp, word = g_esp -= 4u;
    uint32_t six, two;
    uint8_t bin[8];
    uint16_t v[3];
    int n = sound_handles(self, v), i;
    CALL2(sub_00368750, self, word, self + V_FORMAT);
    six = M32(word);
    two = M32(self + V_FORMAT);
    for (i = 0; i < 6; i++) bin[i] = six >> (i * 5 + (i > 2)) & 0x1Fu;
    bin[6] = two & 0x1Fu;
    bin[7] = two >> 5 & 0x1Fu;
    for (i = 0; i < n; i++) xbox_SoundBins(v[i], bin);
    g_esp = esp;
    sound_set_volumes(self);
}

static void sound_set_pitch(uint32_t self)
{
    const uint32_t esp = g_esp, word = g_esp -= 4u;
    uint16_t v[3];
    int n = sound_handles(self, v), i, pitch;
    CALL1(sub_00368A47, self, word);
    pitch = (int16_t)(M32(word) >> 16) + (int8_t)(M32(self + 0x1Cu) >> 24) * 32;
    for (i = 0; i < n; i++) xbox_SoundPitch(v[i], pitch);
    g_esp = esp;
}

static void sound_set_filter(uint32_t self)
{
    const uint32_t mode = M32(self + 0x18u) >> 16 & 3u;
    const int16_t cutoff[2] = {(int16_t)M16(self + 0x38u), (int16_t)M16(self + 0x3Cu)};
    const uint16_t damping[2] = {M16(self + 0x3Au), M16(self + 0x3Eu)};
    const int mono = !(sound_settings_flags(self) & SF_3D) && !(M32(self + V_FORMAT) & FMT_STEREO);
    uint16_t v[3];
    int n = sound_handles(self, v), i;
    for (i = 0; i < n; i++) xbox_SoundLowPass(v[i], mono ? (mode & 1u) != 0 : mode == 1u, cutoff, damping);
}

/* ---- DirectSound as a whole ---- */

void sub_003680DC(void)   /* its hardware: here what its DPC, timer and shutdown need */
{
    const uint32_t self = g_ecx;
    uint32_t notifiers, device, speakers, i;
    NATIVE_OR(sub_003680DC_gen);
    s_dsound = self;
    notifiers = sound_call(sub_00366376, 0, 3, 0x61645344u, (0x100u * 4u + 2u + 4u) * 16u, 1u, 0);
    if (!notifiers) { sound_return(0x8007000Eu, 0); return; }
    M32(NOTIFIERS) = notifiers;
    KERNEL(0x3A9934u, 3, self + DS_DPC, 0x367EF0u, self);      /* KeInitializeDpc */
    KERNEL(0x3A9930u, 2, self + 0x788u, 0, 0);                 /* KeInitializeTimerEx */
    KERNEL(0x3A9934u, 3, self + 0x7B0u, 0x367D70u, self);
    M32(self + 0x7CCu) = 0x367D7Cu;
    KERNEL(0x3A9960u, 2, self + 0x7CCu, 1u, 0);                /* HalRegisterShutdownNotification */
    device = M32(self + 0xCu);
    for (i = 0; i < 32u; i++) xbox_SoundHeadroom((int)i, M8(device + 0x14u + i) & 7u);
    speakers = M32(device + 8u);
    M8(self + 0xD0u) = (int32_t)speakers >= 0 && ((speakers & 0xFFFFu) == 2u || (speakers & 0x10000u));
    sound_return(0, 0);
}

void sub_00367574(void)   /* everything off */
{
    const uint32_t self = g_ecx;
    uint32_t held, kind;
    NATIVE_OR(sub_00367574_gen);
    held = sound_raise();
    for (kind = 0; kind < 3u; kind++) {
        const uint32_t head = self + DS_LISTS + kind * 8u;
        uint32_t node;
        while ((node = M32(head)) != head && dsound_link_ok(node)) {
            CALL1(sub_00369802, node - V_LIST, 0);
            if (M32(head) == node) CALL1(sub_00363E00, 0, node);
        }
    }
    sound_lower(held);
    sound_return(0, 0);
}

void sub_003676DE(void)   /* a wait for the effects program to have caught up */
{
    NATIVE_OR(sub_003676DE_gen);
    sound_return(0, 0);
}

void sub_00367E54(void)   /* its DPC */
{
    const uint32_t self = g_ecx;
    uint32_t what;
    NATIVE_OR(sub_00367E54_gen);
    while ((what = pending_exchange(self, 0)) != 0)
        if (what & 0x40u) CALL0(sub_00367741, self);
    sound_return(0, 0);
}

/* ---- the effects: a reverb for the place the listener is in, and the filter
 * of the placed voices ----
 * Their program is done in the toolkit (native_effects.c). What it is set to
 * DirectSound works out itself from the I3DL2 listener the game picks for an
 * area: it reads the settings, changes them, writes them back and tells the
 * chip which words to fetch. Here they are kept in s_effect. */

#define EFFECT_STATE 0x1CD8u               /* in the image: the reverb's words, then the filter's */
#define REVERB_WORDS 0x22Au
#define EFFECT_WORDS (REVERB_WORDS + 0x5Du)

static uint8_t s_effect[EFFECT_WORDS * 4u];
static uint32_t s_effect_first = EFFECT_WORDS, s_effect_end;      /* words changed since the last commit */

void sub_003640C1(void)   /* DownloadEffectsImage(image, size, location, description) */
{
    const uint32_t self = sound_argument(0), image = sound_argument(1), size = sound_argument(2);
    uint32_t location = sound_argument(3);
    const uint32_t description = sound_argument(4);
    const uint8_t *from = (const uint8_t *)((uintptr_t)image + g_xbox_mem_offset);
    NATIVE_OR(sub_003640C1_gen);
    if (size >= EFFECT_STATE + sizeof s_effect && xbox_SoundEffects(from, size)) {
        memcpy(s_effect, from + EFFECT_STATE, sizeof s_effect);
        s_effect[4 * 4] |= 1u;                                    /* started, as the program marks itself */
        s_effect_first = EFFECT_WORDS;
        s_effect_end = 0;
    } else location = 0;                                          /* none: the listener's settings go nowhere */
    CALL1(sub_00363FDC, M32(self + 8u), location);
    if (description) M32(description) = 0;
    sound_return(0, 5);
}

/* Where an effect's data is, or NULL. */
static uint8_t *effect_data(uint32_t effect, uint32_t offset, uint32_t size)
{
    const uint32_t start = effect == 0 ? 0 : REVERB_WORDS * 4u, end = effect == 0 ? REVERB_WORDS * 4u : sizeof s_effect;
    if (effect > 1u || offset > end - start || size > end - start - offset) return NULL;
    return s_effect + start + offset;
}

void sub_00367401(void)   /* an effect's data(effect, from, to, size) */
{
    const uint32_t to = sound_argument(2), size = sound_argument(3);
    const uint8_t *data = effect_data(sound_argument(0), sound_argument(1), size);
    uint32_t i;
    NATIVE_OR(sub_00367401_gen);
    if (!data) { sound_return(0x88780032u, 4); return; }
    for (i = 0; i < size; i++) M8(to + i) = data[i];
    sound_return(0, 4);
}

void sub_00367358(void)   /* change it(effect, at, from, size, flags): 1, not before it is told to */
{
    const uint32_t from = sound_argument(2), size = sound_argument(3), flags = sound_argument(4);
    uint8_t *data = effect_data(sound_argument(0), sound_argument(1), size);
    uint32_t i, first, end;
    NATIVE_OR(sub_00367358_gen);
    if (!data) { sound_return(0x88780032u, 5); return; }
    for (i = 0; i < size; i++) data[i] = M8(from + i);
    first = (uint32_t)(data - s_effect) / 4u;
    end = ((uint32_t)(data - s_effect) + size + 3u) / 4u;
    if (flags & 1u) {
        if (first < s_effect_first) s_effect_first = first;
        if (end > s_effect_end) s_effect_end = end;
    } else xbox_SoundEffectData(first, s_effect + first * 4u, end - first);
    sound_return(0, 5);
}

void sub_003671EE(void)   /* the changes told of */
{
    NATIVE_OR(sub_003671EE_gen);
    if (s_effect_end > s_effect_first)
        xbox_SoundEffectData(s_effect_first, s_effect + s_effect_first * 4u, s_effect_end - s_effect_first);
    s_effect_first = EFFECT_WORDS;
    s_effect_end = 0;
    sound_return(0, 2);
}

static void sound_queue_dpc(uint32_t ds)
{
    pending_add(ds, 0x40u);
    KERNEL(0x3A9954u, 3, ds + DS_DPC, 0, 0);                   /* KeInsertQueueDpc */
}

/* What the chip's interrupt did: called by the mixer's thread as that was. */
void sam_sound_service(void)
{
    const uint32_t ds = s_dsound;
    int v;
    for (v = 0; v < 0x100; v++) {
        uint32_t told = xbox_SoundEvents(v), owner, head, slot;
        uint16_t handles[3];
        int count;
        if (!told) continue;
        owner = ds ? M32(ds + DS_VOICES + (uint32_t)v * 4u) : 0;
        count = owner ? sound_handles(owner, handles) : 0;
        if (!count) { xbox_SoundHeard(v, told); continue; }
        for (slot = 0; slot < 2u; slot++)
            if ((told & SOUND_SLOT0 << slot) && v == handles[0] && M32(owner + V_NOTIFIER)) {
                M8(M32(owner + V_NOTIFIER) + slot * 16u + 0xFu) = 1;
                sound_queue_dpc(ds);
            }
        if (told & SOUND_FINISHED) {
            if (M32(ds + DS_BUSY)) {                   /* its lists are being changed: again shortly */
                xbox_SoundHeard(v, told & ~SOUND_FINISHED);
                continue;
            }
            if (v == handles[count - 1] && M32(owner + V_LIST) != owner + V_LIST) {
                CALL1(sub_00363E00, 0, owner + V_LIST);
                M8(owner + V_KIND) = 0xFFu;
                M8(M32(owner + V_NOTIFIER) + 0x3Fu) = 1;
                head = ds + DS_FINISHED;
                if (M32(owner + V_FINISHED) == owner + V_FINISHED) {
                    const uint32_t node = owner + V_FINISHED, last = M32(head + 4u);
                    M32(node) = head;
                    M32(node + 4u) = last;
                    M32(last) = node;
                    M32(head + 4u) = node;
                }
                sound_queue_dpc(ds);
            }
        }
        xbox_SoundHeard(v, told);
    }
}

/* ---- a voice ---- */

void sub_003685B5(void)   /* its format */
{
    const uint32_t self = g_ecx, settings = M32(self + V_SETTINGS);
    uint32_t held, channels, count, word, result = 0;
    NATIVE_OR(sub_003685B5_gen);
    held = sound_raise();
    channels = M8(settings + 0xEu);
    count = (uint32_t)((int)(channels - 1u) >> 1) + 1u & 0xFFu;
    if (count != M8(self + V_COUNT) && (sound_flags(self) & VF_ALLOCATED)) {
        result = 0x88780032u;
    } else {
        M8(self + V_COUNT) = (uint8_t)count;
        word = M32(self + V_FORMAT);
        if (M16(settings + 0xCu) == 0x69u) {
            word = (word & 0x0FFFFFFFu) | 0xA0000000u;
        } else if (M16(settings + 0xCu) == 1u) {
            switch (M8(settings + 0xFu)) {
            case 8: word &= 0x0FFFFFFFu; break;
            case 16: word = (word & 0x0FFFFFFFu) | 0x50000000u; break;
            case 24: word = (word & 0x0FFFFFFFu) | 0xE0000000u; break;
            case 32: word |= 0xF0000000u; break;
            }
        }
        word = (word & ~0x001F0000u) | ((channels - 1u) << 16 & 0x001F0000u);
        word = channels == 1u ? word & ~FMT_STEREO : word | FMT_STEREO;
        M32(self + V_FORMAT) = word;
        if (sound_flags(self) & VF_ALLOCATED) sound_set_format(self);
    }
    sound_lower(held);
    sound_return(result, 0);
}

void sub_003693AF(void)   /* its handles, and all it is set to */
{
    const uint32_t self = g_ecx;
    uint32_t held, result = 0;
    NATIVE_OR(sub_003693AF_gen);
    held = sound_raise();
    if (!(sound_flags(self) & VF_ALLOCATED) &&
        (int32_t)(result = CALL1(sub_003675D7, M32(self + V_SOUND), self)) >= 0) {
        CALL1(sub_0036933E, self + V_NOTIFIER, M16(self + V_HANDLES));
        M16(self + V_FLAGS) |= VF_ALLOCATED;
        if (M32(self + 0x40u) >> 24) {
            static int reported;
            if (!reported++) fprintf(stderr, "[SOUND] a voice asks for an envelope (%08X): played without\n",
                                     M32(self + 0x40u));
        }
        sound_set_format(self);
        sound_set_bins(self);
        sound_set_pitch(self);
        sound_set_filter(self);
        if (sound_settings_flags(self) & SF_3D) {
            CALL1(sound_function(M32(0x380EC0u)), 0, M32(self + 0x70u));
            CALL0(sub_00368F3C, self);
        }
    }
    sound_lower(held);
    sound_return(result, 0);
}

void sub_003686C8(void)   /* its handles, given back */
{
    const uint32_t self = g_ecx;
    uint32_t held;
    uint16_t v[3];
    int n, i;
    NATIVE_OR(sub_003686C8_gen);
    held = sound_raise();
    if (sound_flags(self) & VF_ALLOCATED) {
        n = sound_handles(self, v);
        for (i = 0; i < n; i++) xbox_SoundFree(v[i]);
        M32(self + V_NOTIFIER) = 0;
        M32(self + V_NOTIFIER + 4u) = 0;
        CALL1(sub_0036766B, M32(self + V_SOUND), self);
        M16(self + V_FLAGS) &= VF_PERSIST;
    }
    sound_lower(held);
    sound_return(0, 0);
}

void sub_00368D78(void)   /* let it die away */
{
    const uint32_t self = g_ecx;
    uint32_t held;
    uint16_t v[3];
    NATIVE_OR(sub_00368D78_gen);
    held = sound_raise();
    if (sound_playing(self)) {
        M16(self + V_FLAGS) |= VF_RELEASING;
        M32(self + V_FORMAT) &= ~FMT_PERSIST;
        xbox_SoundRelease(v, sound_handles(self, v), (int)(M32(self + 0x30u) & 0xFFFu) * 16);
    }
    sound_lower(held);
    sound_return(0, 0);
}

#define VF_HELD 0x40u        /* until the title starts all so held together */
static uint32_t sound_pause(uint32_t self, uint32_t wanted)
{
    uint32_t held = sound_raise(), flags = sound_flags(self), result = 0;
    uint16_t v[3];
    wanted &= VF_PAUSED;
    if ((flags & VF_PAUSED) != wanted) {
        if ((flags ^ wanted) & VF_HELD) {
            if (wanted & VF_HELD) result = CALL1(sub_00367BF9, M32(self + V_SOUND), self);
            else CALL1(sub_00367C20, M32(self + V_SOUND), self);
        }
        if ((wanted != 0) != ((flags & VF_PAUSED) != 0) && sound_playing(self))
            xbox_SoundPause(v, sound_handles(self, v), wanted != 0);
        M16(self + V_FLAGS) = (uint16_t)((flags & ~VF_PAUSED) | wanted);
    }
    sound_lower(held);
    return result;
}

void sub_00368E56(void)   /* paused by the title (4), for want of packets (0x400), or held (0x40) */
{
    const uint32_t self = g_ecx, wanted = sound_argument(0);
    NATIVE_OR(sub_00368E56_gen);
    sound_return(sound_pause(self, wanted), 1);
}

void sub_00367C31(void)   /* SynchPlayback: all that are held, at once */
{
    const uint32_t self = g_ecx;
    uint32_t held, h, owner, flags;
    uint16_t v[0x100 + 3];
    int n = 0;
    NATIVE_OR(sub_00367C31_gen);
    if (M32(self + DS_HELD)) {
        held = sound_raise();
        M32(self + DS_BUSY) += 1u;
        for (h = 0; h < 0x100u; h++) {
            if (!(owner = M32(self + DS_VOICES + h * 4u))) continue;
            flags = sound_flags(owner);
            if (n <= 0x100 && (flags & (VF_PAUSED | 3u)) == (VF_HELD | 3u)) n += sound_handles(owner, v + n);
            M16(owner + V_FLAGS) = (uint16_t)(flags & ~VF_HELD);
        }
        M32(self + DS_HELD) = 0;
        if (n) xbox_SoundPause(v, n, 0);
        M32(self + DS_BUSY) -= 1u;
        sound_lower(held);
    }
    sound_return(0, 0);
}

void sub_00368F3C(void)   /* the filters that place it */
{
    const uint32_t self = g_ecx;
    uint32_t held, place, tables = 0x380DA0u, left, right;
    int delay;
    NATIVE_OR(sub_00368F3C_gen);
    held = sound_raise();
    place = M32(self + 0x70u);
    if (M32(M32(M32(self + V_SETTINGS) + 0xB4u) + 0x3Cu) != 2u &&
        M32(place + 0x44u) && M32(place + 0x48u)) tables = place + 0x44u;
    left = M32(tables);
    right = M32(tables + 4u);
    M8(self + 0x66u) = !M8(self + 0x66u);
    delay = (int32_t)M32(place + 0x10u) < 0 && M32(place + 0x10u) != 0x80000000u ? -(int)M8(right + 0x1Fu) : (int)M8(left + 0x1Fu);
    delay = ((delay & 0x7F) ^ 0x40) - 0x40;                    /* seven bits of it, signed */
    xbox_SoundPlace(M16(self + V_HANDLES), sound_data(left, 0x20u), sound_data(right, 0x20u), delay);
    sound_lower(held);
    sound_return(0, 0);
}

void sub_00369041(void)   /* its low-pass filter: from the title, or as its place has it */
{
    const uint32_t self = g_ecx, from = sound_argument(0), flags = sound_settings_flags(self);
    uint32_t held, mode, resonance, first, second, word;
    NATIVE_OR(sub_00369041_gen);
    held = sound_raise();
    word = M32(self + 0x18u);
    if (from) {
        mode = M32(from);
        resonance = M32(from + 4u);
        first = (M32(from + 8u) & 0xFFFFu) | M32(from + 0xCu) << 16;
        second = (M32(from + 0x10u) & 0xFFFFu) | M32(from + 0x14u) << 16;
    } else {
        mode = word >> 16 & 3u;
        resonance = word >> 18 & 7u;
        first = M32(self + 0x38u);
        second = M32(self + 0x3Cu);
    }
    if ((flags & SF_3D) && !mode) mode = 3u;
    M32(self + 0x18u) = (word & 0xFFE0FFFFu) | ((resonance & 7u) << 2 | (mode & 3u)) << 16;
    M32(self + 0x38u) = first;
    if (flags & SF_3D) {
        const uint32_t place = M32(self + 0x74u);
        const uint32_t both = M32(M32(self + 0x70u) + 0xCCu) ? 0xCu : 0x10u;
        second = M32(M32(M32(self + V_SETTINGS) + 0xB4u) + 0x3Cu) == 2u ? 0
                 : (M32(place + 0xCu) & 0xFFFFu) | M32(place + both) << 16;
    }
    M32(self + 0x3Cu) = second;
    if (sound_flags(self) & VF_ALLOCATED) sound_set_filter(self);
    sound_lower(held);
    sound_return(0, 1);
}

void sub_0036952B(void)   /* where it goes */
{
    const uint32_t self = g_ecx;
    uint32_t held;
    NATIVE_OR(sub_0036952B_gen);
    held = sound_raise();
    if (sound_flags(self) & VF_ALLOCATED) sound_set_bins(self);
    sound_lower(held);
    sound_return(0, 0);
}

/* The voice of the submix this one feeds: 0, none. */
static uint32_t sound_parent(uint32_t self)
{
    const uint32_t parent = M32(M32(self + V_SETTINGS) + 0xB0u);
    return parent ? M32(parent + 0x20u) : 0;
}

void sub_0036919F(void)   /* out of that submix */
{
    const uint32_t self = g_ecx;
    uint32_t held;
    NATIVE_OR(sub_0036919F_gen);
    held = sound_raise();
    if (sound_parent(self)) {
        CALL1(sub_00363E00, 0, self + 0x5Cu);
        if (sound_flags(self) & VF_ALLOCATED) {
            sound_set_bins(self);
            sound_set_pitch(self);
        }
    }
    sound_lower(held);
    sound_return(0, 0);
}

void sub_00369684(void)   /* its pitch, or that of all that feed it */
{
    const uint32_t self = g_ecx;
    uint32_t held;
    NATIVE_OR(sub_00369684_gen);
    held = sound_raise();
    if (sound_settings_flags(self) & SF_SUBMIX) {
        const uint32_t head = self + 0x44u;
        uint32_t node = M32(head);
        while (node != head && dsound_link_ok(node)) {
            CALL0(sub_00369684, node - 0x5Cu);
            node = M32(node);
        }
    } else if (sound_flags(self) & VF_ALLOCATED) {
        sound_set_pitch(self);
    }
    sound_lower(held);
    sound_return(0, 0);
}

void sub_00369802(void)   /* stop */
{
    const uint32_t self = g_ecx;
    uint32_t held, ds, parent;
    uint16_t v[3];
    NATIVE_OR(sub_00369802_gen);
    sound_pause(self, sound_flags(self) & ~VF_HELD);           /* it is not held any more */
    if (sound_playing(self)) {
        held = sound_raise();
        ds = M32(self + V_SOUND);
        M32(ds + DS_BUSY) += 1u;
        M16(self + V_FLAGS) &= VF_ALLOCATED | VF_PERSIST | VF_MAPPED;
        M32(self + V_FORMAT) &= ~(FMT_PERSIST | FMT_LOOP);
        xbox_SoundStop(v, sound_handles(self, v));
        if (M8(self + V_KIND) < 3u) {
            CALL1(sub_00363E00, 0, self + V_LIST);
            M8(self + V_KIND) = 0xFFu;
        }
        M32(ds + DS_BUSY) -= 1u;
        if ((parent = sound_parent(self)) != 0) {              /* the last to feed a submix stops it */
            const uint32_t head = parent + 0x44u;
            uint32_t node = M32(head);
            while (node != head && dsound_link_ok(node) && !sound_playing(node - 0x5Cu)) node = M32(node);
            if (node == head) CALL1(sub_0036A4EB, parent, 0);
        }
        sound_lower(held);
    }
    sound_return(0, 1);
}

static void sound_start(uint32_t self, uint32_t position)
{
    const uint32_t esp = g_esp, flags = sound_flags(self);
    uint32_t held, ds, parent, after, kind, head, node;
    uint16_t v[3], fed[3];
    int n;
    if (flags & VF_PLAYING) return;
    M16(self + V_FLAGS) = (uint16_t)(flags | VF_PLAYING);
    if (sound_settings_flags(self) & SF_3D) CALL0(sub_00369932, self);
    if ((parent = sound_parent(self)) != 0) CALL1(sub_0036A43B, parent, 0u);

    held = sound_raise();
    ds = M32(self + V_SOUND);
    M32(ds + DS_BUSY) += 1u;
    CALL0(sub_00368478, self + V_NOTIFIER);
    if (sound_flags(self) & VF_PERSIST) M32(self + V_FORMAT) |= FMT_PERSIST;
    else M32(self + V_FORMAT) &= ~FMT_PERSIST;
    g_esp -= 8u;
    kind = g_esp;
    after = g_esp + 4u;
    CALL2(sub_00368AC9, self, kind, after);                    /* its list, and the voice it follows there */
    after = M32(after);
    kind = M8(kind);

    n = sound_handles(self, v);
    xbox_SoundStart(v, n, position, (sound_flags(self) & VF_PAUSED) != 0,
                    parent && sound_handles(parent, fed) ? fed[0] : -1);

    node = self + V_LIST;
    head = after ? after + V_LIST : ds + DS_LISTS + kind * 8u;
    M32(node) = M32(head);
    M32(node + 4u) = head;
    M32(M32(node) + 4u) = node;
    M32(head) = node;
    M8(self + V_KIND) = (uint8_t)kind;
    M32(ds + DS_BUSY) -= 1u;
    g_esp = held;
    sound_lower(held);
    g_esp = esp;
}

void sub_00369A09(void)   /* start */
{
    const uint32_t self = g_ecx;
    NATIVE_OR(sub_00369A09_gen);
    sound_start(self, 0);
    sound_return(sound_flags(self), 0);
}

/* ---- a buffer ---- */

void sub_0036A294(void)   /* its data: the title's own memory */
{
    const uint32_t self = g_ecx, buffer = M32(self + V_BUFFER);
    NATIVE_OR(sub_0036A294_gen);
    if (!(sound_flags(self) & VF_MAPPED)) {
        M16(self + V_FLAGS) |= VF_MAPPED;
        M32(self + V_DATA) = M32(buffer + 0xB8u) + M32(buffer + 0xC0u);
    }
    sound_return(0, 0);
}

void sub_0036A2FC(void)   /* the output of an effect: there are none */
{
    const uint32_t self = g_ecx;
    NATIVE_OR(sub_0036A2FC_gen);
    if (!(sound_flags(self) & VF_MAPPED)) {
        M16(self + V_FLAGS) |= VF_MAPPED;
        M32(self + V_DATA) = 0;
        fprintf(stderr, "[SOUND] a buffer plays an effect's output: silent\n");
    }
    sound_return(0, 0);
}

static void sound_play(uint32_t self, uint32_t position, uint32_t flags)
{
    const uint32_t buffer = M32(self + V_BUFFER), held = sound_raise();
    const int playing = (sound_flags(self) & VF_PLAYING) != 0;
    uint32_t end, bytes;
    int32_t loop = -1;
    uint16_t v[3];
    int n = sound_handles(self, v), i;
    if (flags & 1u) {
        loop = (int32_t)sound_samples(self, M32(buffer + 0xC8u));
        bytes = M32(buffer + 0xC8u) + M32(buffer + 0xCCu);
        M32(self + V_FORMAT) |= FMT_LOOP;
        M16(self + V_FLAGS) |= VF_LOOPING;
    } else {
        bytes = M32(buffer + 0xC4u);
        M32(self + V_FORMAT) &= ~FMT_LOOP;
        M16(self + V_FLAGS) &= (uint16_t)~VF_LOOPING;
    }
    end = sound_samples(self, bytes);
    for (i = 0; i < n; i++) {
        const uint8_t *data = sound_data(M32(self + V_DATA), bytes);
        xbox_SoundBuffer(v[i], data ? data + (uint32_t)i * sound_pair_bytes(self) : NULL, end, loop);
    }
    if (playing && (position || (flags & 2u))) xbox_SoundSeek(v, n, position);
    sound_lower(held);
    sound_start(self, position);
    VIRTUAL(self, 0x1Cu, 1, 1u, 0, 0, 0);
}

void sub_00369CBF(void)   /* play(flags) */
{
    const uint32_t self = g_ecx, flags = sound_argument(0);
    NATIVE_OR(sub_00369CBF_gen);
    sound_play(self, 0, flags);
    sound_return(0, 1);
}

void sub_00369E00(void)   /* play(from, flags) */
{
    const uint32_t self = g_ecx, from = sound_argument(0), flags = sound_argument(1);
    NATIVE_OR(sub_00369E00_gen);
    sound_play(self, sound_samples(self, from), flags);
    sound_return(0, 2);
}

void sub_0036A57B(void)   /* its place, in bytes */
{
    const uint32_t self = g_ecx, to = sound_argument(0), buffer = M32(self + V_BUFFER);
    uint32_t result = 0;
    uint16_t v[3];
    NATIVE_OR(sub_0036A57B_gen);
    if (sound_playing(self)) {
        if ((sound_flags(self) & VF_LOOPING) && to >= M32(buffer + 0xC8u) + M32(buffer + 0xCCu))
            result = CALL1(sub_0036A43B, self, 0);
        if ((int32_t)result >= 0) {
            const uint32_t samples = sound_samples(self, to);
            xbox_SoundSeek(v, sound_handles(self, v), samples);
        }
    } else {
        M32(self + 0x150u) = to;
    }
    CALL0(sub_0036A34E, self);
    sound_return(result, 1);
}

/* ---- a stream ---- */

void sub_0036AA63(void)   /* a packet, or what a slot still takes of it: the bytes */
{
    const uint32_t self = g_ecx, slot = sound_argument(0), packet = sound_argument(1);
    uint32_t entry, data, left, most, done = 0;
    uint16_t v[3];
    int n, i;
    NATIVE_OR(sub_0036AA63_gen);
    entry = self + 0x90u + slot * 16u;
    data = M32(packet + 8u) + M32(packet + 0x20u);
    left = M32(packet + 0xCu) - M32(packet + 0x20u);
    most = sound_bytes(self, 0xFFFFu);
    n = sound_handles(self, v);
    while (done < left && M32(entry + 8u) < 16u) {
        const uint32_t samples = sound_samples(self, left - done < most ? left - done : most);
        const uint32_t bytes = sound_bytes(self, samples);
        const uint8_t *from;
        if (!samples) break;
        from = sound_data(data + done, bytes);
        for (i = 0; from && i < n; i++)
            xbox_SoundPacket(v[i], (int)slot, from + (uint32_t)i * sound_pair_bytes(self), samples);
        done += bytes;
        M32(entry + 0xCu) += bytes;
        M32(entry + 8u) += 1u;
    }
    if (done >= left) CALL2(sub_0036743B, 0, entry, packet);   /* all of it is in: with the slot's */
    else M32(packet + 0x20u) += done;
    sound_return(done, 2);
}

void sub_0036ABC4(void)   /* a slot is ready to be played */
{
    const uint32_t self = g_ecx, slot = sound_argument(0);
    uint32_t before;
    uint16_t v[3];
    NATIVE_OR(sub_0036ABC4_gen);
    M8(M32(self + V_NOTIFIER) + slot * 16u + 0xFu) = 0x80u;
    xbox_SoundCommit(v, sound_handles(self, v), (int)slot);
    before = M32(self + 0x19Cu);
    M32(self + 0x19Cu) = before + 1u;
    if (!before) M32(self + 0x198u) = slot;
    if (!(M8(M32(self + V_BUFFER) + 0xBu) & 0x40u)) VIRTUAL(self, 0x18u, 4, 2u, 0, 0, 0);
    sound_start(self, 0);
    CALL1(sub_00368E56, self, sound_flags(self) & ~0x400u);
    sound_return(0, 1);
}

void sub_0036AFA4(void)   /* a slot is empty: its packets are the title's again */
{
    const uint32_t self = g_ecx, slot = sound_argument(0), status = sound_argument(1);
    const uint32_t entry = self + 0x90u + slot * 16u;
    uint32_t held;
    uint16_t v[3];
    int n, i;
    NATIVE_OR(sub_0036AFA4_gen);
    held = sound_raise();
    if (M32(entry + 8u)) {
        n = sound_handles(self, v);
        for (i = 0; i < n; i++) xbox_SoundDrop(v[i], (int)slot);
        CALL2(sub_0036AED7, self, entry, status);
        M32(entry + 0xCu) = 0;
        M32(entry + 8u) = 0;
        M32(self + 0x19Cu) -= 1u;
        M32(self + 0x198u) = (M32(self + 0x198u) - 1u) & 1u;
    }
    sound_lower(held);
    sound_return(0, 2);
}

/* The two that come round for every voice in every frame. */
void sub_003695EC(void)   /* its volumes */
{
    const uint32_t self = g_ecx;
    uint32_t held;
    NATIVE_OR(sub_003695EC_gen);
    held = sound_raise();
    if (sound_flags(self) & VF_ALLOCATED) sound_set_volumes(self);
    sound_lower(held);
    sound_return(0, 0);
}

void sub_00369295(void)   /* its place, in bytes */
{
    const uint32_t self = g_ecx;
    uint32_t held, bytes = 0;
    NATIVE_OR(sub_00369295_gen);
    held = sound_raise();
    if (sound_flags(self) & VF_ALLOCATED)
        bytes = sound_bytes(self, xbox_SoundPosition(M16(self + V_HANDLES)));
    sound_lower(held);
    sound_return(bytes, 0);
}
