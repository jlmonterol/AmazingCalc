/* particulas.c — ventana Herramientas > Partículas elementales (GTK): las partículas del modelo
 * estándar y los hadrones más comunes dibujados con cairo como círculos, agrupados por
 * secciones (quarks, leptones, bosones, bariones y mesones) y coloreados por tipo. Un clic abre
 * la ficha con todos sus datos (detalle.c); doble clic (o Enter) inserta su masa en MeV/c². El
 * interruptor Antipartículas (arriba de la leyenda, o la tecla A) muestra las antipartículas en
 * su lugar. Los datos salen de
 * particulas.csv; la disposición es común con Win32: ../common/periodica.c */
#include "gui.h"
#include "periodica.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static PpParticle pts[PP_MAX];
static int npts, rows_used;
static int sel = -1, hover = -1;   /* índices en pts */
static int anti;                   /* se muestran las antipartículas */
static char load_error[300];
static GtkWidget *q_area, *q_mass;

typedef struct { double x0, y0, cell, band; } Geo;

static Geo geometry(int w, int h)
{
    Geo gm;
    double m = 12;
    gm.band = 22;
    int bands = pp_bands_before(rows_used);
    double aw = w - 2 * m, ah = h - 2 * m - bands * gm.band;
    double cw = aw / PP_COLS, ch = ah / rows_used;
    gm.cell = cw < ch ? cw : ch;
    if (gm.cell < 34) gm.cell = 34;
    gm.x0 = m + (aw - gm.cell * PP_COLS) / 2;
    gm.y0 = m;
    return gm;
}

/* parte de arriba de la fila r de la columna col: debajo de las franjas de títulos que hay
 * antes del comienzo de su sección (dentro de una sección las filas van seguidas) */
static double row_top(const Geo *gm, int col, int r)
{
    int c0 = 0, r0 = r, c1, r1, s = pp_section_of(col, r);
    if (s >= 0) pp_section(s, &c0, &r0, &c1, &r1);
    return gm->y0 + r * gm->cell + pp_bands_before(r0 + 1) * gm->band;
}

/* centro y radio del círculo de la celda (col, row) */
static void circle_at(const Geo *gm, int col, int row, double *cx, double *cy, double *rad)
{
    *cx = gm->x0 + col * gm->cell + gm->cell / 2;
    *cy = row_top(gm, col, row) + gm->cell / 2;
    *rad = gm->cell / 2 - gm->cell / 10;
}

/* fondo de los recuadros de las secciones: casi el de la ventana en el tema claro */
static unsigned section_fill(void)
{
    return g.th->dark ? g.th->panel : 0xF2F2F2;
}

/* recuadro del interruptor Antipartículas: arriba de la leyenda, a la derecha de los mesones */
static void anti_box(const Geo *gm, double *x, double *y, double *w, double *h)
{
    *x = gm->x0 + 8 * gm->cell + 10;
    *y = row_top(gm, 0, 4) + 2;
    *h = gm->cell * 3 / 4;
    if (*h > 46) *h = 46;
    if (*h < 34) *h = 34;
    *w = gm->x0 + PP_COLS * gm->cell - 4 - *x;
}

static Geo area_geometry(void)
{
    return geometry(gtk_widget_get_allocated_width(q_area), gtk_widget_get_allocated_height(q_area));
}

static int hit(double x, double y)
{
    Geo gm = area_geometry();
    for (int i = 0; i < npts; i++) {
        double cx, cy, r;
        circle_at(&gm, pts[i].col, pts[i].row, &cx, &cy, &r);
        if ((x - cx) * (x - cx) + (y - cy) * (y - cy) <= r * r) return i;
    }
    return -1;
}

