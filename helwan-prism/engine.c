#include "game.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define RAD(d) ((d) * G_PI_ / 180.0)
#define G_PI_ 3.14159265358979323846

bool is_piece(const Item *it) { return it->kind <= IT_PRISM; }

static Hue hue_of(char c) {
    switch (c) {
    case 'R': return C_RED;
    case 'G': return C_GREEN;
    case 'B': return C_BLUE;
    case 'Y': return C_YELLOW;
    default:  return C_WHITE;
    }
}

static Item *add(Level *l, Kind k) {
    if (l->n >= MAX_ITEMS) return NULL;
    Item *it = &l->items[l->n++];
    memset(it, 0, sizeof *it);
    it->kind = k;
    return it;
}

bool level_load(Level *l, const char *path) {
    FILE *f = fopen(path, "r");
    if (!f) return false;
    memset(l, 0, sizeof *l);
    l->limit = 90;
    l->charge = 0.5;
    char line[256];
    bool ok = true;
    int lineno = 0;
    while (fgets(line, sizeof line, f)) {
        lineno++;
        char w[16] = "", t[16] = "", c = 'W';
        if (line[0] == '#' || sscanf(line, "%15s", w) != 1) continue;
        const char *rest = line + strlen(w);
        while (*rest == ' ') rest++;
        Item *it = NULL;
        bool good = false;
        if (!strcmp(w, "name")) {
            snprintf(l->name, sizeof l->name, "%.*s", (int)strcspn(rest, "\r\n"), rest);
            good = true;
        } else if (!strcmp(w, "tip")) {
            snprintf(l->tip, sizeof l->tip, "%.*s", (int)strcspn(rest, "\r\n"), rest);
            good = true;
        } else if (!strcmp(w, "time")) good = sscanf(rest, "%lf", &l->limit) == 1;
        else if (!strcmp(w, "charge")) good = sscanf(rest, "%lf", &l->charge) == 1;
        else if (!strcmp(w, "source")) good = sscanf(rest, "%lf %lf %lf", &l->src_x, &l->src_y, &l->src_a) == 3;
        else if (!strcmp(w, "piece")) {
            char lock;
            double x, y, a, sx, sy, sa;
            int n = sscanf(rest, "%15s %c %lf %lf %lf %lf %lf %lf", t, &lock, &x, &y, &a, &sx, &sy, &sa);
            Kind k = !strcmp(t, "split") ? IT_SPLIT : !strcmp(t, "prism") ? IT_PRISM : IT_MIRROR;
            if ((n == 5 || n == 8) && (it = add(l, k))) {
                it->lock = lock;
                it->x = x; it->y = y; it->a = a;
                it->sx = n == 8 ? sx : x; it->sy = n == 8 ? sy : y; it->sa = n == 8 ? sa : a;
                good = true;
            }
        } else if (!strcmp(w, "wall") || !strcmp(w, "gate") || !strcmp(w, "filter") || !strcmp(w, "shutter")) {
            Kind k = w[0] == 'w' ? IT_WALL : w[0] == 'g' ? IT_GATE : w[0] == 'f' ? IT_FILTER : IT_SHUTTER;
            if ((it = add(l, k))) {
                int used = 0;
                good = sscanf(rest, "%lf %lf %lf %lf%n", &it->x1, &it->y1, &it->x2, &it->y2, &used) == 4;
                if (good && k == IT_GATE) good = sscanf(rest + used, "%d", &it->id) == 1;
                if (good && k == IT_FILTER) { good = sscanf(rest + used, " %c", &c) == 1; it->hue = hue_of(c); }
                if (good && k == IT_SHUTTER)
                    good = sscanf(rest + used, "%lf %lf %lf %lf", &it->dx, &it->dy, &it->period, &it->phase) == 4;
            }
        } else if (!strcmp(w, "target")) {
            if ((it = add(l, IT_TARGET))) { good = sscanf(rest, "%lf %lf %c", &it->x, &it->y, &c) == 3; it->hue = hue_of(c); }
        } else if (!strcmp(w, "switch")) {
            if ((it = add(l, IT_SWITCH))) good = sscanf(rest, "%lf %lf %d", &it->x, &it->y, &it->id) == 3;
        } else if (!strcmp(w, "bomb")) {
            if ((it = add(l, IT_BOMB))) good = sscanf(rest, "%lf %lf", &it->x, &it->y) == 2;
        } else if (!strcmp(w, "portal")) {
            double ax, ay, bx, by;
            Item *b;
            if (sscanf(rest, "%lf %lf %lf %lf", &ax, &ay, &bx, &by) == 4 &&
                (it = add(l, IT_PORTAL)) && (b = add(l, IT_PORTAL))) {
                it->x = ax; it->y = ay; it->id = l->n - 1;
                b->x = bx; b->y = by; b->id = l->n - 2;
                good = true;
            }
        }
        if (!good) { fprintf(stderr, "%s:%d: bad line\n", path, lineno); ok = false; }
    }
    fclose(f);
    if (ok) level_trace(l);
    return ok;
}

