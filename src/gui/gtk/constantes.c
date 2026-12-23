/* constantes.c — ventana de constantes físicas (GTK), como el botón cnst de las calculadoras.
 *
 * Arriba se busca una constante (por nombre, símbolo o unidad) y se filtra por grupo; la lista
 * muestra nombre, símbolo, valor y unidad (un clic en un encabezado ordena por esa columna).
 * "Insertar valor" pone el número en la línea de entrada; "Insertar constante(...)" pone la
 * llamada, que toma el valor de la tabla al calcular. "Agregar", "Modificar" y "Borrar" editan
 * la tabla datos/constantes.csv dentro del programa.
 *
 * Los datos están en ../common/constantes.c; aquí sólo están las ventanas. */
#include "gui.h"
#include "constantes.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* columnas del modelo de la lista */
enum { KC_NAME, KC_SYM, KC_VALUE, KC_UNIT, KC_NUM, KC_INDEX, KC_N };

static GtkWidget *k_search, *k_group, *k_list, *k_detail;
static GtkWidget *k_insert, *k_formula, *k_edit, *k_delete;
static GtkListStore *k_store;
static int loaded;      /* 1 si la tabla se leyó bien */
static int filling;     /* 1 mientras el programa llena las listas */

/* ---------- lista ---------- */

/* constante de la fila elegida (su índice en ../common/constantes.c), o -1 */
static int selected_const(void)
{
    GtkTreeModel *m;
    GtkTreeIter it;
    int idx = -1;
    if (gtk_tree_selection_get_selected(gtk_tree_view_get_selection(GTK_TREE_VIEW(k_list)), &m, &it))
        gtk_tree_model_get(m, &it, KC_INDEX, &idx, -1);
    return idx;
}

/* elige la fila de la constante index (o la primera) y la deja a la vista */
static void select_const(int index)
{
    GtkTreeModel *m = GTK_TREE_MODEL(k_store);
    GtkTreeIter it;
    gboolean ok = gtk_tree_model_get_iter_first(m, &it), found = FALSE;
    while (ok && !found) {
        int idx;
        gtk_tree_model_get(m, &it, KC_INDEX, &idx, -1);
        if (idx == index) found = TRUE;
        else ok = gtk_tree_model_iter_next(m, &it);
    }
    if (!found && !gtk_tree_model_get_iter_first(m, &it)) return;
    gtk_tree_selection_select_iter(gtk_tree_view_get_selection(GTK_TREE_VIEW(k_list)), &it);
    GtkTreePath *p = gtk_tree_model_get_path(m, &it);
    gtk_tree_view_scroll_to_cell(GTK_TREE_VIEW(k_list), p, NULL, FALSE, 0, 0);
    gtk_tree_path_free(p);
}

/* grupo elegido en la lista desplegable (NULL = todos) */
static const char *chosen_group(void)
{
    const char *id = gtk_combo_box_get_active_id(GTK_COMBO_BOX(k_group));
    if (!id) return NULL;
    const Const *k = const_get(atoi(id));
    return k ? k->f[CF_GROUP] : NULL;
}

/* llena la lista de grupos (id de cada uno: una constante del grupo), conservando lo elegido */
static void fill_groups(void)
{
    char keep[128] = "";
    const char *cg = chosen_group();
    if (cg) g_strlcpy(keep, cg, sizeof keep);
    filling = 1;
    gtk_combo_box_text_remove_all(GTK_COMBO_BOX_TEXT(k_group));
    gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(k_group), NULL, T("Todos"));
    const char *groups[64];
    int n = const_groups(groups, 64), sel = 0;
    for (int i = 0; i < n; i++) {
        int first = -1;
        for (int k = 0; k < const_count() && first < 0; k++) if (strcmp(const_get(k)->f[CF_GROUP], groups[i]) == 0) first = k;
        char id[16];
        snprintf(id, sizeof id, "%d", first);
        gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(k_group), id, const_group_text(groups[i]));
        if (keep[0] && strcmp(keep, groups[i]) == 0) sel = i + 1;
    }
    gtk_combo_box_set_active(GTK_COMBO_BOX(k_group), sel);
    filling = 0;
}