/* ancho en píxeles de s con la fuente del tamaño size */
static int text_width(cairo_t *cr, const char *s, double size)
{
    PangoLayout *l = pango_cairo_create_layout(cr);
    PangoFontDescription *fd = pango_font_description_from_string("Sans");
    pango_font_description_set_absolute_size(fd, size * PANGO_SCALE);
    pango_font_description_set_weight(fd, PANGO_WEIGHT_SEMIBOLD);
    pango_layout_set_font_description(l, fd);
    pango_layout_set_text(l, s, -1);
    int tw, th;
    pango_layout_get_pixel_size(l, &tw, &th);
    pango_font_description_free(fd);
    g_object_unref(l);
    return tw;
}

static void circle(cairo_t *cr, double cx, double cy, double r, unsigned fill, unsigned edge, double thick)
{
    cairo_new_path(cr);
    cairo_arc(cr, cx, cy, r - thick / 2, 0, 2 * G_PI);
    nc_rgb(cr, fill);
    cairo_fill_preserve(cr);
    nc_rgb(cr, edge);
    cairo_set_line_width(cr, thick);
    cairo_stroke(cr);
}

static gboolean on_draw(GtkWidget *w, cairo_t *cr, gpointer ud)
{
    (void)ud;
    const Theme *t = g.th;
    int W = gtk_widget_get_allocated_width(w), H = gtk_widget_get_allocated_height(w);
    nc_rgb(cr, t->back);
    cairo_paint(cr);
    if (!npts) {
        nc_rgb(cr, t->error);
        nc_text(cr, load_error, 20, 20, W - 40, 14, 0, 0);
        return TRUE;
    }
    Geo gm = geometry(W, H);

    /* secciones: un recuadro con su título encima */
    for (int s = 0; s < PP_NSECTIONS; s++) {
        int c0, r0, c1, r1;
        const char *name = pp_section(s, &c0, &r0, &c1, &r1);
        if (r1 >= rows_used) continue;
        int any = 0;
        for (int i = 0; i < npts && !any; i++) any = pp_section_of(pts[i].col, pts[i].row) == s;
        if (!any) continue;
        double x = gm.x0 + c0 * gm.cell + 2, y = row_top(&gm, c0, r0) + 1;
        double fw = (c1 - c0 + 1) * gm.cell - 4, fh = row_top(&gm, c0, r1) + gm.cell - 1 - y;
        nc_rounded(cr, x + 0.5, y + 0.5, fw, fh, 6);
        nc_rgb(cr, section_fill());
        cairo_fill_preserve(cr);
        nc_rgb(cr, t->border);
        cairo_set_line_width(cr, 1);
        cairo_stroke(cr);
        nc_rgb(cr, t->dim);
        nc_text(cr, T(name), x + 4, y - gm.band + 3, fw + 40, 13, 1, 0);
    }

    /* interruptor Antipartículas: recuadro con borde de acento, un círculo de muestra, el
     * texto y un interruptor (encendido: relleno del color de acento) */
    double ax, ay, aw, ah;
    anti_box(&gm, &ax, &ay, &aw, &ah);
    nc_rounded(cr, ax + 1, ay + 1, aw - 2, ah - 2, 8);
    nc_rgb(cr, anti ? t->select : t->panel);
    cairo_fill_preserve(cr);
    nc_rgb(cr, t->accent);
    cairo_set_line_width(cr, 2);
    cairo_stroke(cr);
    double d = ah * 0.55;
    circle(cr, ax + 10 + d / 2, ay + ah / 2, d / 2, t->panel, t->dim, 2);
    double sw = 40, sh = 20, sx = ax + aw - 10 - sw, sy = ay + (ah - sh) / 2;
    nc_rounded(cr, sx + 0.5, sy + 0.5, sw - 1, sh - 1, sh / 2 - 0.5);
    nc_rgb(cr, anti ? t->accent : t->panel);
    cairo_fill_preserve(cr);
    nc_rgb(cr, anti ? t->accent : t->dim);
    cairo_set_line_width(cr, 1);
    cairo_stroke(cr);
    double k = sh - 8, kx = anti ? sx + sw - 4 - k : sx + 4;
    circle(cr, kx + k / 2, sy + sh / 2, k / 2, anti ? t->on_accent : t->dim, anti ? t->on_accent : t->dim, 1);
    nc_rgb(cr, t->text);
    nc_text(cr, T("Antipartículas"), ax + 10 + d + 8, ay + (ah - 13 * 1.25) / 2, sx - ax - d - 24, 13, 1, 0);

    /* leyenda de tipos: debajo del interruptor, en dos columnas */
    {
        double lx = ax, ly = ay + ah + 8, lw = aw / 2;
        double lh = (row_top(&gm, 0, 6) + gm.cell - ly) / 3, dd = lh * 0.6 > 26 ? 26 : lh * 0.6;
        for (int i = 0; i < PP_NTYPES; i++) {
            int col = i / 3, row = i % 3;
            double cx = lx + col * lw + dd / 2, cy = ly + row * lh + lh / 2;
            circle(cr, cx, cy, dd / 2, pp_color(pp_type(i), t->dark), t->border, 1);
            nc_rgb(cr, t->text);
            nc_text(cr, T(pp_type(i)), cx + dd / 2 + 6, cy - 8, lw - dd - 8, 12, 0, 0);
        }
    }

    /* partículas */
    unsigned ink = t->dark ? 0xF0F0F0 : 0x1E1E1E;
    for (int i = 0; i < npts; i++) {
        const PpParticle *p = &pts[i];
        double cx, cy, r;
        circle_at(&gm, p->col, p->row, &cx, &cy, &r);
        int outline = anti && p->anti[0] && strcmp(p->anti, p->sign);
        unsigned color = pp_color(p->type, t->dark);
        int marked = i == sel || i == hover;
        double thick = i == sel ? 3 : i == hover ? 2 : 1;
        /* las antipartículas (distintas de su partícula) van sin relleno, con el borde del color */
        if (outline) circle(cr, cx, cy, r, section_fill(), marked ? t->accent : color, thick > 3 ? thick : 3);
        else circle(cr, cx, cy, r, color, marked ? t->accent : t->border, thick);
        nc_rgb(cr, outline ? t->text : ink);
        const char *s = pp_sign(p, anti);
        double size = gm.cell * 0.30;
        if (text_width(cr, s, size) > 2 * r * 0.85) size = gm.cell * 0.22;
        nc_text(cr, s, cx - r, cy - size * 0.68, 2 * r, size, 1, 0.5);
    }
    return TRUE;
}

