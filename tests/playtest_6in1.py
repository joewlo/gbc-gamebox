import os
import sys
import numpy as np
from PIL import Image
from pyboy import PyBoy

ROM_PATH = sys.argv[1] if len(sys.argv) > 1 else "build/lumina.gbc"
NOI_PATH = ROM_PATH.replace(".gbc", ".noi")
OUT_DIR = "build/playtest_6in1"
os.makedirs(OUT_DIR, exist_ok=True)


def parse_symbols(noi_path):
    syms = {}
    with open(noi_path) as f:
        for line in f:
            parts = line.split()
            if len(parts) == 3 and parts[0] == "DEF":
                try:
                    syms[parts[1]] = int(parts[2], 16)
                except ValueError:
                    pass
    return syms


def read_u8(pb, addr):
    return pb.memory[addr]


def read_u16(pb, addr):
    return pb.memory[addr] | (pb.memory[addr + 1] << 8)


def save_shot(pb, name):
    img = pb.screen.image.convert("RGB")
    arr = np.array(img)
    uniq = len(np.unique(arr.reshape(-1, 3), axis=0))
    scaled = img.resize((img.width * 3, img.height * 3), Image.NEAREST)
    path = os.path.join(OUT_DIR, name)
    scaled.save(path)
    print(f"  [SHOT] {path} ({uniq} unique RGB colors)")
    return uniq


def tap(pb, btn, hold=4, wait=12):
    pb.button_press(btn)
    for _ in range(hold):
        pb.tick()
    pb.button_release(btn)
    for _ in range(wait):
        pb.tick()


def tick_n(pb, n):
    for _ in range(n):
        pb.tick()


