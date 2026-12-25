#pragma bank 21
#include <gb/gb.h>
#include <gb/cgb.h>
#include <string.h>
#include "bb_raster.h"
#include "bb_engine3d.h"
#include "bb_player.h"
#include "bb_sprites.h"
#include "bb_hud.h"
#include "bb_audio.h"
#include "bb_sram.h"
#include "bb_screens.h"

static void run_gameplay(uint8_t mode) {
    screen_load_gameplay();
    engine3d_reset();
    player_init(mode);

    engine3d_render(
        g_player.track_pos,
        g_player.player_x,
        g_player.player_y,
        0, 0, 0
    );
    sprites_render_gameplay();
    hud_update();

    bb_wait_vbl();
    bb_raster_enable(1);
    bb_audio_set_song(SONG_RACE);
    bb_input_reset_latch();

    uint8_t paused = 0;
    uint8_t finish_delay = 0;

    while (1) {
        bb_wait_vbl();

        if (!paused) {
            hud_update();
        }
        bb_audio_tick();

        uint8_t keys = joypad();
        uint8_t pressed = bb_input_consume_pressed();

        if (pressed & J_START) {
            paused ^= 1;
            if (paused) {
                /* Copy string to WRAM stack so BANKED ui_print_map in Bank 19 reads it safely! */
                char pmsg[13];
                memcpy(pmsg, "PAUSED SEL:M", 13);
                ui_print_map(0x9C00U, 8, 1, pmsg, 0);
                bb_audio_play_sfx(SFX_MENU);
            } else {
                bb_audio_play_sfx(SFX_MENU);
            }
        }

        if (paused) {
            if (pressed & J_SELECT) {
                bb_audio_toggle_mute();
            }
            if (pressed & J_B) {
                bb_raster_enable(0);
                return;
            }
            continue;
        }

        player_update(keys, pressed);

        engine3d_render(
            g_player.track_pos,
            g_player.player_x,
            g_player.player_y,
            g_player.shake_x,
            g_player.shake_y,
            g_player.speed_fp
        );
        /* Depth bands arm when the race goes live: during the countdown
         * the LYC palette chain stays off so the start sequence keeps
         * the original frame pacing. */
        if (g_player.countdown > 0) bb_raster_set_band_lines(0, 0, 0);

        sprites_render_gameplay();

        if (g_player.finished) {
            finish_delay++;
            if (finish_delay >= 55U) {
                uint8_t new_rec = bb_sram_record_run(mode, g_player.run_frames, g_player.top_speed_kmh);
                uint8_t again = screen_run_results(new_rec);
                if (again) {
                    screen_load_gameplay();
                    engine3d_reset();
                    player_init(mode);
                    engine3d_render(g_player.track_pos, g_player.player_x, g_player.player_y, 0, 0, 0);
                    sprites_render_gameplay();
                    hud_update();
                    bb_wait_vbl();
                    bb_raster_enable(1);
                    bb_audio_set_song(SONG_RACE);
                    bb_input_reset_latch();
                    finish_delay = 0;
                    continue;
                }
                return;
            }
        }
    }
}

void bb_main_run(void) BANKED {
    DISPLAY_OFF;
    bb_audio_init();
    bb_sram_load();
    bb_raster_init();

    while (1) {
        uint8_t act = screen_run_title();
        if (act == TITLE_ACT_EXIT) {
            bb_raster_enable(0);
            bb_audio_set_song(SONG_NONE);
            return;
        } else if (act == TITLE_ACT_TRAIL_INFO) {
            screen_run_trail_info();
        } else if (act == TITLE_ACT_RACE_RIVAL) {
            run_gameplay(MODE_RIVAL);
        } else {
            run_gameplay(MODE_TIMEATTACK);
        }
    }
}
