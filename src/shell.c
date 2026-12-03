/*
 * frank-redneck — the boot shell: a Redneck Rampage sunset. A red-to-amber
 * sky over a tree line, a barbed-wire fence along a dirt field, REDNECK
 * RAMPAGE in rusty sheet-metal letters, the boot log on a nailed-up wooden
 * sign, and a chicken strutting along the fence, stopping now and then to
 * peck; and the error screens (no SD card, missing game data, a fatal game
 * error), drawn into the frame on screen with their own palette until the
 * game shows its first frame. All drawn here, procedurally: no game art.
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * SPDX-License-Identifier: GPL-2.0-or-later
 *
 * The chicken walks in the scanout's frame task, on core 1, so it keeps
 * going while core 0 loads (frank-duke3d's running Duke): once a frame in
 * core 1's loop, not in the interrupt; code and data in SRAM. It draws only
 * in the strip between the sign and the footer, where core 0 never writes,
 * and erases by drawing the background again (bg() is a function of the
 * position).
 */
#include "shell.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "hardware/clocks.h"
#include "hardware/structs/qmi.h"
#include "pico/stdlib.h"

#include "display.h"
#include "font6x8.h"

#ifndef FRANK_RR_VERSION
#define FRANK_RR_VERSION "?"
#endif
#ifndef FRANK_BOARD_NAME
#define FRANK_BOARD_NAME "?"
#endif
#ifndef FRANK_BOARD_ID
#define FRANK_BOARD_ID "?"   /* frank-sdk's target: M2, NA, ... (the name is too long for a line) */
#endif

#define W DISPLAY_W
#define H DISPLAY_H

/* the palette */
enum {
    P_BLACK = 0,
    P_SKY = 1,                  /* 1..16: the sky, dark red at the top to amber */
    P_SKYN = 16,
    P_TREE = 17, P_TREE2, P_FIELD, P_FIELD2, P_POST, P_POST2, P_WIRE,
    P_PLANK = 24, P_PLANK2, P_PLANK3, P_GRAIN, P_NAIL, P_SIGN,
    P_CREAM = 30, P_YELLOW, P_ERRTXT, P_DIM, P_WHITE, P_ERRBAR, P_ORANGE, P_GREY,
    P_TITLE = 40,               /* 40..47: the letters, yellow at the top to rust */
    P_OUTLINE = 48, P_SHADOW,
    P_HEN = 50, P_HEN2, P_COMB, P_BEAK, P_EYE,
    P_NCOL
};
/* what the log and the error screens use */
#define C_TEXT P_CREAM
#define C_HI P_YELLOW
#define C_ERR P_ERRTXT
#define C_DIM P_DIM
#define C_PANEL P_SIGN
#define C_ERRBAR P_ERRBAR
#define C_WHITE P_WHITE

/* layout (320x200) */
#define TITLE_Y 5        /* 8 rows at 3x: to 29 */
#define PX0 10           /* the sign */
#define PY0 36
#define PX1 (W - 10)
#define PY1 140
#define FRAME 7          /* its plank border */
#define STRIP_Y0 PY1     /* the chicken's strip */
#define GROUND_Y 160     /* the field's top row; the chicken's feet on it */
#define FOOT_Y0 170      /* the footer */
#define CW 8             /* the bold font's cell */
#define TX0 (PX0 + FRAME + 4)
#define TX1 (PX1 - FRAME - 4)
#define SUB_Y (PY0 + FRAME + 3)
#define SEP1_Y (SUB_Y + 19)
#define LOG_BOTTOM (PY1 - FRAME - 2)
#define LOG_COLS ((TX1 - TX0) / CW)

static uint8_t *scr;
static int log_y0, log_rows, log_col, log_row;
static uint32_t shown_us;
bool shell_active;

/* ---- The background (core 0 draws it once, core 1 again behind the chicken) ---- */

