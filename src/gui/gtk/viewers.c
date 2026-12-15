/* viewers.c — dos ventanas de consulta de la interfaz GTK:
 *  - Tablas: muestra y edita las tablas .csv de la carpeta de datos (ver más abajo).
 *  - Memoria y funciones: variables y funciones definidas; Insertar u Olvidar (Supr). */
#include "gui.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ventana secundaria; *slot (g.tables o g.memory) vuelve a NULL al cerrarla */
static GtkWidget *make_window(const char *title, int w, int h, GtkWidget **slot)
{
    GtkWidget *win = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    tr_widget(win, title);
    gtk_window_set_default_size(GTK_WINDOW(win), w, h);
    gtk_window_set_transient_for(GTK_WINDOW(win), GTK_WINDOW(g.main));
    gtk_window_set_destroy_with_parent(GTK_WINDOW(win), TRUE);
    gtk_window_set_type_hint(GTK_WINDOW(win), GDK_WINDOW_TYPE_HINT_NORMAL);
    g_signal_connect_swapped(win, "destroy", G_CALLBACK(g_nullify_pointer), slot);
    *slot = win;
    return win;
}

/* lista con columnas dentro de un área desplazable (devuelta en *scroll_out) */
static GtkWidget *make_tree(GtkWidget **scroll_out)
{
    GtkWidget *view = gtk_tree_view_new();
    gtk_tree_view_set_grid_lines(GTK_TREE_VIEW(view), GTK_TREE_VIEW_GRID_LINES_BOTH);
    gtk_tree_view_set_enable_search(GTK_TREE_VIEW(view), FALSE);
    GtkWidget *s = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_shadow_type(GTK_SCROLLED_WINDOW(s), GTK_SHADOW_IN);
    gtk_container_add(GTK_CONTAINER(s), view);
    *scroll_out = s;
    return view;
}

/* botón con texto traducible al final de una barra */
static GtkWidget *button(GtkWidget *box, const char *label, GCallback cb)
{
    GtkWidget *b = gtk_button_new();
    tr_widget(b, label);
    g_signal_connect(b, "clicked", cb, NULL);
    gtk_box_pack_start(GTK_BOX(box), b, FALSE, FALSE, 0);
    return b;
}

/* columna de texto; idx = columna del modelo; right: alineada a la derecha (números);
 * translate: el título es un texto de la interfaz (no el encabezado de una tabla) */
static void add_text_column(GtkWidget *view, const char *title, int idx, int right, int translate)
{
    GtkCellRenderer *r = gtk_cell_renderer_text_new();
    if (right) g_object_set(r, "xalign", 1.0f, NULL);
    GtkTreeViewColumn *col = gtk_tree_view_column_new_with_attributes(title, r, "text", idx, NULL);
    if (translate) tr_column(col, title);
    gtk_tree_view_column_set_resizable(col, TRUE);
    if (right) gtk_tree_view_column_set_alignment(col, 1.0f);
    g_object_set_data(G_OBJECT(col), "indice", GINT_TO_POINTER(idx));
    gtk_tree_view_append_column(GTK_TREE_VIEW(view), col);
}

/* ======================================================================
 * Visor y editor de tablas
 *
 * Se elige una celda con el ratón o con las flechas (← → cambian de columna). F2, doble clic o
 * empezar a escribir la editan en el sitio: Enter guarda, Esc cancela, Tab pasa a la columna
 * siguiente y ↑ ↓ a la fila de arriba o de abajo. Enter fuera del editor (o el botón Insertar)
 * escribe la celda en la calculadora. Cada cambio se guarda en el .csv al momento; si no se
 * puede (el archivo está abierto en otro programa), queda pendiente y Guardar lo reintenta.
 * Si el archivo cambió en otro programa, se vuelve a leer antes de editar.
 *
 * Tablas bilingües: con la interfaz en inglés se edita la gemela _en de la columna (la que se
 * ve); con "Mostrar todas las columnas", cada columna tal cual.
 * ====================================================================== */

#define MAX_UNDO 100

static GtkWidget *t_combo;       /* lista de tablas */
static GtkWidget *t_info;        /* línea con filas y columnas, o el error */
static GtkWidget *t_view, *t_scroll;   /* la tabla y su área desplazable */
static char t_current[256];      /* nombre de la tabla mostrada */
static int t_filling;            /* 1 mientras se llena la lista (no recargar) */
static double t_scroll_to = -1;  /* posición a recuperar tras recargar (-1: ninguna) */
static GtkWidget *t_all;         /* casilla "Mostrar todas las columnas" */
static int *t_cols;              /* columna de la tabla que muestra cada columna de la lista */
static int t_ncols;
static int t_cur;                /* columna elegida (de la lista) */
static char t_note[300];         /* aviso que se agrega a la línea de información */
static GtkWidget *t_undo_btn, *t_save_btn;

/* edición en curso */
static int t_editing, t_edit_row, t_edit_k;
static char *t_edit_orig;        /* texto con que empezó el editor (NULL: lo escrito cuenta como cambio) */
static char *t_initial;          /* texto con que debe empezar el próximo editor (lo tecleado) */
static int t_move_dk, t_move_dr, t_move;   /* adónde pasar al terminar (Tab, ↑, ↓) */

/* deshacer */
enum { U_CELL, U_ADDROW, U_DELROW };
typedef struct {
    int    kind, row, col;
    char  *old;  int old_text;
    char **vals; int *texts; int n;
} Undo;
static Undo t_undo[MAX_UNDO];
static int  t_nundo;

static void tables_load(void);
static void begin_edit(int row, int k, const char *initial);

static void undo_free(Undo *u)
{
    g_free(u->old);
    for (int i = 0; i < u->n; i++) g_free(u->vals[i]);
    g_free(u->vals);
    g_free(u->texts);
    memset(u, 0, sizeof *u);
}

static void undo_clear(void)
{
    for (int i = 0; i < t_nundo; i++) undo_free(&t_undo[i]);
    t_nundo = 0;
}

static void undo_push(const Undo *u)
{
    if (t_nundo == MAX_UNDO) {
        undo_free(&t_undo[0]);
        memmove(&t_undo[0], &t_undo[1], (MAX_UNDO - 1) * sizeof t_undo[0]);
        t_nundo--;
    }
    t_undo[t_nundo++] = *u;
}

static char *cell_snapshot(int row, int col, int *is_text)
{
    char buf[1024] = "";
    calc_table_cell_exact(g.calc, t_current, row, col, buf, sizeof buf);
    *is_text = calc_table_cell_is_text(g.calc, t_current, row, col);
    return g_strdup(buf);
}

static void cell_restore(int row, int col, const char *txt, int is_text)
{
    if (!txt) txt = "";
    if (*txt && is_text) calc_table_set_text(g.calc, t_current, row, col, txt);
    else calc_table_set_cell(g.calc, t_current, row, col, txt);
}

/* ---------- utilidades ---------- */

static int looks_number(const char *s)
{
    char tmp[128];
    size_t n = strlen(s);
    if (n == 0 || n >= sizeof tmp) return 0;
    memcpy(tmp, s, n + 1);
    char *comma = strchr(tmp, ',');
    if (comma && !strchr(tmp, '.') && !strchr(comma + 1, ',')) *comma = '.';
    for (const char *p = tmp; *p; p++)
        if (!(g_ascii_isdigit(*p) || *p == '.' || *p == '-' || *p == '+' || *p == 'e' || *p == 'E')) return 0;
    char *end;
    g_ascii_strtod(tmp, &end);
    return end != tmp && *end == 0;
}

