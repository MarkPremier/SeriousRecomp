/*
 * native_input.c -- controllers without the USB bus.
 *
 * The game polls gamepads through six XAPI functions, which on the console
 * end in a USB host controller's lists. Here they ask the toolkit's reader of
 * host pads (native_pads.h). The game asks for no other device and never for
 * vibration. RECOMP_NATIVE_USB=0: the original functions, on the emulated
 * controller. recomp_manual.c lists these functions for the recompiler.
 */
#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>
#include <xbox/xboxrecomp.h>

extern RECOMP_TLS uint32_t g_eax, g_esp;
extern ptrdiff_t g_xbox_mem_offset;
#define M32(va) (*(uint32_t *)((uintptr_t)(uint32_t)(va) + g_xbox_mem_offset))
#define M8(va)  (*(uint8_t *)((uintptr_t)(uint32_t)(va) + g_xbox_mem_offset))

extern uint32_t xbox_NativePadsConnected(void);
extern int xbox_NativePadState(int pad, uint32_t *packet, uint8_t state[18]);
extern void xbox_NativePadRumble(int pad, uint16_t left, uint16_t right);
extern void xbox_NativePadsStart(int count);
extern void sub_003A498F_gen(void);
extern void sub_003A4994_gen(void);
extern void sub_003A49B6_gen(void);
extern void sub_003A4A85_gen(void);
extern void sub_003A4ADB_gen(void);
extern void sub_003A4AE7_gen(void);
#define XDEVICE_TYPE_GAMEPAD 0x3A3BACu   /* the title's own */
#define PAD_HANDLE           0x50414430u /* a pad's, opaque to the title: this and its port */
#define NOT_CONNECTED        0x48Fu
static uint32_t s_pads_seen;             /* as of the title's last look */

int sam_native_usb(void)
{
    static int on = -1;
    if (on < 0) {
        const char *value = getenv("RECOMP_NATIVE_USB");
        on = !value || atoi(value) != 0;
    }
    return on;
}

static uint32_t input_argument(int index) { return M32(g_esp + 4u + (uint32_t)index * 4u); }
static void input_return(uint32_t value, uint32_t arguments) { g_eax = value; g_esp += 4u + arguments * 4u; }

void sub_003A498F(void)   /* XInitDevices(count, types) */
{
    const char *pads = getenv("RECOMP_USB_PADS");
    if (!sam_native_usb()) { sub_003A498F_gen(); return; }
    xbox_NativePadsStart(pads ? atoi(pads) : 1);
    input_return(0, 2);
}

void sub_003A4994(void)   /* XGetDevices(type) */
{
    uint32_t there;
    if (!sam_native_usb()) { sub_003A4994_gen(); return; }
    there = input_argument(0) == XDEVICE_TYPE_GAMEPAD ? s_pads_seen = xbox_NativePadsConnected() : 0;
    input_return(there, 1);
}

void sub_003A49B6(void)   /* XGetDeviceChanges(type, inserted, removed) */
{
    uint32_t there, inserted = 0, removed = 0;
    if (!sam_native_usb()) { sub_003A49B6_gen(); return; }
    if (input_argument(0) == XDEVICE_TYPE_GAMEPAD) {
        there = xbox_NativePadsConnected();
        inserted = there & ~s_pads_seen;
        removed = s_pads_seen & ~there;
        s_pads_seen = there;
    }
    M32(input_argument(1)) = inserted;
    M32(input_argument(2)) = removed;
    input_return((inserted | removed) != 0, 3);
}

void sub_003A4A85(void)   /* XInputOpen(type, port, slot, polling) */
{
    uint32_t port = input_argument(1);
    if (!sam_native_usb()) { sub_003A4A85_gen(); return; }
    input_return(input_argument(0) == XDEVICE_TYPE_GAMEPAD && port < 4u && (xbox_NativePadsConnected() >> port & 1u)
                 ? PAD_HANDLE + port : 0, 4);
}

void sub_003A4ADB(void)   /* XInputClose(handle) */
{
    if (!sam_native_usb()) { sub_003A4ADB_gen(); return; }
    xbox_NativePadRumble((int)(input_argument(0) - PAD_HANDLE), 0, 0);
    input_return(0, 1);
}

void sub_003A4AE7(void)   /* XInputGetState(handle, state) */
{
    uint32_t to = input_argument(1), packet, i;
    uint8_t state[18];
    if (!sam_native_usb()) { sub_003A4AE7_gen(); return; }
    if (!xbox_NativePadState((int)(input_argument(0) - PAD_HANDLE), &packet, state)) { input_return(NOT_CONNECTED, 2); return; }
    M32(to) = packet;
    for (i = 0; i < sizeof state; i++) M8(to + 4u + i) = state[i];
    input_return(0, 2);
}
