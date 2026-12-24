#pragma bank 8

#include <gb/gb.h>
#include <stdint.h>
#include <string.h>
#include "r60_common.h"
#include "r60_bank0.h"
#include "r60_assets.h"
#include "r60_tracks.h"
#include "r60_audio.h"
#include "r60_sram.h"
#include "r60_rally.h"

uint16_t   r60_car_speed_q4      = 0;
uint8_t    r60_car_kmh           = 0;
uint8_t    r60_car_gear          = 1;
int8_t     r60_car_x             = 0;
int8_t     r60_car_steer         = 0;
int8_t     r60_car_drift         = 0;
uint8_t    r60_car_air_y         = 0;
uint8_t    r60_car_braking       = 0;
uint8_t    r60_car_offroad       = 0;
uint8_t    r60_car_shake_tm      = 0;
uint8_t    r60_car_boost_tm      = 0;
uint8_t    r60_race_countdown    = 0;

uint16_t   r60_stage_time_f      = 2700;
uint8_t    r60_stage_sec         = 45;
uint8_t    r60_stage_dec         = 0;
static uint8_t r60_stage_sub6    = 0;
uint16_t   r60_elapsed_f         = 0;
uint16_t   r60_drift_score       = 0;
uint8_t    r60_new_record_flag   = 0;
uint8_t    r60_stage_seg_idx     = 0;
uint8_t    r60_stage_progress_64 = 0;
uint8_t    r60_pace_note_id      = 0;
uint8_t    r60_pace_flash_tm     = 0;
uint8_t    r60_checkpoint_tm     = 0;

uint8_t    r60_road_center_x[36];
uint8_t    r60_horizon_ly        = 48;
uint8_t    r60_cur_road_bands    = 28;
R60RoadObj r60_road_objs[R60_MAX_OBJS];

static TrackSeg r60_cur_track[NUM_TRACK_SEGS];
static uint16_t r60_car_max_spd_q4 = 2800;
static uint8_t  r60_car_accel_b    = 2;
static uint8_t  r60_car_drift_b    = 0;
static uint16_t r60_car_z_total    = 0;
static uint16_t r60_seg_dist       = 0;
static int16_t  r60_cur_curve_q4   = 0;
static int16_t  r60_cur_hill_q4    = 0;
static int16_t  r60_sky_scroll_q4  = 0;
static int8_t   r60_air_vel        = 0;
static uint8_t  r60_spawn_acc      = 0;
static uint8_t  r60_last_gear      = 1;
static uint8_t  r60_last_pace_seg  = 0xFF;

static void spawn_obj(uint8_t type, int8_t lane) {
    for (uint8_t i = 0; i < R60_MAX_OBJS; i++) {
        if (r60_road_objs[i].type == R60_OBJ_NONE) {
            r60_road_objs[i].type  = type;
            r60_road_objs[i].lane  = lane;
            r60_road_objs[i].z     = 1;
            r60_road_objs[i].sub_z = 0;
            return;
        }
    }
}

