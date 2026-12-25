#ifndef PLAYER_H
#define PLAYER_H

#include <stdint.h>
#include <gb/gb.h>

#define MODE_RIVAL      0
#define MODE_TIMEATTACK 1

typedef struct {
    uint16_t track_pos;      /* 9.7 fixed point segment (0 .. 359.99) */
    int16_t  player_x;       /* Lateral offset from trail center (-96..+96) */
    int16_t  vx;             /* Lateral velocity (4.4 fixed point) */
    int16_t  player_y;       /* Height above trail in px (0..64) */
    int16_t  vy;             /* Vertical velocity (4.4 fixed point) */
    uint16_t speed_fp;       /* Forward speed (0..180 -> 0..69 km/h) */
    int8_t   lean;           /* -2 (hard left) .. +2 (hard right) */
    uint8_t  braking;        /* 1 if DOWN brake / loam drift */
    uint8_t  next_pedal;     /* 0 = expects A next, 1 = expects B next */
    uint8_t  pedal_ready;    /* 1 if coasting (either A or B starts crank!) */
    uint8_t  pedal_anim;     /* >0 crank stroke animation timer */
    uint8_t  coast_tick;     /* Rolling drag sub-counter on flat coast */
    uint8_t  whipping;       /* 1 if holding A/B in mid-air */
    uint8_t  whip_frames;    /* Frames held in whip during current jump */
    uint8_t  whip_charged;   /* 1 if whip is ready to stomp upon release */
    uint8_t  air_frames;     /* Current jump airtime in frames */
    uint8_t  preload_timer;  /* Frames of jump preload window */

    uint8_t  flow;           /* 0..64 momentum flow bonus */
    uint8_t  crash_timer;    /* >0 during OTB tumble wipeout */
    uint8_t  invuln_timer;   /* >0 brief post-crash invulnerability */
    int8_t   shake_x;
    int8_t   shake_y;
    uint8_t  shake_timer;
    uint8_t  sparkle_timer;  /* >0 after stomped whip / clean hop */
    uint8_t  roost_timer;    /* >0 while drifting or carving hard */
    uint8_t  land_timer;     /* >0 for a few frames after touchdown (squash) */

    /* Run telemetry & stats */
    uint8_t  mode;           /* MODE_RIVAL or MODE_TIMEATTACK */
    uint8_t  countdown;      /* 90..0 (3-2-1-DROP IN!) */
    uint8_t  finished;       /* 1 once crossed TRAIL_FINISH_SEG */
    uint8_t  sector_idx;     /* 0..4 current Bad Blood sector */
    uint16_t run_frames;     /* Elapsed run time in game frames */
    uint8_t  clk_sub;        /* Incremental digital clock (zero division!) */
    uint8_t  clk_tenths;
    uint8_t  clk_secs;
    uint8_t  clk_mins;
    uint8_t  top_speed_kmh;  /* Peak km/h achieved */
    uint8_t  max_air_frames; /* Longest airtime in frames */
    uint8_t  tricks_stomped; /* Stomped whips + clean root hops */
    uint8_t  crashes;        /* Crash count */

    /* Callout popup message in WRAM (bank-safe for HUD!) */
    char     callout_buf[14];
    uint8_t  callout_timer;

    /* Rival shredder state (MODE_RIVAL) */
    uint16_t rival_pos;      /* 9.7 fixed point segment */
    int16_t  rival_x;        /* Lateral offset */
    uint16_t rival_speed_fp;

    /* Last triggered obstacle segment */
    uint16_t last_hit_seg;
} PlayerState;

extern PlayerState g_player;

void player_init(uint8_t mode) BANKED;
void player_update(uint8_t keys, uint8_t keys_pressed) BANKED;
uint8_t player_get_speed_kmh(void) BANKED;
uint16_t player_get_elev_ft(void) BANKED;
int16_t player_get_rival_gap_m(void) BANKED;

#endif /* PLAYER_H */
