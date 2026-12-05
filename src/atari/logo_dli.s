; Display list interrupt for the coloured detail header.
;
; logo.c sets the DLI bit on the last blank line above text row 0 and on
; text row 1. Above row 0 the handler switches COLPF1/COLPF2 to the logo's
; colours; at the end of row 1 it puts back the OS shadow colours. VCOUNT
; (scanline / 2) tells the two apart: 15 above row 0, 23 in row 1.

        .include "atari.inc"

        .export _logo_dli, _logo_bg, _logo_fg

.bss

_logo_bg:       .res 1
_logo_fg:       .res 1

.code

_logo_dli:
        pha
        lda     VCOUNT
        cmp     #20
        bcs     @restore
        lda     _logo_fg
        sta     WSYNC
        sta     COLPF1
        lda     _logo_bg
        sta     COLPF2
        pla
        rti
@restore:
        lda     COLOR1
        sta     WSYNC
        sta     COLPF1
        lda     COLOR2
        sta     COLPF2
        pla
        rti
