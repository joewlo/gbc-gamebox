#include <gb/gb.h>
#include <gb/cgb.h>
#include <stdint.h>
#include <string.h>
#include "r60_common.h"
#include "r60_bank0.h"
#include "r60_assets.h"
#include "r60_tracks.h"
#include "r60_audio.h"
#include "r60_rally.h"
#include "r60_render.h"

extern void r60_main_loop(void);

uint8_t           r60_game_state    = R60_STATE_TITLE;
uint8_t           r60_cur_stage     = 0;
uint8_t           r60_cur_car       = 0;
uint8_t           r60_title_cursor  = 0;
uint8_t           r60_title_row     = 0;
volatile uint16_t r60_vbl_ticks     = 0;
uint16_t          r60_frame_counter = 0;
uint8_t           r60_measured_fps  = 60;

volatile uint8_t  r60_raster_active = 0;
volatile uint8_t  r60_cockpit_wy    = 104;
uint8_t           r60_raster_scx[144];
uint8_t           r60_raster_scy[144];
uint16_t          r60_raster_copper[64];
uint16_t          r60_wram_hood_pal[4];
uint16_t          r60_wram_dash_pal[4];

uint8_t           r60_wram_road_z[36];
uint8_t           r60_wram_road_hw[36];
uint8_t           r60_wram_inv_bands[19];
int8_t            r60_wram_hill_sin[32];
uint8_t           r60_wram_gps_xy[128];
uint8_t           r60_wram_wheel_cnt[3];
uint16_t          r60_wram_wheel_off[3];
uint8_t           r60_wram_wheel_tbl[320];

static uint16_t   r60_cur_bg_pal[32];
static uint16_t   r60_cur_obj_pal[32];
static uint16_t   r60_wram_title_pal[32];

void r60_vbl_isr(void) {
    r60_vbl_ticks++;
    SCX_REG = 0;
    SCY_REG = 0;

    if (r60_raster_active) {
        WX_REG = 7;
        WY_REG = r60_cockpit_wy;
        if (_cpu == CGB_TYPE) {
            uint16_t c = r60_raster_copper[8];
            BCPS_REG = 0x80;
            BCPD_REG = (uint8_t)(c & 0xFF);
            BCPD_REG = (uint8_t)(c >> 8);

            BCPS_REG = 0x80 | 32;
            const uint8_t *p4 = (const uint8_t *)&r60_cur_bg_pal[16];
            BCPD_REG = p4[0]; BCPD_REG = p4[1];
            BCPD_REG = p4[2]; BCPD_REG = p4[3];
            BCPD_REG = p4[4]; BCPD_REG = p4[5];
            BCPD_REG = p4[6]; BCPD_REG = p4[7];

            BCPS_REG = 0x80 | 56;
            const uint8_t *p7 = (const uint8_t *)&r60_cur_bg_pal[28];
            BCPD_REG = p7[0]; BCPD_REG = p7[1];
            BCPD_REG = p7[2]; BCPD_REG = p7[3];
            BCPD_REG = p7[4]; BCPD_REG = p7[5];
            BCPD_REG = p7[6]; BCPD_REG = p7[7];
        }
        LYC_REG = 7;
    }

    r60_audio_vbl_isr();
}

void r60_raster_enable(void) {
    __critical {
        r60_cockpit_wy    = 104;
        r60_raster_active = 1;
        WX_REG = 7;
        WY_REG = 104;
        LCDC_REG |= (LCDCF_WIN9C00 | LCDCF_WINON);
        LYC_REG = 7;
        STAT_REG = STATF_LYC;
        IF_REG &= (uint8_t)(~0x02);
        IE_REG |= LCD_IFLAG;
    }
}

void r60_raster_disable(void) {
    __critical {
        r60_raster_active = 0;
        IE_REG &= (uint8_t)(~LCD_IFLAG);
        STAT_REG = 0;
        IF_REG &= (uint8_t)(~0x02);
        LCDC_REG &= (uint8_t)(~LCDCF_WINON);
        WY_REG  = 144;
        SCX_REG = 0;
        SCY_REG = 0;
    }
    if (_cpu == CGB_TYPE) {
        set_bkg_palette(0, 8, r60_wram_title_pal);
    }
}

