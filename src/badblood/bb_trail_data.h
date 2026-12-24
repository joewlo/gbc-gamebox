#ifndef TRAIL_DATA_H
#define TRAIL_DATA_H

#include <stdint.h>

#define TRAIL_NUM_SEGMENTS 360
#define TRAIL_FINISH_SEG   354
#define TRAIL_Z_STEPS      14

/* Surface types (bits 0..1 of surface_flags) */
#define SURF_LOAM    0
#define SURF_GRANITE 1
#define SURF_WOOD    2
#define SURF_FINISH  3

/* Width classes (bits 2..3 of surface_flags) */
#define WIDTH_STD    0
#define WIDTH_WIDE   1
#define WIDTH_NARROW 2
#define WIDTH_SKINNY 3

/* Extra flags */
#define FLAG_BERM    0x10
#define FLAG_KICKER  0x20
#define FLAG_OPEN    0x40
#define FLAG_DENSE   0x80

/* Obstacle types (low nibble of obstacle byte) */
#define OBS_NONE      0
#define OBS_ROOT      1
#define OBS_BOULDER   2
#define OBS_KICKER    3
#define OBS_CHEVRON_L 4
#define OBS_CHEVRON_R 5
#define OBS_SIGN_DIAM 6
#define OBS_FINISH    7

typedef struct {
    int8_t   curve;         /* Signed curvature (-64..+64) */
    int8_t   slope;         /* Signed grade (-50..+20)     */
    uint8_t  surface_flags; /* Surface, width, berm/kicker */
    uint8_t  obstacle;      /* Hi nibble lane, lo type     */
    uint16_t elevation_ft;  /* Real altitude 1645..1260 ft */
} TrailSegment;

extern const TrailSegment trail_segments[TRAIL_NUM_SEGMENTS];
extern const uint8_t lut_seg_off[TRAIL_Z_STEPS];
extern const uint8_t lut_inv_z[TRAIL_Z_STEPS];
extern const uint8_t lut_base_y[TRAIL_Z_STEPS];
extern const uint8_t lut_half_w[64];
extern const uint8_t trail_profile_y[64];
extern const uint8_t minimap_x[64];
extern const uint8_t minimap_y[64];

#endif /* TRAIL_DATA_H */
