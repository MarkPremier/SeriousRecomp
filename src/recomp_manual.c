/* Serious Sam manual dispatch and runtime diagnostics. */
#include <stdio.h>
#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <xbox/xboxrecomp.h>
#include "pc_controls.h"
#include "pc_view.h"
#include "pc_cheats.h"

extern void sub_0007CF20_gen(void);
extern void sub_0004C580_gen(void);
extern void sub_000779D0_gen(void);
extern void sub_001E6F00_gen(void);
extern void sub_0007D770_gen(void);
extern void sub_000CA160(void);
void sub_0007CF20(void) { pc_cheats_player(sub_0007CF20_gen, sub_000CA160); }
void sub_0004C580(void) { pc_cheats_damage(sub_0004C580_gen); }
void sub_000779D0(void) { pc_cheats_receive_damage(sub_000779D0_gen); }
void sub_001E6F00(void) { pc_cheats_timer(sub_001E6F00_gen); }
void sub_0007D770(void) { pc_cheats_native_tick(sub_0007D770_gen); }

extern RECOMP_TLS uint32_t g_esp;
extern ptrdiff_t g_xbox_mem_offset;
extern void sub_001A6FF0_gen(void);
extern void sub_0019F1E0_gen(void);
extern void sub_0019D980(void);
extern void sub_0019D880(void);
extern void sub_002B7552(void);
extern void sub_002B78DF(void);
extern void sub_0019D290(void);
extern RECOMP_TLS uint32_t g_fs_base;
extern void sub_0019F5E0_gen(void);
extern void sub_00367844_gen(void);
extern void sub_003098A0_gen(void);
extern void sub_00309700(void);
extern void sub_003041E0_gen(void);
extern void sub_00030710_gen(void);
extern void sub_00030D00_gen(void);
extern void sub_00070810_gen(void);
extern void sub_0007DBC0_gen(void);
extern void sub_0002B6BE_gen(void);
extern void sub_0002A089_gen(void);
extern void sub_001D1C00_gen(void);
extern RECOMP_TLS uint32_t g_eax, g_ecx, g_edx, g_ebx, g_esi, g_edi;
extern RECOMP_TLS uint32_t g_ebp, g_seh_ebp;

#define GUEST32(va) (*(uint32_t *)((uintptr_t)g_xbox_mem_offset + (uint32_t)(va)))

/* The engine swap and the video / loading-screen presenter wait here for the
 * emulated 59.94 Hz blank. The window's own present paces them instead, with
 * VSync on as with it off: with both, a menu frame waited for two clocks that
 * know nothing of each other (36 fps on a 144 Hz screen, half rate on a 60 Hz
 * one such as the Steam Deck's; issue #7). Decoder timing remains driven by
 * its own clock, and full-screen video has a separate presentation cap. Other
 * waits retain the original routine. */
void sub_003041E0(void)
{
    uint32_t caller = GUEST32(g_esp);
    if (caller == 0x001A95B8u || caller == 0x001DA528u) pc_controls_frame();
    if (caller == 0x001A95B8u || caller == 0x001DA528u) {
        g_eax = 0; /* STATUS_SUCCESS, as the completed wait would return. */
        g_esp += 4;
        return;
    }
    sub_003041E0_gen();
}

void sub_00030710(void)
{
    sub_00030710_gen();
    pc_controls_build_menu();
}

void sub_00030D00(void)
{
    sub_00030D00_gen();
    pc_controls_options_layout();
}

/* The controller's Advanced Controls page (0x46CA.. rows): built, opened,
 * left with its choices kept, and "default settings" answered with yes. */
void sub_00015D20(void)
{
    uint32_t screen = g_ecx;
    sub_00015D20_gen();
    pc_controls_advanced_build(screen);
}

void sub_00015B80(void)
{
    pc_controls_advanced_show();
    sub_00015B80_gen();
}

void sub_00015C60(void)
{
    sub_00015C60_gen();
    pc_controls_advanced_keep();
}

void sub_00015B40(void)
{
    sub_00015B40_gen();
    pc_controls_advanced_defaults();
}

void sub_00070810(void)
{
    pc_controls_look_speed(GUEST32(g_esp + 4));
    int injected = pc_controls_input_begin(GUEST32(g_esp + 4));
    sub_00070810_gen();
    if (injected) pc_controls_input_end();
}

/* The player (ECX) carries out a tick's action (the argument). */
void sub_0007DBC0(void)
{
    uint32_t action = GUEST32(g_esp + 4), angles[6];
    uint32_t buttons = GUEST32(action + 0x24);
    int replaced = pc_controls_action_begin(g_ecx, action, angles);
    GUEST32(action + 0x24) = pc_controls_action_buttons(g_ecx, buttons);
    sub_0007DBC0_gen();
    GUEST32(action + 0x24) = buttons;
    if (replaced) for (int i = 0; i < 6; ++i) GUEST32(action + 0xC + i * 4) = angles[i];
}

/* Paused gameplay can present without entering either vblank wait. Refresh
 * menu input/capture at the menu renderer itself as well as the presenters. */
void sub_0002B6BE(void)
{
    pc_controls_menu_drawn();
    pc_controls_frame();
    sub_0002B6BE_gen();
}