def main():
    syms = parse_symbols(NOI_PATH)
    a_active_app = syms["_active_app"]
    a_game_state = syms["_game_state"]
    a_menu_cur   = syms["_menu_cursor"]
    a_r60_state  = syms["_r60_game_state"]
    a_r60_fc     = syms["_r60_frame_counter"]
    a_r60_kmh    = syms["_r60_car_kmh"]
    a_r60_fps    = syms["_r60_measured_fps"]
    a_bb_fc      = syms["_bb_frame_counter"]
    a_bb_player  = syms["_g_player"]

    print(f"Loaded symbols: active_app=0x{a_active_app:04X}, r60_fc=0x{a_r60_fc:04X}, bb_fc=0x{a_bb_fc:04X}")

    pb = PyBoy(ROM_PATH, window="null", cgb=True)
    pb.set_emulation_speed(0)

    # 1. Boot Joe's Gamebox 6-in-1 Title Screen (past PyBoy boot ROM!)
    tick_n(pb, 180)
    assert read_u8(pb, a_active_app) == 0, "Expected APP_GAMEBOX at boot"
    assert read_u8(pb, a_game_state) == 0, "Expected STATE_TITLE at boot"
    c0 = save_shot(pb, "01_gamebox_menu.png")
    assert c0 >= 6, f"Menu too blank ({c0} colors)"

    # 2. Smoke-test Lumino -> Pause -> Quit
    tap(pb, "a", wait=25)
    assert read_u8(pb, a_game_state) == 2, f"Expected STATE_PLAYING, got {read_u8(pb, a_game_state)}"
    tap(pb, "right", wait=8)
    tap(pb, "a", wait=8)
    save_shot(pb, "02_lumino.png")
    tap(pb, "start", wait=12)
    tap(pb, "down", wait=8)
    tap(pb, "down", wait=8)
    tap(pb, "a", wait=20)
    assert read_u8(pb, a_game_state) == 0, "Failed to return from Lumino"

    # 3. Smoke-test Cube Tetris
    tap(pb, "down", wait=8)
    assert read_u8(pb, a_menu_cur) == 1
    tap(pb, "a", wait=25)
    assert read_u8(pb, a_game_state) == 6, f"Expected STATE_TETRIS, got {read_u8(pb, a_game_state)}"
    tap(pb, "right", wait=10)
    save_shot(pb, "03_tetris.png")
    tap(pb, "start", wait=12)
    tap(pb, "down", wait=8)
    tap(pb, "down", wait=8)
    tap(pb, "a", wait=20)
    assert read_u8(pb, a_game_state) == 0

    # 4. Smoke-test 2048
    tap(pb, "down", wait=8)
    assert read_u8(pb, a_menu_cur) == 2
    tap(pb, "a", wait=25)
    assert read_u8(pb, a_game_state) == 7
    tap(pb, "left", wait=15)
    save_shot(pb, "04_2048.png")
    tap(pb, "start", wait=12)
    tap(pb, "down", wait=8)
    tap(pb, "down", wait=8)
    tap(pb, "a", wait=20)
    assert read_u8(pb, a_game_state) == 0

    # 5. Smoke-test Columns
    tap(pb, "down", wait=8)
    assert read_u8(pb, a_menu_cur) == 3
    tap(pb, "a", wait=25)
    assert read_u8(pb, a_game_state) == 10
    tap(pb, "a", wait=15)
    save_shot(pb, "05_columns.png")
    tap(pb, "start", wait=12)
    tap(pb, "down", wait=8)
    tap(pb, "down", wait=8)
    tap(pb, "a", wait=20)
    assert read_u8(pb, a_game_state) == 0

    # 6. Hover & Launch DIRT RALLY 60
    tap(pb, "down", wait=10)
    assert read_u8(pb, a_menu_cur) == 4
    save_shot(pb, "06_menu_rally_hover.png")
    tap(pb, "a", wait=35)
    assert read_u8(pb, a_active_app) == 1, f"Expected APP_RALLY, got {read_u8(pb, a_active_app)}"
    assert read_u8(pb, a_r60_state) == 0, "Expected Rally Title"
    save_shot(pb, "07_rally_title.png")

    # Start Cliffwood Loop stage & measure true locked 60 FPS!
    tap(pb, "a", wait=10)
    assert read_u8(pb, a_r60_state) == 1, "Expected Rally Race"
    pb.button_press("a")  # hold throttle through countdown and race!
    tick_n(pb, 130)
    fc0 = read_u16(pb, a_r60_fc)
    for i in range(180):
        if 40 <= i < 90:
            pb.button_press("right")
        elif i == 90:
            pb.button_release("right")
        elif 110 <= i < 155:
            pb.button_press("left")
        elif i == 155:
            pb.button_release("left")
        pb.tick()
    fc1 = read_u16(pb, a_r60_fc)
    pb.button_release("a")
    pb.button_release("left")
    pb.button_release("right")
    df = (fc1 - fc0) & 0xFFFF
    kmh = read_u8(pb, a_r60_kmh)
    mfps = read_u8(pb, a_r60_fps)
    print(f"  [RALLY 60] frames={df}/180 ({df/3.0:.1f} FPS), kmh={kmh}, hud_fps={mfps}")
    c_rally = save_shot(pb, "08_rally_race.png")
    assert df >= 178, f"Rally 60 dropped frames! {df}/180"
    assert kmh >= 90, f"Rally car didn't accelerate: {kmh} kmh"
    assert c_rally >= 25, f"Rally scene colors too low: {c_rally}"

    # Exit Rally Race -> Rally Title -> Joe's Gamebox Menu!
    tap(pb, "start", wait=20)
    assert read_u8(pb, a_r60_state) == 0, "Expected Rally Title after START"
    tap(pb, "b", wait=30)
    assert read_u8(pb, a_active_app) == 0, f"Expected return to APP_GAMEBOX, got {read_u8(pb, a_active_app)}"
    assert read_u8(pb, a_game_state) == 0, "Expected STATE_TITLE after Rally exit"
    save_shot(pb, "09_back_from_rally.png")

    # 7. Hover & Launch BAD BLOOD
    tap(pb, "down", wait=10)
    assert read_u8(pb, a_menu_cur) == 5
    save_shot(pb, "10_menu_badblood_hover.png")
    tap(pb, "a", wait=45)
    assert read_u8(pb, a_active_app) == 2, f"Expected APP_BADBLOOD, got {read_u8(pb, a_active_app)}"
    c_bb_t = save_shot(pb, "11_badblood_title.png")
    assert c_bb_t >= 12, f"Bad Blood title too low colors: {c_bb_t}"

    # Launch Race Rival in Bad Blood -> wait past 3-2-1 countdown & pedal + carve!
    tap(pb, "a", wait=25)
    fc_bb0 = read_u8(pb, a_bb_fc)
    for i in range(340):
        # Alternate A/B pedaling!
        if i % 8 == 0:
            pb.button_press("a")
        elif i % 8 == 2:
            pb.button_release("a")
        elif i % 8 == 4:
            pb.button_press("b")
        elif i % 8 == 6:
            pb.button_release("b")
        if 240 <= i < 275:
            pb.button_press("right")
        elif i == 275:
            pb.button_release("right")
        pb.tick()
    pb.button_release("a")
    pb.button_release("b")
    pb.button_release("right")
    fc_bb1 = read_u8(pb, a_bb_fc)
    track_pos = read_u16(pb, a_bb_player)
    print(f"  [BAD BLOOD] vbl_ticks_delta={(fc_bb1 - fc_bb0) & 0xFF}, track_pos={track_pos} (seg {track_pos >> 7})")
    c_bb_r = save_shot(pb, "12_badblood_race.png")
    assert track_pos > 128, f"Bad Blood rider didn't advance down trail! track_pos={track_pos}"
    assert c_bb_r >= 20, f"Bad Blood race colors too low: {c_bb_r}"

    # Pause -> B quit to Bad Blood Title -> B return to Joe's Gamebox Main Menu!
    tap(pb, "start", wait=15)
    tap(pb, "b", wait=35)
    # Now on Bad Blood Title Screen -> press B to exit back to Joe's Gamebox!
    tap(pb, "b", wait=35)
    assert read_u8(pb, a_active_app) == 0, f"Expected return to APP_GAMEBOX from Bad Blood, got {read_u8(pb, a_active_app)}"
    assert read_u8(pb, a_game_state) == 0, "Expected STATE_TITLE after Bad Blood exit"
    save_shot(pb, "13_back_from_badblood.png")

    # 8. Stress-test re-launching Rally 60 a SECOND time + returning cleanly!
    tap(pb, "up", wait=10)
    assert read_u8(pb, a_menu_cur) == 4
    tap(pb, "a", wait=30)
    assert read_u8(pb, a_active_app) == 1
    tap(pb, "b", wait=30)
    assert read_u8(pb, a_active_app) == 0
    print("\nALL 6-IN-1 PLAYTEST CHECKS PASSED PERFECTLY!")

    pb.stop()


if __name__ == "__main__":
    main()
