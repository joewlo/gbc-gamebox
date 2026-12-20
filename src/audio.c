#include <gb/gb.h>
#include <stdint.h>
#include <string.h>
#include "audio.h"
#include "songs.h"

volatile uint8_t  audio_song_id     = 0;
volatile uint8_t  audio_playing     = 0;
volatile uint8_t  audio_muted       = 0;
volatile uint8_t  audio_ch_mute     = 0;
volatile uint8_t  audio_step        = 0;
volatile uint16_t audio_accum       = 0;
volatile uint8_t  audio_timeline_px = 0;
volatile uint8_t  audio_beat_pulse  = 0;
volatile uint8_t  audio_bar_pulse   = 0;
volatile uint8_t  audio_ch_level[4] = {0, 0, 0, 0};
volatile uint8_t  audio_bpm         = 124;

/* WRAM-cached frequency table & active song tracks so VBlank ISR NEVER touches ROM banking! */
static uint16_t wram_note_freq[61];
static uint8_t  wram_ch1[SONG_STEPS];
static uint8_t  wram_ch2[SONG_STEPS];
static uint8_t  wram_ch3[SONG_STEPS];
static uint8_t  wram_ch4[SONG_STEPS];

static volatile uint8_t  audio_lock      = 0;
static volatile uint8_t  audio_paused    = 0;
static uint16_t cur_step_inc             = 0;
static uint8_t  cur_ch1_duty             = 0x80;
static uint8_t  cur_ch1_env              = 0xC3;
static uint8_t  cur_ch2_duty             = 0x40;
static uint8_t  cur_ch2_env              = 0x72;
static uint8_t  cur_scale[8];
static volatile uint8_t  sfx_ch1_lock    = 0;
static volatile uint8_t  sfx_ch4_lock    = 0;
static volatile uint8_t  sfx_arp_timer   = 0;
static volatile uint8_t  sfx_arp_type    = 0;
static volatile uint8_t  sfx_arp_step    = 0;
static uint8_t  eq_div                   = 0;
static uint16_t ch1_cur_freq             = 0;
static uint8_t  ch1_hold_frames          = 0;
static uint8_t  ch1_active               = 0;

static void hw_silence_all(void) {
    NR12_REG = 0x00;
    NR14_REG = 0x80;
    NR22_REG = 0x00;
    NR24_REG = 0x80;
    NR30_REG = 0x00;
    NR42_REG = 0x00;
    NR44_REG = 0x80;
}

static void hw_load_wave(const uint8_t *wave16) {
    NR30_REG = 0x00; /* Disable CH3 before writing Wave RAM */
    volatile uint8_t *wram = (volatile uint8_t *)0xFF30;
    for (uint8_t i = 0; i < 16; i++) {
        wram[i] = wave16[i];
    }
    NR30_REG = 0x80; /* Re-enable CH3 DAC */
}

static void hw_play_ch1(uint16_t freq, uint8_t duty, uint8_t env, uint8_t sweep) {
    NR10_REG = sweep;
    NR11_REG = duty;
    NR12_REG = env;
    NR13_REG = (uint8_t)(freq & 0xFF);
    NR14_REG = (uint8_t)(0x80 | ((freq >> 8) & 0x07));
}

static void hw_play_ch2(uint16_t freq, uint8_t duty, uint8_t env) {
    NR21_REG = duty;
    NR22_REG = env;
    NR23_REG = (uint8_t)(freq & 0xFF);
    NR24_REG = (uint8_t)(0x80 | ((freq >> 8) & 0x07));
}

static void hw_play_ch3(uint16_t freq) {
    NR30_REG = 0x80;
    NR31_REG = 0x00;
    NR32_REG = 0x20; /* 100% volume */
    NR33_REG = (uint8_t)(freq & 0xFF);
    NR34_REG = (uint8_t)(0x80 | ((freq >> 8) & 0x07));
}