/* Footer labels normally pass zero for the selected-text wave. Reuse Sam's
 * own glyph animation for the hovered shortcut without giving it focus or
 * moving the selected profile. Both footer renderer branches keep `this`
 * at EBP-0x50; only their calls may change this seventh text-draw argument. */
void sub_0002A089(void)
{
    uint32_t caller = GUEST32(g_esp);
    uint32_t argument = g_esp + 0x1C, saved = GUEST32(argument);
    if ((caller == 0x0001CCC1u || caller == 0x0001CE15u) && g_ebp >= 0x10050u &&
        g_ebp < 0x08000000u && pc_controls_shortcut_hovered(GUEST32(g_ebp - 0x50)))
        GUEST32(argument) = 0x3F800000u;
    sub_0002A089_gen();
    GUEST32(argument) = saved;
}

/* Widescreen (Hor+). CPerspectiveProjection3D::Prepare builds the view's
 * perspective ratios and its clip planes from the horizontal field of view
 * (+0x184, degrees) and derives the vertical one through the pixel aspect
 * ratio (+0x64). Widening the first by the wide factor (through its tangent)
 * and narrowing the second by the same keeps the vertical view, and the
 * engine then culls to the wider view too -- a view widened only on the GPU
 * would leave the new edges empty. The picture comes out squeezed into
 * 640x480 and the wider render targets stretch it back
 * (nv2a_gpu_set_wide_title_fov). Only full-screen views: the screen box at
 * +0x54..+0x60 rules out shadow maps and split screens. Both fields are put
 * back, so the game's own FOV logic (zoom, weapon models) is untouched. */
#define PROJECTION_ASPECT     0x64u
#define PROJECTION_SCREEN_MIN 0x54u
#define PROJECTION_SCREEN_MAX 0x5Cu
#define PROJECTION_FOV        0x184u
#define PROJECTION_MIP_RATIO  0x188u
#define PROJECTION_X_RATIO    0x18Cu
#define GUESTF(va) (*(float *)((uintptr_t)g_xbox_mem_offset + (uint32_t)(va)))
/* The 2D of a page over the green backdrop (pc_controls_page_sides) on a wide
 * screen: x from -sides to 640 + sides is on it.
 * sub_001A5D00 draws a picture into a box of a drawport (this): picture, box,
 * colour, blend. sub_001A5080 does with the part of the picture to use and
 * the four corners' colours as well. */
extern void sub_001A5D00_gen(void);
extern void sub_001A5080(void);
extern int pc_controls_page_sides(void);
#define PICTURE_BACKDROP 0x0047019Cu
#define PICTURE_NETRICSA 0x0047FEF0u   /* the same picture, NETRICSA's */
#define PICTURE_BAR      0x004701CCu   /* behind the title, up to the right edge */
#define PICTURE_DIGITS   0x0047034Cu   /* the strips of digits that slide by, 1:1 */
#define PICTURE_BOMB_STAR 0x0047022Cu  /* behind the bomb by the title */
#define PICTURE_BOMB_GLOW 0x00470244u
static int backdrop_sides;             /* of the page's last backdrop */

static void picture_part(uint32_t drawport, uint32_t picture, const int32_t box[4], const int32_t part[4], uint32_t colour, uint32_t blend)
{
    const uint32_t esp = g_esp, ebx = g_ebx, esi = g_esi, edi = g_edi, ebp = g_ebp, seh = g_seh_ebp;
    const uint32_t width = GUEST32(drawport + 0x10);
    const uint32_t boxes = g_esp - 32;
    int i;
    for (i = 0; i < 4; i++) {
        GUEST32(boxes + 4 * i) = (uint32_t)box[i];
        GUEST32(boxes + 16 + 4 * i) = (uint32_t)part[i];
    }
    const uint32_t argument[9] = {0, picture, boxes, boxes + 16, colour, colour, colour, colour, blend};
    g_esp = boxes - sizeof argument;
    for (i = 0; i < 9; i++) GUEST32(g_esp + 4 * i) = argument[i];
    GUEST32(drawport + 0x10) = width + 4096;      /* it leaves out what begins past the right edge */
    g_ecx = drawport;
    sub_001A5080();
    GUEST32(drawport + 0x10) = width;
    g_esp = esp; g_ebx = ebx; g_esi = esi; g_edi = edi; g_ebp = ebp; g_seh_ebp = seh;
}

