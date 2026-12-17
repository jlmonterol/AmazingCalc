/* matrices.c — panel de matrices de la ventana principal (GTK 3, modo Matrices).
 *
 * En el modo Matrices la pantalla de la calculadora muestra arriba este panel y debajo el
 * historial. El panel tiene:
 *   - el nombre de la matriz (A, B... o cualquier variable) y el número de filas y columnas;
 *   - la cuadrícula de valores (hasta 12×12), con barras de desplazamiento si no cabe;
 *   - los botones Guardar, Cargar, Ver ans, Insertar y Limpiar.
 * Los mensajes (matriz guardada, errores) se escriben en el historial con app_note().
 * Las filas de controles y de botones son GtkFlowBox: pasan a otra línea si la ventana es
 * estrecha. */
#include "gui.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAXD 12   /* filas y columnas que muestra la cuadrícula */

static GtkWidget *x_panel;              /* el panel entero (se muestra sólo en el modo Matrices) */
static GtkWidget *x_name;               /* nombre de la variable (lista con texto editable) */
static GtkWidget *x_rows, *x_cols;      /* cantidad de filas y columnas */
static GtkWidget *x_grid;               /* cuadrícula de celdas (dentro de una zona desplazable) */
static GtkWidget *x_cell[MAXD][MAXD];   /* celdas: se crean todas y se ocultan las que sobran */
static GtkWidget *x_rhead[MAXD], *x_chead[MAXD];   /* números de fila y de columna */
static int n_rows = 3, n_cols = 3;      /* tamaño de la matriz que se edita */
static int updating;                    /* 1 mientras el programa cambia controles (no reaccionar) */

/* 1 si s sirve como nombre de variable (letra o _, luego letras, dígitos o _) */
static int valid_name(const char *s)
{
    if (!s[0] || !(s[0] == '_' || g_ascii_isalpha(s[0]))) return 0;
    for (const char *p = s; *p; p++)
        if (!(*p == '_' || g_ascii_isalnum(*p))) return 0;
    return 1;
}

/* nombre escrito o elegido (liberar con g_free) */
static char *current_name(void)
{
    GtkWidget *e = gtk_bin_get_child(GTK_BIN(x_name));
    return g_strstrip(g_strdup(gtk_entry_get_text(GTK_ENTRY(e))));
}

/* escribe un nombre en la lista de matrices */
static void set_name(const char *s)
{
    gtk_entry_set_text(GTK_ENTRY(gtk_bin_get_child(GTK_BIN(x_name))), s);
}

/* muestra sólo las filas y columnas en uso */
static void show_dims(void)
{
    for (int j = 0; j < MAXD; j++) gtk_widget_set_visible(x_chead[j], j < n_cols);
    for (int i = 0; i < MAXD; i++) {
        gtk_widget_set_visible(x_rhead[i], i < n_rows);
        for (int j = 0; j < MAXD; j++) gtk_widget_set_visible(x_cell[i][j], i < n_rows && j < n_cols);
    }
}

/* cambia el tamaño (1 a MAXD) y lo refleja en los selectores */
static void set_dims(int rows, int cols)
{
    n_rows = CLAMP(rows, 1, MAXD);
    n_cols = CLAMP(cols, 1, MAXD);
    updating = 1;
    gtk_spin_button_set_value(GTK_SPIN_BUTTON(x_rows), n_rows);
    gtk_spin_button_set_value(GTK_SPIN_BUTTON(x_cols), n_cols);
    updating = 0;
    show_dims();
}

/* se cambiaron las filas o columnas en los selectores */
static void on_dims(GtkSpinButton *sb, gpointer ud)
{
    (void)sb; (void)ud;
    if (updating) return;
    set_dims(gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(x_rows)),
             gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(x_cols)));
}

/* agrega un nombre a la lista si no está (calc_each_matrix la llama por cada matriz) */
static void add_name_cb(const char *name, void *ud)
{
    (void)ud;
    GtkTreeModel *m = gtk_combo_box_get_model(GTK_COMBO_BOX(x_name));
    GtkTreeIter it;
    for (gboolean ok = gtk_tree_model_get_iter_first(m, &it); ok; ok = gtk_tree_model_iter_next(m, &it)) {
        char *s = NULL;
        gtk_tree_model_get(m, &it, 0, &s, -1);
        int same = s && strcmp(s, name) == 0;
        g_free(s);
        if (same) return;
    }
    gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(x_name), name);
}

void matrix_refresh(void)
{
    if (!x_panel) return;
    char *keep = current_name();
    updating = 1;
    gtk_combo_box_text_remove_all(GTK_COMBO_BOX_TEXT(x_name));
    static const char *const base[] = { "A", "B", "C", "D" };
    for (int i = 0; i < 4; i++) gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(x_name), base[i]);
    calc_each_matrix(g.calc, add_name_cb, NULL);
    set_name(keep[0] ? keep : "A");
    updating = 0;
    g_free(keep);
}