/* abre o actualiza la ficha de la partícula elegida */
static void show_detail(int force)
{
    if (sel < 0 || !g.particles) return;
    if (!force && detail_owner() != DETAIL_PARTICLE) return;
    Detail d;
    pp_detail(&pts[sel], anti, g.th->dark, &d);
    detail_show(&d, DETAIL_PARTICLE, g.particles);
}

static void select_index(int i, int open)
{
    if (i < 0 || i >= npts) return;
    sel = i;
    gtk_widget_set_sensitive(q_mass, TRUE);
    gtk_widget_queue_draw(q_area);
    show_detail(open);
}

static void insert_mass(void)
{
    if (sel >= 0 && pts[sel].mass[0]) app_insert(pts[sel].mass);
}

/* la partícula más cercana en la dirección (dx, dy) de la cuadrícula */
static int neighbour(int dx, int dy)
{
    if (sel < 0) return npts ? 0 : -1;
    int best = -1, bestd = 1 << 30;
    for (int i = 0; i < npts; i++) {
        int ddx = pts[i].col - pts[sel].col, ddy = pts[i].row - pts[sel].row;
        if (i == sel) continue;
        if (dx && (ddx * dx <= 0 || abs(ddy) > abs(ddx))) continue;
        if (dy && (ddy * dy <= 0 || abs(ddx) > abs(ddy))) continue;
        int d = ddx * ddx * 4 + ddy * ddy * 4 + (dx ? ddy * ddy : ddx * ddx) * 8;
        if (d < bestd) { bestd = d; best = i; }
    }
    return best;
}

