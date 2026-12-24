#include <gb/gb.h>
#include <gb/cgb.h>
#include <gb/isr.h>
#include <stdint.h>
#include <string.h>
#include "app_router.h"
#include "game.h"
#include "audio.h"
#include "bank0.h"

/* Direct hardware STAT vector at 0x0048 shared cleanly across Rally 60 & Bad Blood */
ISR_VECTOR(VECTOR_STAT, master_stat_isr)

volatile uint8_t active_app     = APP_GAMEBOX;
uint8_t          launch_request = 0;

static void master_vbl_isr(void) {
    if (active_app == APP_GAMEBOX) {
        audio_vbl_isr();
    } else if (active_app == APP_RALLY) {
        r60_vbl_isr();
    } else if (active_app == APP_BADBLOOD) {
        bb_vbl_isr();
    }
}

static void hw_silence_apu(void) {
    NR12_REG = 0x00; NR14_REG = 0x80;
    NR22_REG = 0x00; NR24_REG = 0x80;
    NR30_REG = 0x00; NR32_REG = 0x00;
    NR42_REG = 0x00; NR44_REG = 0x80;
    NR50_REG = 0x77; NR51_REG = 0xFF;
}

static void hw_clean_reset_display(void) {
    disable_interrupts();
    STAT_REG = 0x00;
    IE_REG   = VBL_IFLAG;
    IF_REG   = 0x00;
    enable_interrupts();

    if (LCDC_REG & LCDCF_ON) {
        vsync();
    }
    DISPLAY_OFF;
    hw_silence_apu();

    SCX_REG = 0;
    SCY_REG = 0;
    WX_REG  = 0;
    WY_REG  = 144;
    VBK_REG = 0;

    for (uint8_t i = 0; i < 40; i++) {
        shadow_OAM[i].y = 0;
        shadow_OAM[i].x = 0;
    }

    if (_cpu == CGB_TYPE) {
        VBK_REG = 1;
        memset((void *)0x9800, 0, 1024);
        memset((void *)0x9C00, 0, 1024);
        VBK_REG = 0;
    }
    memset((void *)0x9800, 0, 1024);
    memset((void *)0x9C00, 0, 1024);
}

static void restore_gamebox(void) {
    active_app = APP_GAMEBOX;
    hw_clean_reset_display();

    LCDC_REG = LCDCF_BG9800 | LCDCF_BG8800 | LCDCF_OBJ8 | LCDCF_OBJON | LCDCF_BGON;
    audio_init();
    bank0_load_base_assets();
    bank0_load_skin(cur_skin);
    audio_play_song(cur_skin);

    game_state = STATE_TITLE;
    hud_dirty  = 1;
    call_render_init_screen(STATE_TITLE);

    set_interrupts(VBL_IFLAG);
    DISPLAY_ON;
}

void main(void) {
    /* Enable Game Boy Color Double-Speed CPU (8.388 MHz) for rock-solid 60fps across all 6 games! */
    if (_cpu == CGB_TYPE) {
        cpu_fast();
    }

    DISPLAY_OFF;
    SPRITES_8x8;
    HIDE_WIN;
    SHOW_BKG;
    SHOW_SPRITES;

    active_app = APP_GAMEBOX;
    call_game_init();

    /* Attach unified master VBlank ISR ONCE for the lifetime of the cartridge */
    __critical {
        add_VBL(master_vbl_isr);
    }
    set_interrupts(VBL_IFLAG);

    DISPLAY_ON;

    uint8_t prev_joy = 0;
    while (1) {
        vsync();

        uint8_t joy = joypad();
        uint8_t pressed = (uint8_t)(joy & (uint8_t)(~prev_joy));
        prev_joy = joy;

        call_game_update(joy, pressed);

        if (launch_request != 0) {
            uint8_t target = launch_request;
            launch_request = 0;

            audio_stop();
            hw_clean_reset_display();

            if (target == APP_RALLY) {
                active_app = APP_RALLY;
                LCDC_REG = LCDCF_BG9800 | LCDCF_BG8800 | LCDCF_OBJ8 | LCDCF_OBJON | LCDCF_BGON;
                r60_run_app();
            } else if (target == APP_BADBLOOD) {
                active_app = APP_BADBLOOD;
                bb_main_run();
            }

            restore_gamebox();
            prev_joy = joypad();
            continue;
        }

        call_render_frame();
    }
}
