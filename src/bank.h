/* Where arrays go. */
#ifndef BANK_H
#define BANK_H

/* A place in page 43, which main.c maps at 0x2000 when the start-up has read all
 * files. On another computer these are plain arrays. */
#ifdef __SDCC
#define LOW_RAM(address) __at (address)
#else
#define LOW_RAM(address)
#endif
#define LOW_TRACK     0x2000        /* 1920 bytes */
#define LOW_LOOK      0x2780        /* 1920 */
#define LOW_SPRITES   0x2F00        /* 288 */
#define LOW_VOICES    0x3100        /* 772 */
#define LOW_WAVE      0x3600        /* 1024 */

/* WORKAROUND(z88dk bank-array-integer-range): the plain forms are
 *     static type name[size];
 *     static const type name[] = { ... };
 * An array in a bank makes z80asm warn "integer range" where the code takes the high
 * byte of its address. Through a pointer it does not. */
#define BANK_ARRAY(type, name, size) \
    static type name##_room[size]; \
    static type *name = name##_room

/* After  static const type name_room[] = { ... }; */
#define BANK_TABLE(type, name) static const type *name = name##_room

#endif
