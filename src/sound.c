/* The sound. The original has only the speaker of the Spectrum.
 *
 * A note in a race is 20 cycles. Half a cycle takes 13 T-states for each unit of its
 * period, and some more. The notes become samples, one for each video line, and the
 * copper writes one to the DAC at each line. wave is a ring: sound_fill writes at
 * wave_in, the interrupt reads at wave_out.
 *
 * The tune of the menu has two voices, and the original changes the speaker for both in
 * turn. Here each voice has a channel of the AY. The interrupt keeps its time.
 */
#include <stdint.h>
#include <arch/zxn.h>
#include <intrinsic.h>

#include "copper/copper.h"
#include "game.h"

#define LINE_T     224                  /* T-states of the original in a line */
#define LINES      312                  /* of the copper's list */
#define REST       0x40
#define NOTE_GAP   150                  /* T-states from a note to the next */
#define WAVE       1024

LOW_RAM(LOW_WAVE) uint8_t wave[WAVE];
static volatile uint16_t wave_in, wave_out;
static uint8_t line_left = LINE_T, line_on;
static uint16_t frame_lines;
static uint8_t quiet;

/* ---- the notes ---- */

#define QUEUE  16
uint8_t queue[QUEUE][2];         /* the period, and how often */
static uint8_t queue_in, queue_out;
static uint8_t playing;
static uint16_t half, halves;           /* the note that goes on: T-states, and how many */

void sound_note(uint8_t period, uint8_t times)
{
    uint8_t n = (queue_in + 1) & (QUEUE - 1);

    while (n == queue_out)
        tick_wait();
    queue[queue_in][0] = period;
    queue[queue_in][1] = times;
    queue_in = n;
    playing = 1;
}

/* The next note. Returns 0 after the last. */
static uint8_t note_take(void)
{
    uint8_t *q = queue[queue_out];

    if (queue_in == queue_out)
        return 0;
    half = q[0] * 13 + 22;
    halves = 40;
    if (!--q[1])
        queue_out = (queue_out + 1) & (QUEUE - 1);
    return 1;
}

/* ---- the samples ---- */

static void line_put(void)
{
    wave[wave_in] = REST + (line_on >> 1);
    wave_in = (wave_in + 1) & (WAVE - 1);
    line_left = LINE_T;
    line_on = 0;
}

static void hold(uint8_t on, uint16_t t)
{
    while (t >= line_left) {
        if (on)
            line_on += line_left;
        t -= line_left;
        line_put();
    }
    line_left -= (uint8_t)t;
    if (on)
        line_on += (uint8_t)t;
}

/* Keeps two frames ahead, with not much more than one of them in a call. */
void sound_fill(void)
{
    uint16_t start = wave_in;

    if (!playing)
        return;
    while (((wave_in - wave_out) & (WAVE - 1)) < 700 && ((wave_in - start) & (WAVE - 1)) < 350) {
        if (!halves) {
            if (!note_take()) {
                playing = 0;
                if (line_left != LINE_T)
                    line_put();
                return;
            }
        }
        hold(!((uint8_t)halves & 1), half);
        if (!--halves)
            hold(0, NOTE_GAP);
    }
}

void sound_wait(void)
{
    while (playing || wave_in != wave_out)
        tick_wait();
}

/* Writes n samples from `from` to the copper's list, from the low byte of the
 * address in its memory. A sample is the low byte of a MOVE, 4 bytes from the next
 * one. When send_still is not 0, all of them are the first. */
static const uint8_t *send_from;
static uint8_t send_n, send_at, send_still;
static const uint8_t rest = REST;

static void samples_send(void) __naked __preserves_regs(d,e,iyl,iyh)
{
__asm
    ld a,(_send_still)
    or a,a
    ld a,0x23                   ; inc hl
    jr z,samples_step
    xor a,a                     ; nop
samples_step:
    ld (samples_inc),a
    ld hl,(_send_from)
    ld a,(_send_n)
    ld b,a
    ld a,(_send_at)
    ld c,a
samples_loop:
    ld a,c
    nextreg 0x61,a
    add a,4
    ld c,a
    ld a,(hl)
samples_inc:
    inc hl
    nextreg 0x60,a
    djnz samples_loop
    ret
__endasm;
}
/* The same in C:
static void samples_send(void)
{
    const uint8_t *p = send_from;
    uint8_t n = send_n, at = send_at;

    do {
        ZXN_NEXTREGA(REG_COPPER_CONTROL_L, at);
        ZXN_NEXTREGA(REG_COPPER_DATA, *p);
        at += 4;
        if (!send_still)
            ++p;
    } while (--n);
}
 */

