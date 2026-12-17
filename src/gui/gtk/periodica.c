/* periodica.c — ventana Herramientas > Tabla periódica (GTK): los 118 elementos dibujados con cairo en
 * su lugar, con el color de su categoría (y el símbolo de radiactividad en los que no tienen
 * isótopos estables). Un clic abre la ficha con todos los datos del elemento (detalle.c); doble clic (o Enter, o el botón) inserta su masa en
 * la calculadora. Las flechas recorren los elementos (y la ficha, si está abierta, los sigue). Los datos y la disposición son comunes con Win32: ../common/periodica.c */
#include "gui.h"
#include "periodica.h"

#include <stdio.h>
#include <string.h>

static PtElement els[PT_MAX];
static int nels;
static int sel = -1, hover = -1;   /* índices en els */
static char load_error[300];
static GtkWidget *p_area, *p_info, *p_mass, *p_formula;

/* geometría: celdas y márgenes para los números de grupo y período */
typedef struct { double x0, y0, cell, gap; } Geo;

static Geo geometry(int w, int h)
{
    Geo gm;
    double m = 10, lab = 18;
    double aw = w - 2 * m - lab, ah = h - 2 * m - lab;
    gm.gap = 2;
    double cw = aw / PT_COLS, ch = ah / (PT_ROWS - 0.5);   /* la fila de separación es media */
    gm.cell = cw < ch ? cw : ch;
    if (gm.cell < 18) gm.cell = 18;
    gm.x0 = m + lab + (aw - gm.cell * PT_COLS) / 2;
    gm.y0 = m + lab;
    return gm;
}

static void cell_rect(const Geo *gm, int row, int col, double *x, double *y, double *s)
{
    *x = gm->x0 + col * gm->cell;
    *y = gm->y0 + row * gm->cell - (row >= 8 ? gm->cell / 2 : 0);
    *s = gm->cell - gm->gap;
}

void nc_rgb(cairo_t *cr, unsigned c)
{
    cairo_set_source_rgb(cr, ((c >> 16) & 0xFF) / 255.0, ((c >> 8) & 0xFF) / 255.0, (c & 0xFF) / 255.0);
}

void nc_rounded(cairo_t *cr, double x, double y, double w, double h, double r)
{
    cairo_new_sub_path(cr);
    cairo_arc(cr, x + w - r, y + r, r, -G_PI / 2, 0);
    cairo_arc(cr, x + w - r, y + h - r, r, 0, G_PI / 2);
    cairo_arc(cr, x + r, y + h - r, r, G_PI / 2, G_PI);
    cairo_arc(cr, x + r, y + r, r, G_PI, 3 * G_PI / 2);
    cairo_close_path(cr);
}

/* escribe s en (x, y); align: 0 izquierda, 0.5 centro, 1 derecha (respecto de w) */
void nc_text(cairo_t *cr, const char *s, double x, double y, double w, double size, int bold, double align)
{
    PangoLayout *l = pango_cairo_create_layout(cr);
    PangoFontDescription *fd = pango_font_description_from_string("Sans");
    pango_font_description_set_absolute_size(fd, size * PANGO_SCALE);
    if (bold) pango_font_description_set_weight(fd, PANGO_WEIGHT_SEMIBOLD);
    pango_layout_set_font_description(l, fd);
    pango_layout_set_text(l, s, -1);
    int tw, th;
    pango_layout_get_pixel_size(l, &tw, &th);
    cairo_move_to(cr, x + (w - tw) * align, y);
    pango_cairo_show_layout(cr, l);
    pango_font_description_free(fd);
    g_object_unref(l);
}

/* símbolo de radiactividad (trébol negro) de lado s en (x, y); frame = 1: sobre un cuadrado
 * amarillo con borde */
