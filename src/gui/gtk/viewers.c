/* viewers.c — dos ventanas de consulta de la interfaz GTK:
 *  - Tablas: muestra y edita las tablas de la base de datos amazingcalc.db (ver más abajo).
 *  - Memoria y funciones: variables y funciones definidas; Insertar u Olvidar (Supr). */
#include "gui.h"
#include "tablavista.h"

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
 * Arriba se busca en toda la tabla (o en una columna) mientras se escribe; un clic en el título de
 * una columna ordena por ella (otro clic, al revés; el tercero vuelve al orden guardado). La lista
 * muestra las filas de la vista (tablavista.c): la fila n de la lista es la fila t_vw.map[n] de
 * la tabla. Se pueden elegir varias filas (Mayús o Ctrl) para borrarlas, copiarlas (Ctrl+C, con
 * tabuladores, como Excel) o restaurarlas; Ctrl+V pega desde la celda elegida. El botón Más (o el
 * clic derecho) tiene las demás órdenes de filas, columnas y tablas.
 *
 * Se elige una celda con el ratón o con las flechas (← → cambian de columna). F2, doble clic o
 * empezar a escribir la editan en el sitio: Enter guarda, Esc cancela, Tab pasa a la columna
 * siguiente y ↑ ↓ a la fila de arriba o de abajo. Enter fuera del editor (o el botón Insertar)
 * escribe la celda en la calculadora. Cada cambio se guarda en la base al momento; si no se
 * puede (otro programa la tiene ocupada), queda pendiente y Guardar lo reintenta. Si la tabla
 * cambió fuera de esta ventana (otro AmazingCalc abierto), se vuelve a leer antes de editar.
 *
 * Tablas bilingües: con la interfaz en inglés se edita la gemela _en de la columna (la que se
 * ve); con "Mostrar todas las columnas", cada columna tal cual.
 * ====================================================================== */

#define MAX_UNDO 2000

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
static GtkWidget *t_undo_btn, *t_redo_btn, *t_save_btn, *t_more_btn;
static GtkWidget *t_search, *t_fcol;   /* Buscar: [...] en: [columna] */
static TView t_vw;               /* filas que se ven y en qué orden */
static int t_factory;            /* 1 si la tabla mostrada es de fábrica */
static char t_shown[256];        /* tabla que muestra la lista (t_current puede tener ya la siguiente) */

/* edición en curso */
static int t_editing, t_edit_row, t_edit_k;
static char *t_edit_orig;        /* texto con que empezó el editor (NULL: lo escrito cuenta como cambio) */
static char *t_initial;          /* texto con que debe empezar el próximo editor (lo tecleado) */
static int t_move_dk, t_move_dr, t_move;   /* adónde pasar al terminar (Tab, ↑, ↓) */

/* deshacer y rehacer: cada paso guarda lo que lo vuelve atrás. Los pasos de una misma orden
 * (borrar varias filas, pegar) van juntos: chain = 1 en todos menos el primero */
enum { U_CELL, U_ADDROW, U_DELROW };
typedef struct {
    int    kind, row, col;   /* row, col: fila y columna de la tabla */
    int    chain;            /* 1: se deshace junto con el paso anterior */
    char  *old;  int old_text;
    char **vals; int *texts; int n;
} Undo;
static Undo t_undo[MAX_UNDO], t_redo[MAX_UNDO];
static int  t_nundo, t_nredo;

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

static void redo_clear(void)
{
    for (int i = 0; i < t_nredo; i++) undo_free(&t_redo[i]);
    t_nredo = 0;
}

static void undo_clear(void)
{
    for (int i = 0; i < t_nundo; i++) undo_free(&t_undo[i]);
    t_nundo = 0;
    redo_clear();
}

static void stack_push(Undo *st, int *n, const Undo *u)
{
    if (*n == MAX_UNDO) {
        undo_free(&st[0]);
        memmove(&st[0], &st[1], (MAX_UNDO - 1) * sizeof st[0]);
        (*n)--;
    }
    st[(*n)++] = *u;
}

/* un cambio nuevo: se puede deshacer y ya no hay nada que rehacer */
static void undo_push(const Undo *u)
{
    stack_push(t_undo, &t_nundo, u);
    redo_clear();
}

