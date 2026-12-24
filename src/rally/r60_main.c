#pragma bank 8

#include <gb/gb.h>
#include <gb/cgb.h>
#include <stdint.h>
#include "r60_common.h"
#include "r60_bank0.h"
#include "r60_assets.h"
#include "r60_audio.h"
#include "r60_sram.h"
#include "r60_rally.h"

void r60_main_loop(void) {
    r60_sram_init();
    r60_bank0_init_system();
    SHOW_BKG;
    SHOW_SPRITES;
    SPRITES_8x8;
    DISPLAY_ON;

    r60_game_state = R60_STATE_TITLE;
    r60_title_row  = 0;
    r60_call_render_init_screen(R60_STATE_TITLE);

    uint8_t  prev_joy = joypad();
    uint16_t fps_vbl0 = r60_vbl_ticks;
    uint8_t  fps_cnt  = 0;

    while (1) {
        wait_vbl_done();
        r60_frame_counter++;

        uint8_t joy = joypad();
        uint8_t joy_pressed = (uint8_t)(joy & (uint8_t)(~prev_joy));
        prev_joy = joy;

        if (joy_pressed & J_SELECT) {
            r60_audio_toggle_music();
        }

        if (r60_game_state == R60_STATE_TITLE) {
            if (joy_pressed & J_B) {
                /* Cleanly exit back to Joe's Gamebox Main Menu! */
                r60_raster_disable();
                r60_audio_engine_on = 0;
                r60_audio_gravel    = 0;
                return;
            } else if (joy_pressed & (J_UP | J_DOWN)) {
                r60_title_row ^= 1;
                r60_audio_sfx_pace();
            } else if (joy_pressed & J_LEFT) {
                if (r60_title_row == 0) {
                    r60_title_cursor = (r60_title_cursor == 0) ? (uint8_t)(R60_NUM_STAGES - 1) : (uint8_t)(r60_title_cursor - 1);
                } else {
                    r60_cur_car = (r60_cur_car == 0) ? (uint8_t)(R60_NUM_CARS - 1) : (uint8_t)(r60_cur_car - 1);
                    r60_bank0_load_title_pals(r60_cur_car);
                }
                r60_audio_sfx_pace();
            } else if (joy_pressed & J_RIGHT) {
                if (r60_title_row == 0) {
                    r60_title_cursor = (uint8_t)((r60_title_cursor + 1) % R60_NUM_STAGES);
                } else {
                    r60_cur_car = (uint8_t)((r60_cur_car + 1) % R60_NUM_CARS);
                    r60_bank0_load_title_pals(r60_cur_car);
                }
                r60_audio_sfx_pace();
            } else if (joy_pressed & (J_A | J_START)) {
                r60_rally_start_stage(r60_title_cursor);
            }
        } else if (r60_game_state == R60_STATE_RACE) {
            if (joy_pressed & J_START) {
                r60_raster_disable();
                r60_audio_engine_on = 0;
                r60_audio_gravel    = 0;
                r60_game_state = R60_STATE_TITLE;
                r60_title_row  = 0;
                r60_bank0_load_title_pals(r60_cur_car);
                r60_call_render_init_screen(R60_STATE_TITLE);
            } else {
                r60_rally_update(joy, joy_pressed);
            }
        } else if (r60_game_state == R60_STATE_STAGE_CLEAR) {
            if (joy_pressed & (J_A | J_START)) {
                uint8_t nxt = (uint8_t)((r60_cur_stage + 1) % R60_NUM_STAGES);
                r60_title_cursor = nxt;
                r60_rally_start_stage(nxt);
            } else if (joy_pressed & J_B) {
                r60_game_state = R60_STATE_TITLE;
                r60_title_row  = 0;
                r60_bank0_load_title_pals(r60_cur_car);
                r60_call_render_init_screen(R60_STATE_TITLE);
            }
        } else if (r60_game_state == R60_STATE_GAMEOVER) {
            if (joy_pressed & (J_A | J_START)) {
                r60_rally_start_stage(r60_cur_stage);
            } else if (joy_pressed & J_B) {
                r60_game_state = R60_STATE_TITLE;
                r60_title_row  = 0;
                r60_bank0_load_title_pals(r60_cur_car);
                r60_call_render_init_screen(R60_STATE_TITLE);
            }
        }

        r60_call_render_frame();

        fps_cnt++;
        uint16_t dt = (uint16_t)(r60_vbl_ticks - fps_vbl0);
        if (dt >= 30) {
            uint16_t f = (uint16_t)(((uint16_t)fps_cnt * 60u) / dt);
            r60_measured_fps = (f > 60) ? 60 : (uint8_t)f;
            fps_cnt = 0;
            fps_vbl0 = r60_vbl_ticks;
        }
    }
}