void nc_trefoil(cairo_t *cr, double x, double y, double s, int frame)
{
    double cx = x + s / 2, cy = y + s / 2, R = s * (frame ? 0.42 : 0.5);
    if (frame) {
        nc_rounded(cr, x + 0.5, y + 0.5, s - 1, s - 1, s / 8);
        cairo_set_source_rgb(cr, 1.0, 0.84, 0.0);
        cairo_fill_preserve(cr);
        cairo_set_source_rgb(cr, 0.06, 0.06, 0.06);
        cairo_set_line_width(cr, s > 24 ? 2 : 1);
        cairo_stroke(cr);
    }
    cairo_set_source_rgb(cr, 0.06, 0.06, 0.06);
    /* tres aspas de 60°, centradas a 30°, 150° y 270° (dos arriba y una abajo); cairo mide los
     * ángulos hacia abajo, por eso van con el signo cambiado */
    for (int k = 0; k < 3; k++) {
        double a = -(30 + 120 * k) * G_PI / 180;
        cairo_new_path(cr);
        cairo_arc(cr, cx, cy, R * 0.34, a - G_PI / 6, a + G_PI / 6);
        cairo_arc_negative(cr, cx, cy, R, a + G_PI / 6, a - G_PI / 6);
        cairo_close_path(cr);
        cairo_fill(cr);
    }
    cairo_new_path(cr);
    cairo_arc(cr, cx, cy, R * 0.2, 0, 2 * G_PI);
    cairo_fill(cr);
}

/* ancho en píxeles de s con la fuente de tamaño size */
double nc_text_width(cairo_t *cr, const char *s, double size, int bold)
{
    PangoLayout *l = pango_cairo_create_layout(cr);
    PangoFontDescription *fd = pango_font_description_from_string("Sans");
    pango_font_description_set_absolute_size(fd, size * PANGO_SCALE);
    if (bold) pango_font_description_set_weight(fd, PANGO_WEIGHT_SEMIBOLD);
    pango_layout_set_font_description(l, fd);
    pango_layout_set_text(l, s, -1);
    int tw, th;
    pango_layout_get_pixel_size(l, &tw, &th);
    pango_font_description_free(fd);
    g_object_unref(l);
    return tw;
}

/* elemento bajo el punto (x, y), o -1 */
static int hit(double px, double py)
{
    Geo gm = geometry(gtk_widget_get_allocated_width(p_area), gtk_widget_get_allocated_height(p_area));
    for (int i = 0; i < nels; i++) {
        int r, c;
        double x, y, s;
        if (!pt_place(&els[i], &r, &c)) continue;
        cell_rect(&gm, r, c, &x, &y, &s);
        if (px >= x && px < x + s && py >= y && py < y + s) return i;
    }
    return -1;
}