static uint8_t tree_top[W];     /* the tree line's top row a column (shell_init) */

static uint32_t hash32(uint32_t h) {
    h ^= h >> 16; h *= 0x7feb352du; h ^= h >> 15; h *= 0x846ca68bu; h ^= h >> 16;
    return h;
}

static void trees_init(void) {
    /* a ragged crown line: a few slow waves and a little noise, 112..134 */
    for (int x = 0; x < W; x++) {
        int t = 124;
        t += (int)((hash32((uint32_t)(x / 23)) & 15) - 7);
        t += (int)((hash32((uint32_t)(x / 7) + 77u) & 7) - 3);
        t += (int)(hash32((uint32_t)x + 999u) & 3);
        tree_top[x] = (uint8_t)t;
    }
}

static uint8_t __not_in_flash_func(bg)(int x, int y) {
    if (y >= FOOT_Y0) return P_BLACK;
    if (y >= GROUND_Y) {
        /* the dirt field: two browns in rough furrows */
        return (((x >> 2) + (y >> 1) * 3) % 7 == 0) ? P_FIELD2 : P_FIELD;
    }
    /* the fence: a post every 52 columns, two barbed wires */
    const int px = x % 52;
    if (y >= 138 && px < 3) return px == 2 ? P_POST2 : P_POST;
    if ((y == 145 || y == 153) && ((x + (y == 153 ? 3 : 0)) % 9 != 4)) return P_WIRE;
    if ((y == 144 || y == 146) && (x % 9) == 4) return P_WIRE;        /* the barbs */
    if ((y == 152 || y == 154) && (x % 9) == 1) return P_WIRE;
    if (y >= tree_top[x]) return ((x * 7 + y * 3) % 11 == 0) ? P_TREE2 : P_TREE;
    /* the sky: 16 bands, dithered at their edges */
    int band = y * 16 / 132;
    if (((x + y) & 1) && (y * 16 % 132) > 120 && band < 15) band++;
    return (uint8_t)(P_SKY + (band > 15 ? 15 : band));
}

/* ---- The chicken (core 1, in the frame task) ---- */

/* 16x14, facing right: two walking frames and a peck. W white, w grey
 * (shade), R comb, O beak and legs, K eye. */
static const char hen_src[3][14][17] = {
    {
        "..........RR....",
        ".........RRRR...",
        "........WWWWW...",
        "........WWKWWOO.",
        "...ww...WWWWWO..",
        "..wwww..WWWW....",
        ".wwWWWWWWWWW....",
        "wwWWWWWWWWWW....",
        "wwWWWWwwWWWW....",
        ".wWWWWWwwWW.....",
        "..wWWWWWWW......",
        "....O...O.......",
        "....O....O......",
        "...OO....OO.....",
    },
    {
        "..........RR....",
        ".........RRRR...",
        "........WWWWW...",
        "........WWKWWOO.",
        "...ww...WWWWWO..",
        "..wwww..WWWW....",
        ".wwWWWWWWWWW....",
        "wwWWWWWWWWWW....",
        "wwWWWWwwWWWW....",
        ".wWWWWWwwWW.....",
        "..wWWWWWWW......",
        ".....O.O........",
        ".....OO.........",
        "....OO.O........",
    },
    {
        "................",
        "................",
        "................",
        "...ww...........",
        "..wwww..........",
        ".wwWWWWWWWW.....",
        "wwWWWWWWWWWWRR..",
        "wwWWWWwwWWWWWRR.",
        ".wWWWWWwwWWWWWW.",
        "..wWWWWWWWWWKWW.",
        "...WWWWWW..WWWOO",
        "....O...O....OO.",
        "....O...O.......",
        "...OO...OO......",
    },
};
#define HEN_W 16
#define HEN_H 14
#define HEN_Y (GROUND_Y - HEN_H + 1)

static uint8_t hen_pix[3][HEN_H][HEN_W];   /* palette indices, 0 clear: SRAM for core 1 */

