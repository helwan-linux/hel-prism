/* Level checker: every level must be unsolved at start and solved by its stored solution.
 * It also looks for lazy shortcuts where moving a single piece wins. */
#include "game.h"
#include <stdio.h>
#include <stdlib.h>

static bool run(Level *l, double seconds) {
    for (double t = 0; t < seconds && !l->won && !l->lost; t += 1.0 / 60) level_step(l, 1.0 / 60);
    return l->won;
}

static void solve(Level *l) {
    for (int i = 0; i < l->n; i++) {
        Item *it = &l->items[i];
        if (is_piece(it)) { it->x = it->sx; it->y = it->sy; it->a = it->sa; }
    }
}

static int shortcuts(const Level *base) {
    static Level l;
    int found = 0;
    for (int p = 0; p < base->n; p++) {
        const Item *it = &base->items[p];
        if (!is_piece(it) || it->lock == 'F') continue;
        l = *base;
        for (double x = 25; x < BOARD_W; x += GRID)
            for (double y = 25; y < BOARD_H; y += GRID) {
                if (it->lock == 'R' && (x != it->x || y != it->y)) continue;
                if (it->lock == 'M' && !level_spot_free(base, p, x, y)) continue;
                for (double a = 0; a < 180; a += ANGLE_STEP) {
                    l.items[p].x = x; l.items[p].y = y; l.items[p].a = a;
                    level_trace(&l);
                    if (level_goal_met(&l)) found++;
                }
            }
    }
    return found;
}

int main(int argc, char **argv) {
    static Level l, fresh;
    int bad = 0;
    for (int i = 1; i < argc; i++) {
        if (!level_load(&l, argv[i])) { printf("%s: LOAD FAILED\n", argv[i]); bad++; continue; }
        fresh = l;
        bool idle = run(&l, 30);
        bool blew = l.fuse >= BOMB_FUSE;
        l = fresh;
        solve(&l);
        bool solved = run(&l, 60);
        double t = l.time;
        /* every moved piece must be reachable by dragging */
        l = fresh;
        solve(&l);
        int unreachable = 0;
        for (int p = 0; p < l.n; p++)
            if (is_piece(&l.items[p]) && l.items[p].lock == 'M' && !level_spot_free(&l, p, l.items[p].x, l.items[p].y))
                unreachable++;
        int sc = shortcuts(&fresh);
        bool ok = !idle && !blew && solved && !unreachable && !sc;
        printf("%-18s %-18s start=%s solution=%s (%.1fs) unreachable=%d shortcuts=%d %s\n",
               argv[i], fresh.name, idle ? "WINS" : blew ? "BOOM" : "ok",
               solved ? "ok" : "FAIL", t, unreachable, sc, ok ? "" : "<-- FIX");
        bad += !ok;
    }
    return bad != 0;
}
