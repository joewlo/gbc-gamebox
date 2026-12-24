#ifndef AUDIO_H
#define AUDIO_H

#include <stdint.h>
#include <gb/gb.h>

#define SFX_NONE   0
#define SFX_BEEP   1
#define SFX_GO     2
#define SFX_HOP    3
#define SFX_LAUNCH 4
#define SFX_WHIP   5
#define SFX_STOMP  6
#define SFX_ROOT   7
#define SFX_CRASH  8
#define SFX_SKID   9
#define SFX_SECTOR 10
#define SFX_FINISH 11
#define SFX_MENU   12
#define SFX_PEDAL  13

#define SONG_NONE  0
#define SONG_TITLE 1
#define SONG_RACE  2

extern uint8_t bb_audio_muted;

void bb_audio_init(void) BANKED;
void bb_audio_set_song(uint8_t song_id) BANKED;
void bb_audio_play_sfx(uint8_t sfx_id) BANKED;
void bb_audio_toggle_mute(void) BANKED;
void bb_audio_tick(void) BANKED; /* Call once per VBlank (60Hz) */

#endif /* AUDIO_H */
