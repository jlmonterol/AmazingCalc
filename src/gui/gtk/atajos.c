/* atajos.c — ventana de atajos de teclado (interfaz GTK): lista las órdenes, agrupadas, con su
 * atajo; Cambiar espera la combinación nueva (Ctrl, Alt o Mayús con una letra o un número, o
 * F1-F12), Quitar la deja sin atajo y Valores de fábrica vuelve a los de siempre. Los atajos
 * (../common/atajos.c) se guardan en ventana.ini al cerrar AmazingCalc. */
#include "gui.h"

#include <stdio.h>
#include <string.h>

enum { COL_GROUP, COL_LABEL, COL_KEYS, COL_CMD, N_COLS };

static GtkWidget *s_view, *s_note;
static GtkListStore *s_store;
static int capturing = -1;   /* orden que espera su atajo nuevo (-1 = ninguna) */

static void note_default(void)
{
    gtk_label_set_text(GTK_LABEL(s_note), T("Elija una orden y pulse Cambiar (o doble clic); luego pulse la combinación nueva. "
                                            "Use Ctrl o Alt con una letra o un número, o una tecla F1-F12."));
}

/* orden de la fila elegida, o -1 */
static int selected_cmd(void)
{
    GtkTreeModel *m;
    GtkTreeIter it;
    if (!gtk_tree_selection_get_selected(gtk_tree_view_get_selection(GTK_TREE_VIEW(s_view)), &m, &it)) return -1;
    int c;
    gtk_tree_model_get(m, &it, COL_CMD, &c, -1);
    return c;
}

/* llena la lista (el grupo sólo en la primera orden de cada grupo), conservando la elegida */
static void fill(void)
{
    int keep = selected_cmd();
    gtk_list_store_clear(s_store);
    const char *last_group = "";
    for (int c = 0; c < CMD_COUNT; c++) {
        char sc[64];
        sc_text(sc_get((CmdId)c), sc, sizeof sc);
        GtkTreeIter it;
        gtk_list_store_append(s_store, &it);
        gtk_list_store_set(s_store, &it,
                           COL_GROUP, strcmp(CMDS[c].group, last_group) ? T(CMDS[c].group) : "",
                           COL_LABEL, T(CMDS[c].label),
                           COL_KEYS, c == capturing ? T("(pulse la combinación...)") : sc,
                           COL_CMD, c, -1);
        last_group = CMDS[c].group;
    }
    GtkTreePath *p = gtk_tree_path_new_from_indices(keep >= 0 ? keep : 0, -1);
    gtk_tree_selection_select_path(gtk_tree_view_get_selection(GTK_TREE_VIEW(s_view)), p);
    gtk_tree_view_scroll_to_cell(GTK_TREE_VIEW(s_view), p, NULL, FALSE, 0, 0);
    gtk_tree_path_free(p);
}

static void stop_capture(void)
{
    capturing = -1;
    fill();
    note_default();
}

/* espera la combinación nueva para la orden elegida */
static void start_capture(void)
{
    int c = selected_cmd();
    if (c < 0) return;
    capturing = c;
    fill();
    char msg[300];
    snprintf(msg, sizeof msg, T("Pulse la combinación nueva para «%s» (Esc cancela)."), T(CMDS[c].label));
    gtk_label_set_text(GTK_LABEL(s_note), msg);
    gtk_widget_grab_focus(s_view);
}

/* cambia el atajo de cmd, avisando si ya era el de otra orden (que se queda sin atajo) */
static void assign(int cmd, Shortcut s)
{
    int other = sc_find(s);
    if (other >= 0 && other != cmd) {
        char sc[64], msg[600];
        sc_text(s, sc, sizeof sc);
        snprintf(msg, sizeof msg, T("%s ya es el atajo de «%s». ¿Pasarlo a «%s»?"), sc, T(CMDS[other].label), T(CMDS[cmd].label));
        GtkWidget *d = gtk_message_dialog_new(GTK_WINDOW(g.shortcuts), GTK_DIALOG_MODAL, GTK_MESSAGE_QUESTION,
                                              GTK_BUTTONS_NONE, "%s", msg);
        app_yes_no_buttons(d);
        gtk_window_set_title(GTK_WINDOW(d), T("Atajos de teclado"));
        int yes = gtk_dialog_run(GTK_DIALOG(d)) == GTK_RESPONSE_YES;
        gtk_widget_destroy(d);
        if (!yes) return;
    }
    sc_set((CmdId)cmd, s);
    app_shortcuts_changed();
}

