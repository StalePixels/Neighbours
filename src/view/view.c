/* The picture of a race. The tilemap has the track, behind the glass of the large TV, and
 * the hardware scrolls it. Everything that moves is on sprites. Layer 2 has the room.
 *
 * A pass of the rules takes about two frames. In that time everything goes from its last
 * place to the new one.
 */
#include <stdint.h>
#include <string.h>
#include <arch/zxn.h>
#include <compress/zx7.h>
#include <intrinsic.h>

#include "dma/dma.h"
#include "palette/palette.h"
#include "sprite/sprite.h"
#include "view/view.h"

extern const uint8_t panel0_zx7[], panel1_zx7[], panel2_zx7[], logo_zx7[];

/* ---- the tiles ----
 * A tile of the original is 16 x 16 pixels: 4 of the tilemap, with 4 bits for a pixel.
 * The high half of its pixels is its group of colours. */
#define TILES        92
#define MAP          WIN_A                      /* in page 10 */
#define DEFS         (WIN_A + 0x0A00)
#define WIDTH        40                         /* the tilemap is a ring of 40 x 32 */

#define T_ROAD       0x08
#define T_ROOF       0x25                       /* a house has one of these */
#define T_LAWN       0x2A
#define T_SHRUB      0x3A
#define T_BUSH       0x51
#define T_FIELD      0x54

BANK_ARRAY(uint8_t, tile_group, TILES);

static void tiles_make(void)
{
    uint8_t n, part, y, x, page, v;
    uint16_t from;
    const uint8_t *q;
    uint8_t *p = SP_PTR(DEFS);

    ZXN_WRITE_MMU2(10);
    for (n = 0; n != TILES; ++n) {
        if (!(n & 31))
            pic_get(PIC_SCENERY_A + (n >> 5), &pic);
        page = pic.page;
        from = pic.off + ((uint16_t)(n & 31) << 8);
        for (part = 0; part != 4; ++part) {
            q = SP_PTR(WIN_B + from) + (part & 2 ? 128 : 0) + (part & 1 ? 8 : 0);
            for (y = 8; y; --y, q += 8)
                for (x = 4; x; --x, q += 2) {
                    /* The tiles are longer than what is left of page 10. */
                    ZXN_WRITE_MMU3(page);
                    tile_group[n] = q[0] & 0xF0;
                    v = q[0] << 4 | (q[1] & 15);
                    ZXN_WRITE_MMU3(11);
                    *p++ = v;
                }
        }
    }
}

static uint8_t noise(uint8_t x, uint8_t y)
{
    uint8_t v = x * 29 + y * 83 + (x ^ y) * 7;

    return v ^ v >> 3;
}

/* What the tilemap needs for each cell: its group, and for ground without a direction
 * also a mirror, so that no pattern shows. Each house has one of four roofs. */
static void look_make(uint8_t shrub_group)
{
    uint8_t x, y, t, i, j, house = 0;
    uint8_t *q = track_look;
    const uint8_t *p = track;

    for (y = 0; y != TRACK_H; ++y)
        for (x = 0; x != TRACK_W; ++x, ++q) {
            t = *p++;
            *q = tile_group[t];
            if (t == T_ROAD || t == T_LAWN || t == T_BUSH || t == T_FIELD)
                *q |= noise(x, y) & 0x0C;
            else if (t == T_SHRUB)
                *q = shrub_group;
        }
    for (y = 0, p = track; y != TRACK_H; ++y)
        for (x = 0; x != TRACK_W; ++x)
            if (*p++ == T_ROOF) {
                ++house;
                for (j = y < 2 ? 0 : y - 2; j != y + 6 && j != TRACK_H; ++j)
                    for (i = x < 4 ? 0 : x - 4; i != x + 4 && i != TRACK_W; ++i) {
                        q = track_look + ((uint16_t)j << 6) + i;
                        if (*q < 0x10)
                            *q |= (house & 3) << 4;
                    }
            }
}