static int column_is_numeric(int col)
{
    int rows = 0, nums = 0, texts = 0;
    char buf[64];
    calc_table_size(g.calc, t_current, &rows, NULL, NULL, 0);
    for (int i = 0; i < rows && nums + texts < 200; i++) {
        if (!calc_table_cell_plain(g.calc, t_current, i, col, buf, sizeof buf) || !buf[0]) continue;
        if (calc_table_cell_is_text(g.calc, t_current, i, col)) texts++;
        else nums++;
    }
    return nums > texts;
}

static int show_all(void)
{
    return t_all && gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(t_all));
}

static int edit_col(int k)
{
    int j = t_cols[k];
    if (!show_all() && calc_get_language() == CALC_LANG_EN) {
        int tw = calc_table_twin(g.calc, t_current, j);
        if (tw >= 0) return tw;
    }
    return j;
}

/* fila del cursor, o -1 */
static int t_selected(void)
{
    if (!t_view) return -1;
    GtkTreePath *p = NULL;
    gtk_tree_view_get_cursor(GTK_TREE_VIEW(t_view), &p, NULL);
    int row = p ? gtk_tree_path_get_indices(p)[0] : -1;
    if (p) gtk_tree_path_free(p);
    return row;
}

static int t_rows(void)
{
    GtkTreeModel *m = t_view ? gtk_tree_view_get_model(GTK_TREE_VIEW(t_view)) : NULL;
    return m ? gtk_tree_model_iter_n_children(m, NULL) : 0;
}

/* pone el cursor en (row, columna k) sin editar */
static void t_select(int row, int k)
{
    int n = t_rows();
    if (n <= 0 || k < 0 || k >= t_ncols) return;
    if (row >= n) row = n - 1;
    if (row < 0) row = 0;
    t_cur = k;
    GtkTreePath *p = gtk_tree_path_new_from_indices(row, -1);
    gtk_tree_view_set_cursor(GTK_TREE_VIEW(t_view), p, gtk_tree_view_get_column(GTK_TREE_VIEW(t_view), k), FALSE);
    gtk_tree_view_scroll_to_cell(GTK_TREE_VIEW(t_view), p, gtk_tree_view_get_column(GTK_TREE_VIEW(t_view), k), FALSE, 0, 0);
    gtk_tree_path_free(p);
    gtk_widget_queue_draw(t_view);
}

static void update_buttons(void)
{
    if (t_undo_btn) gtk_widget_set_sensitive(t_undo_btn, t_current[0] && t_nundo > 0);
    if (t_save_btn) gtk_widget_set_sensitive(t_save_btn, t_current[0] && calc_table_dirty(g.calc, t_current));
}

static void update_info(void)
{
    if (!t_current[0] || !t_info) return;
    int rows = 0;
    calc_table_size(g.calc, t_current, &rows, NULL, NULL, 0);
    GString *s = g_string_new(NULL);
    g_string_printf(s, T("%d filas · %d columnas · F2 o doble clic: editar · Enter: insertar en la calculadora"), rows, t_ncols);
    if (calc_table_dirty(g.calc, t_current)) g_string_append_printf(s, " · %s", T("hay cambios sin guardar"));
    if (t_note[0]) g_string_append_printf(s, " · %s", t_note);
    gtk_label_set_text(GTK_LABEL(t_info), s->str);
    g_string_free(s, TRUE);
    update_buttons();
}

static void shown_text(int row, int k, char *buf, size_t sz)
{
    if (show_all()) calc_table_cell_plain(g.calc, t_current, row, t_cols[k], buf, sz);
    else calc_table_cell_lang(g.calc, t_current, row, t_cols[k], buf, sz);
}

static void update_row(int row)
{
    GtkTreeModel *m = gtk_tree_view_get_model(GTK_TREE_VIEW(t_view));
    GtkTreeIter it;
    if (!m || !gtk_tree_model_iter_nth_child(m, &it, NULL, row)) return;
    char buf[1024];
    for (int k = 0; k < t_ncols; k++) {
        shown_text(row, k, buf, sizeof buf);
        char *v = g_utf8_make_valid(buf, -1);
        gtk_list_store_set(GTK_LIST_STORE(m), &it, k, v, -1);
        g_free(v);
    }
}

/* las ventanas que leen tablas (conversión, constantes, tabla periódica...) se actualizan */
static void tables_data_changed(void)
{
    periodic_data_changed();
    particles_data_changed();
    convert_data_changed();
    constants_data_changed();
    nutrition_data_changed();
}

/* pregunta sí o no en una ventanita modal sobre la de tablas */
static int ask(const char *text, int default_no)
{
    GtkWidget *d = gtk_message_dialog_new(GTK_WINDOW(g.tables), GTK_DIALOG_MODAL | GTK_DIALOG_DESTROY_WITH_PARENT,
                                          GTK_MESSAGE_QUESTION, GTK_BUTTONS_YES_NO, "%s", text);
    gtk_window_set_title(GTK_WINDOW(d), T("Tablas"));
    gtk_dialog_set_default_response(GTK_DIALOG(d), default_no ? GTK_RESPONSE_NO : GTK_RESPONSE_YES);
    int r = gtk_dialog_run(GTK_DIALOG(d));
    gtk_widget_destroy(d);
    return r == GTK_RESPONSE_YES;
}

static int save_now(void)
{
    char err[600];
    int ok = calc_table_save_one(g.calc, t_current, err, sizeof err);
    if (ok) {
        tables_data_changed();
    } else {
        char *msg = g_strdup_printf(T("%s\n\nSi el archivo está abierto en Excel u otro programa, ciérrelo y pulse Guardar. Los cambios se conservan mientras AmazingCalc siga abierto."), err);
        app_message(g.tables, GTK_MESSAGE_WARNING, T("Tablas"), msg);
        g_free(msg);
    }
    update_info();
    return ok;
}

/* si el archivo cambió en otro programa, lo vuelve a leer; 1 si se puede seguir. Con cambios
 * sin guardar se pregunta una vez por cada cambio del archivo: con No o Cancelar se queda lo de
 * aquí (si no, al cerrar la pregunta la ventana recupera el foco y volvería a preguntar) */
static int check_external(void)
{
    if (!t_current[0] || !calc_table_changed_on_disk(g.calc, t_current)) return 1;
    if (calc_table_dirty(g.calc, t_current)) {
        GtkWidget *d = gtk_message_dialog_new(GTK_WINDOW(g.tables), GTK_DIALOG_MODAL | GTK_DIALOG_DESTROY_WITH_PARENT,
                                              GTK_MESSAGE_QUESTION, GTK_BUTTONS_NONE, "%s",
                                              T("El archivo de la tabla cambió fuera de AmazingCalc (por ejemplo, en Excel) y aquí hay cambios sin guardar.\n\n¿Volver a leer el archivo? Se pierden los cambios hechos aquí."));
        gtk_dialog_add_buttons(GTK_DIALOG(d), T("Cancelar"), GTK_RESPONSE_CANCEL, T("No"), GTK_RESPONSE_NO,
                               T("Sí"), GTK_RESPONSE_YES, NULL);
        int r = gtk_dialog_run(GTK_DIALOG(d));
        gtk_widget_destroy(d);
        if (r != GTK_RESPONSE_YES) {
            calc_table_keep_loaded(g.calc, t_current);   /* el próximo guardado reemplaza el archivo */
            return r == GTK_RESPONSE_NO;
        }
    }
    calc_table_forget(g.calc, t_current);
    undo_clear();
    tables_refresh();
    g_strlcpy(t_note, T("se volvió a leer porque el archivo cambió fuera de AmazingCalc"), sizeof t_note);
    update_info();
    tables_data_changed();
    return 0;
}

