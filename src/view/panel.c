/* What changes around the large TV: the score, the faces, the place, the lap, and the
 * logo, which gets dark from the right as the energy goes. */
#include <stdint.h>
#include <arch/zxn.h>

#include "view/view.h"

extern uint8_t best[3];

BANK_ARRAY(uint8_t, seen_score, 3);
BANK_ARRAY(uint8_t, seen_best, 3);
BANK_ARRAY(uint8_t, seen_faces, 3);
static uint8_t seen_position, seen_laps, seen_energy;

#define LOGO_X    56
#define LOGO_Y    152
#define LOGO_H    40

static void number_put(const uint8_t *now, uint8_t *seen, uint8_t x)
{
    uint8_t n;

    for (n = 0; n != 3; ++n, x += 16) {
        if (now[n] == seen[n])
            continue;
        seen[n] = now[n];
        char_put('0' + (now[n] >> 4), x, 0, HUE_GOLD, HUE_BAR);
        char_put('0' + (now[n] & 15), x + 8, 0, HUE_GOLD, HUE_BAR);
    }
}

static void face_put(uint8_t n, uint8_t who)
{
    uint8_t h, w, y = 16 + n * 48;
    const uint8_t *q;
    uint8_t *p;

    pic_get(PIC_FACE_FACE0 + who, &pic);
    ZXN_WRITE_MMU3(pic.page);
    q = SP_PTR(WIN_B + pic.off);
    for (h = 32; h; --h, ++y)
        for (p = line_at(8, y), w = 40; w; --w)
            *p++ = *q++;
}

/* A number on the map. */
static void digit_put(uint8_t n, uint8_t x, uint8_t y)
{
    char_put('0' + n, x, y, HUE_WHITE, HUE_BLACK);
}

static void energy_put(void)
{
    uint8_t x, y;

    while (seen_energy != energy) {
        x = seen_energy > energy ? --seen_energy : seen_energy++;
        for (y = LOGO_Y; y != LOGO_Y + LOGO_H; ++y)
            *line_at(LOGO_X + x, y) ^= HUE_LOGO_GONE;
    }
}

void *panel_draw(void)
{
    uint8_t n;

    number_put(score, seen_score, 40);
    number_put(best, seen_best, 200);
    for (n = 0; n != 3; ++n)
        if (faces[n] != seen_faces[n]) {
            seen_faces[n] = faces[n];
            face_put(n, faces[n]);
        }
    if (position != seen_position) {
        seen_position = position;
        digit_put(position, 43, 162);
    }
    if (laps_left != seen_laps) {
        seen_laps = laps_left;
        digit_put(4 - laps_left, 29, 172);
    }
    energy_put();
    return 0;
}

void panel_new(void)
{
    uint8_t n;

    for (n = 0; n != 3; ++n) {
        seen_score[n] = ~score[n];
        seen_best[n] = ~best[n];
        faces[n] = FACE_NONE;
        seen_faces[n] = 255;
    }
    position = 1 + opt_rivals;
    laps_left = 3;
    energy = 192;
    seen_position = seen_laps = 255;
    seen_energy = 192;
    logo_put(LOGO_X, LOGO_Y);
}