/* fila de la tabla que muestra la fila v de la lista (-1 si no hay) */
static int R(int v)
{
    return v >= 0 && v < t_vw.n ? t_vw.map[v] : -1;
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

/* columna de la tabla que se edita desde la columna k: la que tiene el texto en el idioma de la
 * interfaz (en español la gemela X_es); con todas las columnas a la vista, la misma */
static int edit_col(int k)
{
    int j = t_cols[k];
    return show_all() ? j : calc_table_lang_col(g.calc, t_current, j);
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

/* filas de la tabla elegidas en la lista, en el orden en que se ven (liberar con g_free) */
static int *t_selected_rows(int *n)
{
    *n = 0;
    if (!t_view) return NULL;
    GtkTreeSelection *s = gtk_tree_view_get_selection(GTK_TREE_VIEW(t_view));
    GList *paths = gtk_tree_selection_get_selected_rows(s, NULL);
    int cnt = (int)g_list_length(paths);
    int *rows = g_new(int, cnt > 0 ? cnt : 1);
    for (GList *l = paths; l; l = l->next) {
        int r = R(gtk_tree_path_get_indices(l->data)[0]);
        if (r >= 0) rows[(*n)++] = r;
    }
    g_list_free_full(paths, (GDestroyNotify)gtk_tree_path_free);
    return rows;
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
    if (t_redo_btn) gtk_widget_set_sensitive(t_redo_btn, t_current[0] && t_nredo > 0);
    if (t_save_btn) gtk_widget_set_sensitive(t_save_btn, t_current[0] && calc_table_dirty(g.calc, t_current));
}

static void update_info(void)
{
    if (!t_current[0] || !t_info) return;
    int rows = 0;
    calc_table_size(g.calc, t_current, &rows, NULL, NULL, 0);
    GString *s = g_string_new(NULL);
    if (t_vw.n != rows) g_string_printf(s, T("se ven %d de %d filas · %d columnas"), t_vw.n, rows, t_ncols);
    else g_string_printf(s, T("%d filas · %d columnas"), rows, t_ncols);
    g_string_append_printf(s, " · %s · %s", t_factory ? T("tabla de fábrica") : T("tabla propia"),
                           T("F2 o doble clic: editar · Enter: insertar en la calculadora"));
    if (calc_table_dirty(g.calc, t_current)) g_string_append_printf(s, " · %s", T("hay cambios sin guardar"));
    if (t_note[0]) g_string_append_printf(s, " · %s", t_note);
    gtk_label_set_text(GTK_LABEL(t_info), s->str);
    g_string_free(s, TRUE);
    update_buttons();
}

/* texto que se ve en la celda (fila de la tabla, columna k de la lista) */
static void shown_text(int row, int k, char *buf, size_t sz)
{
    buf[0] = 0;
    if (row < 0 || k < 0 || k >= t_ncols) return;
    if (show_all()) calc_table_cell_plain(g.calc, t_current, row, t_cols[k], buf, sz);
    else calc_table_cell_lang(g.calc, t_current, row, t_cols[k], buf, sz);
}

/* vuelve a escribir la fila v de la lista desde la tabla */
static void update_row(int v)
{
    GtkTreeModel *m = gtk_tree_view_get_model(GTK_TREE_VIEW(t_view));
    GtkTreeIter it;
    if (!m || !gtk_tree_model_iter_nth_child(m, &it, NULL, v)) return;
    char buf[1024];
    for (int k = 0; k < t_ncols; k++) {
        shown_text(R(v), k, buf, sizeof buf);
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
                                          GTK_MESSAGE_QUESTION, GTK_BUTTONS_NONE, "%s", text);
    app_yes_no_buttons(d);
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
        char *msg = g_strdup_printf(T("%s\n\nSi otro programa está usando la base de datos, ciérrelo y pulse Guardar. Los cambios se conservan mientras AmazingCalc siga abierto."), err);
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
                                              T("La tabla cambió fuera de esta ventana (por ejemplo, la guardó otro AmazingCalc abierto) y aquí hay cambios sin guardar.\n\n¿Volver a leer la tabla? Se pierden los cambios hechos aquí."));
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
    g_strlcpy(t_note, T("se volvió a leer porque la tabla cambió fuera de esta ventana"), sizeof t_note);
    update_info();
    tables_data_changed();
    return 0;
}

/* ---------- llenar la lista ---------- */

/* llena la lista con las tablas de la base de datos: se ve el título de cada tabla en el idioma
 * de la interfaz y su id es el nombre de la tabla */
static void tables_fill_combo(void)
{
    t_filling = 1;
    gtk_combo_box_text_remove_all(GTK_COMBO_BOX_TEXT(t_combo));
    GPtrArray *names = g_ptr_array_new_with_free_func(g_free);
    static char list[256][128];
    int nl = calc_table_list(g.calc, list, 256);
    for (int i = 0; i < nl && i < 256; i++)
        if (g_utf8_validate(list[i], -1, NULL)) g_ptr_array_add(names, g_strdup(list[i]));
    const char *want = t_current[0] ? t_current : "elements";
    int sel = names->len ? 0 : -1;
    for (guint i = 0; i < names->len; i++) {
        const char *n = g_ptr_array_index(names, i);
        char title[256];
        int nrows = 0;
        if (!calc_table_title(g.calc, n, -1, title, sizeof title)) g_strlcpy(title, n, sizeof title);
        calc_table_size(g.calc, n, &nrows, NULL, NULL, 0);
        char *item = g_strdup_printf("%s  (%d)", title, nrows);
        gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(t_combo), n, item);
        g_free(item);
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

static void on_col_clicked(GtkTreeViewColumn *col, gpointer ud);

/* columna de texto editable (sólo mientras se edita: ver begin_edit); un clic en su título ordena */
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
    gtk_tree_view_column_set_clickable(col, TRUE);
    g_signal_connect(col, "clicked", G_CALLBACK(on_col_clicked), GINT_TO_POINTER(k));
    if (right) gtk_tree_view_column_set_alignment(col, 1.0f);
    g_object_set_data(G_OBJECT(col), "indice", GINT_TO_POINTER(k));
    g_object_set_data(G_OBJECT(col), "renderer", r);
    gtk_tree_view_append_column(GTK_TREE_VIEW(t_view), col);
}

/* flecha del orden en el título de las columnas */
static void sort_arrows(void)
{
    for (int k = 0; k < t_ncols; k++) {
        GtkTreeViewColumn *col = gtk_tree_view_get_column(GTK_TREE_VIEW(t_view), k);
        if (!col) continue;
        int on = t_cols[k] == t_vw.sort_col;
        gtk_tree_view_column_set_sort_indicator(col, on);
        if (on) gtk_tree_view_column_set_sort_order(col, t_vw.sort_desc ? GTK_SORT_DESCENDING : GTK_SORT_ASCENDING);
    }
}

/* vuelve a armar la vista (búsqueda, filtro y orden) y la lista, conservando la fila elegida si
 * se ve */
static void view_rebuild(void)
{
    if (!t_view || t_ncols <= 0) return;
    int keep_row = R(t_selected()), cur = t_cur;
    int fsel = gtk_combo_box_get_active(GTK_COMBO_BOX(t_fcol));
    tv_build(&t_vw, g.calc, t_current, t_cols, t_ncols, fsel > 0 ? fsel - 1 : -1, gtk_entry_get_text(GTK_ENTRY(t_search)));
    GType *types = g_new(GType, t_ncols);
    for (int k = 0; k < t_ncols; k++) types[k] = G_TYPE_STRING;
    GtkListStore *store = gtk_list_store_newv(t_ncols, types);
    g_free(types);
    char buf[1024];
    for (int v = 0; v < t_vw.n; v++) {
        GtkTreeIter it;
        gtk_list_store_append(store, &it);
        for (int k = 0; k < t_ncols; k++) {
            shown_text(t_vw.map[v], k, buf, sizeof buf);
            char *s = g_utf8_make_valid(buf, -1);
            gtk_list_store_set(store, &it, k, s, -1);
            g_free(s);
        }
    }
    gtk_tree_view_set_model(GTK_TREE_VIEW(t_view), GTK_TREE_MODEL(store));
    g_object_unref(store);
    int v = keep_row >= 0 ? tv_view_of(&t_vw, keep_row) : -1;
    if (v >= 0) t_select(v, cur < t_ncols ? cur : 0);
    sort_arrows();
    update_info();
}

/* muestra la tabla elegida en la lista */
static void tables_load(void)
{
    int fprev = t_fcol ? gtk_combo_box_get_active(GTK_COMBO_BOX(t_fcol)) : 0;   /* columna de "en:" antes de recargar */
    int old_fcol = fprev > 0 && fprev - 1 < t_ncols ? t_cols[fprev - 1] : -1;
    GList *cols = gtk_tree_view_get_columns(GTK_TREE_VIEW(t_view));
    for (GList *l = cols; l; l = l->next) gtk_tree_view_remove_column(GTK_TREE_VIEW(t_view), l->data);
    g_list_free(cols);
    gtk_tree_view_set_model(GTK_TREE_VIEW(t_view), NULL);
    t_ncols = 0;
    t_vw.n = 0;

    const char *name = gtk_combo_box_get_active_id(GTK_COMBO_BOX(t_combo));
    if (!name) {
        gtk_label_set_text(GTK_LABEL(t_info), T("No hay tablas en la carpeta de datos."));
        t_current[0] = 0;
        update_buttons();
        return;
    }
    int same = strcmp(t_shown, name) == 0;
    g_strlcpy(t_shown, name, sizeof t_shown);
    if (!same) {   /* otra tabla: sin búsqueda, orden ni filtro */
        undo_clear();
        t_cur = 0;
        t_note[0] = 0;
        tv_init(&t_vw);
        old_fcol = -1;
        t_filling = 1;
        gtk_entry_set_text(GTK_ENTRY(t_search), "");
        t_filling = 0;
    }
    t_vw.keep = -1;
    g_strlcpy(t_current, name, sizeof t_current);
    t_factory = calc_table_is_factory(g.calc, t_current);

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
    if (t_vw.sort_col >= ncols) t_vw.sort_col = -1;
    char buf[1024];
    t_filling = 1;
    gtk_combo_box_text_remove_all(GTK_COMBO_BOX_TEXT(t_fcol));
    gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(t_fcol), T("todas las columnas"));
    int fsel = 0;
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
        gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(t_fcol), h);
        g_free(h);
        if (j == old_fcol) fsel = k + 1;
    }
    gtk_combo_box_set_active(GTK_COMBO_BOX(t_fcol), fsel);
    t_filling = 0;
    view_rebuild();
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
    int sel = R(t_selected()), cur = t_cur;
    tables_fill_combo();   /* los títulos de las tablas cambian con el idioma */
    tables_load();
    int v = sel >= 0 ? tv_view_of(&t_vw, sel) : -1;
    if (v >= 0) t_select(v, cur < t_ncols ? cur : 0);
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
    int j = edit_col(k), force_text = 0, r = R(row);
    if (r < 0) { g_free(u); return 0; }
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
    un.row = r;
    un.col = j;
    un.old = cell_snapshot(r, j, &un.old_text);
    char num[128];
    if (!force_text && tv_number(s, num, sizeof num)) s = num;   /* "2,5" se guarda como 2.5 */
    int ok = force_text && *s ? calc_table_set_text(g.calc, t_current, r, j, s)
                              : calc_table_set_cell(g.calc, t_current, r, j, s);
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
        int j = edit_col(k), src = j, r = R(row);
        char buf[1024] = "";
        calc_table_cell_exact(g.calc, t_current, r, j, buf, sizeof buf);
        if (!buf[0] && j != t_cols[k]) {
            src = t_cols[k];
            calc_table_cell_exact(g.calc, t_current, r, src, buf, sizeof buf);
        }
        if (buf[0] && calc_table_cell_is_text(g.calc, t_current, r, src) && looks_number(buf))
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
static void insert_cell(int v, int k)
{
    int row = R(v);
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
    int v = t_selected(), row = R(v);
    if (row < 0 || t_cur >= t_ncols || !check_external()) return;
    int j = edit_col(t_cur);
    Undo un = { 0 };
    un.kind = U_CELL;
    un.row = row;
    un.col = j;
    un.old = cell_snapshot(row, j, &un.old_text);
    if (!un.old || !un.old[0] || !calc_table_set_cell(g.calc, t_current, row, j, "")) { undo_free(&un); return; }
    undo_push(&un);
    update_row(v);
    save_now();
}

