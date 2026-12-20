#!/usr/bin/env python3
"""
Compose and compile the 6-track 4-channel GBC soundtrack for LUMINA.
Generates:
  src/songs.h
  src/songs_data.c (compiled into ROM bank 3)

Every track has 8 bars x 16 sixteenth-note steps = 128 steps, custom CH3 32-sample
wavetable, per-channel duty/envelope voicing, exact GBC 59.7275Hz BPM timing,
and an 8-note musical scale table for synesthetic in-key SFX!
"""

import math
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SRC_DIR = ROOT / "src"

NOTE_MAP = {
    'C': 0, 'C#': 1, 'Db': 1, 'D': 2, 'D#': 3, 'Eb': 3,
    'E': 4, 'E#': 5, 'F': 5, 'F#': 6, 'Gb': 6, 'G': 7, 'G#': 8, 'Ab': 8,
    'A': 9, 'A#': 10, 'Bb': 10, 'B': 11,
}

# Note encoding:
#   0   = hold / sustain previous (or stay silent if none)
#   1..60 = MIDI 36 (C2) .. MIDI 95 (B6)
#   255 = explicit note off / rest cut
NOTE_HOLD = 0
NOTE_OFF  = 255

DRUM_MAP = {
    '.': 0,  # rest
    'K': 1,  # kick
    'S': 2,  # snare
    'H': 3,  # closed hi-hat
    'O': 4,  # open hi-hat
    'C': 5,  # clap / rim
    'X': 6,  # crash / accent
}

def parse_note(tok):
    tok = tok.strip()
    if tok in ('.', '-'):
        return NOTE_HOLD
    if tok in ('_', 'x', 'OFF'):
        return NOTE_OFF
    # e.g. F#4, Bb3, C5
    if len(tok) >= 2 and tok[1] in ('#', 'b'):
        name = tok[:2]
        octv = int(tok[2:])
    else:
        name = tok[:1]
        octv = int(tok[1:])
    midi = (octv + 1) * 12 + NOTE_MAP[name]
    idx = midi - 36 + 1
    assert 1 <= idx <= 60, f"Note {tok} (MIDI {midi}) out of range C2..B6"
    return idx

def parse_bar(s):
    tokens = s.split()
    assert len(tokens) == 16, f"Bar must have 16 tokens, got {len(tokens)}: {s!r}"
    return [parse_note(t) for t in tokens]

def parse_drum_bar(s):
    s = s.replace(" ", "")
    assert len(s) == 16, f"Drum bar must have 16 chars, got {len(s)}: {s!r}"
    return [DRUM_MAP[c] for c in s]

def pack_wave(samples32):
    assert len(samples32) == 32
    out = []
    for i in range(0, 32, 2):
        hi = max(0, min(15, int(samples32[i])))
        lo = max(0, min(15, int(samples32[i+1])))
        out.append((hi << 4) | lo)
    return out

# Custom 32-sample 4-bit waveforms for CH3 bass
WAVE_TRANCE_SAW = pack_wave([
    15,14,13,12,11,10, 9, 8, 7, 6, 5, 4, 3, 2, 1, 0,
    14,13,12,11,10, 9, 8, 7, 6, 5, 4, 3, 2, 1, 0, 1,
])
WAVE_ELECTRO_SLAP = pack_wave([
    15,15,14,12, 8, 4, 2, 6,11,13,10, 6, 3, 1, 0, 0,
     2, 5, 9,12,10, 7, 4, 2, 1, 0, 1, 3, 6, 9,12,14,
])
WAVE_SUB_SINE = pack_wave([
     8,10,12,13,14,15,15,15,14,13,11, 9, 8, 6, 5, 4,
     3, 2, 1, 0, 0, 0, 1, 2, 3, 4, 5, 6, 7, 7, 8, 8,
])
WAVE_ACID_303 = pack_wave([
    15,15,15,13, 9, 4, 1, 8,14,12, 7, 2, 0, 5,11, 9,
     5, 1, 0, 3, 7, 6, 3, 0, 1, 4, 3, 1, 0, 0, 2, 8,
])
WAVE_FUNK_TRI = pack_wave([
     0, 2, 4, 6, 8,11,13,15,15,13,10, 7, 5, 3, 2, 1,
     2, 4, 7,10,12,14,13,11, 8, 6, 4, 3, 2, 1, 0, 0,
])
WAVE_SUPERSAW = pack_wave([
    15,13,15,12,10,13, 9, 7,10, 6, 4, 7, 3, 2, 4, 1,
    14,12,14,11, 9,12, 8, 6, 9, 5, 3, 6, 2, 1, 3, 0,
])

