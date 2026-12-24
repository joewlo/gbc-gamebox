#ifndef BANK0_H
#define BANK0_H

#include <stdint.h>

extern uint16_t cur_bg_pal[32];
extern uint16_t cur_rail_beat_pal[4];
extern uint16_t cur_well_beat_pal[4];
extern uint16_t cur_obj_pal[24];
extern char     cur_skin_name[11];
extern char     cur_skin_sub[15];
extern uint8_t  cur_skin_bpm;
extern uint8_t  loaded_skin_id;
extern uint8_t  morph_active;

void bank0_load_base_assets(void);
void bank0_load_skin(uint8_t skin_id);
void bank0_load_tetris_palettes(void);
void bank0_load_columns_palettes(void);
void bank0_apply_cube_shimmer(uint8_t forge_tm, uint8_t forge_gold, uint8_t bar_pulse);
void bank0_start_skin_morph(uint8_t target_skin, uint8_t pal_mode);
void bank0_update_skin_morph(void);
void bank0_apply_beat_palettes(uint8_t beat_pulse, uint8_t flash_timer);
void bank0_get_skin_info(uint8_t skin_id, char *name_out, char *sub_out, uint8_t *bpm_out);
void bank0_tet_get_cells(uint8_t shape, uint8_t rot, int8_t out_x[4], int8_t out_y[4]);

/* Safe Bank-1, Bank-4, Bank-5, Bank-6 & Bank-7 trampolines */
void call_game_init(void);
void call_game_update(uint8_t joy, uint8_t joy_pressed);
void call_render_init_screen(uint8_t state);
void call_render_frame(void);
void call_tetris_start(uint8_t start_skin, uint8_t is_60s);
void call_tetris_update(uint8_t joy, uint8_t joy_pressed);
void call_g2048_start(uint8_t start_skin, uint8_t is_60s);
void call_g2048_update(uint8_t joy_pressed);
void call_columns_start(uint8_t start_skin, uint8_t is_60s);
void call_columns_update(uint8_t joy, uint8_t joy_pressed);

#endif /* BANK0_H */
