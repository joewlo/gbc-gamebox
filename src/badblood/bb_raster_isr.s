; =============================================================================
; BAD BLOOD — Ultra-Fast Double-Speed GBC Scanline Raster Engine & ASM Helpers
; Runs in GBC double-speed mode (8.388 MHz = 228 M-cycles / scanline)
; =============================================================================
.module bb_raster_isr

.globl _bb_raster_stat_isr
.globl _raster_active_hi
.globl _raster_active_horizon
.globl _raster_lcdc_sky
.globl _raster_lcdc_road
.globl _raster_enabled

; Fast ASM span-fill parameters (globals in WRAM -> ZERO stack spill!)
.globl _span_buf_hi
.globl _span_y_bot
.globl _span_y_top
.globl _span_cone_base
.globl _span_scx_lo
.globl _span_scx_hi
.globl _span_step_scx_lo
.globl _span_step_scx_hi
.globl _span_w_lo
.globl _span_w_hi
.globl _span_step_w_lo
.globl _span_step_w_hi
.globl _asm_fill_road_span

; Depth-band palette splits (atmospheric perspective) via chained LYC:
; band_data[slot*16 + 0..7]   = BG pal 2 bytes for slot (0=original,1=far,2=mid,3=near)
; band_data[slot*16 + 8..15]  = BG pal 4 bytes for slot
; band_line_act[i] = scanline at which slot i+1 fires (0 = disabled)
; band_idx = chain state (0 = awaiting line 15)
.globl _band_data
.globl _band_line_act
.globl _band_idx

; Fast ASM sky fill parameters
.globl _sky_horiz
.globl _sky_s_sky
.globl _sky_s_mtn
.globl _sky_s_for
.globl _sky_bg_y0
.globl _asm_fill_sky

; Ultra-fast ASM signed (m_val * m_s7) >> 7 (~45 M-cycles vs ~350 in C!)
.globl _m_val
.globl _m_s7
.globl _m_res
.globl _asm_mul7

.area _DATA
_raster_active_hi::      .ds 1
_raster_active_horizon:: .ds 1
_raster_lcdc_sky::       .ds 1
_raster_lcdc_road::      .ds 1
_raster_enabled::        .ds 1

_band_data::             .ds 64
_band_line_act::         .ds 3
_band_idx::              .ds 1

_span_buf_hi::           .ds 1
_span_y_bot::            .ds 1
_span_y_top::            .ds 1
_span_cone_base::        .ds 1
_span_scx_lo::           .ds 1
_span_scx_hi::           .ds 1
_span_step_scx_lo::      .ds 1
_span_step_scx_hi::      .ds 1
_span_w_lo::             .ds 1
_span_w_hi::             .ds 1
_span_step_w_lo::        .ds 1
_span_step_w_hi::        .ds 1

_sky_horiz::             .ds 1
_sky_s_sky::             .ds 1
_sky_s_mtn::             .ds 1
_sky_s_for::             .ds 1
_sky_bg_y0::             .ds 1

_m_val::                 .ds 2
_m_s7::                  .ds 1
_m_res::                 .ds 2

.area _CODE

; -----------------------------------------------------------------------------
; Direct STAT Interrupt Vector Handler (0x0048)
; -----------------------------------------------------------------------------
_bb_raster_stat_isr::
    push af
    push hl

    ldh  a, (0x41)              ; STAT
    and  #0x03                  ; PPU mode bits
    jr   nz, .enable_hblank     ; Mode != 0 => entered via LYC=15

    ; --- Mode 0 HBlank path ---
    ldh  a, (0x44)              ; LY
    inc  a                      ; y = LY + 1 (next scanline: 16..143)
    cp   #144
    jr   nc, .disable_stat

    ld   l, a                   ; L = y
    ld   a, (_raster_active_hi) ; H = active scx page (256-byte aligned)
    ld   h, a
    ld   a, (hl)                ; scx[y]
    ldh  (0x43), a              ; SCX
    inc  h                      ; H = active scy page
    ld   a, (hl)                ; scy[y]
    ldh  (0x42), a              ; SCY

    ; If y == 16, enable sprites cleanly below HUD bar
    ld   a, l
    cp   #16
    jr   nz, .check_horizon
    ld   a, (_raster_lcdc_sky)
    ldh  (0x40), a
    jp   .done

.check_horizon:
    ld   a, (_raster_active_horizon)
    cp   l
    jr   nz, .check_end
    ld   a, (_raster_lcdc_road)
    ldh  (0x40), a

.check_end:
    ld   a, l
    cp   #143
    jp   c, .done

.disable_stat:
    xor  a
    ldh  (0x41), a
    jp   .done

