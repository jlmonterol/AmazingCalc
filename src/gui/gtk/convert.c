/* convert.c — ventana de conversión de unidades de la interfaz GTK.
 * Las unidades salen de la tabla datos/unidades.csv (columnas categoria, unidad, nombre); el
 * cálculo lo hace el motor (calc_convert). Las magnitudes y los nombres de las unidades se
 * muestran traducidos; los símbolos (m, km, ft...) no cambian. */
#include "gui.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* una fila de la tabla de unidades: magnitud, símbolo y nombre (en español, como en el archivo) */
typedef struct { char cat[64], sym[48], name[128], cat_en[64], name_en[128]; } Unit;   /* _en: columnas gemelas en inglés */

/* texto de la tabla en el idioma de la interfaz: la gemela en inglés si la hay, si no T(es) */
static const char *in_lang(const char *es, const char *en)
{
    return calc_get_language() == CALC_LANG_EN && en[0] ? en : T(es);
}

static Unit *units;            /* unidades leídas de la tabla */
static int   nunits;           /* cuántas */
static GtkWidget *v_cat;       /* lista de magnitudes */
static GtkWidget *v_value;     /* valor a convertir */
static GtkWidget *v_from, *v_to;   /* unidades de origen y destino */
static GtkWidget *v_result;    /* "= resultado unidad" o el mensaje de error */
static GtkWidget *v_insert;    /* botón Insertar en la calculadora */
static GtkWidget *v_note;      /* qué conversión repiten las teclas cnv> y <cnv */
static char  last_value[64];   /* último resultado, para insertarlo en la calculadora */
static int   filling;          /* evita recalcular mientras se llenan las listas */

/* ---------- datos ---------- */

/* número de la columna de la tabla de unidades con ese encabezado, o -1 */
static int find_col(int cols, const char *name)
{
    (void)cols;   /* por encabezado o nombre de la 1.1 ("categoria", "nombre_en"...) */
    return calc_table_find_col(g.calc, "units", name);
}

/* muestra el texto de resultado (o error) */
static void set_result_text(const char *s)
{
    char *v = g_utf8_make_valid(s, -1);
    gtk_label_set_text(GTK_LABEL(v_result), v);
    g_free(v);
}

/* lee la tabla de unidades; 0 si no existe o le faltan columnas */
static int load_units(void)
{
    g_free(units);
    units = NULL;
    nunits = 0;
    int rows, cols;
    char err[512];
    if (!calc_table_size(g.calc, "units", &rows, &cols, err, sizeof err)) {
        set_result_text(err);
        return 0;
    }
    int cc = find_col(cols, "categoria"), cs = find_col(cols, "unidad"), cn = find_col(cols, "nombre");
    int cce = find_col(cols, "categoria_en"), cne = find_col(cols, "nombre_en");
    if (cc < 0 || cs < 0) {
        set_result_text(T("A la tabla 'unidades' le faltan las columnas categoria y unidad."));
        return 0;
    }
    units = g_new0(Unit, rows > 0 ? rows : 1);
    for (int i = 0; i < rows; i++) {
        Unit *u = &units[nunits];
        calc_table_cell(g.calc, "units", i, cc, u->cat, sizeof u->cat);
        calc_table_cell(g.calc, "units", i, cs, u->sym, sizeof u->sym);
        if (cn >= 0) calc_table_cell(g.calc, "units", i, cn, u->name, sizeof u->name);
        if (cce >= 0) calc_table_cell_plain(g.calc, "units", i, cce, u->cat_en, sizeof u->cat_en);
        if (cne >= 0) calc_table_cell_plain(g.calc, "units", i, cne, u->name_en, sizeof u->name_en);
        if (u->cat[0] && u->sym[0] && g_utf8_validate(u->cat, -1, NULL) && g_utf8_validate(u->sym, -1, NULL)) {
            if (!g_utf8_validate(u->name, -1, NULL)) u->name[0] = 0;
            if (!g_utf8_validate(u->cat_en, -1, NULL)) u->cat_en[0] = 0;
            if (!g_utf8_validate(u->name_en, -1, NULL)) u->name_en[0] = 0;
            nunits++;
        }
    }
    return 1;
}

/* el identificador de cada opción de las listas es el índice de la unidad */
static int combo_unit(GtkWidget *combo)
{
    const char *id = gtk_combo_box_get_active_id(GTK_COMBO_BOX(combo));
    return id ? atoi(id) : -1;
}

/* agrega una opción cuyo identificador es el índice idx de la unidad */
static void combo_add(GtkWidget *combo, int idx, const char *label)
{
    char id[16];
    snprintf(id, sizeof id, "%d", idx);
    gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(combo), id, label);
}

