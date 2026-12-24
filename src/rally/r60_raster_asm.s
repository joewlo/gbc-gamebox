; ============================================================================
; DIRT RALLY 60 — FIRST-PERSON COCKPIT HBLANK RASTER & 32-BAND ROAD ENGINE
; ============================================================================
        .module r60_raster_asm

        .area _BSS
_r60_tmp_lo:      .ds 1
_r60_tmp_hi:      .ds 1

_r60_br_horizon::   .ds 1
_r60_br_bands::     .ds 1
_r60_br_z_scroll::  .ds 1
_r60_br_shake_y::   .ds 1
_r60_br_curve_lo::  .ds 1
_r60_br_curve_hi::  .ds 1
_r60_br_cstep_lo::  .ds 1
_r60_br_cstep_hi::  .ds 1
_r60_br_cacc_lo::   .ds 1
_r60_br_cacc_hi::   .ds 1

_r60_br_dx_lo:      .ds 1
_r60_br_dx_hi:      .ds 1
_r60_br_xc_lo:      .ds 1
_r60_br_xc_hi:      .ds 1
_r60_br_ly:         .ds 1
_r60_br_tex_y:      .ds 1
_r60_br_idx:        .ds 1
_r60_br_coff:       .ds 1
_r60_br_caroff:     .ds 1

        .area _CODE

        .globl _r60_raster_active
        .globl _r60_cockpit_wy
        .globl _r60_raster_scx
        .globl _r60_raster_scy
        .globl _r60_raster_copper
        .globl _r60_wram_hood_pal
        .globl _r60_wram_dash_pal
        .globl _r60_road_center_x
        .globl _r60_wram_road_z

; ----------------------------------------------------------------------------
; void r60_stat_isr_asm(void)
; Called directly from _master_stat_isr (0x0048) with AF/BC/DE/HL saved!
; ----------------------------------------------------------------------------
_r60_stat_isr_asm::
        ld      a, (_r60_raster_active)
        or      a
        ret     z

        ldh     a, (0x45)           ; A = LYC_REG (target ly - 1)
        inc     a                   ; A = target scanline ly
        cp      #144
        ret     nc

        ld      e, a                ; E = ly
        ld      d, #0

        ; Check if we reached the First-Person Hardware Window Cockpit (ly >= cockpit_wy)!
        ld      a, (_r60_cockpit_wy)
        ld      h, a
        ld      a, e
        cp      h
        jr      nc, .r60_cockpit_split

        ld      hl, #_r60_raster_scx
        add     hl, de
        ld      b, (hl)             ; B = SCX
        ld      hl, #_r60_raster_scy
        add     hl, de
        ld      c, (hl)             ; C = SCY

        ; Sky bands (ly < _r60_br_horizon): update SCX, SCY + Copper Sky BGP 0[0]
        ld      a, (_r60_br_horizon)
        ld      h, a
        ld      a, e
        cp      h
        jr      nc, .r60_road_band

        ld      hl, #_r60_raster_copper
        add     hl, de
        add     hl, de
        ld      a, (hl+)
        ld      (_r60_tmp_lo), a
        ld      a, (hl)
        ld      (_r60_tmp_hi), a

1$:
        ldh     a, (0x41)
        and     #3
        jr      nz, 1$

        ld      a, b
        ldh     (0x43), a
        ld      a, c
        ldh     (0x42), a
        ld      a, #0x80
        ldh     (0x68), a
        ld      a, (_r60_tmp_lo)
        ldh     (0x69), a
        ld      a, (_r60_tmp_hi)
        ldh     (0x69), a

        ld      a, (_r60_br_horizon)
        dec     a
        ld      h, a
        ld      a, e
        add     a, #3
        cp      h
        jr      c, 4$
        ld      a, h
4$:
        ldh     (0x45), a
        ret

.r60_road_band:
2$:
        ldh     a, (0x41)
        and     #3
        jr      nz, 2$

        ld      a, b
        ldh     (0x43), a
        ld      a, c
        ldh     (0x42), a

        ld      a, (_r60_br_horizon)
        add     a, #10
        ld      h, a
        ld      a, e
        cp      h
        jr      nc, .r60_road_4px
        inc     a
        jr      .r60_chk_cockpit
.r60_road_4px:
        add     a, #3
.r60_chk_cockpit:
        ld      b, a
        ld      a, (_r60_cockpit_wy)
        dec     a
        cp      b
        jr      c, .r60_use_cockpit
        ld      a, b
.r60_use_cockpit:
        ldh     (0x45), a
        ret