void sub_001A5D00(void)
{
    const uint32_t drawport = g_ecx, picture = GUEST32(g_esp + 4), at = GUEST32(g_esp + 8);
    const uint32_t colour = GUEST32(g_esp + 12), blend = GUEST32(g_esp + 16);
    const int32_t left = (int32_t)GUEST32(at), top = (int32_t)GUEST32(at + 4);
    const int32_t right = (int32_t)GUEST32(at + 8), bottom = (int32_t)GUEST32(at + 12);
    const uint32_t data = GUEST32(picture + 0x14);
    const int32_t wide = data ? (int32_t)GUEST32(data + 0x20) : 0, high = data ? (int32_t)GUEST32(data + 0x24) : 0;
    if (pc_view_hides(picture)) { g_eax = 0; g_esp += 20; return; }
    const int backdrop = picture == PICTURE_BACKDROP || picture == PICTURE_NETRICSA;
    if (backdrop && left <= 0 && right >= 640) backdrop_sides = pc_controls_page_sides();
    else if (backdrop || (picture != PICTURE_BAR && picture != PICTURE_DIGITS)) { sub_001A5D00_gen(); return; }
    const int32_t sides = backdrop_sides;
    if (sides <= 0 || wide <= 0) { sub_001A5D00_gen(); return; }
    if (backdrop) {
        /* Mirrored to the sides, from a little inside its dark rim (which also
         * keeps the middle from counting as edge to edge, and so filling the
         * screen by itself). */
        const int32_t rim = 14, u = rim * wide / 640, reach = (rim + sides) * wide / 640;
        const int32_t middle[4] = {rim, top, 640 - rim, bottom}, middle_part[4] = {u, 0, wide - u, high};
        const int32_t before[4] = {-sides, top, rim, bottom}, before_part[4] = {u + reach, 0, u, high};
        const int32_t after[4] = {640 - rim, top, 640 + sides, bottom}, after_part[4] = {wide - u, 0, wide - u - reach, high};
        picture_part(drawport, picture, before, before_part, colour, blend);
        picture_part(drawport, picture, middle, middle_part, colour, blend);
        picture_part(drawport, picture, after, after_part, colour, blend);
    } else if (picture == PICTURE_BAR) {
        const int32_t box[4] = {left, top, right >= 640 ? right + sides : right, bottom}, part[4] = {0, 0, wide, high};
        picture_part(drawport, picture, box, part, colour, blend);
    } else {
        /* It repeats, so one piece does for all of the screen. */
        const int32_t box[4] = {-sides, top, 640 + sides, bottom}, part[4] = {-sides - left, 0, 640 + sides - left, high};
        picture_part(drawport, picture, box, part, colour, blend);
    }
    g_eax = 0;
    g_esp += 20;                                  /* thiscall, 4 arguments */
}

/* A picture about a point: drawport, picture, x, y, ... (cdecl). The bomb by
 * the title slides in with its page, a model in a box that the game cuts at
 * its 4:3 edge; on a wide screen the glow it hides showed there alone. Both
 * pictures wait for the bomb, which is half in at the edge. */
extern void sub_00028661_gen(void);
void sub_00028661(void)
{
    const uint32_t picture = GUEST32(g_esp + 8);
    if (backdrop_sides > 0 && (picture == PICTURE_BOMB_STAR || picture == PICTURE_BOMB_GLOW) && GUESTF(g_esp + 12) < 0.0f) {
        g_eax = 0;
        g_esp += 4;
        return;
    }
    sub_00028661_gen();
}

/* Fill: drawport (this), x, y, width, height, colour. An opaque one clears a
 * box of the screen, stretched with it. The black to both sides of the sniper's
 * scope (sub_00175350) thus stayed at a wide screen's edges, with the level to
 * be seen between it and the scope, which is in the middle 4:3: it goes on to
 * the scope. */
#define SCOPE_LEFT  0x001754AFu
#define SCOPE_RIGHT 0x001754E0u
extern void sub_001A3590_gen(void);
void sub_001A3590(void)
{
    const uint32_t caller = GUEST32(g_esp);
    const float wide = pc_controls_view_wide();
    if ((caller == SCOPE_LEFT || caller == SCOPE_RIGHT) && wide > 1.001f &&
            GUEST32(g_ecx + 8) == 0 && GUEST32(g_ecx + 0x10) == 640) {
        int32_t left = (int32_t)GUEST32(g_esp + 4), right = left + (int32_t)GUEST32(g_esp + 12);
        if (caller == SCOPE_LEFT) right = (int32_t)ceilf(320 + (float)(right - 320) / wide);
        else left = (int32_t)floorf(320 + (float)(left - 320) / wide), right = 640;
        GUEST32(g_esp + 4) = (uint32_t)left;
        GUEST32(g_esp + 12) = (uint32_t)(right - left);
    }
    sub_001A3590_gen();
}

/* Where a menu entry is across the page, as it slides in or away. It starts
 * 640 to the left or the right of its place (sub_0001AFBA, types 2 and 3),
 * just off a 4:3 screen; a wide one showed it standing at the edges. There it
 * starts as much further out as the screen is wider. */
#define GADGET_X      0x14u
#define GADGET_FROM_X 0x28u
extern void sub_0001ACF9_gen(void);
void sub_0001ACF9(void)
{
    const uint32_t from = g_ecx + GADGET_FROM_X;
    const float start = GUESTF(from), away = start - GUESTF(g_ecx + GADGET_X), wide = pc_controls_view_wide();
    if (wide <= 1.001f || fabsf(fabsf(away) - 640.0f) > 0.01f) { sub_0001ACF9_gen(); return; }
    GUESTF(from) = start + away * (wide - 1.0f);
    sub_0001ACF9_gen();
    GUESTF(from) = start;
}

