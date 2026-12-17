/* graficas.c — ventana de gráficas de funciones (GTK, dibujo con cairo).
 *
 * A la izquierda, hasta cuatro funciones de x (y1 a y4) con su color, la vista (x e y desde y
 * hasta), el modelo A·f(B·x + C) + D y el análisis de la función elegida. A la derecha, el plano
 * cartesiano: rueda del ratón para acercar o alejar (Mayús: sólo x; Ctrl: sólo y), arrastrar para
 * mover, doble clic para la vista inicial. Al pasar el ratón se ven x e y de cada curva.
 * Las escalas, el muestreo y el análisis están en ../common/graficas.c, compartidos con Windows. */
#include "gui.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "graficas.h"

/* lo que se conserva al cerrar la ventana */
static char      g_expr[GRAPH_NF][256] = { "sin(x)", "cos(x)", "", "" };
static int       g_show[GRAPH_NF] = { 1, 1, 1, 1 };
static int       g_deg = -1;
static int       g_axnames = 1;   /* rótulos x, -x, y, -y en los extremos de los ejes */
static int       g_auto = 1, g_an = 0, g_model_fn = 0;
static GraphView g_view;
static char      g_model[4][48] = { "1", "1", "0", "0" };

static CalcFn    *fn[GRAPH_NF];
static char       fn_err[GRAPH_NF][200];
static GtkWidget *w_show[GRAPH_NF], *w_expr[GRAPH_NF], *w_error;
static GtkWidget *w_unit, *w_x0, *w_x1, *w_y0, *w_y1, *w_autoy, *w_axnames, *w_model_fn, *w_m[4], *w_an_fn, *w_analysis, *w_plot;
static int  building;
static guint analysis_timer;
static int  mouse_in, dragging;
static double mouse_x, mouse_y, drag_x, drag_y;

static AngleMode angle(void) { return g_deg ? ANG_DEG : ANG_RAD; }

static void set_rgb(cairo_t *cr, unsigned rgb, double alpha)
{
    cairo_set_source_rgba(cr, ((rgb >> 16) & 255) / 255.0, ((rgb >> 8) & 255) / 255.0, (rgb & 255) / 255.0, alpha);
}

/* ---------- funciones y vista ---------- */

static void compile_all(void)
{
    for (int i = 0; i < GRAPH_NF; i++) {
        calc_fn_free(fn[i]);
        fn[i] = NULL;
        fn_err[i][0] = '\0';
        const char *s = g_expr[i];
        while (*s == ' ') s++;
        if (*s) fn[i] = calc_fn_compile(g.calc, g_expr[i], angle(), fn_err[i], sizeof fn_err[i]);
    }
    char b[900] = "";
    size_t len = 0;
    for (int i = 0; i < GRAPH_NF; i++)
        if (fn_err[i][0] && len < sizeof b) len += (size_t)snprintf(b + len, sizeof b - len, "%sy%d: %s", len ? "\n" : "", i + 1, fn_err[i]);
    if (w_error) {
        gtk_label_set_text(GTK_LABEL(w_error), b);
        gtk_widget_set_visible(w_error, len > 0);
    }
}

static void auto_y(void)
{
    CalcFn *list[GRAPH_NF];
    int n = 0;
    for (int i = 0; i < GRAPH_NF; i++) if (fn[i] && g_show[i]) list[n++] = fn[i];
    if (n) graph_auto_y(g.calc, list, n, &g_view);
}

/* un extremo de x como se escribe: "-2pi", "3pi/2" o un número */
static void x_field_text(double v, char *out, size_t sz)
{
    char t[64];
    graph_x_text(v, 0, t, sizeof t);
    char *approx = strstr(t, " ≈");
    if (!approx) { graph_num(v, out, sz); return; }
    *approx = '\0';
    char *pi = strstr(t, "π");
    if (pi) snprintf(out, sz, "%.*spi%s", (int)(pi - t), t, pi + strlen("π"));
    else snprintf(out, sz, "%s", t);
}

static void show_view(void)
{
    char b[80];
    building = 1;
    if (g_deg) graph_num(g_view.x0, b, sizeof b); else x_field_text(g_view.x0, b, sizeof b);
    gtk_entry_set_text(GTK_ENTRY(w_x0), b);
    if (g_deg) graph_num(g_view.x1, b, sizeof b); else x_field_text(g_view.x1, b, sizeof b);
    gtk_entry_set_text(GTK_ENTRY(w_x1), b);
    graph_num(g_view.y0, b, sizeof b);
    gtk_entry_set_text(GTK_ENTRY(w_y0), b);
    graph_num(g_view.y1, b, sizeof b);
    gtk_entry_set_text(GTK_ENTRY(w_y1), b);
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(w_autoy), g_auto);
    gtk_widget_set_sensitive(w_y0, !g_auto);
    gtk_widget_set_sensitive(w_y1, !g_auto);
    building = 0;
}

