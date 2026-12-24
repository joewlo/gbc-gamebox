#pragma bank 18
#include <gb/gb.h>
#include "bb_audio.h"

uint8_t bb_audio_muted = 0;

static uint8_t current_song = SONG_NONE;
static uint8_t step_timer   = 0;
static uint8_t step_idx     = 0;

static uint8_t sfx_ch1_timer = 0;
static uint8_t sfx_ch4_timer = 0;

/* Custom gritty 4-bit 32-sample saw/slap-bass wavetable for CH3 (0xFF30..0xFF3F) */
static const uint8_t wave_bass[16] = {
    0xFF, 0xEE, 0xDD, 0xCC, 0xBA, 0x98, 0x76, 0x54,
    0x32, 0x10, 0x01, 0x23, 0x45, 0x67, 0x9A, 0xCD
};

/* Standard GB frequency lookup (E2..E5 chromatic indices)
 * 0=Rest, 1=E2, 2=F2, 3=G2, 4=A2, 5=B2, 6=C3, 7=D3,
 * 8=E3, 9=F#3, 10=G3, 11=A3, 12=B3, 13=C4, 14=D4, 15=E4, 16=G4 */
static const uint16_t note_freq[17] = {
    0,
    458,  /* 1: E2  (82.4 Hz) */
    544,  /* 2: F2  (87.3 Hz) */
    710,  /* 3: G2  (98.0 Hz) */
    854,  /* 4: A2  (110 Hz)  */
    986,  /* 5: B2  (123.5 Hz)*/
    1046, /* 6: C3  (130.8 Hz)*/
    1155, /* 7: D3  (146.8 Hz)*/
    1253, /* 8: E3  (164.8 Hz)*/
    1340, /* 9: F#3 (185.0 Hz)*/
    1379, /* 10: G3 (196.0 Hz)*/
    1452, /* 11: A3 (220.0 Hz)*/
    1517, /* 12: B3 (246.9 Hz)*/
    1546, /* 13: C4 (261.6 Hz)*/
    1602, /* 14: D4 (293.7 Hz)*/
    1650, /* 15: E4 (329.6 Hz)*/
    1714  /* 16: G4 (392.0 Hz)*/
};

/* Driving 32-step PNW Enduro/Punk Rock Downhill Theme (E minor / Phrygian energy!) */
static const uint8_t race_lead[32] = {
    15, 0, 15, 14, 12, 0, 10, 12,
    14, 0, 12, 10, 8,  0, 10, 0,
    15, 0, 16, 15, 14, 0, 12, 14,
    15, 14, 12, 10, 12, 0, 8, 0
};

static const uint8_t race_chord[32] = {
    8,  8,  12, 8,  10, 10, 12, 10,
    7,  7,  11, 7,  8,  8,  10, 8,
    6,  6,  10, 6,  7,  7,  11, 7,
    8,  8,  12, 12, 11, 10, 8,  0
};

static const uint8_t race_bass[32] = {
    1, 1, 8, 1, 3, 3, 10, 3,
    7, 7, 4, 7, 1, 1, 5,  1,
    6, 6, 3, 6, 7, 7, 4,  7,
    1, 1, 3, 4, 5, 5, 7,  5
};

/* Atmospheric Title Theme (moody Pacific NW alpine dusk synth) */
static const uint8_t title_lead[32] = {
    8, 0, 0, 10, 12, 0, 15, 0,
    14, 0, 12, 0, 10, 0, 0, 0,
    13, 0, 0, 12, 10, 0, 14, 0,
    12, 0, 9, 0, 8, 0, 0, 0
};

static const uint8_t title_bass[32] = {
    1, 0, 5, 0, 8, 0, 5, 0,
    3, 0, 7, 0, 10, 0, 7, 0,
    6, 0, 10, 0, 13, 0, 10, 0,
    5, 0, 9, 0, 12, 0, 5, 0
};

static void load_wave_ram(void) {
    NR30_REG = 0x00; /* Disable CH3 while loading wave RAM */
    volatile uint8_t *w = (volatile uint8_t *)0xFF30U;
    for (uint8_t i = 0; i < 16; i++) {
        w[i] = wave_bass[i];
    }
    NR30_REG = 0x80;
}

void bb_audio_init(void) BANKED {
    NR52_REG = 0x80; /* Master APU ON */
    NR50_REG = 0x77; /* Full L/R volume */
    NR51_REG = 0xFF; /* Route all 4 channels L+R */
    load_wave_ram();
    bb_audio_muted = 0;
    current_song = SONG_NONE;
    step_timer = 0;
    step_idx = 0;
    sfx_ch1_timer = 0;
    sfx_ch4_timer = 0;
}

void bb_audio_set_song(uint8_t song_id) BANKED {
    if (current_song == song_id) return;
    current_song = song_id;
    step_idx = 0;
    step_timer = 1;
    if (song_id == SONG_NONE) {
        NR12_REG = 0x00;
        NR22_REG = 0x00;
        NR32_REG = 0x00;
        NR42_REG = 0x00;
    }
}

void bb_audio_toggle_mute(void) BANKED {
    bb_audio_muted ^= 1;
    if (bb_audio_muted) {
        NR50_REG = 0x00;
    } else {
        NR50_REG = 0x77;
    }
}

static void play_ch1(uint16_t freq, uint8_t sweep, uint8_t duty, uint8_t env) {
    NR10_REG = sweep;
    NR11_REG = duty;
    NR12_REG = env;
    NR13_REG = (uint8_t)(freq & 0xFFU);
    NR14_REG = (uint8_t)(0x80U | ((freq >> 8) & 0x07U));
}

