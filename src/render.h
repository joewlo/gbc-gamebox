#ifndef RENDER_H
#define RENDER_H

#include <stdint.h>

#define RENDER_BANK 1

void render_init_screen(uint8_t state);
void render_frame(void);

#endif /* RENDER_H */
