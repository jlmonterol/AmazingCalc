/* monedas.c — ventana "Conversión de monedas" (GTK) y actualización de las tasas.
 *
 * La misma ventana que la de Windows (src/gui/win32/monedas.c): cantidad, monedas de origen y
 * destino, resultado y tasa, y una lista con búsqueda y favoritas. "Actualizar tasas" baja las del
 * día en otro hilo (red.c, libcurl) y las guarda en la tabla currencies. */
#include "gui.h"
#include "monedas.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { COL_CODE, COL_NAME, COL_WORTH, COL_KIND, COL_DATE, COL_SOURCE, COL_ROW, NCOLS };

static GtkWidget *m_amount, *m_from, *m_to, *m_result, *m_rate, *m_search, *m_favonly, *m_list;
static GtkWidget *m_insres, *m_insfn, *m_update, *m_status;
static GtkListStore *m_store;
static int  building;
static int  combo_rows[400], ncombo;
static double cur_result;
static int  have_result;
static char status_text[600];
static volatile gint busy;

static int combo_code(GtkWidget *cb, char *code, size_t sz)
{
    int i = gtk_combo_box_get_active(GTK_COMBO_BOX(cb));
    CalcCurrency cc;
    if (i < 0 || i >= ncombo || !calc_currency_info(g.calc, combo_rows[i], &cc)) { code[0] = 0; return 0; }
    snprintf(code, sz, "%s", cc.code);
    return 1;
}

static void combo_select(GtkWidget *cb, const char *code)
{
    for (int i = 0; i < ncombo; i++) {
        CalcCurrency cc;
        if (calc_currency_info(g.calc, combo_rows[i], &cc) && !strcmp(cc.code, code)) {
            gtk_combo_box_set_active(GTK_COMBO_BOX(cb), i);
            return;
        }
    }
    gtk_combo_box_set_active(GTK_COMBO_BOX(cb), 0);
}

static void fill_combos(void)
{
    building = 1;
    ncombo = cur_list(g.calc, "", 0, combo_rows, 400);
    GtkWidget *cbs[2] = { m_from, m_to };
    for (int k = 0; k < 2; k++) {
        gtk_combo_box_text_remove_all(GTK_COMBO_BOX_TEXT(cbs[k]));
        for (int i = 0; i < ncombo; i++) {
            CalcCurrency cc;
            char line[160];
            if (!calc_currency_info(g.calc, combo_rows[i], &cc)) continue;
            snprintf(line, sizeof line, "%s%s — %s", cur_is_fav(cc.code) ? "★ " : "", cc.code, cc.name);
            gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(cbs[k]), line);
        }
    }
    combo_select(m_from, cur_prefs.from);
    combo_select(m_to, cur_prefs.to);
    building = 0;
}

static int amount(double *v)
{
    const char *s = gtk_entry_get_text(GTK_ENTRY(m_amount));
    snprintf(cur_prefs.amount, sizeof cur_prefs.amount, "%.39s", s);
    return cur_parse_amount(s, v);
}

static void fill_list(void)
{
    if (!m_store) return;
    int rows[400];
    int favs = gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(m_favonly));
    int n = cur_list(g.calc, gtk_entry_get_text(GTK_ENTRY(m_search)), favs, rows, 400);
    double x;
    int have = amount(&x);
    gtk_list_store_clear(m_store);
    for (int i = 0; i < n; i++) {
        CalcCurrency cc;
        if (!calc_currency_info(g.calc, rows[i], &cc)) continue;
        char code[24], val[64] = "", err[200];
        snprintf(code, sizeof code, "%s%s", cur_is_fav(cc.code) ? "★ " : "", cc.code);
        double r;
        if (have && calc_currency_convert(g.calc, x, cur_prefs.from, cc.code, &r, err, sizeof err)) cur_format(r, val, sizeof val);
        GtkTreeIter it;
        gtk_list_store_append(m_store, &it);
        gtk_list_store_set(m_store, &it, COL_CODE, code, COL_NAME, cc.name, COL_WORTH, val, COL_KIND, cc.kind,
                           COL_DATE, cc.date, COL_SOURCE, cc.source, COL_ROW, rows[i], -1);
    }
}