/* muestra el detalle de la constante elegida y activa los botones */
static void show_detail(void)
{
    const Const *k = const_get(selected_const());
    gboolean on = k != NULL;
    gtk_widget_set_sensitive(k_insert, on);
    gtk_widget_set_sensitive(k_formula, on);
    gtk_widget_set_sensitive(k_edit, on);
    gtk_widget_set_sensitive(k_delete, on);
    GtkStyleContext *sc = gtk_widget_get_style_context(k_detail);
    gtk_style_context_remove_class(sc, "error-text");
    if (!k) {
        gtk_label_set_text(GTK_LABEL(k_detail), loaded ? T("Elija una constante de la lista.") : "");
        return;
    }
    char buf[900], f[160];
    snprintf(f, sizeof f, T("constante(\"%s\")"), k->f[CF_SYM]);
    snprintf(buf, sizeof buf, "%s = %s %s\n%s%s%s  ·  %s %s", k->f[CF_SYM], k->f[CF_VALUE], k->f[CF_UNIT],
             const_text(k, CF_NAME), k->f[CF_GROUP][0] ? "  ·  " : "", k->f[CF_GROUP][0] ? const_text(k, CF_GROUP) : "",
             T("en expresiones:"), f);
    gtk_label_set_text(GTK_LABEL(k_detail), buf);
}

/* muestra un error en el detalle */
static void show_error(const char *err)
{
    gtk_label_set_text(GTK_LABEL(k_detail), err);
    gtk_style_context_add_class(gtk_widget_get_style_context(k_detail), "error-text");
}

/* llena la lista con las constantes que coinciden con la búsqueda y el grupo */
static void fill_list(int keep)
{
    const char *filter = gtk_entry_get_text(GTK_ENTRY(k_search));
    const char *group = chosen_group();
    gtk_list_store_clear(k_store);
    for (int i = 0; i < const_count(); i++) {
        if (!const_match(i, group, filter)) continue;
        const Const *k = const_get(i);
        gtk_list_store_insert_with_values(k_store, NULL, -1,
            KC_NAME, const_text(k, CF_NAME), KC_SYM, k->f[CF_SYM], KC_VALUE, k->f[CF_VALUE],
            KC_UNIT, k->f[CF_UNIT], KC_NUM, k->v, KC_INDEX, i, -1);
    }
    select_const(keep);
    show_detail();
}

/* lee la tabla y llena las listas */
static void load_all(void)
{
    char err[512];
    loaded = const_load(g.calc, err, sizeof err);
    fill_groups();
    fill_list(0);
    if (!loaded) show_error(err);
}

/* ---------- insertar ---------- */

static void insert_value(void)
{
    const Const *k = const_get(selected_const());
    if (k) app_insert(k->f[CF_VALUE]);
}

static void insert_formula(void)
{
    const Const *k = const_get(selected_const());
    if (!k) return;
    char buf[200];
    snprintf(buf, sizeof buf, T("constante(\"%s\")"), k->f[CF_SYM]);
    app_insert(buf);
}

/* ---------- editor de una constante (diálogo modal) ---------- */

