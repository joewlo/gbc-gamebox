#include <gb/gb.h>
#include <gb/cgb.h>
#include <string.h>
#include "bank0.h"
#include "tiles.h"
#include "render.h"
#include "tetris.h"
#include "g2048.h"
#include "columns.h"
#include "audio.h"
#include "sram.h"
#include "game.h"

uint16_t cur_bg_pal[32];
uint16_t cur_rail_beat_pal[4];
uint16_t cur_well_beat_pal[4];
uint16_t cur_obj_pal[24];
char     cur_skin_name[11];
char     cur_skin_sub[15];
uint8_t  cur_skin_bpm = 124;
uint8_t  loaded_skin_id = 0xFF;

/* Smooth real-time RGB555 Skin & Track Morph state! */
uint8_t         morph_active = 0;
static uint8_t  morph_target = 0;
static uint8_t  morph_metallic = 0;
static uint8_t  morph_step = 0;
static uint8_t  morph_div = 0;
static uint16_t morph_from_bg[32];
static uint16_t morph_to_bg[32];
static uint16_t morph_blend_bg[32];

static uint8_t last_beat_lit = 0xFF;
static uint8_t last_flash_lit = 0xFF;
static uint8_t last_shimmer_key = 0xFF;
static uint16_t wram_silv_pal[4];
static uint16_t wram_gold_pal[4];

/* 7 standard tetrominoes x 4 rotations in Bank 0 for zero-cost access from Bank 1 & Bank 4 */
static const uint8_t TET_SHAPES[7][4][4] = {
    { { (1<<2)|0, (1<<2)|1, (1<<2)|2, (1<<2)|3 }, { (0<<2)|2, (1<<2)|2, (2<<2)|2, (3<<2)|2 },
      { (2<<2)|0, (2<<2)|1, (2<<2)|2, (2<<2)|3 }, { (0<<2)|1, (1<<2)|1, (2<<2)|1, (3<<2)|1 } },
    { { (0<<2)|1, (0<<2)|2, (1<<2)|1, (1<<2)|2 }, { (0<<2)|1, (0<<2)|2, (1<<2)|1, (1<<2)|2 },
      { (0<<2)|1, (0<<2)|2, (1<<2)|1, (1<<2)|2 }, { (0<<2)|1, (0<<2)|2, (1<<2)|1, (1<<2)|2 } },
    { { (0<<2)|1, (1<<2)|0, (1<<2)|1, (1<<2)|2 }, { (0<<2)|1, (1<<2)|1, (1<<2)|2, (2<<2)|1 },
      { (1<<2)|0, (1<<2)|1, (1<<2)|2, (2<<2)|1 }, { (0<<2)|1, (1<<2)|0, (1<<2)|1, (2<<2)|1 } },
    { { (0<<2)|1, (0<<2)|2, (1<<2)|0, (1<<2)|1 }, { (0<<2)|1, (1<<2)|1, (1<<2)|2, (2<<2)|2 },
      { (1<<2)|1, (1<<2)|2, (2<<2)|0, (2<<2)|1 }, { (0<<2)|0, (1<<2)|0, (1<<2)|1, (2<<2)|1 } },
    { { (0<<2)|0, (0<<2)|1, (1<<2)|1, (1<<2)|2 }, { (0<<2)|2, (1<<2)|1, (1<<2)|2, (2<<2)|1 },
      { (1<<2)|0, (1<<2)|1, (2<<2)|1, (2<<2)|2 }, { (0<<2)|1, (1<<2)|0, (1<<2)|1, (2<<2)|0 } },
    { { (0<<2)|0, (1<<2)|0, (1<<2)|1, (1<<2)|2 }, { (0<<2)|1, (0<<2)|2, (1<<2)|1, (2<<2)|1 },
      { (1<<2)|0, (1<<2)|1, (1<<2)|2, (2<<2)|2 }, { (0<<2)|1, (1<<2)|1, (2<<2)|0, (2<<2)|1 } },
    { { (0<<2)|2, (1<<2)|0, (1<<2)|1, (1<<2)|2 }, { (0<<2)|1, (1<<2)|1, (2<<2)|1, (2<<2)|2 },
      { (1<<2)|0, (1<<2)|1, (1<<2)|2, (2<<2)|0 }, { (0<<2)|0, (0<<2)|1, (1<<2)|1, (2<<2)|1 } },
};

