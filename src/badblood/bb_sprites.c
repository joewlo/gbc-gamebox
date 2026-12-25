#pragma bank 22
#include <gb/gb.h>
#include <gb/cgb.h>
#include "bb_sprites.h"
#include "bb_gfx_data.h"
#include "bb_engine3d.h"
#include "bb_player.h"
#include "bb_trail_data.h"
#include "bb_raster.h"

static uint8_t next_oam;
static uint8_t band_count[10];

/* Static params for fast ZERO-stack-spill metasprite drawing */
static int16_t m_left_x;
static int16_t m_top_y;
static uint8_t m_tile;
static uint8_t m_cols;
static uint8_t m_rows;
static uint8_t m_prop;
static uint8_t m_clip;

void sprites_clear_all(void) BANKED {
    OAM_item_t *o = (OAM_item_t *)shadow_OAM;
    for (uint8_t i = 0; i < 40; i++) {
        o->y = 0;
        o++;
    }
    next_oam = 0;
}

static void reset_oam_alloc(void) {
    next_oam = 0;
    band_count[0] = 0; band_count[1] = 0; band_count[2] = 0; band_count[3] = 0; band_count[4] = 0;
    band_count[5] = 0; band_count[6] = 0; band_count[7] = 0; band_count[8] = 0; band_count[9] = 0;
}

static void finish_oam_alloc(void) {
    OAM_item_t *o = (OAM_item_t *)&shadow_OAM[next_oam];
    while (next_oam < 40) {
        o->y = 0;
        o++;
        next_oam++;
    }
}

static void push_oam_fast(int16_t sx, int16_t sy, uint8_t tile, uint8_t prop) {
    if (next_oam >= 40) return;
    if (sx <= -8 || sx >= 160 || sy <= 0 || sy >= 144) return;

    uint8_t band = (uint8_t)((uint8_t)sy >> 4);
    if (band < 10U) {
        if (band_count[band] >= 9U) return;
        band_count[band]++;
    }

    OAM_item_t *o = (OAM_item_t *)&shadow_OAM[next_oam++];
    o->x    = (uint8_t)(sx + 8);
    o->y    = (uint8_t)(sy + 16);
    o->tile = tile & 0xFEU;
    o->prop = prop;
}

static void draw_meta_fast(void) {
    uint8_t xflip = (m_prop & S_FLIPX) ? 1 : 0;
    uint8_t row_tile = m_tile;
    int16_t sy = m_top_y;

    for (uint8_t r = 0; r < m_rows; r++) {
        if (sy < (int16_t)m_clip && sy > 0) {
            int16_t sx = m_left_x;
            for (uint8_t c = 0; c < m_cols; c++) {
                uint8_t tc = xflip ? (uint8_t)(m_cols - 1U - c) : c;
                push_oam_fast(sx, sy, (uint8_t)(row_tile + (tc << 1)), m_prop);
                sx += 8;
            }
        }
        sy += 16;
        row_tile = (uint8_t)(row_tile + (m_cols << 1));
    }
}

/* Use ultra-fast ASM multiply from raster_isr.s for sprite X projection! */
extern int16_t m_val;
extern uint8_t m_s7;
extern int16_t m_res;
extern void asm_mul7(void);

static int16_t scale_lane_x(int16_t lane, uint8_t iz) {
    m_val = lane;
    m_s7  = iz >> 1;
    asm_mul7();
    return m_res;
}