static void hw_play_drum(uint8_t drum) {
    switch (drum) {
        case DRUM_KICK:
            NR41_REG = 0x00;
            NR42_REG = 0xE1;
            NR43_REG = 0x62;
            NR44_REG = 0x80;
            audio_ch_level[3] = 7;
            break;
        case DRUM_SNARE:
            NR41_REG = 0x00;
            NR42_REG = 0xD2;
            NR43_REG = 0x43;
            NR44_REG = 0x80;
            audio_ch_level[3] = 6;
            break;
        case DRUM_HAT:
            NR41_REG = 0x20;
            NR42_REG = 0x61;
            NR43_REG = 0x11;
            NR44_REG = 0x80;
            if (audio_ch_level[3] < 3) audio_ch_level[3] = 3;
            break;
        case DRUM_OHAT:
            NR41_REG = 0x00;
            NR42_REG = 0x82;
            NR43_REG = 0x12;
            NR44_REG = 0x80;
            if (audio_ch_level[3] < 5) audio_ch_level[3] = 5;
            break;
        case DRUM_CLAP:
            NR41_REG = 0x00;
            NR42_REG = 0xC2;
            NR43_REG = 0x32;
            NR44_REG = 0x80;
            audio_ch_level[3] = 6;
            break;
        case DRUM_CRASH:
            NR41_REG = 0x00;
            NR42_REG = 0xE4;
            NR43_REG = 0x22;
            NR44_REG = 0x80;
            audio_ch_level[3] = 7;
            break;
        default:
            break;
    }
}

void audio_init(void) {
    audio_lock = 1;

    /* Copy frequency table once from Bank 3 into WRAM */
    uint8_t saved = _current_bank;
    SWITCH_ROM(SONGS_BANK);
    memcpy(wram_note_freq, gb_note_freq, sizeof(wram_note_freq));
    SWITCH_ROM(saved);

    NR52_REG = 0x80; /* Master sound ON */
    NR50_REG = 0x77; /* Max L/R volume */
    NR51_REG = 0xFF; /* All 4 channels to both L & R */
    hw_silence_all();
    audio_playing = 0;
    audio_muted = 0;
    audio_ch_mute = 0;
    audio_paused = 0;
    audio_step = 0;
    audio_accum = 0;
    audio_timeline_px = 0;
    audio_beat_pulse = 0;
    audio_bar_pulse = 0;

    audio_lock = 0;
}

void audio_play_song(uint8_t song_id) {
    if (song_id >= NUM_SONGS) song_id = 0;

    audio_lock = 1;
    audio_song_id = song_id;

    uint8_t wave_buf[16];
    uint8_t saved = _current_bank;
    SWITCH_ROM(SONGS_BANK);
    const SongData *s = &songs[song_id];
    audio_bpm    = s->bpm;
    cur_step_inc = s->step_inc;
    cur_ch1_duty = s->ch1_duty;
    cur_ch1_env  = s->ch1_env;
    cur_ch2_duty = s->ch2_duty;
    cur_ch2_env  = s->ch2_env;
    memcpy(wave_buf,  s->wave,  16);
    memcpy(cur_scale, s->scale, 8);
    memcpy(wram_ch1,  s->ch1,   SONG_STEPS);
    memcpy(wram_ch2,  s->ch2,   SONG_STEPS);
    memcpy(wram_ch3,  s->ch3,   SONG_STEPS);
    memcpy(wram_ch4,  s->ch4,   SONG_STEPS);
    SWITCH_ROM(saved);

    hw_silence_all();
    hw_load_wave(wave_buf);

    audio_step = 127; /* Will advance to 0 on first VBlank tick */
    audio_accum = 65535u - cur_step_inc;
    audio_timeline_px = 0;
    audio_beat_pulse = 8;
    audio_bar_pulse = 8;
    audio_playing = 1;
    audio_paused = 0;
    sfx_ch1_lock = 0;
    sfx_ch4_lock = 0;
    sfx_arp_timer = 0;
    sfx_arp_type = 0;

    audio_lock = 0;
}

void audio_stop(void) {
    audio_lock = 1;
    audio_playing = 0;
    hw_silence_all();
    for (uint8_t i = 0; i < 4; i++) audio_ch_level[i] = 0;
    audio_lock = 0;
}