static gboolean on_draw(GtkWidget *w, cairo_t *cr, gpointer ud)
{
    (void)ud;
    const Theme *t = g.th;
    int W = gtk_widget_get_allocated_width(w), H = gtk_widget_get_allocated_height(w);
    nc_rgb(cr, t->back);
    cairo_paint(cr);
    if (!nels) {
        nc_rgb(cr, t->error);
        nc_text(cr, load_error, 20, 20, W - 40, 14, 0, 0);
        return TRUE;
    }
    Geo gm = geometry(W, H);
    double small = gm.cell * 0.21 < 9 ? 9 : gm.cell * 0.21;

    /* números de grupo (arriba) y de período (izquierda) */
    nc_rgb(cr, t->dim);
    char n[16];
    for (int c = 0; c < PT_COLS; c++) {
        snprintf(n, sizeof n, "%d", c + 1);
        nc_text(cr, n, gm.x0 + c * gm.cell, gm.y0 - small - 6, gm.cell - gm.gap, small, 0, 0.5);
    }
    for (int p = 0; p < 7; p++) {
        snprintf(n, sizeof n, "%d", p + 1);
        nc_text(cr, n, gm.x0 - 22, gm.y0 + p * gm.cell + (gm.cell - small) / 2 - 2, 18, small, 0, 1);
    }

    /* leyenda de colores, centrada en el hueco de arriba (grupos 3 a 12, períodos 1 a 3): dos
     * columnas de seis categorías y, debajo de la segunda, el símbolo de radiactividad */
    double ax = gm.x0 + 2 * gm.cell, aw = 10 * gm.cell - gm.gap, lh = (3 * gm.cell - gm.gap) / 6;
    double sqs = lh * 2 / 3 > 16 ? 16 : lh * 2 / 3, fs = lh * 0.55 > 13 ? 13 : lh * 0.55;
    double colw[2] = { 0, 0 };
    for (int i = 0; i <= PT_NCATS; i++) {
        double need = sqs + 6 + nc_text_width(cr, T(i < PT_NCATS ? pt_category(i) : "radiactivo"), fs, 0);
        if (need > colw[i / 6]) colw[i / 6] = need;
    }
    double sep = 40, total = colw[0] + sep + colw[1];
    if (total > aw - 8) { sep = 12; total = colw[0] + sep + colw[1]; }
    double lx = ax + (aw - total) / 2;
    for (int i = 0; i <= PT_NCATS; i++) {
        int col = i / 6, row = i % 6;
        double x = lx + (col ? colw[0] + sep : 0), y = gm.y0 + row * lh, sy = y + (lh - sqs) / 2;
        if (i < PT_NCATS) {
            nc_rgb(cr, pt_color(pt_category(i), t->dark));
            cairo_rectangle(cr, x, sy, sqs, sqs);
            cairo_fill(cr);
        } else nc_trefoil(cr, x, sy, sqs, 1);
        nc_rgb(cr, t->text);
        nc_text(cr, T(i < PT_NCATS ? pt_category(i) : "radiactivo"), x + sqs + 6, y + (lh - fs * 1.25) / 2, colw[col], fs, 0, 0);
    }

    /* celdas */
    unsigned txt = t->dark ? 0xF0F0F0 : 0x1E1E1E;
    for (int i = 0; i < nels; i++) {
        int r, c;
        double x, y, s;
        if (!pt_place(&els[i], &r, &c)) continue;
        cell_rect(&gm, r, c, &x, &y, &s);
        nc_rounded(cr, x + 0.5, y + 0.5, s - 1, s - 1, 4);
        nc_rgb(cr, pt_color(els[i].cat, t->dark));
        cairo_fill_preserve(cr);
        nc_rgb(cr, i == sel || i == hover ? t->accent : t->border);
        cairo_set_line_width(cr, i == sel ? 3 : i == hover ? 2 : 1);
        cairo_stroke(cr);
        nc_rgb(cr, txt);
        snprintf(n, sizeof n, "%d", els[i].z);
        nc_text(cr, n, x + 3, y + 1, s, small, 0, 0);
        nc_text(cr, els[i].sym, x, y + s * 0.36, s, gm.cell * 0.36, 1, 0.5);
        if (els[i].radioactive) {   /* trébol pequeño arriba a la derecha */
            double ts = gm.cell * 0.22;
            nc_trefoil(cr, x + s - 3 - ts, y + 3, ts, 0);
        }
    }
    /* marcas de dónde van los lantánidos y actínidos */
    nc_rgb(cr, t->dim);
    for (int k = 0; k < 2; k++) {
        double x, y, s;
        cell_rect(&gm, 8 + k, 1, &x, &y, &s);
        nc_text(cr, k ? "89–102" : "57–70", x, y + (s - small) / 2, s - 2, small, 0, 1);
    }
    return TRUE;
}

/* abre la ficha del elemento elegido (open = 1) o la actualiza si ya muestra un elemento */
static void show_detail(int open)
{
    if (sel < 0 || !g.periodic || (!open && detail_owner() != DETAIL_ELEMENT)) return;
    Detail d;
    pt_detail(&els[sel], g.th->dark, &d);
    detail_show(&d, DETAIL_ELEMENT, g.periodic);
}