static void render_player(void) {
    /* Subtle post-crash blink (1 of 4 frames) so rider stays super visible */
    if (g_player.invuln_timer > 0 && g_player.crash_timer == 0 && (g_player.invuln_timer & 3U) == 3U) {
        return;
    }

    int16_t bx = 68 + g_player.shake_x;
    int16_t ground_y = 110 + g_player.shake_y;
    int16_t air_lift = g_player.player_y;
    if (air_lift > 46) air_lift = 46;
    int16_t by = ground_y - air_lift;
    /* Landing compression: bike+rider squash 2px into the ground */
    if (g_player.land_timer > 0 && g_player.player_y == 0) by += 2;

    uint8_t bike_tile  = SPR_BIKE_RIDE_A;
    uint8_t rider_tile = SPR_RIDER_CENTER;
    uint8_t xflip      = 0;
    int8_t  rider_dx   = 4;
    int8_t  rider_dy   = -1;

    if (g_player.crash_timer > 0) {
        bike_tile  = SPR_BIKE_CRASH;
        xflip      = (g_player.crash_timer & 8U) ? S_FLIPX : 0;
        rider_tile = 0xFF;
    } else if (g_player.whipping) {
        bike_tile  = SPR_BIKE_WHIP;
        rider_tile = SPR_RIDER_LEAN;
        xflip      = (g_player.lean > 0) ? S_FLIPX : 0;
        rider_dx   = xflip ? 5 : 3;
        rider_dy   = 0;
    } else if (g_player.player_y > 4) {
        bike_tile  = SPR_BIKE_AIR;
        rider_tile = SPR_RIDER_CENTER;
        rider_dy   = -3;
    } else if (g_player.lean == -2) {
        bike_tile  = SPR_BIKE_LEAN2;
        rider_tile = SPR_RIDER_LEAN;
        rider_dx   = 2;
    } else if (g_player.lean == -1) {
        bike_tile  = SPR_BIKE_LEAN1;
        rider_tile = SPR_RIDER_LEAN;
        rider_dx   = 3;
    } else if (g_player.lean == 1) {
        bike_tile  = SPR_BIKE_LEAN1;
        rider_tile = SPR_RIDER_LEAN;
        xflip      = S_FLIPX;
        rider_dx   = 5;
    } else if (g_player.lean == 2) {
        bike_tile  = SPR_BIKE_LEAN2;
        rider_tile = SPR_RIDER_LEAN;
        xflip      = S_FLIPX;
        rider_dx   = 6;
    } else {
        /* Animate crank pedaling & tire tread cleanly! */
        uint8_t phase = (g_player.pedal_anim > 0)
            ? (uint8_t)(g_player.next_pedal)
            : (uint8_t)((g_player.track_pos >> 5) & 1U);
        bike_tile = phase ? SPR_BIKE_RIDE_B : SPR_BIKE_RIDE_A;
        if (g_player.pedal_anim > 3U) rider_dy = 0; /* subtle crank pump! */
    }

    m_clip = 144;
    if (rider_tile != 0xFF) {
        m_left_x = bx + rider_dx; m_top_y = by + rider_dy;
        m_tile = rider_tile; m_cols = 2; m_rows = 1; m_prop = (uint8_t)(1U | xflip);
        draw_meta_fast();
    }

    m_left_x = bx; m_top_y = by;
    m_tile = bike_tile; m_cols = 3; m_rows = 2; m_prop = (uint8_t)(0U | xflip);
    draw_meta_fast();

    if (g_player.sparkle_timer > 0) {
        uint8_t sf = (g_player.sparkle_timer & 4U) ? S_FLIPX : 0;
        push_oam_fast(bx - 6,  by + 2, SPR_FX_SPARKLE, (uint8_t)(7U | sf));
        push_oam_fast(bx + 22, by + 2, SPR_FX_SPARKLE, (uint8_t)(7U | (sf ^ S_FLIPX)));
    } else if (g_player.roost_timer > 0 && g_player.player_y == 0) {
        uint8_t rf = (bb_frame_counter & 4U) ? S_FLIPX : 0;
        int16_t rx = (g_player.lean < 0) ? (bx + 15) : (bx + 1);
        push_oam_fast(rx, ground_y + 16, SPR_FX_ROOST, (uint8_t)(7U | rf));
    }

    if (g_player.player_y > 0) {
        /* Shadow stays glued to the trail and SHRINKS as the rider climbs:
         * full 16px wide when low, half width when high — the gap between
         * bike and shadow is what sells the airtime. */
        if (air_lift >= 22) {
            m_left_x = 76 + g_player.shake_x; m_cols = 1;
        } else {
            m_left_x = 72 + g_player.shake_x; m_cols = 2;
        }
        m_top_y = ground_y + 18;
        m_tile = SPR_FX_SHADOW; m_rows = 1; m_prop = 7U;
        draw_meta_fast();
    }
}

