/* A pass of the game, and a new level. The state is in state.c.
 *
 * The names of the tables are those of docs/map.md. The original keeps much of its
 * state in the operands of its own code: LEVEL_TABLE has, for each level, what to
 * write there. LV_* below are the places in an entry. */
#include "rules/rules.h"

#define LEVEL_TABLE   0xDAC1        /* 8 addresses */
#define LV_GATES      0
#define LV_STARTS     4
#define LV_WAY        6
#define LV_ITEMS      8
#define LV_PEOPLE     10
#define LV_PACE       12
#define LV_INTRO      16
#define LV_WALK_IN    17
#define LV_BACK       18            /* not 0: the rivals read their routes from the end */
#define LV_FIRST_DIR  19
#define LV_POST       20            /* the post of a gate that is done */
#define WAY_BACK      0xEEC1        /* LV_WAY: the gates from the last to the first */

#define PACE_FIRST    0xF23C
#define DIRECTIONS    0xF049        /* dx, dy of 9 directions */
#define ROUTE_ACROSS  0xF034
#define ROUTE_UP_DOWN 0xF039
#define ROUTE_STAND   0xF03E
#define ROUTE_GONE    0xF045

#define TUNE_GATE     0xDD10
#define TUNE_ITEM     0xDD19
#define TUNE_TIME     0xDD30

#define PIC_ITEM      0x1E          /* things to take, to 0x25 */
#define PIC_GONE      0x26

#define CAM_X_LAST    828
#define CAM_Y_LAST    300

static uint16_t lv;                 /* the entry of LEVEL_TABLE */
static uint8_t way_back, rivals_back;

/* The first race of all begins with this tune. */
static uint16_t tune_at = TUNE_GATE;
static uint8_t bar_on;              /* the energy moves */
static uint8_t clock_left;          /* passes until the energy goes down by itself */
static uint8_t face_left;           /* passes that a face of a lap stays */
static uint8_t face_on;
static uint8_t faces_n;             /* the TVs with a rival or the player who finished */
static uint8_t rivals_in;           /* rivals who finished */

static uint8_t slow_down, go_faster;        /* passes to the next change of the speed */
static uint8_t slow_every, faster_every;

static uint8_t scroll_seen;                 /* this pass: 1 across, 2 up or down */
static uint8_t scroll_left, scroll_way;     /* a scroll takes 4 passes */
static int8_t scroll_x, scroll_y;           /* how the player moves in the view then */
static uint8_t edge_right, edge_left, edge_down, edge_up;

static uint8_t walk_in_left, blink_left, fall_left;
static uint8_t anim_count;
static uint8_t phase;
#define PHASE_WALK_IN 0
#define PHASE_BLINK   1
#define PHASE_RACE    2
#define PHASE_FALL    3

static uint16_t pace_first, pace_at;
static uint16_t gate_list;          /* the next gate in its list */
static uint16_t gate_at;            /* the place of its first post in track */
static uint8_t gate_next;           /* the second is so far after it */

static uint16_t orig16(uint16_t a) { return orig8(a) | (uint16_t)orig8(a + 1) << 8; }

/* ---- score, sound, faces ---- */

static uint8_t bcd_add(uint8_t *to, uint8_t n, uint8_t carry)
{
    uint8_t low = (*to & 15) + (n & 15) + carry, high = (*to >> 4) + (n >> 4);

    if (low > 9) {
        low -= 10;
        ++high;
    }
    carry = high > 9;
    if (carry)
        high -= 10;
    *to = high << 4 | low;
    return carry;
}

static void score_add(uint8_t hundreds, uint8_t rest)
{
    uint8_t c = bcd_add(&score[2], rest, 0);

    c = bcd_add(&score[1], hundreds, c);
    bcd_add(&score[0], 0, c);
}

static void note_next(void)
{
    uint8_t n = orig8(tune_at);

    if (!n)
        return;
    ++tune_at;
    if (notes_n != NOTES_MAX)
        notes[notes_n++] = n;
}

static void tune_start(uint16_t at)
{
    tune_at = at;
    note_next();
}

