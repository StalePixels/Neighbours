; sp.py asset: src/view/logo.zx7
; symbol: logo_zx7
; Written by sp.py asset add --no-size. Remove it with: sp.py asset remove logo_zx7 view
; logo_zx7 is the first byte of src/view/logo.zx7. No length is stored after the data.

SECTION BANK_17

PUBLIC _logo_zx7

_logo_zx7:
    BINARY "logo.zx7"
