# JOE'S GAMEBOX — 4-in-1 for Game Boy Color & ModRetro Chromatic

> Four full 60fps Game Boy Color puzzle games in a single 128 KB cartridge — **LUMINO**, **CUBE TETRIS**, **2048 PUZZLE**, and **COLUMNS** — unified by a real-time **RGB555 Theme Morphing** engine, **60-Second Sprint** modes, **persistent 3-letter Arcade Initials** (`MBC5+RAM+BATTERY`), and an original **6-track, 4-channel GBC chiptune soundtrack** running in the hardware VBlank interrupt.

<p align="center">
  <img src="docs/screenshots/01_title_4in1.png" alt="Joe's Gamebox 4-in-1 Title Screen" width="240" />
  <img src="docs/screenshots/07_columns_gameplay.png" alt="Columns - 6 Faceted Jewels" width="240" />
  <img src="docs/screenshots/07d_columns_magic_wipe.png" alt="Columns - Magic Jewel Wipe & Fireworks" width="240" />
  <img src="docs/screenshots/05_tetris_gold_and_silver.png" alt="Cube Tetris - Gold & Silver 4x4 Monoliths" width="240" />
  <img src="docs/screenshots/05_lumino_morphed_tokyo.png" alt="Lumino Mode - Tokyo Neon" width="240" />
  <img src="docs/screenshots/03_2048_achieved.png" alt="2048 Puzzle - 2048 Achieved" width="240" />
  <img src="docs/screenshots/03_initials_entry.png" alt="Arcade Initials Entry" width="240" />
  <img src="docs/screenshots/06_hall_of_fame_persisted.png" alt="Hall of Fame Persistent Leaderboard" width="240" />
</p>

---

## Four Games in One Cartridge

### 1. LUMINO *(Lumines-Inspired Audio-Visual Puzzle)*
- **Authentic 16×10 Playfield + 2-Row Drop Lane + 3-Piece NEXT Queue** with zero-VRAM hardware drop-guide chevrons.
- **2×2 Block Physics**: Clockwise/counter-clockwise rotation, crisp DAS movement, soft drop, hard drop (`UP`), and authentic **split-gravity cascading**.
- **Overlapping 2×2 Squares & Chain Blocks**: Matching 2×2 monochrome squares light up; glowing **Chain/Special blocks** flood-fill all orthogonally connected same-color blocks.
- **BPM-Locked Timeline Laser**: Glides pixel-by-pixel across all 16 columns locked mathematically to the music sequencer's 16th-note phase (`32 steps × 4 px = 128 px` — zero drift!), sweeping contiguous clusters simultaneously with a floating `+N` sweep counter badge, sparkle particles, Mega Combo multipliers, **Single-Color (+1,000)**, and **All-Clear (+10,000)** bonuses.
- **Live RGB555 Track & Theme Morphing**: Automatically morphs into the next skin & soundtrack every **12 cleared squares** *or* after **~40 seconds** (tracked by the bottom `MRPH` bar) — smoothly crossfading all 32 CGB RGB555 colors over 24 frames, hot-swapping VRAM block art mid-fade, and dropping straight into the next BPM and track.
- **60-Second Sprint Mode for ALL 4 Games**: Toggle **`END` ↔ `60S`** right on the Title Menu (`Left`/`Right`) to play either classic Endless or a high-intensity 60-Second Sprint (with urgent 5-second countdown ticks and `TIME UP!` finish) across **Lumino**, **Cube Tetris**, **2048 Puzzle**, and **Columns**!
- **Persistent Arcade Initials & Hall of Fame (`MBC5+RAM+BATTERY`)**:
  - 8 separate **Top-3 Leaderboards** (Endless & 60s for each of the 4 games) with classic **3-letter Arcade Initials entry** (`A–Z`, `0–9`, space; remembers your last initials!) saved directly to battery-backed SRAM.
  - Browse all 8 leaderboards and lifetime trophy stats (Best Gold Cubes, Silver Cubes, 2048 Tile, Max Columns Chain) anytime from **HIGH SCORES** on the Title Menu.