/* ---------- llenar la lista ---------- */

static gint cmp_names(gconstpointer a, gconstpointer b)
{
    return g_utf8_collate(*(const char *const *)a, *(const char *const *)b);
}

/* llena la lista con los .csv de la carpeta de datos: se ve el título de cada tabla en el
 * idioma de la interfaz y su id es el nombre del archivo */
static void tables_fill_combo(void)
{
    t_filling = 1;
    gtk_combo_box_text_remove_all(GTK_COMBO_BOX_TEXT(t_combo));
    GPtrArray *names = g_ptr_array_new_with_free_func(g_free);
    GDir *d = g_dir_open(g.data_dir, 0, NULL);
    if (d) {
        const char *f;
        while ((f = g_dir_read_name(d)))
            if (g_str_has_suffix(f, ".csv") && g_utf8_validate(f, -1, NULL))
                g_ptr_array_add(names, g_strndup(f, strlen(f) - 4));
        g_dir_close(d);
    }
    g_ptr_array_sort(names, cmp_names);
    const char *want = t_current[0] ? t_current : "elementos";
    int sel = names->len ? 0 : -1;
    for (guint i = 0; i < names->len; i++) {
        const char *n = g_ptr_array_index(names, i);
        char title[256];
        if (!calc_table_title(g.calc, n, -1, title, sizeof title)) g_strlcpy(title, n, sizeof title);
        gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(t_combo), n, title);
        if (strcmp(n, want) == 0) sel = (int)i;
    }
    g_ptr_array_free(names, TRUE);
    gtk_combo_box_set_active(GTK_COMBO_BOX(t_combo), sel);
    t_filling = 0;
}

/* colores de la fila y la celda elegidas */
static void cell_colors(GtkTreeViewColumn *col, GtkCellRenderer *r, GtkTreeModel *m, GtkTreeIter *it, gpointer ud)
{
    (void)col;
    int k = GPOINTER_TO_INT(ud);
    GtkTreePath *p = gtk_tree_model_get_path(m, it);
    int row = gtk_tree_path_get_indices(p)[0];
    gtk_tree_path_free(p);
    if (row == t_selected() && k == t_cur && !t_editing) {
        char bg[16], fg[16];
        snprintf(bg, sizeof bg, "#%06X", g.th->accent & 0xFFFFFFu);
        snprintf(fg, sizeof fg, "#%06X", g.th->on_accent & 0xFFFFFFu);
        g_object_set(r, "cell-background", bg, "foreground", fg, NULL);
    } else {
        g_object_set(r, "cell-background", NULL, "foreground", NULL, NULL);
    }
}

static void on_edited(GtkCellRendererText *r, gchar *path, gchar *text, gpointer ud);
static void on_edit_canceled(GtkCellRenderer *r, gpointer ud);
static void on_editing_started(GtkCellRenderer *r, GtkCellEditable *e, gchar *path, gpointer ud);

/* columna de texto editable (sólo mientras se edita: ver begin_edit) */
static void add_table_column(const char *title, int k, int right)
{
    GtkCellRenderer *r = gtk_cell_renderer_text_new();
    if (right) g_object_set(r, "xalign", 1.0f, NULL);
    g_signal_connect(r, "edited", G_CALLBACK(on_edited), GINT_TO_POINTER(k));
    g_signal_connect(r, "editing-canceled", G_CALLBACK(on_edit_canceled), NULL);
    g_signal_connect(r, "editing-started", G_CALLBACK(on_editing_started), GINT_TO_POINTER(k));
    GtkTreeViewColumn *col = gtk_tree_view_column_new_with_attributes(title, r, "text", k, NULL);
    gtk_tree_view_column_set_cell_data_func(col, r, cell_colors, GINT_TO_POINTER(k), NULL);
    gtk_tree_view_column_set_resizable(col, TRUE);
    if (right) gtk_tree_view_column_set_alignment(col, 1.0f);
    g_object_set_data(G_OBJECT(col), "indice", GINT_TO_POINTER(k));
    g_object_set_data(G_OBJECT(col), "renderer", r);
    gtk_tree_view_append_column(GTK_TREE_VIEW(t_view), col);
}

/* muestra la tabla elegida en la lista */
static void tables_load(void)
{
    GList *cols = gtk_tree_view_get_columns(GTK_TREE_VIEW(t_view));
    for (GList *l = cols; l; l = l->next) gtk_tree_view_remove_column(GTK_TREE_VIEW(t_view), l->data);
    g_list_free(cols);
    gtk_tree_view_set_model(GTK_TREE_VIEW(t_view), NULL);
    t_ncols = 0;

    const char *name = gtk_combo_box_get_active_id(GTK_COMBO_BOX(t_combo));
    if (!name) {
        gtk_label_set_text(GTK_LABEL(t_info), T("No hay tablas en la carpeta de datos."));
        t_current[0] = 0;
        update_buttons();
        return;
    }
    if (strcmp(t_current, name) != 0) { undo_clear(); t_cur = 0; t_note[0] = 0; }
    g_strlcpy(t_current, name, sizeof t_current);

    int rows, ncols;
    char err[512];
    if (!calc_table_size(g.calc, t_current, &rows, &ncols, err, sizeof err)) {
        gtk_label_set_text(GTK_LABEL(t_info), err);
        update_buttons();
        return;
    }
    int all = show_all();
    g_free(t_cols);
    t_cols = g_new(int, ncols > 0 ? ncols : 1);
    for (int j = 0; j < ncols; j++)
        if (all || !calc_table_is_twin(g.calc, t_current, j)) t_cols[t_ncols++] = j;
    if (t_ncols <= 0) {   /* GtkListStore necesita al menos una columna */
        gtk_label_set_text(GTK_LABEL(t_info), T("La tabla está vacía."));
        update_buttons();
        return;
    }
    if (t_cur >= t_ncols) t_cur = t_ncols - 1;
    GType *types = g_new(GType, t_ncols);
    for (int k = 0; k < t_ncols; k++) types[k] = G_TYPE_STRING;
    GtkListStore *store = gtk_list_store_newv(t_ncols, types);
    g_free(types);

    char buf[1024];
    for (int i = 0; i < rows; i++) {
        GtkTreeIter it;
        gtk_list_store_append(store, &it);
        for (int k = 0; k < t_ncols; k++) {
            shown_text(i, k, buf, sizeof buf);
            char *v = g_utf8_make_valid(buf, -1);
            gtk_list_store_set(store, &it, k, v, -1);
            g_free(v);
        }
    }
    for (int k = 0; k < t_ncols; k++) {
        int j = t_cols[k];
        int right = 0;
        for (int i = 0; i < rows; i++) {
            if (!calc_table_cell_plain(g.calc, t_current, i, j, buf, sizeof buf) || !buf[0]) continue;
            right = !calc_table_cell_is_text(g.calc, t_current, i, j);
            break;
        }
        if (all) calc_table_header(g.calc, t_current, j, buf, sizeof buf);
        else calc_table_title(g.calc, t_current, j, buf, sizeof buf);
        char *h = g_utf8_make_valid(buf, -1);
        add_table_column(h, k, right);
        g_free(h);
    }
    gtk_tree_view_set_model(GTK_TREE_VIEW(t_view), GTK_TREE_MODEL(store));
    g_object_unref(store);
    update_info();
}

