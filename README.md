# JOE'S GAMEBOX — 6-in-1 for Game Boy Color & ModRetro Chromatic

> Six full native Game Boy Color games integrated from source into a single **512 KB** (`MBC5+RAM+BATTERY`) cartridge — **LUMINO**, **CUBE TETRIS**, **2048 PUZZLE**, **COLUMNS**, **DIRT RALLY 60** (60fps First-Person WRC), and **BAD BLOOD** (3D Eagle Mountain Downhill MTB) — powered by a unified direct-hardware `STAT`/`VBlank` interrupt router, CGB `8.388 MHz` double-speed CPU, and partitioned 8 KB battery SRAM.

<p align="center">
  <img src="docs/screenshots/01_title_6in1.png" alt="Joe's Gamebox 6-in-1 Title Screen" width="240" />
  <img src="docs/screenshots/08_dirt_rally_cliffwood.png" alt="Dirt Rally 60 - Port Moody Cliffwood Loop 60fps First-Person WRC" width="240" />
  <img src="docs/screenshots/09_badblood_title.png" alt="Bad Blood - Eagle Mountain BC Title Screen" width="240" />
  <img src="docs/screenshots/10_badblood_race.png" alt="Bad Blood - 3D Downhill Mountain Biking" width="240" />
  <img src="docs/screenshots/05_lumino_morphed_tokyo.png" alt="Lumino Mode - Tokyo Neon" width="240" />
  <img src="docs/screenshots/05_tetris_gold_and_silver.png" alt="Cube Tetris - Gold & Silver 4x4 Monoliths" width="240" />
  <img src="docs/screenshots/03_2048_achieved.png" alt="2048 Puzzle - 2048 Achieved" width="240" />
  <img src="docs/screenshots/07_columns_gameplay.png" alt="Columns - 6 Faceted Jewels" width="240" />
</p>

---

## Six Games in One Unified Cartridge

### 1. LUMINO *(Lumines-Inspired Audio-Visual Puzzle)*
- **Authentic 16×10 Playfield + 2-Row Drop Lane + 3-Piece NEXT Queue** with zero-VRAM hardware drop-guide chevrons.
- **2×2 Block Physics**: Clockwise/counter-clockwise rotation, crisp DAS movement, soft drop, hard drop (`UP`), and authentic **split-gravity cascading**.
- **Overlapping 2×2 Squares & Chain Blocks**: Matching 2×2 monochrome squares light up; glowing **Chain/Special blocks** flood-fill all orthogonally connected same-color blocks.
- **BPM-Locked Timeline Laser**: Glides pixel-by-pixel across all 16 columns locked mathematically to the music sequencer's 16th-note phase (`32 steps × 4 px = 128 px` — zero drift!), sweeping contiguous clusters simultaneously with a floating `+N` sweep counter badge, sparkle particles, Mega Combo multipliers, **Single-Color (+1,000)**, and **All-Clear (+10,000)** bonuses.
- **Live RGB555 Track & Theme Morphing**: Automatically morphs into the next skin & soundtrack every **12 cleared squares** *or* after **~40 seconds** — smoothly crossfading all 32 CGB RGB555 colors over 24 frames, hot-swapping VRAM block art mid-fade, and dropping straight into the next BPM and track.
- **60-Second Sprint Mode & Persistent Arcade Initials (`MBC5+RAM+BATTERY`)**: Toggle **`END` ↔ `60S`** right on the Title Menu (`Left`/`Right`) for Lumino, Cube Tetris, 2048, and Columns, with 8 separate Top-3 Leaderboards and 3-letter Arcade Initials saved to battery SRAM.

### 2. CUBE TETRIS *(The New Tetris-Style Silver & Gold 4×4 Monoliths)*
- **10×16 Playfield** with **7-bag randomizer**, **10-offset SRS wall/floor/downward tuck kicks**, **0.5s Guideline ground-slide lock delay** (up to 15 move/rotate resets), **HOLD Piece (`SELECT`)**, **2-piece NEXT queue**, and a zero-VRAM hardware **Ghost Piece**.
- **Silver Cubes (Multisquares)**: Fill a 4×4 square using **4 intact tetrominoes of mixed shapes** → fuses into a sculpted 9-slice **Metallic Platinum-Silver Monolith** (`+5,000 × LV`, `+2,500 × LV`/sliced row, `+5,000 × LV` Silver Tetris).
- **Gold Cubes (Monosquares)**: Fill a 4×4 square using **4 intact tetrominoes of the SAME shape** → fuses into a blazing **24K Gold Monolith** (`+15,000 × LV`, cinematic 24-frame forging burst, `+6,000 × LV`/sliced row, `+20,000 × LV` Gold Tetris jackpot).

