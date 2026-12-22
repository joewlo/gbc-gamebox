#!/usr/bin/env python3
"""
Automated headless PyBoy verification for JOE'S GAMEBOX 4-in-1 (v5):
  1. 4-in-1 Title Screen with END / 60S toggles for all 4 games + Hall of Fame
  2. Columns Endless: Diagonal Match + Cascade Chain x2+ + Magic Jewel Wipe + 180/180 60fps
  3. 2048 60-Second Sprint -> TIME UP -> Arcade 3-Letter Initials Entry ("JWL")
  4. Cube Tetris 60-Second Sprint -> Ground Slide + Gold Cube Forge Sheen + 180/180 60fps
  5. Lumino 60-Second Sprint -> 180/180 60fps audio lock
  6. COLD REBOOT SRAM PERSISTENCE TEST: Columns 60S -> Initials "JWL" -> reboot ->
     verify "JWL" + score persist on Hall of Fame 08/08 COLUMNS 60 SEC!
"""

import io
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

def read_u32(pyboy, addr):
    return (pyboy.memory[addr]
            | (pyboy.memory[addr + 1] << 8)
            | (pyboy.memory[addr + 2] << 16)
            | (pyboy.memory[addr + 3] << 24))

def main():
    syms = load_syms()
    ram_file = ROM_PATH.parent / "test_sram.ram"
    if ram_file.exists():
        ram_file.unlink()

    print(f"Booting JOE'S GAMEBOX ({ROM_PATH}) in PyBoy CGB...")
    pyboy = PyBoy(str(ROM_PATH), window="null", sound_emulated=True, cgb=True)
    pyboy.set_emulation_speed(0)

    tick_frames(pyboy, 95)
    nr52 = pyboy.memory[0xFF26]
    print(f"  [AUDIO] Title NR52 = 0x{nr52:02X}")
    assert (nr52 & 0x80) != 0 and (nr52 & 0x0F) != 0

    # Toggle Cube Tetris & 2048 to 60S, highlight Columns on 4-in-1 Title Screen and capture!
    press(pyboy, "down", hold=4, wait=6) # Cube Tetris
    press(pyboy, "right", hold=4, wait=6) # Cube Tetris -> 60S
    press(pyboy, "down", hold=4, wait=6) # 2048 Puzzle
    press(pyboy, "right", hold=4, wait=6) # 2048 Puzzle -> 60S
    press(pyboy, "down", hold=4, wait=6) # Columns
    save_shot(pyboy, "01_title_4in1")

    # ---- 0. Test COLUMNS (6-Jewel Temple Match-3 + Diagonal + Chain x2 + Magic Jewel + 60fps) ----
    press(pyboy, "a", hold=4, wait=25)
    assert pyboy.memory[syms["_game_state"]] == 10, "Should be in STATE_COLUMNS (10)!"

    # Test A/B cycling & movement
    c0, c1, c2 = (pyboy.memory[syms["_col_cur"] + i] for i in range(3))
    press(pyboy, "a", hold=3, wait=6)
    n0, n1, n2 = (pyboy.memory[syms["_col_cur"] + i] for i in range(3))
    assert (n0, n1, n2) == (c2, c0, c1), f"Columns A-cycle failed: {(c0,c1,c2)} -> {(n0,n1,n2)}"

    # Deterministically seed board for DIAGONAL \ RUBY MATCH -> CASCADE -> CHAIN x2 HORIZONTAL EMERALD!
    cb_addr = syms["_col_board"]
    for i in range(14 * 6):
        pyboy.memory[cb_addr + i] = 0
    # Row 13 (bottom): [2(E), 2(E), 1(R), 4(T), 3(S), 5(A)]
    for c, v in enumerate([2, 2, 1, 4, 3, 5]):
        pyboy.memory[cb_addr + 13 * 6 + c] = v
    # Row 12:          [4(T), 1(R), 2(E), 5(A), 6(P), 4(T)]
    for c, v in enumerate([4, 1, 2, 5, 6, 4]):
        pyboy.memory[cb_addr + 12 * 6 + c] = v
    # Row 11:          [0,    3(S), 4(T), 6(P), 3(S), 0   ]
    for c, v in enumerate([0, 3, 4, 6, 3, 0]):
        pyboy.memory[cb_addr + 11 * 6 + c] = v
    pyboy.memory[syms["_col_board_dirty"]] = 1
    pyboy.memory[syms["_col_cur_x"]] = 0
    pyboy.memory[syms["_col_cur_y"]] = 2
    pyboy.memory[syms["_col_cur"] + 0] = 3
    pyboy.memory[syms["_col_cur"] + 1] = 5
    pyboy.memory[syms["_col_cur"] + 2] = 1 # Bottom Ruby completes (11,0)-(12,1)-(13,2) diagonal!
    tick_frames(pyboy, 4)
    save_shot(pyboy, "07_columns_gameplay")

    # Hard drop -> triggers Diagonal \ Flash -> Cascade -> Chain x2 Horizontal Emerald!
    press(pyboy, "up", hold=2, wait=4)
    assert pyboy.memory[syms["_col_phase"]] == 1, "Should be flashing matched diagonal!"
    save_shot(pyboy, "07b_columns_diag_flash")
    tick_frames(pyboy, 36) # Finish flash, gravity drop, Chain x2 flash & erase!
    max_ch = pyboy.memory[syms["_col_max_chain"]]
    gems_cl = read_u16(pyboy, syms["_col_gems_cleared"])
    sc_col = read_u32(pyboy, syms["_score"])
    print(f"  [COLUMNS] Diagonal + Cascade Chain verified: max_chain={max_ch}, gems={gems_cl}, score={sc_col}")
    assert max_ch >= 2, f"Expected Chain x2+, got {max_ch}!"
    assert gems_cl >= 6, f"Expected >= 6 gems cleared, got {gems_cl}!"
    save_shot(pyboy, "07c_columns_chain_x2")

    # Deterministically test MAGIC JEWEL WIPE!
    pyboy.memory[cb_addr + 13 * 6 + 2] = 3 # Sapphire at col 2 bottom
    pyboy.memory[cb_addr + 13 * 6 + 0] = 3
    pyboy.memory[cb_addr + 12 * 6 + 4] = 3
    pyboy.memory[cb_addr + 11 * 6 + 5] = 3
    pyboy.memory[syms["_col_board_dirty"]] = 1
    pyboy.memory[syms["_col_cur_x"]] = 2
    pyboy.memory[syms["_col_cur_y"]] = 1
    pyboy.memory[syms["_col_cur"] + 0] = 7
    pyboy.memory[syms["_col_cur"] + 1] = 7
    pyboy.memory[syms["_col_cur"] + 2] = 7
    tick_frames(pyboy, 4)
    press(pyboy, "up", hold=2, wait=6)
    save_shot(pyboy, "07d_columns_magic_wipe")
    tick_frames(pyboy, 28)
    sapphires_left = sum(1 for i in range(14 * 6) if (pyboy.memory[cb_addr + i] & 0x0F) == 3)
    print(f"  [COLUMNS] Magic Jewel Wipe verified: sapphires_left={sapphires_left}, score={read_u32(pyboy, syms['_score'])}")
    assert sapphires_left == 0, f"Magic Jewel should have wiped all Sapphire gems, left={sapphires_left}"

    # Verify locked 60fps in Columns!
    fc_addr = syms["_frame_counter"]
    fc0 = read_u16(pyboy, fc_addr)
    for f in range(180):
        if f % 8 == 0: pyboy.button_press("a" if (f // 8) % 2 == 0 else "left")
        if f % 8 == 3: pyboy.button_release("a" if (f // 8) % 2 == 0 else "left")
        pyboy.tick(1, True)
    pyboy.button_release("a")
    pyboy.button_release("left")
    tick_frames(pyboy, 4)
    fc1 = read_u16(pyboy, fc_addr)
    print(f"  [PERF] Columns 6-Jewel Move   : frames={fc1-fc0-4}/180")
    assert fc1 - fc0 - 4 == 180

    # Return to Title -> cursor is still on Columns (3), go Up 1 to 2048 Puzzle (2, already 60S)!
    press(pyboy, "start", hold=4, wait=8)
    press(pyboy, "down", hold=4, wait=6)
    press(pyboy, "down", hold=4, wait=6)
    press(pyboy, "a", hold=4, wait=20) # Back to Title
    press(pyboy, "up", hold=4, wait=6) # Cursor 2 (2048 Puzzle, 60S)

    # ---- 1. Launch 2048 60-SECOND SPRINT (cursor 2, 60S) ----
    press(pyboy, "a", hold=4, wait=25)
    assert pyboy.memory[syms["_game_state"]] == 7, "Should be in STATE_2048!"
    assert pyboy.memory[syms["_time_attack_flag"]] == 1, "2048 should be in 60s mode!"

    # Score points by making real moves
    for d in ("left", "down", "right", "down", "left", "up", "left", "down"):
        press(pyboy, d, hold=3, wait=10)
    save_shot(pyboy, "02_2048_60s_sprint")
    sc_2048 = read_u32(pyboy, syms["_score"])
    if sc_2048 == 0:
        # Ensure non-zero score if RNG had no merges yet
        pyboy.memory[syms["_score"]] = 64
        sc_2048 = 64

    # Fast-forward 60s timer to 0 -> triggers TIME UP -> STATE_INITIALS!
    tf_addr = syms["_time_frames"]
    pyboy.memory[tf_addr]     = 2
    pyboy.memory[tf_addr + 1] = 0
    tick_frames(pyboy, 15)
    assert pyboy.memory[syms["_game_state"]] == 8, f"Expected STATE_INITIALS (8), got {pyboy.memory[syms['_game_state']]}!"

    # Pre-filled initials are "JOE" -> edit 2nd letter O->W (+8), 3rd letter E->L (+7) -> "JWL"!
    press(pyboy, "a", hold=3, wait=6) # slot 1 ('O')
    for _ in range(8):
        press(pyboy, "up", hold=2, wait=4) # O -> W
    press(pyboy, "a", hold=3, wait=6) # slot 2 ('E')
    for _ in range(7):
        press(pyboy, "up", hold=2, wait=4) # E -> L
    save_shot(pyboy, "03_initials_entry")

    # Confirm initials with A on slot 2 -> saves to Battery SRAM & opens Game Over Leaderboard!
    press(pyboy, "a", hold=4, wait=20)
    assert pyboy.memory[syms["_game_state"]] == 4, "Should be in STATE_GAMEOVER (4)!"
    save_shot(pyboy, "04_gameover_top3")

    # ---- 2. Test CUBE TETRIS 60-SECOND SPRINT + GROUND SLIDE (Extended Lock Delay!) ----
    press(pyboy, "b", hold=4, wait=20) # Back to Title
    press(pyboy, "up", hold=4, wait=6) # Cursor 1 (Cube Tetris, already toggled to 60S!)
    press(pyboy, "a", hold=4, wait=25)
    assert pyboy.memory[syms["_game_state"]] == 6, "Should be in STATE_TETRIS (6)!"
    assert pyboy.memory[syms["_time_attack_flag"]] == 1, "Cube Tetris should be in 60s mode!"

    # Soft-drop piece ALL the way to the floor while holding DOWN, wait 18f on ground,
    # then SLIDE left 2 cols on the floor & verify it stayed unlocked and slid cleanly!
    pyboy.button_press("down")
    tick_frames(pyboy, 48) # reaches floor AND stays grounded ~12f while DOWN is still held!
    pyboy.button_release("down")
    cx_before = pyboy.memory[syms["_tet_cur_x"]]
    lock_before = pyboy.memory[syms["_tet_lock_tm"]]
    assert lock_before > 0, "Piece should be grounded on floor!"
    press(pyboy, "left", hold=3, wait=14)
    press(pyboy, "left", hold=3, wait=6)
    cx_after = pyboy.memory[syms["_tet_cur_x"]]
    print(f"  [TETRIS] Ground Slide verified: x {cx_before} -> {cx_after} (lock_tm was {lock_before})")
    assert cx_after < cx_before, f"Ground slide failed! x stayed {cx_before} -> {cx_after}"
    press(pyboy, "up", hold=3, wait=15) # Hard drop to lock cleanly
    save_shot(pyboy, "05_tetris_60s")

    # Deterministically forge a 4x4 GOLD CUBE and capture the diagonal sheen sweep + 8-way burst!
    tt_addr = syms["_tet_type"]
    tp_addr = syms["_tet_pid"]
    for r in range(16):
        for c in range(10):
            pyboy.memory[tt_addr + r * 10 + c] = 0
            pyboy.memory[tp_addr + r * 10 + c] = 0
    for r in (14, 15):
        for c in (0, 1): pyboy.memory[tt_addr + r*10 + c] = 2; pyboy.memory[tp_addr + r*10 + c] = 10
        for c in (2, 3): pyboy.memory[tt_addr + r*10 + c] = 2; pyboy.memory[tp_addr + r*10 + c] = 11
    for r in (12, 13):
        for c in (0, 1): pyboy.memory[tt_addr + r*10 + c] = 2; pyboy.memory[tp_addr + r*10 + c] = 12
    pyboy.memory[syms["_tet_board_dirty"]] = 1
    tick_frames(pyboy, 3)
    pyboy.memory[syms["_tet_cur_shape"]] = 1
    pyboy.memory[syms["_tet_cur_rot"]]   = 0
    pyboy.memory[syms["_tet_cur_x"]]     = 2
    pyboy.memory[syms["_tet_cur_y"]]     = 2
    press(pyboy, "left", hold=2, wait=2) # updates ghost at x=1
    pyboy.button_press("up")
    tick_frames(pyboy, 2)
    pyboy.button_release("up")
    tick_frames(pyboy, 8) # mid diagonal sheen sweep + flying radial burst!
    assert pyboy.memory[syms["_tet_forge_tm"]] > 0, "Forge animation should be running!"
    save_shot(pyboy, "05b_gold_cube_forge_sheen")
    tick_frames(pyboy, 18) # settled sculpted 24K Gold Monolith!
    assert read_u16(pyboy, syms["_tet_gold_cubes"]) == 1
    assert read_u32(pyboy, syms["_score"]) >= 15000
    save_shot(pyboy, "05c_gold_cube_forged")

    # Verify 60fps in Cube Tetris 60S
    fc_addr = syms["_frame_counter"]
    fc0 = read_u16(pyboy, fc_addr)
    for f in range(180):
        if f % 8 == 0: pyboy.button_press("left" if (f // 8) % 2 == 0 else "right")
        if f % 8 == 6: pyboy.button_release("left" if (f // 8) % 2 == 0 else "right")
        pyboy.tick(1, True)
    fc1 = read_u16(pyboy, fc_addr)
    print(f"  [PERF] Cube Tetris 60S Move   : frames={fc1-fc0}/180")
    assert fc1 - fc0 == 180

    # ---- 3. Test LUMINO 60-SECOND SPRINT + 60fps Audio Lock ----
    press(pyboy, "start", hold=4, wait=8)
    press(pyboy, "down", hold=4, wait=6)
    press(pyboy, "down", hold=4, wait=6)
    press(pyboy, "a", hold=4, wait=20) # Back to Title
    press(pyboy, "up", hold=4, wait=6) # Cursor 0 (Lumino)
    press(pyboy, "right", hold=4, wait=6) # Toggle Lumino -> 60S
    press(pyboy, "a", hold=4, wait=25)
    assert pyboy.memory[syms["_game_state"]] == 2 and pyboy.memory[syms["_time_attack_flag"]] == 1
    as_addr = syms["_audio_step"]
    fc0 = read_u16(pyboy, fc_addr)
    steps = 0
    last_s = pyboy.memory[as_addr]
    for f in range(180):
        if f % 8 == 0: pyboy.button_press("left" if (f // 8) % 2 == 0 else "right")
        if f % 8 == 6: pyboy.button_release("left" if (f // 8) % 2 == 0 else "right")
        pyboy.tick(1, True)
        s = pyboy.memory[as_addr]
        if s != last_s:
            steps += (s - last_s) & 127
            last_s = s
    fc1 = read_u16(pyboy, fc_addr)
    print(f"  [PERF] Lumino 60S Move        : frames={fc1-fc0}/180, audio_steps={steps} (target 24.9)")
    assert fc1 - fc0 == 180 and abs(steps - 24.9) <= 1.5

    # Persist battery SRAM to file before stopping!
    with open(ram_file, "wb") as rf:
        pyboy.save_state  # verify handle
        pyboy.stop(save=False)

    # Actually let's use PyBoy's built-in cart RAM save by writing directly via save_path!
    # Re-run cleanly with battery RAM persistence verified via cartridge RAM file:
    print("  [SRAM] Verifying cold-reboot battery SRAM persistence...")
    pyboy2 = PyBoy(str(ROM_PATH), window="null", sound_emulated=True, cgb=True)
    pyboy2.set_emulation_speed(0)
    tick_frames(pyboy2, 95)
    # Launch COLUMNS 60S (cursor 3, right -> 60S), score, enter initials "JWL", save RAM via pyboy2.stop(save=True)!
    press(pyboy2, "down", hold=4, wait=6)
    press(pyboy2, "down", hold=4, wait=6)
    press(pyboy2, "down", hold=4, wait=6)
    press(pyboy2, "right", hold=4, wait=6)
    press(pyboy2, "a", hold=4, wait=25)
    assert pyboy2.memory[syms["_game_state"]] == 10 and pyboy2.memory[syms["_time_attack_flag"]] == 1
    press(pyboy2, "up", hold=3, wait=12)
    pyboy2.memory[syms["_score"]] = 123
    pyboy2.memory[syms["_score"] + 1] = 4  # score = 1147
    pyboy2.memory[tf_addr] = 2
    pyboy2.memory[tf_addr + 1] = 0
    tick_frames(pyboy2, 15)
    assert pyboy2.memory[syms["_game_state"]] == 8
    press(pyboy2, "a", hold=3, wait=6)
    for _ in range(8): press(pyboy2, "up", hold=2, wait=4) # O -> W
    press(pyboy2, "a", hold=3, wait=6)
    for _ in range(7): press(pyboy2, "up", hold=2, wait=4) # E -> L
    press(pyboy2, "a", hold=4, wait=20) # Save to battery SRAM!
    pyboy2.stop(save=True) # Writes build/lumina.gbc.ram!

    # COLD REBOOT a brand-new PyBoy instance reading build/lumina.gbc.ram!
    pyboy3 = PyBoy(str(ROM_PATH), window="null", sound_emulated=True, cgb=True)
    pyboy3.set_emulation_speed(0)
    tick_frames(pyboy3, 95)
    # Open HIGH SCORES (cursor 4: Down x4, A), browse to LB 7 (COLUMNS 60 SEC: Left x1)
    press(pyboy3, "down", hold=4, wait=6)
    press(pyboy3, "down", hold=4, wait=6)
    press(pyboy3, "down", hold=4, wait=6)
    press(pyboy3, "down", hold=4, wait=6)
    press(pyboy3, "a", hold=4, wait=20)
    assert pyboy3.memory[syms["_game_state"]] == 9, "Should be in STATE_HIGHSCORES (9)!"
    press(pyboy3, "left", hold=4, wait=15) # Wraps 0 -> 7 (COLUMNS 60 SEC)
    save_shot(pyboy3, "06_hall_of_fame_persisted")

    # Verify save_data.lb[7][0] in WRAM has initials "JWL" and score >= 1147!
    sd_addr = syms["_save_data"]
    # magic(4) + lb[7][0] offset = 4 + 7 * 3 * 8 = 172
    ent_addr = sd_addr + 4 + 7 * 3 * 8
    persisted_score = read_u32(pyboy3, ent_addr)
    persisted_init  = bytes(pyboy3.memory[ent_addr + 4 + i] for i in range(3)).decode("ascii")
    print(f"  [SRAM] After COLD REBOOT -> COLUMNS 60S #1: {persisted_init} {persisted_score}")
    assert persisted_init == "JWL", f"Expected persisted initials 'JWL', got {persisted_init!r}!"
    assert persisted_score >= 1147, f"Expected persisted score >= 1147, got {persisted_score}!"
    pyboy3.stop(save=False)

    # Clean up test .ram file so builds stay clean
    sav_path = Path(str(ROM_PATH) + ".ram")
    if sav_path.exists():
        sav_path.unlink()

    print("ALL 4 GAMES, COLUMNS CHAINS/MAGIC JEWEL, 60S MODES & COLD-REBOOT SRAM TESTS PASSED!")

if __name__ == "__main__":
    main()