static void analyze(void)
{
    char out[3000];
    int i = g_an;
    if (fn[i]) graph_analyze(g.calc, fn[i], &g_view, out, sizeof out);
    else if (fn_err[i][0]) snprintf(out, sizeof out, "%s", fn_err[i]);
    else snprintf(out, sizeof out, T("Escriba una función en y%d para ver su análisis."), i + 1);
    gtk_text_buffer_set_text(gtk_text_view_get_buffer(GTK_TEXT_VIEW(w_analysis)), out, -1);
}

static gboolean on_analysis_timer(gpointer ud)
{
    (void)ud;
    analysis_timer = 0;
    if (g.graphs) analyze();
    return G_SOURCE_REMOVE;
}

static void schedule_analysis(void)
{
    if (analysis_timer) g_source_remove(analysis_timer);
    analysis_timer = g_timeout_add(250, on_analysis_timer, NULL);
}

static void changed(int view_from_auto)
{
    if (view_from_auto && g_auto) auto_y();
    show_view();
    if (w_plot) gtk_widget_queue_draw(w_plot);
    schedule_analysis();
}

static void reset_view(void)
{
    graph_view_default(&g_view, g_deg);
    g_auto = 1;
    changed(1);
}

static int read_num(GtkWidget *e, double *v) { return graph_parse(g.calc, gtk_entry_get_text(GTK_ENTRY(e)), v); }

static void read_view(void)
{
    double x0, x1, y0, y1;
    if (read_num(w_x0, &x0) && read_num(w_x1, &x1) && x1 > x0 && x1 - x0 < 1e9) { g_view.x0 = x0; g_view.x1 = x1; }
    if (!g_auto && read_num(w_y0, &y0) && read_num(w_y1, &y1) && y1 > y0 && y1 - y0 < 1e9) { g_view.y0 = y0; g_view.y1 = y1; }
    if (g_auto) auto_y();
    gtk_widget_queue_draw(w_plot);
    schedule_analysis();
}

/* ---------- dibujo ---------- */

static void seg(cairo_t *cr, double x0, double y0, double x1, double y1)
{
    cairo_move_to(cr, x0, y0);
    cairo_line_to(cr, x1, y1);
    cairo_stroke(cr);
}

/* texto con fondo del panel; align: 0 izquierda, 0.5 centro, 1 derecha; y es el borde superior */
static double label_at(cairo_t *cr, const char *s, double x, double y, double align, int back, int dry)
{
    cairo_text_extents_t e;
    cairo_text_extents(cr, s, &e);
    double x0 = x - e.x_advance * align;
    if (dry) return e.x_advance;
    if (back) {
        cairo_save(cr);
        set_rgb(cr, g.th->panel, 1);
        cairo_rectangle(cr, x0 - 1, y, e.x_advance + 2, 15);
        cairo_fill(cr);
        cairo_restore(cr);
    }
    cairo_move_to(cr, x0, y + 12);
    cairo_show_text(cr, s);
    return e.x_advance;
}