static struct {
    int x;
    unsigned t;
    int frame;
    int peck;                   /* frames of pecking left */
    uint8_t *f;
} hen;

static void __not_in_flash_func(hen_draw)(uint8_t *f, int x0, int frame, bool erase) {
    for (int r = 0; r < HEN_H; r++)
        for (int c = 0; c < HEN_W; c++) {
            const int x = x0 + c, y = HEN_Y + r;
            if ((unsigned)x >= W) continue;
            const uint8_t p = hen_pix[frame][r][c];
            if (!p) continue;
            f[y * W + x] = erase ? bg(x, y) : p;
        }
}

static void __not_in_flash_func(hen_frame)(void) {
    uint8_t *f = hen.f;
    if (!f) return;
    hen.t++;
    if (hen.peck) {
        /* head down and up again every 8 frames */
        const int fr = ((hen.peck >> 3) & 1) ? 2 : 0;
        if (fr != hen.frame) { hen_draw(f, hen.x, hen.frame, true); hen.frame = fr; hen_draw(f, hen.x, fr, false); }
        if (--hen.peck == 0) { hen_draw(f, hen.x, hen.frame, true); hen.frame = 0; hen_draw(f, hen.x, 0, false); }
        return;
    }
    if ((hen.t & 1) == 0) {
        hen_draw(f, hen.x, hen.frame, true);
        hen.x++;
        if (hen.x >= W) hen.x = -HEN_W - 30;
        if ((hen.t & 7) == 0) hen.frame ^= 1;
        hen_draw(f, hen.x, hen.frame, false);
        if ((hen.t % 230u) == 0 && hen.x > 10 && hen.x < W - 40) hen.peck = 48;
    }
}

static void hen_stop(void) {
    display_set_frame_task(NULL);
    hen.f = NULL;
}

static void hen_start(uint8_t *f) {
    static const char codes[] = "WwROK";
    static const uint8_t cols[] = { P_HEN, P_HEN2, P_COMB, P_BEAK, P_EYE };
    for (int fr = 0; fr < 3; fr++)
        for (int r = 0; r < HEN_H; r++)
            for (int c = 0; c < HEN_W; c++) {
                const char *k = strchr(codes, hen_src[fr][r][c]);
                hen_pix[fr][r][c] = (k && hen_src[fr][r][c] != '.') ? cols[k - codes] : 0;
            }
    if (!hen.t) hen.x = 20;
    hen.frame = 0;
    hen.peck = 0;
    hen.f = f;
    hen_draw(f, hen.x, 0, false);
    display_set_frame_task(hen_frame);
}

/* ---- Drawing ---- */

static void fill(int x0, int y0, int x1, int y1, uint8_t c) {
    for (int y = y0; y < y1; y++) memset(scr + y * W + x0, c, (size_t)(x1 - x0));
}

static void put(int x, int y, uint8_t c) {
    if ((unsigned)x < W && (unsigned)y < H) scr[y * W + x] = c;
}

static uint8_t pal_rgb[256 * 3];

static void setc(int i, int r, int g, int b) {
    pal_rgb[i * 3] = (uint8_t)r; pal_rgb[i * 3 + 1] = (uint8_t)g; pal_rgb[i * 3 + 2] = (uint8_t)b;
}