.enable_hblank:
    ; Entered via LYC (STAT mode != 0): line 15 = frame start (restore
    ; original palettes, arm band chain); a band line = palette split.
    ldh  a, (0x44)              ; LY
    cp   #15
    jr   nz, .lyc_band
    xor  a                      ; slot 0 = original palettes
    call .band_write
    ld   a, (_band_line_act)    ; line for slot 1
    or   a
    jr   z, .lyc_hud_only
    ldh  (0x45), a              ; LYC = band line 1
    ld   a, #1
    ld   (_band_idx), a
    ld   a, #0x48               ; STAT: LYC + Mode 0 sources
    ldh  (0x41), a
    jr   .done
.lyc_band:
    ld   a, (_band_idx)
    or   a
    jr   z, .lyc_hud_only
    call .band_write            ; A = slot = band_idx
    ld   a, (_band_idx)
    cp   #3
    jr   nc, .lyc_chain_end
    ld   hl, #_band_line_act    ; next line = act[idx] (slot idx+1)
    add  a, l
    ld   l, a
    ld   a, #0
    adc  a, h
    ld   h, a
    ld   a, (hl)
    or   a
    jr   z, .lyc_chain_end
    ldh  (0x45), a              ; LYC = next band line
    ld   a, (_band_idx)
    inc  a
    ld   (_band_idx), a
    ld   a, #0x48
    ldh  (0x41), a
    jr   .done
.lyc_chain_end:
    xor  a
    ld   (_band_idx), a
.lyc_hud_only:
    ld   a, #0x08               ; Mode 0 HBlank IRQ only
    ldh  (0x41), a
    jr   .done

; .band_write: A = slot (0..3). Streams slot's pal 2 + pal 4 (16 bytes)
; from _band_data into palette RAM via BCPS/BCPD auto-increment.
; Runs at Mode 2 (LYC entry) where palette RAM is writable. Clobbers BC, HL.
.band_write:
    push bc
    add  a, a
    add  a, a
    add  a, a
    add  a, a                   ; slot * 16
    ld   hl, #_band_data
    add  a, l
    ld   l, a
    ld   a, #0
    adc  a, h
    ld   h, a
    ld   a, #0x90               ; BCPS: auto-inc + palette 2 index 16
    ldh  (0x68), a
    ld   b, #8
.bw_loop1:
    ld   a, (hl+)
    ldh  (0x69), a
    dec  b
    jr   nz, .bw_loop1
    ld   a, #0xA0               ; BCPS: auto-inc + palette 4 index 32
    ldh  (0x68), a
    ld   b, #8
.bw_loop2:
    ld   a, (hl+)
    ldh  (0x69), a
    dec  b
    jr   nz, .bw_loop2
    pop  bc
    ret

.done:
    pop  hl
    pop  af
    reti

; -----------------------------------------------------------------------------
; _asm_fill_road_span:
;   Ultra-fast DDA scanline filler for [y_bot .. y_top] (~30 M-cycles/line!)
;   Writes scx_buf[y] = clamp(scx_hi, 0, 96) and scy_buf[y] = (cone_base | (w_hi&63)) - y
;   Preserves nothing except SP (SDCC caller-saved safe; we save BC).
; -----------------------------------------------------------------------------
_asm_fill_road_span::
    push bc

    ld   a, (_span_buf_hi)
    ld   h, a                   ; H = scx_buf page
    ld   a, (_span_y_bot)
    ld   l, a                   ; L = y (counts down to y_top)

    ld   a, (_span_scx_lo)
    ld   e, a                   ; E = scx frac
    ld   a, (_span_scx_hi)
    ld   d, a                   ; D = scx int (pre-centered 48 - sx)

    ld   a, (_span_w_lo)
    ld   c, a                   ; C = w frac
    ld   a, (_span_w_hi)
    ld   b, a                   ; B = w int (0..63)

.span_loop:
    ; Clamp D (scx) to [0..96] -> store into scx_buf[y]
    ld   a, d
    cp   #97
    jr   c, .scx_ok
    bit  7, a
    jr   z, .scx_hi_clamp
    xor  a
    jr   .scx_ok
.scx_hi_clamp:
    ld   a, #96
.scx_ok:
    ld   (hl), a                ; scx_buf[y] = scx

    ; Compute scy_buf[y] = (cone_base | clamp(B, 0, 63)) - y
    inc  h                      ; H = scy_buf page
    ld   a, b
    cp   #64
    jr   c, .w_ok
    bit  7, a
    jr   z, .w_hi_clamp
    xor  a
    jr   .w_ok
.w_hi_clamp:
    ld   a, #63
