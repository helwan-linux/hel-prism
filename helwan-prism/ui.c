#include "game.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define PI 3.14159265358979323846
#define HUD_H 60.0
#define VIEW_H (BOARD_H + HUD_H)
#define MAX_LEVELS 100
#define PER_WORLD 10
#define MAX_UNDO 128
#define MAX_PARTICLES 220

typedef enum { SCR_MENU, SCR_PLAY } Screen;
typedef struct { int piece; double x, y, a; } Undo;
typedef struct { double x, y, vx, vy, life; Hue hue; } Particle;

static struct {
    Screen screen;
    char dir[512], save[512];
    int count, unlocked, index, page;
    int stars[MAX_LEVELS];
    Level lv;
    int drag, hover, hint, moves;
    int wheeled;    /* piece of the last wheel turn: more notches are the same move */
    bool rotating, hinted, scored;
    double grab_x, grab_y, clock;
    Undo before, undo[MAX_UNDO];
    int nundo;
    Particle parts[MAX_PARTICLES];
    double scale, off_x, off_y;
} ui;

static const double HUES[][3] = {
    {0.75, 0.97, 1.00}, {1.00, 0.25, 0.35}, {0.25, 1.00, 0.45}, {0.30, 0.55, 1.00}, {1.00, 0.85, 0.20}
};
/* one accent per world */
static const double ACCENTS[][3] = {
    {0.20, 0.85, 0.95}, {0.95, 0.45, 0.85}, {1.00, 0.65, 0.20}, {0.45, 0.95, 0.50}, {0.55, 0.55, 1.00},
    {1.00, 0.40, 0.40}, {0.95, 0.90, 0.35}, {0.35, 0.95, 0.80}, {0.75, 0.50, 1.00}, {1.00, 1.00, 1.00}
};

static void level_path(int i, char *out, size_t n) { snprintf(out, n, "%s/%03d.lvl", ui.dir, i + 1); }

static void save_progress(void) {
    FILE *f = fopen(ui.save, "w");
    if (!f) return;
    fprintf(f, "%d\n", ui.unlocked);
    for (int i = 0; i < MAX_LEVELS; i++) fprintf(f, "%d ", ui.stars[i]);
    fclose(f);
}

void ui_init(const char *level_dir, const char *save_path) {
    memset(&ui, 0, sizeof ui);
    snprintf(ui.dir, sizeof ui.dir, "%s", level_dir);
    snprintf(ui.save, sizeof ui.save, "%s", save_path);
    while (ui.count < MAX_LEVELS) {
        char p[600];
        level_path(ui.count, p, sizeof p);
        FILE *f = fopen(p, "r");
        if (!f) break;
        fclose(f);
        ui.count++;
    }
    FILE *f = fopen(ui.save, "r");
    if (f) {
        if (fscanf(f, "%d", &ui.unlocked) != 1) ui.unlocked = 0;
        for (int i = 0; i < MAX_LEVELS; i++)
            if (fscanf(f, "%d", &ui.stars[i]) != 1) break;
        fclose(f);
    }
    if (ui.unlocked < 0 || ui.unlocked >= MAX_LEVELS) ui.unlocked = 0;
    if (getenv("HELPRISM_UNLOCK")) ui.unlocked = ui.count - 1;   /* for testing levels */
    ui.page = ui.unlocked / PER_WORLD;
    ui.drag = ui.hover = ui.hint = -1;
    ui.scale = 1;
}

static void open_level(int i) {
    char p[600];
    level_path(i, p, sizeof p);
    if (i < 0 || i >= ui.count || !level_load(&ui.lv, p)) { ui.screen = SCR_MENU; return; }
    ui.index = i;
    ui.page = i / PER_WORLD;
    ui.screen = SCR_PLAY;
    ui.drag = ui.hover = ui.hint = -1;
    ui.moves = ui.nundo = 0;
    ui.wheeled = -1;
    ui.hinted = ui.scored = false;
    memset(ui.parts, 0, sizeof ui.parts);
}

