#ifndef APP_ROUTER_H
#define APP_ROUTER_H

#include <stdint.h>
#include <gb/gb.h>

#define APP_GAMEBOX  0
#define APP_RALLY    1
#define APP_BADBLOOD 2

extern volatile uint8_t active_app;
extern uint8_t          launch_request;

/* Direct hardware STAT vector router (0x0048) in src/master_isr.s */
extern void master_stat_isr(void);

/* Sub-app VBlank hooks (called from single master VBL ISR in Bank 0) */
extern void r60_vbl_isr(void);
extern void bb_vbl_isr(void);

/* Sub-app entry points (return cleanly when player presses B on their title screen) */
extern void r60_run_app(void);
extern void bb_main_run(void) BANKED;

#endif /* APP_ROUTER_H */
