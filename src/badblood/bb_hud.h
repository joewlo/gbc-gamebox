#ifndef HUD_H
#define HUD_H

#include <stdint.h>
#include <gb/gb.h>

/* Convert an ASCII char to our custom arcade font tile index (0..51) */
uint8_t font_char_to_tile(char c) BANKED;

/* Write a string directly to a BG tilemap (0x9800 or 0x9C00) with CGB palette attr */
void ui_print_map(uint16_t map_base, uint8_t tx, uint8_t ty, const char *str, uint8_t pal) BANKED;

/* Clear a rectangular block of tiles in a BG tilemap */
void ui_clear_rect(uint16_t map_base, uint8_t tx, uint8_t ty, uint8_t w, uint8_t h, uint8_t tile, uint8_t pal) BANKED;

/* Initialize the 2-row Top Tactical HUD on Tilemap 0x9C00 (rows 0..1) */
void hud_init(void) BANKED;

/* Refresh Top HUD telemetry (call once per frame during VBlank!) */
void hud_update(void) BANKED;

#endif /* HUD_H */