/* llena la lista de magnitudes (una por categoría distinta, en el orden de la tabla) */
static void fill_categories(void)
{
    gtk_combo_box_text_remove_all(GTK_COMBO_BOX_TEXT(v_cat));
    for (int i = 0; i < nunits; i++) {
        int seen = 0;
        for (int j = 0; j < i && !seen; j++) seen = strcmp(units[j].cat, units[i].cat) == 0;
        if (!seen) combo_add(v_cat, i, in_lang(units[i].cat, units[i].cat_en));   /* id: primera unidad de la categoría */
    }
    gtk_combo_box_set_active(GTK_COMBO_BOX(v_cat), 0);
}

/* llena las listas De y A con las unidades de la magnitud elegida */
static void fill_units(void)
{
    gtk_combo_box_text_remove_all(GTK_COMBO_BOX_TEXT(v_from));
    gtk_combo_box_text_remove_all(GTK_COMBO_BOX_TEXT(v_to));
    int first = combo_unit(v_cat);
    if (first < 0) return;
    int n = 0;
    for (int i = 0; i < nunits; i++) {
        if (strcmp(units[i].cat, units[first].cat) != 0) continue;
        char label[200];
        if (units[i].name[0]) snprintf(label, sizeof label, "%s  —  %s", units[i].sym, in_lang(units[i].name, units[i].name_en));
        else snprintf(label, sizeof label, "%s", units[i].sym);
        combo_add(v_from, i, label);
        combo_add(v_to, i, label);
        n++;
    }
    gtk_combo_box_set_active(GTK_COMBO_BOX(v_from), 0);
    gtk_combo_box_set_active(GTK_COMBO_BOX(v_to), n > 1 ? 1 : 0);
}

/* convierte el valor escrito y muestra el resultado */
static void recompute(void)
{
    if (filling) return;
    last_value[0] = 0;
    gtk_widget_set_sensitive(v_insert, FALSE);
    int a = combo_unit(v_from), b = combo_unit(v_to);
    if (a < 0 || b < 0) return;
    char *txt = g_strdup(gtk_entry_get_text(GTK_ENTRY(v_value)));
    for (char *p = txt; *p; p++) if (*p == ',') *p = '.';   /* acepta coma decimal */
    char *end;
    double v = g_ascii_strtod(txt, &end);
    while (*end == ' ') end++;
    int valid = end != txt && *end == 0;
    g_free(txt);
    if (!valid) { set_result_text(T("Escriba un número.")); return; }

    double out;
    char err[512];
    if (!calc_convert(g.calc, v, units[a].sym, units[b].sym, &out, err, sizeof err)) { set_result_text(err); return; }
    g_ascii_formatd(last_value, sizeof last_value, "%.12g", out);
    char line[200];
    snprintf(line, sizeof line, "= %s %s", last_value, units[b].sym);
    set_result_text(line);
    gtk_widget_set_sensitive(v_insert, TRUE);
}

/* vuelve a leer la tabla y llenar las listas */
static void reload(void)
{
    filling = 1;
    int ok = load_units();
    if (ok) { fill_categories(); fill_units(); }
    filling = 0;
    if (ok) recompute();
}

/* ---------- señales ---------- */

static void on_category(GtkComboBox *c, gpointer ud)
{
    (void)c; (void)ud;
    if (filling) return;
    filling = 1;
    fill_units();
    filling = 0;
    recompute();
}

static void on_changed(GtkWidget *w, gpointer ud) { (void)w; (void)ud; recompute(); }

/* botón ⇅: intercambia las unidades De y A */
static void on_swap(GtkButton *b, gpointer ud)
{
    (void)b; (void)ud;
    int a = gtk_combo_box_get_active(GTK_COMBO_BOX(v_from)), t = gtk_combo_box_get_active(GTK_COMBO_BOX(v_to));
    filling = 1;
    gtk_combo_box_set_active(GTK_COMBO_BOX(v_from), t);
    gtk_combo_box_set_active(GTK_COMBO_BOX(v_to), a);
    filling = 0;
    recompute();
}

/* nota con la conversión que repiten las teclas cnv> y <cnv */
static void update_note(void)
{
    char buf[300];
    if (!v_note) return;
    if (g.cnv_from[0] && g.cnv_to[0])
        snprintf(buf, sizeof buf, T("Las teclas cnv> y <cnv repiten la conversión %s → %s (y la inversa)."), g.cnv_from, g.cnv_to);
    else
        snprintf(buf, sizeof buf, "%s", T("Al insertar, las teclas cnv> y <cnv de la calculadora repetirán esta conversión."));
    gtk_label_set_text(GTK_LABEL(v_note), buf);
}