void bank0_tet_get_cells(uint8_t shape, uint8_t rot, int8_t out_x[4], int8_t out_y[4]) {
    const uint8_t *d = TET_SHAPES[shape][rot & 3];
    out_x[0] = (int8_t)(d[0] & 3); out_y[0] = (int8_t)(d[0] >> 2);
    out_x[1] = (int8_t)(d[1] & 3); out_y[1] = (int8_t)(d[1] >> 2);
    out_x[2] = (int8_t)(d[2] & 3); out_y[2] = (int8_t)(d[2] >> 2);
    out_x[3] = (int8_t)(d[3] & 3); out_y[3] = (int8_t)(d[3] >> 2);
}

void bank0_load_base_assets(void) {
    uint8_t saved = _current_bank;
    SWITCH_ROM(ASSETS_BANK);
    set_bkg_data(0, BASE_TILE_COUNT, base_bg_tiles);
    set_sprite_data(SHARED_SPRITE_START, SHARED_SPRITE_COUNT, shared_spr_tiles);
    SWITCH_ROM(saved);
}

void bank0_load_skin(uint8_t skin_id) {
    if (skin_id >= NUM_SKINS) skin_id = 0;
    loaded_skin_id = skin_id;
    morph_active = 0;

    uint8_t saved = _current_bank;
    SWITCH_ROM(ASSETS_BANK);

    set_bkg_data(SKIN_TILE_START, SKIN_TILE_COUNT, skin_bg_tiles[skin_id]);
    set_sprite_data(0, 4, skin_obj_tiles[skin_id]);

    memcpy(cur_bg_pal, skin_bg_palettes[skin_id], sizeof(cur_bg_pal));
    memcpy(cur_rail_beat_pal, skin_rail_beat_pal[skin_id], sizeof(cur_rail_beat_pal));
    memcpy(cur_well_beat_pal, skin_well_beat_pal[skin_id], sizeof(cur_well_beat_pal));
    memcpy(cur_obj_pal, skin_obj_palettes[skin_id], sizeof(cur_obj_pal));
    memcpy(cur_skin_name, skin_names[skin_id], sizeof(cur_skin_name));
    memcpy(cur_skin_sub, skin_subtitles[skin_id], sizeof(cur_skin_sub));
    cur_skin_bpm = skin_bpms[skin_id];

    SWITCH_ROM(saved);

    if (_cpu == CGB_TYPE) {
        set_bkg_palette(0, 8, cur_bg_pal);
        set_sprite_palette(0, 6, cur_obj_pal);
    }
    last_beat_lit = 0xFF;
    last_flash_lit = 0xFF;
}

void bank0_load_tetris_palettes(void) {
    if (_cpu != CGB_TYPE) return;

    uint16_t tobj[24];
    uint8_t saved = _current_bank;
    SWITCH_ROM(ASSETS_BANK);
    memcpy(wram_silv_pal, metallic_silver_pal, sizeof(wram_silv_pal));
    memcpy(wram_gold_pal, metallic_gold_pal,   sizeof(wram_gold_pal));
    memcpy(tobj, tetris_obj_palettes, sizeof(tobj));
    SWITCH_ROM(saved);

    memcpy(&cur_bg_pal[PAL_MARK_A * 4], wram_silv_pal, sizeof(wram_silv_pal));
    memcpy(&cur_bg_pal[PAL_MARK_B * 4], wram_gold_pal, sizeof(wram_gold_pal));
    set_bkg_palette(PAL_MARK_A, 1, wram_silv_pal);
    set_bkg_palette(PAL_MARK_B, 1, wram_gold_pal);
    set_sprite_palette(0, 6, tobj);
    last_shimmer_key = 0xFF;
}