static void recompute(void)
{
    if (building || !g.currency) return;
    combo_code(m_from, cur_prefs.from, sizeof cur_prefs.from);
    combo_code(m_to, cur_prefs.to, sizeof cur_prefs.to);
    double x, r;
    char text[300], err[300], a[64], b[64];
    have_result = 0;
    if (!amount(&x)) {
        snprintf(text, sizeof text, "%s", T("Escriba una cantidad."));
        gtk_label_set_text(GTK_LABEL(m_rate), "");
    } else if (!calc_currency_convert(g.calc, x, cur_prefs.from, cur_prefs.to, &r, err, sizeof err)) {
        snprintf(text, sizeof text, "%s", err);
        gtk_label_set_text(GTK_LABEL(m_rate), "");
    } else {
        cur_format(x, a, sizeof a);
        cur_format(r, b, sizeof b);
        snprintf(text, sizeof text, "%s %s = %s %s", a, cur_prefs.from, b, cur_prefs.to);
        cur_result = r;
        have_result = 1;
        char rate[300];
        cur_rate_text(g.calc, cur_prefs.from, cur_prefs.to, rate, sizeof rate);
        gtk_label_set_text(GTK_LABEL(m_rate), rate);
    }
    gtk_label_set_text(GTK_LABEL(m_result), text);
    GtkStyleContext *sc = gtk_widget_get_style_context(m_result);
    gtk_style_context_remove_class(sc, have_result ? "error-text" : "accent-text");
    gtk_style_context_add_class(sc, have_result ? "accent-text" : "error-text");
    gtk_widget_set_sensitive(m_insres, have_result);
    gtk_widget_set_sensitive(m_insfn, have_result);
    fill_list();
}

/* fila de la tabla elegida en la lista; -1 si ninguna */
static int selected_row(void)
{
    GtkTreeModel *model;
    GtkTreeIter it;
    int row = -1;
    if (gtk_tree_selection_get_selected(gtk_tree_view_get_selection(GTK_TREE_VIEW(m_list)), &model, &it))
        gtk_tree_model_get(model, &it, COL_ROW, &row, -1);
    return row;
}

static void set_status(void)
{
    if (!g.currency) return;
    gtk_label_set_text(GTK_LABEL(m_status), g_atomic_int_get(&busy) ? T("Bajando las tasas del día...") : status_text);
    gtk_widget_set_sensitive(m_update, !g_atomic_int_get(&busy));
}

/* ---------- actualización en otro hilo ---------- */

static gboolean download_done(gpointer p)
{
    CurDownload *d = p;
    int ok = cur_apply(g.calc, d, status_text, sizeof status_text);
    cur_download_free(d);
    free(d);
    g_atomic_int_set(&busy, 0);
    if (ok && g.tables) tables_refresh();
    if (g.currency) {
        fill_combos();
        recompute();
        set_status();
    }
    return G_SOURCE_REMOVE;
}

static gpointer download_thread(gpointer p)
{
    cur_download(net_get, p);
    g_idle_add(download_done, p);
    return NULL;
}

void currency_update_start(int automatic)
{
    if (!g_atomic_int_compare_and_exchange(&busy, 0, 1)) return;   /* ya hay una en curso */
    CurDownload *d = calloc(1, sizeof *d);
    if (!d) { g_atomic_int_set(&busy, 0); return; }
    d->automatic = automatic;
    GThread *th = g_thread_try_new("monedas", download_thread, d, NULL);
    if (!th) { free(d); g_atomic_int_set(&busy, 0); return; }
    g_thread_unref(th);
    set_status();
}

/* ---------- ventana ---------- */

static void on_changed(GtkWidget *w, gpointer ud) { (void)w; (void)ud; if (!building) recompute(); }
static void on_filter(GtkWidget *w, gpointer ud) { (void)w; (void)ud; if (!building) fill_list(); }

static void on_swap(GtkWidget *w, gpointer ud)
{
    (void)w; (void)ud;
    char a[16], b[16];
    combo_code(m_from, a, sizeof a);
    combo_code(m_to, b, sizeof b);
    building = 1;
    combo_select(m_from, b);
    combo_select(m_to, a);
    building = 0;
    recompute();
}