/* w x h characters of the track, from x, y, on the ring. */
static void world_put(uint8_t x, uint8_t y, uint8_t w, uint8_t h)
{
    uint8_t n, column, first, part, look, cx, sub;
    uint8_t *p, *line;
    uint16_t cell, tile;

    ZXN_WRITE_MMU2(10);
    for (first = x; first >= WIDTH; first -= WIDTH)
        ;
    for (; h; --h, ++y) {
        if (y >= TRACK_H * 2)
            return;
        line = SP_PTR(MAP + (y & 31) * (WIDTH * 2));
        column = first;
        p = line + column * 2;
        for (n = w, cx = x; n; --n, ++cx) {
            if (cx < TRACK_W * 2) {
                cell = ((uint16_t)(y >> 1) << 6) + (cx >> 1);
                look = track_look[cell];
                sub = (y & 1) << 1 | (cx & 1);
                part = sub;
                if (look & 8)
                    part ^= 1;
                if (look & 4)
                    part ^= 2;
                tile = ((uint16_t)track[cell] << 2) + part;
                *p++ = (uint8_t)tile;
                *p++ = look | (uint8_t)(tile >> 8);
            } else
                p += 2;
            if (++column == WIDTH) {
                column = 0;
                p = line;
            }
        }
    }
}

static void cell_put(uint16_t cell)
{
    world_put((uint8_t)(cell & 63) << 1, (uint8_t)(cell >> 6) << 1, 2, 2);
}

/* ---- the sprites ----
 * 64 patterns of 16 x 16 pixels and 256 colours. The people keep theirs. A rider has 24 x
 * 24 pixels: 4 patterns, in one of 9 places, sent when the rider turns. */
#define PEOPLE       10                         /* 2 patterns each */
#define THINGS       5                          /* to take, and the 100: only the lower one */
#define RIDER_FIRST  25
#define RIDER_PLACES 9
#define RIDERS       35                         /* 8 ways and 3 falls, then 3 rivals of 8 ways */
#define NOBODY       255

BANK_ARRAY(uint8_t, square, 256);

/* 16 x 16 pixels from x, y of a picture that is w wide and 24 high. What is outside the
 * picture is transparent.
 * Limits, and no test of x + i < w for each pixel: with --max-allocs-per-node200000,
 * zsdcc adds i twice in that test, where it adds the carry with adc hl,bc. */
static void square_read(uint8_t x, uint8_t y, uint8_t w)
{
    uint8_t i, j, columns = w - x, rows = 24 - y;
    uint8_t *p = square;
    const uint8_t *q = SP_PTR(WIN_B + pic.off) + y * w + x;

    if (columns > 16)
        columns = 16;
    if (rows > 16)
        rows = 16;
    for (i = 0; i != 255; ++i)
        p[i] = PIC_TRANSPARENT;
    p[255] = PIC_TRANSPARENT;
    ZXN_WRITE_MMU3(pic.page);
    for (j = rows; j; --j) {
        for (i = 0; i != columns; ++i)
            p[i] = q[i];
        p += 16;
        q += w;
    }
}

/* 256 bytes from send_from to the pattern send_slot. The interrupt sends sprites to the
 * same ports, so it must be off. */
static const uint8_t *send_from;
static uint8_t send_slot;

static void pattern_send(void) __naked __preserves_regs(d,e,iyl,iyh)
{
__asm
    ld bc,0x303B
    ld a,(_send_slot)
    ld hl,(_send_from)
    out (c),a
    ld bc,0x005B
    otir
    ret
__endasm;
}
/* The same in C:
static void pattern_send(void)
{
    uint16_t n;
    const uint8_t *p = send_from;

    IO_SPRITE_SLOT = send_slot;
    for (n = 256; n; --n)
        IO_SPRITE_PATTERN = *p++;
}
 */