static void prepare_view(void)
{
    uint32_t self = g_ecx;
    float wide = pc_controls_view_wide();
    float width = GUESTF(self + PROJECTION_SCREEN_MAX) - GUESTF(self + PROJECTION_SCREEN_MIN);
    float height = GUESTF(self + PROJECTION_SCREEN_MAX + 4) - GUESTF(self + PROJECTION_SCREEN_MIN + 4);
    float fov = GUESTF(self + PROJECTION_FOV), aspect = GUESTF(self + PROJECTION_ASPECT);
    if (wide <= 1.001f || width < 600.0f || height < 450.0f || fov <= 0.0f || fov >= 179.0f) {
        sub_001D1C00_gen();
        return;
    }
    double half = fov * 0.5 * 3.14159265358979323846 / 180.0;
    GUESTF(self + PROJECTION_FOV) = (float)(2.0 * atan(tan(half) * wide) * 180.0 / 3.14159265358979323846);
    GUESTF(self + PROJECTION_ASPECT) = aspect / wide;
    sub_001D1C00_gen();
    GUESTF(self + PROJECTION_FOV) = fov;
    GUESTF(self + PROJECTION_ASPECT) = aspect;
    /* Prepare also caches the mip ratio (+0x188, width / (x ratio * 640)) that
     * picks every model's level of detail and distance fade. From the widened
     * x ratio it came out `wide` times too large, as if everything were that
     * much further away: palms dropped their trunks and faded out close up.
     * Hor+ keeps the vertical scale, so detail keeps the 4:3 figure. Only the
     * main branch writes it; check it is this call's value before scaling. */
    float ratio = GUESTF(self + PROJECTION_X_RATIO), mip = GUESTF(self + PROJECTION_MIP_RATIO);
    if (ratio != 0.0f && fabsf(mip * ratio * 640.0f - width) <= fabsf(width) * 1e-4f)
        GUESTF(self + PROJECTION_MIP_RATIO) = mip / wide;
}

void sub_001D1C00(void)
{
    const uint32_t at = g_ecx + PROJECTION_FOV;
    const float own = GUESTF(at), chosen = pc_view_fov(own);
    if (chosen == own) { prepare_view(); return; }
    GUESTF(at) = chosen;
    prepare_view();
    GUESTF(at) = own;
}

/* XDK 4928's idle-voice notifier looks up the owner at DirectSound +0x328.
 * The asynchronous APU can report a voice after its owner was released; the
 * original then calls Unlink with this=0. There is no live voice to unlink in
 * that case. This is the same condition encountered in Turok, using Sam's own
 * notifier and layout (Turok's owner table is at a different offset). */
extern MCPXAPUState *g_apu_state;
extern int mcpx_apu_voice_idle_begin(MCPXAPUState *d, uint32_t voice);
extern void mcpx_apu_voice_idle_end(MCPXAPUState *d, uint32_t voice);

void sub_00367844(void)
{
    uint32_t handle = GUEST32(g_esp + 4);
    if (handle < 256 && !GUEST32(g_ecx + 0x328 + handle * 4)) {
        g_esp += 8; /* ret 4 */
        return;
    }
    /* The owner can still be live after its voice was stopped and restarted.
     * Reject that stale completion, holding the voice stable through Unlink.
     * Keep the original bounds handling and the no-APU path unchanged. */
    int guarded = handle < 256 && g_apu_state != NULL;
    if (guarded && !mcpx_apu_voice_idle_begin(g_apu_state, handle)) {
        g_esp += 8;
        return;
    }
    sub_00367844_gen();
    if (guarded) mcpx_apu_voice_idle_end(g_apu_state, handle);
}

/* DirectSound's DPC work (sub_00367741) calls vtable +0x14 on every voice
 * queued on its lists: +0x728/+0x730/+0x738 (node at object +0x4C) and the
 * pending list +0x740 (node at +0x54, linked by sub_00368B2C). Twice a queued
 * object carried 0x3BCCE8 -- the shared base vtable its destructor restores --
 * and +0x14 there is a stdcall COM method, which took the caller's saved EDI
 * for `this` and faulted (eax=FE0001B4, return 0x003677B3). The asynchronous
 * APU reports voices later than the console's did, so a voice can be queued
 * once its owner is being torn down; such an owner has no work to do.
 * Unlink dead objects first, at the DPC's own level, and log who queued one. */
#define DSOUND_VOICE_LISTS   0x728u
#define DSOUND_PENDING       0x740u
#define DSOUND_BASE_VTABLE   0x003BCCE8u
#define VOICE_BASE_VTABLE    0x003BCDB8u
extern void sub_00367741_gen(void);
extern void sub_00368B2C_gen(void);
/* Ordinary RAM, or the contiguous window at 0x80000000 where DirectSound
 * keeps its voices (both map the same 128 MB). */
static int guest_ptr(uint32_t va, uint32_t bytes)
{
    uint32_t ram = va & 0x7FFFFFFFu;
    return (va < 0x08000000u || (va >= 0x80000000u && va < 0x88000000u)) &&
           ram >= 0x10000u && ram <= 0x08000000u - bytes;
}

