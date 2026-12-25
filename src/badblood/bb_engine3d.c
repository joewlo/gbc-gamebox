#pragma bank 21
#include <gb/gb.h>
#include "bb_engine3d.h"
#include "bb_raster.h"
#include "bb_gfx_data.h"

/* ASM span/sky filler interface (from raster_isr.s) */
extern uint8_t span_buf_hi;
extern uint8_t span_y_bot;
extern uint8_t span_y_top;
extern uint8_t span_cone_base;
extern uint8_t span_scx_lo;
extern uint8_t span_scx_hi;
extern uint8_t span_step_scx_lo;
extern uint8_t span_step_scx_hi;
extern uint8_t span_w_lo;
extern uint8_t span_w_hi;
extern uint8_t span_step_w_lo;
extern uint8_t span_step_w_hi;
extern void asm_fill_road_span(void);

extern uint8_t sky_horiz;
extern uint8_t sky_s_sky;
extern uint8_t sky_s_mtn;
extern uint8_t sky_s_for;
extern int8_t  sky_bg_y0;
extern void asm_fill_sky(void);

/* NOTE: depth shading is done with ZERO per-frame cost via per-row
 * palette attributes in the road tilemap (see bb_gfx_road.c): far rows
 * use a hazed palette, near rows the rich one. An earlier per-scanline
 * BCPD palette-split version cost ~1 frame/iteration and was removed. */

/* Fast Structure-of-Arrays (SoA) projected 3D state */
int16_t  proj_sx[TRAIL_Z_STEPS];
int16_t  proj_sy[TRAIL_Z_STEPS];
uint8_t  proj_clip[TRAIL_Z_STEPS];
uint8_t  proj_iz[TRAIL_Z_STEPS];
uint8_t  proj_hw[TRAIL_Z_STEPS];
uint16_t proj_seg[TRAIL_Z_STEPS];
uint8_t  proj_obs[TRAIL_Z_STEPS];
uint8_t  proj_sflags[TRAIL_Z_STEPS];

uint8_t  current_horizon_y = 60;
uint16_t bg_sky_scroll     = 0;
uint16_t bg_mtn_scroll     = 0;
uint16_t bg_forest_scroll  = 0;
int16_t  cam_slope_fp      = -160;

/* Static working vars in WRAM -> eliminates ALL SDCC stack-spilling (5x faster!) */
static uint16_t r_base_seg;
static uint8_t  r_seg_frac;
static int16_t  r_cam_slope;
static int16_t  r_base_horizon;
static int16_t  r_dx_acc;
static int16_t  r_cx_acc;
static int16_t  r_dy_acc;
static int16_t  r_cy_acc;
static int16_t  r_top_y;
static int16_t  r_prev_sx;
static uint8_t  r_prev_w;
static uint8_t  r_prev_cone;
static uint8_t  r_prev_off;
static int16_t  r_player_x;
static int16_t  r_player_y;
static int8_t   r_shake_x;
static uint8_t *r_scx_buf;
static uint8_t *r_scy_buf;

void engine3d_reset(void) {
    bg_sky_scroll     = 0;
    bg_mtn_scroll     = 0;
    bg_forest_scroll  = 0;
    cam_slope_fp      = ((int16_t)trail_segments[0].slope) << 4;
    current_horizon_y = 60;
}

uint8_t engine3d_half_width_class(uint8_t width_class) BANKED {
    switch (width_class) {
        case WIDTH_WIDE:   return 62;
        case WIDTH_NARROW: return 42;
        case WIDTH_SKINNY: return 31;
        default:           return 52;
    }
}

static uint8_t scale_w_row(uint8_t r, uint8_t wcls) {
    if (wcls == WIDTH_WIDE) {
        uint8_t add = r >> 3;
        return (r + add > 63U) ? 63U : (uint8_t)(r + add);
    } else if (wcls == WIDTH_NARROW) {
        return (uint8_t)((r >> 1) + (r >> 2));
    } else if (wcls == WIDTH_SKINNY) {
        return (uint8_t)((r >> 1) + (r >> 4));
    }
    return r;
}