/* abre el editor para la constante index (-1 = nueva); 1 si se guardó */
static int edit_const(int index)
{
    GtkWidget *dlg = gtk_dialog_new_with_buttons(T(index < 0 ? "Agregar constante" : "Modificar constante"),
                                                 GTK_WINDOW(g.constants), GTK_DIALOG_MODAL | GTK_DIALOG_DESTROY_WITH_PARENT,
                                                 NULL, NULL);
    GtkWidget *cancel = gtk_dialog_add_button(GTK_DIALOG(dlg), "", GTK_RESPONSE_CANCEL);
    tr_widget(cancel, "Cancelar");
    GtkWidget *ok = gtk_dialog_add_button(GTK_DIALOG(dlg), "", GTK_RESPONSE_OK);
    tr_widget(ok, "Guardar");
    gtk_style_context_add_class(gtk_widget_get_style_context(ok), "suggested-action");
    gtk_dialog_set_default_response(GTK_DIALOG(dlg), GTK_RESPONSE_OK);
    gtk_window_set_default_size(GTK_WINDOW(dlg), 420, -1);

    GtkWidget *grid = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(grid), 8);
    gtk_grid_set_column_spacing(GTK_GRID(grid), 10);
    gtk_container_set_border_width(GTK_CONTAINER(grid), 12);
    gtk_box_pack_start(GTK_BOX(gtk_dialog_get_content_area(GTK_DIALOG(dlg))), grid, TRUE, TRUE, 0);

    static const char *const LABELS[CF_N] = { "&Símbolo:", "&Nombre:", "&Valor:", "&Unidad:", "&Grupo:" };
    GtkWidget *entry[CF_N];
    const Const *k = const_get(index);
    for (int f = 0; f < CF_N; f++) {
        GtkWidget *l = gtk_label_new(NULL);
        tr_widget(l, LABELS[f]);
        gtk_label_set_xalign(GTK_LABEL(l), 0.0f);
        GtkWidget *ctl;
        if (f == CF_GROUP) {   /* los grupos que ya existen, para elegir uno (o escribir otro) */
            ctl = gtk_combo_box_text_new_with_entry();
            const char *groups[64];
            int n = const_groups(groups, 64);
            for (int i = 0; i < n; i++) gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(ctl), const_group_text(groups[i]));
            entry[f] = gtk_bin_get_child(GTK_BIN(ctl));
        } else {
            ctl = entry[f] = gtk_entry_new();
        }
        gtk_entry_set_text(GTK_ENTRY(entry[f]), k ? const_text(k, f) : "");
        gtk_entry_set_activates_default(GTK_ENTRY(entry[f]), TRUE);
        gtk_label_set_mnemonic_widget(GTK_LABEL(l), entry[f]);
        gtk_widget_set_hexpand(ctl, TRUE);
        gtk_grid_attach(GTK_GRID(grid), l, 0, f, 1, 1);
        gtk_grid_attach(GTK_GRID(grid), ctl, 1, f, 1, 1);
    }
    GtkWidget *err_lbl = gtk_label_new("");
    gtk_label_set_xalign(GTK_LABEL(err_lbl), 0.0f);
    gtk_label_set_line_wrap(GTK_LABEL(err_lbl), TRUE);
    gtk_label_set_max_width_chars(GTK_LABEL(err_lbl), 48);
    gtk_style_context_add_class(gtk_widget_get_style_context(err_lbl), "error-text");
    gtk_grid_attach(GTK_GRID(grid), err_lbl, 0, CF_N, 2, 1);
    gtk_widget_show_all(dlg);
    gtk_widget_grab_focus(entry[index < 0 ? CF_SYM : CF_VALUE]);

    int saved = 0;
    /* si algo está mal se dice y el diálogo sigue abierto */
    while (!saved && gtk_dialog_run(GTK_DIALOG(dlg)) == GTK_RESPONSE_OK) {
        const char *fields[CF_N];
        for (int f = 0; f < CF_N; f++) fields[f] = gtk_entry_get_text(GTK_ENTRY(entry[f]));
        char err[512] = "";
        if (const_save(g.calc, index, fields, err, sizeof err)) saved = 1;
        else {
            gtk_label_set_text(GTK_LABEL(err_lbl), err);
            gtk_widget_error_bell(dlg);
        }
    }
    gtk_widget_destroy(dlg);
    return saved;
}

/* después de agregar o modificar: vuelve a llenar las listas y elige la constante sym */
static void reload_and_select(const char *sym)
{
    fill_groups();
    int want = 0;
    for (int i = 0; i < const_count(); i++) if (strcmp(const_get(i)->f[CF_SYM], sym) == 0) want = i;
    fill_list(want);
    app_after_run();   /* el visor de tablas pudo estar mostrando la tabla */
}

