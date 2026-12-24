#include <gb/gb.h>
#include <stdint.h>
#include <string.h>
#include "r60_audio.h"
#include "r60_assets.h"

uint8_t r60_audio_music_on  = 1;
uint8_t r60_audio_engine_on = 0;
uint8_t r60_audio_rpm       = 0;
uint8_t r60_audio_gravel    = 0;
uint8_t r60_audio_step      = 0;

/* WRAM cache for zero-bank-switch 59.73 Hz VBlank audio! */
static uint16_t r60_wram_freq[73];
static uint8_t  r60_wram_ch1[128];
static uint8_t  r60_wram_ch2[128];
static uint16_t r60_step_acc = 0xFFFFu;
static uint8_t  r60_ch1_sfx_lock = 0;
static uint8_t  r60_ch4_sfx_lock = 0;
static uint8_t  r60_eng_phase = 0;

/* 144 BPM 16th-note step increment per 59.7275 Hz VBlank */
#define R60_STEP_INC_144BPM 10534u

void r60_audio_init(void) {
    uint8_t saved = _current_bank;
    SWITCH_ROM(R60_ASSETS_BANK);
    memcpy(r60_wram_freq, note_freq_lut, sizeof(r60_wram_freq));
    memcpy(r60_wram_ch1,  rally_music_ch1, 128);
    memcpy(r60_wram_ch2,  rally_music_ch2, 128);

    NR52_REG = 0x80;
    NR50_REG = 0x77;
    NR51_REG = 0xFF;

    NR30_REG = 0x00;
    for (uint8_t i = 0; i < 16; i++) {
        ((volatile uint8_t *)0xFF30)[i] = engine_wave_ram[i];
    }
    NR30_REG = 0x80;
    NR32_REG = 0x00;
    SWITCH_ROM(saved);

    r60_audio_engine_on = 0;
    r60_audio_gravel = 0;
    r60_audio_rpm = 0;
    r60_audio_step = 0;
    r60_step_acc = 0xFFFFu;
    r60_ch1_sfx_lock = 0;
    r60_ch4_sfx_lock = 0;
}

void r60_audio_toggle_music(void) {
    r60_audio_music_on ^= 1;
    if (!r60_audio_music_on) {
        NR12_REG = 0x00; NR14_REG = 0x80;
        NR22_REG = 0x00; NR24_REG = 0x80;
    }
}

void r60_audio_sfx_pace(void) {
    r60_ch1_sfx_lock = 10;
    uint16_t f = r60_wram_freq[52];
    NR10_REG = 0x16;
    NR11_REG = 0x80;
    NR12_REG = 0xD2;
    NR13_REG = (uint8_t)(f & 0xFF);
    NR14_REG = (uint8_t)(0x80 | ((f >> 8) & 0x07));
}

void r60_audio_sfx_checkpoint(void) {
    r60_ch1_sfx_lock = 20;
    uint16_t f = r60_wram_freq[57];
    NR10_REG = 0x25;
    NR11_REG = 0x80;
    NR12_REG = 0xF3;
    NR13_REG = (uint8_t)(f & 0xFF);
    NR14_REG = (uint8_t)(0x80 | ((f >> 8) & 0x07));
}

void r60_audio_sfx_crash(void) {
    r60_ch4_sfx_lock = 18;
    NR41_REG = 0x00;
    NR42_REG = 0xF3;
    NR43_REG = 0x67;
    NR44_REG = 0x80;
}

void r60_audio_sfx_countdown(uint8_t go) {
    r60_ch1_sfx_lock = 16;
    uint16_t f = r60_wram_freq[go ? 52 : 40];
    NR10_REG = 0x00;
    NR11_REG = 0x80;
    NR12_REG = 0xE2;
    NR13_REG = (uint8_t)(f & 0xFF);
    NR14_REG = (uint8_t)(0x80 | ((f >> 8) & 0x07));
}

void r60_audio_vbl_isr(void) {
    r60_eng_phase++;
    if (r60_ch1_sfx_lock > 0) r60_ch1_sfx_lock--;
    if (r60_ch4_sfx_lock > 0) r60_ch4_sfx_lock--;

    if (r60_audio_engine_on) {
        uint16_t ef = (uint16_t)(540u + ((uint16_t)r60_audio_rpm * 11u) + ((r60_eng_phase & 1) ? 14u : 0u));
        if (ef > 1860u) ef = 1860u;
        NR32_REG = (r60_audio_rpm > 12) ? 0x20 : 0x40;
        NR33_REG = (uint8_t)(ef & 0xFF);
        if ((r60_eng_phase & 7) == 0) {
            NR34_REG = (uint8_t)(0x80 | ((ef >> 8) & 0x07));
        } else {
            NR34_REG = (uint8_t)((ef >> 8) & 0x07);
        }
    } else {
        NR32_REG = 0x00;
    }

    if (r60_ch4_sfx_lock == 0) {
        if (r60_audio_engine_on && r60_audio_gravel > 0) {
            if ((r60_eng_phase & 3) == 0) {
                NR41_REG = 0x00;
                NR42_REG = (r60_audio_gravel >= 2) ? 0x91 : 0x61;
                NR43_REG = (r60_audio_gravel >= 3) ? 0x44 : (r60_audio_gravel == 2) ? 0x33 : 0x22;
                NR44_REG = 0x80;
            }
        }
    }

    uint16_t prev = r60_step_acc;
    r60_step_acc += R60_STEP_INC_144BPM;
    if (r60_step_acc >= prev) return;

    uint8_t s = r60_audio_step;
    r60_audio_step = (uint8_t)((s + 1) & 127);

    if (!r60_audio_music_on) return;

    if (r60_ch1_sfx_lock == 0) {
        uint8_t n1 = r60_wram_ch1[s];
        if (n1 > 0 && n1 < 73) {
            uint16_t f = r60_wram_freq[n1];
            NR10_REG = 0x00;
            NR11_REG = 0x80;
            NR12_REG = 0x93;
            NR13_REG = (uint8_t)(f & 0xFF);
            NR14_REG = (uint8_t)(0x80 | ((f >> 8) & 0x07));
        }
    }

    uint8_t n2 = r60_wram_ch2[s];
    if (n2 > 0 && n2 < 73) {
        uint16_t f = r60_wram_freq[n2];
        NR21_REG = 0x40;
        NR22_REG = 0x61;
        NR23_REG = (uint8_t)(f & 0xFF);
        NR24_REG = (uint8_t)(0x80 | ((f >> 8) & 0x07));
    }

    if (r60_ch4_sfx_lock == 0 && (!r60_audio_engine_on || r60_audio_gravel == 0)) {
        if ((s & 3) == 0) {
            NR41_REG = 0x00; NR42_REG = 0x81; NR43_REG = 0x55; NR44_REG = 0x80;
        } else if ((s & 1) == 0) {
            NR41_REG = 0x00; NR42_REG = 0x41; NR43_REG = 0x12; NR44_REG = 0x80;
        }
    }
}