static gboolean restore_scroll(gpointer ud)
{
    (void)ud;
    if (g.tables && t_scroll_to >= 0)
        gtk_adjustment_set_value(gtk_scrolled_window_get_vadjustment(GTK_SCROLLED_WINDOW(t_scroll)), t_scroll_to);
    t_scroll_to = -1;
    return G_SOURCE_REMOVE;
}

/* recarga la tabla mostrada (un programa pudo cambiarla) conservando la posición */
void tables_refresh(void)
{
    if (!g.tables) return;
    t_scroll_to = gtk_adjustment_get_value(gtk_scrolled_window_get_vadjustment(GTK_SCROLLED_WINDOW(t_scroll)));
    int sel = t_selected(), cur = t_cur;
    tables_fill_combo();   /* los títulos de las tablas cambian con el idioma */
    tables_load();
    if (sel >= 0) t_select(sel, cur < t_ncols ? cur : 0);
    g_idle_add_full(G_PRIORITY_LOW, restore_scroll, NULL, NULL);
}

/* ---------- edición en la celda ---------- */

static gboolean idle_begin_edit(gpointer ud)
{
    (void)ud;
    if (g.tables && t_move) {
        int row = t_edit_row + t_move_dr, k = t_edit_k + t_move_dk;
        t_move = 0;
        if (k >= t_ncols) { k = 0; row++; }
        if (k < 0) { k = t_ncols - 1; row--; }
        if (row >= 0 && row < t_rows()) begin_edit(row, k, NULL);
    }
    return G_SOURCE_REMOVE;
}

static gboolean idle_reedit(gpointer ud)
{
    char *text = ud;
    if (g.tables) begin_edit(t_edit_row, t_edit_k, text);
    g_free(text);
    return G_SOURCE_REMOVE;
}

/* guarda lo escrito en la celda; 0 si no se guardó */
static int commit_text(int row, int k, const char *text)
{
    if (t_edit_orig && strcmp(text, t_edit_orig) == 0) return 1;
    char *u = g_strstrip(g_strdup(text));
    char *s = u;
    size_t n = strlen(s);
    int j = edit_col(k), force_text = 0;
    if (n >= 2 && s[0] == '"' && s[n - 1] == '"') {
        s[n - 1] = 0;
        s++;
        force_text = 1;
    } else if (*s && !looks_number(s) && column_is_numeric(t_cols[k])) {
        char title[256] = "";
        calc_table_title(g.calc, t_current, t_cols[k], title, sizeof title);
        char *q = g_strdup_printf(T("La columna «%s» tiene números y «%s» no es un número.\n\n¿Guardarlo como texto?"), title, s);
        int yes = ask(q, 0);
        g_free(q);
        if (!yes) {
            g_free(u);
            t_move = 0;
            g_idle_add(idle_reedit, g_strdup(text));
            return 0;
        }
        force_text = 1;
    }
    Undo un = { 0 };
    un.kind = U_CELL;
    un.row = row;
    un.col = j;
    un.old = cell_snapshot(row, j, &un.old_text);
    int ok = force_text && *s ? calc_table_set_text(g.calc, t_current, row, j, s)
                              : calc_table_set_cell(g.calc, t_current, row, j, s);
    g_free(u);
    if (!ok) { undo_free(&un); return 0; }
    undo_push(&un);
    t_note[0] = 0;
    update_row(row);
    save_now();
    return 1;
}

static void end_editing_state(GtkCellRenderer *r)
{
    g_object_set(r, "editable", FALSE, NULL);
    t_editing = 0;
}

static void on_edited(GtkCellRendererText *r, gchar *path, gchar *text, gpointer ud)
{
    int k = GPOINTER_TO_INT(ud);
    int row = atoi(path);
    end_editing_state(GTK_CELL_RENDERER(r));
    int ok = commit_text(row, k, text);
    g_free(t_edit_orig);
    t_edit_orig = NULL;
    if (ok && t_move) g_idle_add(idle_begin_edit, NULL);
    else t_move = 0;
    gtk_widget_queue_draw(t_view);
}

static void on_edit_canceled(GtkCellRenderer *r, gpointer ud)
{
    (void)ud;
    end_editing_state(r);
    g_free(t_edit_orig);
    t_edit_orig = NULL;
    t_move = 0;
    gtk_widget_queue_draw(t_view);
}

/* teclas del editor: Tab y ↑ ↓ guardan y pasan a otra celda */
static gboolean on_entry_key(GtkWidget *w, GdkEventKey *ev, gpointer ud)
{
    (void)ud;
    int dk = 0, dr = 0;
    switch (ev->keyval) {
    case GDK_KEY_Tab:          dk = 1; break;
    case GDK_KEY_ISO_Left_Tab: dk = -1; break;
    case GDK_KEY_Up:           dr = -1; break;
    case GDK_KEY_Down:         dr = 1; break;
    default: return FALSE;
    }
    if (dk && (ev->state & GDK_SHIFT_MASK)) dk = -1;
    t_move = 1;
    t_move_dk = dk;
    t_move_dr = dr;
    gtk_cell_editable_editing_done(GTK_CELL_EDITABLE(w));
    gtk_cell_editable_remove_widget(GTK_CELL_EDITABLE(w));
    return TRUE;
}

/* GTK da el foco al editor después de editing-started y GtkEntry selecciona entonces todo su
 * texto: el carácter con que se empezó a escribir quedaría elegido y el siguiente lo borraría.
 * Se deja el cursor al final, sin selección, una sola vez. */
static void on_entry_first_focus(GtkWidget *w, gpointer ud)
{
    (void)ud;
    g_signal_handlers_disconnect_by_func(w, G_CALLBACK(on_entry_first_focus), NULL);
    gtk_editable_set_position(GTK_EDITABLE(w), -1);
}

static void on_editing_started(GtkCellRenderer *r, GtkCellEditable *e, gchar *path, gpointer ud)
{
    (void)r; (void)path; (void)ud;
    if (!GTK_IS_ENTRY(e)) return;
    g_signal_connect(e, "key-press-event", G_CALLBACK(on_entry_key), NULL);
    if (t_initial) {
        gtk_entry_set_text(GTK_ENTRY(e), t_initial);
        g_free(t_initial);
        t_initial = NULL;
        gtk_editable_set_position(GTK_EDITABLE(e), -1);
        g_signal_connect_after(e, "grab-focus", G_CALLBACK(on_entry_first_focus), NULL);
    } else if (t_edit_orig) {
        gtk_entry_set_text(GTK_ENTRY(e), t_edit_orig);
    }
}

