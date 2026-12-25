#pragma bank 20
#include <gb/gb.h>
#include <string.h>
#include "bb_player.h"
#include "bb_trail_data.h"
#include "bb_engine3d.h"
#include "bb_audio.h"

PlayerState g_player;

static const char *const SECTOR_CALLOUTS[5] = {
    "ROCK ROLL!",
    "ROOTY WOODS",
    "FLOW BERMS!",
    "CEDAR BRIDGE",
    "-47% CHUTE!!"
};

static const uint16_t SECTOR_STARTS[5] = { 0, 68, 144, 226, 284 };

static void set_callout(const char *msg, uint8_t frames) {
    uint8_t i = 0;
    while (msg[i] && i < 13) {
        g_player.callout_buf[i] = msg[i];
        i++;
    }
    g_player.callout_buf[i] = '\0';
    g_player.callout_timer  = frames;
}

static void trigger_crash(void) {
    g_player.crash_timer  = 34;
    g_player.invuln_timer = 56;
    g_player.shake_timer  = 14;
    g_player.speed_fp     = g_player.speed_fp >> 2;
    g_player.vx           = 0;
    g_player.player_y     = 0;
    g_player.vy           = 0;
    g_player.whipping     = 0;
    g_player.whip_charged = 0;
    g_player.flow         = (g_player.flow > 24) ? (g_player.flow - 24) : 0;
    g_player.crashes++;
    set_callout("WIPEOUT!!", 40);
    bb_audio_play_sfx(SFX_CRASH);
}

void player_init(uint8_t mode) BANKED {
    memset(&g_player, 0, sizeof(g_player));
    g_player.mode           = mode;
    g_player.countdown      = 90; /* Crisp 3-2-1-DROP IN! */
    g_player.pedal_ready    = 1;  /* Either A or B starts cranking */
    g_player.last_hit_seg   = 0xFFFFU;
    g_player.rival_pos      = (3U << 7);
    g_player.rival_x        = 16;
    g_player.rival_speed_fp = 0;
    set_callout("PEDAL A-B!", 36);
}

uint8_t player_get_speed_kmh(void) BANKED {
    /* Map speed_fp (0..180) cleanly to authentic 0..69 km/h */
    uint16_t kmh = (uint16_t)((g_player.speed_fp * 3U) >> 3);
    if (kmh > 69U) kmh = 69U;
    return (uint8_t)kmh;
}

uint16_t player_get_elev_ft(void) BANKED {
    uint16_t seg = g_player.track_pos >> 7;
    if (seg >= TRAIL_NUM_SEGMENTS) seg = TRAIL_NUM_SEGMENTS - 1U;
    return trail_segments[seg].elevation_ft;
}

int16_t player_get_rival_gap_m(void) BANKED {
    int16_t diff_seg = (int16_t)(g_player.track_pos >> 7) - (int16_t)(g_player.rival_pos >> 7);
    int16_t m = diff_seg + (diff_seg >> 1);
    if (m >  99) m =  99;
    if (m < -99) m = -99;
    return m;
}

static void update_rival(void) {
    if (g_player.mode != MODE_RIVAL) return;

    uint16_t rseg = g_player.rival_pos >> 7;
    if (rseg >= TRAIL_NUM_SEGMENTS - 1U) return;

    const TrailSegment *seg = &trail_segments[rseg];
    int16_t slope = seg->slope;

    /* Rival also speeds up on steep chutes and slows on uphill rollers! */
    uint16_t target_spd = 104U;
    if (slope <= -32)      target_spd = 148U;
    else if (slope <= -18) target_spd = 124U;
    else if (slope > 4)    target_spd = 74U; /* Uphill climb! */

    int16_t gap = (int16_t)(g_player.track_pos >> 7) - (int16_t)rseg;
    if (gap > 8)   target_spd += 20U;
    if (gap < -14) target_spd -= 18U;

    if (g_player.rival_speed_fp < target_spd)      g_player.rival_speed_fp += 2;
    else if (g_player.rival_speed_fp > target_spd) g_player.rival_speed_fp -= 2;

    g_player.rival_pos += (g_player.rival_speed_fp >> 2);
    if ((g_player.rival_pos >> 7) >= TRAIL_NUM_SEGMENTS - 1U) {
        g_player.rival_pos = ((uint16_t)(TRAIL_NUM_SEGMENTS - 1U)) << 7;
    }

    int16_t desired_x = (int16_t)(seg->curve >> 2);
    uint16_t look = rseg + 4U;
    if (look < TRAIL_NUM_SEGMENTS) {
        uint8_t ob = trail_segments[look].obstacle;
        if ((ob & 0x0FU) == OBS_BOULDER) {
            int16_t ob_x = ((int16_t)(ob >> 4) - 7) * 7;
            desired_x = (ob_x >= 0) ? -22 : 22;
        }
    }
    if (g_player.rival_x < desired_x)      g_player.rival_x += 2;
    else if (g_player.rival_x > desired_x) g_player.rival_x -= 2;
}