/* enciende o apaga la vista de antipartículas */
static void toggle_anti(void)
{
    anti = !anti;
    show_detail(0);
    gtk_widget_queue_draw(q_area);
}

static void on_mass(GtkButton *b, gpointer ud)  { (void)b; (void)ud; insert_mass(); }
static void on_table(GtkButton *b, gpointer ud) { (void)b; (void)ud; tables_show_named("particles"); }

static gboolean on_press(GtkWidget *w, GdkEventButton *ev, gpointer ud)
{
    (void)ud;
    gtk_widget_grab_focus(w);
    if (ev->button != 1) return FALSE;
    Geo gm = area_geometry();
    double ax, ay, aw, ah;
    anti_box(&gm, &ax, &ay, &aw, &ah);
    if (ev->x >= ax && ev->x < ax + aw && ev->y >= ay && ev->y < ay + ah) {
        if (ev->type == GDK_BUTTON_PRESS) toggle_anti();
        return TRUE;
    }
    int h = hit(ev->x, ev->y);
    if (h < 0) return TRUE;
    select_index(h, ev->type != GDK_2BUTTON_PRESS);
    if (ev->type == GDK_2BUTTON_PRESS) insert_mass();
    return TRUE;
}

static gboolean on_motion(GtkWidget *w, GdkEventMotion *ev, gpointer ud)
{
    (void)ud;
    int h = hit(ev->x, ev->y);
    if (h != hover) { hover = h; gtk_widget_queue_draw(w); }
    return FALSE;
}

static gboolean on_leave(GtkWidget *w, GdkEventCrossing *ev, gpointer ud)
{
    (void)ev; (void)ud;
    if (hover >= 0) { hover = -1; gtk_widget_queue_draw(w); }
    return FALSE;
}

/* flechas: partícula vecina; espacio: ficha; Enter inserta la masa; Esc cierra */
static gboolean on_key(GtkWidget *w, GdkEventKey *ev, gpointer ud)
{
    (void)ud;
    int area = gtk_widget_has_focus(q_area);
    switch (ev->keyval) {
    case GDK_KEY_Right: if (!area) return FALSE; select_index(neighbour(1, 0), 0); return TRUE;
    case GDK_KEY_Left:  if (!area) return FALSE; select_index(neighbour(-1, 0), 0); return TRUE;
    case GDK_KEY_Down:  if (!area) return FALSE; select_index(neighbour(0, 1), 0); return TRUE;
    case GDK_KEY_Up:    if (!area) return FALSE; select_index(neighbour(0, -1), 0); return TRUE;
    case GDK_KEY_space: if (!area) return FALSE; show_detail(1); return TRUE;
    case GDK_KEY_a: case GDK_KEY_A: if (!area) return FALSE; toggle_anti(); return TRUE;
    case GDK_KEY_Return: case GDK_KEY_KP_Enter:
        if (!area) return FALSE;
        insert_mass();
        return TRUE;
    case GDK_KEY_Escape:
        gtk_widget_destroy(w);
        return TRUE;
    }
    return FALSE;
}

void particles_relabel(void)
{
    if (!g.particles) return;
    show_detail(0);
    gtk_widget_queue_draw(q_area);
}

void particles_theme(void)
{
    if (!g.particles) return;
    show_detail(0);
    gtk_widget_queue_draw(g.particles);
}

static void on_destroy(GtkWidget *w, gpointer ud)
{
    (void)w; (void)ud;
    g.particles = NULL;
    hover = -1;
}