/* abre el editor sobre la celda (fila, columna k); initial: texto con que empieza (NULL: la celda) */
static void begin_edit(int row, int k, const char *initial)
{
    if (!t_current[0] || row < 0 || k < 0 || k >= t_ncols || t_editing) return;
    if (!check_external()) return;
    if (row >= t_rows()) return;
    g_free(t_edit_orig);
    t_edit_orig = NULL;
    g_free(t_initial);
    t_initial = NULL;
    if (initial) {
        t_initial = g_strdup(initial);
    } else {
        int j = edit_col(k), src = j;
        char buf[1024] = "";
        calc_table_cell_exact(g.calc, t_current, row, j, buf, sizeof buf);
        if (!buf[0] && j != t_cols[k]) {
            src = t_cols[k];
            calc_table_cell_exact(g.calc, t_current, row, src, buf, sizeof buf);
        }
        if (buf[0] && calc_table_cell_is_text(g.calc, t_current, row, src) && looks_number(buf))
            t_edit_orig = g_strdup_printf("\"%s\"", buf);
        else
            t_edit_orig = g_utf8_make_valid(buf, -1);
    }
    t_cur = k;
    t_edit_row = row;
    t_edit_k = k;
    GtkTreeViewColumn *col = gtk_tree_view_get_column(GTK_TREE_VIEW(t_view), k);
    GtkCellRenderer *r = g_object_get_data(G_OBJECT(col), "renderer");
    g_object_set(r, "editable", TRUE, NULL);
    t_editing = 1;
    GtkTreePath *p = gtk_tree_path_new_from_indices(row, -1);
    gtk_widget_grab_focus(t_view);
    gtk_tree_view_scroll_to_cell(GTK_TREE_VIEW(t_view), p, col, FALSE, 0, 0);
    gtk_tree_view_set_cursor_on_cell(GTK_TREE_VIEW(t_view), p, col, r, TRUE);
    gtk_tree_path_free(p);
}

/* ---------- órdenes ---------- */

/* inserta una celda en la calculadora (los textos, entre comillas) */
static void insert_cell(int row, int k)
{
    if (!t_current[0] || row < 0 || k < 0 || k >= t_ncols) return;
    int c = t_cols[k];
    int is_text = calc_table_cell_is_text(g.calc, t_current, row, c);
    char buf[1024];
    if (is_text && !show_all()) calc_table_cell_lang(g.calc, t_current, row, c, buf, sizeof buf);
    else if (!calc_table_cell_exact(g.calc, t_current, row, c, buf, sizeof buf)) return;
    if (!buf[0]) return;
    char *text = is_text ? g_strdup_printf("\"%s\"", buf) : g_strdup(buf);
    char *v8 = g_utf8_make_valid(text, -1);
    app_insert(v8);
    g_free(v8);
    g_free(text);
}

static void clear_cell(void)
{
    int row = t_selected();
    if (row < 0 || t_cur >= t_ncols || !check_external()) return;
    int j = edit_col(t_cur);
    Undo un = { 0 };
    un.kind = U_CELL;
    un.row = row;
    un.col = j;
    un.old = cell_snapshot(row, j, &un.old_text);
    if (!un.old || !un.old[0] || !calc_table_set_cell(g.calc, t_current, row, j, "")) { undo_free(&un); return; }
    undo_push(&un);
    update_row(row);
    save_now();
}

/* abre el editor en la fila nueva cuando la lista ya la midió: justo después de rehacerla, la
 * celda se calcularía con las alturas anteriores y el editor saldría sobre otra fila */
static gboolean idle_edit_new_row(gpointer ud)
{
    int row = GPOINTER_TO_INT(ud);
    if (g.tables && row < t_rows()) begin_edit(row, 0, NULL);
    return G_SOURCE_REMOVE;
}

static void add_row(void)
{
    if (!t_current[0] || !check_external()) return;
    int sel = t_selected();
    int r = calc_table_insert_row(g.calc, t_current, sel >= 0 ? sel + 1 : -1);
    if (r < 0) return;
    Undo un = { 0 };
    un.kind = U_ADDROW;
    un.row = r;
    undo_push(&un);
    t_note[0] = 0;
    tables_refresh();
    save_now();
    t_select(r, 0);
    g_idle_add(idle_edit_new_row, GINT_TO_POINTER(r));
}

static void delete_row(void)
{
    int row = t_selected();
    if (row < 0 || !check_external()) return;
    char first[200] = "";
    if (t_ncols > 0) shown_text(row, 0, first, sizeof first);
    char *q = g_strdup_printf(T("¿Borrar la fila %d (%s)?"), row + 1, first);
    int yes = ask(q, 1);
    g_free(q);
    if (!yes) return;
    int cols = 0;
    calc_table_size(g.calc, t_current, NULL, &cols, NULL, 0);
    Undo un = { 0 };
    un.kind = U_DELROW;
    un.row = row;
    un.n = cols;
    un.vals = g_new0(char *, cols > 0 ? cols : 1);
    un.texts = g_new0(int, cols > 0 ? cols : 1);
    for (int j = 0; j < cols; j++) un.vals[j] = cell_snapshot(row, j, &un.texts[j]);
    if (!calc_table_delete_row(g.calc, t_current, row)) { undo_free(&un); return; }
    undo_push(&un);
    t_note[0] = 0;
    tables_refresh();
    save_now();
}

static void undo_last(void)
{
    if (t_nundo == 0 || !t_current[0] || t_editing) return;
    Undo u = t_undo[--t_nundo];
    int sel = u.row;
    if (u.kind == U_CELL) {
        cell_restore(u.row, u.col, u.old, u.old_text);
        update_row(u.row);
    } else if (u.kind == U_ADDROW) {
        calc_table_delete_row(g.calc, t_current, u.row);
        tables_refresh();
        sel = u.row > 0 ? u.row - 1 : 0;
    } else {
        int r = calc_table_insert_row(g.calc, t_current, u.row);
        if (r >= 0)
            for (int j = 0; j < u.n; j++) cell_restore(r, j, u.vals[j], u.texts[j]);
        tables_refresh();
    }
    undo_free(&u);
    t_note[0] = 0;
    t_select(sel, t_cur);
    save_now();
}