def build_song(bpm, ch1_duty, ch1_env, ch2_duty, ch2_env, wave, scale_notes, bars):
    """
    bars: list of 8 dicts, each with keys 'ch1', 'ch2', 'ch3', 'ch4' (16-step strings).
    """
    assert len(bars) == 8
    ch1, ch2, ch3, ch4 = [], [], [], []
    for b in bars:
        ch1.extend(parse_bar(b["ch1"]))
        ch2.extend(parse_bar(b["ch2"]))
        ch3.extend(parse_bar(b["ch3"]))
        ch4.extend(parse_drum_bar(b["ch4"]))
    # Exact 16-bit fractional 16th-note increment per frame (59.7275 fps)
    # steps_per_sec = bpm * 4 / 60.0
    step_inc = int(round(65536.0 * (bpm * 4.0 / 60.0) / 59.7275))
    return {
        "bpm": bpm,
        "step_inc": step_inc,
        "ch1_duty": ch1_duty,
        "ch1_env": ch1_env,
        "ch2_duty": ch2_duty,
        "ch2_env": ch2_env,
        "wave": wave,
        "scale": [parse_note(n) for n in scale_notes],
        "ch1": ch1,
        "ch2": ch2,
        "ch3": ch3,
        "ch4": ch4,
    }

# Duty register values (NRx1 upper 2 bits):
DUTY_12 = 0x00
DUTY_25 = 0x40
DUTY_50 = 0x80
DUTY_75 = 0xC0