static void face_lap(uint8_t who)
{
    face_left = 50;
    face_on = 1;
    if (faces_n < 3)
        faces[faces_n] = who;
}

/* Somebody finished. */
static uint8_t face_finish(uint8_t who)
{
    faces[faces_n++] = who;
    if (faces_n == 3)
        return PASS_OVER;
    if (who == 4)
        return PASS_ON;
    if (rivals_in + 1 >= opt_rivals)
        return PASS_OVER;
    ++rivals_in;
    return PASS_ON;
}

void *face_next(void)
{
    static uint8_t n;

    if (!(did & 0x80)) {
        did = 0x80;
        n = 0;
    }
    if (n == opt_rivals || faces_n == 3)
        return 0;
    faces[faces_n++] = objs[OBJ_RIVALS + n].who;
    ++n;
    return (void *)1;
}

static void position_set(void)
{
    uint8_t n;
    const obj_t *o = objs + OBJ_RIVALS;

    position = 1;
    for (n = opt_rivals; n; --n, ++o)
        if (laps_left >= o->laps)
            ++position;
}

/* ---- people and things ---- */

/* n of them from a list of x, y and picture, in tiles. 50 or 100 more in y is a way to
 * move. The list ends with 0xFF. */
static void people_put(obj_t *o, uint8_t n, uint16_t at)
{
    uint8_t x, y;

    for (; n; --n, ++o) {
        x = orig8(at++);
        if (x == 0xFF)
            return;
        y = orig8(at++);
        o->x = (uint16_t)x << 4;
        if (y >= 100) {
            y -= 100;
            o->path = ROUTE_ACROSS;
        } else if (y >= 50) {
            y -= 50;
            o->path = ROUTE_STAND;
        } else
            o->path = ROUTE_UP_DOWN;
        o->y = (uint16_t)y << 4;
        o->steps = o->moved = 0;
        o->pic = orig8(at++);
    }
}

/* The posts stand again. */
static void posts_up(void)
{
    uint8_t *p = track;
    uint16_t n;

    for (n = TRACK_SIZE; n; --n, ++p)
        if (*p >= 3 && *p < 6)
            *p -= 3;
}

static void lap_new(void)
{
    people_put(objs + OBJ_ITEMS, 4, orig16(lv + LV_ITEMS));
    posts_up();
    did |= DID_LAP;
}

/* ---- the gates ----
 * A gate is two posts. x of 64 or more: they stand one above the other, and y of 64 or
 * more then has a wider gate. A lap ends at the 0xFF, and the start of the next list is
 * after it. */
static uint8_t gate_set(void)
{
    uint8_t x, y, r;
    obj_t *a = objs + OBJ_GATE, *b = a + 1;

    for (;;) {
        x = orig8(gate_list);
        y = orig8(gate_list + 1);
        if (x < 64) {
            a->x = (uint16_t)x << 4;
            b->x = a->x + 32;
            a->y = b->y = (uint16_t)y << 4;
            gate_next = 2;
        } else {
            x -= 64;
            a->x = b->x = (uint16_t)x << 4;
            if (y < 64) {
                a->y = (uint16_t)y << 4;
                b->y = a->y + 32;
                gate_next = 128;
            } else {
                y -= 64;
                a->y = (uint16_t)y << 4;
                b->y = a->y + 48;
                gate_next = 192;
            }
        }
        gate_at = ((uint16_t)y << 6) + x;
        if (way_back) {
            if (orig8(gate_list - 1) != 0xFF) {
                gate_list -= 2;
                return PASS_ON;
            }
            gate_list = orig16(gate_list - 3);
        } else {
            gate_list += 2;
            if (orig8(gate_list) != 0xFF)
                return PASS_ON;
            gate_list = orig16(gate_list + 1);
        }
        lap_new();
        if (--laps_left)
            face_lap(4);
        else if ((r = face_finish(4)) != PASS_ON)
            return r;
        position_set();
        if (!laps_left)
            return PASS_WON;
        /* The people and the rivals get faster after a lap. */
        pace_first = orig16(lv + LV_PACE);
    }
}

