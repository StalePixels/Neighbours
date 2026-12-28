/* The rules on this computer. It plays a race and writes its keys, one byte for each
 * pass, and its state after each pass, in the form of original.lua.
 *
 * usage: host MEMORY KEYS LOG level fast people rivals random passes player seed
 *   MEMORY  64K: the original in its memory, and the ROM of the Spectrum
 *   With NB_WORK=FILE it also writes what each pass did, for the formula of the time.
 *   player  0 drives from gate to gate, 1 does too but often goes wrong, 2 any keys
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "rules/rules.h"

static uint8_t mem[65536];
static unsigned was_x, was_y;
uint8_t orig8(uint16_t a) { return mem[a]; }
void track_load(uint8_t n) { memcpy(track, mem + (n == 3 ? 0x6A00 : 0x4000 + n * TRACK_SIZE), TRACK_SIZE); }

/* ---- the driver: the way to the next gate, in cells of 4 pixels ---- */
#define W 256
#define H 120
#define FAR 0x0FFFFFFF
static int way[H][W];
static int stone(int x, int y)
{
    int t;
    if (x < 8 || y < 8 || x > 1000 || y > 440)
        return 1;
    t = track[((y & 0xFFF0) << 2) + ((x - 4) >> 4) + 0x41];
    return t >= 0x1B || (t < 6 && (x & 15) >= 5 && (y & 15) < 14);
}
static void way_find(int tx, int ty)
{
    static int q[W * H];
    int a = 0, b = 0, x, y, i, j;
    for (y = 0; y < H; ++y)
        for (x = 0; x < W; ++x)
            way[y][x] = FAR;
    q[b++] = ty / 4 * W + tx / 4;
    way[ty / 4][tx / 4] = 0;
    while (a != b) {
        x = q[a] % W;
        y = q[a++] / W;
        for (j = -1; j < 2; ++j)
            for (i = -1; i < 2; ++i) {
                int u = x + i, v = y + j;
                if (u < 0 || v < 0 || u >= W || v >= H || way[v][u] != FAR)
                    continue;
                if (stone(u * 4, v * 4) || stone(u * 4 - 8, v * 4) || stone(u * 4 + 8, v * 4) || stone(u * 4, v * 4 - 8) || stone(u * 4, v * 4 + 8)) {
                    if (abs(u * 4 - tx) > 12 || abs(v * 4 - ty) > 12)
                        continue;
                }
                way[v][u] = way[y][x] + 1;
                q[b++] = v * W + u;
            }
    }
}
static uint8_t drive(void)
{
    const obj_t *g = objs + OBJ_GATE;
    int tx, ty, x = cam_x + pos_x, y = cam_y + pos_y, i, j, best, k = 0, u, v, vx, vy;
    if (g[0].y == g[1].y) tx = g[0].x + 12, ty = g[0].y - 4;
    else tx = g[0].x - 4, ty = (g[0].y + g[1].y) / 2 - 8;
    way_find(tx, ty);
    x += (speed_right - speed_left) * 3;
    y += (speed_down - speed_up) * 3;
    best = FAR;
    u = v = 0;
    for (j = -3; j < 4; ++j)
        for (i = -3; i < 4; ++i) {
            int a = x / 4 + i, b = y / 4 + j;
            if (a >= 0 && b >= 0 && a < W && b < H && way[b][a] * 4 + abs(i) + abs(j) < best)
                best = way[b][a] * 4 + abs(i) + abs(j), u = i, v = j;
        }
    vx = speed_right - speed_left;
    vy = speed_down - speed_up;
    if (u > 0 && vx < 3) k |= KEY_RIGHT;
    if (u < 0 && vx > -3) k |= KEY_LEFT;
    if (v > 0 && vy < 3) k |= KEY_DOWN;
    if (v < 0 && vy > -3) k |= KEY_UP;
    return k;
}

static void dump(FILE *f, int n)
{
    int i;
    fprintf(f, "P %d %d,%d %d,%d %02x %d%d%d%d %d/%02x a%d f%d h%d %02x%02x%02x L%d g%d,%d,%d,%d", n, cam_x, cam_y, pos_x, pos_y, facing, speed_left, speed_right, speed_up,
            speed_down, energy, energy_step, anim, falling, hidden, score[0], score[1], score[2], laps_left, objs[1].x, objs[1].y, objs[2].x, objs[2].y);
    for (i = 3; i < OBJS; ++i) {
        const obj_t *o = objs + i;
        fprintf(f, " %d,%d,%x,%x,%x,%x,%d", o->x, o->y, o->pic, o->steps, o->path, i >= OBJ_RIVALS ? o->dir : 0, i >= OBJ_RIVALS ? o->laps * 10 + o->who : 0);
    }
    fprintf(f, "\n");
}

int main(int c, char **v)
{
    FILE *f = fopen(v[1], "rb"), *keys, *log;
    int n, player = atoi(v[10]), passes = atoi(v[9]), r = 0, k = 0, hold = 0;
    if (c != 12 || !f || fread(mem, 1, 65536, f) != 65536) return 1;
    keys = fopen(v[2], "wb");
    log = fopen(v[3], "w");
    srand(atoi(v[11]));
    game_new();
    level = atoi(v[4]);
    opt_fast = atoi(v[5]);
    opt_people = atoi(v[6]);
    opt_rivals = atoi(v[7]);
    level_new(atoi(v[8]));
    for (n = 1; n <= passes; ++n) {
        if (hold) --hold;
        else if (player == 2 || (player == 1 && rand() % 12 == 0)) {
            k = rand() & 31;
            hold = rand() % 14 + 3;
        } else k = drive() | (rand() % 9 ? 0 : KEY_FIRE);
        fputc(k, keys);
        was_x = cam_x, was_y = cam_y;
        r = (int)(size_t)race_pass(k);
        if (r == PASS_ASK) r = (int)(size_t)race_pass(k | 0x80);
        if (r) break;
        dump(log, n);
        if (getenv("NB_WORK")) {
            static FILE *w;
            int i, big = 0, small = 0, sum = 0;
            if (!w) w = fopen(getenv("NB_WORK"), "w");
            for (i = 0; i < OBJS; ++i)
                if (objs[i].x - was_x < 192u && objs[i].y - was_y < 136u && i != 1 && i != 2)
                    *(i >= OBJ_RIVALS || !i ? &big : &small) += 1;
            for (i = 0; i < notes_n; ++i) sum += notes[i];
            fprintf(w, "%d %d %d %d %d %d %d %d\n", n, notes_n, sum, cam_x - was_x, cam_y - was_y, big, small, did);
        }
    }
    fprintf(log, "END %d\n", r);
    printf("%d passes, end %d, laps %d, score %02x%02x%02x, energy %d\n", n, r, laps_left, score[0], score[1], score[2], energy);
    return 0;
}