static void use_selected(int as_to)
{
    int row = selected_row();
    CalcCurrency cc;
    if (row < 0 || !calc_currency_info(g.calc, row, &cc)) return;
    building = 1;
    combo_select(as_to ? m_to : m_from, cc.code);
    building = 0;
    recompute();
}

static void on_setfrom(GtkWidget *w, gpointer ud) { (void)w; (void)ud; use_selected(0); }
static void on_setto(GtkWidget *w, gpointer ud) { (void)w; (void)ud; use_selected(1); }

static void on_row_activated(GtkTreeView *tv, GtkTreePath *path, GtkTreeViewColumn *col, gpointer ud)
{
    (void)tv; (void)path; (void)col; (void)ud;
    use_selected(1);
}

static void on_fav(GtkWidget *w, gpointer ud)
{
    (void)w; (void)ud;
    int row = selected_row();
    CalcCurrency cc;
    if (row < 0 || !calc_currency_info(g.calc, row, &cc)) return;
    cur_toggle_fav(cc.code);
    fill_combos();
    recompute();
}

static void on_insres(GtkWidget *w, gpointer ud)
{
    (void)w; (void)ud;
    if (!have_result) return;
    char s[64];
    snprintf(s, sizeof s, "%.10g", cur_result);
    for (char *p = s; *p; p++) if (*p == ',') *p = '.';
    app_insert(s);
}

static void on_insfn(GtkWidget *w, gpointer ud)
{
    (void)w; (void)ud;
    double x;
    if (!amount(&x)) return;
    char num[48], s[160];
    snprintf(num, sizeof num, "%.10g", x);
    for (char *p = num; *p; p++) if (*p == ',') *p = '.';
    snprintf(s, sizeof s, "%s(%s, \"%s\", \"%s\")", T("divisa"), num, cur_prefs.from, cur_prefs.to);
    app_insert(s);
}

static void on_update(GtkWidget *w, gpointer ud) { (void)w; (void)ud; currency_update_start(0); }
static void on_close(GtkWidget *w, gpointer ud) { (void)w; (void)ud; if (g.currency) gtk_widget_destroy(g.currency); }

static gboolean on_key(GtkWidget *w, GdkEventKey *ev, gpointer ud)
{
    (void)ud;
    if (ev->keyval == GDK_KEY_Escape) { gtk_widget_destroy(w); return TRUE; }
    return FALSE;
}

static void on_destroy(GtkWidget *w, gpointer ud)
{
    (void)w; (void)ud;
    double x;
    amount(&x);   /* guarda lo escrito en las preferencias */
    g.currency = NULL;
    m_store = NULL;
}

static GtkWidget *label(const char *text, GtkWidget *target)
{
    GtkWidget *l = gtk_label_new(NULL);
    tr_widget(l, text);
    gtk_label_set_xalign(GTK_LABEL(l), 0.0f);
    if (target) gtk_label_set_mnemonic_widget(GTK_LABEL(l), target);
    return l;
}

static GtkWidget *button(const char *text, GCallback cb, const char *tip)
{
    GtkWidget *b = gtk_button_new();
    tr_widget(b, text);
    tr_tooltip(b, tip);
    g_signal_connect(b, "clicked", cb, NULL);
    return b;
}

static void add_column(const char *title, int col, int right, int expand)
{
    GtkCellRenderer *r = gtk_cell_renderer_text_new();
    if (right) g_object_set(r, "xalign", 1.0, NULL);
    GtkTreeViewColumn *c = gtk_tree_view_column_new_with_attributes(T(title), r, "text", col, NULL);
    gtk_tree_view_column_set_resizable(c, TRUE);
    gtk_tree_view_column_set_expand(c, expand);
    gtk_tree_view_append_column(GTK_TREE_VIEW(m_list), c);
}

static void set_columns(void)
{
    static const char *const TITLES[] = { "Código", "Moneda", "Equivale", "Clase", "Fecha", "Fuente" };
    for (int i = 0; i < 6; i++) {
        GtkTreeViewColumn *c = gtk_tree_view_get_column(GTK_TREE_VIEW(m_list), i);
        if (c) gtk_tree_view_column_set_title(c, T(TITLES[i]));
    }
}