void player_update(uint8_t keys, uint8_t keys_pressed) BANKED {
    /* Screen shake */
    if (g_player.shake_timer > 0) {
        g_player.shake_timer--;
        uint8_t mag = (g_player.shake_timer > 6) ? 3 : 1;
        g_player.shake_x = (g_player.shake_timer & 1) ? (int8_t)mag : (int8_t)-mag;
        g_player.shake_y = (g_player.shake_timer & 2) ? (int8_t)mag : (int8_t)-mag;
    } else {
        g_player.shake_x = 0;
        g_player.shake_y = 0;
    }

    if (g_player.callout_timer > 0) g_player.callout_timer--;
    if (g_player.sparkle_timer > 0) g_player.sparkle_timer--;
    if (g_player.roost_timer   > 0) g_player.roost_timer--;
    if (g_player.land_timer    > 0) g_player.land_timer--;
    if (g_player.invuln_timer  > 0) g_player.invuln_timer--;
    if (g_player.preload_timer > 0) g_player.preload_timer--;
    if (g_player.pedal_anim    > 0) g_player.pedal_anim--;

    /* 3 - 2 - 1 - DROP IN! Countdown */
    if (g_player.countdown > 0) {
        g_player.countdown--;
        if (g_player.countdown == 72) {
            set_callout("3... A/B!", 22);
            bb_audio_play_sfx(SFX_BEEP);
        } else if (g_player.countdown == 48) {
            set_callout("2... A/B!", 22);
            bb_audio_play_sfx(SFX_BEEP);
        } else if (g_player.countdown == 24) {
            set_callout("1... A/B!", 22);
            bb_audio_play_sfx(SFX_BEEP);
        } else if (g_player.countdown == 0) {
            set_callout("DROP IN!!", 34);
            bb_audio_play_sfx(SFX_GO);
            /* Initial push off the trailhead; crank A-B-A-B to accelerate! */
            g_player.speed_fp = (keys & (J_A | J_B)) ? 54U : 28U;
        }
        return;
    }

    /* Post-finish coast down */
    if (g_player.finished) {
        if (g_player.speed_fp > 4) g_player.speed_fp -= 3;
        else g_player.speed_fp = 0;
        if ((g_player.track_pos >> 7) < TRAIL_NUM_SEGMENTS - 2U) {
            g_player.track_pos += (g_player.speed_fp >> 2);
        }
        g_player.lean = 0;
        return;
    }

    g_player.run_frames++;
    /* Incremental 20Hz-calibrated digital stopwatch (2 frames = 0.1s) */
    if (++g_player.clk_sub >= 2U) {
        g_player.clk_sub = 0;
        if (++g_player.clk_tenths >= 10U) {
            g_player.clk_tenths = 0;
            if (++g_player.clk_secs >= 60U) {
                g_player.clk_secs = 0;
                if (g_player.clk_mins < 9U) g_player.clk_mins++;
            }
        }
    }
    update_rival();

    uint16_t cur_idx = g_player.track_pos >> 7;
    if (cur_idx >= TRAIL_NUM_SEGMENTS) cur_idx = TRAIL_NUM_SEGMENTS - 1U;
    const TrailSegment *seg = &trail_segments[cur_idx];

    uint8_t width_cls = (seg->surface_flags >> 2) & 0x03U;
    uint8_t half_w    = engine3d_half_width_class(width_cls);
    uint8_t is_berm   = (seg->surface_flags & FLAG_BERM) ? 1 : 0;

    /* Sector callouts */
    if (g_player.sector_idx < 4 && cur_idx >= SECTOR_STARTS[g_player.sector_idx + 1]) {
        g_player.sector_idx++;
        set_callout(SECTOR_CALLOUTS[g_player.sector_idx], 48);
        bb_audio_play_sfx(SFX_SECTOR);
    }

    /* Wipeout recovery */
    if (g_player.crash_timer > 0) {
        g_player.crash_timer--;
        if (g_player.player_x > 4) g_player.player_x -= 2;
        else if (g_player.player_x < -4) g_player.player_x += 2;
        if (g_player.speed_fp > 20) g_player.speed_fp -= 2;
        g_player.track_pos += (g_player.speed_fp >> 3);
        g_player.lean = 0;
        return;
    }

    uint8_t airborne = (g_player.player_y > 0) ? 1 : 0;

    /* ---- STEERING, CARVING & DOWN BRAKE ---- */
    g_player.braking = (!airborne && (keys & J_DOWN)) ? 1 : 0;

    int8_t steer_dir = 0;
    if (keys & J_LEFT)  steer_dir = -1;
    if (keys & J_RIGHT) steer_dir =  1;

    int16_t steer_accel = airborne ? 3 : (g_player.braking ? 12 : 9);
    if (steer_dir < 0) {
        g_player.vx -= steer_accel;
        g_player.lean = (g_player.vx < -26) ? -2 : -1;
    } else if (steer_dir > 0) {
        g_player.vx += steer_accel;
        g_player.lean = (g_player.vx > 26) ? 2 : 1;
    } else {
        g_player.vx -= (g_player.vx >> 2);
        if (g_player.vx > -3 && g_player.vx < 3) g_player.vx = 0;
        g_player.lean = 0;
    }

    int16_t max_vx = g_player.braking ? 54 : 44;
    if (g_player.vx < -max_vx) g_player.vx = -max_vx;
    if (g_player.vx >  max_vx) g_player.vx =  max_vx;

    /* Centrifugal corner force + berm railing bonus */
    int16_t cent = 0;
    if (!airborne) {
        cent = ((int16_t)seg->curve * (int16_t)(g_player.speed_fp >> 3)) >> 6;
        if (is_berm && ((seg->curve > 8 && steer_dir > 0) || (seg->curve < -8 && steer_dir < 0))) {
            cent = cent >> 2;
            if ((g_player.run_frames & 7U) == 0U && g_player.flow < 64) {
                g_player.flow += 2;
                if (g_player.flow > 64) g_player.flow = 64;
            }
            g_player.roost_timer = 4;
        }
    }

    g_player.player_x += (g_player.vx >> 4) - (cent >> 2);
    if (g_player.player_x < -96) g_player.player_x = -96;
    if (g_player.player_x >  96) g_player.player_x =  96;

    if (!airborne && (g_player.braking || g_player.lean == -2 || g_player.lean == 2) && g_player.speed_fp > 36) {
        g_player.roost_timer = 5;
        if (g_player.braking && (g_player.run_frames & 5U) == 0U) {
            bb_audio_play_sfx(SFX_SKID);
        }
    }

    /* ---- ALTERNATING A-B-A-B PEDALING + REAL SLOPE COASTING & UPHILL DRAG ---- */
    int16_t abs_x = (g_player.player_x < 0) ? -g_player.player_x : g_player.player_x;
    uint8_t off_trail = (!airborne && abs_x > (int16_t)(half_w + 5)) ? 1 : 0;
    int8_t  slope = seg->slope; /* negative = downhill, 0 = flat, positive = uphill */

    /* 1. Alternating A -> B -> A -> B crank power strokes when grounded! */
    if (!airborne && !g_player.braking) {
        uint8_t hit_a = (keys_pressed & J_A) ? 1 : 0;
        uint8_t hit_b = (keys_pressed & J_B) ? 1 : 0;
        uint8_t good_stroke = 0;

        if (hit_a && (g_player.next_pedal == 0 || g_player.pedal_ready)) {
            good_stroke = 1;
            g_player.next_pedal = 1; /* Expect B next! */
            g_player.pedal_ready = 0;
        } else if (hit_b && (g_player.next_pedal == 1 || g_player.pedal_ready)) {
            good_stroke = 1;
            g_player.next_pedal = 0; /* Expect A next! */
            g_player.pedal_ready = 0;
        } else if (hit_a || hit_b) {
            /* Repeated same-side button tap gives only a tiny stutter */
            if (g_player.speed_fp < 72U) g_player.speed_fp += 2U;
        }

        if (good_stroke) {
            uint16_t pedal_cap = off_trail ? 72U : (146U + (uint16_t)(g_player.flow >> 2));
            if (slope <= -30) pedal_cap = 178U;
            if (g_player.speed_fp < pedal_cap) {
                /* Strong low-end torque & uphill punch, tapering smoothly near top gear */
                uint8_t boost = (g_player.speed_fp < 80U) ? 16U : ((g_player.speed_fp < 125U) ? 11U : 7U);
                g_player.speed_fp += boost;
                if (g_player.speed_fp > pedal_cap) g_player.speed_fp = pedal_cap;
            }
            g_player.pedal_anim = 6;
            if (g_player.flow < 64) g_player.flow++;
            bb_audio_play_sfx(SFX_PEDAL);
        }

        /* If not pedaling for a moment, allow either A or B to resume smoothly */
        if (g_player.pedal_anim == 0) {
            g_player.pedal_ready = 1;
        }
    }

    /* 2. Authentic Slope Gravity & Coasting Physics! */
    if (!airborne) {
        if (g_player.braking) {
            /* DOWN: Strong rear disc brake! */
            if (g_player.speed_fp > 8U) g_player.speed_fp -= 7U;
            else g_player.speed_fp = 0;
        } else if (off_trail) {
            /* Deep rainforest ferns & mud scrub speed */
            if (g_player.speed_fp > 46U) g_player.speed_fp -= 4U;
            if ((g_player.run_frames & 3U) == 0U) {
                g_player.shake_timer = 2;
                if (g_player.flow > 0) g_player.flow--;
            }
            if (abs_x > (int16_t)(half_w + 34) && g_player.speed_fp > 40U && g_player.invuln_timer == 0) {
                trigger_crash();
                return;
            }
        } else if (slope > 0) {
            /* UPHILL CLIMB (+grade): Gravity slows you down — must pedal A-B-A-B! */
            uint8_t uphill_drag = (uint8_t)(1U + ((uint8_t)slope >> 2)); /* 1..5 per tick */
            if (g_player.speed_fp > (uint16_t)(18U + uphill_drag)) {
                g_player.speed_fp -= uphill_drag;
            } else if (g_player.speed_fp > 16U) {
                g_player.speed_fp = 16U; /* Slow crawl if you stop pedaling uphill */
            }
            if (g_player.speed_fp < 56U && g_player.callout_timer == 0) {
                set_callout("PEDAL A-B!!", 24);
            }
        } else if (slope >= -6) {
            /* FLAT / GENTLE COAST: Smooth long coast with minimal rolling resistance! */
            g_player.coast_tick++;
            if (g_player.coast_tick >= 6U) {
                g_player.coast_tick = 0;
                if (g_player.speed_fp > 24U) g_player.speed_fp--;
            }
        } else {
            /* DOWNHILL COAST & GRAVITY ACCELERATION!
             * Deeper negative slope -> faster natural gravity coast terminal speed! */
            uint16_t neg_s = (uint16_t)(-slope); /* 7..47 */
            uint16_t coast_target = 68U + (neg_s << 1); /* -15%->98 (36kmh), -34%->136 (51kmh), -47%->162 (61kmh)! */
            if (coast_target > 168U) coast_target = 168U;

            if (g_player.speed_fp < coast_target) {
                /* Gravity accelerates you automatically downhill! */
                uint8_t grav_acc = (uint8_t)(neg_s >> 3); /* 1..5 */
                if (grav_acc < 1U) grav_acc = 1U;
                g_player.speed_fp += grav_acc;
                if (g_player.speed_fp > coast_target) g_player.speed_fp = coast_target;
            } else if (g_player.speed_fp > coast_target + 18U) {
                /* Gentle aero drag only when sprinting well above downhill coast speed */
                if ((g_player.run_frames & 3U) == 0U) g_player.speed_fp--;
            }
        }
    } else {
        /* Airborne: minimal air drag! */
        if (g_player.speed_fp > 40U && (g_player.run_frames & 7U) == 0U) {
            g_player.speed_fp--;
        }
    }

    uint8_t kmh = player_get_speed_kmh();
    if (kmh > g_player.top_speed_kmh) g_player.top_speed_kmh = kmh;

    /* ---- UP = JUMP / BUNNY HOP / KICKER PRELOAD ---- */
    if (keys_pressed & J_UP) {
        if (!airborne) {
            g_player.vy = 72;
            g_player.player_y = 2;
            g_player.preload_timer = 10;
            g_player.whip_frames = 0;
            g_player.whip_charged = 0;
            g_player.air_frames = 0;
            bb_audio_play_sfx(SFX_HOP);
        } else {
            g_player.preload_timer = 8;
        }
    }

    if (airborne || g_player.vy > 0) {
        g_player.air_frames++;
        if (g_player.air_frames > g_player.max_air_frames) {
            g_player.max_air_frames = g_player.air_frames;
        }

        /* Mid-air A or B = TAIL WHIP TRICK! Hold to whip, release before landing to STOMP! */
        if ((keys & (J_A | J_B)) && g_player.player_y >= 8) {
            if (!g_player.whipping) {
                bb_audio_play_sfx(SFX_WHIP);
            }
            g_player.whipping = 1;
            if (g_player.whip_frames < 250) g_player.whip_frames++;
            if (g_player.whip_frames >= 6) {
                g_player.whip_charged = 1;
            }
        } else {
            g_player.whipping = 0;
        }

        g_player.player_y += (g_player.vy >> 4);
        g_player.vy -= 7;

        if (g_player.player_y <= 0) {
            g_player.player_y = 0;
            g_player.vy = 0;

            if (g_player.whip_charged) {
                if (!g_player.whipping) {
                    g_player.speed_fp += 24;
                    if (g_player.speed_fp > 180) g_player.speed_fp = 180;
                    g_player.flow = (g_player.flow + 18 > 64) ? 64 : (g_player.flow + 18);
                    g_player.tricks_stomped++;
                    g_player.sparkle_timer = 20;
                    set_callout("STOMPED WHIP!", 40);
                    bb_audio_play_sfx(SFX_STOMP);
                } else {
                    g_player.speed_fp = (g_player.speed_fp > 28) ? (g_player.speed_fp - 22) : 28;
                    g_player.shake_timer = 8;
                    set_callout("SKETCHY LAND!", 32);
                    bb_audio_play_sfx(SFX_ROOT);
                }
            } else if (g_player.air_frames >= 16) {
                g_player.flow = (g_player.flow + 8 > 64) ? 64 : (g_player.flow + 8);
                g_player.roost_timer = 8;
            }
            /* Landing compression: suspension squash for a few frames,
             * deeper the longer the air was. */
            if (g_player.air_frames >= 8) g_player.land_timer = 6;
            g_player.whipping = 0;
            g_player.whip_charged = 0;
            g_player.whip_frames = 0;
            g_player.air_frames = 0;
        }
    }

    /* ---- ADVANCE DOWN BAD BLOOD ---- */
    uint16_t step = g_player.speed_fp >> 2;
    if (step == 0 && g_player.speed_fp > 0) step = 1;
    g_player.track_pos += step;

    uint16_t new_seg = g_player.track_pos >> 7;
    if (new_seg >= TRAIL_FINISH_SEG) {
        g_player.finished = 1;
        set_callout("FINISH!!", 90);
        bb_audio_play_sfx(SFX_FINISH);
        return;
    }

    /* ---- OBSTACLES & WOODEN KICKER RAMPS ---- */
    if (new_seg != g_player.last_hit_seg && new_seg < TRAIL_NUM_SEGMENTS) {
        uint8_t ob = trail_segments[new_seg].obstacle;
        uint8_t otype = ob & 0x0FU;
        if (otype != OBS_NONE) {
            int16_t ob_lane = ((int16_t)(ob >> 4) - 7) * 7;
            int16_t dx = g_player.player_x - ob_lane;
            if (dx < 0) dx = -dx;

            if (otype == OBS_KICKER) {
                if (dx <= 26 && g_player.player_y < 14) {
                    g_player.last_hit_seg = new_seg;
                    uint8_t boosted = (g_player.preload_timer > 0 || (keys & J_UP)) ? 1 : 0;
                    g_player.vy = boosted ? 128 : 104;
                    g_player.player_y = 4;
                    g_player.air_frames = 0;
                    g_player.whip_frames = 0;
                    g_player.whip_charged = 0;
                    g_player.speed_fp += boosted ? 18 : 10;
                    if (g_player.speed_fp > 180) g_player.speed_fp = 180;
                    set_callout(boosted ? "SUPER SEND!!" : "BIG AIR! A/B", 40);
                    bb_audio_play_sfx(SFX_LAUNCH);
                }
            } else if (otype == OBS_ROOT) {
                if (dx <= 28) {
                    g_player.last_hit_seg = new_seg;
                    if (g_player.player_y >= 6) {
                        g_player.flow = (g_player.flow + 12 > 64) ? 64 : (g_player.flow + 12);
                        g_player.speed_fp += 10;
                        g_player.tricks_stomped++;
                        g_player.sparkle_timer = 14;
                        set_callout("CLEAN HOP!", 32);
                        bb_audio_play_sfx(SFX_STOMP);
                    } else {
                        g_player.speed_fp = (g_player.speed_fp > 24) ? (g_player.speed_fp - 18) : 24;
                        g_player.shake_timer = 7;
                        if (g_player.flow > 6) g_player.flow -= 6;
                        set_callout("WET ROOTS!", 28);
                        bb_audio_play_sfx(SFX_ROOT);
                    }
                }
            } else if (otype == OBS_BOULDER) {
                if (dx <= 18 && g_player.player_y < 15 && g_player.invuln_timer == 0) {
                    g_player.last_hit_seg = new_seg;
                    trigger_crash();
                }
            }
        }
    }
}
