/* micronutrientes.c — ventana "Vitaminas y minerales" de la calculadora nutricional (GTK 3).
 *
 * Muestra los minerales y vitaminas de la porción elegida y los del plato, con el porcentaje del
 * valor diario. Sigue a la calculadora nutricional: al elegir otro alimento o cambiar la cantidad
 * o el plato, se actualiza sola. Los datos están en ../common/nutricion.c. */
#include "gui.h"
#include "nutricion.h"

#include <math.h>
#include <stdio.h>

enum { MC_NAME, MC_PORTION, MC_PORTION_PCT, MC_PLATE, MC_PLATE_PCT, MC_N };

static GtkWidget *u_head, *u_list, *u_source;
static GtkListStore *s_micro;
static int    u_food = -1;   /* alimento elegido en la calculadora nutricional */
static double u_grams = -1;

static void fill(void)
{
    if (!g.micro) return;
    const NutFood *f = nut_food(u_food);
    char b[400];
    if (f && u_grams >= 0)
        snprintf(b, sizeof b, T("%s: %.6g g\nPorciones en el plato: %d"), nut_tr(f->name), u_grams, nut_plate_count());
    else
        snprintf(b, sizeof b, "%s", T("Elija un alimento y una cantidad en la calculadora nutricional."));
    gtk_label_set_text(GTK_LABEL(u_head), b);
    double v[NUT_NV], t[NUT_NV];
    nut_compute(u_food, u_grams, v);
    nut_plate_total(t);
    /* las filas se crean una vez y luego sólo cambian, para no perder la posición de la lista */
    GtkTreeModel *m = GTK_TREE_MODEL(s_micro);
    GtkTreeIter it;
    gboolean have = gtk_tree_model_get_iter_first(m, &it);
    for (int k = NUT_MICRO0; k < NUT_NV; k++) {
        int some = nut_plate_missing(k) > 0;
        double p = f && u_grams >= 0 ? v[k] : NAN;
        char a1[40], p1[40], a2[40], p2[40];
        nut_micro_amount(k, p, 0, a1, sizeof a1);
        nut_micro_percent(k, p, 0, p1, sizeof p1);
        nut_micro_amount(k, t[k], some, a2, sizeof a2);
        nut_micro_percent(k, t[k], some, p2, sizeof p2);
        if (!have) gtk_list_store_append(s_micro, &it);
        gtk_list_store_set(s_micro, &it, MC_NAME, T(nut_micro(k)->label), MC_PORTION, a1, MC_PORTION_PCT, p1,
                           MC_PLATE, a2, MC_PLATE_PCT, p2, -1);
        if (have) have = gtk_tree_model_iter_next(m, &it);
    }
    gtk_widget_set_sensitive(u_source, f && f->fdc > 0);
}

void micro_update(int food, double grams)
{
    u_food = food;
    u_grams = grams;
    fill();
}

void micro_relabel(void) { fill(); }

static void on_source(GtkWidget *w, gpointer ud)
{
    (void)w; (void)ud;
    char url[200];
    GError *err = NULL;
    if (!nut_source_url(u_food, url, sizeof url)) return;
    if (!gtk_show_uri_on_window(GTK_WINDOW(g.micro), url, GDK_CURRENT_TIME, &err))
        app_message(g.micro, GTK_MESSAGE_WARNING, T("No se pudo abrir"), err ? err->message : url);
    if (err) g_error_free(err);
}

static void on_close(GtkWidget *w, gpointer ud) { (void)w; (void)ud; gtk_widget_destroy(g.micro); }

static gboolean on_key(GtkWidget *w, GdkEventKey *ev, gpointer ud)
{
    (void)ud;
    if (ev->keyval == GDK_KEY_Escape) { gtk_widget_destroy(w); return TRUE; }
    return FALSE;
}

static void on_destroy(GtkWidget *w, gpointer ud) { (void)w; (void)ud; g.micro = NULL; }

static void add_column(const char *title, int col, int right)
{
    GtkCellRenderer *r = gtk_cell_renderer_text_new();
    if (right) g_object_set(r, "xalign", 1.0f, NULL);
    GtkTreeViewColumn *c = gtk_tree_view_column_new_with_attributes("", r, "text", col, NULL);
    tr_column(c, title);
    gtk_tree_view_column_set_expand(c, !right);
    if (right) gtk_tree_view_column_set_alignment(c, 1.0f);
    gtk_tree_view_append_column(GTK_TREE_VIEW(u_list), c);
}

