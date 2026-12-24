#ifndef R60_ASSETS_H
#define R60_ASSETS_H

#include <stdint.h>

#define R60_ASSETS_BANK      10
#define R60_STAGE0_BANK      11
#define R60_STAGE1_BANK      12
#define R60_STAGE2_BANK      13
#define R60_CARS_BANK        14
#define R60_NUM_STAGES       3
#define R60_NUM_CARS         3

#define R60_HUD_TILE_COUNT     72
#define R60_COCKPIT_TILE_START 72
#define R60_GPS_TILE_START     119
#define R60_GPS_TILE_COUNT     9
#define R60_SHARED_OBJ_COUNT   82
#define R60_PROP_OBJ_START     208
#define R60_PROP_OBJ_COUNT     23
#define R60_ROAD_BANDS_MAX     36

#define R60_T_SPACE   0
#define R60_T_DIGIT_0 1
#define R60_T_CHAR_A  11
#define R60_T_COLON   37
#define R60_T_DASH    38
#define R60_T_SLASH   39
#define R60_T_PLUS    40
#define R60_T_BANG    41
#define R60_T_DOT     42
#define R60_T_GT      43
#define R60_T_LT      44
#define R60_T_CARET   45
#define R60_T_STAR    46
#define R60_T_APOS    47

#define R60_T_BOX_TL  48
#define R60_T_BOX_T   49
#define R60_T_BOX_TR  50
#define R60_T_BOX_L   51
#define R60_T_BOX_R   52
#define R60_T_BOX_BL  53
#define R60_T_BOX_B   54
#define R60_T_BOX_BR  55
#define R60_T_RPM_0   56
#define R60_T_CHECKER 64
#define R60_T_STRIPE  65

/* Shared OBJ Sprite Tiles (VRAM Bank 0: 0..207) */
#define R60_SPR_DUST_0         68
#define R60_SPR_DUST_1         72
#define R60_SPR_DUST_2         76
#define R60_SPR_GPS_BLIP_A     80
#define R60_SPR_GPS_BLIP_B     81

/* Stage-Specific Prop Sprite Tiles (VRAM Bank 0: 208..230) */
#define R60_SPR_TREE_FAR       208
#define R60_SPR_TREE_MID       209
#define R60_SPR_TREE_NEAR      213
#define R60_SPR_CHEV_FAR       219
#define R60_SPR_CHEV_NEAR      220
#define R60_SPR_ROCK_FAR       224
#define R60_SPR_ROCK_NEAR      225
#define R60_SPR_GATE_POST      229

/* Bank 10: Shared HUD, 5-Angle Steering Wheel, LUTs & Music */
extern const uint8_t  hud_tile_data[1152];
extern const uint8_t  shared_obj_data[1312];
extern const uint8_t  wheel_pose_cnt[3];
extern const uint16_t wheel_pose_off[3];
extern const uint8_t  wheel_sprite_tbl[296];
extern const uint16_t title_bg_pals[32];
extern const uint8_t  road_z_lut[36];
extern const uint8_t  road_hw_lut[36];
extern const uint8_t  inv_bands_lut[19];
extern const int8_t   small_hill_sin[32];
extern const uint16_t note_freq_lut[73];
extern const uint8_t  engine_wave_ram[16];
extern const uint8_t  rally_music_ch1[128];
extern const uint8_t  rally_music_ch2[128];

/* Banks 11..13: Per-Stage Panoramas, 72px Hill Roads, Real 24x24 GPS Mini-Maps & Props */
extern const uint16_t stage0_v1_cnt;
extern const uint8_t  stage0_v1_tiles[4096];
extern const uint8_t  stage0_sky_t[160], stage0_sky_a[160];
extern const uint8_t  stage0_road_t[576], stage0_road_a[576];
extern const uint8_t  stage0_gps_tiles[144], stage0_gps_xy[128];
extern const uint8_t  stage0_prop_obj[368];
extern const uint16_t stage0_bg_pal[32], stage0_obj_pal[32], stage0_copper_sky[64];

extern const uint16_t stage1_v1_cnt;
extern const uint8_t  stage1_v1_tiles[4096];
extern const uint8_t  stage1_sky_t[160], stage1_sky_a[160];
extern const uint8_t  stage1_road_t[576], stage1_road_a[576];
extern const uint8_t  stage1_gps_tiles[144], stage1_gps_xy[128];
extern const uint8_t  stage1_prop_obj[368];
extern const uint16_t stage1_bg_pal[32], stage1_obj_pal[32], stage1_copper_sky[64];

extern const uint16_t stage2_v1_cnt;
extern const uint8_t  stage2_v1_tiles[4096];
extern const uint8_t  stage2_sky_t[160], stage2_sky_a[160];
extern const uint8_t  stage2_road_t[576], stage2_road_a[576];
extern const uint8_t  stage2_gps_tiles[144], stage2_gps_xy[128];
extern const uint8_t  stage2_prop_obj[368];
extern const uint16_t stage2_bg_pal[32], stage2_obj_pal[32], stage2_copper_sky[64];

/* Bank 14: 3 Playable WRC Cars (Unique Dashboards, Hoods, Wheels, Gloves & Handling!) */
extern const uint8_t  car0_tile_cnt, car1_tile_cnt, car2_tile_cnt;
extern const uint8_t  car0_tiles[752], car1_tiles[752], car2_tiles[752];
extern const uint8_t  car0_win_t[100], car0_win_a[100];
extern const uint8_t  car1_win_t[100], car1_win_a[100];
extern const uint8_t  car2_win_t[100], car2_win_a[100];
extern const uint16_t car0_hood_pal[4], car0_dash_pal[4], car0_wheel_pal[4], car0_glove_pal[4];
extern const uint16_t car1_hood_pal[4], car1_dash_pal[4], car1_wheel_pal[4], car1_glove_pal[4];
extern const uint16_t car2_hood_pal[4], car2_dash_pal[4], car2_wheel_pal[4], car2_glove_pal[4];
extern const char     car_names[3][12];
extern const char     car_specs[3][14];
extern const uint16_t car_max_spd[3];
extern const uint8_t  car_accel_add[3];
extern const uint8_t  car_drift_add[3];

#endif /* R60_ASSETS_H */
