#ifndef R60_COMMON_H
#define R60_COMMON_H

#include <stdint.h>

/* Rally 60 Game States */
#define R60_STATE_TITLE       0
#define R60_STATE_RACE        1
#define R60_STATE_STAGE_CLEAR 2
#define R60_STATE_GAMEOVER    3

/* Shared State (Bank 0 WRAM) */
extern uint8_t           r60_game_state;
extern uint8_t           r60_cur_stage;
extern uint8_t           r60_cur_car;
extern uint8_t           r60_title_cursor;
extern uint8_t           r60_title_row;      /* 0=STAGE, 1=CAR */
extern volatile uint16_t r60_vbl_ticks;
extern uint16_t          r60_frame_counter;
extern uint8_t           r60_measured_fps;

/* HBlank LYC Per-Band Raster Buffers (even lines 0, 2, ..., 106!) */
extern volatile uint8_t  r60_raster_active;
extern volatile uint8_t  r60_cockpit_wy;
extern uint8_t           r60_raster_scx[144];
extern uint8_t           r60_raster_scy[144];
extern uint16_t          r60_raster_copper[64];
extern uint16_t          r60_wram_hood_pal[4];
extern uint16_t          r60_wram_dash_pal[4];

/* Fast WRAM LUTs copied from Banks 10..14 */
extern uint8_t           r60_wram_road_z[36];
extern uint8_t           r60_wram_road_hw[36];
extern uint8_t           r60_wram_inv_bands[19];
extern int8_t            r60_wram_hill_sin[32];
extern uint8_t           r60_wram_gps_xy[128];
extern uint8_t           r60_wram_wheel_cnt[3];
extern uint16_t          r60_wram_wheel_off[3];
extern uint8_t           r60_wram_wheel_tbl[320];

/* Direct shadow_OAM macros */
#define R60_SET_OAM(idx, sx, sy, t, p) do { \
    uint8_t _oi = (idx); \
    shadow_OAM[_oi].y = (sy); \
    shadow_OAM[_oi].x = (sx); \
    shadow_OAM[_oi].tile = (t); \
    shadow_OAM[_oi].prop = (p); \
} while (0)

#define R60_HIDE_OAM(idx) do { \
    uint8_t _oi = (idx); \
    shadow_OAM[_oi].y = 0; \
    shadow_OAM[_oi].x = 0; \
} while (0)

#endif /* R60_COMMON_H */