static void sprites_cut(void)
{
    uint8_t n, k;

    for (n = 0; n != PEOPLE + THINGS; ++n) {
        pic_get(PIC_PEOPLE_BOY0_0 + n, &pic);
        for (k = n < PEOPLE ? 0 : 1; k != 2; ++k) {
            square_read(0, k << 4, 16);
            send_from = square;
            send_slot = n < PEOPLE ? n * 2 + k : PEOPLE + n;
            pattern_send();
        }
    }
    for (n = 0; n != RIDERS; ++n) {
        pic_get(n < 8 ? PIC_PLAYER_UP0 + n : n < 11 ? PIC_PLAYER_FALL0 + n - 8 : PIC_RIVAL_BMX0_UP + n - 11, &pic);
        for (k = 0; k != 4; ++k) {
            square_read(k & 1 ? 16 : 0, k & 2 ? 16 : 0, 24);
            ZXN_WRITE_MMU2(PAGE_CUT + (n >> 3));
            memcpy(SP_PTR(WIN_A) + ((uint16_t)(n & 7) << 10) + ((uint16_t)k << 8), square, 256);
        }
    }
}

BANK_ARRAY(uint8_t, rider_in, RIDER_PLACES);          /* which rider is in a place */
static uint16_t places_now, places_next;        /* the places that a pass uses, as bits */

/* The first pattern of a rider. A place that shows now is not changed. */
static uint8_t rider_slot(uint8_t n)
{
    uint8_t k, slot, free = NOBODY;
    uint16_t bit = 1;

    for (k = 0, slot = RIDER_FIRST; k != RIDER_PLACES; ++k, slot += 4, bit <<= 1) {
        if (rider_in[k] == n) {
            places_next |= bit;
            return slot;
        }
        if (!((places_now | places_next) & bit))
            free = k;
    }
    if (free == NOBODY)
        for (k = 0, bit = 1; k != RIDER_PLACES; ++k, bit <<= 1)
            if (!(places_next & bit))
                free = k;
    rider_in[free] = n;
    places_next |= (uint16_t)1 << free;
    slot = RIDER_FIRST + (free << 2);
    ZXN_WRITE_MMU2(PAGE_CUT + (n >> 3));
    send_from = SP_PTR(WIN_A) + ((uint16_t)(n & 7) << 10);
    send_slot = slot;
    for (k = 4; k; --k) {
        intrinsic_di();
        pattern_send();
        intrinsic_ei();
        send_from += 256;
        ++send_slot;
    }
    return slot;
}

static uint8_t *sprite_to;

/* x, y from the corner of the glass. */
static void sprite_add(int16_t x, int16_t y, uint8_t slot)
{
    if (x <= -16 || x >= GLASS_W || y <= -16 || y >= GLASS_H || sprite_n == SPRITES_MAX)
        return;
    x += GLASS_X + 32;
    sprite_to[0] = (uint8_t)x;
    sprite_to[1] = (uint8_t)y + GLASS_Y + 32;
    sprite_to[2] = (uint8_t)(x >> 8) & 1;
    sprite_to[3] = 0x80 | slot;
    sprite_to += 4;
    ++sprite_n;
}

/* ---- what a pass shows ---- */

typedef struct {
    int16_t x, y;                   /* where it goes, in pixels of the track */
    int8_t dx, dy;                  /* the step that takes it there */
    uint8_t slot;
    uint8_t kind;                   /* RIDER, PERSON or THING */
} act_t;
#define RIDER   0
#define PERSON  1
#define THING   2

/* Two passes: the one that shows, and the one that comes next, which is made while the
 * first still shows. view_flip changes them over. */
#define ACTS_MAX   28
typedef struct {
    act_t *acts;
    uint8_t n;
    int16_t cam_x, cam_y, cam_dx, cam_dy;       /* where the view goes, and how it gets there */
    int16_t x, y, dx, dy;           /* the player */
    uint8_t slot;                   /* or NOBODY */
    uint8_t walk_at, walk_long;     /* a step of the others takes walk_long passes */
    uint8_t border;
} show_t;

BANK_ARRAY(act_t, acts_a, ACTS_MAX);
BANK_ARRAY(act_t, acts_b, ACTS_MAX);
static show_t show_a, show_b;
static show_t *now = &show_a, *next = &show_b;

static uint16_t last_cam_x, last_cam_y, last_x, last_y;
static uint8_t walk_at, walk_long;
static uint8_t have_x, have_y;      /* the first character of the track on the tilemap */