static int par(void) {
    int n = 0;
    for (int i = 0; i < ui.lv.n; i++) {
        const Item *it = &ui.lv.items[i];
        if (is_piece(it) && it->lock != 'F') n += it->lock == 'M' ? 2 : 1;
    }
    return n + 2;
}

static void spark(double x, double y, Hue h) {
    for (int i = 0; i < MAX_PARTICLES; i++) {
        Particle *p = &ui.parts[i];
        if (p->life > 0) continue;
        double a = (rand() % 628) / 100.0, v = 20 + rand() % 80;
        *p = (Particle){x, y, cos(a) * v, sin(a) * v, 0.3 + (rand() % 40) / 100.0, h};
        return;
    }
}

void ui_tick(double dt) {
    ui.clock += dt;
    for (int i = 0; i < MAX_PARTICLES; i++) {
        Particle *p = &ui.parts[i];
        if (p->life <= 0) continue;
        p->life -= dt;
        p->x += p->vx * dt;
        p->y += p->vy * dt;
    }
    if (ui.screen != SCR_PLAY) return;
    level_step(&ui.lv, dt);
    for (int i = 0; i < ui.lv.nsegs; i++) {
        Seg *s = &ui.lv.segs[i];
        bool at_edge = s->x2 < 1 || s->y2 < 1 || s->x2 > BOARD_W - 1 || s->y2 > BOARD_H - 1;
        if (!at_edge && rand() % 12 == 0) spark(s->x2, s->y2, s->hue);
    }
    if (ui.lv.won && !ui.scored) {
        ui.scored = true;
        ui.drag = -1;
        int stars = 1 + (ui.moves <= par()) + (!ui.hinted && ui.lv.time <= ui.lv.limit / 2);
        if (stars > ui.stars[ui.index]) ui.stars[ui.index] = stars;
        if (ui.index + 1 > ui.unlocked && ui.index + 1 < ui.count) ui.unlocked = ui.index + 1;
        save_progress();
        for (int i = 0; i < ui.lv.n; i++)
            if (ui.lv.items[i].kind == IT_TARGET)
                for (int k = 0; k < 50; k++) spark(ui.lv.items[i].x, ui.lv.items[i].y, ui.lv.items[i].hue);
    }
    if (ui.lv.lost) ui.drag = -1;
}

/* ---------------- drawing ---------------- */

static void rgb(cairo_t *cr, const double c[3], double a) { cairo_set_source_rgba(cr, c[0], c[1], c[2], a); }

static void line(cairo_t *cr, double x1, double y1, double x2, double y2, double w) {
    cairo_set_line_width(cr, w);
    cairo_move_to(cr, x1, y1);
    cairo_line_to(cr, x2, y2);
    cairo_stroke(cr);
}

static void circle(cairo_t *cr, double x, double y, double r) {
    cairo_new_sub_path(cr);
    cairo_arc(cr, x, y, r, 0, 2 * PI);
}

static void glow(cairo_t *cr, double x, double y, double r, const double c[3], double a) {
    cairo_pattern_t *p = cairo_pattern_create_radial(x, y, 0, x, y, r);
    cairo_pattern_add_color_stop_rgba(p, 0, c[0], c[1], c[2], a);
    cairo_pattern_add_color_stop_rgba(p, 1, c[0], c[1], c[2], 0);
    cairo_set_source(cr, p);
    circle(cr, x, y, r);
    cairo_fill(cr);
    cairo_pattern_destroy(p);
}

static void text(cairo_t *cr, const char *s, double x, double y, double size, int align, bool bold) {
    cairo_select_font_face(cr, "Sans", CAIRO_FONT_SLANT_NORMAL,
                           bold ? CAIRO_FONT_WEIGHT_BOLD : CAIRO_FONT_WEIGHT_NORMAL);
    cairo_set_font_size(cr, size);
    cairo_text_extents_t e;
    cairo_text_extents(cr, s, &e);
    cairo_move_to(cr, x - e.x_advance * align / 2.0, y);
    cairo_show_text(cr, s);
}