/* teclas de la ventana: mientras se espera una combinación, todas son para ella */
static gboolean on_key(GtkWidget *w, GdkEventKey *ev, gpointer ud)
{
    (void)ud;
    if (capturing < 0) {
        if (ev->keyval == GDK_KEY_Escape) { gtk_widget_destroy(w); return TRUE; }
        if (ev->keyval == GDK_KEY_F2) { start_capture(); return TRUE; }
        return FALSE;
    }
    if (ev->is_modifier) return TRUE;   /* sólo un modificador: se sigue esperando */
    if (ev->keyval == GDK_KEY_Escape && !(ev->state & (GDK_CONTROL_MASK | GDK_SHIFT_MASK | GDK_MOD1_MASK))) {
        stop_capture();
        return TRUE;
    }
    Shortcut s = sc_from_event(ev);
    if (!s.key) {
        gtk_label_set_text(GTK_LABEL(s_note), T("Esa tecla no se puede usar: elija una letra, un número o F1-F12 (Esc cancela)."));
        return TRUE;
    }
    if (!sc_allowed(s)) {
        gtk_label_set_text(GTK_LABEL(s_note), T("Use Ctrl o Alt con la letra o el número (si no, se escribiría en la calculadora), o una tecla F1-F12."));
        return TRUE;
    }
    int cmd = capturing;
    capturing = -1;
    assign(cmd, s);
    fill();
    note_default();
    return TRUE;
}

static void on_activated(GtkTreeView *v, GtkTreePath *p, GtkTreeViewColumn *c, gpointer ud)
{
    (void)v; (void)p; (void)c; (void)ud;
    if (capturing < 0) start_capture();
}

static void on_change(GtkButton *b, gpointer ud) { (void)b; (void)ud; start_capture(); }

static void on_remove(GtkButton *b, gpointer ud)
{
    (void)b; (void)ud;
    int c = selected_cmd();
    if (c < 0) return;
    Shortcut none = { 0, 0 };
    sc_set((CmdId)c, none);
    app_shortcuts_changed();
    stop_capture();
}

static void on_defaults(GtkButton *b, gpointer ud)
{
    (void)b; (void)ud;
    GtkWidget *d = gtk_message_dialog_new(GTK_WINDOW(g.shortcuts), GTK_DIALOG_MODAL, GTK_MESSAGE_QUESTION,
                                          GTK_BUTTONS_NONE, "%s", T("¿Volver a los atajos de teclado de fábrica?"));
    app_yes_no_buttons(d);
    gtk_window_set_title(GTK_WINDOW(d), T("Atajos de teclado"));
    int yes = gtk_dialog_run(GTK_DIALOG(d)) == GTK_RESPONSE_YES;
    gtk_widget_destroy(d);
    if (!yes) return;
    sc_reset_all();
    app_shortcuts_changed();
    stop_capture();
}

static void on_close(GtkButton *b, gpointer ud) { (void)b; (void)ud; gtk_widget_destroy(g.shortcuts); }

void shortcuts_relabel(void)
{
    if (!g.shortcuts) return;
    fill();
    if (capturing < 0) note_default();
}

static void on_destroy(GtkWidget *w, gpointer ud)
{
    (void)w; (void)ud;
    g.shortcuts = NULL;
    capturing = -1;
}