/* ---- the tune of the menu ---- */

#define VOICE      LEN_VOICE1           /* the bytes of a voice: a start, the notes, an end */
#define NOTE_END   0x40
#define STEP       1984                 /* 1/256 of a frame of 1/50 second */
#define SILENT     1                    /* the period of a rest */

LOW_RAM(LOW_VOICES) uint8_t voices[2][VOICE];       /* periods. 0 is the end */
static volatile uint8_t music;
static uint16_t music_at, music_time;

static void ay(uint8_t reg, uint8_t v)
{
    IO_FFFD = reg;
    IO_BFFD = v;
}

static void voice_set(uint8_t n, uint8_t period)
{
    uint16_t t = period * 6;

    ay(n * 2, (uint8_t)t);
    ay(n * 2 + 1, (uint8_t)(t >> 8));
    ay(8 + n, period == SILENT ? 0 : 11);
}

static void music_step(void)
{
    if (!voices[0][music_at])
        music_at = 0;
    voice_set(0, voices[0][music_at]);
    voice_set(1, voices[1][music_at]);
    ++music_at;
}

static void music_frame(void)
{
    music_time += frame_long;
    if (music_time < STEP)
        return;
    music_time -= STEP;
    music_step();
}

/* The notes of a voice as periods. Both voices are equally long. */
static void voice_read(uint8_t n, uint16_t from)
{
    uint8_t c, *to = voices[n];

    for (++from; (c = orig8(from)) != NOTE_END; ++from)
        *to++ = orig8(0x86D9 + (uint8_t)(c + 12));
    *to = 0;
}

void music_play(void)
{
    if (!voices[0][0]) {
        voice_read(0, 0x870E);
        voice_read(1, 0x8890);
    }
    IO_FFFD = 0xFF;                     /* the first AY, on both sides */
    ay(7, 0x3C);
    ay(9, 0);
    music_at = 0;
    music_time = STEP;
    music = 1;
}

void music_stop(void)
{
    music = 0;
    ay(8, 0);
    ay(9, 0);
}

/* A frame of samples, from the line that the beam comes to next. */
void sound_frame(void)
{
    uint16_t have = (wave_in - wave_out) & (WAVE - 1), todo = frame_lines, line, n;

    if (music)
        music_frame();
    if (!have) {
        if (quiet)
            return;
        quiet = 1;
    } else
        quiet = 0;
    line = ((uint16_t)(ZXN_READ_REG(REG_ACTIVE_VIDEO_LINE_H) & 1) << 8 | ZXN_READ_REG(REG_ACTIVE_VIDEO_LINE_L)) + 3;
    if (line >= frame_lines)
        line -= frame_lines;
    while (todo) {
        n = 64 - (line & 63);           /* to the end of 256 bytes */
        if (n > frame_lines - line)
            n = frame_lines - line;
        if (n > todo)
            n = todo;
        if (have) {
            if (n > have)
                n = have;
            if (n > WAVE - wave_out)
                n = WAVE - wave_out;
            send_still = 0;
            send_from = wave + wave_out;
            wave_out = (wave_out + n) & (WAVE - 1);
            have -= n;
        } else {
            send_still = 1;
            send_from = &rest;
        }
        ZXN_NEXTREGA(REG_COPPER_CONTROL_H, 0xC0 | (uint8_t)(line >> 6));
        send_at = (uint8_t)(line << 2) + 3;
        send_n = (uint8_t)n;
        samples_send();
        todo -= n;
        line += n;
        if (line == frame_lines)
            line = 0;
    }
}

/* A line of the copper's list: wait, then write the DAC. */
static uint16_t line_code[2];

void sound_start(void)
{
    uint16_t n;

    frame_lines = hz60 ? 262 : LINES;
    ZXN_WRITE_REG(REG_PERIPHERAL_3, ZXN_READ_REG(REG_PERIPHERAL_3) | 0x08);     /* the DACs on */
    sp_copper_mode(SP_COPPER_STOP);
    line_code[1] = SP_COPPER_MOVE(0x2D, REST);
    for (n = 0; n != LINES; ++n) {
        line_code[0] = SP_COPPER_WAIT(n, 0);
        sp_copper_load(n * 2, line_code, 2);
    }
    line_code[0] = SP_COPPER_HALT;
    sp_copper_load(LINES * 2, line_code, 1);
    sp_copper_mode(SP_COPPER_FRAME);
}