static void build_road_raster(void) {
    uint8_t wy = 104;
    if (r60_car_air_y > 0) {
        uint8_t lift = (uint8_t)(r60_car_air_y >> 1);
        wy = (lift > 4) ? 108 : (uint8_t)(104 + lift);
    } else if (r60_car_offroad && (r60_frame_counter & 4)) {
        wy = 105;
    } else if (r60_car_shake_tm > 0 && (r60_car_shake_tm & 4)) {
        wy = 105;
    }
    r60_cockpit_wy = wy;

    int8_t  roller    = r60_wram_hill_sin[(uint8_t)(r60_car_z_total >> 5) & 31u];
    int8_t  hill_seg  = (int8_t)(r60_cur_hill_q4 >> 3);
    int16_t h_ly      = (int16_t)48 - (int16_t)hill_seg - (int16_t)(roller << 1);
    if (h_ly < 32) h_ly = 32;
    if (h_ly > 64) h_ly = 64;
    r60_horizon_ly = (uint8_t)(h_ly & 0xFE);

    uint8_t sky_x = (uint8_t)(r60_sky_scroll_q4 >> 4);
    uint8_t sky_y = (uint8_t)(64u - r60_horizon_ly);
    for (uint8_t ly = 8; ly < r60_horizon_ly; ly += 4) {
        r60_raster_scx[ly] = ((uint8_t)(ly + sky_y) < 48) ? (uint8_t)(sky_x >> 1) : sky_x;
        r60_raster_scy[ly] = sky_y;
    }

    uint8_t num_bands = (uint8_t)((106u - r60_horizon_ly) >> 1);
    if (num_bands > 36) num_bands = 36;
    if (num_bands < 20) num_bands = 20;
    r60_cur_road_bands = num_bands;

    int16_t curve_step = r60_cur_curve_q4 >> 2;
    int16_t car_acc    = (int16_t)r60_car_x << 8;
    int16_t car_step   = (int16_t)r60_car_x * (int16_t)r60_wram_inv_bands[(uint8_t)(num_bands - 18u)];

    r60_br_horizon  = r60_horizon_ly;
    r60_br_bands    = num_bands;
    r60_br_z_scroll = (uint8_t)(r60_car_z_total >> 2);
    r60_br_shake_y  = (uint8_t)((r60_car_shake_tm > 0 && (r60_car_shake_tm & 2)) ? 1 : 0);
    r60_br_curve_lo = (uint8_t)(curve_step & 0xFF);
    r60_br_curve_hi = (uint8_t)((uint16_t)curve_step >> 8);
    r60_br_cstep_lo = (uint8_t)(car_step & 0xFF);
    r60_br_cstep_hi = (uint8_t)((uint16_t)car_step >> 8);
    r60_br_cacc_lo  = (uint8_t)(car_acc & 0xFF);
    r60_br_cacc_hi  = (uint8_t)((uint16_t)car_acc >> 8);
    r60_build_road_asm();

    uint8_t last_ly = (uint8_t)(r60_horizon_ly + ((uint8_t)(num_bands - 1u) << 1));
    uint8_t last_sx = r60_raster_scx[last_ly];
    uint8_t base_ty = (uint8_t)(r60_raster_scy[last_ly] + last_ly - 4u);
    r60_raster_scy[last_ly] = (uint8_t)(base_ty - last_ly);
    if (last_ly < 106) {
        r60_raster_scx[102] = last_sx; r60_raster_scy[102] = (uint8_t)(base_ty - 102u);
        r60_raster_scx[104] = last_sx; r60_raster_scy[104] = (uint8_t)(base_ty - 104u);
        r60_raster_scx[106] = last_sx; r60_raster_scy[106] = (uint8_t)(base_ty - 106u);
    }
    if (r60_horizon_ly <= 34) {
        r60_raster_scx[100] = last_sx; r60_raster_scy[100] = (uint8_t)(base_ty - 100u);
    }
}

