/* Characters and boxes on Layer 2. The font and the texts are the original's: they are
 * read from the player's file. */
#include <stdint.h>
#include <arch/zxn.h>

#include "view/view.h"

#define FONT       0xBE98           /* character c is 8 bytes from FONT + 8c */
#define L2_PAGE(y) (SPO_PAGE_L2 + ((y) >> 5))

uint8_t *line_at(uint8_t x, uint8_t y)
{
    ZXN_WRITE_MMU2(L2_PAGE(y));
    return SP_PTR(WIN_A + ((uint16_t)(y & 31) << 8 | x));
}

void box_put(uint8_t x, uint8_t y, uint8_t w, uint8_t h, uint8_t c)
{
    uint8_t n;
    uint8_t *p;

    for (; h; --h, ++y)
        for (p = line_at(x, y), n = w; n; --n)
            *p++ = c;
}

BANK_ARRAY(uint8_t, shape, 8);

static void shape_read(uint8_t c)
{
    uint8_t n;
    uint16_t at = FONT + ((uint16_t)c << 3);

    for (n = 0; n != 8; ++n)
        shape[n] = orig8(at++);
}

static void row_put(uint8_t bits, uint8_t x, uint8_t y, uint8_t ink, uint8_t ground)
{
    uint8_t n;
    uint8_t *p = line_at(x, y);

    for (n = 8; n; --n, ++p, bits <<= 1)
        if (bits & 0x80)
            *p = ink;
        else if (ground != PIC_TRANSPARENT)
            *p = ground;
}

void char_put(uint8_t c, uint8_t x, uint8_t y, uint8_t ink, uint8_t ground)
{
    uint8_t n;

    shape_read(c);
    for (n = 0; n != 8; ++n)
        row_put(shape[n], x, y + n, ink, ground);
}

/* ---- the strings of the original ----
 * First the place on the screen and that of its colours, 2 bytes each. Then parts: a
 * number n below 128 and n + 1 characters, or n above 128 and a character that comes
 * 257 - n times, or 128, n: the parts up to the next 128 come n times. 128, 128 is the
 * end. A character is 16 pixels high, and a space leaves what is there. */
static uint8_t cell_x, cell_y;

static void char_next(uint8_t c)
{
    uint8_t n;

    if (c != ' ') {
        shape_read(c);
        for (n = 0; n != 8; ++n) {
            row_put(shape[n], cell_x, cell_y + n * 2, HUE_TEXT + n, HUE_BLACK);
            row_put(shape[n], cell_x, cell_y + n * 2 + 1, HUE_TEXT + n, HUE_BLACK);
        }
    }
    cell_x += 8;
    if (!cell_x)
        cell_y += 8;
}

void *text_put(void *at_)
{
    uint16_t at = (uint16_t)at_, mark = 0;
    uint8_t n, c, left = 0;

    c = orig8(at);
    n = orig8(at + 1);
    cell_x = c << 3;
    cell_y = (n & 0x18) << 3 | (c & 0xE0) >> 2;
    at += 4;
    for (;;) {
        n = orig8(at++);
        if (n == 128) {
            c = orig8(at);
            if (c == 128)
                return 0;
            if (!left) {
                left = c;
                mark = ++at;
            } else if (--left)
                at = mark;
        } else if (n < 128)
            for (++n; n; --n)
                char_next(orig8(at++));
        else {
            c = orig8(at++);
            for (n = (uint8_t)(1 - n); n; --n)
                char_next(c);
        }
    }
}

void *text_window(void)
{
    box_put(GLASS_X, GLASS_Y, GLASS_W, GLASS_H, PIC_TRANSPARENT);
    return 0;
}