static void select_index(int i, int open)
{
    if (i < 0 || i >= nels) return;
    sel = i;
    gtk_widget_set_sensitive(p_mass, TRUE);
    gtk_widget_set_sensitive(p_formula, TRUE);
    gtk_widget_queue_draw(p_area);
    show_detail(open);
}

static int index_of(int z)
{
    for (int i = 0; i < nels; i++) if (els[i].z == z) return i;
    return -1;
}

/* inserta la masa (o la búsqueda en la tabla) del elemento elegido en la calculadora */
static void insert(int formula)
{
    if (sel < 0) return;
    char t[200];
    pt_insert_text(&els[sel], formula, t, sizeof t);
    app_insert(t);
}

static void on_mass(GtkButton *b, gpointer ud)    { (void)b; (void)ud; insert(0); }
static void on_formula(GtkButton *b, gpointer ud) { (void)b; (void)ud; insert(1); }

static gboolean on_press(GtkWidget *w, GdkEventButton *ev, gpointer ud)
{
    (void)ud;
    gtk_widget_grab_focus(w);
    if (ev->button != 1) return FALSE;
    int h = hit(ev->x, ev->y);
    if (h < 0) return TRUE;
    select_index(h, ev->type != GDK_2BUTTON_PRESS);
    if (ev->type == GDK_2BUTTON_PRESS) insert(0);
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

/* flechas: elemento anterior o siguiente; arriba/abajo: mismo grupo; Enter inserta; Esc cierra */
static gboolean on_key(GtkWidget *w, GdkEventKey *ev, gpointer ud)
{
    (void)ud;
    int z = sel >= 0 ? els[sel].z : 0;
    switch (ev->keyval) {
    case GDK_KEY_Right: select_index(index_of(z + 1), 0); return TRUE;
    case GDK_KEY_Left:  select_index(index_of(z > 1 ? z - 1 : 1), 0); return TRUE;
    case GDK_KEY_space:
        if (!gtk_widget_has_focus(p_area)) return FALSE;
        show_detail(1);
        return TRUE;
    case GDK_KEY_Up:
    case GDK_KEY_Down: {
        int r, c;
        if (sel < 0 || !pt_place(&els[sel], &r, &c)) return TRUE;
        for (int step = 1; step < PT_ROWS; step++) {
            int want = ev->keyval == GDK_KEY_Up ? r - step : r + step;
            for (int i = 0; i < nels; i++) {
                int r2, c2;
                if (pt_place(&els[i], &r2, &c2) && r2 == want && c2 == c) { select_index(i, 0); return TRUE; }
            }
        }
        return TRUE;
    }
    case GDK_KEY_Return: case GDK_KEY_KP_Enter:
        if (gtk_widget_has_focus(p_area)) { insert(0); return TRUE; }
        return FALSE;
    case GDK_KEY_Escape:
        gtk_widget_destroy(w);
        return TRUE;
    }
    return FALSE;
}

void periodic_relabel(void)
{
    if (!g.periodic) return;
    show_detail(0);
    gtk_widget_queue_draw(p_area);
}

/* cambió el tema: la ficha lleva el color de la categoría del tema */
void periodic_theme(void)
{
    if (!g.periodic) return;
    show_detail(0);
    gtk_widget_queue_draw(g.periodic);
}

static void on_destroy(GtkWidget *w, gpointer ud)
{
    (void)w; (void)ud;
    g.periodic = NULL;
    hover = -1;
}

/* abre la tabla periódica (o la trae al frente) */
void periodic_show(void)
{
    if (g.periodic) {
        gtk_window_present(GTK_WINDOW(g.periodic));
        return;
    }
    nels = pt_load(g.calc, els, PT_MAX, load_error, sizeof load_error);
    if (sel >= nels) sel = -1;

    GtkWidget *win = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    g.periodic = win;
    tr_widget(win, "Tabla periódica — AmazingCalc");
    gtk_window_set_default_size(GTK_WINDOW(win), 960, 640);
    gtk_window_set_transient_for(GTK_WINDOW(win), GTK_WINDOW(g.main));
    gtk_window_set_destroy_with_parent(GTK_WINDOW(win), TRUE);
    g_signal_connect(win, "destroy", G_CALLBACK(on_destroy), NULL);
    g_signal_connect(win, "key-press-event", G_CALLBACK(on_key), NULL);

    GtkWidget *vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
    gtk_container_add(GTK_CONTAINER(win), vbox);
    p_area = gtk_drawing_area_new();
    tr_tooltip(p_area, "Clic en un elemento: abre su ficha. Doble clic o Enter: inserta su masa. Las flechas recorren la tabla y Espacio abre la ficha.");
    gtk_widget_set_size_request(p_area, 680, 380);
    gtk_widget_set_can_focus(p_area, TRUE);
    gtk_widget_add_events(p_area, GDK_BUTTON_PRESS_MASK | GDK_POINTER_MOTION_MASK | GDK_LEAVE_NOTIFY_MASK | GDK_KEY_PRESS_MASK);
    g_signal_connect(p_area, "draw", G_CALLBACK(on_draw), NULL);
    g_signal_connect(p_area, "button-press-event", G_CALLBACK(on_press), NULL);
    g_signal_connect(p_area, "motion-notify-event", G_CALLBACK(on_motion), NULL);
    g_signal_connect(p_area, "leave-notify-event", G_CALLBACK(on_leave), NULL);
    gtk_box_pack_start(GTK_BOX(vbox), p_area, TRUE, TRUE, 0);

    GtkWidget *bottom = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    gtk_container_set_border_width(GTK_CONTAINER(bottom), 10);
    /* abajo: la ayuda y los botones en una fila (los datos van en la ficha) */
    p_info = gtk_label_new("");
    tr_widget(p_info, "Clic en un elemento: ficha con todos sus datos; doble clic: inserta su masa en la calculadora.");
    gtk_label_set_xalign(GTK_LABEL(p_info), 0.0f);
    gtk_label_set_ellipsize(GTK_LABEL(p_info), PANGO_ELLIPSIZE_END);
    gtk_widget_set_opacity(p_info, 0.75);
    gtk_box_pack_start(GTK_BOX(bottom), p_info, TRUE, TRUE, 0);
    GtkWidget *bb = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    p_mass = gtk_button_new();
    tr_tooltip(p_mass, "Escribe la masa atómica del elemento elegido en la calculadora.");
    tr_widget(p_mass, "Insertar &masa");
    g_signal_connect(p_mass, "clicked", G_CALLBACK(on_mass), NULL);
    p_formula = gtk_button_new();
    tr_tooltip(p_formula, "Escribe buscar(\"elementos\", ...) con el símbolo del elemento, para usarlo en un cálculo.");
    tr_widget(p_formula, "Insertar &búsqueda");
    g_signal_connect(p_formula, "clicked", G_CALLBACK(on_formula), NULL);
    gtk_box_pack_start(GTK_BOX(bb), p_mass, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(bb), p_formula, FALSE, FALSE, 0);
    gtk_box_pack_end(GTK_BOX(bottom), bb, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(vbox), bottom, FALSE, FALSE, 0);

    gtk_widget_set_sensitive(p_mass, sel >= 0);
    gtk_widget_set_sensitive(p_formula, sel >= 0);
    gtk_widget_show_all(win);
    gtk_widget_grab_focus(p_area);
}

/* la tabla de elementos cambió (se editó en el visor de tablas): se vuelve a leer */
void periodic_data_changed(void)
{
    if (!g.periodic) return;
    nels = pt_load(g.calc, els, PT_MAX, load_error, sizeof load_error);
    if (sel >= nels) sel = -1;
    periodic_relabel();
}