void bank0_load_columns_palettes(void) {
    if (_cpu != CGB_TYPE) return;

    uint16_t cbg[16];
    uint16_t cobj[24];
    uint8_t saved = _current_bank;
    SWITCH_ROM(ASSETS_BANK);
    memcpy(cbg,  columns_bg_palettes,  sizeof(cbg));
    memcpy(cobj, columns_obj_palettes, sizeof(cobj));
    SWITCH_ROM(saved);

    memcpy(&cur_bg_pal[PAL_BLK_A * 4], cbg, sizeof(cbg));
    set_bkg_palette(PAL_BLK_A, 4, cbg);
    set_sprite_palette(0, 6, cobj);
}

/* Gleaming CGB hardware palette shimmer for Silver & Gold 4x4 Monoliths (zero VRAM cost!) */
void bank0_apply_cube_shimmer(uint8_t forge_tm, uint8_t forge_gold, uint8_t bar_pulse) {
    if (_cpu != CGB_TYPE || morph_active) return;

    uint8_t gleam = 0; /* 0=normal, 1=subtle beat gleam, 2=bright forge pulse */
    uint8_t target_gold = 2; /* 0=silv, 1=gold, 2=both */

    if (forge_tm > 0 && forge_tm <= 8) {
        gleam = ((forge_tm & 2) != 0) ? 2 : 1;
        target_gold = forge_gold ? 1 : 0;
    } else if (bar_pulse >= 5) {
        gleam = 1;
        target_gold = 2;
    }

    uint8_t key = (uint8_t)((gleam << 2) | target_gold);
    if (key == last_shimmer_key) return;
    last_shimmer_key = key;

    if (gleam == 0) {
        set_bkg_palette(PAL_MARK_A, 1, wram_silv_pal);
        set_bkg_palette(PAL_MARK_B, 1, wram_gold_pal);
    } else {
        /* Specular highlight palettes (bright chrome & radiant 24K white-gold!) */
        static const uint16_t silv_gleam1[4] = { 0x4A26, 0x62F3, 0x7FFF, 0x7FFF };
        static const uint16_t silv_gleam2[4] = { 0x5AD0, 0x77BD, 0x7FFF, 0x7FFF };
        static const uint16_t gold_gleam1[4] = { 0x0514, 0x16DF, 0x57FF, 0x7FFF };
        static const uint16_t gold_gleam2[4] = { 0x127B, 0x3FBF, 0x7FFF, 0x7FFF };

        if (target_gold == 0 || target_gold == 2) {
            set_bkg_palette(PAL_MARK_A, 1, (gleam == 2) ? silv_gleam2 : silv_gleam1);
        } else {
            set_bkg_palette(PAL_MARK_A, 1, wram_silv_pal);
        }
        if (target_gold == 1 || target_gold == 2) {
            set_bkg_palette(PAL_MARK_B, 1, (gleam == 2) ? gold_gleam2 : gold_gleam1);
        } else {
            set_bkg_palette(PAL_MARK_B, 1, wram_gold_pal);
        }
    }
}

/* Begin an 8-step smooth RGB555 crossfade into target_skin, then beat-drop into its track!
   pal_mode: 0 = Lumino skin palettes, 1 = Metallic Silver/Gold (Tetris/2048), 2 = Columns 6-Jewels */
void bank0_start_skin_morph(uint8_t target_skin, uint8_t pal_mode) {
    if (target_skin >= NUM_SKINS) target_skin = 0;
    morph_target   = target_skin;
    morph_metallic = pal_mode;
    morph_step     = 0;
    morph_div      = 0;

    memcpy(morph_from_bg, cur_bg_pal, sizeof(morph_from_bg));

    uint8_t saved = _current_bank;
    SWITCH_ROM(ASSETS_BANK);
    memcpy(morph_to_bg, skin_bg_palettes[target_skin], sizeof(morph_to_bg));
    if (pal_mode == 1) {
        memcpy(&morph_to_bg[PAL_MARK_A * 4], metallic_silver_pal, 8);
        memcpy(&morph_to_bg[PAL_MARK_B * 4], metallic_gold_pal,   8);
    } else if (pal_mode == 2) {
        memcpy(&morph_to_bg[PAL_BLK_A * 4], columns_bg_palettes, 32);
    }
    SWITCH_ROM(saved);

    morph_active = 1;
    sfx_skin_change();
}