void audio_set_paused(uint8_t paused) {
    audio_lock = 1;
    audio_paused = paused;
    if (paused) {
        NR50_REG = 0x22;
        hw_silence_all();
    } else if (!audio_muted) {
        NR50_REG = 0x77;
    }
    audio_lock = 0;
}

void audio_toggle_mute(void) {
    audio_lock = 1;
    audio_muted ^= 1;
    if (audio_muted) {
        NR50_REG = 0x00;
        hw_silence_all();
    } else {
        NR50_REG = audio_paused ? 0x22 : 0x77;
    }
    audio_lock = 0;
}

static void trigger_step(uint8_t step) {
    uint8_t n1 = wram_ch1[step];
    uint8_t n2 = wram_ch2[step];
    uint8_t n3 = wram_ch3[step];
    uint8_t d4 = wram_ch4[step];

    /* Beat pulses */
    if ((step & 3) == 0) {
        audio_beat_pulse = 8;
        if ((step & 15) == 0) {
            audio_bar_pulse = 8;
        }
    }

    if (audio_muted) return;

    /* CH1: Lead */
    if (!(audio_ch_mute & 0x01) && sfx_ch1_lock == 0) {
        if (n1 == NOTE_OFF) {
            NR12_REG = 0x00;
            NR14_REG = 0x80;
            audio_ch_level[0] = 0;
            ch1_active = 0;
        } else if (n1 >= 1 && n1 <= 60) {
            uint16_t f = wram_note_freq[n1];
            hw_play_ch1(f, cur_ch1_duty, cur_ch1_env, 0x00);
            ch1_cur_freq = f;
            ch1_hold_frames = 0;
            ch1_active = 1;
            audio_ch_level[0] = 7;
        } else if (d4 == DRUM_KICK && (!ch1_active || ch1_hold_frames > 14)) {
            /* Punchy 2-frame hardware pitch-sweep sub-kick when CH1 is open! */
            hw_play_ch1(0x0540u, 0x80, 0xB1, 0x17);
            ch1_active = 0;
        }
    }

    /* CH2: Harmony / Arpeggio */
    if (!(audio_ch_mute & 0x02)) {
        if (n2 == NOTE_OFF) {
            NR22_REG = 0x00;
            NR24_REG = 0x80;
            audio_ch_level[1] = 0;
        } else if (n2 >= 1 && n2 <= 60) {
            hw_play_ch2(wram_note_freq[n2], cur_ch2_duty, cur_ch2_env);
            audio_ch_level[1] = 6;
        }
    }

    /* CH3: Custom Wavetable Bassline */
    if (!(audio_ch_mute & 0x04)) {
        if (n3 == NOTE_OFF) {
            NR32_REG = 0x00;
            audio_ch_level[2] = 0;
        } else if (n3 >= 1 && n3 <= 60) {
            hw_play_ch3(wram_note_freq[n3]);
            audio_ch_level[2] = 7;
        }
    }

    /* CH4: Drum Machine */
    if (!(audio_ch_mute & 0x08) && sfx_ch4_lock == 0) {
        if (d4 != DRUM_NONE) {
            hw_play_drum(d4);
        }
    }
}