static uint8_t gate_check(void)
{
    const obj_t *a = objs + OBJ_GATE, *b = a + 1;
    uint16_t x = objs[0].x + 8, y = objs[0].y;

    if (a->x >= x || b->x + 8 < x)
        return PASS_ON;
    if (a->y == b->y) {
        if (y >= a->y || y + 8 < a->y)
            return PASS_ON;
    } else {
        y += 8;
        if (a->y >= y || b->y < y)
            return PASS_ON;
    }
    score_add(0x01, 0x20);
    tune_start(TUNE_GATE);
    did |= DID_GATE;
    done_at = gate_at;
    done_next = gate_next;
    if (track[gate_at] < 3)
        track[gate_at] += 3;
    if (track[gate_at + gate_next] < 3)
        track[gate_at + gate_next] += 3;
    return gate_set();
}

/* ---- the people and the rivals walk ---- */

static uint8_t walk(void)
{
    uint8_t n, c, low, r, rival, last = OBJS - 4 + opt_rivals;
    uint16_t p;
    obj_t *o;

    for (n = OBJ_WALKERS, o = objs + n; n != last; ++n, ++o) {
        if (o->steps) {
            --o->steps;
            o->x += o->dx;
            o->y += o->dy;
            o->moved = 1;
            continue;
        }
        o->moved = 0;
        /* The next leg. */
        rival = n >= OBJ_RIVALS && rivals_back;
        p = o->path;
        for (;;) {
            c = orig8(p);
            low = c & 15;
            if (c != 0xFF && low)
                break;
            p = rival ? orig16(p - 2) : orig16(p + 1);
            if (c == 0xFF && o->laps) {
                if (--o->laps)
                    face_lap(o->who);
                else if ((r = face_finish(o->who)) != PASS_ON)
                    return r;
            }
        }
        if (low == 13) {
            o->path = ROUTE_STAND;
            o->steps = 0;
            o->dx = o->dy = 0;
            o->x = o->y = 0;
            continue;
        }
        o->path = rival ? p - 1 : p + 1;
        o->steps = c >> 4 << 2;
        --low;
        if (rival)
            low = (low + 4) & 7;
        low <<= 1;
        o->dir = low;
        o->dx = (int8_t)orig8(DIRECTIONS + low);
        o->dy = (int8_t)orig8(DIRECTIONS + 1 + low);
    }
    return PASS_ON;
}

static uint8_t pace(void)
{
    uint8_t c = orig8(pace_at);
    uint16_t at;

    if (c == 0xFF) {
        pace_at = pace_first;
        c = orig8(pace_at);
    }
    ++pace_at;
    if (!c)
        return PASS_ON;
    did |= DID_WALK;
    walk_wait = 1;
    for (at = pace_at; (c = orig8(at)) != 1; ++at)
        if (c == 0xFF)
            at = pace_first - 1;
        else
            ++walk_wait;
    return walk();
}

/* ---- the energy ---- */

static void energy_move(void)
{
    uint8_t up;

    if (!energy_step) {
        bar_on = 0;
        return;
    }
    if (energy_step < 0x80) {
        --energy_step;
        up = energy + 1;
        if (up >= 192) {
            bar_on = 0;
            energy_step = 0;
        } else
            energy = up;
        return;
    }
    ++energy_step;
    if (energy != 1) {
        --energy;
        return;
    }
    phase = PHASE_FALL;
    falling = 1;
    hidden = 0;
    bar_on = 0;
    energy_step = 0;
}

static void people_meet(void)
{
    uint8_t n;
    uint16_t x = objs[0].x, y = objs[0].y;
    obj_t *o = objs + OBJ_WALKERS;

    for (n = OBJ_RIVALS - OBJ_WALKERS; n; --n, ++o) {
        if ((uint16_t)(x - 8) >= o->x || x + 8 < o->x || (uint16_t)(y - 8) >= o->y || y + 8 < o->y || o->pic >= PIC_GONE)
            continue;
        if (o->pic >= PIC_ITEM) {
            o->pic = PIC_GONE;
            o->steps = 0;
            o->path = ROUTE_GONE;
            tune_start(TUNE_ITEM);
            bar_on = 1;
            energy_step = 0x40;
            score_add(0x01, 0x00);
            return;
        }
        if (!energy_step) {
            bar_on = 1;
            energy_step = 0xE0;
        }
        ++hit_count;
        hit_now = 1;
        return;
    }
}

