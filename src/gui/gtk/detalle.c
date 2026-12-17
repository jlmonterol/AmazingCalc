/* detalle.c — ficha de datos (GTK): la ventana que se abre al hacer clic en un elemento de la
 * tabla periódica o en una partícula. Muestra el símbolo grande, el nombre, la categoría y todos
 * los datos en filas; un clic en un valor numérico (los que son botones) lo inserta en la
 * calculadora. Hay una sola ficha: al elegir otro elemento o partícula se actualiza la misma
 * ventana. El contenido (Detail) lo arma ../common/periodica.c. */
#include "gui.h"
#include "periodica.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static Detail det;
static int owner;                 /* DETAIL_ELEMENT o DETAIL_PARTICLE (0 = cerrada) */
static GtkWidget *d_symbol, *d_title, *d_subtitle, *d_grid, *d_radio;

static gboolean on_draw_radio(GtkWidget *w, cairo_t *cr, gpointer ud)
{
    (void)ud;
    double W = gtk_widget_get_allocated_width(w), H = gtk_widget_get_allocated_height(w), s = W < H ? W : H;
    nc_trefoil(cr, (W - s) / 2, (H - s) / 2, s, 1);
    return TRUE;
}

static gboolean on_draw_symbol(GtkWidget *w, cairo_t *cr, gpointer ud)
{
    (void)ud;
    const Theme *t = g.th;
    double W = gtk_widget_get_allocated_width(w), H = gtk_widget_get_allocated_height(w);
    double s = W < H ? W : H;
    if (det.circle) cairo_arc(cr, W / 2, H / 2, s / 2 - 1, 0, 2 * G_PI);
    else nc_rounded(cr, (W - s) / 2 + 0.5, (H - s) / 2 + 0.5, s - 1, s - 1, 8);
    nc_rgb(cr, det.color);
    cairo_fill_preserve(cr);
    nc_rgb(cr, t->border);
    cairo_set_line_width(cr, 1);
    cairo_stroke(cr);
    nc_rgb(cr, t->dark ? 0xF0F0F0 : 0x1E1E1E);
    if (det.corner[0]) nc_text(cr, det.corner, (W - s) / 2 + 7, (H - s) / 2 + 4, s, 13, 0, 0);
    nc_text(cr, det.big, 0, H / 2 - 25 + (det.corner[0] ? 6 : 0), W, 38, 1, 0.5);
    return TRUE;
}

static void on_value(GtkButton *b, gpointer ud)
{
    (void)b;
    int i = GPOINTER_TO_INT(ud);
    if (i >= 0 && i < det.nrows && det.rows[i].insert[0]) app_insert(det.rows[i].insert);
}

static void on_copy(GtkButton *b, gpointer ud)
{
    (void)b; (void)ud;
    char *buf = g_malloc(8192);
    det_text(&det, buf, 8192);
    gtk_clipboard_set_text(gtk_clipboard_get(GDK_SELECTION_CLIPBOARD), buf, -1);
    g_free(buf);
}

static void on_close(GtkButton *b, gpointer ud)
{
    (void)b; (void)ud;
    if (g.detail) gtk_widget_destroy(g.detail);
}

static gboolean on_key(GtkWidget *w, GdkEventKey *ev, gpointer ud)
{
    (void)ud;
    if (ev->keyval == GDK_KEY_Escape) { gtk_widget_destroy(w); return TRUE; }
    if ((ev->state & GDK_CONTROL_MASK) && (ev->keyval == GDK_KEY_c || ev->keyval == GDK_KEY_C)) {
        on_copy(NULL, NULL);
        return TRUE;
    }
    return FALSE;
}

static void on_destroy(GtkWidget *w, gpointer ud)
{
    (void)w; (void)ud;
    g.detail = NULL;
    owner = 0;
}