static void palette(void) {
    memset(pal_rgb, 0, sizeof(pal_rgb));
    /* the sky: E1L1's sunset, dark red at the top to amber at the horizon */
    for (int i = 0; i < 16; i++) {
        const int t = i * 255 / 15;
        setc(P_SKY + i, 96 + t * 159 / 255, 8 + t * t / 400, 4 + t / 16);
    }
    setc(P_TREE, 12, 18, 8);   setc(P_TREE2, 26, 34, 14);
    setc(P_FIELD, 70, 42, 20); setc(P_FIELD2, 52, 30, 14);
    setc(P_POST, 92, 60, 34);  setc(P_POST2, 54, 34, 18);  setc(P_WIRE, 120, 116, 108);
    setc(P_PLANK, 168, 112, 62); setc(P_PLANK2, 140, 90, 48); setc(P_PLANK3, 112, 70, 36);
    setc(P_GRAIN, 86, 52, 26);  setc(P_NAIL, 200, 200, 196); setc(P_SIGN, 34, 20, 10);
    setc(P_CREAM, 244, 226, 186); setc(P_YELLOW, 255, 210, 60); setc(P_ERRTXT, 255, 110, 80);
    setc(P_DIM, 178, 150, 112);   setc(P_WHITE, 255, 255, 255); setc(P_ERRBAR, 150, 24, 16);
    setc(P_ORANGE, 255, 150, 60); setc(P_GREY, 150, 150, 150);
    for (int i = 0; i < 8; i++)     /* the letters: yellow, orange, rust */
        setc(P_TITLE + i, 255 - i * 10, 220 - i * 24, 80 - i * 9);
    setc(P_OUTLINE, 28, 10, 4); setc(P_SHADOW, 50, 6, 2);
    setc(P_HEN, 250, 250, 244); setc(P_HEN2, 190, 186, 176); setc(P_COMB, 220, 30, 24);
    setc(P_BEAK, 250, 170, 30); setc(P_EYE, 10, 10, 10);
    display_set_palette(pal_rgb, 0, 256);
    display_palette_sync();   /* the screen is drawn without a present */
}

/* A row of the 6x8 font a pixel bolder: each stroke widened to the right,
 * but never into a one-pixel gap */
static uint8_t bold_row(uint8_t b) {
    return (uint8_t)(b | ((b >> 1) & ~(b << 1)));
}

/* the bold font: the 6x8 one with every stroke a pixel wider, in 8x8 cells */
static void glyph(int x, int y, char ch, uint8_t c) {
    if (x < 0 || x + 7 > W || y < 0 || y + 8 > H) return;   /* off the screen: not drawn */
    unsigned u = (unsigned char)ch;
    const uint8_t *g = font6x8[(u >= 32 && u < 127) ? u - 32 : '?' - 32];
    for (int r = 0; r < 8; r++) {
        const uint8_t b = bold_row(g[r]);
        for (int k = 0; k < 7; k++)
            if (b & (0x80 >> k)) scr[(y + r) * W + x + k] = c;
    }
}

static void text(int x, int y, const char *s, uint8_t c) {
    for (; *s; s++, x += CW) glyph(x, y, *s, c);
}

static void text_center(int y, const char *s, uint8_t c) {
    text((W - CW * (int)strlen(s) + 1) / 2, y, s, c);
}

/* The title: the bold font at 2x wide, 3x high, in rusty sheet metal (a
 * yellow-to-rust gradient with a few rust spots), a dark outline and a
 * drop shadow down-right. */
#define T_SX 2
#define T_SY 3
static bool title_bit(const char *s, int n, int tx, int ty) {
    if (tx < 0 || ty < 0 || ty >= 8 * T_SY || tx >= n * CW * T_SX) return false;
    const int ci = tx / (CW * T_SX), k = (tx % (CW * T_SX)) / T_SX;
    if (k >= 7) return false;
    const uint8_t *g = font6x8[(unsigned char)s[ci] - 32];
    const uint8_t b = bold_row(g[ty / T_SY]);
    return (b & (0x80 >> k)) != 0;
}

