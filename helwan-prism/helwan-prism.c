/* Helwan Prism - GTK3 shell. Build: make */
#include <gtk/gtk.h>
#include "game.h"

static gint64 last_us;

static gboolean on_tick(gpointer area) {
    gint64 now = g_get_monotonic_time();
    double dt = (now - last_us) / 1e6;
    last_us = now;
    ui_tick(dt > 0.1 ? 0.1 : dt);
    gtk_widget_queue_draw(GTK_WIDGET(area));
    return TRUE;
}

static gboolean on_draw(GtkWidget *w, cairo_t *cr, gpointer d) {
    ui_draw(cr, gtk_widget_get_allocated_width(w), gtk_widget_get_allocated_height(w));
    return FALSE;
}

static gboolean on_press(GtkWidget *w, GdkEventButton *e, gpointer d) {
    if (e->type == GDK_BUTTON_PRESS) ui_press(e->x, e->y, (int)e->button);
    return TRUE;
}

static gboolean on_release(GtkWidget *w, GdkEventButton *e, gpointer d) {
    ui_release();
    return TRUE;
}

static gboolean on_motion(GtkWidget *w, GdkEventMotion *e, gpointer d) {
    ui_motion(e->x, e->y);
    return TRUE;
}

static gboolean on_scroll(GtkWidget *w, GdkEventScroll *e, gpointer d) {
    if (e->direction == GDK_SCROLL_UP) ui_scroll(e->x, e->y, -1);
    else if (e->direction == GDK_SCROLL_DOWN) ui_scroll(e->x, e->y, 1);
    return TRUE;
}

static gboolean on_key(GtkWidget *w, GdkEventKey *e, gpointer d) {
    switch (gdk_keyval_to_lower(e->keyval)) {
    case GDK_KEY_r: ui_key(K_RESTART); break;
    case GDK_KEY_z: ui_key(K_UNDO); break;
    case GDK_KEY_h: ui_key(K_HINT); break;
    case GDK_KEY_Escape: ui_key(K_BACK); break;
    case GDK_KEY_Left: ui_key(K_PREV_PAGE); break;
    case GDK_KEY_Right: ui_key(K_NEXT_PAGE); break;
    case GDK_KEY_space:
    case GDK_KEY_Return: ui_key(K_NEXT); break;
    }
    return TRUE;
}

static char *find_levels(void) {
    const char *env = g_getenv("HELPRISM_LEVELS");
    if (env) return g_strdup(env);
    char *exe = g_file_read_link("/proc/self/exe", NULL);
    if (exe) {
        char *dir = g_path_get_dirname(exe);
        char *local = g_build_filename(dir, "levels", NULL);
        g_free(dir);
        g_free(exe);
        if (g_file_test(local, G_FILE_TEST_IS_DIR)) return local;
        g_free(local);
    }
    return g_strdup("/usr/share/helwan-prism/levels");
}

int main(int argc, char *argv[]) {
    gtk_init(&argc, &argv);

    char *levels = find_levels();
    char *data = g_build_filename(g_get_user_data_dir(), "helwan-prism", NULL);
    g_mkdir_with_parents(data, 0700);
    char *save = g_build_filename(data, "progress", NULL);
    ui_init(levels, save);
    g_free(levels);
    g_free(data);
    g_free(save);

    GtkWidget *win = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_title(GTK_WINDOW(win), "Helwan Prism");
    gtk_window_set_default_size(GTK_WINDOW(win), 1000, 760);
    gtk_window_set_icon_name(GTK_WINDOW(win), "helwan-prism");

    GtkWidget *area = gtk_drawing_area_new();
    gtk_container_add(GTK_CONTAINER(win), area);
    gtk_widget_add_events(area, GDK_BUTTON_PRESS_MASK | GDK_BUTTON_RELEASE_MASK |
                                GDK_POINTER_MOTION_MASK | GDK_SCROLL_MASK);
    g_signal_connect(area, "draw", G_CALLBACK(on_draw), NULL);
    g_signal_connect(area, "button-press-event", G_CALLBACK(on_press), NULL);
    g_signal_connect(area, "button-release-event", G_CALLBACK(on_release), NULL);
    g_signal_connect(area, "motion-notify-event", G_CALLBACK(on_motion), NULL);
    g_signal_connect(area, "scroll-event", G_CALLBACK(on_scroll), NULL);
    g_signal_connect(win, "key-press-event", G_CALLBACK(on_key), NULL);
    g_signal_connect(win, "destroy", G_CALLBACK(gtk_main_quit), NULL);

    last_us = g_get_monotonic_time();
    g_timeout_add(16, on_tick, area);
    gtk_widget_show_all(win);
    gtk_main();
    return 0;
}
