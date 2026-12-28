/* The rules of the game: the state, and the calls. docs/map.md explains them.
 *
 * This code is portable C. It never draws. From outside it needs only orig8, a byte of
 * the original at its address, and track_load, a map of the original. */
#ifndef RULES_H
#define RULES_H

#include <stdint.h>
#include "bank.h"

#define TRACK_W      64
#define TRACK_H      30
#define TRACK_SIZE   1920

#define KEY_LEFT     1
#define KEY_RIGHT    2
#define KEY_UP       4
#define KEY_DOWN     8
#define KEY_FIRE     16

/* Everything that moves. 0 is the player, 1 and 2 are the posts of the next gate,
 * then 20 people and animals, 4 things to take, and 4 rivals. */
#define OBJ_PLAYER   0
#define OBJ_GATE     1
#define OBJ_WALKERS  3
#define OBJ_ITEMS    23
#define OBJ_RIVALS   27
#define OBJS         31

typedef struct {
    uint16_t x, y;                  /* in pixels of the track */
    uint16_t path;                  /* where it is in its route: an address of the original */
    int8_t dx, dy;                  /* each step */
    uint8_t steps;                  /* left of this leg */
    uint8_t pic;                    /* the first picture of its kind */
    uint8_t dir;                    /* a rival: its direction times 2 */
    uint8_t laps;                   /* a rival: laps to go */
    uint8_t who;                    /* a rival: its face */
    uint8_t moved;                  /* the last step was dx, dy, and not a new leg */
} obj_t;

extern obj_t objs[OBJS];
extern LOW_RAM(LOW_TRACK) uint8_t track[TRACK_SIZE];

extern uint16_t cam_x, cam_y;       /* the view. The TV shows it from 16, 16 */
extern uint8_t pos_x, pos_y;        /* the player in the view */
extern uint8_t facing;              /* 0x00 up, 0x08 up and right, and so on, clockwise */
extern uint8_t speed_left, speed_right, speed_up, speed_down;
extern uint8_t energy;              /* 192 to 1 */
extern uint8_t energy_step;         /* 1 to 0x7F: goes up by so much. 0x80 to 0xFF: goes down */
extern uint8_t anim;                /* 0 or 2: the step of those who walk */
extern uint8_t falling;             /* 0, or 1 to 3: the picture of the fall */
extern uint8_t hidden;              /* the player does not show in this pass */
extern uint8_t hit_count;           /* the colour of the border */
extern uint8_t hit_now;             /* somebody is in the way in this pass */
extern uint8_t score[3];            /* BCD, the high digits first */
extern uint8_t laps_left;
extern uint8_t position;            /* 1 to 5 */
extern uint8_t level;               /* 0 to 7 */
#define FACE_NONE    5
extern uint8_t faces[3];            /* on the small TVs: 0 to 3 rivals, 4 the player */

/* The tones of this pass, and what else it did. */
#define NOTES_MAX    4
extern uint8_t notes[NOTES_MAX], notes_n;
#define DID_WALK     1              /* the people and the rivals made a step */
#define DID_GATE     2              /* the track changed at done_at and done_at + done_next */
#define DID_LAP      4              /* the whole track is new */
extern uint8_t did;
extern uint16_t done_at;
extern uint8_t done_next;
extern uint8_t walk_wait;           /* passes until the next step, from 1 */

/* The choices before a game. */
extern uint8_t opt_fast;            /* 0 normal, 1 fast */
extern uint8_t opt_people;          /* 4, 10 or 20 */
extern uint8_t opt_rivals;          /* 1 to 4 */

void *game_new(void);
void *level_new(uint8_t random);    /* random: 0 to 3, the first rival */

/* One pass. Returns: */
#define PASS_ON      0
#define PASS_ASK     1              /* nothing done yet: a key starts the race. Call again */
#define PASS_WON     2              /* the race is over, and the player goes on */
#define PASS_OVER    3              /* the game is over */
void *race_pass(uint8_t keys);
/* How long the original takes for the last pass, in 1/256 of a frame of 1/50 second. */
void *pass_time(void);
/* After PASS_WON: a rival's face on the next free TV. Returns 0 after the last. */
void *face_next(void);

/* From outside. */
uint8_t orig8(uint16_t a);
void track_load(uint8_t n);         /* map n, 0 to 3, to track */

#endif
