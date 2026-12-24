#ifndef R60_AUDIO_H
#define R60_AUDIO_H

#include <stdint.h>

extern uint8_t r60_audio_music_on;
extern uint8_t r60_audio_engine_on;
extern uint8_t r60_audio_rpm;
extern uint8_t r60_audio_gravel;
extern uint8_t r60_audio_step;

void r60_audio_init(void);
void r60_audio_vbl_isr(void);
void r60_audio_toggle_music(void);
void r60_audio_sfx_pace(void);
void r60_audio_sfx_checkpoint(void);
void r60_audio_sfx_crash(void);
void r60_audio_sfx_countdown(uint8_t go);

#endif /* R60_AUDIO_H */
