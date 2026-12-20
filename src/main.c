#include <gb/gb.h>
#include <gb/cgb.h>
#include <stdint.h>
#include "game.h"
#include "audio.h"
#include "bank0.h"

void main(void) {
    /* Enable Game Boy Color Double-Speed CPU (8.388 MHz) for rock-solid 60fps! */
    if (_cpu == CGB_TYPE) {
        cpu_fast();
    }

    DISPLAY_OFF;
    SPRITES_8x8;
    SHOW_BKG;
    SHOW_SPRITES;

    game_init();

    /* Attach WRAM-backed 4-channel music engine directly to VBlank hardware ISR
       so tempo & Timeline sync NEVER slow down regardless of gameplay/VRAM load! */
    __critical {
        add_VBL(audio_vbl_isr);
    }
    set_interrupts(VBL_IFLAG);

    DISPLAY_ON;

    uint8_t prev_joy = 0;
    while (1) {
        vsync();

        uint8_t joy = joypad();
        uint8_t pressed = (uint8_t)(joy & (uint8_t)(~prev_joy));
        prev_joy = joy;

        game_update(joy, pressed);
        call_render_frame();
    }
}