static void star(cairo_t *cr, double x, double y, double r, bool full) {
    for (int i = 0; i < 10; i++) {
        double a = -PI / 2 + i * PI / 5, d = i % 2 ? r * 0.45 : r;
        if (i == 0) cairo_move_to(cr, x + cos(a) * d, y + sin(a) * d);
        else cairo_line_to(cr, x + cos(a) * d, y + sin(a) * d);
    }
    cairo_close_path(cr);
    cairo_set_source_rgba(cr, 1.0, 0.82, 0.25, full ? 1.0 : 0.18);
    cairo_fill(cr);
}

static void draw_backdrop(cairo_t *cr, const double acc[3]) {
    cairo_set_source_rgb(cr, 0.025, 0.030, 0.065);
    cairo_rectangle(cr, 0, 0, BOARD_W, VIEW_H);
    cairo_fill(cr);
    glow(cr, 180, 120, 520, acc, 0.09);
    glow(cr, 880, 700, 480, acc, 0.07);
    rgb(cr, acc, 0.13);
    for (double x = GRID * 2; x < BOARD_W; x += GRID * 2)
        for (double y = GRID * 2; y < VIEW_H; y += GRID * 2) circle(cr, x, y, 1.3);
    cairo_fill(cr);
}

static void draw_mirror(cairo_t *cr, const Item *it, double x, double y, double a, double alpha) {
    double hx = cos(a * PI / 180) * MIRROR_LEN / 2, hy = sin(a * PI / 180) * MIRROR_LEN / 2;
    cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
    if (it->kind == IT_SPLIT) {
        double dash[] = {10, 7};
        cairo_set_source_rgba(cr, 0.35, 1.0, 0.85, 0.35 * alpha);
        line(cr, x - hx, y - hy, x + hx, y + hy, 12);
        cairo_set_dash(cr, dash, 2, 0);
        cairo_set_source_rgba(cr, 0.8, 1.0, 0.95, alpha);
        line(cr, x - hx, y - hy, x + hx, y + hy, 4);
        cairo_set_dash(cr, NULL, 0, 0);
    } else {
        cairo_set_source_rgba(cr, 0.30, 0.36, 0.55, alpha);
        line(cr, x - hx, y - hy, x + hx, y + hy, 11);
        cairo_set_source_rgba(cr, 0.88, 0.93, 1.0, alpha);
        line(cr, x - hx, y - hy, x + hx, y + hy, 4);
    }
}

static void draw_prism(cairo_t *cr, double x, double y, double alpha) {
    for (int i = 0; i < 3; i++) {
        double a = -PI / 2 + i * 2 * PI / 3;
        if (i == 0) cairo_move_to(cr, x + cos(a) * 24, y + sin(a) * 24);
        else cairo_line_to(cr, x + cos(a) * 24, y + sin(a) * 24);
    }
    cairo_close_path(cr);
    cairo_set_source_rgba(cr, 0.75, 0.55, 1.0, 0.35 * alpha);
    cairo_fill_preserve(cr);
    cairo_set_source_rgba(cr, 0.92, 0.85, 1.0, alpha);
    cairo_set_line_width(cr, 2.5);
    cairo_stroke(cr);
}

static void draw_beams(cairo_t *cr) {
    cairo_save(cr);
    cairo_set_operator(cr, CAIRO_OPERATOR_ADD);
    cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
    for (int i = 0; i < ui.lv.nsegs; i++) {
        Seg *s = &ui.lv.segs[i];
        const double *c = HUES[s->hue];
        double k = 0.4 + 0.6 * s->power;
        rgb(cr, c, 0.07 * k); line(cr, s->x1, s->y1, s->x2, s->y2, 18);
        rgb(cr, c, 0.20 * k); line(cr, s->x1, s->y1, s->x2, s->y2, 8);
        rgb(cr, c, 0.90 * k); line(cr, s->x1, s->y1, s->x2, s->y2, 2.6);
        double dash[] = {3, 21};
        cairo_set_dash(cr, dash, 2, -fmod(ui.clock * 90, 24));
        cairo_set_source_rgba(cr, 1, 1, 1, 0.55 * k);
        line(cr, s->x1, s->y1, s->x2, s->y2, 3.4);
        cairo_set_dash(cr, NULL, 0, 0);
    }
    for (int i = 0; i < MAX_PARTICLES; i++) {
        Particle *p = &ui.parts[i];
        if (p->life <= 0) continue;
        rgb(cr, HUES[p->hue], fmin(1, p->life * 2));
        circle(cr, p->x, p->y, 1.8);
        cairo_fill(cr);
    }
    cairo_restore(cr);
}