/* inserta el último resultado en la calculadora (botón o Enter en el valor); las teclas
 * cnv> y <cnv repetirán desde entonces esta conversión */
static void on_insert(GtkWidget *w, gpointer ud)
{
    (void)w; (void)ud;
    if (!last_value[0]) return;
    int a = combo_unit(v_from), b = combo_unit(v_to);
    if (a >= 0 && b >= 0) app_conversion_set(units[a].sym, units[b].sym);
    update_note();
    app_insert(last_value);
}

/* Editar unidades: abre la tabla units en la ventana Tablas */
static void on_edit_table(GtkButton *b, gpointer ud)
{
    (void)b; (void)ud;
    tables_show_named("units");
}

/* Esc cierra la ventana */
static gboolean on_key(GtkWidget *w, GdkEventKey *ev, gpointer ud)
{
    (void)ud;
    if (ev->keyval == GDK_KEY_Escape) { gtk_widget_destroy(w); return TRUE; }
    return FALSE;
}

/* al volver a la ventana: si no había unidades, vuelve a leer la tabla (pudo corregirse) */
static gboolean on_focus_in(GtkWidget *w, GdkEvent *ev, gpointer ud)
{
    (void)w; (void)ev; (void)ud;
    if (nunits == 0) reload();   /* la tabla pudo crearse o corregirse en otro programa */
    return FALSE;
}

/* al cerrar: libera las unidades */
static void on_destroy(GtkWidget *w, gpointer ud)
{
    (void)w; (void)ud;
    g.convert = NULL;
    v_note = NULL;
    g_free(units);
    units = NULL;
    nunits = 0;
}

/* ---------- ventana ---------- */

/* cambio de idioma: llena de nuevo las listas conservando lo elegido */
void convert_relabel(void)
{
    if (!g.convert || !nunits) return;
    int c = gtk_combo_box_get_active(GTK_COMBO_BOX(v_cat));
    int a = gtk_combo_box_get_active(GTK_COMBO_BOX(v_from)), b = gtk_combo_box_get_active(GTK_COMBO_BOX(v_to));
    filling = 1;
    fill_categories();
    gtk_combo_box_set_active(GTK_COMBO_BOX(v_cat), c);
    fill_units();
    gtk_combo_box_set_active(GTK_COMBO_BOX(v_from), a);
    gtk_combo_box_set_active(GTK_COMBO_BOX(v_to), b);
    filling = 0;
    recompute();
    update_note();
}

/* etiqueta de la columna izquierda, con letra de acceso que lleva al control target */
static GtkWidget *label(GtkWidget *grid, const char *text, int row, GtkWidget *target)
{
    GtkWidget *l = gtk_label_new(NULL);
    tr_widget(l, text);
    gtk_label_set_xalign(GTK_LABEL(l), 0.0f);
    if (target) gtk_label_set_mnemonic_widget(GTK_LABEL(l), target);
    gtk_grid_attach(GTK_GRID(grid), l, 0, row, 1, 1);
    return l;
}