void level_shutter_pos(const Level *l, const Item *it, double *ox, double *oy) {
    double s = sin(2 * G_PI_ * l->time / it->period + RAD(it->phase));
    *ox = it->dx * s;
    *oy = it->dy * s;
}

/* distance along the ray to a segment, or -1 */
static double ray_segment(double px, double py, double ux, double uy,
                          double x1, double y1, double x2, double y2) {
    double ex = x2 - x1, ey = y2 - y1;
    double d = ux * ey - uy * ex;
    if (fabs(d) < 1e-9) return -1;
    double t = ((x1 - px) * ey - (y1 - py) * ex) / d;
    double s = ((x1 - px) * uy - (y1 - py) * ux) / d;
    return (t > 0.5 && s >= 0 && s <= 1) ? t : -1;
}

static double ray_circle(double px, double py, double ux, double uy, double cx, double cy, double r) {
    double t = (cx - px) * ux + (cy - py) * uy;
    if (t <= 0.5) return -1;
    return hypot(px + ux * t - cx, py + uy * t - cy) <= r ? t : -1;
}

static void trace(Level *l, double px, double py, double ang, Hue hue, double power, int depth, int skip) {
    if (depth > MAX_BOUNCE || l->nsegs >= MAX_SEGS || power < 0.1) return;
    double ux = cos(RAD(ang)), uy = sin(RAD(ang));

    /* start with the board edge */
    double best = 4000;
    if (ux > 1e-9)  best = fmin(best, (BOARD_W - px) / ux);
    if (ux < -1e-9) best = fmin(best, -px / ux);
    if (uy > 1e-9)  best = fmin(best, (BOARD_H - py) / uy);
    if (uy < -1e-9) best = fmin(best, -py / uy);
    if (best < 0) return;
    int hit = -1;

    for (int i = 0; i < l->n; i++) {
        Item *it = &l->items[i];
        double t = -1;
        if (i == skip) continue;
        switch (it->kind) {
        case IT_MIRROR:
        case IT_SPLIT: {
            double hx = cos(RAD(it->a)) * MIRROR_LEN / 2, hy = sin(RAD(it->a)) * MIRROR_LEN / 2;
            t = ray_segment(px, py, ux, uy, it->x - hx, it->y - hy, it->x + hx, it->y + hy);
            break;
        }
        case IT_GATE:
            if (it->open) break;
            /* fall through */
        case IT_WALL:
        case IT_FILTER:
            t = ray_segment(px, py, ux, uy, it->x1, it->y1, it->x2, it->y2);
            break;
        case IT_SHUTTER: {
            double ox, oy;
            level_shutter_pos(l, it, &ox, &oy);
            t = ray_segment(px, py, ux, uy, it->x1 + ox, it->y1 + oy, it->x2 + ox, it->y2 + oy);
            break;
        }
        case IT_PRISM:
        case IT_PORTAL:
            t = ray_circle(px, py, ux, uy, it->x, it->y, NODE_R);
            break;
        default:
            break; /* targets, switches and bombs are see-through */
        }
        if (t > 0 && t < best) { best = t; hit = i; }
    }

    double ex = px + ux * best, ey = py + uy * best;
    if (hit >= 0 && (l->items[hit].kind == IT_PRISM || l->items[hit].kind == IT_PORTAL)) {
        ex = l->items[hit].x;
        ey = l->items[hit].y;
    }
    l->segs[l->nsegs++] = (Seg){px, py, ex, ey, hue, power};

    for (int i = 0; i < l->n; i++) {
        Item *it = &l->items[i];
        if (it->kind != IT_TARGET && it->kind != IT_SWITCH && it->kind != IT_BOMB) continue;
        double t = ray_circle(px, py, ux, uy, it->x, it->y, NODE_R);
        if (t > 0 && t <= best + NODE_R &&
            (it->kind != IT_TARGET || it->hue == C_WHITE || it->hue == hue))
            it->lit = true;
    }

    if (hit < 0) return;
    Item *it = &l->items[hit];
    switch (it->kind) {
    case IT_MIRROR:
        trace(l, ex, ey, 2 * it->a - ang, hue, power, depth + 1, hit);
        break;
    case IT_SPLIT:
        trace(l, ex, ey, 2 * it->a - ang, hue, power * 0.8, depth + 1, hit);
        trace(l, ex, ey, ang, hue, power * 0.8, depth + 1, hit);
        break;
    case IT_FILTER:
        trace(l, ex, ey, ang, it->hue, power, depth + 1, hit);
        break;
    case IT_PRISM:
        if (hue == C_WHITE) {
            trace(l, ex, ey, ang - 45, C_RED, power * 0.9, depth + 1, hit);
            trace(l, ex, ey, ang, C_GREEN, power * 0.9, depth + 1, hit);
            trace(l, ex, ey, ang + 45, C_BLUE, power * 0.9, depth + 1, hit);
        } else {
            double bend = hue == C_RED ? -45 : hue == C_BLUE ? 45 : 0;
            trace(l, ex, ey, ang + bend, hue, power, depth + 1, hit);
        }
        break;
    case IT_PORTAL: {
        Item *out = &l->items[it->id];
        trace(l, out->x, out->y, ang, hue, power, depth + 1, it->id);
        break;
    }
    default:
        break;
    }
}