static void draw_items(cairo_t *cr) {
    Level *l = &ui.lv;
    double pulse = 0.5 + 0.5 * sin(ui.clock * 4);
    for (int i = 0; i < l->n; i++) {
        Item *it = &l->items[i];
        cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
        switch (it->kind) {
        case IT_WALL:
            cairo_set_source_rgb(cr, 0.17, 0.19, 0.30); line(cr, it->x1, it->y1, it->x2, it->y2, 16);
            cairo_set_source_rgb(cr, 0.42, 0.47, 0.68); line(cr, it->x1, it->y1, it->x2, it->y2, 3);
            break;
        case IT_SHUTTER: {
            double ox, oy;
            level_shutter_pos(l, it, &ox, &oy);
            cairo_set_source_rgba(cr, 1.0, 0.45, 0.15, 0.12);
            line(cr, (it->x1 + it->x2) / 2 - it->dx, (it->y1 + it->y2) / 2 - it->dy,
                     (it->x1 + it->x2) / 2 + it->dx, (it->y1 + it->y2) / 2 + it->dy, 3);
            cairo_set_source_rgb(cr, 0.75, 0.28, 0.08);
            line(cr, it->x1 + ox, it->y1 + oy, it->x2 + ox, it->y2 + oy, 15);
            cairo_set_source_rgb(cr, 1.0, 0.70, 0.30);
            line(cr, it->x1 + ox, it->y1 + oy, it->x2 + ox, it->y2 + oy, 3);
            break;
        }
        case IT_GATE: {
            double dash[] = {8, 10};
            if (it->open) cairo_set_dash(cr, dash, 2, 0);
            cairo_set_source_rgba(cr, 1.0, 0.82, 0.25, it->open ? 0.25 : 0.95);
            line(cr, it->x1, it->y1, it->x2, it->y2, 9);
            cairo_set_dash(cr, NULL, 0, 0);
            break;
        }
        case IT_FILTER:
            rgb(cr, HUES[it->hue], 0.30); line(cr, it->x1, it->y1, it->x2, it->y2, 14);
            rgb(cr, HUES[it->hue], 0.95); line(cr, it->x1, it->y1, it->x2, it->y2, 3);
            break;
        case IT_TARGET:
            glow(cr, it->x, it->y, it->lit ? 55 : 32, HUES[it->hue], it->lit ? 0.65 : 0.18 + 0.12 * pulse);
            rgb(cr, HUES[it->hue], 1);
            cairo_set_line_width(cr, 3);
            circle(cr, it->x, it->y, NODE_R);
            cairo_stroke(cr);
            circle(cr, it->x, it->y, it->lit ? 12 : 5);
            cairo_fill(cr);
            if (l->charged > 0) {
                cairo_set_source_rgb(cr, 1, 1, 1);
                cairo_arc(cr, it->x, it->y, NODE_R + 7, -PI / 2, -PI / 2 + 2 * PI * fmin(1, l->charged / l->charge));
                cairo_stroke(cr);
            }
            break;
        case IT_SWITCH:
            cairo_set_source_rgba(cr, 1.0, 0.82, 0.25, it->lit ? 0.9 : 0.15);
            cairo_rectangle(cr, it->x - 14, it->y - 14, 28, 28);
            cairo_fill_preserve(cr);
            cairo_set_source_rgb(cr, 1.0, 0.82, 0.25);
            cairo_set_line_width(cr, 2.5);
            cairo_stroke(cr);
            break;
        case IT_BOMB: {
            double c[3] = {1.0, 0.15, 0.1};
            glow(cr, it->x, it->y, it->lit ? 70 : 30, c, it->lit ? 0.8 : 0.22);
            cairo_set_source_rgb(cr, 0.12, 0.02, 0.02);
            circle(cr, it->x, it->y, 16);
            cairo_fill(cr);
            rgb(cr, c, 1);
            for (int k = 0; k < 8; k++) {
                double a = k * PI / 4;
                line(cr, it->x + cos(a) * 15, it->y + sin(a) * 15, it->x + cos(a) * 22, it->y + sin(a) * 22, 3);
            }
            line(cr, it->x - 6, it->y - 6, it->x + 6, it->y + 6, 3);
            line(cr, it->x + 6, it->y - 6, it->x - 6, it->y + 6, 3);
            break;
        }
        case IT_PORTAL: {
            bool entry = it->id > i;
            double c[3] = {entry ? 0.35 : 1.0, entry ? 0.75 : 0.55, entry ? 1.0 : 0.2};
            glow(cr, it->x, it->y, 40, c, 0.45);
            rgb(cr, c, 1);
            cairo_set_line_width(cr, 3);
            for (int k = 0; k < 3; k++) {
                double a = ui.clock * (entry ? 3 : -3) + k * 2 * PI / 3;
                cairo_new_sub_path(cr);
                cairo_arc(cr, it->x, it->y, NODE_R, a, a + 1.4);
                cairo_stroke(cr);
            }
            break;
        }
        default: break;
        }
    }
    /* player pieces on top */
    for (int i = 0; i < l->n; i++) {
        Item *it = &l->items[i];
        if (!is_piece(it)) continue;
        if (it->lock != 'F') {
            double dash[] = {4, 6};
            if (it->lock == 'R') cairo_set_dash(cr, dash, 2, 0);
            cairo_set_source_rgba(cr, 1, 1, 1, i == ui.drag || i == ui.hover ? 0.65 : 0.16);
            cairo_set_line_width(cr, 1.5);
            circle(cr, it->x, it->y, 40);
            cairo_stroke(cr);
            cairo_set_dash(cr, NULL, 0, 0);
        }
        if (it->kind == IT_PRISM) draw_prism(cr, it->x, it->y, 1);
        else draw_mirror(cr, it, it->x, it->y, it->a, 1);
        if (it->lock != 'M') {  /* bolt: this piece cannot be moved */
            cairo_set_source_rgb(cr, 1.0, 0.75, 0.3);
            circle(cr, it->x, it->y, 3.5);
            cairo_fill(cr);
        }
    }
    if (ui.hint >= 0) {
        Item *it = &l->items[ui.hint];
        double a = 0.30 + 0.30 * pulse;
        if (it->kind == IT_PRISM) draw_prism(cr, it->sx, it->sy, a);
        else draw_mirror(cr, it, it->sx, it->sy, it->sa, a);
        cairo_set_source_rgba(cr, 1, 0.85, 0.3, a);
        line(cr, it->x, it->y, it->sx, it->sy, 1.5);
    }
    /* laser source */
    cairo_save(cr);
    cairo_translate(cr, l->src_x, l->src_y);
    cairo_rotate(cr, l->src_a * PI / 180);
    glow(cr, 0, 0, 42, HUES[C_WHITE], 0.4);
    cairo_set_source_rgb(cr, 0.28, 0.32, 0.46);
    cairo_rectangle(cr, -22, -15, 34, 30);
    cairo_fill(cr);
    cairo_set_source_rgb(cr, 0.75, 0.97, 1.0);
    cairo_rectangle(cr, 12, -6, 9, 12);
    cairo_fill(cr);
    cairo_restore(cr);
}