/* abre la ventana de conversión (o la trae al frente) */
void convert_show(void)
{
    if (g.convert) {
        gtk_window_present(GTK_WINDOW(g.convert));
        return;
    }
    GtkWidget *win = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    g.convert = win;
    tr_widget(win, "Conversión de unidades — AmazingCalc");
    gtk_window_set_default_size(GTK_WINDOW(win), 460, -1);
    gtk_window_set_transient_for(GTK_WINDOW(win), GTK_WINDOW(g.main));
    gtk_window_set_destroy_with_parent(GTK_WINDOW(win), TRUE);
    gtk_window_set_type_hint(GTK_WINDOW(win), GDK_WINDOW_TYPE_HINT_NORMAL);
    g_signal_connect(win, "destroy", G_CALLBACK(on_destroy), NULL);
    g_signal_connect(win, "key-press-event", G_CALLBACK(on_key), NULL);
    g_signal_connect(win, "focus-in-event", G_CALLBACK(on_focus_in), NULL);

    GtkWidget *grid = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(grid), 10);
    gtk_grid_set_column_spacing(GTK_GRID(grid), 10);
    gtk_container_set_border_width(GTK_CONTAINER(grid), 12);
    gtk_container_add(GTK_CONTAINER(win), grid);

    v_cat = gtk_combo_box_text_new();
    tr_tooltip(v_cat, "Magnitud: longitud, masa, temperatura, monedas del euro...");
    gtk_widget_set_hexpand(v_cat, TRUE);
    label(grid, "&Magnitud:", 0, v_cat);
    gtk_grid_attach(GTK_GRID(grid), v_cat, 1, 0, 2, 1);

    v_value = gtk_entry_new();
    tr_tooltip(v_value, "Valor que se convierte. Acepta expresiones: 3*12, pi, ans.");
    gtk_entry_set_text(GTK_ENTRY(v_value), "1");
    gtk_entry_set_activates_default(GTK_ENTRY(v_value), FALSE);
    label(grid, "&Valor:", 1, v_value);
    gtk_grid_attach(GTK_GRID(grid), v_value, 1, 1, 2, 1);

    v_from = gtk_combo_box_text_new();
    tr_tooltip(v_from, "Unidad de origen.");
    gtk_widget_set_hexpand(v_from, TRUE);
    label(grid, "&De:", 2, v_from);
    gtk_grid_attach(GTK_GRID(grid), v_from, 1, 2, 1, 1);

    v_to = gtk_combo_box_text_new();
    tr_tooltip(v_to, "Unidad de destino.");
    gtk_widget_set_hexpand(v_to, TRUE);
    label(grid, "&A:", 3, v_to);
    gtk_grid_attach(GTK_GRID(grid), v_to, 1, 3, 1, 1);

    GtkWidget *swap = gtk_button_new_with_label("⇅");
    tr_tooltip(swap, "Intercambiar unidades");
    gtk_grid_attach(GTK_GRID(grid), swap, 2, 2, 1, 2);

    v_result = gtk_label_new("");
    gtk_label_set_xalign(GTK_LABEL(v_result), 0.0f);
    gtk_label_set_selectable(GTK_LABEL(v_result), TRUE);
    gtk_label_set_ellipsize(GTK_LABEL(v_result), PANGO_ELLIPSIZE_END);
    gtk_widget_set_margin_top(v_result, 6);
    gtk_widget_set_margin_bottom(v_result, 6);
    PangoAttrList *attrs = pango_attr_list_new();
    pango_attr_list_insert(attrs, pango_attr_scale_new(1.4));
    pango_attr_list_insert(attrs, pango_attr_family_new("monospace"));
    gtk_label_set_attributes(GTK_LABEL(v_result), attrs);
    pango_attr_list_unref(attrs);
    gtk_style_context_add_class(gtk_widget_get_style_context(v_result), "accent-text");   /* color del tema */
    gtk_grid_attach(GTK_GRID(grid), v_result, 0, 4, 3, 1);

    GtkWidget *bar = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    v_insert = gtk_button_new();
    tr_tooltip(v_insert, "Escribe el resultado en la calculadora; después cnv> y <cnv repiten esta conversión.");
    tr_widget(v_insert, "&Insertar en la calculadora");
    gtk_style_context_add_class(gtk_widget_get_style_context(v_insert), "suggested-action");
    gtk_box_pack_start(GTK_BOX(bar), v_insert, FALSE, FALSE, 0);
    GtkWidget *edit = gtk_button_new();
    tr_widget(edit, "&Editar unidades...");
    tr_tooltip(edit, "Abre la tabla de unidades para agregar o cambiar unidades.");
    gtk_box_pack_end(GTK_BOX(bar), edit, FALSE, FALSE, 0);
    gtk_grid_attach(GTK_GRID(grid), bar, 0, 5, 3, 1);

    v_note = gtk_label_new("");
    gtk_label_set_xalign(GTK_LABEL(v_note), 0.0f);
    gtk_label_set_line_wrap(GTK_LABEL(v_note), TRUE);
    gtk_label_set_max_width_chars(GTK_LABEL(v_note), 50);
    gtk_style_context_add_class(gtk_widget_get_style_context(v_note), "dim-label");
    gtk_grid_attach(GTK_GRID(grid), v_note, 0, 6, 3, 1);
    update_note();

    g_signal_connect(v_cat, "changed", G_CALLBACK(on_category), NULL);
    g_signal_connect(v_from, "changed", G_CALLBACK(on_changed), NULL);
    g_signal_connect(v_to, "changed", G_CALLBACK(on_changed), NULL);
    g_signal_connect(v_value, "changed", G_CALLBACK(on_changed), NULL);
    g_signal_connect(v_value, "activate", G_CALLBACK(on_insert), NULL);   /* Enter inserta el resultado */
    g_signal_connect(swap, "clicked", G_CALLBACK(on_swap), NULL);
    g_signal_connect(v_insert, "clicked", G_CALLBACK(on_insert), NULL);
    g_signal_connect(edit, "clicked", G_CALLBACK(on_edit_table), NULL);

    reload();
    gtk_widget_show_all(win);
    gtk_widget_grab_focus(v_value);
}

/* la tabla de unidades cambió (se editó en el visor de tablas): se vuelve a leer */
void convert_data_changed(void)
{
    if (g.convert && v_cat) reload();
}