static void title(const char *s, int x0) {
    const int n = (int)strlen(s), tw = n * CW * T_SX, th = 8 * T_SY;
    for (int ty = -2; ty < th + 4; ty++)
        for (int tx = -2; tx < tw + 4; tx++) {
            const int x = x0 + tx, y = TITLE_Y + ty;
            if (title_bit(s, n, tx, ty)) {
                int g = ty * 8 / th;
                if ((hash32((uint32_t)(x * 131 + y * 71)) & 31) == 0) g = 7;   /* rust */
                put(x, y, (uint8_t)(P_TITLE + (g > 7 ? 7 : g)));
                continue;
            }
            bool edge = false;
            for (int dy = -2; dy <= 2 && !edge; dy++)
                for (int dx = -2; dx <= 2; dx++)
                    if (title_bit(s, n, tx + dx, ty + dy)) { edge = true; break; }
            if (edge) { put(x, y, P_OUTLINE); continue; }
            if (title_bit(s, n, tx - 3, ty - 3) || title_bit(s, n, tx - 4, ty - 4)) put(x, y, P_SHADOW);
        }
}

/* the sign: horizontal planks with grain and dark gaps, a nail at each
 * corner, the log's board inside */
static void plank_rect(int x0, int y0, int x1, int y1) {
    for (int y = y0; y < y1; y++) {
        const int r = (y - y0) % 13, row = (y - y0) / 13;
        for (int x = x0; x < x1; x++) {
            uint8_t c = (row & 1) ? P_PLANK2 : P_PLANK;
            if (r == 12) c = P_GRAIN;
            else if (r == 0) c = P_PLANK3;
            else if (((x + row * 37) % 61) < 2 && r > 2 && r < 10) c = P_GRAIN;   /* knots */
            else if ((hash32((uint32_t)(x / 9 + row * 1000)) & 7) == 0 && (r == 4 || r == 8)) c = P_PLANK3;   /* grain */
            scr[y * W + x] = c;
        }
    }
}

static void nail(int x, int y) {
    put(x, y, P_NAIL); put(x + 1, y, P_NAIL); put(x, y + 1, P_NAIL); put(x + 1, y + 1, P_GREY);
}

static void separator(int y) {
    fill(TX0, y, TX1, y + 1, P_PLANK2);
}

static void panel(void) {
    plank_rect(PX0, PY0, PX1, PY1);
    fill(PX0 + FRAME - 1, PY0 + FRAME - 1, PX1 - FRAME + 1, PY1 - FRAME + 1, P_GRAIN);
    fill(PX0 + FRAME, PY0 + FRAME, PX1 - FRAME, PY1 - FRAME, C_PANEL);
    nail(PX0 + 2, PY0 + 2); nail(PX1 - 4, PY0 + 2); nail(PX0 + 2, PY1 - 4); nail(PX1 - 4, PY1 - 4);
}

static void footer(const char *hint) {
    char line[64];
    if (hint) {
        text_center(FOOT_Y0 + 2, hint, C_HI);
    } else {
        const unsigned sys = (unsigned)(clock_get_hz(clk_sys) / 1000000);
        const unsigned psram = sys / ((qmi_hw->m[1].timing & QMI_M1_TIMING_CLKDIV_BITS) >> QMI_M1_TIMING_CLKDIV_LSB);
        const unsigned flash = sys / ((qmi_hw->m[0].timing & QMI_M0_TIMING_CLKDIV_BITS) >> QMI_M0_TIMING_CLKDIV_LSB);
        snprintf(line, sizeof(line), "%s CPU %u PSRAM %u FLASH %u", FRANK_BOARD_ID, sys, psram, flash);
        text_center(FOOT_Y0 + 2, line, P_DIM);
    }
    text_center(FOOT_Y0 + 11, "Port (c) 2026 Mikhail Matveev", P_CREAM);
    text_center(FOOT_Y0 + 20, "github.com/rh1tech/frank-redneck", P_ORANGE);
}