static void render_rival(void) {
    if (g_player.mode != MODE_RIVAL) return;

    int16_t rel_seg = (int16_t)(g_player.rival_pos >> 7) - (int16_t)(g_player.track_pos >> 7);
    if (rel_seg < 1 || rel_seg > 33) return;

    /* Exact depth step for this distance from the LUT (spacing is
     * non-uniform since the 16-step / 33-segment draw-distance upgrade) */
    uint8_t k = 0;
    while (k + 1U < TRAIL_Z_STEPS && lut_seg_off[k + 1U] <= (uint8_t)rel_seg) k++;

    int16_t sy   = proj_sy[k];
    uint8_t clip = proj_clip[k];
    if (sy >= (int16_t)clip) return;

    uint8_t iz = proj_iz[k];
    int16_t rx = proj_sx[k] + scale_lane_x(g_player.rival_x, iz);
    m_prop = (uint8_t)(6U | OAMF_BANK1);
    m_clip = clip;

    if (iz >= 135U) {
        m_left_x = rx - 8; m_top_y = sy - 30; m_tile = SPR_RIVAL_NEAR; m_cols = 2; m_rows = 2;
    } else if (iz >= 68U) {
        m_left_x = rx - 8; m_top_y = sy - 16; m_tile = SPR_RIVAL_MID;  m_cols = 2; m_rows = 1;
    } else {
        m_left_x = rx - 4; m_top_y = sy - 15; m_tile = SPR_RIVAL_FAR;  m_cols = 1; m_rows = 1;
    }
    draw_meta_fast();
}

