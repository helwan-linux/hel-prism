#ifndef HELPRISM_GAME_H
#define HELPRISM_GAME_H
#include <cairo.h>
#include <stdbool.h>

#define BOARD_W 1000.0
#define BOARD_H 700.0
#define GRID 25.0
#define ANGLE_STEP 7.5
#define MIRROR_LEN 70.0
#define NODE_R 20.0
#define MAX_ITEMS 64
#define MAX_SEGS 256
#define MAX_BOUNCE 40
#define BOMB_FUSE 0.7

typedef enum { C_WHITE, C_RED, C_GREEN, C_BLUE, C_YELLOW } Hue;
typedef enum {
    IT_MIRROR, IT_SPLIT, IT_PRISM,                 /* player pieces */
    IT_WALL, IT_SHUTTER, IT_GATE, IT_FILTER,       /* segments */
    IT_TARGET, IT_SWITCH, IT_BOMB, IT_PORTAL       /* circles */
} Kind;

typedef struct {
    Kind kind;
    char lock;                  /* pieces: 'M' move+rotate, 'R' rotate, 'F' fixed */
    double x, y, a;             /* pieces: angle in degrees; circles: x,y */
    double sx, sy, sa;          /* pieces: stored solution */
    double x1, y1, x2, y2;      /* segments */
    double dx, dy, period, phase;
    Hue hue;
    int id;                     /* gate/switch link, portal partner index */
    bool lit, open;
} Item;

typedef struct { double x1, y1, x2, y2; Hue hue; double power; } Seg;

typedef struct {
    char name[48], tip[96];
    double limit, charge;
    double src_x, src_y, src_a;
    Item items[MAX_ITEMS];
    int n;
    Seg segs[MAX_SEGS];
    int nsegs;
    double time, charged, fuse;
    bool won, lost;
} Level;

bool level_load(Level *l, const char *path);
void level_trace(Level *l);
void level_step(Level *l, double dt);
bool level_goal_met(const Level *l);
void level_shutter_pos(const Level *l, const Item *it, double *ox, double *oy);
bool level_spot_free(const Level *l, int piece, double x, double y);
bool is_piece(const Item *it);

/* UI (toolkit independent: only needs cairo) */
void ui_init(const char *level_dir, const char *save_path);
void ui_tick(double dt);
void ui_draw(cairo_t *cr, double w, double h);
void ui_press(double x, double y, int button);
void ui_motion(double x, double y);
void ui_release(void);
void ui_scroll(double x, double y, int dir);
typedef enum { K_RESTART, K_UNDO, K_HINT, K_BACK, K_NEXT, K_PREV_PAGE, K_NEXT_PAGE } Key;
void ui_key(Key k);
#endif