static void tick_sfx_arpeggio(void) {
    if (sfx_arp_type == 0) return;
    if (sfx_arp_timer > 0) {
        sfx_arp_timer--;
        return;
    }

    if (audio_muted) {
        sfx_arp_type = 0;
        return;
    }

    if (sfx_arp_type == 1) {
        uint8_t idx = (sfx_arp_step == 0) ? 4 : 7;
        uint16_t f = wram_note_freq[cur_scale[idx]];
        if (f) hw_play_ch1(f, 0x40, 0xB1, 0x00);
        sfx_ch1_lock = 4;
        sfx_arp_step++;
        if (sfx_arp_step >= 2) sfx_arp_type = 0;
        else sfx_arp_timer = 3;
    } else if (sfx_arp_type == 2) {
        static const uint8_t pat[4] = {2, 4, 5, 7};
        uint16_t f = wram_note_freq[cur_scale[pat[sfx_arp_step]]];
        if (f) hw_play_ch1(f, 0x80, 0xD2, 0x00);
        sfx_ch1_lock = 5;
        sfx_arp_step++;
        if (sfx_arp_step >= 4) sfx_arp_type = 0;
        else sfx_arp_timer = 3;
    } else if (sfx_arp_type == 3) {
        uint16_t f = wram_note_freq[cur_scale[sfx_arp_step & 7]];
        if (f) hw_play_ch1(f, 0x40, 0xD2, 0x00);
        sfx_ch1_lock = 5;
        sfx_arp_step++;
        if (sfx_arp_step >= 6) sfx_arp_type = 0;
        else sfx_arp_timer = 3;
    } else if (sfx_arp_type == 4) {
        uint8_t idx = (uint8_t)(5 - sfx_arp_step);
        uint16_t f = wram_note_freq[cur_scale[idx]];
        if (f) hw_play_ch1(f, 0x80, 0xC3, 0x00);
        sfx_ch1_lock = 8;
        sfx_arp_step++;
        if (sfx_arp_step >= 4) sfx_arp_type = 0;
        else sfx_arp_timer = 7;
    } else if (sfx_arp_type == 5) {
        /* Silver Cube: shimmering crystalline metallic triad */
        static const uint8_t pat_s[3] = {2, 4, 7};
        uint16_t f = wram_note_freq[cur_scale[pat_s[sfx_arp_step]]];
        if (f) hw_play_ch1(f, 0x00, 0xD2, 0x00);
        sfx_ch1_lock = 5;
        sfx_arp_step++;
        if (sfx_arp_step >= 3) sfx_arp_type = 0;
        else sfx_arp_timer = 3;
    } else if (sfx_arp_type == 6) {
        /* Gold Cube: triumphant blazing 6-note rising fanfare! */
        static const uint8_t pat_g[6] = {0, 2, 4, 5, 6, 7};
        uint16_t f = wram_note_freq[cur_scale[pat_g[sfx_arp_step]]];
        if (f) hw_play_ch1(f, 0x80, 0xE2, 0x00);
        sfx_ch1_lock = 5;
        sfx_arp_step++;
        if (sfx_arp_step >= 6) sfx_arp_type = 0;
        else sfx_arp_timer = 3;
    }
}

/* Hardware VBlank ISR (strict 59.7275 Hz — ZERO ROM bank switching, ZERO slowdown!) */
void audio_vbl_isr(void) {
    if (audio_lock) return;

    if (audio_beat_pulse > 0) audio_beat_pulse--;
    if (audio_bar_pulse > 0)  audio_bar_pulse--;

    eq_div++;
    if ((eq_div & 1) == 0) {
        if (audio_ch_level[0] > 0) audio_ch_level[0]--;
        if (audio_ch_level[1] > 0) audio_ch_level[1]--;
        if (audio_ch_level[2] > 0) audio_ch_level[2]--;
        if (audio_ch_level[3] > 0) audio_ch_level[3]--;
    }

    if (sfx_ch1_lock > 0) sfx_ch1_lock--;
    if (sfx_ch4_lock > 0) sfx_ch4_lock--;

    tick_sfx_arpeggio();

    if (!audio_playing || audio_paused) return;

    /* Expressive pro-chiptune vibrato on sustained CH1 lead notes */
    if (ch1_active && !audio_muted && !(audio_ch_mute & 0x01) && sfx_ch1_lock == 0) {
        if (ch1_hold_frames < 250) ch1_hold_frames++;
        if (ch1_hold_frames >= 8 && (ch1_hold_frames & 1) == 0) {
            static const int8_t vib[8] = { 0, 1, 2, 1, 0, -1, -2, -1 };
            uint16_t f = (uint16_t)((int16_t)ch1_cur_freq + vib[(ch1_hold_frames >> 1) & 7]);
            NR13_REG = (uint8_t)(f & 0xFF);
            NR14_REG = (uint8_t)((f >> 8) & 0x07); /* no retrigger! */
        }
    }

    if (audio_ch_mute & 0x01) { NR12_REG = 0x00; audio_ch_level[0] = 0; }
    if (audio_ch_mute & 0x02) { NR22_REG = 0x00; audio_ch_level[1] = 0; }
    if (audio_ch_mute & 0x04) { NR32_REG = 0x00; audio_ch_level[2] = 0; }
    if (audio_ch_mute & 0x08) { NR42_REG = 0x00; audio_ch_level[3] = 0; }

    uint16_t prev = audio_accum;
    audio_accum += cur_step_inc;
    if (audio_accum < prev) {
        uint8_t next_s = (uint8_t)((audio_step + 1) & 127);
        audio_step = next_s;
        trigger_step(next_s);
    }

    audio_timeline_px = (uint8_t)(((audio_step & 31) << 2) | (audio_accum >> 14));
}

