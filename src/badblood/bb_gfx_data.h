#ifndef GFX_DATA_H
#define GFX_DATA_H

#include <stdint.h>

/* ROM Bank numbers for banked graphics assets */
#define BANK_GFX_ROAD    15
#define BANK_GFX_SPRITES 16
#define BANK_GFX_TITLE   17

/* Font tile indices (0..63 in Bank 0 @ 0x9000) */
#define FONT_TILE_SPACE   0
#define FONT_TILE_0       1
#define FONT_TILE_A       11
#define FONT_TILE_COLON   37
#define FONT_TILE_DOT     38
#define FONT_TILE_DASH    39
#define FONT_TILE_PLUS    40
#define FONT_TILE_PCT     41
#define FONT_TILE_EXCL    42
#define FONT_TILE_SLASH   43
#define FONT_TILE_GT      44
#define FONT_TILE_LT      45
#define FONT_TILE_LPAREN  47
#define FONT_TILE_RPAREN  48
#define FONT_TILE_DIAMOND 52
#define TILE_HUD_DIAMOND  52
#define TILE_SPD_EMPTY    53
#define TILE_SPD_HALF     54
#define TILE_SPD_FULL     55
#define TILE_HUD_DIVIDER  56
#define TILE_HUD_CURSOR   57
#define TILE_HUD_MTN_ICON 58
#define TILE_HUD_SPD_ICON 59
#define TILE_SPD_RED_HALF 60
#define TILE_SPD_RED_FULL 61
#define TILE_PEDAL_A      62
#define TILE_PEDAL_B      63

/* Sprite tile start IDs (8x16 mode) */
#define SPR_BIKE_RIDE_A      0  /* bank 0, 24x32, pal 0 */
#define SPR_BIKE_RIDE_B     12  /* bank 0, 24x32, pal 0 */
#define SPR_BIKE_LEAN1      24  /* bank 0, 24x32, pal 0 */
#define SPR_BIKE_LEAN2      36  /* bank 0, 24x32, pal 0 */
#define SPR_BIKE_AIR        48  /* bank 0, 24x32, pal 0 */
#define SPR_BIKE_WHIP       60  /* bank 0, 24x32, pal 0 */
#define SPR_BIKE_CRASH      72  /* bank 0, 24x32, pal 0 */
#define SPR_RIDER_CENTER    84  /* bank 0, 16x16, pal 1 */
#define SPR_RIDER_LEAN      88  /* bank 0, 16x16, pal 1 */
#define SPR_FX_SHADOW       92  /* bank 0, 16x16, pal 7 */
#define SPR_FX_ROOST        96  /* bank 0, 8x16, pal 7 */
#define SPR_FX_SPARKLE      98  /* bank 0, 8x16, pal 7 */
#define SPR_MAP_DOT_P      100  /* bank 0, 8x16, pal 1 */
#define SPR_MAP_DOT_R      102  /* bank 0, 8x16, pal 6 */
#define SPR_TREE_FAR         0  /* bank 1, 8x16, pal 2 */
#define SPR_TREE_MID         2  /* bank 1, 16x32, pal 2 */
#define SPR_TREE_NEAR       10  /* bank 1, 24x32, pal 2 */
#define SPR_ROCK_FAR        22  /* bank 1, 8x16, pal 4 */
#define SPR_ROCK_MID        24  /* bank 1, 16x16, pal 4 */
#define SPR_ROCK_NEAR       28  /* bank 1, 24x16, pal 4 */
#define SPR_ROOT_MID        34  /* bank 1, 16x16, pal 3 */
#define SPR_ROOT_NEAR       38  /* bank 1, 24x16, pal 3 */
#define SPR_RAMP_MID        44  /* bank 1, 16x16, pal 3 */
#define SPR_RAMP_NEAR       48  /* bank 1, 24x16, pal 3 */
#define SPR_SIGN_CHEVRON    54  /* bank 1, 16x16, pal 5 */
#define SPR_SIGN_DIAMOND    58  /* bank 1, 16x16, pal 5 */
#define SPR_FINISH_POLE     62  /* bank 1, 16x32, pal 5 */
#define SPR_RIVAL_FAR       70  /* bank 1, 8x16, pal 6 */
#define SPR_RIVAL_MID       72  /* bank 1, 16x16, pal 6 */
#define SPR_RIVAL_NEAR      76  /* bank 1, 16x32, pal 6 */
#define SPR_MINIMAP         84  /* bank 1, 16x32, pal 5 */

/* Palettes (in Bank 0 for fast access) */
extern const uint16_t pal_game_bg[32];
extern const uint16_t pal_game_obj[32];
extern const uint16_t pal_title_bg[32];

#define GFX_HUD_TILE_COUNT   64
#define GFX_SKY_TILE_COUNT   116
#define GFX_SKY_BASE_TID     64
#define GFX_SKY_B0_CAP       64
#define GFX_SKY_B1_START     85
#define GFX_ROAD_TILE_COUNT  213
#define GFX_SPR0_TILE_COUNT  104
#define GFX_SPR1_TILE_COUNT  92
#define GFX_TITLE_TILE_COUNT 108

/* Bank 1: HUD, Sky & 4-Cone Road Atlas */
extern const uint8_t gfx_hud_tiles[1024];
extern const uint8_t gfx_sky_tiles[1856];
extern const uint8_t gfx_sky_map[448];
extern const uint8_t gfx_sky_attr[448];
extern const uint8_t gfx_road_tiles[3408];
extern const uint8_t gfx_road_map[1024];
extern const uint8_t gfx_road_attr[1024];

/* Bank 2: Sprites (Bank 0 & Bank 1 VRAM) */
extern const uint8_t gfx_spr0_tiles[1664];
extern const uint8_t gfx_spr1_tiles[1472];

/* Bank 3: Title Screen Art */
extern const uint8_t gfx_title_tiles[1728];
extern const uint8_t gfx_title_map[220];
extern const uint8_t gfx_title_attr[220];

#endif /* GFX_DATA_H */