/* abre el editor en la fila nueva cuando la lista ya la midió: justo después de rehacerla, la
 * celda se calcularía con las alturas anteriores y el editor saldría sobre otra fila */
static gboolean idle_edit_new_row(gpointer ud)
{
    int v = GPOINTER_TO_INT(ud);
    if (g.tables && v < t_rows()) begin_edit(v, t_cur < t_ncols ? t_cur : 0, NULL);
    return G_SOURCE_REMOVE;
}

/* muestra la fila row de la tabla (aunque no coincida con la búsqueda), la elige y la edita */
static void show_new_row(int row, int edit)
{
    t_vw.keep = row;
    view_rebuild();
    int v = tv_view_of(&t_vw, row);
    if (v < 0) return;
    t_select(v, t_cur < t_ncols ? t_cur : 0);
    if (edit) g_idle_add(idle_edit_new_row, GINT_TO_POINTER(v));
}

/* agrega una fila: vacía debajo de la elegida (o al final), vacía arriba de ella (above) o una
 * copia de ella debajo (copy) */
static void add_row_ex(int above, int copy)
{
    if (!t_current[0] || t_editing || !check_external()) return;
    int sel = R(t_selected());
    if (copy && sel < 0) return;
    int r = calc_table_insert_row(g.calc, t_current, sel < 0 ? -1 : above ? sel : sel + 1);
    if (r < 0) return;
    if (copy) {
        int cols = 0;
        calc_table_size(g.calc, t_current, NULL, &cols, NULL, 0);
        int src = sel >= r ? sel + 1 : sel;
        for (int j = 0; j < cols; j++) {
            int is_text;
            char *s = cell_snapshot(src, j, &is_text);
            cell_restore(r, j, s, is_text);
            g_free(s);
        }
    }
    Undo un = { 0 };
    un.kind = U_ADDROW;
    un.row = r;
    undo_push(&un);
    t_note[0] = 0;
    save_now();
    show_new_row(r, !copy);
}

static void add_row(void) { add_row_ex(0, 0); }

/* copia de una fila entera, para deshacer su borrado (U_DELROW) */
static void row_snapshot(Undo *un, int row)
{
    int cols = 0;
    calc_table_size(g.calc, t_current, NULL, &cols, NULL, 0);
    un->kind = U_DELROW;
    un->row = row;
    un->n = cols;
    un->vals = g_new0(char *, cols > 0 ? cols : 1);
    un->texts = g_new0(int, cols > 0 ? cols : 1);
    for (int j = 0; j < cols; j++) un->vals[j] = cell_snapshot(row, j, &un->texts[j]);
}

static int cmp_desc(const void *a, const void *b) { return *(const int *)b - *(const int *)a; }

/* borra las filas elegidas, previa confirmación */
static void delete_row(void)
{
    if (t_editing || !check_external()) return;
    int n = 0, *rows = t_selected_rows(&n);
    if (n == 0) { g_free(rows); return; }
    char *q;
    if (n == 1) {
        char first[200] = "";
        if (t_ncols > 0) shown_text(rows[0], 0, first, sizeof first);
        q = g_strdup_printf(T("¿Borrar la fila %d (%s)?"), tv_view_of(&t_vw, rows[0]) + 1, first);
    } else {
        q = g_strdup_printf(T("¿Borrar las %d filas elegidas? Se puede deshacer con Ctrl+Z."), n);
    }
    int yes = ask(q, 1);
    g_free(q);
    if (!yes) { g_free(rows); return; }
    int first_v = t_selected();
    qsort(rows, (size_t)n, sizeof *rows, cmp_desc);   /* de abajo hacia arriba: los números no se corren */
    int done = 0;
    for (int i = 0; i < n; i++) {
        Undo un = { 0 };
        row_snapshot(&un, rows[i]);
        if (!calc_table_delete_row(g.calc, t_current, rows[i])) { undo_free(&un); continue; }
        un.chain = done++ > 0;
        undo_push(&un);
    }
    g_free(rows);
    t_note[0] = 0;
    view_rebuild();
    if (t_vw.n > 0) t_select(first_v >= 0 ? first_v : 0, t_cur);
    save_now();
}

/* hace lo que dice un paso (deshacer o rehacer) y deja en inv el que lo vuelve atrás; devuelve la
 * fila de la tabla afectada */
static int step_apply(const Undo *u, Undo *inv)
{
    memset(inv, 0, sizeof *inv);
    if (u->kind == U_CELL) {
        inv->kind = U_CELL;
        inv->row = u->row;
        inv->col = u->col;
        inv->old = cell_snapshot(u->row, u->col, &inv->old_text);
        cell_restore(u->row, u->col, u->old, u->old_text);
        return u->row;
    }
    if (u->kind == U_ADDROW) {
        row_snapshot(inv, u->row);
        calc_table_delete_row(g.calc, t_current, u->row);
        return u->row > 0 ? u->row - 1 : 0;
    }
    int r = calc_table_insert_row(g.calc, t_current, u->row);
    if (r >= 0)
        for (int j = 0; j < u->n; j++) cell_restore(r, j, u->vals[j], u->texts[j]);
    inv->kind = U_ADDROW;
    inv->row = r >= 0 ? r : u->row;
    return inv->row;
}