static void things_list(void)
{
    uint8_t n, k;
    const obj_t *o = objs + OBJS - 1;
    act_t *a = next->acts;

    next->n = 0;
    for (n = OBJS - OBJ_WALKERS; n; --n, --o) {
        if ((uint16_t)(o->x - cam_x + 8) >= 208 || (uint16_t)(o->y - cam_y + 12) >= 164 || !(o->x | o->y))
            continue;
        if (next->n == ACTS_MAX)
            break;
        a->x = o->x;
        a->y = o->y;
        if (o->moved) {
            a->dx = o->dx;
            a->dy = o->dy;
        } else
            a->dx = a->dy = 0;
        if (n > OBJ_RIVALS - OBJ_WALKERS) {
            a->kind = RIDER;
            a->slot = rider_slot(11 + (o->pic >> 1) + (o->dir >> 1));
        } else if (o->pic < 0x14) {
            a->kind = PERSON;
            k = o->pic + anim;
            a->slot = k;
        } else {
            a->kind = THING;
            a->slot = PEOPLE * 2 - 15 + (o->pic >> 1);
        }
        ++a;
        ++next->n;
    }
}

void *view_pass(void)
{
    uint8_t x, y;
    uint16_t to_x = cam_x + pos_x, to_y = cam_y + pos_y;

    places_next = 0;
    next->slot = hidden ? NOBODY : rider_slot(falling ? 7 + falling : facing >> 3);
    next->cam_x = cam_x;
    next->cam_y = cam_y;
    next->cam_dx = cam_x - last_cam_x;
    next->cam_dy = cam_y - last_cam_y;
    next->x = to_x;
    next->y = to_y;
    next->dx = to_x - last_x;
    next->dy = to_y - last_y;
    last_cam_x = cam_x;
    last_cam_y = cam_y;
    last_x = to_x;
    last_y = to_y;
    if (did & DID_WALK) {
        walk_at = 0;
        walk_long = walk_wait;
    } else if (walk_at + 1 < walk_long)
        ++walk_at;
    next->walk_at = walk_at;
    next->walk_long = walk_long;
    next->border = hit_now ? hit_count & 7 : 0;
    things_list();

    /* What comes into the view. The tilemap is larger, so it does not show yet. */
    x = (uint8_t)((cam_x + 16) >> 3);
    y = (uint8_t)((cam_y + 16) >> 3);
    if (did & DID_LAP)
        world_put(have_x, have_y, 24, 18);
    else if (did & DID_GATE) {
        cell_put(done_at);
        cell_put(done_at + done_next);
    }
    if (x != have_x) {
        world_put(x < have_x ? x : x + 22, have_y, 1, 18);
        have_x = x;
    }
    if (y != have_y) {
        world_put(have_x, y < have_y ? y : y + 16, 24, 1);
        have_y = y;
    }
    return 0;
}

static const uint8_t borders_room[8] = { 0x00, 0x02, 0xA0, 0xA2, 0x14, 0x16, 0xB4, 0xB6 };
BANK_TABLE(uint8_t, borders);

void *view_flip(void)
{
    show_t *s = now;

    now = next;
    next = s;
    places_now = places_next;
    ZXN_NEXTREGA(REG_FALLBACK_COLOR, borders[now->border]);
    return 0;
}

/* d times part of 256. d is small. */
static int16_t part_of(int16_t d, uint16_t part)
{
    if (d < 0)
        return -(int16_t)(((uint8_t)-d * part) >> 8);
    return ((uint8_t)d * part) >> 8;
}

