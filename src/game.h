/* What the parts of the program share: the pages, main memory, and the calls into the
 * banks. The rules are in rules/rules.h. */
#ifndef GAME_H
#define GAME_H

#include <stdint.h>
#include <arch/zxn.h>

#include "mem/mem.h"
#include "spooge.h"
#include "bank.h"
#include "rules/rules.h"

/* --- pages above 9 ----------------------------------------------------------
 *
 * 10, 11       the tilemap: its map at 0x4000, its tiles at 0x4A00
 * 18 to 23     Layer 2
 * 28, 29       SPO/OGE: where the files are on the card
 * 32, 33       bank rules (16)
 * 34, 35       bank view (17)
 * 40 to 42     SPO/OGE: pages boot and disk, and the index of the pictures
 * 43           0x2000 in play: the track, the sprites, the sound (bank.h)
 * 48 to 52     the original's GAME file from 0x6978, group game
 * 53           its file of tracks from 0x4000, group maps
 * 54 to 62     the finished pictures of group game
 * 63           spare: the mask of the logo, while it is drawn
 * 64 to 69     the room with the TVs
 * 70 to 74     the player and the rivals, cut for the sprites
 * 75           the palettes
 */
#define BANK_RULES    16
#define BANK_VIEW     17
#define PAGE_LOW      43
#define PAGE_SPARE    63
#define PAGE_ROOM     64
#define PAGE_CUT      70
#define PAGE_PALETTES 75

/* MMU2 and MMU3 are windows. A function that uses one maps it first, and nothing
 * expects to find it as it was. */
#define WIN_A         0x4000        /* MMU2 */
#define WIN_B         0x6000        /* MMU3 */

/* --- main memory: sys.c ----------------------------------------------------*/

void sys_start(void);
extern volatile uint8_t ticks;      /* frame interrupts */
extern uint8_t hz60;
extern uint16_t frame_long;         /* a video frame, in 1/256 of 1/50 second */
void tick_wait(void);               /* for the next frame interrupt */
void frames_wait(uint16_t n);       /* n frames of 1/50 second, at 60 Hz too */

/* What the next interrupt sends: the sprites, 4 bytes each, and the scroll of the
 * tilemap. Fill them, then set picture_ready. */
#define SPRITES_MAX   72
extern LOW_RAM(LOW_SPRITES) uint8_t sprite_bytes[SPRITES_MAX * 4];
extern uint8_t sprite_n;
extern uint16_t scroll_x;
extern uint8_t scroll_y;
extern volatile uint8_t picture_ready;

/* For pic_get: it cannot write to the upper half of a bank. */
extern pic_t pic;

/* The group and the light of each cell of the track, for the tilemap. */
extern LOW_RAM(LOW_LOOK) uint8_t track_look[TRACK_SIZE];

/* The original's bytes in RAM. The names, the scores and the marks of its texts change
 * there, as they do in the original. */
void orig_put(uint16_t a, uint8_t v);

/* --- main memory: keys.c ---------------------------------------------------*/

extern uint8_t keys[5][2];          /* left, right, up, down, fire: row and bit */
void keys_set(uint8_t sinclair);    /* 0: 1 to 5. 1: 6 to 0 */
uint8_t keys_read(void);            /* KEY_* of rules.h */
uint8_t key_down(void);             /* the character of the original for a key, or 0 */
uint8_t key_wait(void);             /* for a new key */
extern uint8_t key_row, key_bit;    /* that key */

/* --- main memory: sound.c --------------------------------------------------*/

void sound_start(void);
void sound_frame(void);             /* from the interrupt */
void sound_fill(void);              /* makes samples ahead: once for each frame */
void sound_note(uint8_t period, uint8_t times);  /* goes after what plays: 20 cycles, so many times */
void sound_wait(void);              /* until all is over */
void music_play(void);              /* the tune of the menu */
void music_stop(void);

/* --- bank view -------------------------------------------------------------*/

void *view_start(void);             /* once, after the pictures are in RAM */
void *view_fade(void);              /* everything goes dark, then off */
void *view_menu(void);
void *view_black(void);             /* an empty screen for texts */
void *view_room(void);              /* the room, before a race: the large TV is dark */
void *view_race(void);              /* the state of a new race */
void *view_pass(void);              /* the state is what the next pass goes to */
void *view_flip(void);              /* that pass begins to show */
void *view_make(void *part);        /* the picture `part` of 256 of the way to that state */

void *panel_draw(void);             /* what changed around the large TV */

void *text_put(void *at);           /* a string of the original, with its place */
void *text_window(void);            /* a text on the large TV goes */

#endif