static void paint_plot(cairo_t *cr, int W, int H, int with_cursor)
{
    set_rgb(cr, g.th->panel, 1);
    cairo_paint(cr);
    if (W < 20 || H < 20) return;
    cairo_select_font_face(cr, "Sans", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_NORMAL);
    cairo_set_font_size(cr, 12);

    GraphTick xt[80], yt[80];
    int nx = graph_ticks(g_view.x0, g_view.x1, W, g_deg ? GAX_DEG : GAX_PI, xt, 80);
    int ny = graph_ticks(g_view.y0, g_view.y1, H, GAX_NUM, yt, 80);
    double ax = graph_py(&g_view, H, 0), ay = graph_px(&g_view, W, 0);

    cairo_set_line_width(cr, 1);
    set_rgb(cr, g.th->border, 1);
    for (int i = 0; i < nx; i++) { double x = floor(graph_px(&g_view, W, xt[i].v)) + 0.5; seg(cr, x, 0, x, H); }
    for (int i = 0; i < ny; i++) { double y = floor(graph_py(&g_view, H, yt[i].v)) + 0.5; seg(cr, 0, y, W, y); }
    set_rgb(cr, g.th->text, 0.8);
    cairo_set_line_width(cr, 1.4);
    if (ax >= 0 && ax <= H) seg(cr, 0, ax, W, ax);
    if (ay >= 0 && ay <= W) seg(cr, ay, 0, ay, H);

    GraphCurve cv = { 0 };
    for (int f = 0; f < GRAPH_NF; f++) {
        if (!fn[f] || !g_show[f] || !graph_sample(g.calc, fn[f], &g_view, W, H, &cv)) continue;
        static const double dash[] = { 6, 4 };
        cairo_set_dash(cr, dash, 2, 0);
        cairo_set_line_width(cr, 1);
        set_rgb(cr, GRAPH_COLORS[f], 0.6);
        for (int a = 0; a < cv.nasym; a++) { double x = graph_px(&g_view, W, cv.asym[a]); seg(cr, x, 0, x, H); }
        cairo_set_dash(cr, NULL, 0, 0);
        cairo_set_line_width(cr, 2.2);
        cairo_set_line_join(cr, CAIRO_LINE_JOIN_ROUND);
        set_rgb(cr, GRAPH_COLORS[f], 1);
        for (int s = 0; s < cv.nseg; s++) {
            int a = cv.seg[s], b = s + 1 < cv.nseg ? cv.seg[s + 1] : cv.n;
            if (b - a < 2) continue;
            cairo_move_to(cr, cv.pt[a].x, cv.pt[a].y);
            for (int i = a + 1; i < b; i++) cairo_line_to(cr, cv.pt[i].x, cv.pt[i].y);
            cairo_stroke(cr);
        }
    }
    graph_curve_free(&cv);

    /* rótulos de los ejes */
    set_rgb(cr, g.th->dim, 1);
    double ly = ax >= 0 && ax <= H - 20 ? ax + 4 : ax > H - 20 ? H - 18 : 4;
    for (int i = 0; i < nx; i++) {
        if (fabs(xt[i].v) < 1e-12 && ay >= 0 && ay <= W) continue;
        double x = graph_px(&g_view, W, xt[i].v), w = label_at(cr, xt[i].label, 0, 0, 0, 0, 1);
        if (x - w / 2 < 2 || x + w / 2 > W - 2) continue;
        set_rgb(cr, g.th->dim, 1);
        label_at(cr, xt[i].label, x, ly, 0.5, 1, 0);
    }
    double lx = ay < 40 ? 4 : ay > W ? W - 4 : ay - 4, lalign = ay < 40 ? 0 : 1;
    for (int i = 0; i < ny; i++) {
        double y = graph_py(&g_view, H, yt[i].v);
        if (y < 8 || y > H - 8) continue;
        set_rgb(cr, g.th->dim, 1);
        if (fabs(yt[i].v) < 1e-12) {
            if (ay >= 40 && ay <= W && ax >= 0 && ax <= H) label_at(cr, "0", ay - 4, ax + 4, 1, 1, 0);
            continue;
        }
        label_at(cr, yt[i].label, lx, y - 8, lalign, 1, 0);
    }

    /* nombres de los ejes en sus extremos: x y -x sobre el eje x, y y -y a la derecha del eje y
     * (si un eje queda fuera de la vista, en el borde más cercano) */
    if (g_axnames) {
        cairo_save(cr);
        cairo_set_font_size(cr, 15);
        set_rgb(cr, g.th->text, 1);
        double m = 6, base = ax < 24 ? 20 : ax > H ? H - m : ax - m, xy = ay < 0 ? m : ay > W - 40 ? W - 40 : ay + m;
        cairo_text_extents_t e;
        cairo_text_extents(cr, "x", &e);
        cairo_move_to(cr, W - m - e.x_advance, base);
        cairo_show_text(cr, "x");
        cairo_move_to(cr, m, base);
        cairo_show_text(cr, "-x");
        cairo_move_to(cr, xy, m + 14);
        cairo_show_text(cr, "y");
        cairo_move_to(cr, xy, H - m - 2);
        cairo_show_text(cr, "-y");
        cairo_restore(cr);
    }

    if (!with_cursor || !mouse_in || dragging) return;
    /* el cursor: línea, un punto sobre cada curva y los valores */
    static const double dot[] = { 2, 3 };
    cairo_set_dash(cr, dot, 2, 0);
    cairo_set_line_width(cr, 1);
    set_rgb(cr, g.th->dim, 0.7);
    seg(cr, floor(mouse_x) + 0.5, 0, floor(mouse_x) + 0.5, H);
    cairo_set_dash(cr, NULL, 0, 0);
    double x = graph_ux(&g_view, W, mouse_x);
    char lines[GRAPH_NF + 1][96], b[64];
    unsigned colors[GRAPH_NF + 1];
    int n = 0;
    graph_x_text(x, g_deg, b, sizeof b);
    snprintf(lines[n], sizeof lines[n], "x = %s", b);
    colors[n++] = g.th->text;
    for (int f = 0; f < GRAPH_NF; f++) {
        cnum y;
        if (!fn[f] || !g_show[f]) continue;
        if (calc_fn_eval(g.calc, fn[f], x, &y)) {
            graph_num(y, b, sizeof b);
            double py = graph_py(&g_view, H, y);
            if (py > -5 && py < H + 5) {
                set_rgb(cr, GRAPH_COLORS[f], 1);
                cairo_arc(cr, mouse_x, py, 4, 0, 2 * G_PI);
                cairo_fill(cr);
            }
        } else snprintf(b, sizeof b, "%s", T("sin valor"));
        snprintf(lines[n], sizeof lines[n], "y%d = %s", f + 1, b);
        colors[n++] = GRAPH_COLORS[f];
    }
    double wmax = 0;
    for (int i = 0; i < n; i++) { double w = label_at(cr, lines[i], 0, 0, 0, 0, 1); if (w > wmax) wmax = w; }
    double bx = 8, by = 8, bw = wmax + 16, bh = n * 16 + 10;
    if (mouse_x < bx + bw + 20 && mouse_y < by + bh + 20) bx = W - 8 - bw;   /* no tapa el cursor */
    set_rgb(cr, g.th->back, 1);
    cairo_rectangle(cr, bx, by, bw, bh);
    cairo_fill_preserve(cr);
    set_rgb(cr, g.th->border, 1);
    cairo_stroke(cr);
    for (int i = 0; i < n; i++) {
        set_rgb(cr, colors[i], 1);
        label_at(cr, lines[i], bx + 8, by + 5 + i * 16, 0, 0, 0);
    }
}

