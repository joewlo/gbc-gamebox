#!/usr/bin/env python3
"""Record a short Bad Blood gameplay clip from the built ROM via PyBoy."""
import sys
from pyboy import PyBoy
from PIL import Image

ROM = "build/lumina.gbc"
OUT_GIF = "/tmp/badblood_3d.gif"
OUT_MP4 = "/tmp/badblood_3d.mp4"

pb = PyBoy(ROM, window="null", sound_emulated=False)
pb.set_emulation_speed(0)

def tick_n(n):
    for _ in range(n):
        pb.tick()

def tap(btn, wait=10):
    pb.button_press(btn)
    pb.tick()
    pb.button_release(btn)
    tick_n(wait)

# Boot to Gamebox menu
tick_n(120)
# Menu cursor -> BAD BLOOD (index 5)
for _ in range(5):
    tap("down", wait=10)
tap("a", wait=45)          # launch Bad Blood -> title
tick_n(30)
tap("a", wait=25)          # start race (countdown runs, bands arm at GO)

frames = []
TOTAL = 60 * 28            # ~28 seconds of emulation
for i in range(TOTAL):
    # Alternate A/B pedalling, like the playtest
    if i % 8 == 0:
        pb.button_press("a")
    elif i % 8 == 2:
        pb.button_release("a")
    elif i % 8 == 4:
        pb.button_press("b")
    elif i % 8 == 6:
        pb.button_release("b")
    # Steering: carve right, then left, in long arcs
    phase = (i // 300) % 4
    if phase == 1:
        pb.button_press("right")
    elif phase == 2:
        pb.button_release("right")
        pb.button_press("left")
    elif phase == 3:
        pb.button_release("left")
    pb.tick()
    if i % 2 == 0:  # capture at 30fps
        img = pb.screen.image.copy().convert("RGB")
        img = img.resize((160 * 3, 144 * 3), Image.NEAREST)
        frames.append(img)

pb.stop()
print(f"captured {len(frames)} frames")
frames[0].save(OUT_GIF, save_all=True, append_images=frames[1:], duration=33, loop=0)
print("wrote", OUT_GIF)
try:
    import imageio.v3 as iio
    import numpy as np
    iio.imwrite(OUT_MP4, np.stack([np.asarray(f) for f in frames]), fps=30, codec="libx264")
    print("wrote", OUT_MP4)
except Exception as e:
    print("mp4 skipped:", e)