static void panel(cairo_t *cr, const char *title, const double c[3], const char *sub) {
    cairo_set_source_rgba(cr, 0.01, 0.01, 0.04, 0.80);
    cairo_rectangle(cr, 220, 230, 560, 240);
    cairo_fill_preserve(cr);
    rgb(cr, c, 0.9);
    cairo_set_line_width(cr, 2);
    cairo_stroke(cr);
    rgb(cr, c, 1);
    text(cr, title, 500, 305, 44, 1, true);
    cairo_set_source_rgb(cr, 0.85, 0.88, 1.0);
    text(cr, sub, 500, 440, 17, 1, false);
}

static void draw_play(cairo_t *cr) {
    Level *l = &ui.lv;
    const double *acc = ACCENTS[(ui.index / PER_WORLD) % 10];
    char buf[96];
    draw_backdrop(cr, acc);

    cairo_save(cr);
    cairo_translate(cr, 0, HUD_H);
    draw_beams(cr);
    draw_items(cr);
    if (l->fuse > 0) {
        cairo_set_source_rgba(cr, 1, 0.1, 0.05, 0.30 * fmin(1, l->fuse / BOMB_FUSE));
        cairo_rectangle(cr, 0, 0, BOARD_W, BOARD_H);
        cairo_fill(cr);
    }
    cairo_restore(cr);

    cairo_set_source_rgba(cr, 0, 0, 0, 0.45);
    cairo_rectangle(cr, 0, 0, BOARD_W, HUD_H);
    cairo_fill(cr);
    rgb(cr, acc, 1);
    line(cr, 0, HUD_H, BOARD_W, HUD_H, 2);
    snprintf(buf, sizeof buf, "%d  %s", ui.index + 1, l->name);
    text(cr, buf, 20, 28, 21, 0, true);
    cairo_set_source_rgb(cr, 0.70, 0.74, 0.90);
    text(cr, l->tip, 20, 49, 14, 0, false);

    double left = fmax(0, l->limit - l->time);
    if (left < 10) cairo_set_source_rgb(cr, 1, 0.35, 0.3);
    else cairo_set_source_rgb(cr, 1, 1, 1);
    snprintf(buf, sizeof buf, "%d:%02d", (int)ceil(left) / 60, (int)ceil(left) % 60);
    text(cr, buf, 700, 39, 26, 1, true);
    snprintf(buf, sizeof buf, "moves %d / %d", ui.moves, par());
    cairo_set_source_rgb(cr, 0.75, 0.78, 0.92);
    text(cr, buf, 800, 27, 14, 1, false);
    text(cr, "R restart   Z undo   H hint   Esc menu", 855, 48, 12, 1, false);

    if (l->won) {
        cairo_save(cr);
        panel(cr, "LEVEL CLEAR", HUES[C_GREEN],
              ui.index + 1 < ui.count ? "Space / click: next level" : "That was the last level. Space: menu");
        for (int i = 0; i < 3; i++) star(cr, 430 + i * 70, 370, 28, i < ui.stars[ui.index]);
        cairo_restore(cr);
    } else if (l->lost) {
        panel(cr, l->fuse >= BOMB_FUSE ? "BOOM!" : "TIME IS UP", HUES[C_RED], "R / click: try again");
    }
}