/* ---- the view ---- */

#define TO_LEFT   1
#define TO_RIGHT  2
#define TO_UP     4
#define TO_DOWN   8

static void cam_move(void)
{
    uint8_t x = scroll_way & (TO_LEFT | TO_RIGHT), y = scroll_way & (TO_UP | TO_DOWN);

    if (x && y) {
        /* At an edge of the track a diagonal goes on along that edge. The order of
         * the tests is the original's. */
        if (x == TO_LEFT ? !cam_x : cam_x > CAM_X_LAST)
            x = 0;
        else if (y == TO_UP ? !cam_y : cam_y > CAM_Y_LAST)
            y = 0;
    }
    if (!y)
        scroll_y = 0;
    if (!x)
        scroll_x = 0;
    if (x) {
        if (x == TO_LEFT ? !cam_x : cam_x > CAM_X_LAST)
            scroll_x = 0;
        else {
            cam_x += x == TO_LEFT ? -4 : 4;
            scroll_seen |= 1;
        }
    }
    if (y) {
        if (y == TO_UP ? !cam_y : cam_y > CAM_Y_LAST)
            scroll_y = 0;
        else {
            cam_y += y == TO_UP ? -4 : 4;
            scroll_seen |= 2;
        }
    }
}

/* The view follows when the player comes near its edge, and until they are well inside. */
static void cam_follow(void)
{
    if (!scroll_left) {
        scroll_way = 0;
        if (pos_x < edge_right)
            edge_right = 0x82;
        else {
            edge_right = 0x50;
            scroll_way = TO_RIGHT;
        }
        if (pos_x >= edge_left)
            edge_left = 0x3E;
        else {
            edge_left = 0x6E;
            scroll_way = TO_LEFT;
        }
        if (pos_y < edge_down)
            edge_down = 0x5A;
        else {
            edge_down = 0x30;
            scroll_way = (scroll_way & (TO_LEFT | TO_RIGHT)) | TO_DOWN;
        }
        if (pos_y >= edge_up)
            edge_up = 0x1E;
        else {
            edge_up = 0x48;
            scroll_way = (scroll_way & (TO_LEFT | TO_RIGHT)) | TO_UP;
        }
        if (!scroll_way)
            return;
        scroll_x = scroll_way & TO_RIGHT ? -4 : scroll_way & TO_LEFT ? 4 : 0;
        scroll_y = scroll_way & TO_DOWN ? -4 : scroll_way & TO_UP ? 4 : 0;
        scroll_left = 4;
    }
    --scroll_left;
    cam_move();
    pos_x += scroll_x;
    pos_y += scroll_y;
}

/* ---- the player ---- */

/* The board at x, y of the track: 1 when something stands there. */
static uint8_t solid(uint16_t x, uint16_t y)
{
    uint8_t t = track[((y & 0xFFF0) << 2) + ((uint16_t)(x - 4) >> 4) + 0x41];

    if (t >= 0x1B)
        return 1;
    if (t >= 6)
        return 0;
    /* A post: only its middle. */
    x &= 15;
    y &= 15;
    return x >= 8 && x < 14 && y >= 4 && y < 12;
}

/* Against something: back with the same speed, and it costs energy. */
static void bounce(uint8_t *a, uint8_t *b)
{
    uint8_t n = *a;

    if (!energy_step) {
        energy_step = 0xFC;
        bar_on = 1;
    }
    *a = *b;
    *b = n;
}

static void slow(uint8_t *s)
{
    if (*s)
        --*s;
}