# =============================================================================
# 6 ORIGINAL KILLER SOUNDTRACKS FOR LUMINA
# =============================================================================
SONGS = [
    # -------------------------------------------------------------------------
    # TRACK 0: SHININ' (124 BPM, F# Minor / A Major — Euphoric House Trance)
    # Progression: F#m7 | Dmaj7 | A | E | Bm7 | Dmaj7 | A | C#7
    # -------------------------------------------------------------------------
    build_song(
        bpm=124,
        ch1_duty=DUTY_50, ch1_env=0xC3,
        ch2_duty=DUTY_25, ch2_env=0x72,
        wave=WAVE_TRANCE_SAW,
        scale_notes=["F#4","A4","B4","C#5","E5","F#5","A5","C#6"],
        bars=[
            # Bar 1: F#m7
            {
                "ch1": "F#5 . . E5 . . C#5 . B4 . C#5 . A4 . . .",
                "ch2": "F#4 A4 C#5 E5 F#4 A4 C#5 E5 F#4 A4 C#5 E5 F#4 A4 C#5 E5",
                "ch3": "F#2 . F#3 . F#2 . F#3 . F#2 . F#3 . F#2 . E2 .",
                "ch4": "K.H.C.O.K.H.C.H.",
            },
            # Bar 2: Dmaj7
            {
                "ch1": "D5 . . E5 . . F#5 . A5 . . F#5 . E5 . .",
                "ch2": "D4 F#4 A4 C#5 D4 F#4 A4 C#5 D4 F#4 A4 C#5 D4 F#4 A4 C#5",
                "ch3": "D2 . D3 . D2 . D3 . D2 . D3 . D2 . E2 .",
                "ch4": "K.H.C.O.K.H.C.HO",
            },
            # Bar 3: A major
            {
                "ch1": "A5 . . E5 . . C#5 . E5 . F#5 . E5 . C#5 .",
                "ch2": "A4 C#5 E5 A5 A4 C#5 E5 A5 A4 C#5 E5 A5 A4 C#5 E5 A5",
                "ch3": "A2 . A3 . A2 . A3 . A2 . A3 . A2 . G#2 .",
                "ch4": "K.H.C.O.K.H.C.H.",
            },
            # Bar 4: E major
            {
                "ch1": "B4 . . C#5 . . E5 . G#5 . F#5 . E5 . B4 .",
                "ch2": "E4 G#4 B4 E5 E4 G#4 B4 E5 E4 G#4 B4 E5 E4 G#4 B4 E5",
                "ch3": "E2 . E3 . E2 . E3 . E2 . E3 . G#2 . B2 .",
                "ch4": "K.H.C.O.K.S.C.SS",
            },
            # Bar 5: Bm7
            {
                "ch1": "D5 . F#5 . A5 . F#5 . D5 . . B4 . D5 . .",
                "ch2": "B4 D5 F#5 A5 B4 D5 F#5 A5 B4 D5 F#5 A5 B4 D5 F#5 A5",
                "ch3": "B2 . B3 . B2 . B3 . B2 . B3 . B2 . C#3 .",
                "ch4": "X.H.C.O.K.H.C.H.",
            },
            # Bar 6: Dmaj7
            {
                "ch1": "F#5 . . A5 . . B5 . A5 . F#5 . E5 . D5 .",
                "ch2": "D4 F#4 A4 D5 D4 F#4 A4 D5 D4 F#4 A4 D5 D4 F#4 A4 D5",
                "ch3": "D2 . D3 . D2 . D3 . D2 . D3 . F#2 . A2 .",
                "ch4": "K.H.C.O.K.H.C.HO",
            },
            # Bar 7: A major (soaring climax)
            {
                "ch1": "C#6 . . B5 . . A5 . E5 . A5 . B5 . C#6 .",
                "ch2": "A4 C#5 E5 A5 A4 C#5 E5 A5 A4 C#5 E5 A5 A4 C#5 E5 A5",
                "ch3": "A2 . A3 . A2 . A3 . A2 . E3 . A2 . G#2 .",
                "ch4": "K.H.C.O.K.H.C.H.",
            },
            # Bar 8: C#7 turnaround
            {
                "ch1": "G#5 . . F#5 . . E#5 . C#5 . E#5 . G#5 . B5 .",
                "ch2": "C#4 F4 G#4 B4 C#4 F4 G#4 B4 C#5 B4 G#4 F4 C#5 B4 G#4 F4",
                "ch3": "C#2 . C#3 . C#2 . C#3 . C#2 . G#2 . B2 . C#3 .",
                "ch4": "K.H.C.O.K.S.S.SS",
            },
        ]
    ),

    # -------------------------------------------------------------------------
    # TRACK 1: TOKYO NEON (136 BPM, C Minor — Shibuya Electro-Pop / Synthwave)
    # Progression: Cm | Ab | Bb | G7 | Cm | Eb | Fm | G7
    # -------------------------------------------------------------------------
    build_song(
        bpm=136,
        ch1_duty=DUTY_25, ch1_env=0xC2,
        ch2_duty=DUTY_50, ch2_env=0x82,
        wave=WAVE_ELECTRO_SLAP,
        scale_notes=["C4","Eb4","F4","G4","Bb4","C5","Eb5","G5"],
        bars=[
            # Bar 1: Cm
            {
                "ch1": "C5 . Eb5 . G5 . . F5 Eb5 . C5 . Bb4 . C5 .",
                "ch2": "C4 . _ G4 . _ Eb4 . C4 . _ G4 . _ Eb4 .",
                "ch3": "C2 C2 C3 . C2 . Bb2 . C2 C2 C3 . G2 . Bb2 .",
                "ch4": "K.H.S.H.K.K.S.H.",
            },
            # Bar 2: Ab
            {
                "ch1": "Ab5 . . G5 . . Eb5 . C5 . Eb5 . G5 . F5 .",
                "ch2": "Ab3 . _ Eb4 . _ C4 . Ab3 . _ Eb4 . _ C4 .",
                "ch3": "Ab2 Ab2 Ab3 . Ab2 . G2 . Ab2 Ab2 Ab3 . Eb2 . Ab2 .",
                "ch4": "K.H.S.H.K.K.S.HO",
            },
            # Bar 3: Bb
            {
                "ch1": "Bb5 . . F5 . . D5 . F5 . G5 . F5 . D5 .",
                "ch2": "Bb3 . _ F4 . _ D4 . Bb3 . _ F4 . _ D4 .",
                "ch3": "Bb2 Bb2 Bb3 . Bb2 . F2 . Bb2 Bb2 Bb3 . F2 . Bb2 .",
                "ch4": "K.H.S.H.K.K.S.H.",
            },
            # Bar 4: G7
            {
                "ch1": "G5 . F5 . D5 . B4 . G4 . B4 . D5 . F5 .",
                "ch2": "G3 . _ D4 . _ B3 . G3 . B3 . D4 . F4 .",
                "ch3": "G2 G2 G3 . G2 . F2 . G2 . B2 . D3 . F3 .",
                "ch4": "K.H.S.H.K.S.S.CC",
            },
            # Bar 5: Cm (high energy hook)
            {
                "ch1": "C6 . Bb5 . G5 . Eb5 . C5 . Eb5 . G5 . Bb5 .",
                "ch2": "C4 Eb4 G4 C5 C4 Eb4 G4 C5 C4 Eb4 G4 C5 C4 Eb4 G4 C5",
                "ch3": "C2 . C3 C2 . C3 Bb2 . C2 . C3 C2 . G2 Bb2 .",
                "ch4": "X.H.S.H.K.K.S.H.",
            },
            # Bar 6: Eb
            {
                "ch1": "Bb5 . . G5 . . Eb5 . G5 . Bb5 . C6 . Bb5 .",
                "ch2": "Eb4 G4 Bb4 Eb5 Eb4 G4 Bb4 Eb5 Eb4 G4 Bb4 Eb5 Eb4 G4 Bb4 Eb5",
                "ch3": "Eb2 . Eb3 Eb2 . Eb3 D3 . Eb2 . Eb3 Eb2 . Bb2 Eb3 .",
                "ch4": "K.H.S.H.K.K.S.HO",
            },
            # Bar 7: Fm
            {
                "ch1": "Ab5 . . C6 . . Bb5 . Ab5 . G5 . F5 . Eb5 .",
                "ch2": "F4 Ab4 C5 F5 F4 Ab4 C5 F5 F4 Ab4 C5 F5 F4 Ab4 C5 F5",
                "ch3": "F2 . F3 F2 . F3 Eb3 . F2 . F3 F2 . C3 F3 .",
                "ch4": "K.H.S.H.K.K.S.H.",
            },
            # Bar 8: G7 turnaround
            {
                "ch1": "D5 . F5 . G5 . B5 . G5 . F5 . D5 . B4 .",
                "ch2": "G4 B4 D5 F5 G4 B4 D5 F5 G5 F5 D5 B4 G4 B4 D5 F5",
                "ch3": "G2 . G3 . G2 . D3 . G2 . B2 . D3 . G3 .",
                "ch4": "K.S.K.S.K.S.S.SS",
            },
        ]
    ),

    # -------------------------------------------------------------------------
    # TRACK 2: SAKURA ZEN (104 BPM, D Major Pentatonic — Dreamy Kyoto Lo-Fi)
    # Progression: Dmaj9 | Bm7 | Gmaj7 | A6 | Dmaj9 | F#m7 | Gmaj7 | A7sus4
    # -------------------------------------------------------------------------
    build_song(
        bpm=104,
        ch1_duty=DUTY_50, ch1_env=0xA4,
        ch2_duty=DUTY_12, ch2_env=0x73,
        wave=WAVE_SUB_SINE,
        scale_notes=["D4","E4","F#4","A4","B4","D5","E5","F#5"],
        bars=[
            # Bar 1: Dmaj9
            {
                "ch1": "F#5 . . . E5 . D5 . A4 . . . . . B4 .",
                "ch2": "D4 A4 E5 F#5 D4 A4 E5 F#5 D4 A4 E5 F#5 A4 F#5 E5 A4",
                "ch3": "D2 . . . . . A2 . D2 . . . A2 . B2 .",
                "ch4": "K...C..HK.K.C.H.",
            },
            # Bar 2: Bm7
            {
                "ch1": "D5 . . . B4 . A4 . F#4 . . . . . A4 .",
                "ch2": "B3 F#4 A4 D5 B3 F#4 A4 D5 B3 F#4 A4 D5 F#4 D5 A4 F#4",
                "ch3": "B2 . . . . . F#2 . B2 . . . F#2 . A2 .",
                "ch4": "K...C..HK.K.C.HO",
            },
            # Bar 3: Gmaj7
            {
                "ch1": "B4 . . D5 . . E5 . F#5 . . . E5 . D5 .",
                "ch2": "G3 D4 F#4 B4 G3 D4 F#4 B4 G3 D4 F#4 B4 D4 B4 F#4 D4",
                "ch3": "G2 . . . . . D3 . G2 . . . D3 . B2 .",
                "ch4": "K...C..HK.K.C.H.",
            },
            # Bar 4: A6
            {
                "ch1": "E5 . . . F#5 . E5 . C#5 . . . A4 . . .",
                "ch2": "A3 E4 F#4 C#5 A3 E4 F#4 C#5 A3 E4 F#4 C#5 E4 C#5 A4 E4",
                "ch3": "A2 . . . . . E3 . A2 . . . E2 . G#2 .",
                "ch4": "K...C..HK.H.C.H.",
            },
            # Bar 5: Dmaj9 (lyrical bloom)
            {
                "ch1": "A5 . . . F#5 . E5 . D5 . . E5 F#5 . A5 .",
                "ch2": "D4 F#4 A4 E5 D4 F#4 A4 E5 D4 F#4 A4 E5 D4 F#4 A4 E5",
                "ch3": "D2 . . . A2 . . . D2 . . . A2 . C#3 .",
                "ch4": "X...C..HK.K.C.H.",
            },
            # Bar 6: F#m7
            {
                "ch1": "F#5 . . . E5 . C#5 . A4 . . . B4 . C#5 .",
                "ch2": "F#3 C#4 E4 A4 F#3 C#4 E4 A4 F#3 C#4 E4 A4 C#4 A4 E4 C#4",
                "ch3": "F#2 . . . C#3 . . . F#2 . . . E2 . F#2 .",
                "ch4": "K...C..HK.K.C.HO",
            },
            # Bar 7: Gmaj7
            {
                "ch1": "D5 . . E5 . . F#5 . A5 . . . F#5 . D5 .",
                "ch2": "G3 B3 D4 F#4 G3 B3 D4 F#4 G3 B3 D4 F#4 B4 F#4 D4 B3",
                "ch3": "G2 . . . D3 . . . G2 . . . B2 . D3 .",
                "ch4": "K...C..HK.K.C.H.",
            },
            # Bar 8: A7sus4 -> A7
            {
                "ch1": "E5 . . . D5 . B4 . A4 . . . E4 . . .",
                "ch2": "A3 D4 E4 A4 A3 D4 E4 A4 A3 C#4 E4 G4 E4 C#4 A3 E4",
                "ch3": "A2 . . . E3 . . . A2 . . . G2 . E2 .",
                "ch4": "K...C..HK.H.C.CC",
            },
        ]
    ),

    # -------------------------------------------------------------------------
    # TRACK 3: ACID RAVE (144 BPM, E Minor — 90s TB-303 Acid Techno)
    # Progression: Em | Em | C | D | Em | Em | C | B7
    # -------------------------------------------------------------------------
    build_song(
        bpm=144,
        ch1_duty=DUTY_25, ch1_env=0xD2,
        ch2_duty=DUTY_12, ch2_env=0x91,
        wave=WAVE_ACID_303,
        scale_notes=["E4","G4","A4","B4","D5","E5","G5","B5"],
        bars=[
            # Bar 1: Em acid riff
            {
                "ch1": "E5 . _ E5 G5 . B5 . E5 . _ D5 B4 . G4 .",
                "ch2": "E4 . B4 . E4 . B4 . G4 . B4 . D5 . B4 .",
                "ch3": "E2 E2 E3 E2 G2 E2 D3 E2 E2 E3 E2 B2 D3 E3 B2 G2",
                "ch4": "K.H.K.O.K.H.K.H.",
            },
            # Bar 2: Em variation
            {
                "ch1": "E5 . G5 . A5 . B5 . A5 . G5 . E5 . D5 .",
                "ch2": "E4 . B4 . G4 . B4 . A4 . B4 . G4 . E4 .",
                "ch3": "E2 E2 E3 E2 G2 A2 B2 E2 E2 E3 G2 A2 B2 D3 E3 B2",
                "ch4": "K.H.S.O.K.H.S.HH",
            },
            # Bar 3: C major rave stab
            {
                "ch1": "C5 . _ C5 E5 . G5 . C6 . . B5 G5 . E5 .",
                "ch2": "C4 . G4 . C5 . G4 . C4 . G4 . C5 . G4 .",
                "ch3": "C2 C2 C3 C2 E2 G2 C3 C2 C2 C3 C2 G2 B2 C3 G2 E2",
                "ch4": "K.H.S.O.K.H.S.H.",
            },
            # Bar 4: D major climb
            {
                "ch1": "D5 . _ D5 F#5 . A5 . D6 . . C6 A5 . F#5 .",
                "ch2": "D4 . A4 . D5 . A4 . D4 . A4 . D5 . A4 .",
                "ch3": "D2 D2 D3 D2 F#2 A2 D3 D2 D2 D3 D2 A2 C3 D3 A2 F#2",
                "ch4": "K.H.S.O.K.S.S.SS",
            },
            # Bar 5: Em overdrive
            {
                "ch1": "B5 . . G5 . . E5 . G5 . B5 . E6 . B5 .",
                "ch2": "E4 G4 B4 E5 E4 G4 B4 E5 E4 G4 B4 E5 E4 G4 B4 E5",
                "ch3": "E2 E3 E2 E3 G2 E2 B2 E3 E2 E3 E2 D3 B2 G2 E2 G2",
                "ch4": "X.H.S.O.K.H.S.HH",
            },
            # Bar 6: Em syncopated
            {
                "ch1": "A5 . G5 . E5 . G5 . B5 . A5 . G5 . E5 .",
                "ch2": "E4 G4 B4 D5 E4 G4 B4 D5 E4 G4 B4 D5 E4 G4 B4 D5",
                "ch3": "E2 E3 G2 E3 A2 E2 B2 E3 D3 B2 A2 G2 E2 G2 A2 B2",
                "ch4": "K.H.S.O.K.K.S.HO",
            },
            # Bar 7: C major
            {
                "ch1": "G5 . . E5 . . C5 . E5 . G5 . C6 . G5 .",
                "ch2": "C4 E4 G4 C5 C4 E4 G4 C5 C4 E4 G4 C5 C4 E4 G4 C5",
                "ch3": "C2 C3 C2 G2 C3 E2 G2 C3 C2 C3 G2 E2 C2 E2 G2 C3",
                "ch4": "K.H.S.O.K.H.S.H.",
            },
            # Bar 8: B7 rave build
            {
                "ch1": "F#5 . A5 . B5 . D#6 . B5 . A5 . F#5 . D#5 .",
                "ch2": "B3 D#4 F#4 A4 B3 D#4 F#4 A4 B4 A4 F#4 D#4 B4 A4 F#4 D#4",
                "ch3": "B2 B2 B3 B2 A2 F#2 D#2 B2 B2 B3 B2 A2 B2 C3 D#3 F#3",
                "ch4": "K.S.K.S.S.S.S.SX",
            },
        ]
    ),

    # -------------------------------------------------------------------------
    # TRACK 4: SOLAR FLARE (132 BPM, G Minor — Funky Nu-Disco / Breakbeat)
    # Progression: Gm7 | Cm7 | F7 | Bbmaj7 | Eb | Cm7 | D7 | D7
    # -------------------------------------------------------------------------
    build_song(
        bpm=132,
        ch1_duty=DUTY_50, ch1_env=0xC3,
        ch2_duty=DUTY_25, ch2_env=0x82,
        wave=WAVE_FUNK_TRI,
        scale_notes=["G4","Bb4","C5","D5","F5","G5","Bb5","D6"],
        bars=[
            # Bar 1: Gm7
            {
                "ch1": "G5 . . F5 D5 . Bb4 . C5 . D5 . G5 . . .",
                "ch2": ". G4 . _ . Bb4 . _ . D5 . _ . F5 . _",
                "ch3": "G2 . G3 . F2 . G2 . Bb2 . D3 . F3 . D3 .",
                "ch4": "K.H.S.H.K.K.S.HO",
            },
            # Bar 2: Cm7
            {
                "ch1": "C6 . . Bb5 G5 . Eb5 . F5 . G5 . Bb5 . G5 .",
                "ch2": ". C4 . _ . Eb4 . _ . G4 . _ . Bb4 . _",
                "ch3": "C3 . C2 . Bb2 . C3 . Eb3 . G3 . Bb2 . C3 .",
                "ch4": "K.H.S.H.K.K.S.H.",
            },
            # Bar 3: F7
            {
                "ch1": "A5 . . G5 F5 . C5 . D5 . F5 . A5 . G5 .",
                "ch2": ". F4 . _ . A4 . _ . C5 . _ . Eb5 . _",
                "ch3": "F2 . F3 . Eb2 . F2 . A2 . C3 . Eb3 . C3 .",
                "ch4": "K.H.S.H.K.K.S.HO",
            },
            # Bar 4: Bbmaj7
            {
                "ch1": "F5 . . D5 Bb4 . D5 . F5 . G5 . F5 . D5 .",
                "ch2": ". Bb3 . _ . D4 . _ . F4 . _ . A4 . _",
                "ch3": "Bb2 . Bb3 . A2 . Bb2 . D3 . F3 . A2 . Bb2 .",
                "ch4": "K.H.S.H.K.S.C.SS",
            },
            # Bar 5: Eb maj7 (disco lift!)
            {
                "ch1": "G5 . Bb5 . D6 . Bb5 . G5 . . F5 Eb5 . G5 .",
                "ch2": "Eb4 G4 Bb4 D5 Eb4 G4 Bb4 D5 Eb4 G4 Bb4 D5 Eb4 G4 Bb4 D5",
                "ch3": "Eb2 . Eb3 . D3 . Eb3 . G2 . Bb2 . D3 . Eb3 .",
                "ch4": "X.H.S.H.K.K.S.H.",
            },
            # Bar 6: Cm7
            {
                "ch1": "C6 . . Bb5 . . G5 . Eb5 . G5 . Bb5 . C6 .",
                "ch2": "C4 Eb4 G4 Bb4 C4 Eb4 G4 Bb4 C4 Eb4 G4 Bb4 C4 Eb4 G4 Bb4",
                "ch3": "C2 . C3 . Bb2 . C3 . Eb2 . G2 . Bb2 . C3 .",
                "ch4": "K.H.S.H.K.K.S.HO",
            },
            # Bar 7: D7 funk breakdown
            {
                "ch1": "A5 . . F#5 . . D5 . F#5 . A5 . C6 . A5 .",
                "ch2": "D4 F#4 A4 C5 D4 F#4 A4 C5 D4 F#4 A4 C5 D4 F#4 A4 C5",
                "ch3": "D2 . D3 . C3 . D3 . F#2 . A2 . C3 . A2 .",
                "ch4": "K.H.S.H.K.K.S.H.",
            },
            # Bar 8: D7 turnaround
            {
                "ch1": "D6 . C6 . A5 . F#5 . D5 . F#5 . A5 . C6 .",
                "ch2": "D5 C5 A4 F#4 D5 C5 A4 F#4 D4 F#4 A4 C5 D5 C5 A4 F#4",
                "ch3": "D2 . D3 . D2 . F#2 . A2 . C3 . D3 . F#3 .",
                "ch4": "K.H.S.H.K.S.S.CC",
            },
        ]
    ),

    # -------------------------------------------------------------------------
    # TRACK 5: HYPERNOVA (152 BPM, A Minor — Cosmic Chiptune Trance Climax)
    # Progression: Am | F | C | G | Am | F | Dm | E7
    # -------------------------------------------------------------------------
    build_song(
        bpm=152,
        ch1_duty=DUTY_50, ch1_env=0xD3,
        ch2_duty=DUTY_25, ch2_env=0x82,
        wave=WAVE_SUPERSAW,
        scale_notes=["A4","C5","D5","E5","G5","A5","C6","E6"],
        bars=[
            # Bar 1: Am
            {
                "ch1": "A5 . . E5 . . C5 . E5 . A5 . B5 . C6 .",
                "ch2": "A4 C5 E5 A5 A4 C5 E5 A5 A4 C5 E5 A5 E5 C5 A4 E5",
                "ch3": "A2 A2 A3 A2 A2 A3 A2 G2 A2 A2 A3 A2 E3 A2 G2 E2",
                "ch4": "X.H.C.O.K.H.C.H.",
            },
            # Bar 2: F
            {
                "ch1": "C6 . . A5 . . F5 . A5 . C6 . D6 . C6 .",
                "ch2": "F4 A4 C5 F5 F4 A4 C5 F5 F4 A4 C5 F5 C5 A4 F4 C5",
                "ch3": "F2 F2 F3 F2 F2 F3 F2 E2 F2 F2 F3 F2 C3 F2 E2 C2",
                "ch4": "K.H.C.O.K.H.C.HO",
            },
            # Bar 3: C
            {
                "ch1": "E6 . . C6 . . G5 . C6 . D6 . E6 . C6 .",
                "ch2": "C4 E4 G4 C5 C4 E4 G4 C5 C4 E4 G4 C5 G4 E4 C4 G4",
                "ch3": "C2 C2 C3 C2 C2 C3 C2 B2 C2 C2 C3 C2 G2 C3 B2 G2",
                "ch4": "K.H.C.O.K.H.C.H.",
            },
            # Bar 4: G
            {
                "ch1": "D6 . . B5 . . G5 . B5 . C6 . D6 . B5 .",
                "ch2": "G4 B4 D5 G5 G4 B4 D5 G5 G4 B4 D5 G5 D5 B4 G4 D5",
                "ch3": "G2 G2 G3 G2 G2 G3 G2 F#2 G2 G2 G3 G2 D3 G2 F#2 D2",
                "ch4": "K.H.C.O.K.S.S.SS",
            },
            # Bar 5: Am (anthem peak!)
            {
                "ch1": "E6 . . C6 . . A5 . E5 . A5 . C6 . E6 .",
                "ch2": "A4 E5 A5 C6 A4 E5 A5 C6 A4 E5 A5 C6 A5 E5 C5 A4",
                "ch3": "A2 A3 A2 A3 A2 E3 G2 A2 A2 A3 A2 A3 E3 C3 B2 G2",
                "ch4": "X.H.S.O.K.H.S.HH",
            },
            # Bar 6: F
            {
                "ch1": "F6 . . E6 . . C6 . A5 . C6 . F6 . E6 .",
                "ch2": "F4 C5 F5 A5 F4 C5 F5 A5 F4 C5 F5 A5 F5 C5 A4 F4",
                "ch3": "F2 F3 F2 F3 F2 C3 E2 F2 F2 F3 F2 F3 C3 A2 G2 E2",
                "ch4": "K.H.S.O.K.H.S.HO",
            },
            # Bar 7: Dm
            {
                "ch1": "D6 . . A5 . . F5 . A5 . D6 . F6 . D6 .",
                "ch2": "D4 F4 A4 D5 D4 F4 A4 D5 D4 F4 A4 D5 A4 F4 D4 A4",
                "ch3": "D2 D3 D2 D3 D2 A2 C3 D2 D2 D3 D2 D3 A2 F2 E2 D2",
                "ch4": "K.H.S.O.K.H.S.HH",
            },
            # Bar 8: E7 grand finale rush
            {
                "ch1": "E6 . D6 . B5 . G#5 . E5 . G#5 . B5 . E6 .",
                "ch2": "E4 G#4 B4 E5 E4 G#4 B4 E5 E5 D5 B4 G#4 E5 D5 B4 G#4",
                "ch3": "E2 E3 E2 E3 E2 B2 D3 E3 E2 G#2 B2 D3 E3 D3 B2 G#2",
                "ch4": "K.S.K.S.S.S.S.SX",
            },
        ]
    ),
]