static void tile_rect(int i, double *x, double *y) {
    *x = 60 + (i % 5) * 180;
    *y = 190 + (i / 5) * 170;
}

static const char *WORLD_NAMES[] = {
    "First Light", "Twins", "Spectrum", "Stained Glass", "Clockwork",
    "Minefield", "Wormholes", "Vaults", "Alloys", "The Summit"
};

static int pages(void) { return ui.count > 0 ? (ui.count - 1) / PER_WORLD + 1 : 1; }

static void draw_menu(cairo_t *cr) {
    const double *acc = ACCENTS[ui.page % 10];
    char buf[64];
    int total = 0;
    for (int i = 0; i < ui.count; i++) total += ui.stars[i];
    draw_backdrop(cr, acc);
    rgb(cr, acc, 1);
    text(cr, "HELWAN PRISM", 500, 80, 50, 1, true);
    cairo_set_source_rgb(cr, 1, 1, 1);
    snprintf(buf, sizeof buf, "World %d  -  %s", ui.page + 1, WORLD_NAMES[ui.page % 10]);
    text(cr, buf, 500, 145, 24, 1, true);
    for (int k = 0; k < PER_WORLD; k++) {
        int i = ui.page * PER_WORLD + k;
        if (i >= ui.count) break;
        double x, y;
        bool open = i <= ui.unlocked;
        tile_rect(k, &x, &y);
        cairo_rectangle(cr, x, y, 160, 140);
        rgb(cr, acc, open ? 0.14 : 0.04);
        cairo_fill_preserve(cr);
        rgb(cr, acc, open ? 0.9 : 0.2);
        cairo_set_line_width(cr, 2);
        cairo_stroke(cr);
        snprintf(buf, sizeof buf, "%d", i + 1);
        cairo_set_source_rgba(cr, 1, 1, 1, open ? 1 : 0.25);
        text(cr, buf, x + 80, y + 78, 44, 1, true);
        for (int s = 0; s < 3; s++) star(cr, x + 50 + s * 30, y + 114, 11, s < ui.stars[i]);
    }
    rgb(cr, acc, ui.page > 0 ? 1 : 0.2);
    text(cr, "<  prev", 160, 555, 22, 1, true);
    rgb(cr, acc, ui.page + 1 < pages() ? 1 : 0.2);
    text(cr, "next  >", 840, 555, 22, 1, true);
    snprintf(buf, sizeof buf, "stars %d / %d", total, ui.count * 3);
    cairo_set_source_rgb(cr, 1.0, 0.82, 0.25);
    text(cr, buf, 500, 555, 18, 1, false);
    cairo_set_source_rgb(cr, 0.70, 0.74, 0.90);
    text(cr, "Drag: move    Wheel or right-drag: rotate    Gold dot: piece is bolted down", 500, 630, 16, 1, false);
    text(cr, "Saeed Badreldin  -  Helwan Linux", 500, 720, 14, 1, false);
}