static uint16_t blend_rgb555(uint16_t c0, uint16_t c1, uint8_t step) {
    int16_t r0 = (int16_t)(c0 & 0x1F),        r1 = (int16_t)(c1 & 0x1F);
    int16_t g0 = (int16_t)((c0 >> 5) & 0x1F), g1 = (int16_t)((c1 >> 5) & 0x1F);
    int16_t b0 = (int16_t)((c0 >> 10) & 0x1F),b1 = (int16_t)((c1 >> 10) & 0x1F);
    uint16_t r = (uint16_t)(r0 + (((r1 - r0) * (int16_t)step) >> 3));
    uint16_t g = (uint16_t)(g0 + (((g1 - g0) * (int16_t)step) >> 3));
    uint16_t b = (uint16_t)(b0 + (((b1 - b0) * (int16_t)step) >> 3));
    return (uint16_t)(r | (g << 5) | (b << 10));
}

void bank0_update_skin_morph(void) {
    if (!morph_active) return;

    morph_div++;
    if (morph_div < 3) return; /* 3 frames per step -> smooth 24-frame (0.4s) crossfade! */
    morph_div = 0;
    morph_step++;

    if (morph_step < 8) {
        /* Interpolate all 32 BG colors smoothly in RGB555! */
        for (uint8_t i = 0; i < 32; i++) {
            morph_blend_bg[i] = blend_rgb555(morph_from_bg[i], morph_to_bg[i], morph_step);
        }
        if (_cpu == CGB_TYPE) {
            set_bkg_palette(0, 8, morph_blend_bg);
        }
        /* Midpoint (step 4): seamlessly hot-swap the new skin's VRAM tile art! */
        if (morph_step == 4) {
            uint8_t saved = _current_bank;
            SWITCH_ROM(ASSETS_BANK);
            set_bkg_data(SKIN_TILE_START, SKIN_TILE_COUNT, skin_bg_tiles[morph_target]);
            set_sprite_data(0, 4, skin_obj_tiles[morph_target]);
            SWITCH_ROM(saved);
        }
    } else {
        /* Morph complete -> lock in final skin palettes & drop right into the new track! */
        uint8_t target = morph_target;
        uint8_t pmode  = morph_metallic;
        cur_skin = target;
        bank0_load_skin(target);
        if (pmode == 1)      bank0_load_tetris_palettes();
        else if (pmode == 2) bank0_load_columns_palettes();
        audio_play_song(target);
        hud_dirty = 1;
    }
}

void bank0_apply_beat_palettes(uint8_t beat_pulse, uint8_t flash_timer) {
    if (_cpu != CGB_TYPE || morph_active) return;

    uint8_t beat_lit = (beat_pulse >= 5) ? 1 : 0;
    uint8_t flash_lit = (flash_timer > 0) ? 1 : 0;

    if (flash_lit != last_flash_lit) {
        last_flash_lit = flash_lit;
        if (flash_lit) {
            set_bkg_palette(PAL_WELL, 1, cur_well_beat_pal);
            set_bkg_palette(PAL_RAIL, 1, cur_rail_beat_pal);
        } else {
            set_bkg_palette(PAL_WELL, 1, &cur_bg_pal[PAL_WELL * 4]);
            set_bkg_palette(PAL_RAIL, 1, &cur_bg_pal[PAL_RAIL * 4]);
            last_beat_lit = 0;
        }
        return;
    }

    if (flash_lit) return;

    if (beat_lit != last_beat_lit) {
        last_beat_lit = beat_lit;
        if (beat_lit) {
            set_bkg_palette(PAL_RAIL, 1, cur_rail_beat_pal);
            set_bkg_palette(PAL_WELL, 1, cur_well_beat_pal);
        } else {
            set_bkg_palette(PAL_RAIL, 1, &cur_bg_pal[PAL_RAIL * 4]);
            set_bkg_palette(PAL_WELL, 1, &cur_bg_pal[PAL_WELL * 4]);
        }
    }
}

void bank0_get_skin_info(uint8_t skin_id, char *name_out, char *sub_out, uint8_t *bpm_out) {
    if (skin_id >= NUM_SKINS) skin_id = 0;
    uint8_t saved = _current_bank;
    SWITCH_ROM(ASSETS_BANK);
    if (name_out) memcpy(name_out, skin_names[skin_id], 11);
    if (sub_out)  memcpy(sub_out, skin_subtitles[skin_id], 15);
    if (bpm_out)  *bpm_out = skin_bpms[skin_id];
    SWITCH_ROM(saved);
}