static gboolean on_draw(GtkWidget *w, cairo_t *cr, gpointer ud)
{
    (void)ud;
    paint_plot(cr, gtk_widget_get_allocated_width(w), gtk_widget_get_allocated_height(w), 1);
    return TRUE;
}

static gboolean on_swatch_draw(GtkWidget *w, cairo_t *cr, gpointer ud)
{
    int i = GPOINTER_TO_INT(ud);
    set_rgb(cr, GRAPH_COLORS[i], 1);
    cairo_rectangle(cr, 0, 0, gtk_widget_get_allocated_width(w), gtk_widget_get_allocated_height(w));
    cairo_fill(cr);
    return TRUE;
}

static void copy_image(void)
{
    int W = gtk_widget_get_allocated_width(w_plot), H = gtk_widget_get_allocated_height(w_plot);
    cairo_surface_t *s = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, W, H);
    cairo_t *cr = cairo_create(s);
    paint_plot(cr, W, H, 0);
    cairo_destroy(cr);
    GdkPixbuf *p = gdk_pixbuf_get_from_surface(s, 0, 0, W, H);
    if (p) {
        gtk_clipboard_set_image(gtk_clipboard_get(GDK_SELECTION_CLIPBOARD), p);
        g_object_unref(p);
        app_note(T("Gráfica copiada al portapapeles como imagen."), 0);
    }
    cairo_surface_destroy(s);
}

/* ---------- ratón y teclado sobre la gráfica ---------- */

static gboolean on_motion(GtkWidget *w, GdkEventMotion *ev, gpointer ud)
{
    (void)ud;
    int W = gtk_widget_get_allocated_width(w), H = gtk_widget_get_allocated_height(w);
    if (dragging) {
        graph_pan(&g_view, ev->x - drag_x, ev->y - drag_y, W, H);
        if (ev->y != drag_y) g_auto = 0;
        drag_x = ev->x;
        drag_y = ev->y;
        changed(0);
    }
    mouse_in = 1;
    mouse_x = ev->x;
    mouse_y = ev->y;
    gtk_widget_queue_draw(w);
    return TRUE;
}

static gboolean on_leave(GtkWidget *w, GdkEventCrossing *ev, gpointer ud)
{
    (void)ev; (void)ud;
    mouse_in = 0;
    gtk_widget_queue_draw(w);
    return FALSE;
}

static gboolean on_press(GtkWidget *w, GdkEventButton *ev, gpointer ud)
{
    (void)ud;
    gtk_widget_grab_focus(w);
    if (ev->button != 1) return FALSE;
    if (ev->type == GDK_2BUTTON_PRESS) { dragging = 0; reset_view(); return TRUE; }
    dragging = 1;
    drag_x = ev->x;
    drag_y = ev->y;
    return TRUE;
}

static gboolean on_release(GtkWidget *w, GdkEventButton *ev, gpointer ud)
{
    (void)ev; (void)ud;
    dragging = 0;
    gtk_widget_queue_draw(w);
    return TRUE;
}

static gboolean on_scroll(GtkWidget *w, GdkEventScroll *ev, gpointer ud)
{
    (void)ud;
    double dy = 0;
    if (ev->direction == GDK_SCROLL_UP) dy = -1;
    else if (ev->direction == GDK_SCROLL_DOWN) dy = 1;
    else if (ev->direction == GDK_SCROLL_SMOOTH) dy = ev->delta_y;
    if (dy == 0) return FALSE;
    int W = gtk_widget_get_allocated_width(w), H = gtk_widget_get_allocated_height(w);
    double factor = dy < 0 ? 0.8 : 1.25, fx = ev->x / W, fy = ev->y / H;
    if (ev->state & GDK_SHIFT_MASK) graph_zoom_axis(&g_view, 1, fx, factor);
    else if (ev->state & GDK_CONTROL_MASK) { graph_zoom_axis(&g_view, 0, fy, factor); g_auto = 0; }
    else { graph_zoom(&g_view, fx, fy, factor); g_auto = 0; }
    changed(1);
    return TRUE;
}