static int dsound_dead(uint32_t object)
{
    uint32_t vtable;
    if (!guest_ptr(object, 0x60)) return 1;
    vtable = GUEST32(object);
    return vtable == DSOUND_BASE_VTABLE || vtable == VOICE_BASE_VTABLE || !guest_ptr(vtable, 0x18);
}

static void dsound_drop_dead(uint32_t head, uint32_t node_offset)
{
    static unsigned dropped;
    uint32_t node = GUEST32(head);
    for (unsigned guard = 0; node != head && guard < 4096; ++guard) {
        uint32_t next = GUEST32(node);
        if (!guest_ptr(node, 8)) return; /* leave a broken list to the original */
        if (dsound_dead(node - node_offset)) {
            uint32_t prev = GUEST32(node + 4);
            GUEST32(prev) = next;
            GUEST32(next + 4) = prev;
            GUEST32(node) = node;
            GUEST32(node + 4) = node;
            if (++dropped <= 8 || !(dropped & 255u))
                fprintf(stderr, "[DSOUND] dropped queued work for a released voice %08X (vtable %08X, %u time(s))\n",
                        node - node_offset, GUEST32(node - node_offset), dropped);
        }
        node = next;
    }
}

void sub_00367741(void)
{
    uint32_t dsound = g_ecx;
    if (guest_ptr(dsound, 0x800)) {
        for (uint32_t list = 0; list < 3; ++list)
            dsound_drop_dead(dsound + DSOUND_VOICE_LISTS + list * 8, 0x4C);
        dsound_drop_dead(dsound + DSOUND_PENDING, 0x54);
    }
    g_ecx = dsound;
    sub_00367741_gen();
}

void sub_00368B2C(void)
{
    static unsigned logged;
    if (dsound_dead(g_ecx) && logged++ < 8)
        fprintf(stderr, "[DSOUND] released voice %08X (vtable %08X) queued from 0x%08X\n",
                g_ecx, guest_ptr(g_ecx, 4) ? GUEST32(g_ecx) : 0, GUEST32(g_esp));
    sub_00368B2C_gen();
}

/* Writable CTFileStream pages normally enter the two-page flush window through
 * the engine's access-violation handler. Guest RAM is already committed here,
 * so that window stays empty. Publish every used page through the original
 * WritePage routine before Close releases the buffer and FILE. Read streams
 * (+0x5C != 0) and archive streams (no FILE at +0x50) are never written. */
void sub_0019F5E0(void)
{
    uint32_t stream = g_ecx;
    if (getenv("RECOMP_STREAM_PREFETCH") && stream >= 0x10000 &&
        stream < 0x08000000 - 0x60 && GUEST32(stream + 0x50) &&
        !GUEST32(stream + 0x5C)) {
        uint32_t base = GUEST32(stream + 0xC);
        uint32_t end = GUEST32(stream + 0x14);
        uint32_t high = GUEST32(stream + 0x1C);
        uint32_t limit = GUEST32(stream + 0x10);
        uint32_t page_size = GUEST32(0x004A1AD0);
        if (high > end) end = high;
        if (page_size && base >= 0x10000 && end >= base && end <= limit &&
            end <= 0x08000000) {
            uint32_t saved[] = {g_eax, g_ecx, g_edx, g_ebx, g_esi, g_edi,
                                g_esp, g_ebp, g_seh_ebp};
            uint32_t pages = (end - base + page_size - 1) / page_size;
            fprintf(stderr, "[STREAM] flush %u page(s), stream=%08X bytes=%u\n",
                    pages, stream, end - base);
            for (uint32_t page = 0; page < pages; ++page) {
                g_ecx = stream;
                g_esp = saved[6] - 8;
                GUEST32(g_esp) = 0;
                GUEST32(g_esp + 4) = page;
                sub_0019D880();
            }
            g_eax = saved[0]; g_ecx = saved[1]; g_edx = saved[2];
            g_ebx = saved[3]; g_esi = saved[4]; g_edi = saved[5];
            g_esp = saved[6]; g_ebp = saved[7]; g_seh_ebp = saved[8];
        }
    }
    sub_0019F5E0_gen();
}

/* XDK 4928 BlockOnTime can wait for an already-issued fence still in the
 * CPU's pending pushbuffer while the movie worker and asset loader run on
 * separate host cores. Submit that pending work through the title's own
 * KickOff before blocking. Completion still comes from the executor's real
 * semaphore release; never advance the fence value here. */
extern int native_d3d_block(uint32_t time), native_d3d_kick(void), native_d3d_without_chip(void);
void sub_003098A0(void)
{
    if (native_d3d_block(GUEST32(g_esp + 4))) { g_esp += 12; return; }   /* native_d3d.c */
    uint32_t device = GUEST32(0x00313C48);
    uint32_t requested = GUEST32(g_esp + 4);
    if (device >= 0x10000 && device + 0x23C4 < 0x08000000 &&
        !(GUEST32(device + 8) & 4) &&
        requested != GUEST32(device + 0x30) &&
        (GUEST32(device + 0x30) - requested) <
            (GUEST32(device + 0x30) - GUEST32(GUEST32(device + 0x34))) &&
        GUEST32(device) != GUEST32(device + 0x2C)) {
        uint32_t saved[] = {g_eax, g_ecx, g_edx, g_ebx, g_esi, g_edi,
                            g_esp, g_ebp, g_seh_ebp};
        g_ecx = device;
        g_esp -= 4;
        GUEST32(g_esp) = 0;
        sub_00309700();
        g_eax = saved[0]; g_ecx = saved[1]; g_edx = saved[2];
        g_ebx = saved[3]; g_esi = saved[4]; g_edi = saved[5];
        g_esp = saved[6]; g_ebp = saved[7]; g_seh_ebp = saved[8];
    }
    sub_003098A0_gen();
}