/* pone todas las celdas en 0 */
static void clear_cells(void)
{
    for (int i = 0; i < MAXD; i++)
        for (int j = 0; j < MAXD; j++) gtk_entry_set_text(GTK_ENTRY(x_cell[i][j]), "0");
}

/* copia la matriz guardada en la variable name a la cuadrícula; quiet: sin mensaje.
 * Devuelve 1 si la cargó. */
static int load_matrix(const char *name, int quiet)
{
    int rows, cols;
    char msg[200];
    if (!calc_get_matrix(g.calc, name, &rows, &cols, NULL, 0)) {
        if (!quiet) {
            snprintf(msg, sizeof msg, T("'%s' no es una matriz todavía: escriba los valores y pulse Guardar."), name);
            app_note(msg, 0);
        }
        return 0;
    }
    if (rows > MAXD || cols > MAXD) {
        snprintf(msg, sizeof msg, T("'%s' es de %d×%d; la cuadrícula muestra hasta %d×%d."), name, rows, cols, MAXD, MAXD);
        app_note(msg, 1);
        return 0;
    }
    cnum d[MAXD * MAXD];
    calc_get_matrix(g.calc, name, &rows, &cols, d, MAXD * MAXD);
    clear_cells();
    for (int i = 0; i < rows; i++)
        for (int j = 0; j < cols; j++) {
            char buf[64];
            snprintf(buf, sizeof buf, "%.12g", d[i * cols + j]);
            gtk_entry_set_text(GTK_ENTRY(x_cell[i][j]), buf);
        }
    set_dims(rows, cols);
    if (!quiet) {
        snprintf(msg, sizeof msg, T("%s: matriz de %d×%d."), name, rows, cols);
        app_note(msg, 0);
    }
    return 1;
}

/* NOMBRE = [a, b; c, d]; ans — las celdas pueden tener expresiones; vacía vale 0 */
static void save_matrix(void)
{
    char *name = current_name();
    if (!valid_name(name)) {
        app_note(T("Escriba un nombre de variable válido (por ejemplo A o M1)."), 1);
        g_free(name);
        return;
    }
    GString *src = g_string_new(NULL);
    g_string_printf(src, "%s = [", name);
    for (int i = 0; i < n_rows; i++)
        for (int j = 0; j < n_cols; j++) {
            char *cell = g_strstrip(g_strdup(gtk_entry_get_text(GTK_ENTRY(x_cell[i][j]))));
            g_strdelimit(cell, ";", ' ');   /* un ';' rompería la fila */
            g_string_append_printf(src, "%s(%s)", j ? ", " : i ? "; " : "", cell[0] ? cell : "0");
            g_free(cell);
        }
    g_string_append(src, "]; ans");   /* deja el último resultado como estaba */
    char out[64], err[512];
    g.print_target = PRINT_MAIN;
    CalcStatus st = calc_eval_text(g.calc, src->str, out, sizeof out, err, sizeof err);
    g_string_free(src, TRUE);
    if (st == CALC_ERROR) {
        app_note(err, 1);
    } else {
        char msg[200];
        snprintf(msg, sizeof msg, T("Guardada en %s (%d×%d). Úsela en la calculadora: det(%s), inv(%s)..."),
                 name, n_rows, n_cols, name, name);
        app_note(msg, 0);
        app_after_run();   /* también actualiza la lista de nombres */
    }
    g_free(name);
}

/* se eligió un nombre de la lista: carga esa matriz */
static void on_name_changed(GtkComboBox *cb, gpointer ud)
{
    (void)ud;
    if (updating || gtk_combo_box_get_active(cb) < 0) return;   /* sólo al elegir de la lista */
    char *n = current_name();
    load_matrix(n, 0);
    g_free(n);
}

static void on_save(GtkButton *b, gpointer ud) { (void)b; (void)ud; save_matrix(); }

/* botón Cargar: copia la matriz de la variable a la cuadrícula */
static void on_load(GtkButton *b, gpointer ud)
{
    (void)b; (void)ud;
    char *n = current_name();
    load_matrix(n, 0);
    g_free(n);
}

/* botón Ver ans: muestra el último resultado si es una matriz */
static void on_ans(GtkButton *b, gpointer ud)
{
    (void)b; (void)ud;
    if (!load_matrix("ans", 1)) { app_note(T("El último resultado no es una matriz."), 1); return; }
    updating = 1;
    set_name("ans");
    updating = 0;
}

/* botón Insertar: escribe el nombre de la matriz en la línea de entrada */
static void on_insert(GtkButton *b, gpointer ud)
{
    (void)b; (void)ud;
    char *n = current_name();
    if (valid_name(n)) app_insert(n);
    g_free(n);
}