void r60_bank0_init_system(void) {
    r60_raster_active = 0;
    r60_cockpit_wy    = 104;

    uint8_t saved = _current_bank;
    SWITCH_ROM(R60_ASSETS_BANK);
    VBK_REG = 0;
    set_bkg_data(0, R60_HUD_TILE_COUNT, hud_tile_data);
    set_sprite_data(0, R60_SHARED_OBJ_COUNT, shared_obj_data);

    memcpy(r60_wram_title_pal, title_bg_pals,    sizeof(r60_wram_title_pal));
    memcpy(r60_wram_road_z,    road_z_lut,       sizeof(r60_wram_road_z));
    memcpy(r60_wram_road_hw,   road_hw_lut,      sizeof(r60_wram_road_hw));
    memcpy(r60_wram_inv_bands, inv_bands_lut,    sizeof(r60_wram_inv_bands));
    memcpy(r60_wram_hill_sin,  small_hill_sin,   sizeof(r60_wram_hill_sin));
    memcpy(r60_wram_wheel_cnt, wheel_pose_cnt,   sizeof(r60_wram_wheel_cnt));
    memcpy(r60_wram_wheel_off, wheel_pose_off,   sizeof(r60_wram_wheel_off));
    memcpy(r60_wram_wheel_tbl, wheel_sprite_tbl, sizeof(wheel_sprite_tbl));
    SWITCH_ROM(saved);

    r60_bank0_load_title_pals(r60_cur_car);
    r60_audio_init();
    set_interrupts(VBL_IFLAG);
}

void r60_bank0_load_title_pals(uint8_t car_id) {
    if (car_id >= R60_NUM_CARS) car_id = 0;
    uint8_t saved = _current_bank;
    SWITCH_ROM(R60_STAGE0_BANK);
    memcpy(r60_cur_obj_pal, stage0_obj_pal, sizeof(r60_cur_obj_pal));
    SWITCH_ROM(R60_CARS_BANK);
    if (car_id == 0) {
        memcpy(&r60_cur_obj_pal[0], car0_wheel_pal, 8);
        memcpy(&r60_cur_obj_pal[4], car0_glove_pal, 8);
    } else if (car_id == 1) {
        memcpy(&r60_cur_obj_pal[0], car1_wheel_pal, 8);
        memcpy(&r60_cur_obj_pal[4], car1_glove_pal, 8);
    } else {
        memcpy(&r60_cur_obj_pal[0], car2_wheel_pal, 8);
        memcpy(&r60_cur_obj_pal[4], car2_glove_pal, 8);
    }
    SWITCH_ROM(saved);

    if (_cpu == CGB_TYPE) {
        set_bkg_palette(0, 8, r60_wram_title_pal);
        set_sprite_palette(0, 8, r60_cur_obj_pal);
    }
}