/* ventanita con campos de texto; vals[i] recibe lo escrito (liberar con g_free); 1 si Aceptar */
static int form_run(const char *title, const char *intro, const char *const *labels, int n, char **vals)
{
    GtkWidget *d = gtk_dialog_new_with_buttons(T(title), GTK_WINDOW(g.tables),
                                               GTK_DIALOG_MODAL | GTK_DIALOG_DESTROY_WITH_PARENT,
                                               T("Cancelar"), GTK_RESPONSE_CANCEL, T("Aceptar"), GTK_RESPONSE_OK, NULL);
    gtk_dialog_set_default_response(GTK_DIALOG(d), GTK_RESPONSE_OK);
    GtkWidget *area = gtk_dialog_get_content_area(GTK_DIALOG(d));
    gtk_container_set_border_width(GTK_CONTAINER(area), 10);
    gtk_box_set_spacing(GTK_BOX(area), 8);
    GtkWidget *lbl = gtk_label_new(T(intro));
    gtk_label_set_line_wrap(GTK_LABEL(lbl), TRUE);
    gtk_label_set_max_width_chars(GTK_LABEL(lbl), 60);
    gtk_label_set_xalign(GTK_LABEL(lbl), 0.0f);
    gtk_box_pack_start(GTK_BOX(area), lbl, FALSE, FALSE, 0);
    GtkWidget *grid = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(grid), 6);
    gtk_grid_set_column_spacing(GTK_GRID(grid), 8);
    GtkWidget *ed[4];
    for (int i = 0; i < n && i < 4; i++) {
        GtkWidget *l = gtk_label_new(T(labels[i]));
        gtk_label_set_xalign(GTK_LABEL(l), 0.0f);
        ed[i] = gtk_entry_new();
        gtk_entry_set_activates_default(GTK_ENTRY(ed[i]), TRUE);
        gtk_widget_set_hexpand(ed[i], TRUE);
        if (vals[i]) gtk_entry_set_text(GTK_ENTRY(ed[i]), vals[i]);
        gtk_grid_attach(GTK_GRID(grid), l, 0, i, 1, 1);
        gtk_grid_attach(GTK_GRID(grid), ed[i], 1, i, 1, 1);
    }
    gtk_box_pack_start(GTK_BOX(area), grid, FALSE, FALSE, 0);
    gtk_widget_show_all(d);
    int ok = gtk_dialog_run(GTK_DIALOG(d)) == GTK_RESPONSE_OK;
    for (int i = 0; i < n && i < 4; i++) {
        g_free(vals[i]);
        vals[i] = g_strstrip(g_strdup(gtk_entry_get_text(GTK_ENTRY(ed[i]))));
    }
    gtk_widget_destroy(d);
    return ok;
}

static void show_error(const char *err)
{
    app_message(g.tables, GTK_MESSAGE_WARNING, T("Tablas"), err[0] ? err : "?");
}

static void add_column(void)
{
    if (!t_current[0] || !check_external()) return;
    static const char *const labels[] = { "Nombre (encabezado):", "Título en español:", "Título en inglés:" };
    char *vals[3] = { NULL, NULL, NULL };
    for (;;) {
        if (!form_run("Agregar columna", "La columna se agrega al final de la tabla, vacía. Los títulos son opcionales: se ven en lugar del nombre según el idioma.",
                      labels, 3, vals)) break;
        char err[512] = "";
        int j = calc_table_add_column(g.calc, t_current, vals[0], err, sizeof err);
        if (j < 0) { show_error(err); continue; }
        save_now();
        if ((vals[1][0] || vals[2][0]) && !calc_table_set_title(g.calc, t_current, vals[0], vals[1], vals[2], err, sizeof err))
            show_error(err);
        undo_clear();
        tables_load();
        for (int k = 0; k < t_ncols; k++) if (t_cols[k] == j) t_cur = k;
        break;
    }
    for (int i = 0; i < 3; i++) g_free(vals[i]);
}

static void new_table(void)
{
    static const char *const labels[] = { "Nombre del archivo:", "Columnas:", "Título en español:", "Título en inglés:" };
    char *vals[4] = { NULL, NULL, NULL, NULL };
    for (;;) {
        if (!form_run("Nueva tabla", "Se crea el archivo nombre.csv en la carpeta de datos. Escriba las columnas separadas por comas (p. ej. nombre, precio, cantidad).",
                      labels, 4, vals)) break;
        char err[512] = "";
        if (!calc_table_create(g.calc, vals[0], vals[1], err, sizeof err)) { show_error(err); continue; }
        if ((vals[2][0] || vals[3][0]) && !calc_table_set_title(g.calc, vals[0], NULL, vals[2], vals[3], err, sizeof err))
            show_error(err);
        g_strlcpy(t_current, vals[0], sizeof t_current);
        undo_clear();
        t_note[0] = 0;
        tables_fill_combo();
        tables_load();
        add_row();
        break;
    }
    for (int i = 0; i < 4; i++) g_free(vals[i]);
}

/* ---------- señales ---------- */

static void on_show_all(GtkToggleButton *b, gpointer ud)
{
    (void)b; (void)ud;
    tables_load();
}

static void on_table_changed(GtkComboBox *c, gpointer ud)
{
    (void)c; (void)ud;
    if (!t_filling) tables_load();
}

/* Actualizar: vuelve a leer los archivos .csv */
static void on_reload(GtkButton *b, gpointer ud)
{
    (void)b; (void)ud;
    if (t_current[0] && calc_table_dirty(g.calc, t_current) &&
        !ask(T("Hay cambios sin guardar en esta tabla. ¿Descartarlos y volver a leer los archivos?"), 1)) return;
    if (t_current[0]) calc_table_forget(g.calc, t_current);
    calc_reload_tables(g.calc);
    undo_clear();
    t_note[0] = 0;
    tables_fill_combo();
    tables_load();
    tables_data_changed();
}

/* Abrir archivo: abre el .csv con el programa asociado (hoja de cálculo, editor...) */
static void on_open_file(GtkButton *b, gpointer ud)
{
    (void)b; (void)ud;
    if (!t_current[0]) return;
    char *file = g_strconcat(t_current, ".csv", NULL);
    char *path = g_build_filename(g.data_dir, file, NULL);
    GError *err = NULL;
    char *uri = g_filename_to_uri(path, NULL, &err);
    if (!uri || !gtk_show_uri_on_window(GTK_WINDOW(g.tables), uri, GDK_CURRENT_TIME, &err))
        app_message(g.tables, GTK_MESSAGE_WARNING, T("No se pudo abrir el archivo."), err ? err->message : path);
    if (err) g_error_free(err);
    g_free(uri);
    g_free(path);
    g_free(file);
}

static void on_t_insert(GtkButton *b, gpointer ud)  { (void)b; (void)ud; insert_cell(t_selected(), t_cur); }
static void on_edit(GtkButton *b, gpointer ud)      { (void)b; (void)ud; begin_edit(t_selected() >= 0 ? t_selected() : 0, t_cur, NULL); }
static void on_add_row(GtkButton *b, gpointer ud)   { (void)b; (void)ud; add_row(); }
static void on_del_row(GtkButton *b, gpointer ud)   { (void)b; (void)ud; delete_row(); }
static void on_add_col(GtkButton *b, gpointer ud)   { (void)b; (void)ud; add_column(); }
static void on_new_table(GtkButton *b, gpointer ud) { (void)b; (void)ud; new_table(); }
static void on_undo(GtkButton *b, gpointer ud)      { (void)b; (void)ud; undo_last(); }
static void on_save(GtkButton *b, gpointer ud)      { (void)b; (void)ud; save_now(); }

/* doble clic: edita la celda; Enter: la inserta en la calculadora */
static void on_cell_activated(GtkTreeView *v, GtkTreePath *path, GtkTreeViewColumn *col, gpointer ud)
{
    (void)v; (void)ud;
    if (!t_current[0]) return;
    int row = gtk_tree_path_get_indices(path)[0];
    int k = col ? GPOINTER_TO_INT(g_object_get_data(G_OBJECT(col), "indice")) : t_cur;
    /* con el ratón sólo se activa con doble clic; GTK lo hace en la segunda pulsación
     * (GDK_BUTTON_PRESS, no GDK_2BUTTON_PRESS), así que basta con ver que no es una tecla */
    GdkEvent *ev = gtk_get_current_event();
    int mouse = ev && (ev->type == GDK_BUTTON_PRESS || ev->type == GDK_2BUTTON_PRESS || ev->type == GDK_BUTTON_RELEASE);
    if (ev) gdk_event_free(ev);
    if (mouse) begin_edit(row, k, NULL);
    else insert_cell(row, t_cur);
}

