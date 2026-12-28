/* The interrupt, the time, and the bytes of the original. */
#include <stdint.h>
#include <string.h>
#include <arch/zxn.h>
#include <intrinsic.h>

#include "irq/irq.h"
#include "sprite/sprite.h"
#include "game.h"

volatile uint8_t ticks;
uint8_t hz60;
uint16_t frame_long;
LOW_RAM(LOW_SPRITES) uint8_t sprite_bytes[SPRITES_MAX * 4];
LOW_RAM(LOW_LOOK) uint8_t track_look[TRACK_SIZE];
pic_t pic;
uint8_t sprite_n;
uint16_t scroll_x;
uint8_t scroll_y;
volatile uint8_t picture_ready;

static uint8_t vectors[64];

/* Below 0x6978 are the tracks of the other file. */
#define GAME_FIRST   0x6978

static uint8_t *place(uint16_t a)
{
    a -= GAME_FIRST;
    ZXN_WRITE_MMU3(DATA_GAME + (uint8_t)(a >> 13));
    return SP_PTR(WIN_B + (a & 0x1FFF));
}

uint8_t orig8(uint16_t a) { return *place(a); }

void orig_put(uint16_t a, uint8_t v) { *place(a) = v; }

void track_load(uint8_t n)
{
    uint16_t i;

    if (n < 3) {
        ZXN_WRITE_MMU3(DATA_MAPS);
        memcpy(track, SP_PTR(WIN_B) + (uint16_t)n * TRACK_SIZE, TRACK_SIZE);
        return;
    }
    for (i = 0; i != TRACK_SIZE; ++i)
        track[i] = orig8(0x6A00 + i);
}

/* Sends sprite_n sprites of 4 bytes. */
static void sprites_send(void) __naked __preserves_regs(iyl,iyh)
{
__asm
    ld bc,0x303B
    xor a,a
    out (c),a
    ld a,(_sprite_n)
    or a,a
    ret z
    ld hl,_sprite_bytes
    ld bc,0x0057
    ld e,a
sprites_next:
    ld b,4
    otir
    dec e
    jr nz,sprites_next
    ret
__endasm;
}
/* The same in C:
static void sprites_send(void)
{
    uint16_t n = sprite_n * 4;
    const uint8_t *p = sprite_bytes;

    IO_SPRITE_SLOT = 0;
    for (; n; --n)
        IO_SPRITE_ATTRIBUTE = *p++;
}
 */

static void frame(void)
{
    if (picture_ready) {
        ZXN_NEXTREGA(0x2F, (uint8_t)(scroll_x >> 8));
        ZXN_NEXTREGA(0x30, (uint8_t)scroll_x);
        ZXN_NEXTREGA(0x31, scroll_y);
        sprites_send();
        picture_ready = 0;
    }
    sound_frame();
    ++ticks;
}

void tick_wait(void)
{
    uint8_t t = ticks;

    sound_fill();
    while (t == ticks)
        intrinsic_halt();
}

void frames_wait(uint16_t n)
{
    uint8_t sixth = 5;

    for (; n; --n) {
        tick_wait();
        if (hz60 && !--sixth) {
            sixth = 5;
            tick_wait();
        }
    }
}

void sys_start(void)
{
    uint8_t *table = vectors + (0x20 - ((uint8_t)(uint16_t)vectors & 0x1F));

    /* 70908 T-states of 3.5 MHz, or 60192. */
    hz60 = sp_video_is_60hz();
    frame_long = hz60 ? 220 : 259;
    sound_start();
    sp_spr_transparency_set(PIC_TRANSPARENT);
    /* The glass of the large TV: 176 x 128 pixels from 64, 16. */
    sp_spr_clip_set(64, 239, 16, 143);
    sp_irq_im2_on(table, frame);
}