static GtkWidget *button(const char *label, GCallback cb)
{
    GtkWidget *b = gtk_button_new();
    tr_widget(b, label);
    /* la misma ayuda que en Windows */
    if (!strcmp(label, "&Cambiar...")) tr_tooltip(b, "Pulse la combinación de teclas nueva para la orden elegida.");
    else if (!strcmp(label, "&Quitar")) tr_tooltip(b, "Deja la orden elegida sin atajo.");
    else if (!strcmp(label, "&Valores de fábrica")) tr_tooltip(b, "Vuelve a poner todos los atajos como vienen de fábrica.");
    g_signal_connect(b, "clicked", cb, NULL);
    return b;
}

static void add_column(const char *title, int col, int expand)
{
    GtkCellRenderer *r = gtk_cell_renderer_text_new();
    GtkTreeViewColumn *c = gtk_tree_view_column_new_with_attributes(title, r, "text", col, NULL);
    tr_column(c, title);
    gtk_tree_view_column_set_expand(c, expand);
    gtk_tree_view_column_set_resizable(c, TRUE);
    gtk_tree_view_append_column(GTK_TREE_VIEW(s_view), c);
}

/* abre la ventana de atajos (o la trae al frente) */
void shortcuts_show(void)
{
    if (g.shortcuts) {
        gtk_window_present(GTK_WINDOW(g.shortcuts));
        return;
    }
    GtkWidget *win = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    g.shortcuts = win;
    capturing = -1;
    tr_widget(win, "Atajos de teclado — AmazingCalc");
    gtk_window_set_default_size(GTK_WINDOW(win), 560, 600);
    gtk_window_set_transient_for(GTK_WINDOW(win), GTK_WINDOW(g.main));
    gtk_window_set_destroy_with_parent(GTK_WINDOW(win), TRUE);
    g_signal_connect(win, "destroy", G_CALLBACK(on_destroy), NULL);
    g_signal_connect(win, "key-press-event", G_CALLBACK(on_key), NULL);

    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    gtk_container_set_border_width(GTK_CONTAINER(box), 10);
    gtk_container_add(GTK_CONTAINER(win), box);

    s_store = gtk_list_store_new(N_COLS, G_TYPE_STRING, G_TYPE_STRING, G_TYPE_STRING, G_TYPE_INT);
    s_view = gtk_tree_view_new_with_model(GTK_TREE_MODEL(s_store));
    tr_tooltip(s_view, "Órdenes y sus atajos. Doble clic cambia el atajo de la orden elegida.");
    g_object_unref(s_store);
    gtk_tree_view_set_enable_search(GTK_TREE_VIEW(s_view), FALSE);   /* las letras son para el atajo */
    add_column("Grupo", COL_GROUP, 0);
    add_column("Orden", COL_LABEL, 1);
    add_column("Atajo", COL_KEYS, 0);
    g_signal_connect(s_view, "row-activated", G_CALLBACK(on_activated), NULL);
    GtkWidget *sc = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(sc), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_scrolled_window_set_shadow_type(GTK_SCROLLED_WINDOW(sc), GTK_SHADOW_IN);
    gtk_container_add(GTK_CONTAINER(sc), s_view);
    gtk_box_pack_start(GTK_BOX(box), sc, TRUE, TRUE, 0);

    s_note = gtk_label_new("");
    gtk_label_set_line_wrap(GTK_LABEL(s_note), TRUE);
    gtk_label_set_xalign(GTK_LABEL(s_note), 0.0f);
    gtk_box_pack_start(GTK_BOX(box), s_note, FALSE, FALSE, 0);

    GtkWidget *bb = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_box_pack_start(GTK_BOX(bb), button("&Cambiar...", G_CALLBACK(on_change)), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(bb), button("&Quitar", G_CALLBACK(on_remove)), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(bb), button("&Valores de fábrica", G_CALLBACK(on_defaults)), FALSE, FALSE, 0);
    gtk_box_pack_end(GTK_BOX(bb), button("Cerrar", G_CALLBACK(on_close)), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(box), bb, FALSE, FALSE, 0);

    fill();
    note_default();
    gtk_widget_show_all(win);
    gtk_widget_grab_focus(s_view);
}
