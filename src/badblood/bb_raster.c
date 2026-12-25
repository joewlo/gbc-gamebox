#include <gb/gb.h>
#include <gb/cgb.h>
#include <string.h>
#include "bb_raster.h"

/* 5-page pool guarantees 4 consecutive 256-byte page-aligned scanline buffers */
static uint8_t bb_raster_pool[1280];
static uint8_t buf0_hi;
static uint8_t buf1_hi;
static uint8_t back_idx;

static volatile uint8_t ready_hi;
static volatile uint8_t ready_horizon;
static volatile uint8_t swap_pending;

volatile uint8_t vbl_tick = 0;
volatile uint8_t bb_frame_counter = 0;
static volatile uint8_t vbl_prev_joy = 0;
static volatile uint8_t vbl_pressed_latch = 0;

/* Depth-band palette split lines (LYC chain in bb_raster_isr.s) */
extern uint8_t band_line_act[3];
extern uint8_t band_idx;
static volatile uint8_t band_line_pend[3];

void bb_raster_set_band_lines(uint8_t l1, uint8_t l2, uint8_t l3) {
    band_line_pend[0] = l1;
    band_line_pend[1] = l2;
    band_line_pend[2] = l3;
}

void bb_vbl_isr(void) {
    vbl_tick = 1;
    bb_frame_counter++;

    uint8_t j = joypad();
    vbl_pressed_latch |= (uint8_t)(j & (uint8_t)~vbl_prev_joy);
    vbl_prev_joy = j;

    if (raster_enabled) {
        if (swap_pending) {
            raster_active_hi = ready_hi;
            raster_active_horizon = ready_horizon;
            swap_pending = 0;
        }
        band_line_act[0] = band_line_pend[0];
        band_line_act[1] = band_line_pend[1];
        band_line_act[2] = band_line_pend[2];
        band_idx = 0;
        SCX_REG = 0;
        SCY_REG = 0;
        LCDC_REG = RASTER_LCDC_HUD;
        LYC_REG = 15;
        STAT_REG = 0x40;
        IF_REG &= (uint8_t)~0x02;
    } else {
        STAT_REG = 0x00;
    }
}

void bb_raster_init(void) {
    uint16_t base = ((uint16_t)bb_raster_pool + 255U) & 0xFF00U;
    buf0_hi = (uint8_t)(base >> 8);
    buf1_hi = (uint8_t)(buf0_hi + 2U);

    memset((void *)base, 0, 1024);

    back_idx = 1;
    raster_active_hi = buf0_hi;
    raster_active_horizon = 64;
    raster_lcdc_sky  = RASTER_LCDC_SKY;
    raster_lcdc_road = RASTER_LCDC_ROAD;
    raster_enabled   = 0;
    swap_pending     = 0;
    ready_hi         = buf0_hi;
    ready_horizon    = 64;
    vbl_prev_joy     = joypad();
    vbl_pressed_latch = 0;

    disable_interrupts();
    STAT_REG = 0x00;
    IF_REG &= (uint8_t)~0x02;
    set_interrupts(VBL_IFLAG | LCD_IFLAG);
    enable_interrupts();
}

void bb_raster_enable(uint8_t on) {
    disable_interrupts();
    raster_enabled = on;
    if (!on) {
        STAT_REG = 0x00;
        SCX_REG = 0;
        SCY_REG = 0;
    } else {
        LYC_REG = 15;
        STAT_REG = 0x40;
    }
    IF_REG &= (uint8_t)~0x02;
    enable_interrupts();
}

uint8_t *bb_raster_back_scx(void) {
    uint8_t hi = (back_idx == 0) ? buf0_hi : buf1_hi;
    return (uint8_t *)((uint16_t)hi << 8);
}

uint8_t *bb_raster_back_scy(void) {
    uint8_t hi = (back_idx == 0) ? (uint8_t)(buf0_hi + 1U) : (uint8_t)(buf1_hi + 1U);
    return (uint8_t *)((uint16_t)hi << 8);
}

void bb_raster_commit(uint8_t horizon_y) {
    uint8_t hi = (back_idx == 0) ? buf0_hi : buf1_hi;
    disable_interrupts();
    ready_hi = hi;
    ready_horizon = horizon_y;
    swap_pending = 1;
    enable_interrupts();
    back_idx ^= 1;
}

void bb_wait_vbl(void) {
    if (!(LCDC_REG & LCDCF_ON)) return;
    vbl_tick = 0;
    while (!vbl_tick) {
        __asm__("halt");
    }
}

uint8_t bb_input_consume_pressed(void) {
    uint8_t p;
    disable_interrupts();
    p = vbl_pressed_latch;
    vbl_pressed_latch = 0;
    enable_interrupts();
    return p;
}

void bb_input_reset_latch(void) {
    disable_interrupts();
    vbl_prev_joy = joypad();
    vbl_pressed_latch = 0;
    enable_interrupts();
}

void bb_vram_copy(uint8_t bank, uint16_t dst_addr, const uint8_t *src, uint16_t len) {
    uint8_t *dst = (uint8_t *)dst_addr;
    VBK_REG = bank;
    while (len--) {
        *dst++ = *src++;
    }
    VBK_REG = 0;
}