static void player_move(uint8_t stop)
{
    uint8_t a, more, less;

    if (slow_down)
        --slow_down;
    else {
        slow_down = slow_every;
        slow(&speed_left);
        slow(&speed_right);
        slow(&speed_up);
        slow(&speed_down);
    }
    less = speed_left;
    more = speed_right;
    a = pos_x;
    if (a >= 0x0E) {
        a -= less;
        if (stop && solid(cam_x + a, objs[0].y)) {
            bounce(&speed_left, &speed_right);
            a = pos_x;
        }
    }
    if (a < 0xB0) {
        less = a;
        a += more;
        if (stop && solid(cam_x + a, objs[0].y)) {
            bounce(&speed_left, &speed_right);
            a = less;
        }
    }
    pos_x = a;
    less = speed_up;
    more = speed_down;
    a = pos_y;
    if (a >= 0x0E) {
        a -= less;
        if (stop && solid(objs[0].x, cam_y + a)) {
            bounce(&speed_up, &speed_down);
            a = pos_y;
        }
    }
    if (a < 0x80) {
        less = a;
        a += more;
        if (stop && solid(objs[0].x, cam_y + a)) {
            bounce(&speed_up, &speed_down);
            a = less;
        }
    }
    pos_y = a;
}

static void faster(uint8_t *s, uint8_t most)
{
    if (*s + 1 < most)
        ++*s;
}

static void steer(uint8_t keys)
{
    uint8_t most = keys & KEY_FIRE ? 5 : 3;
    uint8_t x = keys & KEY_RIGHT ? KEY_RIGHT : keys & KEY_LEFT, y = keys & KEY_DOWN ? KEY_DOWN : keys & KEY_UP;

    if (!(x | y))
        return;
    if (y == KEY_UP)
        facing = x == KEY_LEFT ? 0x38 : x == KEY_RIGHT ? 0x08 : 0x00;
    else if (y == KEY_DOWN)
        facing = x == KEY_LEFT ? 0x28 : x == KEY_RIGHT ? 0x18 : 0x20;
    else
        facing = x == KEY_LEFT ? 0x30 : 0x10;
    if (--go_faster)
        return;
    go_faster = faster_every;
    if (x)
        faster(x == KEY_LEFT ? &speed_left : &speed_right, most);
    if (y)
        faster(y == KEY_UP ? &speed_up : &speed_down, most);
}

/* ---- a pass ---- */

static void clocks(void)
{
    if (!--clock_left) {
        tune_start(TUNE_TIME);
        bar_on = 1;
        energy_step -= 4;
        clock_left = 50;
    }
    if (face_on && !--face_left) {
        if (faces_n < 3)
            faces[faces_n] = FACE_NONE;
        face_on = 0;
    }
    if (bar_on)
        energy_move();
}

static void pass_start(void)
{
    notes_n = 0;
    did = 0;
    hit_now = 0;
    scroll_seen = 0;
}

static void player_place(void)
{
    objs[0].x = cam_x + pos_x;
    objs[0].y = cam_y + pos_y;
    objs[0].dir = facing;
}

static uint8_t pass_do(uint8_t keys)
{
    uint8_t r;

    if (phase == PHASE_WALK_IN && walk_in_left == 1 && !(keys & 0x80))
        return PASS_ASK;
    pass_start();
    player_place();
    note_next();
    if (phase != PHASE_WALK_IN && (r = gate_check()) != PASS_ON)
        return r;
    clocks();
    if (phase == PHASE_WALK_IN) {
        speed_left = speed_right = speed_up = speed_down = 0;
        if (--walk_in_left) {
            facing = walk_in_left >= 4 ? 0x20 : 0x30;
            ++pos_y;
        } else {
            facing = 0x30;
            phase = PHASE_BLINK;
        }
    } else if ((r = pace()) != PASS_ON)
        return r;
    if (phase == PHASE_FALL) {
        if (!--fall_left) {
            if (falling == 3)
                return PASS_OVER;
            ++falling;
            fall_left = 16;
        }
        return PASS_ON;
    }
    if (phase == PHASE_BLINK) {
        if (--blink_left)
            hidden = !(blink_left & 1);
        else
            phase = PHASE_RACE;
    }
    ++anim_count;
    anim = anim_count >> 1 & 2;
    if (phase == PHASE_RACE)
        people_meet();
    cam_follow();
    player_move(phase != PHASE_WALK_IN);
    if (phase != PHASE_WALK_IN)
        steer(keys);
    return PASS_ON;
}