void currency_relabel(void)
{
    if (!g.currency) return;
    set_columns();
    fill_combos();
    recompute();
    set_status();
}

void currency_show(void)
{
    if (g.currency) {
        gtk_window_present(GTK_WINDOW(g.currency));
        return;
    }
    GtkWidget *win = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    tr_widget(win, "Conversión de monedas — AmazingCalc");
    gtk_window_set_transient_for(GTK_WINDOW(win), GTK_WINDOW(g.main));
    gtk_window_set_destroy_with_parent(GTK_WINDOW(win), TRUE);
    gtk_window_set_default_size(GTK_WINDOW(win), 860, 640);
    g_signal_connect(win, "destroy", G_CALLBACK(on_destroy), NULL);
    g_signal_connect(win, "key-press-event", G_CALLBACK(on_key), NULL);

    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    gtk_container_set_border_width(GTK_CONTAINER(box), 12);
    gtk_container_add(GTK_CONTAINER(win), box);

    building = 1;
    GtkWidget *grid = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(grid), 6);
    gtk_grid_set_column_spacing(GTK_GRID(grid), 8);
    m_amount = gtk_entry_new();
    gtk_entry_set_text(GTK_ENTRY(m_amount), cur_prefs.amount);
    gtk_entry_set_alignment(GTK_ENTRY(m_amount), 1.0f);
    gtk_entry_set_width_chars(GTK_ENTRY(m_amount), 16);
    m_from = gtk_combo_box_text_new();
    m_to = gtk_combo_box_text_new();
    gtk_widget_set_hexpand(m_from, TRUE);
    gtk_widget_set_hexpand(m_to, TRUE);
    GtkWidget *swap = gtk_button_new_with_label("⇄");
    g_signal_connect(swap, "clicked", G_CALLBACK(on_swap), NULL);
    gtk_grid_attach(GTK_GRID(grid), label("&Cantidad:", m_amount), 0, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), m_amount, 1, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), label("&De:", m_from), 0, 1, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), m_from, 1, 1, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), swap, 2, 1, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), label("&A:", m_to), 3, 1, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), m_to, 4, 1, 1, 1);
    gtk_box_pack_start(GTK_BOX(box), grid, FALSE, FALSE, 0);

    m_result = gtk_label_new(NULL);
    gtk_label_set_xalign(GTK_LABEL(m_result), 0.0f);
    PangoAttrList *big = pango_attr_list_new();
    pango_attr_list_insert(big, pango_attr_scale_new(1.4));
    pango_attr_list_insert(big, pango_attr_weight_new(PANGO_WEIGHT_SEMIBOLD));
    gtk_label_set_attributes(GTK_LABEL(m_result), big);
    pango_attr_list_unref(big);
    gtk_label_set_selectable(GTK_LABEL(m_result), TRUE);
    gtk_box_pack_start(GTK_BOX(box), m_result, FALSE, FALSE, 0);
    m_rate = gtk_label_new(NULL);
    gtk_label_set_xalign(GTK_LABEL(m_rate), 0.0f);
    gtk_style_context_add_class(gtk_widget_get_style_context(m_rate), "dim-label");
    gtk_box_pack_start(GTK_BOX(box), m_rate, FALSE, FALSE, 0);

    GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    m_search = gtk_search_entry_new();
    gtk_entry_set_width_chars(GTK_ENTRY(m_search), 28);
    m_favonly = gtk_check_button_new();
    tr_widget(m_favonly, "Sólo &favoritas");
    gtk_box_pack_start(GTK_BOX(row), label("&Buscar:", m_search), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(row), m_search, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(row), m_favonly, FALSE, FALSE, 8);
    gtk_box_pack_start(GTK_BOX(box), row, FALSE, FALSE, 4);

    m_store = gtk_list_store_new(NCOLS, G_TYPE_STRING, G_TYPE_STRING, G_TYPE_STRING, G_TYPE_STRING, G_TYPE_STRING,
                                 G_TYPE_STRING, G_TYPE_INT);
    m_list = gtk_tree_view_new_with_model(GTK_TREE_MODEL(m_store));
    g_object_unref(m_store);
    add_column("Código", COL_CODE, 0, FALSE);
    add_column("Moneda", COL_NAME, 0, TRUE);
    add_column("Equivale", COL_WORTH, 1, FALSE);
    add_column("Clase", COL_KIND, 0, FALSE);
    add_column("Fecha", COL_DATE, 0, FALSE);
    add_column("Fuente", COL_SOURCE, 0, FALSE);
    g_signal_connect(m_list, "row-activated", G_CALLBACK(on_row_activated), NULL);
    GtkWidget *sw = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_shadow_type(GTK_SCROLLED_WINDOW(sw), GTK_SHADOW_IN);
    gtk_container_add(GTK_CONTAINER(sw), m_list);
    gtk_box_pack_start(GTK_BOX(box), sw, TRUE, TRUE, 0);

    row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_box_pack_start(GTK_BOX(row), button("★ Fa&vorita", G_CALLBACK(on_fav),
                       "Marca o desmarca como favorita la moneda elegida en la lista."), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(row), button("Usar como &origen", G_CALLBACK(on_setfrom),
                       "Usa la moneda elegida en la lista como moneda de origen."), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(row), button("Usar como des&tino", G_CALLBACK(on_setto),
                       "Usa la moneda elegida en la lista como moneda de destino."), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(box), row, FALSE, FALSE, 0);

    m_status = gtk_label_new(NULL);
    gtk_label_set_xalign(GTK_LABEL(m_status), 0.0f);
    gtk_label_set_ellipsize(GTK_LABEL(m_status), PANGO_ELLIPSIZE_END);
    gtk_style_context_add_class(gtk_widget_get_style_context(m_status), "dim-label");
    tr_tooltip(m_status, "Resultado de la última actualización de las tasas.");
    gtk_box_pack_start(GTK_BOX(box), m_status, FALSE, FALSE, 0);

    row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    m_insres = button("&Insertar resultado", G_CALLBACK(on_insres), "Escribe el resultado en la calculadora.");
    m_insfn = button("Insertar di&visa(...)", G_CALLBACK(on_insfn),
                     "Escribe la función divisa(cantidad, \"origen\", \"destino\") en la calculadora.");
    m_update = button("Act&ualizar tasas", G_CALLBACK(on_update),
                      "Baja las tasas del día de internet (fawazahmed0 y la TRM oficial de Colombia) y las guarda en la tabla de monedas.");
    gtk_box_pack_start(GTK_BOX(row), m_insres, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(row), m_insfn, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(row), m_update, FALSE, FALSE, 0);
    gtk_box_pack_end(GTK_BOX(row), button("Cerrar", G_CALLBACK(on_close), "Cierra la ventana."), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(box), row, FALSE, FALSE, 0);

    tr_tooltip(m_amount, "Cantidad en la moneda de origen (con punto o coma decimal).");
    tr_tooltip(m_from, "Moneda de origen. Las favoritas (★) van primero.");
    tr_tooltip(m_to, "Moneda de destino.");
    tr_tooltip(swap, "Intercambia las monedas de origen y destino.");
    tr_tooltip(m_search, "Busca por código (COP) o por nombre (peso), en español o en inglés.");
    tr_tooltip(m_favonly, "Muestra sólo las monedas favoritas.");
    tr_tooltip(m_list, "Lo que vale la cantidad en cada moneda. Doble clic: la usa como destino.");

    g.currency = win;
    if (!status_text[0]) {
        CalcCurrency cc;
        int r = cur_find(g.calc, "EUR");
        if (r >= 0 && calc_currency_info(g.calc, r, &cc))
            snprintf(status_text, sizeof status_text, T("Tasas guardadas del %s. Pulse Actualizar tasas para bajar las de hoy."), cc.date);
    }
    fill_combos();
    g_signal_connect(m_amount, "changed", G_CALLBACK(on_changed), NULL);
    g_signal_connect(m_from, "changed", G_CALLBACK(on_changed), NULL);
    g_signal_connect(m_to, "changed", G_CALLBACK(on_changed), NULL);
    g_signal_connect(m_search, "search-changed", G_CALLBACK(on_filter), NULL);
    g_signal_connect(m_favonly, "toggled", G_CALLBACK(on_filter), NULL);
    building = 0;
    recompute();
    set_status();
    gtk_widget_show_all(win);
    gtk_widget_grab_focus(m_amount);
}