### 3. 2048 PUZZLE
- **Chunky 4×3 Rounded Neon Tile Cards** (`32 × 24` px) color-coded by power-of-2 tier (`2/4` Ice Cyan → `2048+` Hypernova Flash).
- **60fps Tactile Animations**: Directional tile sliding with motion-streak sparkles, white-gold merge flash & sparkle bursts, pop-in spawns, **1-Step Undo (`B`)**, and live skin/track morphing (`SELECT`).

### 4. COLUMNS *(6-Jewel Temple Match-3 + Cascading Chains + Magic Jewel)*
- **6 Faceted GBC Jewels** (Ruby, Emerald, Sapphire, Topaz, Amethyst, Pearl) in a **6×14** well with 4-direction matching (Horizontal, Vertical, and both Diagonals), quadratic **Chain Combo scoring**, and a rainbow **Magic Jewel** every 14th pillar that wipes every gem of the landed color with 8-way fireworks.

### 5. DIRT RALLY 60 *(60fps First-Person Photorealistic WRC Racer)*
- **Locked 60.0 FPS Dual-VRAM-Bank HBlank Raster Engine**: 4px copper sky gradient + 2-layer parallax panorama + horizon-locked 2px curving road with smooth **32px rolling small hills** (`horizon_ly` 32..64) and crest airtime physics.
- **First-Person Hardware Window Cockpit + 5-Angle Steering Wheel**: HBlank palette split swaps `BGP 4` (flocked carbon/alloy dash) and `BGP 7` (metallic hood) right above `WY_REG`, paired with a 40×32 OAM **Alcantara steering wheel & gloved hands** that turns with steering/drift and bounces with suspension!
- **3 Playable Cars & Unique Dashboards**: **SUBARU 22B** (WRC Blue), **LANCIA 037** (Martini Red), and **EVO VI TME** (Tarmac White), each with distinct dashboards, hood vents, wheel/glove palettes, top speeds, and handling.
- **3 Stages + In-Dash 24×24 GPS Mini-Map**:
  - **Stage 1: CLIFFWOOD LP (Port Moody, BC)** — Real loop geometry (`Cliffwood Dr → Fernway Dr → Forest Park Way → Cliffwood Dr`) with paved grey asphalt, concrete sidewalks, Craftsman homes, Greenleaf Park Douglas Firs, and street-name co-driver pace notes!
  - **Stage 2: SAHARA DUST** — Sunset desert rally dunes.
  - **Stage 3: MIDNIGHT RUN** — Neon touge mountain run beneath Mt. Fuji.
- **Real-Time 4-Channel Audio**: Continuous CH3 wavetable boxer engine tracking RPM across 4 gears + CH4 gravel skid noise + 144 BPM arcade synth soundtrack. Press **`B`** on the Dirt Rally Title Screen to return to Joe's Gamebox.

### 6. BAD BLOOD *(3D Downhill Mountain Biking — Eagle Mountain, BC)*
- **3D Scanline Raster Trail Engine**: Ultra-fast SM83 assembly DDA scanline filler (`bb_raster_isr.s`) running on real **Bad Blood** trail elevation data (`1,991 ft`, `-385 ft` drop, `-47%` rock-roll chute!) with 3-layer Pacific NW Coast Mountains / Douglas Fir horizon parallax.
- **Full Downhill MTB Gameplay**: Alternating **`A`/`B`** crank pedaling, **`UP`** jump/kicker preload, **`DOWN`** loam brake/skid, **`LEFT`/`RIGHT`** berm carving, mid-air **`A`/`B` Whips** for speed stomp boosts, **8×16 multi-sprite rider & rival shredder**, boulders, roots, wooden bridges, and a live **Trailforks overhead GPS mini-map**.
- **3 Modes**: **RACE RIVAL**, **TIME ATTACK**, and **TRAIL PROFILE** (live rendered elevation graph & controls), plus independent SRAM best times. Press **`B`** on the Bad Blood Title Screen to return to Joe's Gamebox.

---

## 6 Puzzle Themes & 4-Channel GBC Soundtracks (+ Jukebox Studio)