void r60_bank0_load_stage_assets(uint8_t stage_id, uint8_t car_id) {
    if (stage_id >= R60_NUM_STAGES) stage_id = 0;
    if (car_id   >= R60_NUM_CARS)   car_id   = 0;

    uint8_t lcd_was_on = (LCDC_REG & LCDCF_ON) ? 1 : 0;
    if (lcd_was_on) { wait_vbl_done(); DISPLAY_OFF; }

    uint8_t saved = _current_bank;
    const uint8_t  *v1_ptr, *prop_ptr, *gps_t_ptr, *gps_xy_ptr;
    const uint16_t *bg_p, *ob_p, *cop_p;
    uint16_t v1_c;

    if (stage_id == 0) {
        SWITCH_ROM(R60_STAGE0_BANK);
        v1_c = stage0_v1_cnt; v1_ptr = stage0_v1_tiles; prop_ptr = stage0_prop_obj;
        gps_t_ptr = stage0_gps_tiles; gps_xy_ptr = stage0_gps_xy;
        bg_p = stage0_bg_pal; ob_p = stage0_obj_pal; cop_p = stage0_copper_sky;
    } else if (stage_id == 1) {
        SWITCH_ROM(R60_STAGE1_BANK);
        v1_c = stage1_v1_cnt; v1_ptr = stage1_v1_tiles; prop_ptr = stage1_prop_obj;
        gps_t_ptr = stage1_gps_tiles; gps_xy_ptr = stage1_gps_xy;
        bg_p = stage1_bg_pal; ob_p = stage1_obj_pal; cop_p = stage1_copper_sky;
    } else {
        SWITCH_ROM(R60_STAGE2_BANK);
        v1_c = stage2_v1_cnt; v1_ptr = stage2_v1_tiles; prop_ptr = stage2_prop_obj;
        gps_t_ptr = stage2_gps_tiles; gps_xy_ptr = stage2_gps_xy;
        bg_p = stage2_bg_pal; ob_p = stage2_obj_pal; cop_p = stage2_copper_sky;
    }

    if (_cpu == CGB_TYPE) {
        VBK_REG = 1;
        uint16_t lo = (v1_c > 128u) ? 128u : v1_c;
        if (lo > 0) memcpy((void *)0x9000u, v1_ptr, lo << 4);
        if (v1_c > 128u) memcpy((void *)0x8800u, v1_ptr + 2048u, (v1_c - 128u) << 4);
        VBK_REG = 0;
    }
    memcpy((void *)(0x9000u + ((uint16_t)R60_GPS_TILE_START << 4)), gps_t_ptr, 144u);
    memcpy(r60_wram_gps_xy, gps_xy_ptr, 128u);
    memcpy((void *)(0x8000u + ((uint16_t)R60_PROP_OBJ_START << 4)), prop_ptr, (uint16_t)R60_PROP_OBJ_COUNT << 4);

    memcpy(r60_cur_bg_pal,    bg_p,  sizeof(r60_cur_bg_pal));
    memcpy(r60_cur_obj_pal,   ob_p,  sizeof(r60_cur_obj_pal));
    memcpy(r60_raster_copper, cop_p, sizeof(r60_raster_copper));

    SWITCH_ROM(R60_CARS_BANK);
    if (car_id == 0) {
        memcpy(r60_wram_hood_pal,   car0_hood_pal,  8);
        memcpy(r60_wram_dash_pal,   car0_dash_pal,  8);
        memcpy(&r60_cur_obj_pal[0], car0_wheel_pal, 8);
        memcpy(&r60_cur_obj_pal[4], car0_glove_pal, 8);
    } else if (car_id == 1) {
        memcpy(r60_wram_hood_pal,   car1_hood_pal,  8);
        memcpy(r60_wram_dash_pal,   car1_dash_pal,  8);
        memcpy(&r60_cur_obj_pal[0], car1_wheel_pal, 8);
        memcpy(&r60_cur_obj_pal[4], car1_glove_pal, 8);
    } else {
        memcpy(r60_wram_hood_pal,   car2_hood_pal,  8);
        memcpy(r60_wram_dash_pal,   car2_dash_pal,  8);
        memcpy(&r60_cur_obj_pal[0], car2_wheel_pal, 8);
        memcpy(&r60_cur_obj_pal[4], car2_glove_pal, 8);
    }
    SWITCH_ROM(saved);

    if (_cpu == CGB_TYPE) {
        set_bkg_palette(0, 8, r60_cur_bg_pal);
        set_sprite_palette(0, 8, r60_cur_obj_pal);
    }

    if (lcd_was_on) DISPLAY_ON;
}

void r60_bank0_load_stage_maps(uint8_t stage_id) {
    if (stage_id >= R60_NUM_STAGES) stage_id = 0;

    uint8_t lcd_was_on = (LCDC_REG & LCDCF_ON) ? 1 : 0;
    if (lcd_was_on) { wait_vbl_done(); DISPLAY_OFF; }

    uint8_t saved = _current_bank;
    const uint8_t *sky_t, *sky_a, *rd_t, *rd_a;
    if (stage_id == 0) {
        SWITCH_ROM(R60_STAGE0_BANK);
        sky_t = stage0_sky_t; sky_a = stage0_sky_a; rd_t = stage0_road_t; rd_a = stage0_road_a;
    } else if (stage_id == 1) {
        SWITCH_ROM(R60_STAGE1_BANK);
        sky_t = stage1_sky_t; sky_a = stage1_sky_a; rd_t = stage1_road_t; rd_a = stage1_road_a;
    } else {
        SWITCH_ROM(R60_STAGE2_BANK);
        sky_t = stage2_sky_t; sky_a = stage2_sky_a; rd_t = stage2_road_t; rd_a = stage2_road_a;
    }

    if (_cpu == CGB_TYPE) {
        VBK_REG = 1;
        memset((void *)(0x9800u + 1u * 32u),  0x00, 64u);
        memcpy((void *)(0x9800u + 3u * 32u),  sky_a, 160u);
        memset((void *)(0x9800u + 8u * 32u),  0x00, 64u);
        memcpy((void *)(0x9800u + 10u * 32u), rd_a, 576u);
        VBK_REG = 0;
    }
    memset((void *)(0x9800u + 1u * 32u),  R60_T_SPACE, 64u);
    memcpy((void *)(0x9800u + 3u * 32u),  sky_t, 160u);
    memset((void *)(0x9800u + 8u * 32u),  R60_T_SPACE, 64u);
    memcpy((void *)(0x9800u + 10u * 32u), rd_t, 576u);
    SWITCH_ROM(saved);

    if (lcd_was_on) DISPLAY_ON;
}