void *view_make(void *part_)
{
    uint16_t rest = 256 - (uint16_t)part_, walk;
    uint8_t n;
    int8_t step4, step2;
    int16_t x, y, ax, ay;
    const act_t *a = now->acts;

    while (picture_ready)
        ;
    sprite_n = 0;
    sprite_to = sprite_bytes;
    x = now->cam_x - part_of(now->cam_dx, rest) + 16;
    y = now->cam_y - part_of(now->cam_dy, rest) + 16;
    if (now->slot != NOBODY) {
        ax = now->x - part_of(now->dx, rest) - x;
        ay = now->y - part_of(now->dy, rest) - y;
        sprite_add(ax, ay, now->slot);
        sprite_add(ax + 16, ay, now->slot + 1);
        sprite_add(ax, ay + 16, now->slot + 2);
        sprite_add(ax + 16, ay + 16, now->slot + 3);
    }
    /* How much of their step is left for the others: 4 or 2 pixels in all. */
    walk = ((uint16_t)(now->walk_long - 1 - now->walk_at) << 8) + rest;
    if (now->walk_long > 1)
        walk /= now->walk_long;
    step4 = (int8_t)((walk + 32) >> 6);
    step2 = (int8_t)((walk + 64) >> 7);
    for (n = now->n; n; --n, ++a) {
        ax = a->x - x;
        ay = a->y - y;
        if (a->dx)
            ax -= a->dx < 0 ? -step4 : step4;
        if (a->dy)
            ay -= a->dy == -2 ? -step2 : a->dy < 0 ? -step4 : step4;
        if (a->kind == RIDER) {
            sprite_add(ax, ay, a->slot);
            sprite_add(ax + 16, ay, a->slot + 1);
            sprite_add(ax, ay + 16, a->slot + 2);
            sprite_add(ax + 16, ay + 16, a->slot + 3);
        } else if (a->kind == PERSON) {
            sprite_add(ax, ay, a->slot);
            sprite_add(ax, ay + 16, a->slot + 1);
        } else
            sprite_add(ax, ay + 16, a->slot);
    }
    /* The rest are off. */
    for (n = sprite_n; n != SPRITES_MAX; ++n) {
        sprite_to[3] = 0;
        sprite_to += 4;
    }
    sprite_n = SPRITES_MAX;
    /* The glass starts at 96, 48 of the tilemap's 320 x 256. */
    for (x += 320 - (GLASS_X + 32); x >= 320; x -= 320)
        ;
    scroll_x = x;
    scroll_y = (uint8_t)y - (GLASS_Y + 32);
    picture_ready = 1;
    return 0;
}

/* ---- colours ----
 * Every palette stays in RAM, 512 bytes each. */
#define PAL_LAYER2    0x10          /* NextReg 0x43: the palette to write */
#define PAL_SPRITES   0x20
#define PAL_TILES     0x30
#define AT_TILES      0
#define AT_THINGS     512
#define AT_PANEL      1024
#define AT_LOADING    1536

static uint16_t layer2_at = AT_LOADING;

/* The colours, times light of 8. */
static void palette_put(uint8_t select, uint16_t from, uint8_t light)
{
    const uint8_t *q = SP_PTR(WIN_B + from);
    uint8_t n = 0, c, low, r, g, b;

    ZXN_WRITE_MMU3(PAGE_PALETTES);
    ZXN_NEXTREGA(REG_PALETTE_CONTROL, select);
    ZXN_NEXTREG(REG_PALETTE_INDEX, 0);
    do {
        c = *q++;
        low = *q++;
        if (light != 8 && n != PIC_TRANSPARENT) {     /* that colour is how Layer 2 knows it */
            r = (c >> 5) * light >> 3;
            g = (c >> 2 & 7) * light >> 3;
            b = ((c & 3) << 1 | (low & 1)) * light >> 3;
            c = r << 5 | g << 2 | b >> 1;
            low = b & 1;
        }
        ZXN_NEXTREGA(REG_PALETTE_VALUE_16, c);
        ZXN_NEXTREGA(REG_PALETTE_VALUE_16, low);
    } while (++n);
}

