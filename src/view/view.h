/* What the files of bank view share. */
#ifndef VIEW_H
#define VIEW_H

#include "game.h"
#include "view/inks.h"

/* view.c */
#define GLASS_X    64               /* the large TV: 176 x 128 pixels of Layer 2 */
#define GLASS_Y    16
#define GLASS_W    176
#define GLASS_H    128
void screen_fill(uint8_t c);
void logo_put(uint8_t x, uint8_t y);

/* text.c: characters and boxes on Layer 2 */
uint8_t *line_at(uint8_t x, uint8_t y);     /* in WIN_A */
void box_put(uint8_t x, uint8_t y, uint8_t w, uint8_t h, uint8_t c);
/* A character of the original's font. ground is the colour behind it, or PIC_TRANSPARENT
 * to leave what is there. */
void char_put(uint8_t c, uint8_t x, uint8_t y, uint8_t ink, uint8_t ground);

/* panel.c */
void panel_new(void);

#endif