| # | Theme | Genre | BPM | CH3 Custom Wavetable |
| :-: | :--- | :--- | :-: | :--- |
| 01 | **SHININ'** | House Trance | 124 | Punchy Sawtooth Trance Bass |
| 02 | **TOKYO NEON** | Shibuya Pop | 136 | Resonant Electro Slap Wave |
| 03 | **SAKURA ZEN** | Kyoto Lo-Fi | 104 | Warm Round Sub-Sine |
| 04 | **ACID RAVE** | Acid Techno | 144 | Jagged TB-303 Acid Squelch |
| 05 | **SOLARFLARE** | Nu-Disco | 132 | Funky Triangle-Pulse Bass |
| 06 | **HYPERNOVA** | Cyber Trance | 152 | Fat Supersaw Octave Bass |

---

## Controls

| Button | 6-in-1 Title | Lumino / Tetris / Columns | 2048 | Dirt Rally 60 | Bad Blood |
| :--- | :--- | :--- | :--- | :--- | :--- |
| **Left / Right** | Toggle `END`/`60S` | Move (DAS) | Slide L/R | Steer / Drift | Carve Berm |
| **Up / Down** | Select Game | Hard / Soft Drop | Slide U/D | Gas (`UP`) | Jump (`UP`) / Brake (`DOWN`) |
| **A** | Launch Game | Rotate CW / Cycle | — | Gas / Race | Alt Pedal / Air Whip |
| **B** | Toggle Mute | Rotate CCW / Cycle | Undo | Brake / **Title → Gamebox** | Alt Pedal / **Title → Gamebox** |
| **SELECT** | Cycle Skin & Track | Mute / Tetris Hold | Morph Skin | Toggle Music | Mute Audio |
| **START** | Launch Game | Pause | Pause | Return to Rally Title | Pause (`B` quits to Title) |

---

## Unified 512 KB Technical Architecture

Built in native C and SM83 assembly with **GBDK-2020** (`-Wm-yc -Wm-yt0x1B -Wm-yo32 -Wm-ya1`):

- **Direct Hardware `STAT` (`0x0048`) & Master `VBlank` Interrupt Router** (`src/master_isr.s`, `src/main.c`): Dispatches `STAT` scanline splits with ~20 M-cycle overhead (`active_app == 1` → `_r60_stat_isr_asm`, `active_app == 2` → `_bb_raster_stat_isr`) and routes `VBlank` to the active game's audio/raster ISR. Cleanly tears down and restores `LCDC`, `STAT`, `SCX/SCY`, `WX/WY`, VRAM banks `0/1`, OAM, and APU on every launch/exit.
- **32-Bank 512 KB MBC5 ROM Map** (23 banks used, 9 banks / 144 KB spare):
  - `Bank 0`: Unified runtime, direct STAT/VBL router, Gamebox/Rally/Bad Blood core Bank-0 handlers & LUTs (`15,880 / 16,384 B`)
  - `Banks 1..7`: Joe's Gamebox (`render.c`, `tiles_data.c`, `songs_data.c`, `tetris.c`, `g2048.c`, `columns.c`, `game.c`)
  - `Banks 8..14`: Dirt Rally 60 (`src/rally/` — physics, SRAM, cockpit/wheel renderer, 3 stages, 3 cars)
  - `Banks 15..22`: Bad Blood (`src/badblood/` — road/sprite/title graphics, audio/SRAM, HUD/screens, physics, 3D engine, 8×16 sprites)
- **Partitioned 8 KB Battery SRAM (`0xA000..0xBFFF`)**:
  - `0xA000..0xA3FF`: Joe's Gamebox (`JGB5` — 8× Top-3 Arcade Initials leaderboards + trophies)
  - `0xA400..0xA5FF`: Dirt Rally 60 (`RAL1` — stage best times & drift scores)
  - `0xA600..0xA7FF`: Bad Blood (`BBLD` — Rival & Time Attack best times + top speed)

---

## Build, Test & Play

### Prerequisites
- [GBDK-2020](https://github.com/gbdk-2020/gbdk-2020) (`~/.local/gbdk/bin/lcc` or override `GBDK_HOME`)
- Python 3 + `pyboy`, `numpy`, and `Pillow` (for automated headless playtesting)
- Optional: [SameBoy](https://sameboy.github.io/) for desktop play, or `chromatic-cli` for ModRetro Chromatic streaming/flashing

### Commands
```bash
# Generate assets/songs and compile build/lumina.gbc (512 KB 6-in-1 ROM)
make

# Run automated 6-in-1 PyBoy suite (tests all 6 games, locked 60.0 FPS Dirt Rally 60,
# Bad Blood 3D trail racing, and clean return-to-Gamebox transitions)
make test

# Play locally in SameBoy (macOS)
make play

# Stream live demo to a connected ModRetro Chromatic
make chromatic
```

## License

MIT
