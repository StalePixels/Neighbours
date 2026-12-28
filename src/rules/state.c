/* The state of the rules. It is in main memory, where the view reads it too. */
#include "rules/rules.h"
#include "bank.h"

obj_t objs[OBJS];
LOW_RAM(LOW_TRACK) uint8_t track[TRACK_SIZE];

uint16_t cam_x, cam_y;
uint8_t pos_x, pos_y, facing;
uint8_t speed_left, speed_right, speed_up, speed_down;
uint8_t energy, energy_step;
uint8_t anim, falling, hidden, hit_count, hit_now;
uint8_t score[3];
uint8_t laps_left, position, level;
uint8_t faces[3];
uint8_t notes[NOTES_MAX], notes_n;
uint8_t did;
uint16_t done_at;
uint8_t done_next;
uint8_t walk_wait;
uint8_t opt_fast, opt_people = 4, opt_rivals = 1;