static void render_world_objects(void) {
    /* Pass 1: Trail hazards, kickers, warning signs & finish arch (ZERO struct mults!) */
    for (uint8_t k = 1; k < TRAIL_Z_STEPS - 1; k++) {
        uint8_t ob = proj_obs[k];
        uint8_t otype = ob & 0x0FU;
        if (otype == OBS_NONE) continue;

        int16_t sy   = proj_sy[k];
        uint8_t clip = proj_clip[k];
        if (sy >= (int16_t)clip || sy < 20 || sy > 142) continue;

        int16_t ob_lane = ((int16_t)(ob >> 4) - 7) * 7;
        uint8_t iz = proj_iz[k];
        int16_t sx = proj_sx[k] + scale_lane_x(ob_lane, iz);
        m_clip = clip;

        if (otype == OBS_BOULDER) {
            m_prop = (uint8_t)(4U | OAMF_BANK1); m_rows = 1; m_top_y = sy - 14;
            if (iz >= 140U)     { m_left_x = sx - 12; m_tile = SPR_ROCK_NEAR; m_cols = 3; }
            else if (iz >= 64U) { m_left_x = sx - 8;  m_tile = SPR_ROCK_MID;  m_cols = 2; }
            else                { m_left_x = sx - 4;  m_tile = SPR_ROCK_FAR;  m_cols = 1; }
            draw_meta_fast();
        } else if (otype == OBS_ROOT) {
            if (iz >= 46U) {
                m_prop = (uint8_t)(3U | OAMF_BANK1); m_rows = 1; m_top_y = sy - 13;
                if (iz >= 120U) { m_left_x = sx - 12; m_tile = SPR_ROOT_NEAR; m_cols = 3; }
                else            { m_left_x = sx - 8;  m_tile = SPR_ROOT_MID;  m_cols = 2; }
                draw_meta_fast();
            }
        } else if (otype == OBS_KICKER) {
            if (iz >= 44U) {
                m_prop = (uint8_t)(3U | OAMF_BANK1); m_rows = 1; m_top_y = sy - 14;
                if (iz >= 115U) { m_left_x = sx - 12; m_tile = SPR_RAMP_NEAR; m_cols = 3; }
                else            { m_left_x = sx - 8;  m_tile = SPR_RAMP_MID;  m_cols = 2; }
                draw_meta_fast();
            }
        } else if (otype == OBS_CHEVRON_L || otype == OBS_CHEVRON_R) {
            if (iz >= 48U) {
                uint8_t xf = (otype == OBS_CHEVRON_R) ? S_FLIPX : 0;
                int16_t ex = (otype == OBS_CHEVRON_L)
                    ? (proj_sx[k] + (int16_t)proj_hw[k] + 4)
                    : (proj_sx[k] - (int16_t)proj_hw[k] - 20);
                m_left_x = ex; m_top_y = sy - 16; m_tile = SPR_SIGN_CHEVRON;
                m_cols = 2; m_rows = 1; m_prop = (uint8_t)(5U | OAMF_BANK1 | xf);
                draw_meta_fast();
            }
        } else if (otype == OBS_SIGN_DIAM) {
            if (iz >= 48U) {
                int16_t ex = (ob_lane >= 0)
                    ? (proj_sx[k] + (int16_t)proj_hw[k] + 4)
                    : (proj_sx[k] - (int16_t)proj_hw[k] - 20);
                m_left_x = ex; m_top_y = sy - 16; m_tile = SPR_SIGN_DIAMOND;
                m_cols = 2; m_rows = 1; m_prop = (uint8_t)(5U | OAMF_BANK1);
                draw_meta_fast();
            }
        } else if (otype == OBS_FINISH) {
            if (iz >= 40U) {
                m_top_y = sy - 30; m_tile = SPR_FINISH_POLE; m_cols = 2; m_rows = 2;
                m_prop = (uint8_t)(5U | OAMF_BANK1);
                m_left_x = proj_sx[k] - (int16_t)proj_hw[k] - 14; draw_meta_fast();
                m_left_x = proj_sx[k] + (int16_t)proj_hw[k] - 2;  draw_meta_fast();
            }
        }
    }

    /* Pass 2: Flanking PNW Douglas Firs & Western Red Cedars */
    uint8_t trees_drawn = 0;
    for (uint8_t k = 2; k < TRAIL_Z_STEPS - 1 && next_oam < 37 && trees_drawn < 6; k++) {
        int16_t sy   = proj_sy[k];
        uint8_t clip = proj_clip[k];
        if (sy >= (int16_t)clip || sy < 24 || sy > 140) continue;

        uint16_t sidx = proj_seg[k];
        uint8_t sflags = proj_sflags[k];
        uint8_t step_mask = (sflags & FLAG_OPEN) ? 7U : 3U;
        if ((sidx & step_mask) != 0U) continue;

        uint8_t iz = proj_iz[k];
        uint8_t side = (uint8_t)((sidx >> 2) & 1U);
        int16_t pad = (iz >= 120U) ? 14 : ((iz >= 64U) ? 10 : 6);
        int16_t tx = side
            ? (proj_sx[k] + (int16_t)proj_hw[k] + pad)
            : (proj_sx[k] - (int16_t)proj_hw[k] - pad);

        m_prop = (uint8_t)(2U | OAMF_BANK1);
        m_clip = clip;
        if (iz >= 140U) {
            m_left_x = tx - 12; m_top_y = sy - 30; m_tile = SPR_TREE_NEAR; m_cols = 3; m_rows = 2;
        } else if (iz >= 72U) {
            m_left_x = tx - 8;  m_top_y = sy - 30; m_tile = SPR_TREE_MID;  m_cols = 2; m_rows = 2;
        } else {
            m_left_x = tx - 4;  m_top_y = sy - 15; m_tile = SPR_TREE_FAR;  m_cols = 1; m_rows = 1;
        }
        draw_meta_fast();
        trees_drawn++;
    }
}