/* ---- Depth-band palette shading via chained LYC splits ----
 * band_data (in bb_raster_isr.s) holds 4 slots x (pal2 + pal4):
 * slot 0 = original palettes (restored at line 15 for the sky),
 * slot 1 = far (heavy haze), slot 2 = mid, slot 3 = near (+ valley warm).
 * The STAT ISR streams a slot into palette RAM when its LYC line hits —
 * zero per-scanline cost. Palette data depends only on the descent
 * "warm" step, so it is refilled only when that changes. */
extern uint8_t band_data[64];

#define HAZE_R 19
#define HAZE_G 24
#define HAZE_B 26

static uint16_t shade_toward_haze(uint16_t c, uint8_t frac8, int16_t warm) {
    /* Multiply-free lerp: channels 0..31, diffs fit int8. */
    int8_t r = (int8_t)(c & 0x1FU);
    int8_t g = (int8_t)((c >> 5) & 0x1FU);
    int8_t b = (int8_t)((c >> 10) & 0x1FU);
    int8_t d;
    d = (int8_t)(HAZE_R - r); if (frac8 == 5U) d = (int8_t)(((d << 2) + d) >> 3); else if (frac8 == 3U) d = (int8_t)(((d << 1) + d) >> 3); else d = 0;
    r = (int8_t)(r + d);
    d = (int8_t)(HAZE_G - g); if (frac8 == 5U) d = (int8_t)(((d << 2) + d) >> 3); else if (frac8 == 3U) d = (int8_t)(((d << 1) + d) >> 3); else d = 0;
    g = (int8_t)(g + d);
    d = (int8_t)(HAZE_B - b); if (frac8 == 5U) d = (int8_t)(((d << 2) + d) >> 3); else if (frac8 == 3U) d = (int8_t)(((d << 1) + d) >> 3); else d = 0;
    b = (int8_t)(b + d);
    r = (int8_t)(r + warm);
    b = (int8_t)(b - warm);
    if (r < 0) r = 0; else if (r > 31) r = 31;
    if (g < 0) g = 0; else if (g > 31) g = 31;
    if (b < 0) b = 0; else if (b > 31) b = 31;
    return (uint16_t)((uint8_t)r | ((uint16_t)(uint8_t)g << 5) | ((uint16_t)(uint8_t)b << 10));
}

static void band_fill_slot(uint8_t slot, uint8_t frac8, int16_t warm) {
    uint8_t *d = &band_data[slot * 16U];
    for (uint8_t i = 0; i < 4U; i++) {
        uint16_t c = shade_toward_haze(pal_game_bg[8U + i], frac8, warm);
        d[i * 2U]      = (uint8_t)(c & 0xFFU);
        d[i * 2U + 1U] = (uint8_t)(c >> 8);
        c = shade_toward_haze(pal_game_bg[16U + i], frac8, warm);
        d[8U + i * 2U]      = (uint8_t)(c & 0xFFU);
        d[8U + i * 2U + 1U] = (uint8_t)(c >> 8);
    }
}

static int8_t band_last_warm = -1;

static void compute_band_palettes(uint16_t elev_ft, uint8_t horiz) {
    int16_t warm = (int16_t)((1645U - elev_ft) >> 6);   /* 0..6 */
    if (warm > 6) warm = 6;
    if ((int8_t)warm != band_last_warm) {
        band_last_warm = (int8_t)warm;
        band_fill_slot(0, 0, 0);
        band_fill_slot(1, 5, warm >> 1);
        band_fill_slot(2, 3, warm >> 1);
        band_fill_slot(3, 0, warm);
    }
    uint8_t l3 = (uint8_t)(horiz + 44U);
    bb_raster_set_band_lines(horiz, (uint8_t)(horiz + 20U),
                             (l3 > 143U) ? 0U : l3);
}