void r60_rally_start_stage(uint8_t stage_id) {
    if (stage_id >= R60_NUM_STAGES) stage_id = 0;
    r60_cur_stage = stage_id;

    char tmp_nm[14], tmp_sb[14];
    uint8_t start_secs = 45;
    r60_bank0_copy_stage_info(stage_id, tmp_nm, tmp_sb, &start_secs);
    r60_bank0_copy_stage_track(stage_id, r60_cur_track);
    r60_bank0_copy_car_info(r60_cur_car, 0, 0, &r60_car_max_spd_q4, &r60_car_accel_b, &r60_car_drift_b);
    r60_bank0_load_stage_assets(stage_id, r60_cur_car);

    r60_car_speed_q4      = 0;
    r60_car_kmh           = 0;
    r60_car_gear          = 1;
    r60_last_gear         = 1;
    r60_car_x             = 0;
    r60_car_steer         = 0;
    r60_car_drift         = 0;
    r60_car_air_y         = 0;
    r60_air_vel           = 0;
    r60_car_braking       = 0;
    r60_car_offroad       = 0;
    r60_car_shake_tm      = 0;
    r60_car_boost_tm      = 0;
    r60_race_countdown    = 120;

    r60_stage_time_f      = (uint16_t)start_secs * 60u;
    r60_stage_sec         = start_secs;
    r60_stage_dec         = 0;
    r60_stage_sub6        = 6;
    r60_elapsed_f         = 0;
    r60_drift_score       = 0;
    r60_new_record_flag   = 0;
    r60_stage_seg_idx     = 0;
    r60_stage_progress_64 = 0;
    r60_seg_dist          = 0;
    r60_car_z_total       = 0;
    r60_cur_curve_q4      = 0;
    r60_cur_hill_q4       = 0;
    r60_sky_scroll_q4     = 0;
    r60_pace_note_id      = 0;
    r60_pace_flash_tm     = 0;
    r60_checkpoint_tm     = 0;
    r60_last_pace_seg     = 0xFF;
    r60_spawn_acc         = 0;

    memset(r60_road_objs, 0, sizeof(r60_road_objs));
    if (stage_id == 0) {
        spawn_obj(R60_OBJ_ROCK, -68); r60_road_objs[0].z = 7;
        spawn_obj(R60_OBJ_ROCK,  68); r60_road_objs[1].z = 7;
        spawn_obj(R60_OBJ_TREE, -74); r60_road_objs[2].z = 14;
        spawn_obj(R60_OBJ_ROCK,  68); r60_road_objs[3].z = 18;
    } else {
        spawn_obj(R60_OBJ_TREE, -72); r60_road_objs[0].z = 8;
        spawn_obj(R60_OBJ_TREE,  72); r60_road_objs[1].z = 8;
        spawn_obj(R60_OBJ_TREE, -72); r60_road_objs[2].z = 19;
        spawn_obj(R60_OBJ_TREE,  72); r60_road_objs[3].z = 19;
    }

    r60_game_state      = R60_STATE_RACE;
    r60_audio_engine_on = 1;
    r60_audio_rpm       = 18;
    r60_audio_gravel    = 0;

    build_road_raster();
    r60_call_render_init_screen(R60_STATE_RACE);
    r60_raster_enable();
}

static void finish_stage_clear(void) {
    r60_raster_disable();
    r60_audio_engine_on = 0;
    r60_audio_gravel    = 0;
    r60_audio_sfx_checkpoint();

    uint16_t tenths = (uint16_t)(r60_elapsed_f / 6u);
    uint8_t saved_changed = 0;
    if (rally_save.best_time_tenths[r60_cur_stage] == 0 || tenths < rally_save.best_time_tenths[r60_cur_stage]) {
        rally_save.best_time_tenths[r60_cur_stage] = tenths;
        r60_new_record_flag = 1;
        saved_changed = 1;
    }
    if (r60_drift_score > rally_save.best_drift_pts[r60_cur_stage]) {
        rally_save.best_drift_pts[r60_cur_stage] = r60_drift_score;
        saved_changed = 1;
    }
    if (saved_changed) r60_sram_save();

    r60_game_state = R60_STATE_STAGE_CLEAR;
    r60_call_render_init_screen(R60_STATE_STAGE_CLEAR);
}

static void finish_time_up(void) {
    r60_raster_disable();
    r60_audio_engine_on = 0;
    r60_audio_gravel    = 0;
    r60_audio_sfx_crash();

    r60_game_state = R60_STATE_GAMEOVER;
    r60_call_render_init_screen(R60_STATE_GAMEOVER);
}

