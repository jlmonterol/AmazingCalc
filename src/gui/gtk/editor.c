/* editor.c — editor de programas (.ncp) de la interfaz GTK: área de código, botones
 * Ejecutar/Nuevo/Abrir/Guardar y panel con la salida de print() y el resultado.
 * Tab escribe 4 espacios y Enter repite la sangría (un nivel más tras func/if/while/for). */
#include "gui.h"

#include <stdlib.h>
#include <string.h>

static GtkWidget *e_view;          /* área de código */
static GtkWidget *e_out;           /* panel de salida */
static GtkWidget *e_file;          /* ruta del archivo, junto a los botones */
static GtkTextBuffer *e_buf, *e_outbuf;   /* textos del código y de la salida */
static char *file_path;            /* archivo abierto; NULL si el programa no se ha guardado */

/* programa de ejemplo de un editor nuevo (se traduce: ver textos.c) */
static const char *STARTER =
    "# Programa de AmazingCalc. Pulse F5 para ejecutarlo.\n"
    "# Las funciones y variables definidas aquí quedan disponibles en la calculadora.\n"
    "\n"
    "func cuadrado(x)\n"
    "    return x^2\n"
    "end\n"
    "\n"
    "for i = 1 to 5\n"
    "    print(i, cuadrado(i))\n"
    "end\n";

/* ---------- título y archivos ---------- */

/* nombre del archivo para mostrar (liberar con g_free) */
static char *display_name(void)
{
    return file_path ? g_filename_display_basename(file_path) : g_strdup(T("sin título"));
}

/* título "nombre * — Editor de programas" (el * indica cambios sin guardar) y ruta completa */
static void update_title(void)
{
    if (!g.editor) return;
    char *name = display_name();
    char *t = g_strdup_printf("%s%s — %s", name, gtk_text_buffer_get_modified(e_buf) ? " *" : "", T("Editor de programas"));
    gtk_window_set_title(GTK_WINDOW(g.editor), t);
    char *full = file_path ? g_filename_display_name(file_path) : g_strdup(T("(programa nuevo, sin guardar)"));
    gtk_label_set_text(GTK_LABEL(e_file), full);
    g_free(full);
    g_free(t);
    g_free(name);
}

/* todo el texto de un búfer (liberar con g_free) */
static char *buffer_text(GtkTextBuffer *b)
{
    GtkTextIter s, e;
    gtk_text_buffer_get_bounds(b, &s, &e);
    return gtk_text_buffer_get_text(b, &s, &e, FALSE);
}

/* pone el código en el editor y recuerda de qué archivo viene (NULL: nuevo) */
static void set_code(const char *text, const char *path)
{
    gtk_text_buffer_set_text(e_buf, text, -1);
    GtkTextIter start;
    gtk_text_buffer_get_start_iter(e_buf, &start);
    gtk_text_buffer_place_cursor(e_buf, &start);
    g_free(file_path);
    file_path = path ? g_strdup(path) : NULL;
    gtk_text_buffer_set_modified(e_buf, FALSE);
    update_title();
}

/* abre un .ncp (UTF-8, con o sin BOM; los \r se quitan); 0 si falla */
static int load_file(const char *path)
{
    char *data;
    gsize len;
    GError *err = NULL;
    if (!g_file_get_contents(path, &data, &len, &err)) {
        app_message(g.editor, GTK_MESSAGE_WARNING, T("No se pudo abrir el archivo."), err->message);
        g_error_free(err);
        return 0;
    }
    const char *s = data;
    if (len >= 3 && (unsigned char)s[0] == 0xEF && (unsigned char)s[1] == 0xBB && (unsigned char)s[2] == 0xBF) s += 3;
    if (!g_utf8_validate(s, -1, NULL)) {
        app_message(g.editor, GTK_MESSAGE_WARNING, T("No se pudo abrir el archivo."),
                    T("El archivo no está guardado en UTF-8."));
        g_free(data);
        return 0;
    }
    GString *t = g_string_sized_new(len);
    for (const char *p = s; *p; p++) if (*p != '\r') g_string_append_c(t, *p);
    set_code(t->str, path);
    g_string_free(t, TRUE);
    g_free(data);
    return 1;
}

