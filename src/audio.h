#ifndef AUDIO_H
#define AUDIO_H

#include <stdint.h>

extern volatile uint8_t  audio_song_id;
extern volatile uint8_t  audio_playing;
extern volatile uint8_t  audio_muted;
extern volatile uint8_t  audio_ch_mute;      /* Bitmask: bit0=CH1, bit1=CH2, bit2=CH3, bit3=CH4 */
extern volatile uint8_t  audio_step;         /* 0..127 current 16th-note step */
extern volatile uint16_t audio_accum;        /* 0..65535 fractional phase within 16th note */
extern volatile uint8_t  audio_timeline_px;  /* 0..127 pixel position locked to 32 steps (2 bars) */
extern volatile uint8_t  audio_beat_pulse;   /* 8 -> 0 decay on every quarter-note beat */
extern volatile uint8_t  audio_bar_pulse;    /* 8 -> 0 decay on every bar downbeat */
extern volatile uint8_t  audio_ch_level[4];  /* 0..7 live equalizer level per channel */
extern volatile uint8_t  audio_bpm;

void audio_init(void);
void audio_play_song(uint8_t song_id);
void audio_stop(void);
void audio_set_paused(uint8_t paused);
void audio_toggle_mute(void);
void audio_vbl_isr(void);

/* Synesthetic in-key SFX */
void sfx_move(void);
void sfx_rotate(void);
void sfx_drop(void);
void sfx_square_formed(void);
void sfx_timeline_hit(uint8_t combo_step);
void sfx_clear_burst(uint8_t count);
void sfx_silver_cube(void);
void sfx_gold_cube(void);
void sfx_skin_change(void);
void sfx_menu_move(void);
void sfx_menu_confirm(void);
void sfx_gameover(void);

#endif /* AUDIO_H */