/* el cursor se movió (clic): recuerda la columna elegida */
static void on_cursor_changed(GtkTreeView *v, gpointer ud)
{
    (void)ud;
    GtkTreeViewColumn *col = NULL;
    gtk_tree_view_get_cursor(v, NULL, &col);
    if (col) t_cur = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(col), "indice"));
    gtk_widget_queue_draw(GTK_WIDGET(v));
    update_buttons();
}

/* teclas de la lista: ← → columna, F2 editar, Supr vaciar, Ctrl+Z, Ctrl+S, escribir edita */
static gboolean on_view_key(GtkWidget *w, GdkEventKey *ev, gpointer ud)
{
    (void)w; (void)ud;
    if (t_editing) return FALSE;
    int ctrl = (ev->state & GDK_CONTROL_MASK) != 0;
    int row = t_selected();
    switch (ev->keyval) {
    case GDK_KEY_Left: case GDK_KEY_Right:
        if (t_ncols > 0) {
            int k = t_cur + (ev->keyval == GDK_KEY_Left ? -1 : 1);
            if (k < 0) k = 0;
            if (k >= t_ncols) k = t_ncols - 1;
            if (row >= 0) t_select(row, k);
            else t_cur = k;
        }
        return TRUE;
    case GDK_KEY_F2:     begin_edit(row, t_cur, NULL); return TRUE;
    case GDK_KEY_Delete: clear_cell(); return TRUE;
    }
    if (ctrl && (ev->keyval == GDK_KEY_z || ev->keyval == GDK_KEY_Z)) { undo_last(); return TRUE; }
    if (ctrl && (ev->keyval == GDK_KEY_s || ev->keyval == GDK_KEY_S)) { save_now(); return TRUE; }
    gunichar ch = gdk_keyval_to_unicode(ev->keyval);
    if (!ctrl && !(ev->state & GDK_MOD1_MASK) && ch >= 32 && ch != 127 && row >= 0) {
        char s[8] = { 0 };
        g_unichar_to_utf8(ch, s);
        begin_edit(row, t_cur, s);
        return TRUE;
    }
    return FALSE;
}

/* al volver a la ventana: ¿cambió el archivo en otro programa? */
static gboolean idle_check(gpointer ud)
{
    (void)ud;
    static int busy;
    if (g.tables && !busy && !t_editing) { busy = 1; check_external(); busy = 0; }
    return G_SOURCE_REMOVE;
}

static gboolean on_focus_in(GtkWidget *w, GdkEvent *ev, gpointer ud)
{
    (void)w; (void)ev; (void)ud;
    g_idle_add(idle_check, NULL);
    return FALSE;
}

/* al cerrar: si quedó algo sin guardar, otro intento y, si falla, se pregunta */
static gboolean on_tables_delete(GtkWidget *w, GdkEvent *ev, gpointer ud)
{
    (void)w; (void)ev; (void)ud;
    if (t_current[0] && calc_table_dirty(g.calc, t_current)) {
        char err[600];
        if (!calc_table_save_one(g.calc, t_current, err, sizeof err) &&
            !ask(T("La tabla tiene cambios que no se pudieron guardar (¿está abierta en Excel?). Se volverá a intentar al salir de AmazingCalc.\n\n¿Cerrar la ventana de todos modos?"), 1))
            return TRUE;
    }
    return FALSE;
}

static void on_tables_destroy(GtkWidget *w, gpointer ud)
{
    (void)w; (void)ud;
    undo_clear();
    t_view = NULL;
    t_editing = 0;
    t_undo_btn = t_save_btn = NULL;
}

/* abre el visor de tablas (o lo trae al frente) */
void tables_show(void)
{
    if (g.tables) {
        gtk_window_present(GTK_WINDOW(g.tables));
        return;
    }
    GtkWidget *win = make_window("Tablas — AmazingCalc", 900, 560, &g.tables);
    g_signal_connect(win, "delete-event", G_CALLBACK(on_tables_delete), NULL);
    g_signal_connect(win, "destroy", G_CALLBACK(on_tables_destroy), NULL);
    g_signal_connect(win, "focus-in-event", G_CALLBACK(on_focus_in), NULL);
    GtkWidget *vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
    gtk_container_set_border_width(GTK_CONTAINER(vbox), 8);
    gtk_container_add(GTK_CONTAINER(win), vbox);

    GtkWidget *bar = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    GtkWidget *lbl = gtk_label_new(NULL);
    tr_widget(lbl, "&Tabla:");
    gtk_box_pack_start(GTK_BOX(bar), lbl, FALSE, FALSE, 0);
    t_combo = gtk_combo_box_text_new();
    gtk_widget_set_size_request(t_combo, 200, -1);
    gtk_label_set_mnemonic_widget(GTK_LABEL(lbl), t_combo);
    g_signal_connect(t_combo, "changed", G_CALLBACK(on_table_changed), NULL);
    gtk_box_pack_start(GTK_BOX(bar), t_combo, FALSE, FALSE, 0);
    button(bar, "&Actualizar", G_CALLBACK(on_reload));
    button(bar, "Abrir &archivo...", G_CALLBACK(on_open_file));
    t_all = gtk_check_button_new();
    tr_widget(t_all, "&Mostrar todas las columnas");
    g_signal_connect(t_all, "toggled", G_CALLBACK(on_show_all), NULL);
    gtk_box_pack_start(GTK_BOX(bar), t_all, FALSE, FALSE, 8);
    gtk_box_pack_start(GTK_BOX(vbox), bar, FALSE, FALSE, 0);

    GtkWidget *bar2 = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4);
    button(bar2, "&Insertar", G_CALLBACK(on_t_insert));
    gtk_box_pack_start(GTK_BOX(bar2), gtk_separator_new(GTK_ORIENTATION_VERTICAL), FALSE, FALSE, 4);
    button(bar2, "&Editar", G_CALLBACK(on_edit));
    button(bar2, "Agregar &fila", G_CALLBACK(on_add_row));
    button(bar2, "&Borrar fila", G_CALLBACK(on_del_row));
    button(bar2, "Agregar &columna...", G_CALLBACK(on_add_col));
    button(bar2, "&Nueva tabla...", G_CALLBACK(on_new_table));
    gtk_box_pack_start(GTK_BOX(bar2), gtk_separator_new(GTK_ORIENTATION_VERTICAL), FALSE, FALSE, 4);
    t_undo_btn = button(bar2, "&Deshacer", G_CALLBACK(on_undo));
    t_save_btn = button(bar2, "&Guardar", G_CALLBACK(on_save));
    gtk_box_pack_start(GTK_BOX(vbox), bar2, FALSE, FALSE, 0);

    t_info = gtk_label_new("");
    gtk_label_set_xalign(GTK_LABEL(t_info), 0.0f);
    gtk_label_set_ellipsize(GTK_LABEL(t_info), PANGO_ELLIPSIZE_END);
    gtk_box_pack_start(GTK_BOX(vbox), t_info, FALSE, FALSE, 0);

    t_view = make_tree(&t_scroll);
    g_signal_connect(t_view, "row-activated", G_CALLBACK(on_cell_activated), NULL);
    g_signal_connect(t_view, "cursor-changed", G_CALLBACK(on_cursor_changed), NULL);
    g_signal_connect(t_view, "key-press-event", G_CALLBACK(on_view_key), NULL);
    gtk_box_pack_start(GTK_BOX(vbox), t_scroll, TRUE, TRUE, 0);

    tables_fill_combo();
    tables_load();
    gtk_widget_show_all(win);
}