/* guarda el código en path y lo toma como archivo actual; 0 si falla */
static int write_file(const char *path)
{
    char *text = buffer_text(e_buf);
    GError *err = NULL;
    int ok = g_file_set_contents(path, text, -1, &err);
    g_free(text);
    if (!ok) {
        app_message(g.editor, GTK_MESSAGE_WARNING, T("No se pudo guardar el archivo."), err->message);
        g_error_free(err);
        return 0;
    }
    if (path != file_path) {
        char *copy = g_strdup(path);
        g_free(file_path);
        file_path = copy;
    }
    gtk_text_buffer_set_modified(e_buf, FALSE);
    update_title();
    return 1;
}

/* diálogo Abrir (save = 0) o Guardar (save = 1); devuelve la ruta elegida (liberar con g_free) o NULL */
static char *choose_file(int save)
{
    GtkWidget *d = gtk_file_chooser_dialog_new(T(save ? "Guardar programa" : "Abrir programa"), GTK_WINDOW(g.editor),
                                               save ? GTK_FILE_CHOOSER_ACTION_SAVE : GTK_FILE_CHOOSER_ACTION_OPEN,
                                               TG("&Cancelar"), GTK_RESPONSE_CANCEL,
                                               TG(save ? "&Guardar" : "&Abrir"), GTK_RESPONSE_ACCEPT, NULL);
    GtkFileChooser *fc = GTK_FILE_CHOOSER(d);
    app_add_ncp_filter(fc);
    if (save) {
        gtk_file_chooser_set_do_overwrite_confirmation(fc, TRUE);
        if (file_path) gtk_file_chooser_set_filename(fc, file_path);
        else gtk_file_chooser_set_current_name(fc, T("programa.ncp"));
    }
    char *path = NULL;
    if (gtk_dialog_run(GTK_DIALOG(d)) == GTK_RESPONSE_ACCEPT) path = gtk_file_chooser_get_filename(fc);
    gtk_widget_destroy(d);
    if (path && save) {
        char *base = g_path_get_basename(path);
        if (!strchr(base, '.')) {   /* sin extensión: se agrega .ncp */
            char *p = g_strconcat(path, ".ncp", NULL);
            g_free(path);
            path = p;
        }
        g_free(base);
    }
    return path;
}

/* Guardar (as = 0: en el mismo archivo si ya tiene uno) o Guardar como (as = 1); 0 si no se guardó */
static int save(int as)
{
    if (!as && file_path) return write_file(file_path);
    char *path = choose_file(1);
    if (!path) return 0;
    int ok = write_file(path);
    g_free(path);
    return ok;
}

/* si hay cambios sin guardar pregunta Guardar / No guardar / Cancelar; 0 si el usuario cancela */
int editor_confirm_close(void)
{
    if (!g.editor || !gtk_text_buffer_get_modified(e_buf)) return 1;
    char *name = display_name();
    char *question = g_strdup_printf(T("¿Guardar los cambios en %s?"), name);
    GtkWidget *d = gtk_message_dialog_new(GTK_WINDOW(g.editor), GTK_DIALOG_MODAL, GTK_MESSAGE_QUESTION,
                                          GTK_BUTTONS_NONE, "%s", question);
    g_free(question);
    g_free(name);
    gtk_message_dialog_format_secondary_text(GTK_MESSAGE_DIALOG(d), "%s", T("Si no los guarda, se perderán."));
    gtk_dialog_add_buttons(GTK_DIALOG(d), TG("&No guardar"), GTK_RESPONSE_NO, TG("&Cancelar"), GTK_RESPONSE_CANCEL,
                           TG("&Guardar"), GTK_RESPONSE_YES, NULL);
    gtk_dialog_set_default_response(GTK_DIALOG(d), GTK_RESPONSE_YES);
    int r = gtk_dialog_run(GTK_DIALOG(d));
    gtk_widget_destroy(d);
    if (r == GTK_RESPONSE_YES) return save(0);
    return r == GTK_RESPONSE_NO;
}

/* ---------- ejecución ---------- */

/* agrega una línea al panel de salida (al historial si el editor está cerrado) */
void editor_append_output(const char *text)
{
    if (!g.editor) { app_print_line(text); return; }
    GtkTextIter end;
    gtk_text_buffer_get_end_iter(e_outbuf, &end);
    char *valid = g_utf8_make_valid(text, -1);
    gtk_text_buffer_insert(e_outbuf, &end, valid, -1);
    gtk_text_buffer_insert(e_outbuf, &end, "\n", -1);
    g_free(valid);
    gtk_text_view_scroll_to_mark(GTK_TEXT_VIEW(e_out), gtk_text_buffer_get_mark(e_outbuf, "fin"), 0, FALSE, 0, 0);
}

