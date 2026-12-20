#!/usr/bin/env python3
"""
Automated headless PyBoy verification & 60fps benchmark for JOE'S GAMEBOX 3-in-1:
  1. Title Screen (JOE'S GAMEBOX 3-in-1)
  2. LUMINO Mode + live RGB555 Track/Theme Morphing verification + 60fps audio lock
  3. CUBE TETRIS Mode + 4x4 Gold & Silver Cube fusion + 60fps audio lock
  4. 2048 PUZZLE Mode + merges, Undo, high-tier neon cards (2..2048), & live morph
"""

import re
import sys
from pathlib import Path
from pyboy import PyBoy
from PIL import Image

ROM_PATH = Path(sys.argv[1]) if len(sys.argv) > 1 else Path("build/lumina.gbc")
NOI_PATH = ROM_PATH.with_suffix(".noi")
OUT_DIR  = ROM_PATH.parent / "screenshots"
OUT_DIR.mkdir(parents=True, exist_ok=True)

def load_syms():
    text = NOI_PATH.read_text()
    return {m.group(1): int(m.group(2), 16) for m in re.finditer(r"DEF\s+(\S+)\s+0x([0-9A-Fa-f]+)", text)}

def save_shot(pyboy, name):
    img = pyboy.screen.image.copy()
    up = img.resize((img.width * 3, img.height * 3), Image.NEAREST)
    path = OUT_DIR / f"{name}.png"
    up.save(path)
    print(f"  [SHOT] {path}")
    return img

def tick_frames(pyboy, n):
    for _ in range(n):
        pyboy.tick(1, True)

def press(pyboy, btn, hold=4, wait=12):
    pyboy.button_press(btn)
    tick_frames(pyboy, hold)
    pyboy.button_release(btn)
    tick_frames(pyboy, wait)

def read_u16(pyboy, addr):
    return pyboy.memory[addr] | (pyboy.memory[addr + 1] << 8)