# Exact Game Boy frequency table for MIDI 36 (C2) .. MIDI 95 (B6)
# index 0 is unused (0), index 1 = MIDI 36 (C2 = 65.41 Hz) .. index 60 = MIDI 95 (B6 = 1975.53 Hz)
FREQ_TABLE = [0]
for midi in range(36, 96):
    hz = 440.0 * (2.0 ** ((midi - 69) / 12.0))
    # GB formula: f_reg = 2048 - 131072 / hz
    reg = int(round(2048.0 - (131072.0 / hz)))
    reg = max(0, min(2047, reg))
    FREQ_TABLE.append(reg)

def fmt_u8(arr, indent="    "):
    lines = []
    for i in range(0, len(arr), 16):
        lines.append(indent + ", ".join(f"{v:3d}" for v in arr[i:i+16]) + ",")
    return "\n".join(lines)

def fmt_u16(arr, indent="    "):
    lines = []
    for i in range(0, len(arr), 8):
        lines.append(indent + ", ".join(f"0x{v:04X}" for v in arr[i:i+8]) + ",")
    return "\n".join(lines)

def main():
    SRC_DIR.mkdir(parents=True, exist_ok=True)

    h_text = f"""#ifndef SONGS_H
#define SONGS_H

#include <stdint.h>

#define SONGS_BANK 3
#define NUM_SONGS  {len(SONGS)}
#define SONG_STEPS 128

#define NOTE_HOLD  0
#define NOTE_OFF   255

#define DRUM_NONE  0
#define DRUM_KICK  1
#define DRUM_SNARE 2
#define DRUM_HAT   3
#define DRUM_OHAT  4
#define DRUM_CLAP  5
#define DRUM_CRASH 6

typedef struct {{
    uint8_t  bpm;
    uint16_t step_inc;      /* 16-bit fractional 16th-note step per frame */
    uint8_t  ch1_duty;
    uint8_t  ch1_env;
    uint8_t  ch2_duty;
    uint8_t  ch2_env;
    uint8_t  wave[16];      /* Custom 32-sample 4-bit CH3 wavetable */
    uint8_t  scale[8];      /* 8 in-key scale notes for synesthetic SFX */
    uint8_t  ch1[SONG_STEPS];
    uint8_t  ch2[SONG_STEPS];
    uint8_t  ch3[SONG_STEPS];
    uint8_t  ch4[SONG_STEPS];
}} SongData;

extern const uint16_t gb_note_freq[61];
extern const SongData songs[NUM_SONGS];

#endif /* SONGS_H */
"""
    (SRC_DIR / "songs.h").write_text(h_text)

    c_lines = [
        "#pragma bank 3",
        '#include "songs.h"',
        "",
        "const uint16_t gb_note_freq[61] = {",
        fmt_u16(FREQ_TABLE),
        "};",
        "",
        f"const SongData songs[{len(SONGS)}] = {{",
    ]
    for idx, s in enumerate(SONGS):
        c_lines.append(f"  /* Song {idx}: {s['bpm']} BPM */")
        c_lines.append("  {")
        c_lines.append(f"    {s['bpm']}, {s['step_inc']}u, 0x{s['ch1_duty']:02X}, 0x{s['ch1_env']:02X}, 0x{s['ch2_duty']:02X}, 0x{s['ch2_env']:02X},")
        c_lines.append("    { " + ", ".join(f"0x{b:02X}" for b in s["wave"]) + " },")
        c_lines.append("    { " + ", ".join(str(n) for n in s["scale"]) + " },")
        c_lines.append("    {")
        c_lines.append(fmt_u8(s["ch1"], "      "))
        c_lines.append("    },")
        c_lines.append("    {")
        c_lines.append(fmt_u8(s["ch2"], "      "))
        c_lines.append("    },")
        c_lines.append("    {")
        c_lines.append(fmt_u8(s["ch3"], "      "))
        c_lines.append("    },")
        c_lines.append("    {")
        c_lines.append(fmt_u8(s["ch4"], "      "))
        c_lines.append("    },")
        c_lines.append("  },")
    c_lines.append("};")
    c_lines.append("")

    (SRC_DIR / "songs_data.c").write_text("\n".join(c_lines))
    print(f"Generated src/songs.h and src/songs_data.c ({len(SONGS)} tracks x 128 steps)")

if __name__ == "__main__":
    main()