/* selecciona la línea indicada en un mensaje de error "... (línea N...)" o "(line N...)" */
static void select_error_line(const char *err)
{
    const char *p = strstr(err, "línea ");
    size_t skip = strlen("línea ");
    if (!p) { p = strstr(err, "line "); skip = strlen("line "); }
    if (!p) return;
    int line = atoi(p + skip);
    if (line < 1 || line > gtk_text_buffer_get_line_count(e_buf)) return;
    GtkTextIter s, e;
    gtk_text_buffer_get_iter_at_line(e_buf, &s, line - 1);
    e = s;
    if (!gtk_text_iter_ends_line(&e)) gtk_text_iter_forward_to_line_end(&e);
    gtk_text_buffer_select_range(e_buf, &s, &e);
    gtk_text_view_scroll_to_mark(GTK_TEXT_VIEW(e_view), gtk_text_buffer_get_insert(e_buf), 0.1, FALSE, 0, 0);
}

/* ejecuta todo el código; la salida va al panel y el error, si lo hay, se marca en el código */
static void run_program(void)
{
    char *src = buffer_text(e_buf);
    gtk_text_buffer_set_text(e_outbuf, "", -1);

    GdkWindow *gw = gtk_widget_get_window(g.editor);
    GdkCursor *wait = gdk_cursor_new_from_name(gdk_window_get_display(gw), "wait");
    gdk_window_set_cursor(gw, wait);
    gdk_display_flush(gdk_window_get_display(gw));

    char out[1024], err[512];
    /* los programas se escriben en decimal, como los archivos .ncp, aunque la calculadora esté en hexadecimal */
    int in_base = calc_get_input_base(g.calc);
    calc_set_input_base(g.calc, 10);
    g.print_target = PRINT_EDITOR;
    CalcStatus st = calc_eval_text(g.calc, src, out, sizeof out, err, sizeof err);
    g.print_target = PRINT_MAIN;
    calc_set_input_base(g.calc, in_base);

    gdk_window_set_cursor(gw, NULL);
    if (wait) g_object_unref(wait);

    char *line;
    switch (st) {
    case CALC_VALUE:   line = g_strdup_printf("= %s", out); break;
    case CALC_TEXT:    line = g_strdup_printf("= \"%s\"", out); break;
    case CALC_NOVALUE: line = g_strdup_printf("✓ %s", T("Programa ejecutado.")); break;
    default:           line = g_strdup_printf("✗ %s: %s", T("Error"), err); break;
    }
    editor_append_output(line);
    g_free(line);
    g_free(src);
    gtk_widget_grab_focus(e_view);
    if (st == CALC_ERROR) select_error_line(err);
    app_after_run();
}

/* ---------- edición: Tab, sangría automática ---------- */

/* 1 si la línea abre un bloque (func, if, elif, else, while, for): la siguiente lleva más sangría */
static int starts_block(const char *line)
{
    while (*line == ' ' || *line == '\t') line++;
    static const char *const kw[] = { "func", "if", "elif", "else", "while", "for", NULL };
    for (int i = 0; kw[i]; i++) {
        size_t n = strlen(kw[i]);
        if (strncmp(line, kw[i], n) == 0 && (line[n] == 0 || line[n] == ' ' || line[n] == '(' || line[n] == '\t'))
            return 1;
    }
    return 0;
}

/* teclas del área de código: Tab (4 espacios) y Enter (sangría automática) */
static gboolean on_code_key(GtkWidget *w, GdkEventKey *ev, gpointer ud)
{
    (void)ud;
    guint mods = ev->state & gtk_accelerator_get_default_mod_mask();
    if (ev->keyval == GDK_KEY_Tab && mods == 0) {
        gtk_text_buffer_begin_user_action(e_buf);
        gtk_text_buffer_delete_selection(e_buf, TRUE, TRUE);
        gtk_text_buffer_insert_at_cursor(e_buf, "    ", -1);
        gtk_text_buffer_end_user_action(e_buf);
        return TRUE;
    }
    if ((ev->keyval == GDK_KEY_Return || ev->keyval == GDK_KEY_KP_Enter) && mods == 0) {
        /* copia la sangría de la línea actual y agrega un nivel tras func/if/while/for */
        gtk_text_buffer_begin_user_action(e_buf);
        gtk_text_buffer_delete_selection(e_buf, TRUE, TRUE);
        GtkTextIter cur, start;
        gtk_text_buffer_get_iter_at_mark(e_buf, &cur, gtk_text_buffer_get_insert(e_buf));
        start = cur;
        gtk_text_iter_set_line_offset(&start, 0);
        char *before = gtk_text_buffer_get_text(e_buf, &start, &cur, FALSE);
        GString *ins = g_string_new("\n");
        for (const char *p = before; *p == ' ' || *p == '\t'; p++) g_string_append_c(ins, *p);
        if (starts_block(before)) g_string_append(ins, "    ");
        gtk_text_buffer_insert_at_cursor(e_buf, ins->str, -1);
        gtk_text_buffer_end_user_action(e_buf);
        gtk_text_view_scroll_mark_onscreen(GTK_TEXT_VIEW(w), gtk_text_buffer_get_insert(e_buf));
        g_string_free(ins, TRUE);
        g_free(before);
        return TRUE;
    }
    return FALSE;
}