/* The whole screen; with an error, a red bar over the log. */
static void screen(const char *error, const char *hint) {
    hen_stop();
    scr = display_front();
    palette();
    if (!tree_top[0]) trees_init();
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) scr[y * W + x] = bg(x, y);
    static const char name[] = "REDNECK RAMPAGE";
    const int tw = (int)(sizeof(name) - 1) * CW * T_SX - T_SX;
    title(name, (W - tw) / 2);
    panel();
    text_center(SUB_Y, "FRANK-REDNECK " FRANK_RR_VERSION " FOR RP2350", P_YELLOW);
    text_center(SUB_Y + 9, "(C) 1997 XATRIX / INTERPLAY", P_DIM);
    separator(SEP1_Y);
    log_y0 = SEP1_Y + 3;
    if (error) {
        fill(TX0, log_y0, TX1, log_y0 + 11, C_ERRBAR);
        text_center(log_y0 + 2, error, C_WHITE);
        log_y0 += 13;
    }
    log_rows = (LOG_BOTTOM - log_y0) / 9;
    log_col = log_row = 0;
    footer(hint);
    hen_start(scr);
    shell_active = true;
}

void shell_welcome(void) {
    screen(NULL, NULL);
    shown_us = time_us_32();
}

void shell_error(const char *title_text, const char *hint) {
    screen(title_text, hint);
}

void shell_end(unsigned min_ms) {
    while (time_us_32() - shown_us < min_ms * 1000u) tight_loop_contents();
}

/* The game's first frame: hand the screen and the palette over. */
void shell_release(const uint8_t *game_rgb) {
    if (!shell_active) return;
    hen_stop();
    scr = NULL;
    shell_active = false;
    if (game_rgb) display_set_palette(game_rgb, 0, 256);
}

/* ---- The log ---- */

static void log_scroll(void) {
    /* the log's columns only: around the sign are the title and the chicken */
    for (int y = log_y0; y < log_y0 + 9 * (log_rows - 1); y++)
        memmove(scr + y * W + TX0, scr + (y + 9) * W + TX0, (size_t)(TX1 - TX0));
    fill(TX0, log_y0 + 9 * (log_rows - 1), TX1, log_y0 + 9 * log_rows, C_PANEL);
    log_row = log_rows - 1;
}

static void log_newline(void) {
    log_col = 0;
    if (++log_row >= log_rows) log_scroll();
}

static void log_putc(char ch, uint8_t c) {
    if (ch == '\n') { log_newline(); return; }
    if (ch == '\r') {
        log_col = 0;
        fill(TX0, log_y0 + log_row * 9, TX1, log_y0 + log_row * 9 + 9, C_PANEL);
        return;
    }
    if (log_col >= LOG_COLS) log_newline();
    const int x = TX0 + log_col * CW, y = log_y0 + log_row * 9;
    fill(x, y, x + CW, y + 9, C_PANEL);
    glyph(x, y, ch, c);
    log_col++;
}

static void log_text(uint8_t c, const char *buf) {
    if (!scr) return;
    for (const char *s = buf; *s;) {     /* word wrap */
        if (*s != ' ' && *s != '\n' && *s != '\r') {
            int n = 0;
            while (s[n] && s[n] != ' ' && s[n] != '\n' && s[n] != '\r') n++;
            if (log_col > 0 && log_col + n > LOG_COLS) log_newline();
            while (n--) log_putc(*s++, c);
        } else {
            if (*s == ' ' && log_col >= LOG_COLS) log_newline();
            else log_putc(*s, c);
            s++;
        }
    }
}

static void log_vprint(uint8_t c, const char *fmt, va_list ap) {
    char buf[256];
    vsnprintf(buf, sizeof(buf), fmt, ap);
    fputs(buf, stdout);
    log_text(c, buf);
}

void shell_puts_quiet(const char *s) {
    log_text(C_DIM, s);
}

void shell_printf(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    log_vprint(C_TEXT, fmt, ap);
    va_end(ap);
}

void shell_highlight(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    log_vprint(C_HI, fmt, ap);
    va_end(ap);
}

void shell_errorf(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    log_vprint(C_ERR, fmt, ap);
    va_end(ap);
}