/* Render live overhead Trailforks GPS Mini-Map in top-right sky (X=141, Y=18..49)! */
static void render_minimap(void) {
    /* Compute 0..63 map index from 0..359 segment without software division:
     * (seg * 45) >> 8 maps 0..359 -> 0..63 cleanly! */
    uint16_t pseg = g_player.track_pos >> 7;
    if (pseg >= TRAIL_NUM_SEGMENTS) pseg = TRAIL_NUM_SEGMENTS - 1U;
    uint8_t pidx = (uint8_t)((pseg * 45U) >> 8);
    if (pidx > 63U) pidx = 63U;

    /* 1. Glowing blinking Player Dot ON TOP of trail line (highest OAM priority!) */
    if ((bb_frame_counter & 4U) == 0U || g_player.countdown > 0) {
        push_oam_fast(
            (int16_t)(141U + minimap_x[pidx] - 2U),
            (int16_t)(18U  + minimap_y[pidx] - 2U),
            SPR_MAP_DOT_P,
            1U /* Bank 0, OBJ Pal 1 bright gold! */
        );
    }

    /* 2. Rival Dot in Race Rival mode */
    if (g_player.mode == MODE_RIVAL) {
        uint16_t rseg = g_player.rival_pos >> 7;
        if (rseg >= TRAIL_NUM_SEGMENTS) rseg = TRAIL_NUM_SEGMENTS - 1U;
        uint8_t ridx = (uint8_t)((rseg * 45U) >> 8);
        if (ridx > 63U) ridx = 63U;
        push_oam_fast(
            (int16_t)(141U + minimap_x[ridx] - 2U),
            (int16_t)(18U  + minimap_y[ridx] - 2U),
            SPR_MAP_DOT_R,
            6U /* Bank 0, OBJ Pal 6 neon mint/purple! */
        );
    }

    /* 3. Overhead Bad Blood GPS Trail Outline (16x32, 4 8x16 sprites, Bank 1, Pal 5) */
    m_left_x = 141;
    m_top_y  = 18;
    m_tile   = SPR_MINIMAP;
    m_cols   = 2;
    m_rows   = 2;
    m_prop   = (uint8_t)(5U | OAMF_BANK1);
    m_clip   = 56;
    draw_meta_fast();
}

void sprites_render_gameplay(void) BANKED {
    reset_oam_alloc();
    render_player();
    render_minimap();
    render_rival();
    render_world_objects();
    finish_oam_alloc();
}

void sprites_render_title_hero(uint8_t tick) BANKED {
    reset_oam_alloc();
    int8_t bob = ((tick & 31U) < 16U) ? (int8_t)((tick & 15U) >> 2) : (int8_t)((15U - (tick & 15U)) >> 2);
    int16_t bx = 68;
    int16_t by = 48 - bob;

    uint8_t pose  = ((tick & 63U) < 36U) ? SPR_BIKE_WHIP : SPR_BIKE_AIR;
    uint8_t rpose = (pose == SPR_BIKE_WHIP) ? SPR_RIDER_LEAN : SPR_RIDER_CENTER;

    m_clip = 144;
    m_left_x = bx + 4; m_top_y = by - 2; m_tile = rpose; m_cols = 2; m_rows = 1; m_prop = 1U;
    draw_meta_fast();
    m_left_x = bx;     m_top_y = by;     m_tile = pose;  m_cols = 3; m_rows = 2; m_prop = 0U;
    draw_meta_fast();

    if ((tick & 15U) < 8U) {
        push_oam_fast(bx - 6,  by + 4,  SPR_FX_SPARKLE, 7U);
        push_oam_fast(bx + 22, by + 10, SPR_FX_SPARKLE, (uint8_t)(7U | S_FLIPX));
    }
    finish_oam_alloc();
}
