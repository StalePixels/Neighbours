; sp.py asset: src/view/panel1.zx7
; symbol: panel1_zx7
; Written by sp.py asset add --no-size. Remove it with: sp.py asset remove panel1_zx7 view
; panel1_zx7 is the first byte of src/view/panel1.zx7. No length is stored after the data.

SECTION BANK_17

PUBLIC _panel1_zx7

_panel1_zx7:
    BINARY "panel1.zx7"
