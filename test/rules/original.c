/* Runs the original in a small Spectrum with the keys of host.c, and writes its state
 * at the start of each pass in the same form, and the time.
 *
 * usage: original MEMORY KEYS LOG TIME level fast people rivals random */
#include <stdio.h>
#include <string.h>
#include "z80.h"

static uint8_t keys[100000];
static int keys_n, pass_no = -1;

static uint8_t port_in(uint16_t a)
{
    if (a & 1)
        return 0xFF;
    if (pc >= 0xFB98 && pc < 0xFBBE)
        return a >> 8 == 0xBF ? 0xFE : 0xFF;            /* any key: ENTER */
    if (pc >= 0xE9C1 && pc < 0xEA00 && a >> 8 == 0xF7) {
        uint8_t k = pass_no < keys_n ? keys[pass_no] : 0;
        return 0xFF & ~((k & 1) | (k & 2) | (k & 8) >> 1 | (k & 4) << 1 | (k & 16));
    }
    return 0xFF;
}
static void port_out(uint16_t a, uint8_t v) { (void)a; (void)v; }

static int w(int a) { return mem[a] | mem[a + 1] << 8; }
#define b(a) mem[a]

static void dump(FILE *f)
{
    int i, d = w(0x8A17), fall = w(0xE926) == 0xEAF6 ? (w(0xF61E) - 0x7F0D) / 72 + 1 : 0;

    fprintf(f, "P %d %d,%d %d,%d %02x %d%d%d%d %d/%02x a%d f%d h%d %02x%02x%02x L%d g%d,%d,%d,%d", pass_no, w(0xF788), w(0xF809), b(0xFBBE), b(0xFBC0), b(0xFBBF), b(0xE956),
            b(0xE957), b(0xE959), b(0xE95A), b(0xEA95), b(0xEA86), b(0xF5EA), fall, d == 0xF672, b(0xDCC0), b(0xDCC1), b(0xDCC2), b(w(0xEE0D) == 0xEEC1 ? 0xEF39 : 0xEFE2), w(0x8A22), w(0x8A25), w(0x8A32), w(0x8A35));
    for (i = 3; i < 31; ++i) {
        int a = 0x8A12 + 16 * i, r = i >= 27;
        fprintf(f, " %d,%d,%x,%x,%x,%x,%d", w(a), w(a + 3), b(a + 2), b(a + 9), w(a + 10), r ? b(a + 12) : 0, r ? b(a + 13) * 10 + b(a + 15) : 0);
    }
    fprintf(f, "\n");
}

static void put(int a, const char *s, int n) { memcpy(mem + a, s, n); }

int main(int c, char **v)
{
    FILE *f, *log, *times;
    int n[5], i, end = 0;

    if (c != 10)
        return 1;
    f = fopen(v[1], "rb");
    if (!f || fread(mem, 1, 65536, f) != 65536)
        return 1;
    fclose(f);
    f = fopen(v[2], "rb");
    if (!f)
        return 1;
    keys_n = (int)fread(keys, 1, sizeof keys, f);
    log = fopen(v[3], "w");
    times = fopen(v[4], "w");
    for (i = 0; i < 5; ++i)
        n[i] = atoi(v[5 + i]);
    put(0xE117, "\xC3\xA8\xE1", 3);             /* in place of the menu: to the start of a level */
    mem[0xE30E] = 0x3E;                         /* in place of LD A,R */
    mem[0xE30F] = (uint8_t)n[4];
    mem[0xE2BF] = (uint8_t)n[0];
    mem[0xEA22] = n[1] ? 2 : 5;
    mem[0xE97E] = n[1] ? 0x12 : 7;
    mem[0xDA5E] = (uint8_t)n[2];
    mem[0xE314] = mem[0xDE2A] = (uint8_t)n[3];
    mem[0xF339] = (uint8_t)(5 - n[3]);
    memset(mem + 0xDCBF, 0, 4);                 /* the score */
    pc = 0xD740;
    sp = 0xFB92;
    for (;;) {
        if (pc == 0xD77A) {
            ++pass_no;
            fprintf(times, "%d %llu\n", pass_no, (unsigned long long)now);
            if (pass_no)
                dump(log);
            if (pass_no >= keys_n)
                break;
        } else if (pass_no > 0 && (pc == 0xD92A || pc == 0xD965)) {
            end = pc == 0xD92A ? 2 : 3;
            break;
        }
        step();
    }
    fprintf(log, "END %d\n", end);
    return 0;
}