static void turn_page(int d) {
    int n = ui.page + d;
    if (n >= 0 && n < pages()) ui.page = n;
}

void ui_draw(cairo_t *cr, double w, double h) {
    ui.scale = fmin(w / BOARD_W, h / VIEW_H);
    ui.off_x = (w - BOARD_W * ui.scale) / 2;
    ui.off_y = (h - VIEW_H * ui.scale) / 2;
    cairo_set_source_rgb(cr, 0, 0, 0);
    cairo_paint(cr);
    cairo_save(cr);
    cairo_translate(cr, ui.off_x, ui.off_y);
    cairo_scale(cr, ui.scale, ui.scale);
    cairo_rectangle(cr, 0, 0, BOARD_W, VIEW_H);
    cairo_clip(cr);
    if (ui.screen == SCR_MENU) draw_menu(cr);
    else draw_play(cr);
    cairo_restore(cr);
}

/* ---------------- input ---------------- */

static void to_view(double *x, double *y) {
    *x = (*x - ui.off_x) / ui.scale;
    *y = (*y - ui.off_y) / ui.scale;
}

static int piece_at(double x, double y) {
    int best = -1;
    double bd = 42;
    for (int i = 0; i < ui.lv.n; i++) {
        Item *it = &ui.lv.items[i];
        if (!is_piece(it) || it->lock == 'F') continue;
        double d = hypot(x - it->x, y - it->y);
        if (d < bd) { bd = d; best = i; }
    }
    return best;
}

static void commit(Undo before) {
    Item *it = &ui.lv.items[before.piece];
    if (it->x == before.x && it->y == before.y && it->a == before.a) return;
    if (ui.nundo == MAX_UNDO) {
        memmove(ui.undo, ui.undo + 1, sizeof(Undo) * (MAX_UNDO - 1));
        ui.nundo--;
    }
    ui.undo[ui.nundo++] = before;
    ui.moves++;
    if (ui.hint == before.piece && it->x == it->sx && it->y == it->sy) ui.hint = -1;
}

static double wrap180(double a) {
    a = fmod(a, 180);
    return a < 0 ? a + 180 : a;
}