void call_game_init(void) {
    uint8_t saved = _current_bank;
    SWITCH_ROM(GAME_BANK);
    game_init();
    SWITCH_ROM(saved);
}

void call_game_update(uint8_t joy, uint8_t joy_pressed) {
    uint8_t saved = _current_bank;
    SWITCH_ROM(GAME_BANK);
    game_update(joy, joy_pressed);
    SWITCH_ROM(saved);
}

/* Unified End-of-Run handler in Bank 0 so Banks 4/5/6/7 can call it directly! */
void game_finish_run(uint8_t lb_id, uint8_t was_time_up) {
    audio_stop();
    if (was_time_up) sfx_skin_change();
    else             sfx_gameover();

    time_up_flag = was_time_up;
    pending_lb   = lb_id;

    uint8_t trophy_changed = 0;
    if (game_mode == MODE_SINGLE_SKIN && score > save_data.skin_hi[cur_skin]) {
        save_data.skin_hi[cur_skin] = score;
        trophy_changed = 1;
    }
    if (game_mode == MODE_CHALLENGE || game_mode == MODE_TIME60 || game_mode == MODE_SINGLE_SKIN) {
        if (max_combo > save_data.best_combo) { save_data.best_combo = max_combo; trophy_changed = 1; }
        if (level > save_data.best_level)     { save_data.best_level = level;     trophy_changed = 1; }
    }
    if (trophy_changed) sram_save();

    pending_rank = sram_check_rank(lb_id, score);
    if (pending_rank < LB_TOP_N) {
        new_best_flag = (pending_rank == 0) ? 1 : 0;
        entry_initials[0] = save_data.last_initials[0];
        entry_initials[1] = save_data.last_initials[1];
        entry_initials[2] = save_data.last_initials[2];
        entry_initials[3] = '\0';
        entry_slot = 0;
        game_state = STATE_INITIALS;
        call_render_init_screen(STATE_INITIALS);
    } else {
        new_best_flag = 0;
        game_state = STATE_GAMEOVER;
        call_render_init_screen(STATE_GAMEOVER);
    }
}

void call_render_init_screen(uint8_t state) {
    uint8_t saved = _current_bank;
    SWITCH_ROM(RENDER_BANK);
    render_init_screen(state);
    SWITCH_ROM(saved);
}

void call_render_frame(void) {
    uint8_t saved = _current_bank;
    SWITCH_ROM(RENDER_BANK);
    render_frame();
    SWITCH_ROM(saved);
}

void call_tetris_start(uint8_t start_skin, uint8_t is_60s) {
    uint8_t saved = _current_bank;
    SWITCH_ROM(TETRIS_BANK);
    tetris_start(start_skin, is_60s);
    SWITCH_ROM(saved);
}

void call_tetris_update(uint8_t joy, uint8_t joy_pressed) {
    uint8_t saved = _current_bank;
    SWITCH_ROM(TETRIS_BANK);
    tetris_update(joy, joy_pressed);
    SWITCH_ROM(saved);
}

void call_g2048_start(uint8_t start_skin, uint8_t is_60s) {
    uint8_t saved = _current_bank;
    SWITCH_ROM(G2048_BANK);
    g2048_start(start_skin, is_60s);
    SWITCH_ROM(saved);
}

void call_g2048_update(uint8_t joy_pressed) {
    uint8_t saved = _current_bank;
    SWITCH_ROM(G2048_BANK);
    g2048_update(joy_pressed);
    SWITCH_ROM(saved);
}

void call_columns_start(uint8_t start_skin, uint8_t is_60s) {
    uint8_t saved = _current_bank;
    SWITCH_ROM(COLUMNS_BANK);
    columns_start(start_skin, is_60s);
    SWITCH_ROM(saved);
}

void call_columns_update(uint8_t joy, uint8_t joy_pressed) {
    uint8_t saved = _current_bank;
    SWITCH_ROM(COLUMNS_BANK);
    columns_update(joy, joy_pressed);
    SWITCH_ROM(saved);
}