static gboolean on_plot_key(GtkWidget *w, GdkEventKey *ev, gpointer ud)
{
    (void)ud;
    int W = gtk_widget_get_allocated_width(w), H = gtk_widget_get_allocated_height(w);
    double dx = ev->keyval == GDK_KEY_Left ? W / 10.0 : ev->keyval == GDK_KEY_Right ? -W / 10.0 : 0;
    double dy = ev->keyval == GDK_KEY_Up ? H / 10.0 : ev->keyval == GDK_KEY_Down ? -H / 10.0 : 0;
    if (dx || dy) { graph_pan(&g_view, dx, dy, W, H); if (dy) g_auto = 0; changed(1); return TRUE; }
    if (ev->keyval == GDK_KEY_plus || ev->keyval == GDK_KEY_KP_Add) { graph_zoom(&g_view, 0.5, 0.5, 0.8); g_auto = 0; changed(1); return TRUE; }
    if (ev->keyval == GDK_KEY_minus || ev->keyval == GDK_KEY_KP_Subtract) { graph_zoom(&g_view, 0.5, 0.5, 1.25); g_auto = 0; changed(1); return TRUE; }
    return FALSE;
}

/* ---------- controles ---------- */

static void on_expr(GtkEditable *e, gpointer ud)
{
    (void)e;
    int i = GPOINTER_TO_INT(ud);
    snprintf(g_expr[i], sizeof g_expr[i], "%s", gtk_entry_get_text(GTK_ENTRY(w_expr[i])));
    compile_all();
    changed(1);
}

static void on_show(GtkToggleButton *t, gpointer ud)
{
    g_show[GPOINTER_TO_INT(ud)] = gtk_toggle_button_get_active(t);
    changed(1);
}

static void on_view(GtkEditable *e, gpointer ud) { (void)e; (void)ud; if (!building) read_view(); }

static gboolean on_view_out(GtkWidget *w, GdkEvent *ev, gpointer ud) { (void)w; (void)ev; (void)ud; show_view(); return FALSE; }

static void on_autoy(GtkToggleButton *t, gpointer ud)
{
    (void)ud;
    if (building) return;
    g_auto = gtk_toggle_button_get_active(t);
    if (!g_auto) read_view();
    changed(1);
}

static void on_axnames(GtkToggleButton *t, gpointer ud)
{
    (void)ud;
    g_axnames = gtk_toggle_button_get_active(t);
    gtk_widget_queue_draw(w_plot);
}

static void on_unit(GtkComboBox *c, gpointer ud)
{
    (void)ud;
    if (building) return;
    int deg = gtk_combo_box_get_active(c) == 1;
    if (deg == g_deg) return;
    double k = deg ? 180 / G_PI : G_PI / 180;
    g_view.x0 *= k;
    g_view.x1 *= k;
    g_view.deg = g_deg = deg;
    compile_all();
    changed(1);
}

static void on_an(GtkComboBox *c, gpointer ud)
{
    (void)ud;
    g_an = gtk_combo_box_get_active(c);
    if (g_an < 0) g_an = 0;
    analyze();
}

static void on_model(GtkEditable *e, gpointer ud)
{
    (void)e;
    int i = GPOINTER_TO_INT(ud);
    snprintf(g_model[i], sizeof g_model[i], "%s", gtk_entry_get_text(GTK_ENTRY(w_m[i])));
}

static void on_model_fn(GtkComboBox *c, gpointer ud) { (void)ud; g_model_fn = gtk_combo_box_get_active(c); }

static void on_model_use(GtkWidget *w, gpointer ud)
{
    (void)w; (void)ud;
    char e[256];
    graph_model_expr(g_model_fn, g_model[0], g_model[1], g_model[2], g_model[3], e, sizeof e);
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(w_show[0]), TRUE);
    gtk_entry_set_text(GTK_ENTRY(w_expr[0]), e);   /* "changed" la compila y la dibuja */
    gtk_combo_box_set_active(GTK_COMBO_BOX(w_an_fn), 0);
}

static void on_reset(GtkWidget *w, gpointer ud) { (void)w; (void)ud; reset_view(); }
static void on_copy(GtkWidget *w, gpointer ud) { (void)w; (void)ud; copy_image(); }

static gboolean on_key(GtkWidget *w, GdkEventKey *ev, gpointer ud)
{
    (void)ud;
    if (ev->keyval == GDK_KEY_Escape) { gtk_widget_destroy(w); return TRUE; }
    return FALSE;
}

static void on_destroy(GtkWidget *w, gpointer ud)
{
    (void)w; (void)ud;
    if (analysis_timer) g_source_remove(analysis_timer);
    analysis_timer = 0;
    for (int i = 0; i < GRAPH_NF; i++) { calc_fn_free(fn[i]); fn[i] = NULL; }
    g.graphs = NULL;
    w_plot = w_error = NULL;
    mouse_in = dragging = 0;
}

void graphs_theme(void) { if (g.graphs) gtk_widget_queue_draw(g.graphs); }

