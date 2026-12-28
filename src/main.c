/* Start-up, then the game: the order of its scenes, and the time. */
#include <stdint.h>
#include <string.h>
#include <arch/zxn.h>
#include <intrinsic.h>

#include "mem/mem.h"
#include "game.h"

#define VIEW    SP_BANK16(BANK_VIEW)
#define RULES   SP_BANK16(BANK_RULES)

/* Texts of the original, and the characters in them that change. */
#define TEXT_WON       0xD913
#define TEXT_KEYS      0xDEFD
#define KEYS_FIRST     0xDF24       /* a character every 22 */
#define TEXT_ANY_NAME  0xE039       /* 21 characters for LINE_NAME */
#define TEXT_USE       0xE04E
#define TEXT_SPEED     0xE474
#define MARK_SPEED     0xE49D
#define TEXT_PEOPLE    0xE4A0
#define MARK_PEOPLE    0xE4B6
#define TEXT_RIVALS    0xE4B9
#define MARK_RIVALS    0xE4D1
#define TEXT_SCORES    0xE563
#define SCORE_LAST     0xE5E6       /* the 6 digits of the last score. The name is 7 before */
#define SCORE_EACH     19
#define LINE_NAME      0xE5EF
#define TEXT_MENU      0xE6F8
#define MARK_SINCLAIR  0xE74F
#define MARK_KEYBOARD  0xE727
#define TEXT_OVER      0xE787
#define TEXT_ANY       0xE79E
#define TEXT_WAIT      0xEC02
#define TEXT_START     0xEC15
#define TUNE_END       0xD957

uint8_t best[3];                    /* of today, in the panel: BCD */

/* The time since the last pass, and how long that pass takes, in 1/256 of a frame of
 * the original, which has 50 a second. */
uint16_t elapsed;
uint16_t pass_long;
uint8_t pass_no;                    /* counts the passes that began to show */
static uint8_t last_tick;

/* sp.py audit knows sp_far16, so the names of the bank stay in its arguments. */
#define view(f)   sp_far16(f, VIEW)
#define text(at)  sp_far16_ptr(text_put, (void *)(at), VIEW)

/* The next picture: where everything is at this part of the pass. */
static void picture(void)
{
    uint16_t part = elapsed;

    part = part >= pass_long ? 256 : (uint16_t)(((uint32_t)part << 8) / pass_long);
    sp_far16_ptr(view_make, (void *)part, VIEW);
    tick_wait();
    /* A picture that took longer than a frame does not make the game slower. */
    for (; last_tick != ticks; ++last_tick)
        elapsed += frame_long;
}

static uint8_t rules_pass(uint8_t k) { return (uint8_t)(uint16_t)sp_far16_u8(race_pass, k, RULES); }

/* A race, from the walk to the start to its end. */
static uint8_t race(void)
{
    uint8_t r, n, heard_n, heard[NOTES_MAX];
    uint16_t length;

    elapsed = 0;
    pass_long = 256;
    last_tick = ticks;
    for (;;) {
        r = rules_pass(keys_read());
        if (r == PASS_ASK) {
            view(view_flip);
            sp_far16_ptr(view_make, (void *)256, VIEW);
            tick_wait();
            text(TEXT_START);
            key_wait();
            view(text_window);
            r = rules_pass(keys_read() | 0x80);
            elapsed = 0;
            pass_long = 1;
            last_tick = ticks;
        }
        heard_n = notes_n;
        for (n = 0; n != heard_n; ++n)
            heard[n] = notes[n];
        length = (uint16_t)sp_far16(pass_time, RULES);
        if (r == PASS_ON)
            view(view_pass);
        do
            picture();
        while (elapsed < pass_long);
        if (r != PASS_ON)
            break;
        elapsed -= pass_long;
        if (elapsed > 512)
            elapsed = 512;
        pass_long = length;
        ++pass_no;
        view(view_flip);
        for (n = 0; n != heard_n; ++n)
            sound_note(heard[n], 1);
        view(panel_draw);
    }
    ZXN_NEXTREG(REG_FALLBACK_COLOR, 0);
    view(panel_draw);
    for (n = 0; n != heard_n; ++n)
        sound_note(heard[n], 1);
    return r;
}

/* Six tones. The original plays each one ten times. */
static void tune_end(void)
{
    uint16_t a;
    uint8_t n;

    for (a = TUNE_END; (n = orig8(a)) != 0; ++a)
        sound_note(n, 10);
    sound_wait();
}

static void race_start(void)
{
    view(view_fade);
    view(view_room);
    view(panel_draw);
    text(TEXT_WAIT);
    sp_far16_u8(level_new, ZXN_READ_REG(REG_ACTIVE_VIDEO_LINE_L) & 3, RULES);
    view(text_window);
    view(view_race);
    view(panel_draw);
}

static void race_won(void)
{
    while (sp_far16(face_next, RULES)) {
        view(panel_draw);
        sound_note(0x64, 1);
        sound_wait();
        frames_wait(4);
    }
    text(TEXT_WON);
    tune_end();
    text(TEXT_ANY);
    key_wait();
    level = (level + 1) & 7;
}

/* ---- the scores ---- */

static void score_copy(uint16_t from, uint16_t to, uint8_t n)
{
    for (; n; --n)
        orig_put(to++, orig8(from++));
}