void *race_pass(uint8_t keys) { return (void *)(uint16_t)pass_do(keys); }

/* The original has no clock: a pass is as long as its work. These numbers are the best
 * fit to its T-states over many races, for a +3. test/rules/work.py makes them. */
void *pass_time(void)
{
    uint16_t t = 395;
    uint8_t n;
    const obj_t *o = objs;

    if (scroll_seen & 1)
        t += 176;
    if (scroll_seen & 2)
        t += 86;
    if (scroll_seen == 3)
        t += 169;
    if (did & DID_WALK)
        t += 32;
    for (n = 0; n != notes_n; ++n)
        t += 30 + notes[n] + (notes[n] >> 1) + (notes[n] >> 3);
    for (n = 0; n != OBJS; ++n, ++o)
        if (n != OBJ_GATE && n != OBJ_GATE + 1 && (uint16_t)(o->x - cam_x) < 192 && (uint16_t)(o->y - cam_y) < 136)
            t += n && n < OBJ_RIVALS ? 15 : 21;
    return (void *)t;
}

/* ---- the start ---- */

void *game_new(void)
{
    level = 0;
    score[0] = score[1] = score[2] = 0;
    return 0;
}

void *level_new(uint8_t random)
{
    uint8_t n, w;
    uint16_t at;
    obj_t *o;

    lv = orig16(LEVEL_TABLE + level * 2);
    way_back = orig16(lv + LV_WAY) == WAY_BACK;
    rivals_back = orig8(lv + LV_BACK);
    track_load(level >> 1);
    for (n = OBJS, o = objs; n; --n, ++o) {
        o->x = o->y = 0;
        o->path = ROUTE_STAND;
        o->dx = o->dy = 0;
        o->steps = o->pic = o->dir = o->laps = o->who = o->moved = 0;
    }
    people_put(objs + OBJ_WALKERS, opt_people, orig16(lv + LV_PEOPLE));
    at = orig16(lv + LV_STARTS);
    for (n = opt_rivals, o = objs + OBJ_RIVALS; n; --n, ++o, at += 6) {
        o->x = orig16(at);
        o->y = orig16(at + 2);
        o->path = orig16(at + 4);
        o->dir = orig8(lv + LV_FIRST_DIR);
        o->laps = 3;
        o->who = random;
        o->pic = random == 3 ? 0 : random << 4;
        random = (random + 1) & 3;
    }
    cam_x = cam_y = 0;
    pos_x = 0;
    pos_y = 8;
    speed_left = speed_right = speed_up = speed_down = 0;
    energy = 192;
    energy_step = 0x64;
    bar_on = 0;
    clock_left = 255;
    face_on = 0;
    face_left = 50;
    faces_n = rivals_in = 0;
    faces[0] = faces[1] = faces[2] = FACE_NONE;
    laps_left = 3;
    slow_down = 3;
    go_faster = 5;
    slow_every = opt_fast ? 0x12 : 7;
    faster_every = opt_fast ? 2 : 5;
    scroll_left = 0;
    edge_right = 0x98;
    edge_left = 0x29;
    edge_down = 0x70;
    edge_up = 0x11;
    pace_first = pace_at = PACE_FIRST;
    walk_wait = 1;
    blink_left = 50;
    fall_left = 8;
    falling = hidden = anim_count = anim = 0;
    phase = PHASE_WALK_IN;
    did = 0;
    lap_new();
    gate_list = orig16(lv + LV_GATES);
    position_set();
    gate_set();
    /* The view goes to the start. The original says PLEASE WAIT meanwhile. */
    for (w = orig8(lv + LV_INTRO); --w;) {
        pass_start();
        clocks();
        facing = 0x10;
        pos_x += 3;
        ++anim_count;
        cam_follow();
        player_move(0);
    }
    anim = anim_count >> 1 & 2;
    walk_in_left = orig8(lv + LV_WALK_IN);
    did = DID_LAP;
    return 0;
}