/* Ultra-fast ASM signed (m_val * m_s7) >> 7 (from raster_isr.s) */
extern int16_t m_val;
extern uint8_t m_s7;
extern int16_t m_res;
extern void asm_mul7(void);

static int16_t fast_mul7(void) {
    asm_mul7();
    return m_res;
}

void engine3d_render(
    uint16_t track_pos,
    int16_t  player_x,
    int16_t  player_y,
    int8_t   shake_x,
    int8_t   shake_y,
    uint16_t speed_fp
) {
    r_base_seg = track_pos >> 7;
    r_seg_frac = (uint8_t)((track_pos & 0x7FU) << 1);
    if (r_base_seg >= TRAIL_NUM_SEGMENTS - 1U) {
        r_base_seg = TRAIL_NUM_SEGMENTS - 1U;
    }
    r_player_x = player_x;
    r_player_y = player_y;
    r_shake_x  = shake_x;

    const TrailSegment *cur_seg = &trail_segments[r_base_seg];

    /* Smooth camera slope for steep -47% chutes & roller crests */
    int16_t target_slope_fp = ((int16_t)cur_seg->slope) << 4;
    cam_slope_fp += (target_slope_fp - cam_slope_fp) >> 3;
    r_cam_slope = cam_slope_fp >> 4;

    /* 3-layer Pacific NW horizon parallax */
    m_val = (int16_t)cur_seg->curve;
    m_s7  = (uint8_t)(speed_fp >> 1);
    int16_t curve_pan = fast_mul7() >> 1;
    bg_forest_scroll += (uint16_t)curve_pan;
    bg_mtn_scroll    += (uint16_t)(curve_pan >> 1);
    bg_sky_scroll    += (uint16_t)((curve_pan >> 2) + 2);

    /* Base horizon Y: stronger pitch so crests/drops read as ELEVATION.
     * -47% chute -> ~38 (nose down, valley opens below); avg -19% -> ~53;
     * +10% crest -> ~67 (nose up). Was gain 3/8 clamped 40..72. */
    r_base_horizon = 62 + (r_cam_slope >> 1) + shake_y;
    if (r_base_horizon < 34) r_base_horizon = 34;
    if (r_base_horizon > 78) r_base_horizon = 78;

    r_scx_buf = bb_raster_back_scx();
    r_scy_buf = bb_raster_back_scy();
    span_buf_hi = (uint8_t)((uint16_t)r_scx_buf >> 8);

    /* Sub-segment interpolation for smooth 60fps scrolling */
    m_val = (int16_t)cur_seg->curve;
    m_s7  = r_seg_frac >> 1;
    r_dx_acc = -fast_mul7();
    r_cx_acc = 0;

    m_val = (int16_t)cur_seg->slope - r_cam_slope;
    m_s7  = r_seg_frac >> 1;
    r_dy_acc = -fast_mul7();
    r_cy_acc = 0;

    r_top_y = 144;
    r_prev_sx = -r_player_x + r_shake_x;
    if (r_prev_sx < -54) r_prev_sx = -54;
    if (r_prev_sx >  54) r_prev_sx =  54;
    r_prev_w    = scale_w_row(63, (cur_seg->surface_flags >> 2) & 0x03U);
    r_prev_cone = 0;
    r_prev_off  = 0;

    const TrailSegment *seg = cur_seg;
    const TrailSegment *seg_end = &trail_segments[TRAIL_NUM_SEGMENTS - 1U];

    for (uint8_t k = 0; k < TRAIL_Z_STEPS; k++) {
        uint8_t off = lut_seg_off[k];
        uint8_t stride = (k == 0) ? 1U : (uint8_t)(off - r_prev_off);
        r_prev_off = off;

        uint16_t sidx = r_base_seg + (uint16_t)off;
        if (sidx >= TRAIL_NUM_SEGMENTS) {
            sidx = TRAIL_NUM_SEGMENTS - 1U;
            seg = seg_end;
        } else if (k > 0) {
            seg += stride;
            if (seg > seg_end) seg = seg_end;
        }

        uint8_t inv_z  = lut_inv_z[k];
        uint8_t inv_z7 = inv_z >> 1;
        uint8_t by     = lut_base_y[k];

        /* Advance integrators across stride (1 for near, 3 for far!) */
        int8_t c_val = seg->curve;
        int16_t s_rel = (int16_t)seg->slope - r_cam_slope;
        while (stride--) {
            r_cx_acc += r_dx_acc;
            r_dx_acc += c_val;
            r_cy_acc += r_dy_acc;
            r_dy_acc += s_rel;
        }

        /* Project X */
        int16_t wx = (r_cx_acc >> 4) - r_player_x;
        if (wx < -200) wx = -200;
        if (wx >  200) wx =  200;
        m_val = wx; m_s7 = inv_z7;
        int16_t sx_off = fast_mul7() + r_shake_x;
        if (sx_off < -54) sx_off = -54;
        if (sx_off >  54) sx_off =  54;

        /* Project Y (hills, steep chutes & jump air!) */
        int16_t cy_s = r_cy_acc >> 5;
        if (cy_s < -48) cy_s = -48;
        if (cy_s >  48) cy_s =  48;
        /* Combine (-cy_s + player_y) into ONE single fast_mul7() call! */
        m_val = r_player_y - cy_s;
        m_s7  = inv_z7;
        int16_t sy = r_base_horizon + (int16_t)by + fast_mul7();

        if (k == 0 && sy < 144 && r_player_y < 3) {
            sy = 144;
        }

        uint8_t w_row = scale_w_row(inv_z >> 2, (seg->surface_flags >> 2) & 0x03U);
        uint8_t surf  = seg->surface_flags & 0x03U;
        uint8_t cone;
        if (surf == SURF_LOAM) {
            cone = (uint8_t)((sidx >> 1) & 1U);
        } else if (surf == SURF_GRANITE) {
            cone = ((sidx & 3U) == 0U) ? 1U : 2U;
        } else if (surf == SURF_WOOD) {
            cone = 3U;
        } else {
            cone = (uint8_t)((sidx & 1U) ? 3U : 2U);
        }

        /* Save SoA projected values for 3D sprites & hill-crest occlusion (ZERO mult in sprites.c!) */
        proj_sx[k]     = 80 + sx_off;
        proj_sy[k]     = sy;
        proj_clip[k]   = (uint8_t)((r_top_y > 144) ? 144 : ((r_top_y < 16) ? 16 : r_top_y));
        proj_iz[k]     = inv_z;
        proj_hw[k]     = lut_half_w[w_row];
        proj_seg[k]    = sidx;
        proj_sflags[k] = seg->surface_flags;
        {
            uint8_t ob = seg->obstacle;
            if ((ob & 0x0FU) == OBS_NONE && k >= 8U) {
                if (seg + 1 <= seg_end) ob = (seg + 1)->obstacle;
                if ((ob & 0x0FU) == OBS_NONE && (seg + 2 <= seg_end)) ob = (seg + 2)->obstacle;
            }
            proj_obs[k] = ob;
        }

        /* Ultra-fast ASM scanline DDA fill! */
        if (sy < r_top_y) {
            int16_t yb = r_top_y - 1;
            int16_t yt = sy;
            if (yb > 143) yb = 143;
            if (yt < 34)  yt = 34;

            if (yb >= yt) {
                uint8_t cnt = (uint8_t)(yb - yt + 1);
                span_y_bot     = (uint8_t)yb;
                span_y_top     = (uint8_t)yt;
                span_cone_base = (uint8_t)(cone << 6);

                /* scx goes from (48 - r_prev_sx) at yb to (48 - sx_off) at yt */
                int16_t scx0 = 48 - r_prev_sx;
                int16_t scx1 = 48 - sx_off;
                int16_t dscx = scx1 - scx0;
                int16_t dw   = (int16_t)w_row - (int16_t)r_prev_w;

                int16_t st_scx, st_w;
                if (cnt <= 1U) {
                    st_scx = 0; st_w = 0;
                    scx0 = scx1;
                    r_prev_w = w_row;
                } else if (cnt <= 2U) {
                    st_scx = dscx << 7; st_w = dw << 7;
                } else if (cnt <= 4U) {
                    st_scx = dscx << 6; st_w = dw << 6;
                } else if (cnt <= 8U) {
                    st_scx = dscx << 5; st_w = dw << 5;
                } else if (cnt <= 16U) {
                    st_scx = dscx << 4; st_w = dw << 4;
                } else {
                    st_scx = dscx << 3; st_w = dw << 3;
                }

                span_scx_lo      = 128U;
                span_scx_hi      = (uint8_t)scx0;
                span_step_scx_lo = (uint8_t)(st_scx & 0xFF);
                span_step_scx_hi = (uint8_t)(st_scx >> 8);
                span_w_lo        = 128U;
                span_w_hi        = r_prev_w;
                span_step_w_lo   = (uint8_t)(st_w & 0xFF);
                span_step_w_hi   = (uint8_t)(st_w >> 8);

                asm_fill_road_span();
            }
            r_top_y = yt;
        }

        r_prev_sx   = sx_off;
        r_prev_w    = w_row;
        r_prev_cone = cone;
    }

    /* When high in mid-air, fill scanlines below k=0 cleanly */
    if (proj_sy[0] < 144) {
        uint8_t fs = (proj_sy[0] < 34) ? 34U : (uint8_t)proj_sy[0];
        uint8_t bscx = r_scx_buf[fs];
        for (uint8_t y = fs; y < 144U; y++) {
            r_scx_buf[y] = bscx;
            r_scy_buf[y] = (uint8_t)(63U - y);
        }
    }

    /* Clamp horizon and fill any gap cleanly to prevent stale scanlines */
    uint8_t horiz = (uint8_t)((r_top_y < 36) ? 36 : ((r_top_y > 88) ? 88 : r_top_y));
    if (r_top_y > (int16_t)horiz) {
        int16_t fscx = 48 - r_prev_sx;
        if (fscx < 0) fscx = 0;
        if (fscx > 96) fscx = 96;
        uint8_t fsrc = (uint8_t)(r_prev_cone << 6);
        uint8_t end_y = (r_top_y > 144) ? 144U : (uint8_t)r_top_y;
        for (uint8_t y = horiz; y < end_y; y++) {
            r_scx_buf[y] = (uint8_t)fscx;
            r_scy_buf[y] = (uint8_t)(fsrc - y);
        }
    }
    current_horizon_y = horiz;

    /* Ultra-fast ASM 3-layer PNW sky/Coast Mountains/Douglas Fir fill!
     * Anchor bg_y = 96 (dense emerald fir treetops + Coast Mtns above!) directly on horiz! */
    sky_horiz = horiz;
    sky_s_sky = (uint8_t)(bg_sky_scroll >> 8) + (uint8_t)r_shake_x;
    sky_s_mtn = (uint8_t)(bg_mtn_scroll >> 8) + (uint8_t)r_shake_x;
    sky_s_for = (uint8_t)(bg_forest_scroll >> 8) + (uint8_t)r_shake_x;
    sky_bg_y0 = (int8_t)(96 - (int16_t)(horiz - 16));
    asm_fill_sky();

    /* Atmospheric depth bands (LYC palette splits, latched at VBL) */
    compute_band_palettes(cur_seg->elevation_ft, horiz);

    bb_raster_commit(horiz);
}
