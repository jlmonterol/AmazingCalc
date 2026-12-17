/* ascii.c — tabla ASCII (códigos 0 a 127) de los modos enteros, interfaz GTK. Cada código se
 * muestra en la base del modo actual (y en decimal); Insertar, Enter o doble clic escriben el
 * código elegido en la línea de entrada de la calculadora, en esa base. Datos: ../common/ascii.c. */
#include "gui.h"
#include "ascii.h"

#include <stdio.h>

enum { COL_CODE, COL_DEC, COL_CHAR, COL_DESC, N_COLS };

static GtkWidget *a_view;          /* lista de códigos */
static GtkListStore *a_store;
static GtkTreeViewColumn *a_col0;  /* su título dice la base */
static int a_base = 16;            /* base en que están escritos los códigos de la lista */

/* título de la primera columna: el nombre de la base */
static void set_base_title(void)
{
    char buf[48];
    switch (a_base) {
    case 2:  g_strlcpy(buf, T("Binario"), sizeof buf); break;
    case 8:  g_strlcpy(buf, T("Octal"), sizeof buf); break;
    case 10: g_strlcpy(buf, T("Decimal"), sizeof buf); break;
    case 16: g_strlcpy(buf, T("Hexadecimal"), sizeof buf); break;
    default: snprintf(buf, sizeof buf, T("Base %d"), a_base); break;
    }
    gtk_tree_view_column_set_title(a_col0, buf);
}

/* fila elegida, o -1 */
static int selected_row(void)
{
    GtkTreeModel *m;
    GtkTreeIter it;
    if (!gtk_tree_selection_get_selected(gtk_tree_view_get_selection(GTK_TREE_VIEW(a_view)), &m, &it)) return -1;
    int code;
    gtk_tree_model_get(m, &it, COL_DEC, &code, -1);
    return code;
}

/* elige y muestra la fila code */
static void select_row(int code)
{
    GtkTreePath *p = gtk_tree_path_new_from_indices(code, -1);
    gtk_tree_selection_select_path(gtk_tree_view_get_selection(GTK_TREE_VIEW(a_view)), p);
    gtk_tree_view_scroll_to_cell(GTK_TREE_VIEW(a_view), p, NULL, TRUE, 0.5f, 0.0f);
    gtk_tree_path_free(p);
}

/* llena la lista con los 128 códigos en la base del modo actual, conservando el elegido */
static void fill(void)
{
    int keep = selected_row();
    a_base = app_input_base();
    gtk_list_store_clear(a_store);
    for (int code = 0; code < ASCII_COUNT; code++) {
        char cb[64], ch[16];
        ascii_code_text(code, a_base, cb, sizeof cb);
        ascii_char_text(code, ch, sizeof ch);
        GtkTreeIter it;
        gtk_list_store_append(a_store, &it);
        gtk_list_store_set(a_store, &it, COL_CODE, cb, COL_DEC, code, COL_CHAR, ch,
                           COL_DESC, T(ascii_description(code)), -1);
    }
    set_base_title();
    select_row(keep >= 0 ? keep : 'A');
}

/* escribe el código elegido en la calculadora (en la base de la lista) */
static void insert_selected(void)
{
    int code = selected_row();
    if (code < 0) return;
    if (a_base != app_input_base()) fill();   /* el modo cambió: la lista está en otra base */
    char b[64];
    ascii_code_text(code, a_base, b, sizeof b);
    gtk_window_present(GTK_WINDOW(g.main));
    app_insert(b);
}

static void on_activated(GtkTreeView *v, GtkTreePath *p, GtkTreeViewColumn *c, gpointer ud)
{
    (void)v; (void)p; (void)c; (void)ud;
    insert_selected();
}

static void on_insert(GtkButton *b, gpointer ud) { (void)b; (void)ud; insert_selected(); }
static void on_close(GtkButton *b, gpointer ud)  { (void)b; (void)ud; gtk_widget_destroy(g.ascii); }

static gboolean on_key(GtkWidget *w, GdkEventKey *ev, gpointer ud)
{
    (void)ud;
    if (ev->keyval == GDK_KEY_Escape) { gtk_widget_destroy(w); return TRUE; }
    return FALSE;
}

void ascii_relabel(void)
{
    if (g.ascii) fill();   /* descripciones y nombre de la base en el idioma nuevo */
}

void ascii_mode_changed(void)
{
    if (g.ascii && a_base != app_input_base()) fill();
}