/* deshace (redo = 0) o rehace (redo = 1) la última orden, con todos sus pasos */
static void undo_redo(int redo)
{
    Undo *from = redo ? t_redo : t_undo, *to = redo ? t_undo : t_redo;
    int *nfrom = redo ? &t_nredo : &t_nundo, *nto = redo ? &t_nundo : &t_nredo;
    if (*nfrom == 0 || !t_current[0] || t_editing) return;
    int row = -1, rows_changed = 0, first = 1, more;
    do {
        Undo u = from[--*nfrom], inv;
        more = u.chain;
        rows_changed |= u.kind != U_CELL;
        row = step_apply(&u, &inv);
        inv.chain = !first;
        first = 0;
        undo_free(&u);
        stack_push(to, nto, &inv);
    } while (more && *nfrom > 0);
    t_note[0] = 0;
    if (rows_changed) t_vw.keep = row;
    view_rebuild();
    int v = tv_view_of(&t_vw, row);
    if (v >= 0) t_select(v, t_cur);
    save_now();
}

static void undo_last(void) { undo_redo(0); }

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
    static const char *const labels[] = { "Nombre de la tabla:", "Columnas:", "Título en español:", "Título en inglés:" };
    char *vals[4] = { NULL, NULL, NULL, NULL };
    for (;;) {
        if (!form_run("Nueva tabla", "Se crea la tabla en la base de datos. Escriba las columnas separadas por comas (p. ej. nombre, precio, cantidad).",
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

/* ---------- copiar, pegar y restaurar ---------- */

/* Ctrl+C: con una fila elegida, la celda; con varias, las filas enteras (header: con títulos) */
static void copy_cells(int header)
{
    if (!t_current[0] || t_editing) return;
    int n = 0, *rows = t_selected_rows(&n);
    if (n == 0) { g_free(rows); return; }
    int one_cell = n == 1 && !header && t_cur < t_ncols;
    int comma = calc_get_language() == CALC_LANG_ES;   /* Excel en español usa coma decimal */
    char *txt = tv_copy_text(g.calc, t_current, rows, n, one_cell ? &t_cols[t_cur] : t_cols, one_cell ? 1 : t_ncols,
                             !show_all(), comma, header);
    if (txt) {
        if (one_cell) { size_t k = strlen(txt); while (k > 0 && (txt[k - 1] == '\n' || txt[k - 1] == '\r')) txt[--k] = 0; }
        char *v = g_utf8_make_valid(txt, -1);
        gtk_clipboard_set_text(gtk_clipboard_get(GDK_SELECTION_CLIPBOARD), v, -1);
        g_free(v);
        if (one_cell) g_strlcpy(t_note, T("celda copiada"), sizeof t_note);
        else snprintf(t_note, sizeof t_note, T("%d filas copiadas"), n);
        update_info();
    }
    free(txt);
    g_free(rows);
}

typedef struct { int v0, k0, cells, added; } Paste;

/* una celda pegada: en la fila v0 + r de la lista y la columna k0 + col (agrega filas al final) */
static void paste_one(int r, int col, const char *val, void *ud)
{
    Paste *p = ud;
    int k = p->k0 + col;
    if (k >= t_ncols) return;
    int v = p->v0 + r, row;
    if (v < t_vw.n) {
        row = R(v);
    } else {   /* más filas que las que se ven: se agregan al final de la tabla */
        int total = 0;
        calc_table_size(g.calc, t_current, &total, NULL, NULL, 0);
        int need = v - t_vw.n;
        if (need < p->added) row = total - p->added + need;
        else {
            row = calc_table_add_row(g.calc, t_current);
            if (row < 0) return;
            Undo un = { 0 };
            un.kind = U_ADDROW;
            un.row = row;
            un.chain = p->cells++ > 0;
            stack_push(t_undo, &t_nundo, &un);
            p->added++;
        }
    }
    int j = edit_col(k);
    Undo un = { 0 };
    un.kind = U_CELL;
    un.row = row;
    un.col = j;
    un.old = cell_snapshot(row, j, &un.old_text);
    char num[128];
    int ok = tv_number(val, num, sizeof num) ? calc_table_set_cell(g.calc, t_current, row, j, num)
             : *val ? calc_table_set_text(g.calc, t_current, row, j, val)
                    : calc_table_set_cell(g.calc, t_current, row, j, "");
    if (!ok) { undo_free(&un); return; }
    un.chain = p->cells++ > 0;
    stack_push(t_undo, &t_nundo, &un);
}

/* Ctrl+V: pega celdas copiadas (de Excel o de otra tabla) desde la celda elegida */
static void paste_cells(void)
{
    if (!t_current[0] || t_editing || !check_external()) return;
    char *txt = gtk_clipboard_wait_for_text(gtk_clipboard_get(GDK_SELECTION_CLIPBOARD));
    if (!txt || !*txt) { g_free(txt); return; }
    Paste p = { t_selected() >= 0 ? t_selected() : 0, t_cur, 0, 0 };
    tv_paste_each(txt, paste_one, &p);
    g_free(txt);
    if (p.cells > 0) redo_clear();
    int first = R(p.v0);
    if (p.added) {   /* que se vean las filas agregadas aunque haya una búsqueda */
        t_filling = 1;
        gtk_entry_set_text(GTK_ENTRY(t_search), "");
        t_filling = 0;
    }
    t_vw.keep = first;
    view_rebuild();
    int v = tv_view_of(&t_vw, first);
    if (v >= 0) t_select(v, t_cur);
    snprintf(t_note, sizeof t_note, T("%d celdas pegadas"), p.cells - p.added);
    save_now();
}

/* vuelve a poner como vienen las filas elegidas de una tabla de fábrica */
static void restore_rows(void)
{
    if (!t_current[0] || t_editing || !check_external()) return;
    int n = 0, *rows = t_selected_rows(&n), cols = 0, steps = 0, failed = 0;
    if (n == 0) { g_free(rows); return; }
    calc_table_size(g.calc, t_current, NULL, &cols, NULL, 0);
    char err[400] = "";
    char **before = g_new0(char *, cols > 0 ? cols : 1);
    int *btext = g_new0(int, cols > 0 ? cols : 1);
    for (int i = 0; i < n; i++) {
        for (int j = 0; j < cols; j++) before[j] = cell_snapshot(rows[i], j, &btext[j]);
        if (calc_table_restore_row(g.calc, t_current, rows[i], err, sizeof err)) {
            for (int j = 0; j < cols; j++) {   /* un paso por cada celda que cambió */
                int now_text;
                char *now = cell_snapshot(rows[i], j, &now_text);
                if (strcmp(now, before[j]) || now_text != btext[j]) {
                    Undo un = { 0 };
                    un.kind = U_CELL;
                    un.row = rows[i];
                    un.col = j;
                    un.old = before[j];
                    un.old_text = btext[j];
                    before[j] = NULL;
                    un.chain = steps++ > 0;
                    stack_push(t_undo, &t_nundo, &un);
                }
                g_free(now);
            }
        } else {
            failed++;
        }
        for (int j = 0; j < cols; j++) { g_free(before[j]); before[j] = NULL; }
    }
    g_free(before);
    g_free(btext);
    g_free(rows);
    if (steps) redo_clear();
    if (failed) show_error(err);
    view_rebuild();
    snprintf(t_note, sizeof t_note, T("%d valores de fábrica restaurados"), steps);
    save_now();
    tables_data_changed();
}

/* vuelve a poner toda la tabla de fábrica como viene (con una copia de la base antes) */
static void restore_table(void)
{
    if (!t_current[0] || t_editing) return;
    char title[256] = "";
    calc_table_title(g.calc, t_current, -1, title, sizeof title);
    char *q = g_strdup_printf(T("La tabla «%s» volverá a quedar como viene con AmazingCalc: se pierden sus cambios, filas y columnas agregadas.\n\nAntes se guarda una copia de la base en la carpeta datos/respaldos.\n\n¿Continuar?"), title);
    int yes = ask(q, 1);
    g_free(q);
    if (!yes) return;
    static char report[4096];
    int ok = calc_db_restore(g.calc, t_current, report, sizeof report);
    undo_clear();
    tables_fill_combo();
    tables_load();
    tables_data_changed();
    app_message(g.tables, ok ? GTK_MESSAGE_INFO : GTK_MESSAGE_WARNING, T("Restaurar tabla de fábrica"), report);
}

/* ---------- columnas y tablas ---------- */

/* título de la columna col (-1: de la tabla) en un idioma, sin cambiar el de la interfaz */
static char *title_in(int col, CalcLang lang)
{
    CalcLang ui = calc_get_language();
    char buf[256] = "";
    calc_set_language(lang);
    calc_table_title(g.calc, t_current, col, buf, sizeof buf);
    calc_set_language(ui);
    return g_utf8_make_valid(buf, -1);
}

/* Títulos de la columna elegida, en español e inglés */
static void column_titles(void)
{
    if (!t_current[0] || t_editing || t_cur >= t_ncols) return;
    int j = t_cols[t_cur];
    char head[200] = "";
    calc_table_header(g.calc, t_current, j, head, sizeof head);
    static const char *const labels[] = { "Título en español:", "Título en inglés:" };
    char *vals[2] = { title_in(j, CALC_LANG_ES), title_in(j, CALC_LANG_EN) };
    if (form_run("Títulos de la columna", "El título se ve en lugar del nombre de la columna, según el idioma. Los programas pueden usar el nombre o cualquiera de los títulos.",
                 labels, 2, vals)) {
        char err[512] = "";
        if (!calc_table_set_title(g.calc, t_current, head, vals[0], vals[1], err, sizeof err)) show_error(err);
        tables_load();
    }
    g_free(vals[0]);
    g_free(vals[1]);
}

/* Borrar columna: la elegida (y su gemela en el otro idioma, que se ve junto con ella) */
static void delete_column(void)
{
    if (!t_current[0] || t_editing || t_cur >= t_ncols) return;
    int j = t_cols[t_cur];
    char title[256] = "", err[512] = "";
    calc_table_title(g.calc, t_current, j, title, sizeof title);
    if (calc_table_col_is_factory(g.calc, t_current, j)) {
        char *m = g_strdup_printf(T("La columna «%s» viene con AmazingCalc y no se puede borrar (los programas y las ventanas la usan)."), title);
        app_message(g.tables, GTK_MESSAGE_INFO, T("Tablas"), m);
        g_free(m);
        return;
    }
    char *q = g_strdup_printf(T("¿Borrar la columna «%s» con todos sus datos? No se puede deshacer."), title);
    int yes = ask(q, 1);
    g_free(q);
    if (!yes) return;
    int twin = show_all() ? -1 : calc_table_twin(g.calc, t_current, j);
    if (twin > j) { int x = j; j = twin; twin = x; }   /* primero la de la derecha: la otra no se corre */
    if (!calc_table_delete_column(g.calc, t_current, j, err, sizeof err)) { show_error(err); return; }
    if (twin >= 0 && !calc_table_delete_column(g.calc, t_current, twin, err, sizeof err)) show_error(err);
    undo_clear();
    t_vw.sort_col = -1;
    tables_fill_combo();
    tables_load();
    tables_data_changed();
}

/* Renombrar o duplicar la tabla mostrada */
static void rename_or_copy_table(int copy)
{
    if (!t_current[0] || t_editing) return;
    if (!copy && t_factory) {
        app_message(g.tables, GTK_MESSAGE_INFO, T("Tablas"),
                    T("Esta tabla viene con AmazingCalc y no se puede renombrar ni borrar. Puede duplicarla y cambiar la copia."));
        return;
    }
    static const char *const labels[] = { "Nombre de la tabla:" };
    char *vals[1] = { copy ? g_strdup_printf("%s_copia", t_current) : g_strdup(t_current) };
    for (;;) {
        if (!form_run(copy ? "Duplicar tabla" : "Renombrar tabla",
                      copy ? "Se crea una tabla nueva con las mismas filas, columnas y títulos."
                           : "Use letras, números, '_' o '-'. Los programas que usan el nombre anterior tendrán que cambiarlo.",
                      labels, 1, vals)) break;
        char err[512] = "";
        int ok = copy ? calc_table_copy(g.calc, t_current, vals[0], err, sizeof err)
                      : calc_table_rename(g.calc, t_current, vals[0], err, sizeof err);
        if (!ok) { show_error(err); continue; }
        g_strlcpy(t_current, vals[0], sizeof t_current);
        undo_clear();
        tables_fill_combo();
        tables_load();
        tables_data_changed();
        break;
    }
    g_free(vals[0]);
}

/* Borrar la tabla mostrada (sólo las propias), con una copia de la base antes */
static void drop_table(void)
{
    if (!t_current[0] || t_editing) return;
    if (t_factory) {
        app_message(g.tables, GTK_MESSAGE_INFO, T("Tablas"),
                    T("Esta tabla viene con AmazingCalc y no se puede renombrar ni borrar. Puede duplicarla y cambiar la copia."));
        return;
    }
    char title[256] = "";
    calc_table_title(g.calc, t_current, -1, title, sizeof title);
    char *q = g_strdup_printf(T("¿Borrar la tabla «%s» con todos sus datos?\n\nAntes se guarda una copia de la base en la carpeta datos/respaldos, por si la necesita."), title);
    int yes = ask(q, 1);
    g_free(q);
    if (!yes) return;
    char path[1400], err[512] = "";
    if (!calc_db_backup(g.calc, path, sizeof path, err, sizeof err) || !calc_table_drop(g.calc, t_current, err, sizeof err)) {
        show_error(err);
        return;
    }
    t_current[0] = 0;
    undo_clear();
    tables_fill_combo();
    tables_load();
    tables_data_changed();
}

/* Hacer copia de la base de datos (en datos/respaldos) */
static void backup_database(void)
{
    char path[1400], err[512] = "";
    if (!calc_db_backup(g.calc, path, sizeof path, err, sizeof err)) { show_error(err); return; }
    char *m = g_strdup_printf(T("Copia de la base de datos guardada en:\n%s"), path);
    app_message(g.tables, GTK_MESSAGE_INFO, T("Hacer copia de la base de datos"), m);
    g_free(m);
}

static void select_all(void)
{
    if (t_view && t_vw.n > 0) gtk_tree_selection_select_all(gtk_tree_view_get_selection(GTK_TREE_VIEW(t_view)));
}

static void on_m_insrow(GtkMenuItem *i, gpointer ud)    { (void)i; (void)ud; add_row_ex(1, 0); }
static void on_m_duprow(GtkMenuItem *i, gpointer ud)    { (void)i; (void)ud; add_row_ex(0, 1); }
static void on_m_copy(GtkMenuItem *i, gpointer ud)      { (void)i; (void)ud; copy_cells(0); }
static void on_m_copyhdr(GtkMenuItem *i, gpointer ud)   { (void)i; (void)ud; copy_cells(1); }
static void on_m_paste(GtkMenuItem *i, gpointer ud)     { (void)i; (void)ud; paste_cells(); }
static void on_m_selall(GtkMenuItem *i, gpointer ud)    { (void)i; (void)ud; select_all(); }
static void on_m_restrow(GtkMenuItem *i, gpointer ud)   { (void)i; (void)ud; restore_rows(); }
static void on_m_resttable(GtkMenuItem *i, gpointer ud) { (void)i; (void)ud; restore_table(); }
static void on_m_coltitles(GtkMenuItem *i, gpointer ud) { (void)i; (void)ud; column_titles(); }
static void on_m_delcol(GtkMenuItem *i, gpointer ud)    { (void)i; (void)ud; delete_column(); }
static void on_m_rename(GtkMenuItem *i, gpointer ud)    { (void)i; (void)ud; rename_or_copy_table(0); }
static void on_m_duptable(GtkMenuItem *i, gpointer ud)  { (void)i; (void)ud; rename_or_copy_table(1); }
static void on_m_drop(GtkMenuItem *i, gpointer ud)      { (void)i; (void)ud; drop_table(); }
static void on_m_backup(GtkMenuItem *i, gpointer ud)    { (void)i; (void)ud; backup_database(); }

/* menú Más (botón, clic derecho o tecla de menú); at: el botón, o NULL para el puntero */
static void more_menu(GtkWidget *at, GdkEvent *ev)
{
    if (t_editing) return;
    int has = t_current[0] != 0, sel = has && t_selected() >= 0, col = has && t_cur < t_ncols;
    int fcol = col && calc_table_col_is_factory(g.calc, t_current, t_cols[t_cur]);
    GtkWidget *m = gtk_menu_new();
    struct { const char *text; GCallback cb; int on; } it[] = {
        { "Insertar fila &arriba", G_CALLBACK(on_m_insrow), sel }, { "&Duplicar fila", G_CALLBACK(on_m_duprow), sel }, { NULL, NULL, 0 },
        { "&Copiar\tCtrl+C", G_CALLBACK(on_m_copy), sel }, { "Copiar con &títulos", G_CALLBACK(on_m_copyhdr), sel },
        { "&Pegar\tCtrl+V", G_CALLBACK(on_m_paste), has }, { "&Elegir todas las filas\tCtrl+A", G_CALLBACK(on_m_selall), has }, { NULL, NULL, 0 },
        { "Restaurar &fila de fábrica", G_CALLBACK(on_m_restrow), sel && t_factory },
        { "Restaurar tabla de &fábrica...", G_CALLBACK(on_m_resttable), has && t_factory }, { NULL, NULL, 0 },
        { "Títulos de la c&olumna...", G_CALLBACK(on_m_coltitles), col }, { "Borrar co&lumna...", G_CALLBACK(on_m_delcol), col && !fcol }, { NULL, NULL, 0 },
        { "&Renombrar tabla...", G_CALLBACK(on_m_rename), has && !t_factory }, { "Duplicar ta&bla...", G_CALLBACK(on_m_duptable), has },
        { "Borrar ta&bla...", G_CALLBACK(on_m_drop), has && !t_factory }, { NULL, NULL, 0 },
        { "&Hacer copia de la base de datos", G_CALLBACK(on_m_backup), 1 },
    };
    for (size_t i = 0; i < sizeof it / sizeof it[0]; i++) {
        GtkWidget *mi;
        if (!it[i].text) {
            mi = gtk_separator_menu_item_new();
        } else {
            /* el atajo (después del tabulador) no va en el texto del menú */
            char *label = g_strdup(TG(it[i].text));
            char *tab = strchr(label, '\t');
            if (tab) *tab = 0;
            mi = gtk_menu_item_new_with_mnemonic(label);
            g_free(label);
            gtk_widget_set_sensitive(mi, it[i].on);
            g_signal_connect(mi, "activate", it[i].cb, NULL);
        }
        gtk_menu_shell_append(GTK_MENU_SHELL(m), mi);
    }
    gtk_widget_show_all(m);
    gtk_menu_attach_to_widget(GTK_MENU(m), g.tables, NULL);
    g_signal_connect(m, "deactivate", G_CALLBACK(gtk_widget_destroy), NULL);
    if (at) gtk_menu_popup_at_widget(GTK_MENU(m), at, GDK_GRAVITY_SOUTH_WEST, GDK_GRAVITY_NORTH_WEST, ev);
    else gtk_menu_popup_at_pointer(GTK_MENU(m), ev);
}

/* clic en el título de una columna: ordenar de menor a mayor, de mayor a menor, sin orden */
static void on_col_clicked(GtkTreeViewColumn *col, gpointer ud)
{
    (void)col;
    int k = GPOINTER_TO_INT(ud);
    if (t_editing || k < 0 || k >= t_ncols) return;
    int c = t_cols[k];
    if (t_vw.sort_col != c) { t_vw.sort_col = c; t_vw.sort_desc = 0; }
    else if (!t_vw.sort_desc) t_vw.sort_desc = 1;
    else t_vw.sort_col = -1;
    t_cur = k;
    view_rebuild();
}

static void on_search_changed(GtkEditable *e, gpointer ud)
{
    (void)e; (void)ud;
    if (t_filling || !t_current[0] || t_editing) return;
    t_vw.keep = -1;
    view_rebuild();
}

static void on_fcol_changed(GtkComboBox *c, gpointer ud)
{
    (void)c; (void)ud;
    if (t_filling || !t_current[0] || t_editing) return;
    t_vw.keep = -1;
    view_rebuild();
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

/* Actualizar: vuelve a leer las tablas de la base de datos */
static void on_reload(GtkButton *b, gpointer ud)
{
    (void)b; (void)ud;
    if (t_current[0] && calc_table_dirty(g.calc, t_current) &&
        !ask(T("Hay cambios sin guardar en esta tabla. ¿Descartarlos y volver a leer la base de datos?"), 1)) return;
    if (t_current[0]) calc_table_forget(g.calc, t_current);
    calc_reload_tables(g.calc);
    undo_clear();
    t_note[0] = 0;
    tables_fill_combo();
    tables_load();
    tables_data_changed();
}

/* 1 si la base ya tiene una tabla con ese nombre (sin distinguir mayúsculas) */
static int table_listed(const char *name)
{
    static char list[256][128];
    int n = calc_table_list(g.calc, list, 256);
    for (int i = 0; i < n && i < 256; i++)
        if (!g_ascii_strcasecmp(list[i], name)) return 1;
    return 0;
}

/* Importar CSV: lee un archivo CSV como una tabla nueva de la base (o reemplaza la que tenga
 * ese nombre, si el usuario lo confirma) y la muestra */
static void on_import(GtkButton *b, gpointer ud)
{
    (void)b; (void)ud;
    GtkWidget *d = gtk_file_chooser_dialog_new(T("Importar CSV"), GTK_WINDOW(g.tables), GTK_FILE_CHOOSER_ACTION_OPEN,
                                               TG("&Cancelar"), GTK_RESPONSE_CANCEL, TG("&Abrir"), GTK_RESPONSE_ACCEPT, NULL);
    GtkFileFilter *f = gtk_file_filter_new();
    gtk_file_filter_set_name(f, T("Archivos CSV"));
    gtk_file_filter_add_pattern(f, "*.csv");
    gtk_file_filter_add_pattern(f, "*.CSV");
    gtk_file_chooser_add_filter(GTK_FILE_CHOOSER(d), f);
    f = gtk_file_filter_new();
    gtk_file_filter_set_name(f, T("Todos los archivos"));
    gtk_file_filter_add_pattern(f, "*");
    gtk_file_chooser_add_filter(GTK_FILE_CHOOSER(d), f);
    char *path = NULL;
    if (gtk_dialog_run(GTK_DIALOG(d)) == GTK_RESPONSE_ACCEPT) path = gtk_file_chooser_get_filename(GTK_FILE_CHOOSER(d));
    gtk_widget_destroy(d);
    if (!path) return;
    /* nombre propuesto: el del archivo sin .csv, con '_' en lugar de lo que no vale en un nombre */
    char *base = g_path_get_basename(path), *dot = strchr(base, '.');
    if (dot) *dot = 0;
    for (char *p = base; *p; p++) if (!g_ascii_isalnum(*p) && *p != '-') *p = '_';
    static const char *const labels[] = { "Nombre de la tabla:", "Título en español:", "Título en inglés:" };
    char *vals[3] = { base, NULL, NULL };
    for (;;) {
        if (!form_run("Importar CSV", "La primera fila del archivo da los nombres de las columnas. Se aceptan comas o punto y coma como separador.",
                      labels, 3, vals)) break;
        char err[512] = "";
        int replace = 0;
        if (table_listed(vals[0])) {
            char *msg = g_strdup_printf(T("Ya existe la tabla «%s». ¿Reemplazarla con el contenido del archivo?"), vals[0]);
            replace = ask(msg, 1);
            g_free(msg);
            if (!replace) continue;
            calc_table_forget(g.calc, vals[0]);
        }
        int rows = calc_table_import_csv(g.calc, path, vals[0], replace, err, sizeof err);
        if (rows < 0) { show_error(err); continue; }
        if ((vals[1][0] || vals[2][0]) && !calc_table_set_title(g.calc, vals[0], NULL, vals[1], vals[2], err, sizeof err))
            show_error(err);
        g_strlcpy(t_current, vals[0], sizeof t_current);
        undo_clear();
        snprintf(t_note, sizeof t_note, T("Importadas %d filas."), rows);
        tables_fill_combo();
        tables_load();
        tables_data_changed();
        break;
    }
    for (int i = 0; i < 3; i++) g_free(vals[i]);
    g_free(path);
}

/* Exportar CSV: guarda la tabla mostrada en un archivo CSV, con punto y coma y coma decimal
 * (Excel en español) o con comas y punto decimal, según el filtro elegido */
static void on_export(GtkButton *b, gpointer ud)
{
    (void)b; (void)ud;
    if (!t_current[0]) return;
    GtkWidget *d = gtk_file_chooser_dialog_new(T("Exportar CSV"), GTK_WINDOW(g.tables), GTK_FILE_CHOOSER_ACTION_SAVE,
                                               TG("&Cancelar"), GTK_RESPONSE_CANCEL, TG("&Guardar"), GTK_RESPONSE_ACCEPT, NULL);
    GtkFileFilter *semi = gtk_file_filter_new(), *comma = gtk_file_filter_new();
    gtk_file_filter_set_name(semi, T("CSV con punto y coma y coma decimal (Excel en español)"));
    gtk_file_filter_add_pattern(semi, "*.csv");
    gtk_file_filter_set_name(comma, T("CSV con comas y punto decimal"));
    gtk_file_filter_add_pattern(comma, "*.csv");
    gtk_file_chooser_add_filter(GTK_FILE_CHOOSER(d), semi);
    gtk_file_chooser_add_filter(GTK_FILE_CHOOSER(d), comma);
    gtk_file_chooser_set_filter(GTK_FILE_CHOOSER(d), calc_get_language() == CALC_LANG_EN ? comma : semi);
    gtk_file_chooser_set_do_overwrite_confirmation(GTK_FILE_CHOOSER(d), TRUE);
    char *name = g_strconcat(t_current, ".csv", NULL);
    gtk_file_chooser_set_current_name(GTK_FILE_CHOOSER(d), name);
    g_free(name);
    char *path = NULL;
    char sep = ',';
    if (gtk_dialog_run(GTK_DIALOG(d)) == GTK_RESPONSE_ACCEPT) {
        path = gtk_file_chooser_get_filename(GTK_FILE_CHOOSER(d));
        sep = gtk_file_chooser_get_filter(GTK_FILE_CHOOSER(d)) == semi ? ';' : ',';
    }
    gtk_widget_destroy(d);
    if (!path) return;
    char err[512] = "";
    if (!calc_table_export_csv(g.calc, t_current, path, sep, err, sizeof err)) show_error(err);
    else {
        snprintf(t_note, sizeof t_note, T("Exportada a %s"), path);
        update_info();
    }
    g_free(path);
}

static void on_t_insert(GtkButton *b, gpointer ud)  { (void)b; (void)ud; insert_cell(t_selected(), t_cur); }
static void on_edit(GtkButton *b, gpointer ud)      { (void)b; (void)ud; begin_edit(t_selected() >= 0 ? t_selected() : 0, t_cur, NULL); }
static void on_add_row(GtkButton *b, gpointer ud)   { (void)b; (void)ud; add_row(); }
static void on_del_row(GtkButton *b, gpointer ud)   { (void)b; (void)ud; delete_row(); }
static void on_add_col(GtkButton *b, gpointer ud)   { (void)b; (void)ud; add_column(); }
static void on_new_table(GtkButton *b, gpointer ud) { (void)b; (void)ud; new_table(); }
static void on_undo(GtkButton *b, gpointer ud)      { (void)b; (void)ud; undo_last(); }
static void on_redo(GtkButton *b, gpointer ud)      { (void)b; (void)ud; undo_redo(1); }
static void on_more(GtkButton *b, gpointer ud)      { (void)ud; more_menu(GTK_WIDGET(b), NULL); }

/* clic derecho en la lista: elige la fila (si no estaba elegida) y abre el menú Más */
static gboolean on_view_button(GtkWidget *w, GdkEventButton *ev, gpointer ud)
{
    (void)ud;
    if (ev->type != GDK_BUTTON_PRESS || ev->button != 3) return FALSE;
    GtkTreePath *p = NULL;
    GtkTreeViewColumn *col = NULL;
    if (gtk_tree_view_get_path_at_pos(GTK_TREE_VIEW(w), (int)ev->x, (int)ev->y, &p, &col, NULL, NULL)) {
        GtkTreeSelection *s = gtk_tree_view_get_selection(GTK_TREE_VIEW(w));
        if (!gtk_tree_selection_path_is_selected(s, p)) gtk_tree_view_set_cursor(GTK_TREE_VIEW(w), p, col, FALSE);
        if (col) t_cur = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(col), "indice"));
        gtk_tree_path_free(p);
    }
    more_menu(NULL, (GdkEvent *)ev);
    return TRUE;
}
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
    if (ctrl) {
        switch (gdk_keyval_to_lower(ev->keyval)) {
        case GDK_KEY_z: undo_last(); return TRUE;
        case GDK_KEY_y: undo_redo(1); return TRUE;
        case GDK_KEY_s: save_now(); return TRUE;
        case GDK_KEY_c: copy_cells(0); return TRUE;
        case GDK_KEY_v: paste_cells(); return TRUE;
        case GDK_KEY_a: select_all(); return TRUE;
        case GDK_KEY_f: gtk_widget_grab_focus(t_search); return TRUE;
        }
    }
    if (ev->keyval == GDK_KEY_Menu) { more_menu(NULL, (GdkEvent *)ev); return TRUE; }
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
            !ask(T("La tabla tiene cambios que no se pudieron guardar (¿otro programa usa la base de datos?). Se volverá a intentar al salir de AmazingCalc.\n\n¿Cerrar la ventana de todos modos?"), 1))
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
    t_undo_btn = t_redo_btn = t_save_btn = t_more_btn = NULL;
    t_search = t_fcol = NULL;
    tv_free(&t_vw);
    t_shown[0] = 0;
}