/* XDK 4928 KickOff (this = device in ECX) with the write-combine flush left
 * out. The original sets PFB 0x100410 bit 16 and spins until the GPU clears
 * it; here only the executor's busy-bit ack clears it, once per pass of the
 * pushbuffer walk, so every kick waited out a walk -- half the game thread's
 * time in torch-lit rooms. Host stores are already coherent, and the bit
 * reads clear after either way. Everything else is the original, in order:
 * the PUT publish (and the copy at +0x2C), the 0x313C4C wait loop, and the
 * early-device branch. */
#define KICK_FLAGS     0x08u
#define KICK_PUT       0x2Cu
#define KICK_REGISTERS 0x23BCu
extern void sub_00304F90(void);
void sub_00309700(void)
{
    uint32_t device = g_ecx;
    if (native_d3d_kick()) { g_esp += 4; return; }
    uint32_t put = (GUEST32(device + KICK_FLAGS) & 4) ? GUEST32(device + 0x35C) : GUEST32(device);
    GUEST32(device + KICK_PUT) = put;
    if (!(GUEST32(device + KICK_FLAGS) & 0x2000)) {
        GUEST32(GUEST32(device + KICK_REGISTERS) + 0x40) = put & 0x0FFFFFFFu;
        g_edx = put & 0x0FFFFFFFu;
        g_eax = GUEST32(0x00313C4C);
        if (g_eax) {
            do {
                g_esp -= 4;
                GUEST32(g_esp) = 0x00309775u;
                sub_00304F90();
            } while (g_eax);
            g_eax = device;
            GUEST32(device + KICK_FLAGS) |= 0x2000;
        }
    } else {
        /* Flag 0x2000 set: PUT and GET go to the block at 0x313C00 instead. */
        uint32_t registers = 0x00313C00u, start = GUEST32(device) & 0x0FFFFFFFu;
        GUEST32(device + KICK_REGISTERS) = registers;
        GUEST32(registers + 0x40) = start;
        GUEST32(registers + 0x44) = start;
        GUEST32(GUEST32(device + 0x34)) = GUEST32(device + 0x30) - 2;
        GUEST32(device + 0x257C) = GUEST32(device + 0x2C10);
        GUEST32(device + 0x2BD8) = GUEST32(device + 0x40);
        g_eax = device;
        g_edx = GUEST32(device + 0x40);
    }
    g_ecx = device;
    g_esp += 4; /* ret */
}

/* The write-combine flush by itself, before the library reads what the chip
 * wrote. Without the chip there is nothing to flush and no register to ask. */
extern void sub_003096D0_gen(void);
void sub_003096D0(void)
{
    if (!native_d3d_without_chip()) { sub_003096D0_gen(); return; }
    g_esp += 4;
}

/* XDK 4928's vblank handler, reached once its dispatcher (sub_0030B510) has
 * seen PMC_INTR_0 bit 24 (PCRTC pending). It acknowledges PCRTC_INTR_0 and
 * spins until bit 24 drops, which hardware does on that write. Here both are
 * plain memory that only the executor's busy-bit ack clears, once a walk
 * pass, so the handler spun on the timer thread every blank (44% of it in
 * combat) and held DPCs and timers back. Drop the bit as the handler starts:
 * the dispatch check is behind it, and the loop then sees it clear. */
#define NV2A_PMC_INTR_0     0xFD000100u
#define NV2A_PMC_INTR_PCRTC 0x01000000u
extern void sub_0030B700_gen(void);
void sub_0030B700(void)
{
    GUEST32(NV2A_PMC_INTR_0) &= ~NV2A_PMC_INTR_PCRTC;
    sub_0030B700_gen();
}

/* Open_t reserves a lazy stream buffer; the console fills it through SEH page
 * faults. Committed guest RAM cannot fault here. Reuse the translated page-in
 * routine instead of reimplementing the engine's file/archive formats. */
