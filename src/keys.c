/* The keys. The joystick of the Next presses keys too, in one of the two Sinclair ways,
 * so it works with both choices of the menu. */
#include <stdint.h>
#include <arch/zxn.h>
#include <z80.h>

#include "game.h"

uint8_t keys[5][2];
uint8_t key_row, key_bit;

/* left, right, up, down, fire: 1, 2, 4, 3, 5, and 6, 7, 9, 8, 0 */
static const uint8_t bits_low[5] = { 0x01, 0x02, 0x08, 0x04, 0x10 };
static const uint8_t bits_high[5] = { 0x10, 0x08, 0x02, 0x04, 0x01 };

static uint8_t row_read(uint8_t high) { return (uint8_t)~z80_inp((uint16_t)high << 8 | 0xFE) & 0x1F; }

void keys_set(uint8_t sinclair)
{
    uint8_t n;

    for (n = 0; n != 5; ++n) {
        keys[n][0] = sinclair ? 0xEF : 0xF7;
        keys[n][1] = sinclair ? bits_high[n] : bits_low[n];
    }
    /* Joystick 1: mode 0 has the keys 6 to 0, and mode 3 the keys 1 to 5. */
    n = ZXN_READ_REG(REG_PERIPHERAL_1) & 0x37;
    ZXN_WRITE_REG(REG_PERIPHERAL_1, sinclair ? n : n | 0xC0);
}

uint8_t keys_read(void)
{
    uint8_t n, bit = 1, k = 0;

    for (n = 0; n != 5; ++n, bit <<= 1)
        if (row_read(keys[n][0]) & keys[n][1])
            k |= bit;
    return k;
}

#define LETTERS  0xFB4E             /* the character of bit 0 of the first row */

uint8_t key_down(void)
{
    uint8_t n, k, mask, row = 0xFE;
    uint16_t letter = LETTERS;

    for (n = 8; n; --n) {
        k = row_read(row);
        if (k) {
            mask = 1;
            while (!(k & mask)) {
                mask <<= 1;
                --letter;
            }
            key_row = row;
            key_bit = mask;
            return orig8(letter);
        }
        letter += 5;
        row = row << 1 | 1;
    }
    return 0;
}

uint8_t key_wait(void)
{
    uint8_t c;

    while (key_down())
        tick_wait();
    while (!(c = key_down()))
        tick_wait();
    return c;
}