/* columna de texto; xalign 1 = a la derecha */
static GtkTreeViewColumn *add_column(const char *title, int col, float xalign, int mono)
{
    GtkCellRenderer *r = gtk_cell_renderer_text_new();
    g_object_set(r, "xalign", xalign, NULL);
    if (mono) g_object_set(r, "family", "monospace", NULL);
    GtkTreeViewColumn *c = gtk_tree_view_column_new_with_attributes(title, r, "text", col, NULL);
    if (title) tr_column(c, title);
    gtk_tree_view_column_set_resizable(c, TRUE);
    gtk_tree_view_append_column(GTK_TREE_VIEW(a_view), c);
    return c;
}

/* abre la tabla ASCII (o la trae al frente) */
void ascii_show(void)
{
    if (g.ascii) {
        ascii_mode_changed();
        gtk_window_present(GTK_WINDOW(g.ascii));
        return;
    }
    GtkWidget *win = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    g.ascii = win;
    tr_widget(win, "Tabla ASCII — AmazingCalc");
    gtk_window_set_default_size(GTK_WINDOW(win), 520, 560);
    gtk_window_set_transient_for(GTK_WINDOW(win), GTK_WINDOW(g.main));
    gtk_window_set_destroy_with_parent(GTK_WINDOW(win), TRUE);
    g_signal_connect_swapped(win, "destroy", G_CALLBACK(g_nullify_pointer), &g.ascii);
    g_signal_connect(win, "key-press-event", G_CALLBACK(on_key), NULL);

    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    gtk_container_set_border_width(GTK_CONTAINER(box), 10);
    gtk_container_add(GTK_CONTAINER(win), box);

    a_store = gtk_list_store_new(N_COLS, G_TYPE_STRING, G_TYPE_INT, G_TYPE_STRING, G_TYPE_STRING);
    a_view = gtk_tree_view_new_with_model(GTK_TREE_MODEL(a_store));
    tr_tooltip(a_view, "Códigos 0-127 en la base del modo. Doble clic o Enter escribe el código en la calculadora.");
    g_object_unref(a_store);
    gtk_tree_view_set_grid_lines(GTK_TREE_VIEW(a_view), GTK_TREE_VIEW_GRID_LINES_HORIZONTAL);
    a_col0 = add_column(NULL, COL_CODE, 0.0f, 1);
    add_column("Decimal", COL_DEC, 1.0f, 1);
    add_column("Carácter", COL_CHAR, 1.0f, 1);
    add_column("Descripción", COL_DESC, 0.0f, 0);
    g_signal_connect(a_view, "row-activated", G_CALLBACK(on_activated), NULL);
    GtkWidget *sc = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(sc), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_scrolled_window_set_shadow_type(GTK_SCROLLED_WINDOW(sc), GTK_SHADOW_IN);
    gtk_container_add(GTK_CONTAINER(sc), a_view);
    gtk_box_pack_start(GTK_BOX(box), sc, TRUE, TRUE, 0);

    GtkWidget *note = gtk_label_new(NULL);
    tr_widget(note, "Doble clic o Enter: escribe el código en la calculadora, en la base del modo actual. "
                    "Los caracteres 0-31 y 127 son de control (^C = Ctrl+C).");
    gtk_label_set_line_wrap(GTK_LABEL(note), TRUE);
    gtk_label_set_xalign(GTK_LABEL(note), 0.0f);
    gtk_box_pack_start(GTK_BOX(box), note, FALSE, FALSE, 0);

    GtkWidget *bb = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    GtkWidget *close = gtk_button_new();
    tr_widget(close, "Cerrar");
    g_signal_connect(close, "clicked", G_CALLBACK(on_close), NULL);
    gtk_box_pack_end(GTK_BOX(bb), close, FALSE, FALSE, 0);
    GtkWidget *ins = gtk_button_new();
    tr_widget(ins, "&Insertar en la calculadora");
    tr_tooltip(ins, "Escribe el código elegido en la calculadora.");
    gtk_style_context_add_class(gtk_widget_get_style_context(ins), "suggested-action");
    g_signal_connect(ins, "clicked", G_CALLBACK(on_insert), NULL);
    gtk_box_pack_end(GTK_BOX(bb), ins, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(box), bb, FALSE, FALSE, 0);

    fill();
    gtk_widget_show_all(win);
    gtk_widget_grab_focus(a_view);
}
