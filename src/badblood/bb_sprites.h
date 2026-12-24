#ifndef SPRITES_H
#define SPRITES_H

#include <stdint.h>
#include <gb/gb.h>

void sprites_clear_all(void) BANKED;

/* Render all gameplay 8x16 hardware sprites (Rider, Rival, Obstacles, Trees, FX) */
void sprites_render_gameplay(void) BANKED;

/* Render animated sending mountain biker hero on the Title Screen */
void sprites_render_title_hero(uint8_t tick) BANKED;

#endif /* SPRITES_H */