static void name_enter(uint16_t at)
{
    uint8_t n, k, letter = 0;

    score_copy(TEXT_USE, LINE_NAME, 21);
    orig_put(at, 'A');
    for (n = 1; n != 4; ++n)
        orig_put(at + n, ' ');
    view(view_black);
    for (;;) {
        text(TEXT_SCORES);
        sound_note(0x64, 1);
        sound_wait();
        frames_wait(3);
        do {
            tick_wait();
            k = keys_read();
        } while (!(k & (KEY_FIRE | KEY_UP | KEY_DOWN)) && !(k & KEY_LEFT && letter));
        n = orig8(at + letter);
        if (k & KEY_FIRE) {
            if (letter == 3)
                break;
            ++letter;
            orig_put(at + letter, n);
        } else if (k & KEY_UP)
            orig_put(at + letter, n + 1 >= 'Z' + 1 ? '@' : n + 1);
        else if (k & KEY_DOWN)
            orig_put(at + letter, n - 1 < '@' ? 'Z' : n - 1);
        else {
            orig_put(at + letter, '@');
            --letter;
        }
        frames_wait(4);
    }
    score_copy(TEXT_ANY_NAME, LINE_NAME, 21);
}

static void score_enter(void)
{
    uint8_t digits[6], n, k, better = 0;
    uint16_t at = SCORE_LAST;

    for (n = 0; n != 3; ++n) {
        digits[n * 2] = '0' + (score[n] >> 4);
        digits[n * 2 + 1] = '0' + (score[n] & 15);
    }
    for (; better != 6; ++better, at -= SCORE_EACH) {
        for (n = 0; n != 6 && digits[n] == orig8(at + n); ++n)
            ;
        if (n != 6 && digits[n] < orig8(at + n))
            break;
    }
    if (better == 6)
        for (n = 0; n != 3; ++n)
            best[n] = score[n];
    if (!better)
        return;
    at = SCORE_LAST;
    for (k = better; k != 1; --k, at -= SCORE_EACH)
        score_copy(at - SCORE_EACH - 7, at - 7, 13);
    for (n = 0; n != 6; ++n)
        orig_put(at + n, digits[n]);
    name_enter(at - 7);
    view(view_fade);
}

static void scores_show(void)
{
    view(view_fade);
    view(view_black);
    text(TEXT_SCORES);
    key_wait();
    view(view_fade);
}

/* ---- the menu ---- */

/* The original asks for each key with a tone, and takes no key twice. */
static void keys_ask(void)
{
    uint8_t n, k, c;

    for (n = 0x96; n >= 0x64; n -= 10)
        for (k = n; k >= 0x50; k -= 10)
            sound_note(k, 1);
    sound_wait();
    view(view_fade);
    view(view_black);
    for (n = 0; n != 5; ++n)
        orig_put(KEYS_FIRST + n * 22, '?');
    text(TEXT_KEYS);
    for (n = 0; n != 5; ++n) {
        do {
            c = key_wait();
            for (k = 0; k != n && orig8(KEYS_FIRST + k * 22) != c; ++k)
                ;
        } while (k != n);
        keys[n][0] = key_row;
        keys[n][1] = key_bit;
        orig_put(KEYS_FIRST + n * 22, c);
        text(TEXT_KEYS);
        sound_note(0x64, 1);
        sound_wait();
    }
    frames_wait(20);
}

static uint8_t option_ask(uint16_t at, uint16_t mark, uint8_t most)
{
    uint8_t c, n;

    orig_put(mark, '?');
    text(at);
    do
        c = key_wait();
    while (c < '1' || c > '0' + most);
    orig_put(mark, c);
    text(at);
    for (n = 0x78; n < 0x8C; n += 5)
        sound_note(n, 1);
    sound_wait();
    frames_wait(22);
    return c - '0';
}

static void options_ask(void)
{
    static const uint8_t people[3] = { 4, 10, 20 };

    view(view_fade);
    view(view_black);
    opt_fast = option_ask(TEXT_SPEED, MARK_SPEED, 2) - 1;
    opt_people = people[option_ask(TEXT_PEOPLE, MARK_PEOPLE, 3) - 1];
    opt_rivals = option_ask(TEXT_RIVALS, MARK_RIVALS, 4);
}

static void menu(void)
{
    uint8_t c;

    for (;;) {
        view(view_menu);
        text(TEXT_MENU);
        music_play();
        while (key_down())
            tick_wait();
        do {
            tick_wait();
            c = key_down();
        } while (c < '0' || c > '4');
        music_stop();
        switch (c) {
        case '0':
            return;
        case '1':
        case '3':
            keys_set(c == '3');
            orig_put(MARK_KEYBOARD, c == '1' ? 'X' : ' ');
            orig_put(MARK_SINCLAIR, c == '3' ? 'X' : ' ');
            break;
        case '2':
            keys_ask();
            break;
        case '4':
            scores_show();
        }
    }
}

int main(void)
{
    uint8_t r;

    intrinsic_di();
    ZXN_NEXTREG(REG_TURBO_MODE, 0x03);      /* 28 MHz */
    sp_far8(boot_run, SPO_PAGE_BOOT);
    load_group(GROUP_GAME);
    load_group(GROUP_MAPS);
    sp_far16(view_start, VIEW);
    /* No file is read from here on, so the ROM is not needed. */
    ZXN_WRITE_MMU1(PAGE_LOW);
    memset(SP_PTR(0x2000), 0, 0x2000);
    sys_start();
    keys_set(0);
    frames_wait(100);
    view(view_fade);
    for (;;) {
        menu();
        options_ask();
        sp_far16(game_new, RULES);
        do {
            race_start();
            r = race();
            if (r == PASS_WON)
                race_won();
        } while (r == PASS_WON);
        text(TEXT_OVER);
        tune_end();
        text(TEXT_ANY);
        key_wait();
        view(view_fade);
        score_enter();
    }
}