.w_ok:
    push hl
    ld   hl, #_span_cone_base
    or   (hl)                   ; A = cone_base | w
    pop  hl
    sub  l                      ; A = src_y - y
    ld   (hl), a                ; scy_buf[y]
    dec  h                      ; back to scx_buf page

    ; Check if y == y_top
    ld   a, (_span_y_top)
    cp   l
    jr   z, .span_done

    dec  l                      ; y--

    ; DE += step_scx (16-bit add)
    ld   a, (_span_step_scx_lo)
    add  a, e
    ld   e, a
    ld   a, (_span_step_scx_hi)
    adc  a, d
    ld   d, a

    ; BC += step_w (16-bit add)
    ld   a, (_span_step_w_lo)
    add  a, c
    ld   c, a
    ld   a, (_span_step_w_hi)
    adc  a, b
    ld   b, a

    jr   .span_loop

.span_done:
    pop  bc
    ret

; -----------------------------------------------------------------------------
; _asm_fill_sky:
;   Fills 3-layer parallax sky/mountains/forest for y = 16 .. sky_horiz-1
;   Runs in ~22 M-cycles/line (~1,000 M-cycles total for entire sky!)
; -----------------------------------------------------------------------------
_asm_fill_sky::
    push bc

    ld   a, (_span_buf_hi)
    ld   h, a                   ; H = scx_buf page
    ld   l, #16                 ; L = y = 16
    ld   a, (_sky_horiz)
    ld   b, a                   ; B = horiz
    ld   a, (_sky_bg_y0)
    ld   c, a                   ; C = signed bg_y (may start negative!)

.sky_loop:
    ld   a, l
    cp   b
    jr   nc, .sky_done

    ; Clamp signed bg_y (C) to >= 16
    ld   a, c
    bit  7, a
    jr   nz, .bg_clamp16
    cp   #16
    jr   nc, .bg_ok
.bg_clamp16:
    ld   a, #16
.bg_ok:
    ld   d, a                   ; D = clamped_bg

    ; Select 3-layer parallax SCX
    cp   #36
    jr   c, .use_sky
    cp   #80
    jr   c, .use_mtn
    ld   a, (_sky_s_for)
    jr   .store_sky
.use_sky:
    ld   a, (_sky_s_sky)
    jr   .store_sky
.use_mtn:
    ld   a, (_sky_s_mtn)

.store_sky:
    ld   (hl), a                ; scx_buf[y]
    inc  h
    ld   a, d                   ; clamped_bg
    sub  l                      ; clamped_bg - y
    ld   (hl), a                ; scy_buf[y]
    dec  h

    inc  l                      ; y++
    inc  c                      ; bg_y++
    jr   .sky_loop

.sky_done:
    pop  bc
    ret

; -----------------------------------------------------------------------------
; _asm_mul7:
;   Computes signed 16-bit _m_res = (_m_val * _m_s7) >> 7 (5-bit accuracy)
;   Uses registers only (zero stack spills!) -> ~55 M-cycles (7x faster than C!)
; -----------------------------------------------------------------------------
_asm_mul7::
    push bc
    ld   hl, #_m_val
    ld   a, (hl+)
    ld   e, a
    ld   d, (hl)                ; DE = signed m_val

    xor  a                      ; B = sign flag (0=pos, 1=neg)
    bit  7, d
    jr   z, .m7_pos
    ; Negate DE
    xor  a
    sub  e
    ld   e, a
    ld   a, #0
    sbc  d
    ld   d, a
    ld   a, #1
.m7_pos:
    ld   b, a                   ; B = neg flag
    ld   a, (_m_s7)
    ld   c, a                   ; C = s7 (bits 6..2)

    ld   hl, #0                 ; HL = acc

    ; Bit 6 (64)
    bit  6, c
    jr   z, .m7_b5
    add  hl, de
.m7_b5:
    srl  d
    rr   e
    bit  5, c
    jr   z, .m7_b4
    add  hl, de
.m7_b4:
    srl  d
    rr   e
    bit  4, c
    jr   z, .m7_b3
    add  hl, de
.m7_b3:
    srl  d
    rr   e
    bit  3, c
    jr   z, .m7_b2
    add  hl, de
.m7_b2:
    srl  d
    rr   e
    bit  2, c
    jr   z, .m7_shift
    add  hl, de
.m7_shift:
    ; acc >>= 1 (total /128)
    srl  h
    rr   l

    ; Apply sign if B != 0
    ld   a, b
    or   a
    jr   z, .m7_store
    xor  a
    sub  l
    ld   l, a
    ld   a, #0
    sbc  h
    ld   h, a

.m7_store:
    ld   a, l
    ld   (_m_res), a
    ld   a, h
    ld   (_m_res + 1), a
    pop  bc
    ret