/* ---------------------------------------------------------------------------
 * Synesthetic In-Key Sound Effects (Pure WRAM, ISR-safe)
 * --------------------------------------------------------------------------- */
void sfx_move(void) {
    if (audio_muted) return;
    audio_lock = 1;
    NR41_REG = 0x30;
    NR42_REG = 0x51;
    NR43_REG = 0x01;
    NR44_REG = 0xC0;
    sfx_ch4_lock = 2;
    audio_lock = 0;
}

void sfx_rotate(void) {
    if (audio_muted) return;
    audio_lock = 1;
    uint16_t f = wram_note_freq[cur_scale[3]];
    if (f) hw_play_ch1(f, 0x40, 0x91, 0x12);
    sfx_ch1_lock = 3;
    audio_lock = 0;
}

void sfx_drop(void) {
    if (audio_muted) return;
    audio_lock = 1;
    NR41_REG = 0x10;
    NR42_REG = 0xB1;
    NR43_REG = 0x54;
    NR44_REG = 0x80;
    sfx_ch4_lock = 3;
    audio_lock = 0;
}

void sfx_square_formed(void) {
    if (audio_muted) return;
    audio_lock = 1;
    sfx_arp_type = 1;
    sfx_arp_step = 0;
    sfx_arp_timer = 0;
    audio_lock = 0;
}

void sfx_timeline_hit(uint8_t combo_step) {
    if (audio_muted) return;
    audio_lock = 1;
    uint16_t f = wram_note_freq[cur_scale[combo_step & 7]];
    if (f) hw_play_ch1(f, 0x40, 0xD2, 0x00);
    sfx_ch1_lock = 5;
    audio_lock = 0;
}

void sfx_clear_burst(uint8_t count) {
    (void)count;
    if (audio_muted) return;
    audio_lock = 1;
    sfx_arp_type = 2;
    sfx_arp_step = 0;
    sfx_arp_timer = 0;
    ch1_active = 0;
    audio_lock = 0;
}

void sfx_silver_cube(void) {
    if (audio_muted) return;
    audio_lock = 1;
    sfx_arp_type = 5;
    sfx_arp_step = 0;
    sfx_arp_timer = 0;
    ch1_active = 0;
    audio_lock = 0;
}

void sfx_gold_cube(void) {
    if (audio_muted) return;
    audio_lock = 1;
    sfx_arp_type = 6;
    sfx_arp_step = 0;
    sfx_arp_timer = 0;
    ch1_active = 0;
    audio_lock = 0;
}

void sfx_skin_change(void) {
    if (audio_muted) return;
    audio_lock = 1;
    sfx_arp_type = 3;
    sfx_arp_step = 0;
    sfx_arp_timer = 0;
    audio_lock = 0;
}

void sfx_menu_move(void) {
    if (audio_muted) return;
    audio_lock = 1;
    uint16_t f = wram_note_freq[cur_scale[2]];
    if (f) hw_play_ch1(f, 0x40, 0x81, 0x00);
    sfx_ch1_lock = 3;
    audio_lock = 0;
}

void sfx_menu_confirm(void) {
    if (audio_muted) return;
    audio_lock = 1;
    sfx_arp_type = 1;
    sfx_arp_step = 0;
    sfx_arp_timer = 0;
    audio_lock = 0;
}

void sfx_gameover(void) {
    if (audio_muted) return;
    audio_lock = 1;
    sfx_arp_type = 4;
    sfx_arp_step = 0;
    sfx_arp_timer = 0;
    audio_lock = 0;
}