/* ---------- comandos ---------- */

static void cmd_run(GtkButton *b, gpointer ud) { (void)b; (void)ud; run_program(); }

/* botón Nuevo (Ctrl+N): programa vacío, tras preguntar por los cambios */
static void cmd_new(GtkButton *b, gpointer ud)
{
    (void)b; (void)ud;
    if (editor_confirm_close()) set_code("", NULL);
    gtk_widget_grab_focus(e_view);
}

/* botón Abrir (Ctrl+O) */
static void cmd_open(GtkButton *b, gpointer ud)
{
    (void)b; (void)ud;
    if (editor_confirm_close()) {
        char *path = choose_file(0);
        if (path) { load_file(path); g_free(path); }
    }
    gtk_widget_grab_focus(e_view);
}

static void cmd_save(GtkButton *b, gpointer ud)    { (void)b; (void)ud; save(0); gtk_widget_grab_focus(e_view); }
static void cmd_save_as(GtkButton *b, gpointer ud) { (void)b; (void)ud; save(1); gtk_widget_grab_focus(e_view); }

/* atajos de la ventana: se atienden antes que el control con el foco */
static gboolean on_editor_key(GtkWidget *w, GdkEventKey *ev, gpointer ud)
{
    (void)w; (void)ud;
    guint mods = ev->state & gtk_accelerator_get_default_mod_mask();
    guint key = gdk_keyval_to_lower(ev->keyval);
    if (key == GDK_KEY_F5 && mods == 0) { run_program(); return TRUE; }
    if (mods == GDK_CONTROL_MASK) {
        if (key == GDK_KEY_s) { cmd_save(NULL, NULL); return TRUE; }
        if (key == GDK_KEY_o) { cmd_open(NULL, NULL); return TRUE; }
        if (key == GDK_KEY_n) { cmd_new(NULL, NULL); return TRUE; }
    }
    if (mods == (GDK_CONTROL_MASK | GDK_SHIFT_MASK) && key == GDK_KEY_s) { cmd_save_as(NULL, NULL); return TRUE; }
    return FALSE;
}

/* el código cambió o se guardó: actualiza el * del título */
static void on_modified_changed(GtkTextBuffer *b, gpointer ud)
{
    (void)b; (void)ud;
    update_title();
}

/* al cerrar el editor: pregunta por los cambios sin guardar */
static gboolean on_editor_delete(GtkWidget *w, GdkEvent *ev, gpointer ud)
{
    (void)w; (void)ev; (void)ud;
    return !editor_confirm_close();   /* TRUE = no cerrar */
}

/* el editor se cerró */
static void on_editor_destroy(GtkWidget *w, gpointer ud)
{
    (void)w; (void)ud;
    g.editor = NULL;
}

/* ---------- ventana ---------- */

/* botón de la barra superior, con texto y ayuda emergente traducibles */
static GtkWidget *tool_button(GtkWidget *box, const char *label, const char *tip, GCallback cb)
{
    GtkWidget *b = gtk_button_new();
    tr_widget(b, label);
    tr_tooltip(b, tip);
    gtk_widget_set_focus_on_click(b, FALSE);
    g_signal_connect(b, "clicked", cb, NULL);
    gtk_box_pack_start(GTK_BOX(box), b, FALSE, FALSE, 0);
    return b;
}

/* pone un control dentro de un área con barras de desplazamiento */
static GtkWidget *scrolled(GtkWidget *child)
{
    GtkWidget *s = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_shadow_type(GTK_SCROLLED_WINDOW(s), GTK_SHADOW_IN);
    gtk_container_add(GTK_CONTAINER(s), child);
    return s;
}

/* cambio de idioma: título y ruta del archivo */
void editor_relabel(void)
{
    update_title();
}