### 2. CUBE TETRIS *(The New Tetris-Style Silver & Gold 4×4 Monoliths)*
- **10×16 Playfield** with **7-bag randomizer**, **10-offset SRS wall/floor/downward tuck kicks**, **0.5s Guideline ground-slide lock delay** (up to 15 move/rotate resets even while holding Soft Drop), **HOLD Piece (`SELECT`)**, **2-piece NEXT queue**, and a zero-VRAM hardware **Ghost Piece**.
- **Silver Cubes (Multisquares)**: Fill a 4×4 square using **4 complete intact tetrominoes of mixed shapes** → fuses into a sculpted 9-slice **Metallic Platinum-Silver Monolith** (`+5,000 × LV`) and awards **+2 bonus lines & +2,500 × LV** per sliced row (+`5,000 × LV` **Silver Tetris** bonus!).
- **Gold Cubes (Monosquares)**: Fill a 4×4 square using **4 complete intact tetrominoes of the SAME shape** (e.g., 4 O's, 4 L's, 4 J's, 4 I's, 4 T's) → fuses into a blazing **24K Gold Monolith** (`+15,000 × LV`, rising Gold Fanfare, screen shake) and awards **+5 bonus lines & +6,000 × LV** per sliced row — plus a **`+20,000 × LV` GOLD TETRIS JACKPOT** on 4-line clears!
- Remaining slices of a Gold/Silver cube preserve their metallic finish and dynamically update their 9-slice borders when cleared. Morphs seamlessly through all 6 skins & tracks every 12 lines.

### 3. 2048 PUZZLE
- **Chunky 4×3 Rounded Neon Tile Cards** (`32 × 24` px per tile) color-coded by power-of-2 tier (`2/4` Ice Cyan → `8/16` Sunset Coral → `32/64` Neon Violet → `128/256` Metallic Silver → `512/1024` 24K Gold → `2048+` Hypernova Flash).
- **60fps Tactile Animations**: Cell-by-cell directional tile sliding with motion-streak sparkles, blazing white-gold merge flash & 4-corner sparkle bursts, glowing materialize pop-in for newly spawned tiles, and instant input buffering so rapid moves never lag.
- **1-Step Undo (`B`)**, live skin/track morphing on demand (`SELECT`), automatic milestone track morphs (`64`, `128`, `256`, `512`, `1024`, `2048`), ascending musical merge SFX, and endless play past 2048.

### 4. COLUMNS *(6-Jewel Temple Match-3 + Cascading Chains + Magic Jewel)*
- **6 Distinct Faceted GBC Jewels**: Hand-crafted 2bpp crystalline gems with dedicated RGB555 BG & OBJ jewel palettes — **Ruby Crimson**, **Emerald Diamond**, **Royal Cobalt Sapphire**, **24K Topaz Gold**, **Neon Amethyst Pyramid**, and **Snow-White Pearl** — inside a classic **6×14** temple well with a framed 3-gem `NEXT` shrine, live chain counters, beat-reactive rails, and hardware floor drop-guide chevron.
- **4-Direction 3+ Matching & Cascading Chains**: Align 3 or more matching gems **Horizontally, Vertically, or on either Diagonal (`\` or `/`)** to trigger crystalline strobing clears, radial sparkle bursts, animated gravity cascades, and quadratic **Chain Combo scoring** (`gems × 100 × chain² × level`) with ascending synesthetic chimes and `CHAIN x2/x3/x4+` banners.
- **Flashing Magic Jewel**: Every 14th pillar is a shimmering rainbow **Magic Jewel** that explodes with 8-way fireworks and **wipes every gem of the color it lands on** across the entire board (`+2,500 × LV` bonus + chained cascades!).
- **Endless & 60-Second Sprint + Live Track Morphing**: Morphs seamlessly into the next skin & soundtrack every 25 gems cleared while preserving the vivid 6-jewel palette, and saves Top-3 Arcade Initials & Max Chain trophy to Battery SRAM.

---

## 6 Themes & 4-Channel GBC Soundtracks (+ Jukebox Studio)

Every theme hot-swaps custom 8×8 VRAM block art, full CGB RGB555 palettes, beat-reactive neon well rails, custom 32-sample CH3 wavetables, and in-key synesthetic SFX:

| # | Theme | Genre | BPM | CH3 Custom Wavetable |
| :-: | :--- | :--- | :-: | :--- |
| 01 | **SHININ'** | House Trance | 124 | Punchy Sawtooth Trance Bass |
| 02 | **TOKYO NEON** | Shibuya Pop | 136 | Resonant Electro Slap Wave |
| 03 | **SAKURA ZEN** | Kyoto Lo-Fi | 104 | Warm Round Sub-Sine |
| 04 | **ACID RAVE** | Acid Techno | 144 | Jagged TB-303 Acid Squelch |
| 05 | **SOLARFLARE** | Nu-Disco | 132 | Funky Triangle-Pulse Bass |
| 06 | **HYPERNOVA** | Cyber Trance | 152 | Fat Supersaw Octave Bass |

Open **JUKEBOX ♪** from the Title Screen to browse all 6 tracks with live 4-channel spectrum meters and individual channel mute toggles (`CH1 LEAD`, `CH2 ARP`, `CH3 BASS`, `CH4 DRUM`).

---

## Controls

| Button | Title Menu | Lumino | Cube Tetris | 2048 Puzzle | Columns | Jukebox Studio |
| :--- | :--- | :--- | :--- | :--- | :--- | :--- |
| **Left / Right** | Toggle `END`/`60S` (or Skin) | Move (DAS) | Move (DAS) | Slide Left / Right | Move Pillar (DAS) | Switch Track & Skin |
| **Up / Down** | Move Cursor | Hard Drop / Soft Drop | Hard Drop / Soft Drop | Slide Up / Down | Hard Drop / Soft Drop | Select Channel |
| **A** | Launch Mode | Rotate CW | Rotate CW (SRS) | — | Cycle Gems Down | Mute / Unmute Channel |
| **B** | Toggle Mute | Rotate CCW | Rotate CCW (SRS) | **Undo Last Move** | Cycle Gems Up | Back to Title |
| **SELECT** | Cycle Live Skin & Track | Toggle Mute | **HOLD Piece** | **Morph Skin & Track** | Toggle Mute | Unmute All |
| **START** | Launch Mode | Pause | Pause | Pause | Pause | Back to Title |

---

## Technical Architecture & Performance

Built in native C with **GBDK-2020** targeting **Game Boy Color** (`-Wm-yc`) and **ModRetro Chromatic** (`MBC5+RAM+BATTERY`, 128 KB ROM / 8 KB SRAM):

- **Lock-Step 59.7275 Hz VBlank Audio Engine**: Active 128-step song data (512 B) + note frequency LUT are cached in WRAM so `audio_vbl_isr()` runs strictly in hardware VBlank with **zero ROM bank switches** — eliminating tempo slowdown under any gameplay load. Includes CH1 sustained-note vibrato and hardware pitch-sweep sub-kicks.
- **Locked 60fps CGB Double-Speed Rendering (8.388 MHz)**: Direct `shadow_OAM` writes, single-STAT atomic `put_tile()`, diff-cached playfield/HUD/EQ updates, division-free decimal formatting, and hardware `SCX`/`SCY` micro screen-shake.
- **Clean 7-Bank ROM Layout (128 KB MBC5)**:
  - `Bank 0`: Core loop, safe cross-bank trampolines, RGB555 palette morpher, VBlank audio engine, SRAM persistence (`main.c`, `bank0.c`, `game.c`, `audio.c`, `sram.c`)
  - `Bank 1`: All screen & sprite renderers (`render.c`)
  - `Bank 2`: Generated 2bpp tile art & CGB RGB555 palettes (`tiles_data.c` ← `tools/gen_assets.py`)
  - `Bank 3`: Generated 6-track 4-channel soundtrack & wavetables (`songs_data.c` ← `tools/gen_songs.py`)
  - `Bank 4`: Cube Tetris engine & 4×4 Silver/Gold fusion (`tetris.c`)
  - `Bank 5`: 2048 engine & Undo stack (`g2048.c`)
  - `Bank 6`: Columns 6-Jewel engine, 4-direction matcher, cascades & Magic Jewel (`columns.c`)
- **Battery-Backed SRAM (`MBC5+RAM+BATTERY`)**: Persists 8 separate Top-3 Arcade Initials Leaderboards (Endless & 60s across all 4 games), Gold/Silver Cube records, best 2048 tile, max Columns chain, and per-skin records with checksum verification.

---

## Build, Test & Play

### Prerequisites
- [GBDK-2020](https://github.com/gbdk-2020/gbdk-2020) (`~/.local/gbdk/bin/lcc` or override `GBDK_HOME`)
- Python 3 + `pyboy` and `Pillow` (for automated headless playtesting)
- Optional: [SameBoy](https://sameboy.github.io/) for desktop play, or `chromatic-cli` for ModRetro Chromatic streaming/flashing

### Commands
```bash
# Generate assets/songs and compile build/lumina.gbc (128 KB)
make

# Run automated PyBoy test suite (verifies all 4 games, Columns diagonal chains &
# Magic Jewel wipe, Gold/Silver fusion, 60s modes, cold-reboot SRAM, and 180/180 60fps)
make test

# Play locally in SameBoy (macOS)
make play

# Stream live demo to a connected ModRetro Chromatic
make chromatic
```

## License

MIT