void sub_0019F1E0(void)
{
    uint32_t stream = g_ecx, mode = GUEST32(g_esp + 8);
    if (getenv("RECOMP_STREAM_PREFETCH") && g_fs_base &&
        GUEST32(0x004A1AE4)) {
        uint32_t tls_vector = GUEST32(g_fs_base + 4);
        uint32_t tls_index = GUEST32(0x0047EF68);
        uint32_t tls = GUEST32(tls_vector + tls_index * 4);
        if (!GUEST32(tls + 0x10)) {
            uint32_t saved[] = {g_eax, g_ecx, g_edx, g_ebx, g_esi, g_edi,
                                g_esp, g_ebp, g_seh_ebp};
            g_esp -= 4;
            GUEST32(g_esp) = 0;
            sub_0019D290(); /* Enable the engine's stream context on this worker. */
            g_eax = saved[0]; g_ecx = saved[1]; g_edx = saved[2];
            g_ebx = saved[3]; g_esi = saved[4]; g_edi = saved[5];
            g_esp = saved[6]; g_ebp = saved[7]; g_seh_ebp = saved[8];
        }
    }
    sub_0019F1E0_gen();
    if ((mode == 1 || mode == 2) && getenv("RECOMP_STREAM_PREFETCH")) {
        uint32_t base = GUEST32(stream + 0xC), end = GUEST32(stream + 0x18);
        uint32_t page_size = GUEST32(0x004A1AD0);
        uint32_t saved[] = {g_eax, g_ecx, g_edx, g_ebx, g_esi, g_edi,
                            g_esp, g_ebp, g_seh_ebp};
        /* Append/update opens do not set a read end. Preserve the existing
         * bytes before a signature or an in-place edit is written into RAM. */
        if (mode == 2 && GUEST32(stream + 0x50)) {
            uint32_t file = GUEST32(stream + 0x50);
            g_esp = saved[6] - 16;
            GUEST32(g_esp) = 0;
            GUEST32(g_esp + 4) = file;
            GUEST32(g_esp + 8) = 0;
            GUEST32(g_esp + 12) = 2; /* SEEK_END */
            sub_002B7552();
            g_esp = saved[6] - 8;
            GUEST32(g_esp) = 0;
            GUEST32(g_esp + 4) = file;
            sub_002B78DF();
            if ((int32_t)g_eax >= 0 && g_eax <= 0x08000000 - base) {
                end = base + g_eax;
                GUEST32(stream + 0x1C) = end;
            }
        }
        if (page_size && base >= 0x10000 && end >= base && end < 0x08000000) {
            uint32_t count = (end - base + page_size - 1) / page_size;
            fprintf(stderr, "[STREAM] prefetch %u page(s), stream=%08X bytes=%u\n",
                    count, stream, end - base);
            for (uint32_t page = 0; page < count; page++) {
                g_ecx = stream;
                g_esp = saved[6] - 8;
                GUEST32(g_esp) = 0;
                GUEST32(g_esp + 4) = page;
                sub_0019D980();
            }
        }
        g_eax = saved[0]; g_ecx = saved[1]; g_edx = saved[2];
        g_ebx = saved[3]; g_esi = saved[4]; g_edi = saved[5];
        g_esp = saved[6]; g_ebp = saved[7]; g_seh_ebp = saved[8];
    }
}

/* Surface the game's fatal-error text before its guest CRT exit path runs. */
void sub_001A6FF0(void)
{
    const uint8_t *mem = (const uint8_t *)g_xbox_mem_offset;
    const uint32_t *args = (const uint32_t *)(mem + g_esp + 4);
    if (args[0] >= 0x10000 && args[0] < 0x08000000)
        fprintf(stderr, "[GAME FATAL] %.1024s; args=%08X %08X %08X %08X\n",
            (const char *)(mem + args[0]), args[1], args[2], args[3], args[4]);
    fflush(stderr);
    sub_001A6FF0_gen();
}

extern volatile uint32_t g_icall_trace[16];
extern volatile uint32_t g_icall_trace_idx;
extern volatile uint64_t g_icall_count;

typedef void (*recomp_func_t)(void);

recomp_func_t recomp_lookup_manual(uint32_t xbox_va)
{


    return pc_controls_dispatch(xbox_va);
}

void recomp_icall_fail_log(uint32_t va)
{
    fprintf(stderr, "[ICALL] Failed to resolve VA 0x%08X (total calls: %llu)\n",
            va, (unsigned long long)g_icall_count);


    fprintf(stderr, "  Recent ICALL targets:\n");
    for (int i = 0; i < 16; i++) {
        int idx = (g_icall_trace_idx - 16 + i) & 15;
        if (g_icall_trace[idx])
            fprintf(stderr, "    [%2d] 0x%08X\n", i, g_icall_trace[idx]);
    }
    fflush(stderr);
}

void recomp_icall_not_code_log(uint32_t va)
{
    enum { SLOTS = 16 };
    static uint32_t seen[SLOTS];
    static uint64_t hits[SLOTS];
    static int count;
    int i;

    for (i = 0; i < count; i++)
        if (seen[i] == va)
            break;
    if (i == count) {
        if (count == SLOTS)
            return;
        seen[count] = va;
        hits[count] = 0;
        count++;
    }
    hits[i]++;

    {
        uint64_t n = hits[i];
        while (n >= 10 && n % 10 == 0)
            n /= 10;
        if (n != 1)
            return;
    }
    fprintf(stderr, "[ICALL] target 0x%08X is not code -- skipped %llu time(s) "
                    "(null or wild function pointer, at call #%llu)\n",
            va, (unsigned long long)hits[i],
            (unsigned long long)g_icall_count);
    fflush(stderr);
}

/* Direct3D, native_d3d.c: defined there, listed here for the recompiler
 * (--exclude-manual), which then writes the game's own code of each as
 * sub_X_gen. */
