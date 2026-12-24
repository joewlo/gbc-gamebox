#ifndef SCREENS_H
#define SCREENS_H

#include <stdint.h>
#include <gb/gb.h>

/* Menu actions returned by title screen */
#define TITLE_ACT_RACE_RIVAL  0
#define TITLE_ACT_TIME_ATTACK 1
#define TITLE_ACT_TRAIL_INFO  2
#define TITLE_ACT_EXIT        3

/* Load all gameplay VRAM tiles, maps & palettes (stays in Bank 0 so it can freely SWITCH_ROM!) */
void screen_load_gameplay(void);

/* Run interactive Title Screen; returns TITLE_ACT_* */
uint8_t screen_run_title(void) BANKED;

/* Run Trailforks-style Bad Blood Elevation Profile & Controls Screen */
void screen_run_trail_info(void) BANKED;

/* Run Results / Finish Screen; returns 1 to Ride Again, 0 for Title */
uint8_t screen_run_results(uint8_t is_new_record) BANKED;

/* Format 60Hz frame count into "M:SS.T" (7 bytes incl NUL) */
void format_time_str(uint16_t frames, char *out);

#endif /* SCREENS_H */