void micro_show(void)
{
    if (g.micro) {
        gtk_window_present(GTK_WINDOW(g.micro));
        return;
    }
    GtkWidget *win = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    g.micro = win;
    tr_widget(win, "Vitaminas y minerales — AmazingCalc");
    gtk_window_set_default_size(GTK_WINDOW(win), 640, 720);
    gtk_window_set_transient_for(GTK_WINDOW(win), GTK_WINDOW(g.nutrition));
    gtk_window_set_destroy_with_parent(GTK_WINDOW(win), TRUE);
    g_signal_connect(win, "destroy", G_CALLBACK(on_destroy), NULL);
    g_signal_connect(win, "key-press-event", G_CALLBACK(on_key), NULL);

    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    gtk_container_set_border_width(GTK_CONTAINER(box), 12);
    gtk_container_add(GTK_CONTAINER(win), box);

    u_head = gtk_label_new("");
    gtk_label_set_xalign(GTK_LABEL(u_head), 0.0f);
    gtk_label_set_line_wrap(GTK_LABEL(u_head), TRUE);
    gtk_style_context_add_class(gtk_widget_get_style_context(u_head), "accent-text");
    gtk_box_pack_start(GTK_BOX(box), u_head, FALSE, FALSE, 0);

    s_micro = gtk_list_store_new(MC_N, G_TYPE_STRING, G_TYPE_STRING, G_TYPE_STRING, G_TYPE_STRING, G_TYPE_STRING);
    u_list = gtk_tree_view_new_with_model(GTK_TREE_MODEL(s_micro));
    tr_tooltip(u_list, "Cada mineral y vitamina de la porción y del plato, con el % del valor diario de la FDA.");
    g_object_unref(s_micro);
    add_column("Nutriente", MC_NAME, 0);
    add_column("En la porción", MC_PORTION, 1);
    add_column("% del día", MC_PORTION_PCT, 1);
    add_column("En el plato", MC_PLATE, 1);
    add_column("% del día", MC_PLATE_PCT, 1);
    GtkWidget *sw = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(sw), GTK_POLICY_AUTOMATIC, GTK_POLICY_AUTOMATIC);
    gtk_scrolled_window_set_shadow_type(GTK_SCROLLED_WINDOW(sw), GTK_SHADOW_IN);
    gtk_container_add(GTK_CONTAINER(sw), u_list);
    gtk_box_pack_start(GTK_BOX(box), sw, TRUE, TRUE, 0);

    GtkWidget *note = gtk_label_new(NULL);
    tr_widget(note, "«—»: el USDA no tiene el dato (no significa cero). «≥»: a algún alimento del plato le falta el dato, así que la suma es un mínimo.\n% del día: valor diario de las etiquetas de la FDA para adultos; el del sodio es un límite que no conviene pasar. Fuente: USDA FoodData Central, SR Legacy (2018). No sustituye la indicación de un médico o nutricionista.");
    gtk_label_set_xalign(GTK_LABEL(note), 0.0f);
    gtk_label_set_line_wrap(GTK_LABEL(note), TRUE);
    gtk_style_context_add_class(gtk_widget_get_style_context(note), "dim-label");
    gtk_box_pack_start(GTK_BOX(box), note, FALSE, FALSE, 0);

    GtkWidget *bar = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    u_source = gtk_button_new();
    tr_tooltip(u_source, "Abre en el navegador la ficha oficial del alimento en USDA FoodData Central.");
    tr_widget(u_source, "&Ver la fuente del alimento (USDA)");
    GtkWidget *close = gtk_button_new();
    tr_widget(close, "Cerrar");
    gtk_box_pack_start(GTK_BOX(bar), u_source, FALSE, FALSE, 0);
    gtk_box_pack_end(GTK_BOX(bar), close, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(box), bar, FALSE, FALSE, 0);
    g_signal_connect(u_source, "clicked", G_CALLBACK(on_source), NULL);
    g_signal_connect(close, "clicked", G_CALLBACK(on_close), NULL);

    fill();
    gtk_widget_show_all(win);
    gtk_widget_grab_focus(u_list);
}