#define NATIVE_D3D(addr)
NATIVE_D3D(00303F60)
NATIVE_D3D(00304530)
NATIVE_D3D(00304650)
NATIVE_D3D(00304920)
NATIVE_D3D(00304D50)
NATIVE_D3D(00304F90)
NATIVE_D3D(00304FD0)
NATIVE_D3D(00305070)
NATIVE_D3D(003050D0)
NATIVE_D3D(00305190)
NATIVE_D3D(00305330)
NATIVE_D3D(003056F0)
NATIVE_D3D(00305870)
NATIVE_D3D(003063B0)
NATIVE_D3D(003066B0)
NATIVE_D3D(003066F0)
NATIVE_D3D(00306730)
NATIVE_D3D(00306780)
NATIVE_D3D(003067F0)
NATIVE_D3D(00306830)
NATIVE_D3D(00306870)
NATIVE_D3D(003068D0)
NATIVE_D3D(00306940)
NATIVE_D3D(00306A40)
NATIVE_D3D(00306AA0)
NATIVE_D3D(00306AF0)
NATIVE_D3D(00306B50)
NATIVE_D3D(00306BC0)
NATIVE_D3D(00306C10)
NATIVE_D3D(00306D20)
NATIVE_D3D(00306D90)
NATIVE_D3D(00306DD0)
NATIVE_D3D(00307270)
NATIVE_D3D(003077C0)
NATIVE_D3D(00307850)
NATIVE_D3D(003078E0)
NATIVE_D3D(00307950)
NATIVE_D3D(00307980)
NATIVE_D3D(003079F0)
NATIVE_D3D(00307A60)
NATIVE_D3D(00307A80)
NATIVE_D3D(00307AA0)
NATIVE_D3D(00307B40)
NATIVE_D3D(00307BC0)
NATIVE_D3D(00307C10)
NATIVE_D3D(00308380)
NATIVE_D3D(003083E0)
NATIVE_D3D(00308570)
NATIVE_D3D(00308720)
NATIVE_D3D(00308980)
NATIVE_D3D(003097F0)
NATIVE_D3D(003099E0)
NATIVE_D3D(00309BB0)
NATIVE_D3D(00309BD0)
NATIVE_D3D(00309C50)
NATIVE_D3D(00309C90)
NATIVE_D3D(0030B0F0)
NATIVE_D3D(0030BFF3)
NATIVE_D3D(0030C056)
NATIVE_D3D(0030C26B)
NATIVE_D3D(0030C33A)
NATIVE_D3D(0030C435)
NATIVE_D3D(0030C468)
NATIVE_D3D(0030C57D)
NATIVE_D3D(0030C98F)
NATIVE_D3D(0030DF70)
NATIVE_D3D(003100F0)
NATIVE_D3D(00310250)
NATIVE_D3D(003102F0)
NATIVE_D3D(00311100)
NATIVE_D3D(00311310)
NATIVE_D3D(00311510)
NATIVE_D3D(003117E0)

/* The sound without the sound chip, native_dsound.c. */
NATIVE_D3D(003640C1)
NATIVE_D3D(003671EE)
NATIVE_D3D(00367358)
NATIVE_D3D(00367401)
NATIVE_D3D(00367574)
NATIVE_D3D(003676DE)
NATIVE_D3D(00367C31)
NATIVE_D3D(00367E54)
NATIVE_D3D(003680DC)
NATIVE_D3D(003685B5)
NATIVE_D3D(003686C8)
NATIVE_D3D(00368D78)
NATIVE_D3D(00368E56)
NATIVE_D3D(00368F3C)
NATIVE_D3D(00369041)
NATIVE_D3D(0036919F)
NATIVE_D3D(00369295)
NATIVE_D3D(003693AF)
NATIVE_D3D(0036952B)
NATIVE_D3D(003695EC)
NATIVE_D3D(00369684)
NATIVE_D3D(00369802)
NATIVE_D3D(00369A09)
NATIVE_D3D(00369CBF)
NATIVE_D3D(00369E00)
NATIVE_D3D(0036A294)
NATIVE_D3D(0036A2FC)
NATIVE_D3D(0036A57B)
NATIVE_D3D(0036AA63)
NATIVE_D3D(0036ABC4)
NATIVE_D3D(0036AFA4)
/* The controllers without the USB bus, native_input.c. */
NATIVE_D3D(003A498F)
NATIVE_D3D(003A4994)
NATIVE_D3D(003A49B6)
NATIVE_D3D(003A4A85)
NATIVE_D3D(003A4ADB)
NATIVE_D3D(003A4AE7)

#include <stdlib.h>

void recomp_unimpl(const char *text, uint32_t va)
{
    static int printed;
    const char *trap = getenv("RECOMP_UNIMPL_TRAP");
    int stop = trap && *trap && *trap != '0';

    if (printed < 50 || stop) {
        printed++;
        fprintf(stderr,
                "[UNIMPL] untranslated instruction REACHED: `%s` at 0x%08X"
                " (a no-op; set RECOMP_UNIMPL_TRAP=1 to stop here)\n",
                text, va);
        fflush(stderr);
    }
    if (stop) abort();
}
