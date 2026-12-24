; =============================================================================
; JOE'S GAMEBOX 6-IN-1 — Unified Direct Hardware STAT (0x0048) Interrupt Router
;   active_app == 0 : Joe's Gamebox (STAT disabled; safe immediate reti)
;   active_app == 1 : Dirt Rally 60 (fast direct call -> _r60_stat_isr_asm)
;   active_app == 2 : Bad Blood     (direct tail-jump -> _bb_raster_stat_isr)
; =============================================================================
        .module master_isr

        .globl _master_stat_isr
        .globl _active_app
        .globl _r60_stat_isr_asm
        .globl _bb_raster_stat_isr

        .area _CODE

_master_stat_isr::
        push af
        ld   a, (_active_app)
        cp   #2
        jr   z, .dispatch_bb
        cp   #1
        jr   z, .dispatch_r60
        pop  af
        reti

.dispatch_bb:
        pop  af
        jp   _bb_raster_stat_isr

.dispatch_r60:
        push bc
        push de
        push hl
        call _r60_stat_isr_asm
        pop  hl
        pop  de
        pop  bc
        pop  af
        reti