static void palettes_keep(void)
{
    ZXN_WRITE_MMU3(PAGE_PALETTES);
    sp_pal_9bit_save(RPC_SELECT_LAYER_2_PALETTE_0, 0, SP_PTR(WIN_B + AT_LOADING), 0);
    ZXN_WRITE_MMU3(11);
    load_palette(SET_TILES, RPC_SELECT_LAYER_2_PALETTE_1);
    ZXN_WRITE_MMU3(PAGE_PALETTES);
    sp_pal_9bit_save(RPC_SELECT_LAYER_2_PALETTE_1, 0, SP_PTR(WIN_B + AT_TILES), 0);
    ZXN_WRITE_MMU3(11);
    load_palette(SET_THINGS, RPC_SELECT_LAYER_2_PALETTE_1);
    ZXN_WRITE_MMU3(PAGE_PALETTES);
    sp_pal_9bit_save(RPC_SELECT_LAYER_2_PALETTE_1, 0, SP_PTR(WIN_B + AT_THINGS), 0);
    ZXN_WRITE_MMU3(11);
    load_palette(SET_PANEL, RPC_SELECT_LAYER_2_PALETTE_1);
    ZXN_WRITE_MMU3(PAGE_PALETTES);
    sp_pal_9bit_save(RPC_SELECT_LAYER_2_PALETTE_1, 0, SP_PTR(WIN_B + AT_PANEL), 0);
}

/* Track 1 has a road of earth: its colour, darker, and lighter, 2 bytes each. The others
 * have the asphalt of the palette. */
static const uint8_t earth_room[6] = { 0xB1, 1, 0x8D, 0, 0xD6, 0 };
BANK_TABLE(uint8_t, earth);

static void road_put(uint8_t n)
{
    uint8_t g, k;

    if (n != 1)
        return;

    ZXN_NEXTREG(REG_PALETTE_CONTROL, PAL_TILES);
    for (g = 0; g != 10; ++g) {
        ZXN_NEXTREGA(REG_PALETTE_INDEX, g << 4);
        for (k = 0; k != 6; ++k)
            ZXN_NEXTREGA(REG_PALETTE_VALUE_16, earth[k]);
    }
}

/* ---- the screens ---- */

static void dark(void)
{
    IO_LAYER_2_CONFIG = 0;                      /* Layer 2, the tilemap and the sprites off */
    ZXN_NEXTREG(0x6B, 0);
    sp_spr_layers_set(RSLS_LAYER_PRIORITY_LSU | 0x40);
}

static void colours_put(void)
{
    layer2_at = AT_PANEL;
    palette_put(PAL_LAYER2, AT_PANEL, 8);
    palette_put(PAL_TILES, AT_TILES, 8);
    palette_put(PAL_SPRITES, AT_THINGS, 8);
}

void *view_fade(void)
{
    uint8_t n;

    for (n = 7; n != 255; --n) {
        palette_put(PAL_LAYER2, layer2_at, n);
        palette_put(PAL_TILES, AT_TILES, n);
        palette_put(PAL_SPRITES, AT_THINGS, n);
        tick_wait();
    }
    dark();
    colours_put();
    return 0;
}

void screen_fill(uint8_t c)
{
    uint8_t n;

    for (n = 0; n != 6; ++n) {
        ZXN_WRITE_MMU2(SPO_PAGE_L2 + n);
        sp_dma_fill(SP_PTR(WIN_A), 0x2000, c);
    }
}

/* Up to 16K, in this page and the one after it. */
static void part_unpack(uint8_t page, const uint8_t *from)
{
    ZXN_WRITE_MMU2(page);
    ZXN_WRITE_MMU3(page + 1);
    dzx7_standard((void *)from, SP_PTR(WIN_A));
}

/* The original packs its logo, 192 x 40, as its texts are packed. The mask is this
 * game's own. */
void logo_put(uint8_t x, uint8_t y)
{
    uint8_t n, c = 0, left = 0, same = 0, bits, k, column = 0;
    uint16_t at = 0x8D14;
    uint8_t *p, *q;

    part_unpack(PAGE_SPARE, logo_zx7);
    q = SP_PTR(WIN_B);
    for (n = 0; n != 40; ++n, ++y)
        for (column = 0; column != 24; ++column) {
            if (!left) {
                k = orig8(at++);
                same = k > 128;
                left = same ? (uint8_t)(1 - k) : k + 1;
                if (same)
                    c = orig8(at++);
            }
            if (!same)
                c = orig8(at++);
            --left;
            ZXN_WRITE_MMU3(PAGE_SPARE);
            p = line_at(x + (column << 3), y);
            for (k = 8, bits = c; k; --k, bits <<= 1)
                *p++ = *q++ ^ (bits & 0x80 ? 0xFF : 0);
        }
}

