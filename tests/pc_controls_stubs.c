/* Unrelated PC-menu integration for the existing focused wrapper regressions. */
#include <stdint.h>
#include <xbox/xboxrecomp.h>
extern RECOMP_TLS uint32_t g_esp;
unsigned pc_frame_calls,pc_menu_draw_calls;
uint32_t pc_hovered_shortcut,pc_text_effect;
unsigned pc_text_calls;
int pc_controls_shortcut_hovered(uint32_t gadget) {return gadget && gadget==pc_hovered_shortcut;}
void sub_0002A089_gen(void) {
    extern ptrdiff_t g_xbox_mem_offset;
    ++pc_text_calls;
    pc_text_effect=*(uint32_t *)((uintptr_t)g_xbox_mem_offset+g_esp+0x1C);
    g_esp+=4;
}
float pc_view_fov(float fov) {return fov;}
int pc_view_hides(uint32_t picture) {(void)picture;return 0;}
void pc_controls_build_menu(void) {}
void pc_controls_options_layout(void) {}
void pc_controls_advanced_build(uint32_t screen) {(void)screen;}
void pc_controls_advanced_show(void) {}
void pc_controls_advanced_keep(void) {}
void pc_controls_advanced_defaults(void) {}
void pc_controls_look_speed(uint32_t profile) {(void)profile;}
void sub_00015D20_gen(void) {}
void sub_00015B80_gen(void) {}
void sub_00015C60_gen(void) {}
void sub_00015B40_gen(void) {}
void pc_controls_frame(void) {++pc_frame_calls;}
void pc_controls_movie_frame(void) {}
void pc_controls_menu_drawn(void) {}
int pc_controls_input_begin(uint32_t profile) {(void)profile;return 0;}
void pc_controls_input_end(void) {}
uint32_t pc_controls_action_buttons(uint32_t player,uint32_t buttons) {(void)player;return buttons;}
int pc_controls_action_begin(uint32_t player,uint32_t action,uint32_t saved[6]) {(void)player;(void)action;(void)saved;return 0;}
void (*pc_controls_dispatch(uint32_t address))(void) {(void)address;return 0;}
void sub_00030710_gen(void) {}
void sub_00030D00_gen(void) {}
void sub_00070810_gen(void) {}
void sub_0007DBC0_gen(void) {}
void sub_0002B6BE_gen(void) {++pc_menu_draw_calls;g_esp+=4;}
float pc_controls_view_wide(void) {return 1.0f;}
void sub_001D1C00_gen(void) {}
int pc_controls_page_sides(void) {return 0;}
void sub_001A5D00_gen(void) {}
void sub_00028661_gen(void) {}
void sub_0001ACF9_gen(void) {}
void sub_001A3590_gen(void) {}
void sub_001A5080(void) {}
void pc_cheats_player(void (*original)(void), void (*grant)(void)) {(void)grant;original();}
void pc_cheats_damage(void (*original)(void)) {original();}
void pc_cheats_receive_damage(void (*original)(void)) {original();}
void pc_cheats_timer(void (*original)(void)) {original();}
void pc_cheats_native_tick(void (*original)(void)) {original();}
void sub_0007CF20_gen(void) {}
void sub_0004C580_gen(void) {}
void sub_000779D0_gen(void) {}
void sub_001E6F00_gen(void) {}
void sub_0007D770_gen(void) {}
void sub_000CA160(void) {}

/* Idle-handler handoff, separate from the real VP regression fixture. */
typedef struct MCPXAPUState MCPXAPUState;
MCPXAPUState *g_apu_state;
int pc_idle_allowed = 1;
unsigned pc_idle_checks, pc_idle_held;
int mcpx_apu_voice_idle_begin(MCPXAPUState *d, uint32_t voice) {
    (void)d; (void)voice;
    ++pc_idle_checks;
    if (!pc_idle_allowed) return 0;
    ++pc_idle_held;
    return 1;
}
void mcpx_apu_voice_idle_end(MCPXAPUState *d, uint32_t voice) {
    (void)d; (void)voice;
    --pc_idle_held;
}