/* abre la ventana del editor (o la trae al frente si ya está abierta) */
void editor_show(void)
{
    if (g.editor) {
        gtk_window_present(GTK_WINDOW(g.editor));
        return;
    }
    g.editor = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_default_size(GTK_WINDOW(g.editor), 760, 600);
    g_signal_connect(g.editor, "key-press-event", G_CALLBACK(on_editor_key), NULL);
    g_signal_connect(g.editor, "delete-event", G_CALLBACK(on_editor_delete), NULL);
    g_signal_connect(g.editor, "destroy", G_CALLBACK(on_editor_destroy), NULL);

    GtkWidget *vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
    gtk_container_set_border_width(GTK_CONTAINER(vbox), 8);
    gtk_container_add(GTK_CONTAINER(g.editor), vbox);

    GtkWidget *bar = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    GtkWidget *run = tool_button(bar, "▶  &Ejecutar (F5)", "Ejecuta el programa (F5). Lo que define queda disponible en la calculadora.", G_CALLBACK(cmd_run));
    gtk_style_context_add_class(gtk_widget_get_style_context(run), "suggested-action");
    tool_button(bar, "&Nuevo", "Empieza un programa nuevo.", G_CALLBACK(cmd_new));
    tool_button(bar, "&Abrir...", "Abre un programa .ncp.", G_CALLBACK(cmd_open));
    tool_button(bar, "&Guardar", "Guarda el programa (Ctrl+S).", G_CALLBACK(cmd_save));
    tool_button(bar, "Guardar &como...", "Guarda el programa con otro nombre.", G_CALLBACK(cmd_save_as));
    e_file = gtk_label_new("");
    gtk_label_set_ellipsize(GTK_LABEL(e_file), PANGO_ELLIPSIZE_MIDDLE);
    gtk_label_set_xalign(GTK_LABEL(e_file), 0.0f);
    gtk_widget_set_margin_start(e_file, 6);
    gtk_box_pack_start(GTK_BOX(bar), e_file, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(vbox), bar, FALSE, FALSE, 0);

    e_view = gtk_text_view_new();
    gtk_text_view_set_monospace(GTK_TEXT_VIEW(e_view), TRUE);
    gtk_text_view_set_left_margin(GTK_TEXT_VIEW(e_view), 4);
    gtk_text_view_set_top_margin(GTK_TEXT_VIEW(e_view), 2);
    e_buf = gtk_text_view_get_buffer(GTK_TEXT_VIEW(e_view));
    g_signal_connect(e_view, "key-press-event", G_CALLBACK(on_code_key), NULL);
    g_signal_connect(e_buf, "modified-changed", G_CALLBACK(on_modified_changed), NULL);

    e_out = gtk_text_view_new();
    gtk_text_view_set_monospace(GTK_TEXT_VIEW(e_out), TRUE);
    gtk_text_view_set_editable(GTK_TEXT_VIEW(e_out), FALSE);
    gtk_text_view_set_cursor_visible(GTK_TEXT_VIEW(e_out), FALSE);
    gtk_text_view_set_left_margin(GTK_TEXT_VIEW(e_out), 4);
    e_outbuf = gtk_text_view_get_buffer(GTK_TEXT_VIEW(e_out));
    GtkTextIter end;
    gtk_text_buffer_get_end_iter(e_outbuf, &end);
    gtk_text_buffer_create_mark(e_outbuf, "fin", &end, FALSE);

    GtkWidget *out_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
    GtkWidget *lbl = gtk_label_new(NULL);
    tr_widget(lbl, "Salida");
    gtk_label_set_xalign(GTK_LABEL(lbl), 0.0f);
    gtk_widget_set_margin_top(lbl, 4);
    gtk_box_pack_start(GTK_BOX(out_box), lbl, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(out_box), scrolled(e_out), TRUE, TRUE, 0);

    GtkWidget *paned = gtk_paned_new(GTK_ORIENTATION_VERTICAL);
    gtk_paned_pack1(GTK_PANED(paned), scrolled(e_view), TRUE, FALSE);
    gtk_paned_pack2(GTK_PANED(paned), out_box, FALSE, FALSE);
    gtk_paned_set_position(GTK_PANED(paned), 380);
    gtk_box_pack_start(GTK_BOX(vbox), paned, TRUE, TRUE, 0);

    set_code(T(STARTER), NULL);
    gtk_widget_show_all(g.editor);
    gtk_widget_grab_focus(e_view);
}