void r60_bank0_load_car_cockpit(uint8_t car_id) {
    if (car_id >= R60_NUM_CARS) car_id = 0;

    uint8_t lcd_was_on = (LCDC_REG & LCDCF_ON) ? 1 : 0;
    if (lcd_was_on) { wait_vbl_done(); DISPLAY_OFF; }

    uint8_t saved = _current_bank;
    SWITCH_ROM(R60_CARS_BANK);
    const uint8_t *t_ptr, *wt_ptr, *wa_ptr;
    uint8_t t_cnt;
    if (car_id == 0) {
        t_cnt = car0_tile_cnt; t_ptr = car0_tiles; wt_ptr = car0_win_t; wa_ptr = car0_win_a;
    } else if (car_id == 1) {
        t_cnt = car1_tile_cnt; t_ptr = car1_tiles; wt_ptr = car1_win_t; wa_ptr = car1_win_a;
    } else {
        t_cnt = car2_tile_cnt; t_ptr = car2_tiles; wt_ptr = car2_win_t; wa_ptr = car2_win_a;
    }

    VBK_REG = 0;
    memcpy((void *)(0x9000u + ((uint16_t)R60_COCKPIT_TILE_START << 4)), t_ptr, (uint16_t)t_cnt << 4);
    for (uint8_t r = 0; r < 5; r++) {
        uint16_t dst = 0x9C00u + ((uint16_t)r << 5);
        uint16_t src = (uint16_t)r * 20u;
        if (_cpu == CGB_TYPE) {
            VBK_REG = 1;
            memcpy((void *)dst, &wa_ptr[src], 20u);
            VBK_REG = 0;
        }
        memcpy((void *)dst, &wt_ptr[src], 20u);
    }
    SWITCH_ROM(saved);

    if (lcd_was_on) DISPLAY_ON;
}

void r60_bank0_copy_car_info(uint8_t car_id, char *name_out, char *spec_out,
                             uint16_t *max_spd, uint8_t *accel_add, uint8_t *drift_add) {
    if (car_id >= R60_NUM_CARS) car_id = 0;
    uint8_t saved = _current_bank;
    SWITCH_ROM(R60_CARS_BANK);
    if (name_out)  memcpy(name_out, car_names[car_id], 12);
    if (spec_out)  memcpy(spec_out, car_specs[car_id], 14);
    if (max_spd)   *max_spd   = car_max_spd[car_id];
    if (accel_add) *accel_add = car_accel_add[car_id];
    if (drift_add) *drift_add = car_drift_add[car_id];
    SWITCH_ROM(saved);
}

void r60_bank0_copy_stage_info(uint8_t stage_id, char name_out[14], char sub_out[14], uint8_t *start_secs) {
    if (stage_id >= R60_NUM_STAGES) stage_id = 0;
    uint8_t saved = _current_bank;
    SWITCH_ROM(R60_TRACKS_BANK);
    if (name_out)   memcpy(name_out, stage_names[stage_id], 14);
    if (sub_out)    memcpy(sub_out,  stage_subs[stage_id],  14);
    if (start_secs) *start_secs = stage_start_secs[stage_id];
    SWITCH_ROM(saved);
}

void r60_bank0_copy_stage_track(uint8_t stage_id, TrackSeg out[NUM_TRACK_SEGS]) {
    if (stage_id >= R60_NUM_STAGES) stage_id = 0;
    uint8_t saved = _current_bank;
    SWITCH_ROM(R60_TRACKS_BANK);
    memcpy(out, stage_tracks[stage_id], sizeof(TrackSeg) * NUM_TRACK_SEGS);
    SWITCH_ROM(saved);
}

void r60_bank0_copy_pace_str(uint8_t pace_id, char out[11]) {
    if (pace_id >= NUM_PACE_NOTES) pace_id = 0;
    uint8_t saved = _current_bank;
    SWITCH_ROM(R60_TRACKS_BANK);
    memcpy(out, pace_note_str[pace_id], 11);
    SWITCH_ROM(saved);
}

void r60_call_render_init_screen(uint8_t state) {
    uint8_t saved = _current_bank;
    SWITCH_ROM(R60_RENDER_BANK);
    r60_render_init_screen(state);
    SWITCH_ROM(saved);
}

void r60_call_render_frame(void) {
    uint8_t saved = _current_bank;
    SWITCH_ROM(R60_RENDER_BANK);
    r60_render_frame();
    SWITCH_ROM(saved);
}

void r60_run_app(void) {
    uint8_t saved = _current_bank;
    SWITCH_ROM(R60_RALLY_BANK);
    r60_main_loop();
    SWITCH_ROM(saved);
}