/* vuelve a llenar la ventana con det */
static void fill(void)
{
    gtk_window_set_title(GTK_WINDOW(g.detail), det.window);
    char *mk = g_markup_printf_escaped("<span size='x-large' weight='bold'>%s</span>", det.title);
    gtk_label_set_markup(GTK_LABEL(d_title), mk);
    g_free(mk);
    gtk_label_set_text(GTK_LABEL(d_subtitle), det.subtitle);
    gtk_widget_queue_draw(d_symbol);
    gtk_widget_set_visible(d_radio, det.radioactive);

    GList *kids = gtk_container_get_children(GTK_CONTAINER(d_grid));
    for (GList *k = kids; k; k = k->next) gtk_widget_destroy(GTK_WIDGET(k->data));
    g_list_free(kids);
    for (int i = 0; i < det.nrows; i++) {
        const DetRow *r = &det.rows[i];
        GtkWidget *l = gtk_label_new(r->label);
        gtk_label_set_xalign(GTK_LABEL(l), 0.0f);
        gtk_label_set_line_wrap(GTK_LABEL(l), TRUE);
        gtk_label_set_max_width_chars(GTK_LABEL(l), 24);
        gtk_widget_set_opacity(l, 0.75);
        gtk_widget_set_valign(l, GTK_ALIGN_CENTER);
        gtk_grid_attach(GTK_GRID(d_grid), l, 0, i, 1, 1);
        GtkWidget *v;
        if (r->insert[0]) {   /* se puede insertar: un botón plano con el valor */
            v = gtk_button_new_with_label(r->value);
            gtk_button_set_relief(GTK_BUTTON(v), GTK_RELIEF_NONE);
            GtkWidget *child = gtk_bin_get_child(GTK_BIN(v));
            if (GTK_IS_LABEL(child)) {
                gtk_label_set_xalign(GTK_LABEL(child), 0.0f);
                char *m2 = g_markup_printf_escaped("<span foreground='#%06X'>%s</span>", g.th->accent, r->value);
                gtk_label_set_markup(GTK_LABEL(child), m2);
                g_free(m2);
            }
            gtk_widget_set_tooltip_text(v, T("Clic en un valor en color para insertarlo en la calculadora."));
            g_signal_connect(v, "clicked", G_CALLBACK(on_value), GINT_TO_POINTER(i));
        } else {
            v = gtk_label_new(r->value);
            gtk_label_set_xalign(GTK_LABEL(v), 0.0f);
            gtk_label_set_line_wrap(GTK_LABEL(v), TRUE);
            gtk_label_set_max_width_chars(GTK_LABEL(v), 30);
            gtk_label_set_selectable(GTK_LABEL(v), TRUE);
            gtk_widget_set_margin_start(v, 8);   /* alineado con el texto de los botones */
        }
        gtk_widget_set_hexpand(v, TRUE);
        gtk_grid_attach(GTK_GRID(d_grid), v, 1, i, 1, 1);
    }
    gtk_widget_show_all(d_grid);
    gtk_window_resize(GTK_WINDOW(g.detail), 1, 1);   /* al tamaño del contenido */
}

int detail_owner(void)
{
    return g.detail ? owner : 0;
}