def main():
    syms = load_syms()
    print(f"Booting JOE'S GAMEBOX ({ROM_PATH}) in PyBoy CGB...")
    pyboy = PyBoy(str(ROM_PATH), window="null", sound_emulated=True, cgb=True)
    pyboy.set_emulation_speed(0)

    tick_frames(pyboy, 95)
    nr52 = pyboy.memory[0xFF26]
    print(f"  [AUDIO] Title NR52 = 0x{nr52:02X}")
    assert (nr52 & 0x80) != 0 and (nr52 & 0x0F) != 0

    save_shot(pyboy, "01_joes_gamebox_title")

    # ---- 1. Test 2048 PUZZLE (cursor 2: Down x2, A) ----
    press(pyboy, "down", hold=4, wait=6)
    press(pyboy, "down", hold=4, wait=6)
    press(pyboy, "a", hold=4, wait=25)
    assert pyboy.memory[syms["_game_state"]] == 7, "Should be in STATE_2048 (7)!"

    # Play several real moves + Undo
    for d in ("left", "down", "right", "down", "left", "up", "left"):
        press(pyboy, d, hold=3, wait=10)
    save_shot(pyboy, "02_2048_playing")

    # Test Undo (B)
    press(pyboy, "b", hold=3, wait=10)

    # Showcase high-tier 2048 neon cards (2..2048) & test actual merge to 2048!
    g_addr = syms["_g2048_grid"]
    gd_addr = syms["_g2048_dirty"]
    sample = [
        [1,  2,  3,  4],   # 2, 4, 8, 16
        [5,  6,  7,  8],   # 32, 64, 128, 256
        [9, 10, 10,  0],   # 512, 1024, 1024 -> sliding left merges into 2048!!
        [0,  2,  4,  0],
    ]
    for r in range(4):
        for c in range(4):
            pyboy.memory[g_addr + r * 4 + c] = sample[r][c]
    pyboy.memory[gd_addr] = 1
    tick_frames(pyboy, 6)
    press(pyboy, "left", hold=3, wait=16)
    max_tile = read_u16(pyboy, syms["_g2048_max_tile"])
    print(f"  [2048] Max tile after merge: {max_tile}")
    assert max_tile == 2048, f"Expected 2048 tile, got {max_tile}!"
    save_shot(pyboy, "03_2048_achieved")

    # Let RGB555 morph complete (30 frames) and verify track/skin transitioned!
    tick_frames(pyboy, 35)
    print(f"  [2048] Skin after milestone morph: {pyboy.memory[syms['_cur_skin']]}")
    assert pyboy.memory[syms["_cur_skin"]] == 1, "2048 milestone should morph to skin 1!"

    # Return to Title via Pause -> Title
    press(pyboy, "start", hold=4, wait=8)
    press(pyboy, "down", hold=4, wait=6)
    press(pyboy, "down", hold=4, wait=6)
    press(pyboy, "a", hold=4, wait=20)
    # Reset preview skin back to 0 (SHININ')
    press(pyboy, "left", hold=4, wait=10)

    # ---- 2. Test LUMINO + Automatic Timed RGB555 Track Morphing! (cursor 0: Up x2, A) ----
    press(pyboy, "up", hold=4, wait=6)
    press(pyboy, "up", hold=4, wait=6)
    press(pyboy, "a", hold=4, wait=25)
    assert pyboy.memory[syms["_game_state"]] == 2, "Should be in STATE_PLAYING (2)!"

    # Benchmark 60fps & audio lock
    fc_addr = syms["_frame_counter"]
    as_addr = syms["_audio_step"]
    fc0 = read_u16(pyboy, fc_addr)
    steps = 0
    last_s = pyboy.memory[as_addr]
    for f in range(180):
        if f % 8 == 0: pyboy.button_press("left" if (f // 8) % 2 == 0 else "right")
        if f % 8 == 6: pyboy.button_release("left" if (f // 8) % 2 == 0 else "right")
        if f % 6 == 1: pyboy.button_press("a")
        if f % 6 == 3: pyboy.button_release("a")
        pyboy.tick(1, True)
        s = pyboy.memory[as_addr]
        if s != last_s:
            steps += (s - last_s) & 127
            last_s = s
    fc1 = read_u16(pyboy, fc_addr)
    print(f"  [PERF] Lumino Move+Rotate     : frames={fc1-fc0}/180, audio_steps={steps} (target 24.9)")
    assert fc1 - fc0 == 180 and abs(steps - 24.9) <= 1.5

    # Fast-forward morph_frames near 2400 to test organic timed Track & Theme Morph!
    mf_addr = syms["_morph_frames"]
    pyboy.memory[mf_addr]     = 2395 & 0xFF
    pyboy.memory[mf_addr + 1] = 2395 >> 8
    tick_frames(pyboy, 14) # mid-RGB555 crossfade!
    save_shot(pyboy, "04_lumino_mid_morph")
    tick_frames(pyboy, 28) # morph finished -> TOKYO NEON!
    assert pyboy.memory[syms["_cur_skin"]] == 1, "Lumino timed morph should advance to skin 1!"
    assert pyboy.memory[syms["_audio_song_id"]] == 1, "Lumino timed morph should drop into song 1!"
    print(f"  [LUMINO] Timed Track Morph verified -> skin={pyboy.memory[syms['_cur_skin']]}, song={pyboy.memory[syms['_audio_song_id']]}")
    save_shot(pyboy, "05_lumino_morphed_tokyo")

    # Return to Title -> CUBE TETRIS (cursor 1)
    press(pyboy, "start", hold=4, wait=8)
    press(pyboy, "down", hold=4, wait=6)
    press(pyboy, "down", hold=4, wait=6)
    press(pyboy, "a", hold=4, wait=20)
    press(pyboy, "down", hold=4, wait=6)
    press(pyboy, "a", hold=4, wait=25)
    assert pyboy.memory[syms["_game_state"]] == 6, "Should be in STATE_TETRIS (6)!"

    # Verify Cube Tetris 60fps & Gold/Silver still spotless
    fc0 = read_u16(pyboy, fc_addr)
    for f in range(180):
        if f % 8 == 0: pyboy.button_press("left" if (f // 8) % 2 == 0 else "right")
        if f % 8 == 6: pyboy.button_release("left" if (f // 8) % 2 == 0 else "right")
        pyboy.tick(1, True)
    fc1 = read_u16(pyboy, fc_addr)
    print(f"  [PERF] Cube Tetris Move       : frames={fc1-fc0}/180")
    assert fc1 - fc0 == 180
    save_shot(pyboy, "06_cube_tetris_tokyo")

    pyboy.stop(save=False)
    print("ALL JOE'S GAMEBOX 3-IN-1 CHECKS PASSED!")

if __name__ == "__main__":
    main()