/* abre el visor de tablas (o lo trae al frente) */
void tables_show(void)
{
    if (g.tables) {
        gtk_window_present(GTK_WINDOW(g.tables));
        return;
    }
    GtkWidget *win = make_window("Tablas — AmazingCalc", 1100, 620, &g.tables);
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
    tr_tooltip(t_combo, "Tabla que se muestra: las de AmazingCalc y las propias.");
    gtk_widget_set_size_request(t_combo, 200, -1);
    gtk_label_set_mnemonic_widget(GTK_LABEL(lbl), t_combo);
    g_signal_connect(t_combo, "changed", G_CALLBACK(on_table_changed), NULL);
    gtk_box_pack_start(GTK_BOX(bar), t_combo, FALSE, FALSE, 0);
    tr_tooltip(button(bar, "&Actualizar", G_CALLBACK(on_reload)), "Vuelve a leer la tabla de la base de datos.");
    tr_tooltip(button(bar, "&Importar CSV...", G_CALLBACK(on_import)), "Crea una tabla (o le agrega filas) con un archivo CSV. Reconoce , o ; y la coma decimal.");
    tr_tooltip(button(bar, "E&xportar CSV...", G_CALLBACK(on_export)), "Guarda la tabla en un archivo CSV para abrirla en Excel u otro programa.");
    t_all = gtk_check_button_new();
    tr_tooltip(t_all, "Muestra la tabla tal como es, con las columnas de los dos idiomas.");
    tr_widget(t_all, "&Mostrar todas las columnas");
    g_signal_connect(t_all, "toggled", G_CALLBACK(on_show_all), NULL);
    gtk_box_pack_start(GTK_BOX(bar), t_all, FALSE, FALSE, 8);
    gtk_box_pack_start(GTK_BOX(vbox), bar, FALSE, FALSE, 0);

    GtkWidget *bar2 = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4);
    tr_tooltip(button(bar2, "&Insertar", G_CALLBACK(on_t_insert)), "Escribe el valor de la celda elegida en la calculadora (también Enter).");
    gtk_box_pack_start(GTK_BOX(bar2), gtk_separator_new(GTK_ORIENTATION_VERTICAL), FALSE, FALSE, 4);
    tr_tooltip(button(bar2, "&Editar", G_CALLBACK(on_edit)), "Edita la celda elegida (también doble clic, F2 o empezar a escribir).");
    tr_tooltip(button(bar2, "Agregar &fila", G_CALLBACK(on_add_row)), "Agrega una fila vacía al final.");
    tr_tooltip(button(bar2, "&Borrar filas", G_CALLBACK(on_del_row)), "Borra las filas elegidas (se puede deshacer).");
    tr_tooltip(button(bar2, "Agregar &columna...", G_CALLBACK(on_add_col)), "Agrega una columna con su título en español e inglés.");
    tr_tooltip(button(bar2, "&Nueva tabla...", G_CALLBACK(on_new_table)), "Crea una tabla propia con las columnas que indique.");
    gtk_box_pack_start(GTK_BOX(bar2), gtk_separator_new(GTK_ORIENTATION_VERTICAL), FALSE, FALSE, 4);
    t_undo_btn = button(bar2, "&Deshacer", G_CALLBACK(on_undo));
    tr_tooltip(t_undo_btn, "Deshace el último cambio (Ctrl+Z).");
    t_redo_btn = button(bar2, "&Rehacer", G_CALLBACK(on_redo));
    tr_tooltip(t_redo_btn, "Vuelve a hacer lo deshecho (Ctrl+Y).");
    t_save_btn = button(bar2, "&Guardar", G_CALLBACK(on_save));
    tr_tooltip(t_save_btn, "Guarda los cambios pendientes en la base de datos.");
    gtk_box_pack_start(GTK_BOX(bar2), gtk_separator_new(GTK_ORIENTATION_VERTICAL), FALSE, FALSE, 4);
    t_more_btn = button(bar2, "&Más ▾", G_CALLBACK(on_more));
    tr_tooltip(t_more_btn, "Más órdenes: insertar o duplicar filas, restaurar de fábrica, títulos y columnas, renombrar, duplicar o borrar la tabla y copia de la base.");
    gtk_box_pack_start(GTK_BOX(vbox), bar2, FALSE, FALSE, 0);

    GtkWidget *bar3 = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    GtkWidget *sl = gtk_label_new(NULL);
    tr_widget(sl, "Buscar:");
    gtk_box_pack_start(GTK_BOX(bar3), sl, FALSE, FALSE, 0);
    t_search = gtk_search_entry_new();
    tr_tooltip(t_search, "Busca mientras escribe, sin tildes ni mayúsculas y en los dos idiomas. Varias palabras deben estar todas; =texto busca la celda exacta.");
    gtk_entry_set_placeholder_text(GTK_ENTRY(t_search), "arroz, rice, =Frutas...");
    gtk_widget_set_size_request(t_search, 260, -1);
    g_signal_connect(t_search, "changed", G_CALLBACK(on_search_changed), NULL);
    gtk_box_pack_start(GTK_BOX(bar3), t_search, FALSE, FALSE, 0);
    GtkWidget *il = gtk_label_new(NULL);
    tr_widget(il, "en:");
    gtk_box_pack_start(GTK_BOX(bar3), il, FALSE, FALSE, 6);
    t_fcol = gtk_combo_box_text_new();
    tr_tooltip(t_fcol, "Columna en la que se busca (o todas).");
    gtk_widget_set_size_request(t_fcol, 220, -1);
    g_signal_connect(t_fcol, "changed", G_CALLBACK(on_fcol_changed), NULL);
    gtk_box_pack_start(GTK_BOX(bar3), t_fcol, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(vbox), bar3, FALSE, FALSE, 0);

    t_info = gtk_label_new("");
    gtk_label_set_xalign(GTK_LABEL(t_info), 0.0f);
    gtk_label_set_ellipsize(GTK_LABEL(t_info), PANGO_ELLIPSIZE_END);
    gtk_box_pack_start(GTK_BOX(vbox), t_info, FALSE, FALSE, 0);

    t_view = make_tree(&t_scroll);
    g_signal_connect(t_view, "row-activated", G_CALLBACK(on_cell_activated), NULL);
    g_signal_connect(t_view, "cursor-changed", G_CALLBACK(on_cursor_changed), NULL);
    g_signal_connect(t_view, "key-press-event", G_CALLBACK(on_view_key), NULL);
    g_signal_connect(t_view, "button-press-event", G_CALLBACK(on_view_button), NULL);
    gtk_tree_selection_set_mode(gtk_tree_view_get_selection(GTK_TREE_VIEW(t_view)), GTK_SELECTION_MULTIPLE);
    gtk_box_pack_start(GTK_BOX(vbox), t_scroll, TRUE, TRUE, 0);
    tv_init(&t_vw);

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
                                          GTK_BUTTONS_NONE, "%s", question);
    app_yes_no_buttons(d);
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
    tr_tooltip(button(bar, "&Insertar", G_CALLBACK(on_insert)), "Escribe en la calculadora el nombre de la variable o función elegida (también doble clic).");
    tr_tooltip(button(bar, "&Olvidar", G_CALLBACK(on_delete)), "Olvida la variable o función elegida.");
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