.r60_cockpit_split:
3$:
        ldh     a, (0x41)
        and     #3
        jr      nz, 3$

        ; Swap BGP 4 (Dash)
        ld      a, #0xA0
        ldh     (0x68), a
        ld      hl, #_r60_wram_dash_pal
        ld      a, (hl+)
        ldh     (0x69), a
        ld      a, (hl+)
        ldh     (0x69), a
        ld      a, (hl+)
        ldh     (0x69), a
        ld      a, (hl+)
        ldh     (0x69), a
        ld      a, (hl+)
        ldh     (0x69), a
        ld      a, (hl+)
        ldh     (0x69), a
        ld      a, (hl+)
        ldh     (0x69), a
        ld      a, (hl)
        ldh     (0x69), a

        ; Swap BGP 7 (Hood)
        ld      a, #0xB8
        ldh     (0x68), a
        ld      hl, #_r60_wram_hood_pal
        ld      a, (hl+)
        ldh     (0x69), a
        ld      a, (hl+)
        ldh     (0x69), a
        ld      a, (hl+)
        ldh     (0x69), a
        ld      a, (hl+)
        ldh     (0x69), a
        ld      a, (hl+)
        ldh     (0x69), a
        ld      a, (hl+)
        ldh     (0x69), a
        ld      a, (hl+)
        ldh     (0x69), a
        ld      a, (hl)
        ldh     (0x69), a

        ld      a, #7
        ldh     (0x45), a
        ret

; ----------------------------------------------------------------------------
; void r60_build_road_asm(void)
; ----------------------------------------------------------------------------
_r60_build_road_asm::
        xor     a
        ld      (_r60_br_dx_lo), a
        ld      (_r60_br_dx_hi), a
        ld      (_r60_br_xc_lo), a
        ld      (_r60_br_xc_hi), a

        ld      a, (_r60_br_bands)
        or      a
        ret     z
        dec     a
        ld      (_r60_br_idx), a
        add     a, a
        ld      b, a
        add     a, #80
        ld      (_r60_br_tex_y), a
        ld      a, (_r60_br_horizon)
        add     a, b
        ld      (_r60_br_ly), a

.r60_br_loop:
        ld      a, (_r60_br_dx_lo)
        ld      hl, #_r60_br_curve_lo
        add     a, (hl)
        ld      (_r60_br_dx_lo), a
        ld      c, a
        ld      a, (_r60_br_dx_hi)
        ld      hl, #_r60_br_curve_hi
        adc     a, (hl)
        ld      (_r60_br_dx_hi), a
        ld      b, a

        ld      a, (_r60_br_xc_lo)
        add     a, c
        ld      (_r60_br_xc_lo), a
        ld      a, (_r60_br_xc_hi)
        adc     a, b
        ld      (_r60_br_xc_hi), a

        bit     7, a
        jr      nz, .r60_c_neg
        cp      #53
        jr      c, .r60_c_ok
        ld      a, #52
        jr      .r60_c_ok
.r60_c_neg:
        cp      #204
        jr      nc, .r60_c_ok
        ld      a, #204
.r60_c_ok:
        ld      (_r60_br_coff), a

        ld      a, (_r60_br_cacc_hi)
        ld      (_r60_br_caroff), a
        ld      b, a
        ld      a, (_r60_br_cacc_lo)
        ld      hl, #_r60_br_cstep_lo
        sub     (hl)
        ld      (_r60_br_cacc_lo), a
        ld      a, (_r60_br_cacc_hi)
        ld      hl, #_r60_br_cstep_hi
        sbc     a, (hl)
        ld      (_r60_br_cacc_hi), a

        ld      a, (_r60_br_ly)
        ld      e, a
        ld      d, #0
        ld      a, (_r60_br_coff)
        ld      c, a
        ld      a, #48
        add     a, b
        sub     c
        ld      hl, #_r60_raster_scx
        add     hl, de
        ld      (hl), a

        ld      a, #80
        sub     b
        add     a, c
        cp      #161
        jr      c, .r60_rcx_ok
        cp      #208
        jr      c, .r60_rcx_hi
        xor     a
        jr      .r60_rcx_ok
.r60_rcx_hi:
        ld      a, #160
.r60_rcx_ok:
        ld      b, a
        ld      a, (_r60_br_idx)
        ld      l, a
        ld      h, #0
        push    de
        ld      de, #_r60_road_center_x
        add     hl, de
        ld      (hl), b

        ld      a, (_r60_br_idx)
        ld      l, a
        ld      h, #0
        ld      de, #_r60_wram_road_z
        add     hl, de
        ld      a, (hl)
        ld      hl, #_r60_br_z_scroll
        add     a, (hl)
        and     #16
        jr      z, .r60_ph_a
        ld      a, #72
.r60_ph_a:
        ld      hl, #_r60_br_tex_y
        add     a, (hl)
        ld      hl, #_r60_br_ly
        sub     (hl)
        ld      hl, #_r60_br_shake_y
        add     a, (hl)
        pop     de
        ld      hl, #_r60_raster_scy
        add     hl, de
        ld      (hl), a

        ld      a, (_r60_br_ly)
        sub     #2
        ld      (_r60_br_ly), a
        ld      a, (_r60_br_tex_y)
        sub     #2
        ld      (_r60_br_tex_y), a

        ld      a, (_r60_br_idx)
        or      a
        ret     z
        dec     a
        ld      (_r60_br_idx), a
        jp      .r60_br_loop