static void do_add(void)
{
    if (!loaded) return;
    int before = const_count();
    if (edit_const(-1) && const_count() > before) {
        gtk_entry_set_text(GTK_ENTRY(k_search), "");
        filling = 1;
        gtk_combo_box_set_active(GTK_COMBO_BOX(k_group), 0);
        filling = 0;
        char sym[128];
        g_strlcpy(sym, const_get(const_count() - 1)->f[CF_SYM], sizeof sym);
        reload_and_select(sym);
    }
}

static void do_edit(void)
{
    int i = selected_const();
    if (i < 0) return;
    if (edit_const(i)) {
        const Const *k = const_get(i);
        char sym[128];
        g_strlcpy(sym, k ? k->f[CF_SYM] : "", sizeof sym);
        reload_and_select(sym);
    }
}

static void do_delete(void)
{
    int i = selected_const();
    const Const *k = const_get(i);
    if (!k) return;
    GtkWidget *q = gtk_message_dialog_new(GTK_WINDOW(g.constants), GTK_DIALOG_MODAL, GTK_MESSAGE_QUESTION,
                                          GTK_BUTTONS_NONE, T("¿Borrar la constante «%s» de la tabla?"), const_text(k, CF_NAME));
    app_yes_no_buttons(q);
    gtk_window_set_title(GTK_WINDOW(q), T("Borrar constante"));
    gtk_dialog_set_default_response(GTK_DIALOG(q), GTK_RESPONSE_NO);
    int r = gtk_dialog_run(GTK_DIALOG(q));
    gtk_widget_destroy(q);
    if (r != GTK_RESPONSE_YES) return;
    char err[512] = "";
    if (!const_delete(g.calc, i, err, sizeof err)) {
        show_error(err);
        return;
    }
    fill_groups();
    fill_list(i < const_count() ? i : const_count() - 1);
    app_after_run();
}

/* ---------- señales ---------- */

static void on_search(GtkEditable *e, gpointer ud) { (void)e; (void)ud; fill_list(selected_const()); }
static void on_group(GtkComboBox *c, gpointer ud)  { (void)c; (void)ud; if (!filling) fill_list(selected_const()); }
static void on_selection(GtkTreeSelection *s, gpointer ud) { (void)s; (void)ud; show_detail(); }
static void on_row_activated(GtkTreeView *t, GtkTreePath *p, GtkTreeViewColumn *c, gpointer ud)
{
    (void)t; (void)p; (void)c; (void)ud;
    insert_value();
}
static void on_insert(GtkButton *b, gpointer ud)  { (void)b; (void)ud; insert_value(); }
static void on_formula(GtkButton *b, gpointer ud) { (void)b; (void)ud; insert_formula(); }
static void on_add(GtkButton *b, gpointer ud)     { (void)b; (void)ud; do_add(); }
static void on_edit(GtkButton *b, gpointer ud)    { (void)b; (void)ud; do_edit(); }
static void on_delete(GtkButton *b, gpointer ud)  { (void)b; (void)ud; do_delete(); }

/* Enter en la búsqueda pasa a la lista */
static void on_search_activate(GtkEntry *e, gpointer ud)
{
    (void)e; (void)ud;
    gtk_widget_grab_focus(k_list);
}

/* Esc cierra la ventana; Supr en la lista borra la constante */
static gboolean on_key(GtkWidget *w, GdkEventKey *ev, gpointer ud)
{
    (void)ud;
    if (ev->keyval == GDK_KEY_Escape) { gtk_widget_destroy(w); return TRUE; }
    if (ev->keyval == GDK_KEY_Delete && gtk_widget_has_focus(k_list)) { do_delete(); return TRUE; }
    return FALSE;
}

/* al volver a la ventana: si la tabla no se pudo leer, lo intenta de nuevo */
static gboolean on_focus_in(GtkWidget *w, GdkEvent *ev, gpointer ud)
{
    (void)w; (void)ev; (void)ud;
    if (!loaded) load_all();
    return FALSE;
}

static void on_destroy(GtkWidget *w, gpointer ud)
{
    (void)w; (void)ud;
    g.constants = NULL;
    if (k_store) g_object_unref(k_store);
    k_store = NULL;
    const_free();
    loaded = 0;
}

/* ---------- ventana ---------- */