void r60_rally_update(uint8_t joy, uint8_t joy_pressed) {
    (void)joy_pressed;

    if (r60_car_shake_tm > 0)  r60_car_shake_tm--;
    if (r60_car_boost_tm > 0)  r60_car_boost_tm--;
    if (r60_pace_flash_tm > 0) r60_pace_flash_tm--;
    if (r60_checkpoint_tm > 0) r60_checkpoint_tm--;

    if (r60_race_countdown > 0) {
        if (r60_race_countdown == 120 || r60_race_countdown == 80 || r60_race_countdown == 40) {
            r60_audio_sfx_countdown(0);
        }
        r60_race_countdown--;
        if (r60_race_countdown == 0) {
            r60_audio_sfx_countdown(1);
            if (joy & (J_A | J_UP)) {
                r60_car_speed_q4 = 680;
                r60_car_boost_tm = 24;
            }
        }
        r60_audio_rpm = (joy & (J_A | J_UP)) ? 75 : 20;
        build_road_raster();
        return;
    }

    r60_elapsed_f++;
    if (r60_stage_time_f > 0) {
        r60_stage_time_f--;
        r60_stage_sub6--;
        if (r60_stage_sub6 == 0) {
            r60_stage_sub6 = 6;
            if (r60_stage_dec > 0) {
                r60_stage_dec--;
            } else if (r60_stage_sec > 0) {
                r60_stage_sec--;
                r60_stage_dec = 9;
            }
        }
    } else {
        finish_time_up();
        return;
    }

    r60_car_braking = (joy & J_B) ? 1 : 0;
    uint8_t gas = (joy & (J_A | J_UP)) ? 1 : 0;
    r60_car_offroad = (r60_car_x < -46 || r60_car_x > 46) ? 1 : 0;

    int8_t slope = (int8_t)(r60_cur_hill_q4 >> 4);
    uint16_t base_max = (r60_car_boost_tm > 0) ? (uint16_t)(r60_car_max_spd_q4 + 220u) : r60_car_max_spd_q4;
    if (slope < -1)      base_max += 96u;
    else if (slope > 2)  base_max -= 80u;
    uint16_t max_spd = r60_car_offroad ? 1560u : base_max;

    if (r60_car_braking) {
        if (r60_car_speed_q4 > 28) r60_car_speed_q4 -= 28; else r60_car_speed_q4 = 0;
    } else if (gas) {
        uint16_t accel = (r60_car_speed_q4 < 1200) ? (uint16_t)(24u + r60_car_accel_b) :
                         (r60_car_speed_q4 < 2200) ? (uint16_t)(15u + r60_car_accel_b) :
                                                     (uint16_t)(9u  + (r60_car_accel_b >> 1));
        if (r60_car_boost_tm > 0) accel += 8;
        if (slope < -1) accel += 4;
        if (r60_car_speed_q4 < max_spd) {
            r60_car_speed_q4 += accel;
            if (r60_car_speed_q4 > max_spd) r60_car_speed_q4 = max_spd;
        } else {
            r60_car_speed_q4 -= 18;
        }
    } else {
        if (r60_car_speed_q4 > 12) r60_car_speed_q4 -= 12; else r60_car_speed_q4 = 0;
    }

    r60_car_kmh = (uint8_t)(r60_car_speed_q4 >> 4);

    if      (r60_car_kmh < 48)  { r60_car_gear = 1; r60_audio_rpm = (uint8_t)(20 + r60_car_kmh + (r60_car_kmh >> 1)); }
    else if (r60_car_kmh < 96)  { r60_car_gear = 2; uint8_t d = (uint8_t)(r60_car_kmh - 48);  r60_audio_rpm = (uint8_t)(30 + d + (d >> 1)); }
    else if (r60_car_kmh < 144) { r60_car_gear = 3; uint8_t d = (uint8_t)(r60_car_kmh - 96);  r60_audio_rpm = (uint8_t)(36 + d + (d >> 2)); }
    else                        { r60_car_gear = 4; uint8_t d = (uint8_t)(r60_car_kmh - 144); r60_audio_rpm = (uint8_t)(42 + d + (d >> 2)); }
    if (r60_car_gear > r60_last_gear && r60_car_boost_tm < 6) r60_car_boost_tm = 6;
    r60_last_gear = r60_car_gear;

    int8_t steer = 0;
    if (joy & J_LEFT)  steer = -1;
    if (joy & J_RIGHT) steer =  1;
    r60_car_steer = steer;

    if (r60_car_kmh > 15 && r60_car_air_y == 0) {
        int8_t turn_pwr = (int8_t)(((r60_car_braking || r60_car_drift > 12 || r60_car_drift < -12) ? 3 : 2) + r60_car_drift_b);
        if (steer != 0) {
            r60_car_x += (int8_t)(steer * turn_pwr);
            int8_t drift_inc = (int8_t)((r60_car_braking ? 3 : (r60_car_kmh > 95 ? 2 : 1)) + r60_car_drift_b);
            r60_car_drift += (int8_t)(steer * drift_inc);
            if (r60_car_drift >  30) r60_car_drift =  30;
            if (r60_car_drift < -30) r60_car_drift = -30;
        } else {
            if (r60_car_drift > 22 || r60_car_drift < -22) r60_car_boost_tm = 14;
            if (r60_car_drift > 2)       r60_car_drift -= 3;
            else if (r60_car_drift < -2) r60_car_drift += 3;
            else                         r60_car_drift = 0;
        }

        int8_t c_q0 = (int8_t)(r60_cur_curve_q4 >> 4);
        int8_t cent = (int8_t)(((int16_t)c_q0 * (int16_t)r60_car_kmh) >> 8);
        if ((r60_car_drift > 14 && r60_cur_curve_q4 > 0) || (r60_car_drift < -14 && r60_cur_curve_q4 < 0)) {
            cent >>= 1;
        }
        r60_car_x -= cent;
    } else if (r60_car_air_y == 0) {
        r60_car_drift = 0;
    }

    if (r60_car_x < -64) r60_car_x = -64;
    if (r60_car_x >  64) r60_car_x =  64;

    uint8_t abs_d = (uint8_t)((r60_car_drift < 0) ? -r60_car_drift : r60_car_drift);
    if (r60_car_offroad && r60_car_kmh > 25 && r60_car_air_y == 0) {
        r60_audio_gravel = 3;
        if ((r60_frame_counter & 3) == 0) r60_car_shake_tm = 2;
    } else if (abs_d >= 16 && r60_car_kmh > 65 && r60_car_air_y == 0) {
        r60_audio_gravel = 2;
        if ((r60_frame_counter & 3) == 0 && r60_drift_score < 9990) r60_drift_score += 10;
    } else if (abs_d >= 8 && r60_car_kmh > 50 && r60_car_air_y == 0) {
        r60_audio_gravel = 1;
    } else {
        r60_audio_gravel = 0;
    }

    uint8_t dz = (uint8_t)(r60_car_speed_q4 >> 6);
    r60_car_z_total += dz;
    r60_seg_dist    += dz;

    int8_t cq = (int8_t)(r60_cur_curve_q4 >> 4);
    r60_sky_scroll_q4 += (int16_t)(cq * (int8_t)(dz >> 1));

    TrackSeg *seg = &r60_cur_track[r60_stage_seg_idx];
    uint16_t seg_len_u = (uint16_t)seg->len << 7;

    uint16_t q1 = seg_len_u >> 2;
    uint16_t q2 = seg_len_u >> 1;
    uint16_t q3 = q2 + q1;
    uint8_t sub_q = (r60_seg_dist >= q3) ? 3 : (r60_seg_dist >= q2) ? 2 : (r60_seg_dist >= q1) ? 1 : 0;
    r60_stage_progress_64 = (uint8_t)((r60_stage_seg_idx << 2) | sub_q);
    if (r60_stage_progress_64 > 63) r60_stage_progress_64 = 63;

    if (r60_seg_dist > q2 && r60_stage_seg_idx + 1 < NUM_TRACK_SEGS) {
        uint8_t nxt = (uint8_t)(r60_stage_seg_idx + 1);
        if (nxt != r60_last_pace_seg && r60_cur_track[nxt].pace != 0) {
            r60_last_pace_seg = nxt;
            r60_pace_note_id  = r60_cur_track[nxt].pace;
            r60_pace_flash_tm = 85;
            r60_audio_sfx_pace();
        }
    }

    if (r60_seg_dist >= seg_len_u) {
        r60_seg_dist -= seg_len_u;
        r60_stage_seg_idx++;
        if (r60_stage_seg_idx >= NUM_TRACK_SEGS) {
            finish_stage_clear();
            return;
        }
        seg = &r60_cur_track[r60_stage_seg_idx];

        if (seg->prop == 3) {
            r60_stage_time_f += 900u;
            r60_stage_sec += 15;
            if (r60_stage_sec > 99) r60_stage_sec = 99;
            r60_checkpoint_tm = 75;
            r60_audio_sfx_checkpoint();
            spawn_obj(R60_OBJ_GATE, -58);
            spawn_obj(R60_OBJ_GATE,  58);
        } else if (seg->prop == 4) {
            spawn_obj(R60_OBJ_GATE, -58);
            spawn_obj(R60_OBJ_GATE,  58);
        }
    }

    int16_t tgt_curve = (int16_t)seg->curve << 4;
    if (r60_cur_curve_q4 < tgt_curve) r60_cur_curve_q4 += 2;
    else if (r60_cur_curve_q4 > tgt_curve) r60_cur_curve_q4 -= 2;

    int16_t tgt_hill = (int16_t)seg->hill << 4;
    if (r60_cur_hill_q4 < tgt_hill) r60_cur_hill_q4 += 3;
    else if (r60_cur_hill_q4 > tgt_hill) r60_cur_hill_q4 -= 3;

    if (seg->hill >= 4 && r60_car_kmh > 115 && r60_car_air_y == 0 && r60_seg_dist < 180) {
        r60_air_vel = 5;
        r60_car_air_y = 1;
    }
    if (r60_car_air_y > 0 || r60_air_vel != 0) {
        int8_t ny = (int8_t)r60_car_air_y + r60_air_vel;
        if ((r60_frame_counter & 1) == 0) r60_air_vel--;
        if (ny <= 0) {
            r60_car_air_y = 0;
            r60_air_vel   = 0;
            r60_car_shake_tm = 8;
        } else {
            r60_car_air_y = (uint8_t)ny;
        }
    }

    r60_spawn_acc += dz;
    if (r60_spawn_acc >= 86) {
        r60_spawn_acc -= 86;
        if (seg->prop == 1) {
            int8_t out_side = (seg->curve > 0) ? -64 : 64;
            spawn_obj(R60_OBJ_CHEVRON, out_side);
            spawn_obj((r60_cur_stage == 0) ? R60_OBJ_ROCK : R60_OBJ_TREE, (int8_t)(-out_side));
        } else if (seg->prop == 2) {
            spawn_obj(R60_OBJ_ROCK, -68);
            spawn_obj(R60_OBJ_ROCK,  68);
        } else if (seg->prop == 5) {
            spawn_obj((r60_frame_counter & 16) ? R60_OBJ_TREE : R60_OBJ_ROCK, -68);
            spawn_obj((r60_frame_counter & 32) ? R60_OBJ_TREE : R60_OBJ_ROCK,  68);
        } else if (seg->prop == 6) {
            spawn_obj(R60_OBJ_TREE, -68);
            spawn_obj(R60_OBJ_ROCK,  68);
        } else if (seg->prop == 7) {
            spawn_obj(R60_OBJ_ROCK, -68);
            spawn_obj(R60_OBJ_TREE,  68);
        } else {
            spawn_obj(R60_OBJ_TREE, -68);
            spawn_obj(R60_OBJ_TREE,  68);
        }
    }

    R60RoadObj *o = r60_road_objs;
    for (uint8_t i = 0; i < R60_MAX_OBJS; i++, o++) {
        uint8_t ot = o->type;
        if (ot == R60_OBJ_NONE) continue;

        uint8_t oz = o->z;
        uint8_t z_step = (oz < 8) ? (dz >> 3) : (oz < 18) ? (dz >> 2) : (dz >> 1);
        if (z_step == 0 && dz > 4) z_step = 1;
        o->sub_z += z_step;
        if (o->sub_z >= 5) {
            oz++;
            o->sub_z -= 5;
        }
        o->z = oz;

        if (oz >= (uint8_t)(r60_cur_road_bands - 5) && oz <= (uint8_t)(r60_cur_road_bands - 1) && r60_car_air_y < 6) {
            int8_t dx = (int8_t)(o->lane - r60_car_x);
            if (dx < 0) dx = (int8_t)(-dx);
            if ((ot == R60_OBJ_TREE || ot == R60_OBJ_ROCK || ot == R60_OBJ_CHEVRON) && dx < 14) {
                r60_car_speed_q4 >>= 1;
                r60_car_shake_tm = 12;
                r60_audio_sfx_crash();
                o->type = R60_OBJ_NONE;
                continue;
            }
        }

        if (oz >= r60_cur_road_bands) {
            o->type = R60_OBJ_NONE;
        }
    }

    build_road_raster();
}