void graphs_relabel(void)
{
    if (!g.graphs) return;
    building = 1;
    gtk_combo_box_text_remove_all(GTK_COMBO_BOX_TEXT(w_unit));
    gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(w_unit), T("Radianes"));
    gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(w_unit), T("Grados"));
    gtk_combo_box_set_active(GTK_COMBO_BOX(w_unit), g_deg);
    building = 0;
    compile_all();
    analyze();
    gtk_widget_queue_draw(w_plot);
}

static GtkWidget *label(const char *text, GtkWidget *target, const char *cls)
{
    GtkWidget *l = gtk_label_new(NULL);
    if (text) tr_widget(l, text);
    gtk_label_set_xalign(GTK_LABEL(l), 0.0f);
    if (target) gtk_label_set_mnemonic_widget(GTK_LABEL(l), target);
    if (cls) gtk_style_context_add_class(gtk_widget_get_style_context(l), cls);
    return l;
}

static GtkWidget *entry(const char *text, int chars)
{
    GtkWidget *e = gtk_entry_new();
    gtk_entry_set_text(GTK_ENTRY(e), text);
    gtk_entry_set_width_chars(GTK_ENTRY(e), chars);
    return e;
}

void graphs_show(void)
{
    if (g.graphs) {
        gtk_window_present(GTK_WINDOW(g.graphs));
        return;
    }
    if (g_deg < 0) g_deg = calc_get_angle(g.calc) == ANG_DEG;   /* la primera vez, como la calculadora */
    if (g_view.x1 <= g_view.x0 || g_view.deg != g_deg) graph_view_default(&g_view, g_deg);
    GtkWidget *win = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    tr_widget(win, "Gráficas de funciones — AmazingCalc");
    gtk_window_set_default_size(GTK_WINDOW(win), 1040, 700);
    gtk_window_set_transient_for(GTK_WINDOW(win), GTK_WINDOW(g.main));
    gtk_window_set_destroy_with_parent(GTK_WINDOW(win), TRUE);
    g_signal_connect(win, "destroy", G_CALLBACK(on_destroy), NULL);
    g_signal_connect(win, "key-press-event", G_CALLBACK(on_key), NULL);

    GtkWidget *hbox = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12);
    gtk_container_set_border_width(GTK_CONTAINER(hbox), 12);
    gtk_container_add(GTK_CONTAINER(win), hbox);
    GtkWidget *left = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
    gtk_widget_set_size_request(left, 340, -1);
    gtk_box_pack_start(GTK_BOX(hbox), left, FALSE, FALSE, 0);

    building = 1;
    GtkWidget *grid = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(grid), 6);
    gtk_grid_set_column_spacing(GTK_GRID(grid), 6);
    for (int i = 0; i < GRAPH_NF; i++) {
        GtkWidget *sw = gtk_drawing_area_new();
        gtk_widget_set_size_request(sw, 14, 14);
        gtk_widget_set_valign(sw, GTK_ALIGN_CENTER);
        g_signal_connect(sw, "draw", G_CALLBACK(on_swatch_draw), GINT_TO_POINTER(i));
        char t[16];
        snprintf(t, sizeof t, "y_%d =", i + 1);
        w_show[i] = gtk_check_button_new_with_mnemonic(t);
        gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(w_show[i]), g_show[i]);
        w_expr[i] = entry(g_expr[i], 24);
        tr_tooltip(w_show[i], "Muestra u oculta esta curva.");
        tr_tooltip(w_expr[i], "Función de x, con todo lo de la calculadora: 2*sin(x - pi/4) + 1, x^2, f(x)...");
        gtk_widget_set_hexpand(w_expr[i], TRUE);
        g_signal_connect(w_show[i], "toggled", G_CALLBACK(on_show), GINT_TO_POINTER(i));
        g_signal_connect(w_expr[i], "changed", G_CALLBACK(on_expr), GINT_TO_POINTER(i));
        gtk_grid_attach(GTK_GRID(grid), sw, 0, i, 1, 1);
        gtk_grid_attach(GTK_GRID(grid), w_show[i], 1, i, 1, 1);
        gtk_grid_attach(GTK_GRID(grid), w_expr[i], 2, i, 1, 1);
    }
    gtk_box_pack_start(GTK_BOX(left), grid, FALSE, FALSE, 0);
    w_error = label(NULL, NULL, "error-text");
    gtk_label_set_line_wrap(GTK_LABEL(w_error), TRUE);
    gtk_box_pack_start(GTK_BOX(left), w_error, FALSE, FALSE, 0);

    GtkWidget *vg = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(vg), 6);
    gtk_grid_set_column_spacing(GTK_GRID(vg), 6);
    gtk_widget_set_margin_top(vg, 8);
    w_unit = gtk_combo_box_text_new();
    tr_tooltip(w_unit, "Unidad de x: radianes (marcas en múltiplos de π) o grados.");
    g_signal_connect(w_unit, "changed", G_CALLBACK(on_unit), NULL);
    w_x0 = entry("", 8);
    tr_tooltip(w_x0, "Primer valor de x que se ve.");
    w_x1 = entry("", 8);
    tr_tooltip(w_x1, "Último valor de x que se ve.");
    w_y0 = entry("", 8);
    tr_tooltip(w_y0, "Valor de y más bajo que se ve.");
    w_y1 = entry("", 8);
    tr_tooltip(w_y1, "Valor de y más alto que se ve.");
    GtkWidget *ve[4] = { w_x0, w_x1, w_y0, w_y1 };
    for (int i = 0; i < 4; i++) {
        g_signal_connect(ve[i], "changed", G_CALLBACK(on_view), NULL);
        g_signal_connect(ve[i], "focus-out-event", G_CALLBACK(on_view_out), NULL);
    }
    w_autoy = gtk_check_button_new();
    tr_tooltip(w_autoy, "Ajusta y a los valores de las funciones.");
    tr_widget(w_autoy, "y &automática (según las funciones)");
    g_signal_connect(w_autoy, "toggled", G_CALLBACK(on_autoy), NULL);
    gtk_grid_attach(GTK_GRID(vg), label("Unidad de x:", w_unit, NULL), 0, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(vg), w_unit, 1, 0, 2, 1);
    gtk_grid_attach(GTK_GRID(vg), label("x desde, hasta:", w_x0, NULL), 0, 1, 1, 1);
    gtk_grid_attach(GTK_GRID(vg), w_x0, 1, 1, 1, 1);
    gtk_grid_attach(GTK_GRID(vg), w_x1, 2, 1, 1, 1);
    gtk_grid_attach(GTK_GRID(vg), label("y desde, hasta:", w_y0, NULL), 0, 2, 1, 1);
    gtk_grid_attach(GTK_GRID(vg), w_y0, 1, 2, 1, 1);
    gtk_grid_attach(GTK_GRID(vg), w_y1, 2, 2, 1, 1);
    gtk_grid_attach(GTK_GRID(vg), w_autoy, 1, 3, 2, 1);
    w_axnames = gtk_check_button_new();
    tr_tooltip(w_axnames, "Rotula los extremos de los ejes con x, -x, y y -y.");
    tr_widget(w_axnames, "Nom&bres de los ejes (x, -x, y, -y)");
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(w_axnames), g_axnames);
    g_signal_connect(w_axnames, "toggled", G_CALLBACK(on_axnames), NULL);
    gtk_grid_attach(GTK_GRID(vg), w_axnames, 1, 4, 2, 1);
    gtk_box_pack_start(GTK_BOX(left), vg, FALSE, FALSE, 0);

    GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    gtk_box_set_homogeneous(GTK_BOX(row), TRUE);
    GtkWidget *reset = gtk_button_new(), *copy = gtk_button_new();
    tr_widget(reset, "&Vista inicial");
    tr_widget(copy, "&Copiar imagen");
    tr_tooltip(reset, "Vuelve a la vista inicial (también doble clic en la gráfica).");
    tr_tooltip(copy, "Copia la gráfica al portapapeles como imagen.");
    g_signal_connect(reset, "clicked", G_CALLBACK(on_reset), NULL);
    g_signal_connect(copy, "clicked", G_CALLBACK(on_copy), NULL);
    gtk_box_pack_start(GTK_BOX(row), reset, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(row), copy, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(left), row, FALSE, FALSE, 0);

    GtkWidget *ml = label("Modelo:  y = A·f(B·x + C) + D", NULL, "dim-label");
    gtk_widget_set_margin_top(ml, 10);
    gtk_box_pack_start(GTK_BOX(left), ml, FALSE, FALSE, 0);
    row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4);
    w_model_fn = gtk_combo_box_text_new();
    tr_tooltip(w_model_fn, "Función del modelo: seno, coseno o tangente.");
    static const char *const FNS[] = { "sin", "cos", "tan" };
    for (int i = 0; i < 3; i++) gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(w_model_fn), FNS[i]);
    gtk_combo_box_set_active(GTK_COMBO_BOX(w_model_fn), g_model_fn);
    g_signal_connect(w_model_fn, "changed", G_CALLBACK(on_model_fn), NULL);
    gtk_box_pack_start(GTK_BOX(row), w_model_fn, FALSE, FALSE, 0);
    static const char *const ML[] = { "A", "B", "C", "D" };
    for (int i = 0; i < 4; i++) {
        gtk_box_pack_start(GTK_BOX(row), gtk_label_new(ML[i]), FALSE, FALSE, 2);
        w_m[i] = entry(g_model[i], 4);
        static const char *const MTIP[4] = { "A: amplitud (estira en vertical).", "B: frecuencia angular (el período es 2π/B).",
                                             "C: desfase (el corrimiento horizontal es −C/B).", "D: línea media (sube o baja la curva)." };
        tr_tooltip(w_m[i], MTIP[i]);
        g_signal_connect(w_m[i], "changed", G_CALLBACK(on_model), GINT_TO_POINTER(i));
        gtk_box_pack_start(GTK_BOX(row), w_m[i], TRUE, TRUE, 0);
    }
    gtk_box_pack_start(GTK_BOX(left), row, FALSE, FALSE, 0);
    GtkWidget *use = gtk_button_new();
    tr_widget(use, "&Poner el modelo en y1");
    tr_tooltip(use, "Escribe el modelo en y1 para graficarlo.");
    g_signal_connect(use, "clicked", G_CALLBACK(on_model_use), NULL);
    gtk_box_pack_start(GTK_BOX(left), use, FALSE, FALSE, 0);

    row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    gtk_widget_set_margin_top(row, 10);
    w_an_fn = gtk_combo_box_text_new();
    tr_tooltip(w_an_fn, "Curva que se analiza.");
    for (int i = 0; i < GRAPH_NF; i++) {
        char t[8];
        snprintf(t, sizeof t, "y%d", i + 1);
        gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(w_an_fn), t);
    }
    gtk_combo_box_set_active(GTK_COMBO_BOX(w_an_fn), g_an);
    g_signal_connect(w_an_fn, "changed", G_CALLBACK(on_an), NULL);
    gtk_box_pack_start(GTK_BOX(row), label("A&nalizar:", w_an_fn, NULL), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(row), w_an_fn, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(left), row, FALSE, FALSE, 0);
    w_analysis = gtk_text_view_new();
    tr_tooltip(w_analysis, "Corte con el eje y, período, amplitud, línea media, desfase, máximos, mínimos, ceros y asíntotas.");
    gtk_text_view_set_editable(GTK_TEXT_VIEW(w_analysis), FALSE);
    gtk_text_view_set_cursor_visible(GTK_TEXT_VIEW(w_analysis), FALSE);
    gtk_text_view_set_wrap_mode(GTK_TEXT_VIEW(w_analysis), GTK_WRAP_WORD);
    gtk_text_view_set_left_margin(GTK_TEXT_VIEW(w_analysis), 6);
    GtkWidget *sc = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(sc), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_scrolled_window_set_shadow_type(GTK_SCROLLED_WINDOW(sc), GTK_SHADOW_IN);
    gtk_container_add(GTK_CONTAINER(sc), w_analysis);
    gtk_box_pack_start(GTK_BOX(left), sc, TRUE, TRUE, 0);

    GtkWidget *right = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
    gtk_box_pack_start(GTK_BOX(hbox), right, TRUE, TRUE, 0);
    GtkWidget *frame = gtk_frame_new(NULL);
    gtk_frame_set_shadow_type(GTK_FRAME(frame), GTK_SHADOW_IN);
    w_plot = gtk_drawing_area_new();
    tr_tooltip(w_plot, "Rueda: acercar o alejar (Mayús: sólo x; Ctrl: sólo y). Arrastrar: mover. Doble clic: vista inicial.");
    gtk_widget_set_can_focus(w_plot, TRUE);
    gtk_widget_add_events(w_plot, GDK_BUTTON_PRESS_MASK | GDK_BUTTON_RELEASE_MASK | GDK_POINTER_MOTION_MASK |
                                  GDK_LEAVE_NOTIFY_MASK | GDK_SCROLL_MASK | GDK_KEY_PRESS_MASK);
    g_signal_connect(w_plot, "draw", G_CALLBACK(on_draw), NULL);
    g_signal_connect(w_plot, "motion-notify-event", G_CALLBACK(on_motion), NULL);
    g_signal_connect(w_plot, "leave-notify-event", G_CALLBACK(on_leave), NULL);
    g_signal_connect(w_plot, "button-press-event", G_CALLBACK(on_press), NULL);
    g_signal_connect(w_plot, "button-release-event", G_CALLBACK(on_release), NULL);
    g_signal_connect(w_plot, "scroll-event", G_CALLBACK(on_scroll), NULL);
    g_signal_connect(w_plot, "key-press-event", G_CALLBACK(on_plot_key), NULL);
    gtk_container_add(GTK_CONTAINER(frame), w_plot);
    gtk_box_pack_start(GTK_BOX(right), frame, TRUE, TRUE, 0);
    GtkWidget *hint = label("Rueda: acercar o alejar (Mayús: sólo x; Ctrl: sólo y) · Arrastrar: mover · "
                            "Doble clic: vista inicial · Las funciones usan x y lo definido en la calculadora.", NULL, "dim-label");
    gtk_label_set_line_wrap(GTK_LABEL(hint), TRUE);
    gtk_box_pack_start(GTK_BOX(right), hint, FALSE, FALSE, 0);

    g.graphs = win;
    building = 0;
    compile_all();
    graphs_relabel();
    gtk_widget_show_all(win);
    gtk_widget_set_visible(w_error, strlen(gtk_label_get_text(GTK_LABEL(w_error))) > 0);
    changed(1);
    gtk_widget_grab_focus(w_expr[0]);
}