void ui_press(double x, double y, int button) {
    to_view(&x, &y);
    if (ui.screen == SCR_MENU) {
        if (y >= 520 && y <= 585 && x >= 80 && x <= 240) turn_page(-1);
        if (y >= 520 && y <= 585 && x >= 760 && x <= 920) turn_page(1);
        for (int k = 0; k < PER_WORLD; k++) {
            int i = ui.page * PER_WORLD + k;
            double tx, ty;
            tile_rect(k, &tx, &ty);
            if (i < ui.count && i <= ui.unlocked && x >= tx && x <= tx + 160 && y >= ty && y <= ty + 140) open_level(i);
        }
        return;
    }
    if (ui.lv.won) { ui_key(K_NEXT); return; }
    if (ui.lv.lost) { ui_key(K_RESTART); return; }
    y -= HUD_H;
    int p = piece_at(x, y);
    if (p < 0) return;
    Item *it = &ui.lv.items[p];
    ui.wheeled = -1;
    ui.drag = p;
    ui.rotating = button == 3 || it->lock == 'R';
    ui.before = (Undo){p, it->x, it->y, it->a};
    ui.grab_x = it->x - x;
    ui.grab_y = it->y - y;
}

void ui_motion(double x, double y) {
    if (ui.screen != SCR_PLAY) return;
    to_view(&x, &y);
    y -= HUD_H;
    if (ui.drag < 0) { ui.hover = piece_at(x, y); return; }
    Item *it = &ui.lv.items[ui.drag];
    if (ui.rotating) {
        if (hypot(x - it->x, y - it->y) < 10) return;
        double a = atan2(y - it->y, x - it->x) * 180 / PI;
        it->a = wrap180(round(a / ANGLE_STEP) * ANGLE_STEP);
    } else {
        double nx = round((x + ui.grab_x) / GRID) * GRID, ny = round((y + ui.grab_y) / GRID) * GRID;
        if (level_spot_free(&ui.lv, ui.drag, nx, ny)) { it->x = nx; it->y = ny; }
    }
    level_trace(&ui.lv);
}

void ui_release(void) {
    if (ui.screen == SCR_PLAY && ui.drag >= 0) commit(ui.before);
    ui.drag = -1;
}

void ui_scroll(double x, double y, int dir) {
    if (ui.screen != SCR_PLAY || ui.lv.won || ui.lv.lost || ui.drag >= 0) return;
    to_view(&x, &y);
    int p = piece_at(x, y - HUD_H);
    if (p < 0 || ui.lv.items[p].kind == IT_PRISM) return;
    Item *it = &ui.lv.items[p];
    Undo before = {p, it->x, it->y, it->a};
    it->a = wrap180(it->a + dir * ANGLE_STEP);
    if (ui.wheeled != p) commit(before);
    ui.wheeled = p;
    level_trace(&ui.lv);
}

void ui_key(Key k) {
    if (ui.screen != SCR_PLAY) {
        if (k == K_PREV_PAGE) turn_page(-1);
        if (k == K_NEXT_PAGE) turn_page(1);
        return;
    }
    switch (k) {
    case K_PREV_PAGE:
    case K_NEXT_PAGE: break;
    case K_BACK: ui.screen = SCR_MENU; break;
    case K_RESTART: open_level(ui.index); break;
    case K_NEXT:
        if (ui.lv.won) {
            if (ui.index + 1 < ui.count) open_level(ui.index + 1);
            else ui.screen = SCR_MENU;
        }
        break;
    case K_UNDO:
        if (ui.nundo > 0 && ui.drag < 0 && !ui.lv.won && !ui.lv.lost) {
            Undo u = ui.undo[--ui.nundo];
            ui.wheeled = -1;
            Item *it = &ui.lv.items[u.piece];
            it->x = u.x; it->y = u.y; it->a = u.a;
            level_trace(&ui.lv);
        }
        break;
    case K_HINT:
        for (int i = 0; i < ui.lv.n; i++) {
            Item *it = &ui.lv.items[i];
            if (!is_piece(it) || it->lock == 'F') continue;
            bool turned = it->kind != IT_PRISM && fabs(wrap180(it->a - it->sa)) > 0.1;
            if (it->x != it->sx || it->y != it->sy || turned) {
                ui.hint = i;
                ui.hinted = true;
                break;
            }
        }
        break;
    }
}