/* abre la ventana de partículas (o la trae al frente) */
void particles_show(void)
{
    if (g.particles) {
        gtk_window_present(GTK_WINDOW(g.particles));
        return;
    }
    npts = pp_load(g.calc, pts, PP_MAX, load_error, sizeof load_error);
    rows_used = PP_ROWS - 1;   /* sin la fila de "otras", salvo que haga falta */
    for (int i = 0; i < npts; i++) if (pts[i].row + 1 > rows_used) rows_used = pts[i].row + 1;
    if (sel >= npts) sel = -1;

    GtkWidget *win = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    g.particles = win;
    tr_widget(win, "Partículas elementales — AmazingCalc");
    gtk_window_set_default_size(GTK_WINDOW(win), 940, 680);
    gtk_window_set_transient_for(GTK_WINDOW(win), GTK_WINDOW(g.main));
    gtk_window_set_destroy_with_parent(GTK_WINDOW(win), TRUE);
    g_signal_connect(win, "destroy", G_CALLBACK(on_destroy), NULL);
    g_signal_connect(win, "key-press-event", G_CALLBACK(on_key), NULL);

    GtkWidget *vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
    gtk_container_add(GTK_CONTAINER(win), vbox);
    q_area = gtk_drawing_area_new();
    tr_tooltip(q_area, "Clic en una partícula: abre su ficha. La tecla A muestra las antipartículas.");
    gtk_widget_set_size_request(q_area, 700, 440);
    gtk_widget_set_can_focus(q_area, TRUE);
    gtk_widget_add_events(q_area, GDK_BUTTON_PRESS_MASK | GDK_POINTER_MOTION_MASK | GDK_LEAVE_NOTIFY_MASK | GDK_KEY_PRESS_MASK);
    g_signal_connect(q_area, "draw", G_CALLBACK(on_draw), NULL);
    g_signal_connect(q_area, "button-press-event", G_CALLBACK(on_press), NULL);
    g_signal_connect(q_area, "motion-notify-event", G_CALLBACK(on_motion), NULL);
    g_signal_connect(q_area, "leave-notify-event", G_CALLBACK(on_leave), NULL);
    gtk_box_pack_start(GTK_BOX(vbox), q_area, TRUE, TRUE, 0);

    GtkWidget *bottom = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    gtk_container_set_border_width(GTK_CONTAINER(bottom), 10);
    /* abajo: la ayuda y los botones en una fila (los datos van en la ficha) */
    GtkWidget *hint = gtk_label_new("");
    tr_widget(hint, "Clic en una partícula: ficha con todos sus datos; doble clic: inserta su masa (MeV/c²) en la calculadora.");
    gtk_label_set_xalign(GTK_LABEL(hint), 0.0f);
    gtk_label_set_ellipsize(GTK_LABEL(hint), PANGO_ELLIPSIZE_END);
    gtk_widget_set_opacity(hint, 0.75);
    gtk_box_pack_start(GTK_BOX(bottom), hint, TRUE, TRUE, 0);
    GtkWidget *bb = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    q_mass = gtk_button_new();
    tr_tooltip(q_mass, "Escribe la masa de la partícula elegida (en MeV/c²) en la calculadora.");
    tr_widget(q_mass, "Insertar &masa");
    g_signal_connect(q_mass, "clicked", G_CALLBACK(on_mass), NULL);
    GtkWidget *q_table = gtk_button_new();
    tr_tooltip(q_table, "Abre la tabla de partículas en la ventana Tablas.");
    tr_widget(q_table, "Ver como &tabla");
    g_signal_connect(q_table, "clicked", G_CALLBACK(on_table), NULL);
    gtk_box_pack_start(GTK_BOX(bb), q_mass, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(bb), q_table, FALSE, FALSE, 0);
    gtk_box_pack_end(GTK_BOX(bottom), bb, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(vbox), bottom, FALSE, FALSE, 0);

    gtk_widget_set_sensitive(q_mass, sel >= 0);
    gtk_widget_show_all(win);
    gtk_widget_grab_focus(q_area);
}

/* la tabla de partículas cambió (se editó en el visor de tablas): se vuelve a leer */
void particles_data_changed(void)
{
    if (!g.particles) return;
    npts = pp_load(g.calc, pts, PP_MAX, load_error, sizeof load_error);
    rows_used = PP_ROWS - 1;
    for (int i = 0; i < npts; i++) if (pts[i].row + 1 > rows_used) rows_used = pts[i].row + 1;
    if (sel >= npts) sel = -1;
    particles_relabel();
}