/* cambio de idioma: nombres y grupos traducidos (las etiquetas fijas las re-traduce tr_refresh) */
void constants_relabel(void)
{
    if (!g.constants) return;
    char lbl[96];
    snprintf(lbl, sizeof lbl, T("Insertar %s"), T("constante(…)"));
    gtk_button_set_label(GTK_BUTTON(k_formula), lbl);
    int keep = selected_const();
    fill_groups();
    fill_list(keep >= 0 ? keep : 0);
}

static GtkTreeViewColumn *add_column(const char *title, int col, int sort_col, int right, int expand)
{
    GtkCellRenderer *r = gtk_cell_renderer_text_new();
    if (right) g_object_set(r, "xalign", 1.0f, NULL);
    if (expand) g_object_set(r, "ellipsize", PANGO_ELLIPSIZE_END, NULL);
    GtkTreeViewColumn *c = gtk_tree_view_column_new_with_attributes("", r, "text", col, NULL);
    tr_column(c, title);
    gtk_tree_view_column_set_resizable(c, TRUE);
    gtk_tree_view_column_set_expand(c, expand);
    gtk_tree_view_column_set_sort_column_id(c, sort_col);
    if (right) gtk_tree_view_column_set_alignment(c, 1.0f);
    gtk_tree_view_append_column(GTK_TREE_VIEW(k_list), c);
    return c;
}

static GtkWidget *button(const char *label, GCallback cb)
{
    GtkWidget *b = gtk_button_new();
    tr_widget(b, label);
    g_signal_connect(b, "clicked", cb, NULL);
    return b;
}