/* abre el visor de tablas mostrando la tabla name (p. ej. "particulas") */
void tables_show_named(const char *name)
{
    g_strlcpy(t_current, name, sizeof t_current);
    if (!g.tables) { tables_show(); return; }
    tables_fill_combo();   /* elige t_current; el cambio de la lista la carga */
    tables_load();
    tables_show();
}

/* ======================================================================
 * Visor de memoria y funciones
 * ====================================================================== */

/* columnas del modelo: nombre, tipo (variable o función, traducido) y valor o definición */
enum { M_NAME, M_KIND, M_VALUE, M_NCOLS };

static GtkWidget *m_view;        /* la lista */
static GtkListStore *m_store;    /* sus datos */

/* calc_each_var llama a esta función por cada variable */

static void add_var(const char *name, const char *value, void *ud)
{
    (void)ud;
    GtkTreeIter it;
    char *v = g_utf8_make_valid(value, -1);
    gtk_list_store_append(m_store, &it);
    gtk_list_store_set(m_store, &it, M_NAME, name, M_KIND, T("variable"), M_VALUE, v, -1);
    g_free(v);
}

/* calc_each_func llama a esta función por cada función: sig = "f(x, y) = ..." */
static void add_fn(const char *sig, void *ud)
{
    (void)ud;
    GtkTreeIter it;
    char *name = g_strndup(sig, strcspn(sig, "("));
    gtk_list_store_append(m_store, &it);
    gtk_list_store_set(m_store, &it, M_NAME, name, M_KIND, T("función"), M_VALUE, sig, -1);
    g_free(name);
}

/* vuelve a llenar la lista (tras ejecutar código o cambiar de idioma) */
void memory_refresh(void)
{
    if (!g.memory) return;
    gtk_list_store_clear(m_store);
    calc_each_var(g.calc, add_var, NULL);
    calc_each_func(g.calc, add_fn, NULL);
    gtk_tree_view_columns_autosize(GTK_TREE_VIEW(m_view));
}

/* nombre y tipo de la fila seleccionada (liberar con g_free); 0 si no hay selección */
static int selected(char **name, char **kind)
{
    GtkTreeModel *m;
    GtkTreeIter it;
    if (!gtk_tree_selection_get_selected(gtk_tree_view_get_selection(GTK_TREE_VIEW(m_view)), &m, &it)) return 0;
    gtk_tree_model_get(m, &it, M_NAME, name, M_KIND, kind, -1);
    return 1;
}

/* inserta el nombre elegido en la calculadora; las funciones con "(" */
static void memory_insert(void)
{
    char *name, *kind;
    if (!selected(&name, &kind)) return;
    char *text = strcmp(kind, T("función")) == 0 ? g_strconcat(name, "(", NULL) : g_strdup(name);
    app_insert(text);
    g_free(text);
    g_free(name);
    g_free(kind);
}

/* borra la variable o función elegida, tras preguntar */
static void memory_delete(void)
{
    char *name, *kind;
    if (!selected(&name, &kind)) return;
    char *question = g_strdup_printf(T("¿Olvidar \"%s\"?"), name);
    GtkWidget *d = gtk_message_dialog_new(GTK_WINDOW(g.memory), GTK_DIALOG_MODAL, GTK_MESSAGE_QUESTION,
                                          GTK_BUTTONS_YES_NO, "%s", question);
    g_free(question);
    gtk_window_set_title(GTK_WINDOW(d), T("Memoria"));
    if (gtk_dialog_run(GTK_DIALOG(d)) == GTK_RESPONSE_YES) {
        calc_delete(g.calc, name);
        memory_refresh();
    }
    gtk_widget_destroy(d);
    g_free(name);
    g_free(kind);
}

static void on_insert(GtkButton *b, gpointer ud) { (void)b; (void)ud; memory_insert(); }
static void on_delete(GtkButton *b, gpointer ud) { (void)b; (void)ud; memory_delete(); }

/* doble clic o Enter en una fila: inserta el nombre */
static void on_memory_activated(GtkTreeView *v, GtkTreePath *p, GtkTreeViewColumn *c, gpointer ud)
{
    (void)v; (void)p; (void)c; (void)ud;
    memory_insert();
}

/* Supr olvida la variable o función elegida */
static gboolean on_memory_key(GtkWidget *w, GdkEventKey *ev, gpointer ud)
{
    (void)w; (void)ud;
    if (ev->keyval == GDK_KEY_Delete || ev->keyval == GDK_KEY_KP_Delete) { memory_delete(); return TRUE; }
    return FALSE;
}

/* abre el visor de memoria y funciones (o lo trae al frente) */
void memory_show(void)
{
    if (g.memory) {
        gtk_window_present(GTK_WINDOW(g.memory));
        memory_refresh();
        return;
    }
    GtkWidget *win = make_window("Memoria y funciones — AmazingCalc", 560, 420, &g.memory);
    GtkWidget *vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
    gtk_container_set_border_width(GTK_CONTAINER(vbox), 8);
    gtk_container_add(GTK_CONTAINER(win), vbox);

    GtkWidget *bar = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    button(bar, "&Insertar", G_CALLBACK(on_insert));
    button(bar, "&Olvidar", G_CALLBACK(on_delete));
    GtkWidget *info = gtk_label_new(NULL);
    tr_widget(info, "Se guardan al salir y se cargan al iniciar.");
    gtk_label_set_ellipsize(GTK_LABEL(info), PANGO_ELLIPSIZE_END);
    gtk_label_set_xalign(GTK_LABEL(info), 0.0f);
    gtk_widget_set_margin_start(info, 6);
    gtk_box_pack_start(GTK_BOX(bar), info, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(vbox), bar, FALSE, FALSE, 0);

    GtkWidget *scroll;
    m_view = make_tree(&scroll);
    m_store = gtk_list_store_new(M_NCOLS, G_TYPE_STRING, G_TYPE_STRING, G_TYPE_STRING);
    gtk_tree_view_set_model(GTK_TREE_VIEW(m_view), GTK_TREE_MODEL(m_store));
    g_object_unref(m_store);   /* la vista conserva su referencia */
    add_text_column(m_view, "Nombre", M_NAME, 0, 1);
    add_text_column(m_view, "Tipo", M_KIND, 0, 1);
    add_text_column(m_view, "Valor / definición", M_VALUE, 0, 1);
    g_signal_connect(m_view, "row-activated", G_CALLBACK(on_memory_activated), NULL);
    g_signal_connect(m_view, "key-press-event", G_CALLBACK(on_memory_key), NULL);
    gtk_box_pack_start(GTK_BOX(vbox), scroll, TRUE, TRUE, 0);

    memory_refresh();
    gtk_widget_show_all(win);
}
