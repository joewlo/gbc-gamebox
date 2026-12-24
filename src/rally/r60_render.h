#ifndef R60_RENDER_H
#define R60_RENDER_H

#include <stdint.h>

#define R60_RENDER_BANK 9

void r60_render_init_screen(uint8_t state);
void r60_render_frame(void);

#endif /* R60_RENDER_H */