static void play_ch2(uint16_t freq, uint8_t duty, uint8_t env) {
    NR21_REG = duty;
    NR22_REG = env;
    NR23_REG = (uint8_t)(freq & 0xFFU);
    NR24_REG = (uint8_t)(0x80U | ((freq >> 8) & 0x07U));
}

static void play_ch3(uint16_t freq) {
    NR30_REG = 0x80;
    NR32_REG = 0x20; /* 100% wave volume */
    NR33_REG = (uint8_t)(freq & 0xFFU);
    NR34_REG = (uint8_t)(0x80U | ((freq >> 8) & 0x07U));
}

static void play_ch4(uint8_t env, uint8_t poly) {
    NR41_REG = 0x00;
    NR42_REG = env;
    NR43_REG = poly;
    NR44_REG = 0x80;
}

void bb_audio_play_sfx(uint8_t sfx_id) BANKED {
    if (bb_audio_muted) return;

    switch (sfx_id) {
        case SFX_MENU:
            play_ch1(1546, 0x00, 0x80, 0x91);
            sfx_ch1_timer = 8;
            break;
        case SFX_BEEP:
            play_ch1(1379, 0x00, 0x80, 0xB2);
            sfx_ch1_timer = 14;
            break;
        case SFX_GO:
            play_ch1(1650, 0x12, 0x80, 0xF3);
            sfx_ch1_timer = 24;
            break;
        case SFX_HOP:
            /* Snappy upward pitch sweep */
            play_ch1(1200, 0x14, 0x40, 0xC2);
            sfx_ch1_timer = 12;
            break;
        case SFX_LAUNCH:
            /* Big kicker air whoosh + rising sweep */
            play_ch1(1050, 0x24, 0x80, 0xE3);
            play_ch4(0x92, 0x32);
            sfx_ch1_timer = 20;
            sfx_ch4_timer = 14;
            break;
        case SFX_WHIP:
            play_ch1(1450, 0x15, 0x40, 0xB2);
            sfx_ch1_timer = 12;
            break;
        case SFX_STOMP:
            /* Crisp triumphant high chime */
            play_ch1(1714, 0x11, 0x80, 0xE2);
            sfx_ch1_timer = 18;
            break;
        case SFX_ROOT:
            /* Hollow wooden suspension rattle */
            play_ch4(0xB1, 0x54);
            sfx_ch4_timer = 10;
            break;
        case SFX_SKID:
            /* Loam gravel tire hiss */
            play_ch4(0x71, 0x22);
            sfx_ch4_timer = 6;
            break;
        case SFX_CRASH:
            /* Heavy boulder crunch + descending sweep */
            play_ch1(900, 0x3D, 0x00, 0xF4);
            play_ch4(0xF3, 0x65);
            sfx_ch1_timer = 28;
            sfx_ch4_timer = 26;
            break;
        case SFX_SECTOR:
            play_ch1(1602, 0x12, 0x80, 0xC2);
            sfx_ch1_timer = 16;
            break;
        case SFX_FINISH:
            play_ch1(1650, 0x11, 0x80, 0xF5);
            play_ch2(1714, 0x80, 0xD5);
            sfx_ch1_timer = 40;
            break;
        case SFX_PEDAL:
            /* Crisp subtle crank/freewheel click without drowning music */
            if (sfx_ch4_timer == 0) {
                play_ch4(0x51, 0x12);
                sfx_ch4_timer = 3;
            }
            break;
        default:
            break;
    }
}

void bb_audio_tick(void) BANKED {
    if (sfx_ch1_timer > 0) sfx_ch1_timer--;
    if (sfx_ch4_timer > 0) sfx_ch4_timer--;

    if (bb_audio_muted || current_song == SONG_NONE) return;

    if (step_timer > 0) {
        step_timer--;
        return;
    }

    if (current_song == SONG_RACE) {
        step_timer = 4; /* Driving ~150 BPM rock tempo calibrated for 30Hz race loop! */

        uint8_t n1 = race_lead[step_idx];
        uint8_t n2 = race_chord[step_idx];
        uint8_t n3 = race_bass[step_idx];

        if (n1 && sfx_ch1_timer == 0) {
            play_ch1(note_freq[n1], 0x00, 0x80, 0x82);
        }
        if (n2) {
            play_ch2(note_freq[n2], 0x40, 0x62);
        }
        if (n3) {
            play_ch3(note_freq[n3]);
        }

        /* Driving rock percussion on CH4 (kick on 0/4, snare on 2/6, hats in between) */
        if (sfx_ch4_timer == 0) {
            uint8_t beat = step_idx & 7U;
            if (beat == 0 || beat == 4) {
                play_ch4(0x81, 0x64); /* Punchy low kick */
            } else if (beat == 2 || beat == 6) {
                play_ch4(0x91, 0x33); /* Crisp snare */
            } else if (beat & 1U) {
                play_ch4(0x41, 0x11); /* Closed hi-hat */
            }
        }
    } else if (current_song == SONG_TITLE) {
        step_timer = 13; /* Atmospheric dusk synth groove */
        uint8_t n1 = title_lead[step_idx];
        uint8_t n3 = title_bass[step_idx];
        if (n1 && sfx_ch1_timer == 0) {
            play_ch1(note_freq[n1], 0x00, 0x40, 0x73);
        }
        if (n3) {
            play_ch3(note_freq[n3]);
        }
        if (sfx_ch4_timer == 0 && (step_idx & 3U) == 0) {
            play_ch4(0x51, 0x55);
        }
    }

    step_idx = (step_idx + 1U) & 31U;
}