/* botón Limpiar: pone la cuadrícula en ceros */
static void on_clear(GtkButton *b, gpointer ud)
{
    (void)b; (void)ud;
    clear_cells();
    app_note(T("Cuadrícula en ceros (la variable no cambia hasta que pulse Guardar)."), 0);
}

/* Enter en una celda o en el nombre: guarda la matriz */
static void on_cell_activate(GtkEntry *e, gpointer ud) { (void)e; (void)ud; save_matrix(); }

/* Esc dentro del panel: vuelve a la línea de entrada */
static gboolean on_key(GtkWidget *w, GdkEventKey *ev, gpointer ud)
{
    (void)w; (void)ud;
    if (ev->keyval == GDK_KEY_Escape) { app_insert(""); return TRUE; }
    return FALSE;
}

/* etiqueta traducible con letra de acceso que lleva al control target */
static GtkWidget *mnemonic_label(const char *text, GtkWidget *target)
{
    GtkWidget *l = gtk_label_new(NULL);
    tr_widget(l, text);
    gtk_label_set_mnemonic_widget(GTK_LABEL(l), target);
    return l;
}

/* fila que pasa a la línea siguiente cuando no cabe (sin selección de elementos) */
static GtkWidget *flow_new(void)
{
    GtkWidget *f = gtk_flow_box_new();
    gtk_flow_box_set_selection_mode(GTK_FLOW_BOX(f), GTK_SELECTION_NONE);
    gtk_flow_box_set_homogeneous(GTK_FLOW_BOX(f), FALSE);
    gtk_flow_box_set_max_children_per_line(GTK_FLOW_BOX(f), 8);
    gtk_flow_box_set_column_spacing(GTK_FLOW_BOX(f), 6);
    gtk_flow_box_set_row_spacing(GTK_FLOW_BOX(f), 4);
    return f;
}

/* agrega un elemento a una fila flow sin que tome el foco por su cuenta */
static void flow_add(GtkWidget *flow, GtkWidget *w)
{
    gtk_container_add(GTK_CONTAINER(flow), w);
    GtkWidget *c = gtk_widget_get_parent(w);   /* el GtkFlowBoxChild que lo envuelve */
    gtk_widget_set_can_focus(c, FALSE);
}