static void clip_set(uint8_t x1, uint8_t x2, uint8_t y1, uint8_t y2)
{
    ZXN_NEXTREG(0x1C, 0x08);
    ZXN_NEXTREGA(0x1B, x1);                     /* in 2 pixels */
    ZXN_NEXTREGA(0x1B, x2);
    ZXN_NEXTREGA(0x1B, y1);
    ZXN_NEXTREGA(0x1B, y2);
}

#define TILEMAP_ON   0x82                       /* 40 x 32, 512 tiles */

void *view_menu(void)
{
    view_fade();
    track_load(0);
    look_make(0x50);
    world_put(0, 0, 32, 24);
    clip_set(16, 143, 32, 223);
    ZXN_NEXTREG(0x2F, 1);                       /* -32 of 320, -32 of 256 */
    ZXN_NEXTREG(0x30, 0x20);
    ZXN_NEXTREG(0x31, 0xE0);
    screen_fill(PIC_TRANSPARENT);
    logo_put(32, 8);
    ZXN_NEXTREG(0x6B, TILEMAP_ON);
    IO_LAYER_2_CONFIG = IL2C_SHOW_LAYER_2;
    return 0;
}

void *view_black(void)
{
    screen_fill(HUE_BLACK);
    IO_LAYER_2_CONFIG = IL2C_SHOW_LAYER_2;
    return 0;
}

void *view_room(void)
{
    uint8_t n;

    for (n = 0; n != 6; ++n) {
        ZXN_WRITE_MMU2(SPO_PAGE_L2 + n);
        ZXN_WRITE_MMU3(PAGE_ROOM + n);
        sp_dma_copy(SP_PTR(WIN_B), SP_PTR(WIN_A), 0x2000);
    }
    panel_new();
    IO_LAYER_2_CONFIG = IL2C_SHOW_LAYER_2;
    return 0;
}

void *view_race(void)
{
    uint8_t n;

    road_put(level >> 1);
    look_make(level >> 1 == 1 ? 0x90 : 0x50);
    for (n = 0; n != RIDER_PLACES; ++n)
        rider_in[n] = NOBODY;
    places_now = 0;
    last_cam_x = cam_x;
    last_cam_y = cam_y;
    last_x = cam_x + pos_x;
    last_y = cam_y + pos_y;
    walk_at = 0;
    walk_long = 1;
    have_x = (uint8_t)((cam_x + 16) >> 3);
    have_y = (uint8_t)((cam_y + 16) >> 3);
    did = DID_LAP;                              /* all of the view is new */
    clip_set(48, 135, 48, 175);
    view_pass();
    view_flip();
    view_make((void *)256);
    while (picture_ready)
        intrinsic_halt();
    ZXN_NEXTREG(0x6B, TILEMAP_ON);
    sp_spr_layers_set(RSLS_SPRITES_VISIBLE | RSLS_LAYER_PRIORITY_LSU | 0x40);
    return 0;
}

void *view_start(void)
{
    show_a.acts = acts_a;
    show_b.acts = acts_b;
    palettes_keep();
    part_unpack(PAGE_ROOM, panel0_zx7);
    part_unpack(PAGE_ROOM + 2, panel1_zx7);
    part_unpack(PAGE_ROOM + 4, panel2_zx7);
    sprites_cut();
    tiles_make();
    /* The tilemap: the map at 0x4000, the tiles at 0x4A00, no ULA. */
    ZXN_NEXTREG(0x68, 0x80);
    ZXN_NEXTREG(0x6E, 0x00);
    ZXN_NEXTREG(0x6F, 0x0A);
    ZXN_NEXTREG(0x4C, 3);                       /* the free colour of each group */
    ZXN_NEXTREG(REG_FALLBACK_COLOR, 0);
    return 0;
}