/* muestra la ficha d (de owner_id), junto a la ventana beside la primera vez */
void detail_show(const Detail *d, int owner_id, GtkWidget *beside)
{
    /* la ficha pertenece a la ventana de origen: si cambia de dueño, se abre de nuevo junto al otro */
    if (g.detail && owner != owner_id) gtk_widget_destroy(g.detail);
    det = *d;
    owner = owner_id;
    if (g.detail) { fill(); return; }

    GtkWidget *win = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    g.detail = win;
    gtk_window_set_transient_for(GTK_WINDOW(win), GTK_WINDOW(beside ? beside : g.main));
    gtk_window_set_destroy_with_parent(GTK_WINDOW(win), TRUE);
    gtk_window_set_type_hint(GTK_WINDOW(win), GDK_WINDOW_TYPE_HINT_UTILITY);
    gtk_window_set_resizable(GTK_WINDOW(win), FALSE);
    gtk_window_set_focus_on_map(GTK_WINDOW(win), FALSE);   /* las flechas siguen en la ventana de origen */
    g_signal_connect(win, "destroy", G_CALLBACK(on_destroy), NULL);
    g_signal_connect(win, "key-press-event", G_CALLBACK(on_key), NULL);

    GtkWidget *vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    gtk_container_set_border_width(GTK_CONTAINER(vbox), 14);
    gtk_container_add(GTK_CONTAINER(win), vbox);

    GtkWidget *head = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 16);
    d_symbol = gtk_drawing_area_new();
    gtk_widget_set_size_request(d_symbol, 90, 90);
    g_signal_connect(d_symbol, "draw", G_CALLBACK(on_draw_symbol), NULL);
    gtk_box_pack_start(GTK_BOX(head), d_symbol, FALSE, FALSE, 0);
    GtkWidget *names = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
    d_title = gtk_label_new("");
    gtk_label_set_xalign(GTK_LABEL(d_title), 0.0f);
    d_subtitle = gtk_label_new("");
    gtk_label_set_xalign(GTK_LABEL(d_subtitle), 0.0f);
    gtk_label_set_line_wrap(GTK_LABEL(d_subtitle), TRUE);
    gtk_label_set_max_width_chars(GTK_LABEL(d_subtitle), 36);
    gtk_widget_set_opacity(d_subtitle, 0.75);
    gtk_box_pack_start(GTK_BOX(names), d_title, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(names), d_subtitle, FALSE, FALSE, 0);
    gtk_widget_set_valign(names, GTK_ALIGN_CENTER);
    gtk_box_pack_start(GTK_BOX(head), names, TRUE, TRUE, 0);
    d_radio = gtk_drawing_area_new();   /* símbolo de radiactividad, sólo si hace falta */
    gtk_widget_set_size_request(d_radio, 52, 52);
    gtk_widget_set_valign(d_radio, GTK_ALIGN_START);
    g_signal_connect(d_radio, "draw", G_CALLBACK(on_draw_radio), NULL);
    gtk_widget_set_no_show_all(d_radio, TRUE);
    gtk_box_pack_end(GTK_BOX(head), d_radio, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(vbox), head, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(vbox), gtk_separator_new(GTK_ORIENTATION_HORIZONTAL), FALSE, FALSE, 0);

    d_grid = gtk_grid_new();
    tr_tooltip(d_grid, "Clic en un valor en color: lo escribe en la calculadora.");
    gtk_grid_set_column_spacing(GTK_GRID(d_grid), 12);
    gtk_grid_set_row_spacing(GTK_GRID(d_grid), 0);
    gtk_box_pack_start(GTK_BOX(vbox), d_grid, FALSE, FALSE, 0);

    GtkWidget *hint = gtk_label_new("");
    tr_widget(hint, "Clic en un valor en color para insertarlo en la calculadora.");
    gtk_label_set_xalign(GTK_LABEL(hint), 0.0f);
    gtk_widget_set_opacity(hint, 0.75);
    gtk_box_pack_start(GTK_BOX(vbox), hint, FALSE, FALSE, 0);

    GtkWidget *bb = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    GtkWidget *b_close = gtk_button_new();
    tr_widget(b_close, "Cerrar");
    g_signal_connect(b_close, "clicked", G_CALLBACK(on_close), NULL);
    GtkWidget *b_copy = gtk_button_new();
    tr_tooltip(b_copy, "Copia toda la ficha al portapapeles.");
    tr_widget(b_copy, "&Copiar todo");
    g_signal_connect(b_copy, "clicked", G_CALLBACK(on_copy), NULL);
    gtk_box_pack_end(GTK_BOX(bb), b_close, FALSE, FALSE, 0);
    gtk_box_pack_end(GTK_BOX(bb), b_copy, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(vbox), bb, FALSE, FALSE, 0);

    fill();
    /* a la derecha de la ventana de origen (en X11; en Wayland decide el compositor) */
    if (beside) {
        int x, y, w, h;
        gtk_window_get_position(GTK_WINDOW(beside), &x, &y);
        gtk_window_get_size(GTK_WINDOW(beside), &w, &h);
        gtk_window_move(GTK_WINDOW(win), x + w + 8, y);
    }
    gtk_widget_show_all(win);
}