GtkWidget *matrix_create(void)
{
    GtkWidget *box = x_panel = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
    gtk_style_context_add_class(gtk_widget_get_style_context(box), "matrix-panel");
    gtk_widget_set_margin_start(box, 8);
    gtk_widget_set_margin_end(box, 8);
    gtk_widget_set_margin_top(box, 8);
    g_signal_connect(box, "key-press-event", G_CALLBACK(on_key), NULL);

    /* nombre y dimensiones: tres grupos "rótulo + control" */
    GtkWidget *top = flow_new();
    x_name = gtk_combo_box_text_new_with_entry();
    tr_tooltip(x_name, "Nombre de la matriz que se edita (A, B, C, D o cualquier variable).");
    gtk_entry_set_width_chars(GTK_ENTRY(gtk_bin_get_child(GTK_BIN(x_name))), 5);
    x_rows = gtk_spin_button_new_with_range(1, MAXD, 1);
    tr_tooltip(x_rows, "Filas de la matriz (hasta 12).");
    x_cols = gtk_spin_button_new_with_range(1, MAXD, 1);
    tr_tooltip(x_cols, "Columnas de la matriz (hasta 12).");
    GtkWidget *grp[3][2] = { { mnemonic_label("&Matriz:", x_name), x_name },
                             { mnemonic_label("&Filas:", x_rows), x_rows },
                             { mnemonic_label("&Columnas:", x_cols), x_cols } };
    for (int k = 0; k < 3; k++) {
        GtkWidget *h = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4);
        gtk_box_pack_start(GTK_BOX(h), grp[k][0], FALSE, FALSE, 0);
        gtk_box_pack_start(GTK_BOX(h), grp[k][1], FALSE, FALSE, 0);
        flow_add(top, h);
    }
    gtk_box_pack_start(GTK_BOX(box), top, FALSE, FALSE, 0);
    g_signal_connect(x_rows, "value-changed", G_CALLBACK(on_dims), NULL);
    g_signal_connect(x_cols, "value-changed", G_CALLBACK(on_dims), NULL);
    g_signal_connect(x_name, "changed", G_CALLBACK(on_name_changed), NULL);
    g_signal_connect(gtk_bin_get_child(GTK_BIN(x_name)), "activate", G_CALLBACK(on_cell_activate), NULL);

    /* cuadrícula con encabezados de fila y columna, en una zona desplazable que crece hasta
     * unas 6 filas y después muestra barras */
    x_grid = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(x_grid), 2);
    gtk_grid_set_column_spacing(GTK_GRID(x_grid), 2);
    for (int k = 0; k < MAXD; k++) {
        char lbl[12];
        snprintf(lbl, sizeof lbl, "%d", k + 1);
        x_chead[k] = gtk_label_new(lbl);
        x_rhead[k] = gtk_label_new(lbl);
        gtk_widget_set_margin_end(x_rhead[k], 4);
        gtk_style_context_add_class(gtk_widget_get_style_context(x_chead[k]), "dim-label");
        gtk_style_context_add_class(gtk_widget_get_style_context(x_rhead[k]), "dim-label");
        gtk_grid_attach(GTK_GRID(x_grid), x_chead[k], k + 1, 0, 1, 1);
        gtk_grid_attach(GTK_GRID(x_grid), x_rhead[k], 0, k + 1, 1, 1);
    }
    for (int i = 0; i < MAXD; i++)
        for (int j = 0; j < MAXD; j++) {
            GtkWidget *e = x_cell[i][j] = gtk_entry_new();
            gtk_entry_set_width_chars(GTK_ENTRY(e), 6);
            gtk_entry_set_alignment(GTK_ENTRY(e), 1.0f);
            gtk_entry_set_text(GTK_ENTRY(e), "0");
            gtk_widget_set_hexpand(e, TRUE);
            g_signal_connect(e, "activate", G_CALLBACK(on_cell_activate), NULL);
            gtk_grid_attach(GTK_GRID(x_grid), e, j + 1, i + 1, 1, 1);
        }
    GtkWidget *sw = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(sw), GTK_POLICY_AUTOMATIC, GTK_POLICY_AUTOMATIC);
    gtk_scrolled_window_set_propagate_natural_height(GTK_SCROLLED_WINDOW(sw), TRUE);
    gtk_scrolled_window_set_max_content_height(GTK_SCROLLED_WINDOW(sw), 220);
    gtk_container_add(GTK_CONTAINER(sw), x_grid);   /* agrega un GtkViewport */
    /* al pasar con Tab a una celda fuera de la vista, la zona se desplaza hasta ella */
    gtk_container_set_focus_hadjustment(GTK_CONTAINER(x_grid), gtk_scrolled_window_get_hadjustment(GTK_SCROLLED_WINDOW(sw)));
    gtk_container_set_focus_vadjustment(GTK_CONTAINER(x_grid), gtk_scrolled_window_get_vadjustment(GTK_SCROLLED_WINDOW(sw)));
    gtk_box_pack_start(GTK_BOX(box), sw, FALSE, FALSE, 0);

    GtkWidget *btns = flow_new();
    static const struct { const char *lbl, *tip; GCallback cb; } B[] = {
        { "&Guardar", "Guarda la cuadrícula en la variable (también Enter).", G_CALLBACK(on_save) },
        { "C&argar", "Pone en la cuadrícula los valores de la variable.", G_CALLBACK(on_load) },
        { "&Ver ans", "Pone en la cuadrícula el último resultado, si es una matriz.", G_CALLBACK(on_ans) },
        { "&Insertar", "Escribe el nombre de la matriz en la entrada.", G_CALLBACK(on_insert) },
        { "&Limpiar", "Pone la cuadrícula en ceros (la variable no cambia hasta Guardar).", G_CALLBACK(on_clear) },
    };
    for (size_t k = 0; k < G_N_ELEMENTS(B); k++) {
        GtkWidget *b = gtk_button_new();
        tr_widget(b, B[k].lbl);
        tr_tooltip(b, B[k].tip);
        g_signal_connect(b, "clicked", B[k].cb, NULL);
        if (k == 0) gtk_style_context_add_class(gtk_widget_get_style_context(b), "suggested-action");
        flow_add(btns, b);
    }
    gtk_box_pack_start(GTK_BOX(box), btns, FALSE, FALSE, 0);

    /* separa el panel del historial */
    GtkWidget *sep = gtk_separator_new(GTK_ORIENTATION_HORIZONTAL);
    gtk_widget_set_margin_top(sep, 2);
    gtk_box_pack_start(GTK_BOX(box), sep, FALSE, FALSE, 0);

    matrix_refresh();
    set_name("A");
    load_matrix("A", 1);   /* si la sesión ya tiene una matriz A, se muestra */
    return box;
}

void matrix_set_visible(int visible)
{
    if (!x_panel) return;
    if (visible) {
        gtk_widget_show_all(x_panel);
        show_dims();   /* show_all mostró también las celdas sobrantes */
    } else {
        gtk_widget_hide(x_panel);
    }
}

void matrix_relabel(void)
{
    if (x_panel) tr_refresh(x_panel);
}

void matrix_focus(void)
{
    if (!x_panel || !gtk_widget_get_visible(x_panel)) return;
    gtk_widget_grab_focus(x_cell[0][0]);
}