void level_trace(Level *l) {
    for (int i = 0; i < l->n; i++) l->items[i].open = false;
    /* retrace until the gates opened by lit switches stop changing */
    for (int pass = 0; pass < 6; pass++) {
        for (int i = 0; i < l->n; i++) l->items[i].lit = false;
        l->nsegs = 0;
        trace(l, l->src_x, l->src_y, l->src_a, C_WHITE, 1.0, 0, -1);
        bool changed = false;
        for (int i = 0; i < l->n; i++) {
            Item *g = &l->items[i];
            if (g->kind != IT_GATE || g->open) continue;
            for (int j = 0; j < l->n; j++)
                if (l->items[j].kind == IT_SWITCH && l->items[j].id == g->id && l->items[j].lit) {
                    g->open = true;
                    changed = true;
                    break;
                }
        }
        if (!changed) break;
    }
}

bool level_goal_met(const Level *l) {
    int targets = 0;
    for (int i = 0; i < l->n; i++) {
        const Item *it = &l->items[i];
        if (it->kind == IT_BOMB && it->lit) return false;
        if (it->kind == IT_TARGET) {
            if (!it->lit) return false;
            targets++;
        }
    }
    return targets > 0;
}

void level_step(Level *l, double dt) {
    if (l->won || l->lost) return;
    l->time += dt;
    level_trace(l);
    bool bomb = false;
    for (int i = 0; i < l->n; i++)
        if (l->items[i].kind == IT_BOMB && l->items[i].lit) bomb = true;
    l->fuse = bomb ? l->fuse + dt : 0;
    l->charged = level_goal_met(l) ? l->charged + dt : fmax(0, l->charged - 3 * dt);
    if (l->charged >= l->charge) l->won = true;
    else if (l->fuse >= BOMB_FUSE || l->time >= l->limit) l->lost = true;
}

static double dist_to_segment(double px, double py, const Item *s) {
    double ex = s->x2 - s->x1, ey = s->y2 - s->y1;
    double t = ((px - s->x1) * ex + (py - s->y1) * ey) / (ex * ex + ey * ey + 1e-9);
    t = fmax(0, fmin(1, t));
    return hypot(px - s->x1 - t * ex, py - s->y1 - t * ey);
}

bool level_spot_free(const Level *l, int piece, double x, double y) {
    if (x < 25 || x > BOARD_W - 25 || y < 25 || y > BOARD_H - 25) return false;
    if (hypot(x - l->src_x, y - l->src_y) < 50) return false;
    for (int i = 0; i < l->n; i++) {
        const Item *it = &l->items[i];
        if (i == piece) continue;
        if (it->kind == IT_WALL || it->kind == IT_GATE || it->kind == IT_FILTER) {
            if (dist_to_segment(x, y, it) < 24) return false;
        } else if (it->kind != IT_SHUTTER) {
            if (hypot(x - it->x, y - it->y) < 48) return false;
        }
    }
    return true;
}