void constants_show(void)
{
    if (g.constants) {
        gtk_window_present(GTK_WINDOW(g.constants));
        return;
    }
    GtkWidget *win = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    g.constants = win;
    tr_widget(win, "Constantes físicas — AmazingCalc");
    gtk_window_set_default_size(GTK_WINDOW(win), 680, 560);
    gtk_window_set_transient_for(GTK_WINDOW(win), GTK_WINDOW(g.main));
    gtk_window_set_destroy_with_parent(GTK_WINDOW(win), TRUE);
    gtk_window_set_type_hint(GTK_WINDOW(win), GDK_WINDOW_TYPE_HINT_NORMAL);
    g_signal_connect(win, "destroy", G_CALLBACK(on_destroy), NULL);
    g_signal_connect(win, "key-press-event", G_CALLBACK(on_key), NULL);
    g_signal_connect(win, "focus-in-event", G_CALLBACK(on_focus_in), NULL);

    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    gtk_container_set_border_width(GTK_CONTAINER(box), 12);
    gtk_container_add(GTK_CONTAINER(win), box);

    /* búsqueda y grupo */
    GtkWidget *top = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_box_pack_start(GTK_BOX(box), top, FALSE, FALSE, 0);
    GtkWidget *ls = gtk_label_new(NULL);
    tr_widget(ls, "&Buscar:");
    k_search = gtk_search_entry_new();
    tr_tooltip(k_search, "Busca por símbolo, nombre o grupo mientras escribe.");
    gtk_label_set_mnemonic_widget(GTK_LABEL(ls), k_search);
    gtk_box_pack_start(GTK_BOX(top), ls, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(top), k_search, TRUE, TRUE, 0);
    GtkWidget *lg = gtk_label_new(NULL);
    tr_widget(lg, "&Grupo:");
    k_group = gtk_combo_box_text_new();
    tr_tooltip(k_group, "Muestra sólo las constantes de un grupo.");
    gtk_label_set_mnemonic_widget(GTK_LABEL(lg), k_group);
    gtk_box_pack_start(GTK_BOX(top), lg, FALSE, FALSE, 4);
    gtk_box_pack_start(GTK_BOX(top), k_group, FALSE, FALSE, 0);

    /* lista (el valor se ordena por número) */
    k_store = gtk_list_store_new(KC_N, G_TYPE_STRING, G_TYPE_STRING, G_TYPE_STRING, G_TYPE_STRING, G_TYPE_DOUBLE, G_TYPE_INT);
    k_list = gtk_tree_view_new_with_model(GTK_TREE_MODEL(k_store));
    tr_tooltip(k_list, "Constantes CODATA 2022. Doble clic o Enter inserta el valor; clic en un título ordena.");
    gtk_tree_view_set_grid_lines(GTK_TREE_VIEW(k_list), GTK_TREE_VIEW_GRID_LINES_BOTH);
    gtk_tree_view_set_search_column(GTK_TREE_VIEW(k_list), KC_NAME);
    add_column("Nombre", KC_NAME, KC_NAME, 0, 1);
    add_column("Símbolo", KC_SYM, KC_SYM, 0, 0);
    add_column("Valor", KC_VALUE, KC_NUM, 1, 0);
    add_column("Unidad", KC_UNIT, KC_UNIT, 0, 0);
    GtkWidget *scroll = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_shadow_type(GTK_SCROLLED_WINDOW(scroll), GTK_SHADOW_IN);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroll), GTK_POLICY_AUTOMATIC, GTK_POLICY_AUTOMATIC);
    gtk_container_add(GTK_CONTAINER(scroll), k_list);
    gtk_box_pack_start(GTK_BOX(box), scroll, TRUE, TRUE, 0);

    k_detail = gtk_label_new("");
    gtk_label_set_xalign(GTK_LABEL(k_detail), 0.0f);
    gtk_label_set_selectable(GTK_LABEL(k_detail), TRUE);
    gtk_label_set_line_wrap(GTK_LABEL(k_detail), TRUE);
    gtk_style_context_add_class(gtk_widget_get_style_context(k_detail), "accent-text");
    gtk_box_pack_start(GTK_BOX(box), k_detail, FALSE, FALSE, 0);

    GtkWidget *row1 = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_box_set_homogeneous(GTK_BOX(row1), TRUE);
    k_insert = button("&Insertar valor", G_CALLBACK(on_insert));
    tr_tooltip(k_insert, "Escribe el valor de la constante en la calculadora.");
    gtk_style_context_add_class(gtk_widget_get_style_context(k_insert), "suggested-action");
    k_formula = gtk_button_new_with_label("");
    tr_tooltip(k_formula, "Escribe la llamada constante(\"símbolo\"), que siempre usa el valor de la tabla.");
    g_signal_connect(k_formula, "clicked", G_CALLBACK(on_formula), NULL);
    gtk_box_pack_start(GTK_BOX(row1), k_insert, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(row1), k_formula, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(box), row1, FALSE, FALSE, 0);

    GtkWidget *row2 = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_box_set_homogeneous(GTK_BOX(row2), TRUE);
    k_edit = button("&Modificar...", G_CALLBACK(on_edit));
    tr_tooltip(k_edit, "Cambia la constante elegida.");
    k_delete = button("B&orrar", G_CALLBACK(on_delete));
    tr_tooltip(k_delete, "Borra la constante elegida.");
    GtkWidget *k_add = button("&Agregar...", G_CALLBACK(on_add));
    tr_tooltip(k_add, "Agrega una constante propia.");
    gtk_box_pack_start(GTK_BOX(row2), k_add, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(row2), k_edit, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(row2), k_delete, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(box), row2, FALSE, FALSE, 0);

    load_all();
    constants_relabel();
    g_signal_connect(k_search, "changed", G_CALLBACK(on_search), NULL);
    g_signal_connect(k_search, "activate", G_CALLBACK(on_search_activate), NULL);
    g_signal_connect(k_group, "changed", G_CALLBACK(on_group), NULL);
    g_signal_connect(gtk_tree_view_get_selection(GTK_TREE_VIEW(k_list)), "changed", G_CALLBACK(on_selection), NULL);
    g_signal_connect(k_list, "row-activated", G_CALLBACK(on_row_activated), NULL);
    gtk_widget_show_all(win);
    gtk_widget_grab_focus(k_search);
}

/* la tabla de constantes cambió (se editó en el visor de tablas): se vuelve a leer */
void constants_data_changed(void)
{
    if (g.constants && k_list) load_all();
}