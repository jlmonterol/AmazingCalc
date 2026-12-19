/* opciones.c — ventana Opciones (Herramientas > Opciones) de la interfaz GTK: idioma, tema y pantalla
 * (símbolo decimal, separador de miles, alineación, fuente y colores del resultado; las
 * opciones de pantalla están en ../common/pantalla.c), lógica, teclado horizontal, atajos de
 * teclado y valores de fábrica.
 * Los cambios se aplican al momento; la configuración se guarda al salir (ventana.ini). */
#include "gui.h"
#include "ayuda.h"
#include "monedas.h"
#include "modos.h"
#include "pantalla.h"

static GtkWidget *o_lang, *o_theme;            /* listas de idioma y de tema */
static GtkWidget *o_dec, *o_group, *o_align;   /* símbolo decimal, separador de miles, alineación */
static GtkWidget *o_font, *o_sample;           /* nombre de la fuente y ejemplo de número */
static GtkWidget *o_logic, *o_paren;           /* lógica de cálculo y Completar paréntesis */
static GtkWidget *o_horiz;                     /* Teclado horizontal */
static GtkWidget *o_curauto;                   /* tasas de las monedas al abrir */
static GtkWidget *o_help;                      /* Ayuda: globos y/o barra de estado */
static int o_filling;                          /* 1 mientras el programa llena las listas (no es el usuario) */

#define DEFAULT_SIZE 24   /* tamaño normal del resultado (ver .result en app.c) */

/* el usuario eligió otro idioma */
static void on_lang(GtkComboBox *c, gpointer ud)
{
    (void)ud;
    if (o_filling) return;
    int i = gtk_combo_box_get_active(c);
    if (i >= 0) app_set_language((CalcLang)i);
}

/* el usuario eligió otro tema */
static void on_theme(GtkComboBox *c, gpointer ud)
{
    (void)ud;
    if (o_filling) return;
    int i = gtk_combo_box_get_active(c);
    if (i >= 0 && i < THEME_COUNT) app_set_theme((ThemeId)i);
}

/* el usuario eligió otra lógica: algebraica, como se introduce o RPN */
static void on_logic(GtkComboBox *c, gpointer ud)
{
    (void)ud;
    if (o_filling) return;
    int i = gtk_combo_box_get_active(c);
    if (i >= 0 && i < LOGIC_COUNT) app_set_logic(i);
}

static void on_paren(GtkToggleButton *t, gpointer ud)
{
    (void)ud;
    if (o_filling) return;
    app_set_autoparen(gtk_toggle_button_get_active(t));
}

static void on_curauto(GtkToggleButton *t, gpointer ud)
{
    (void)ud;
    if (o_filling) return;
    cur_prefs.auto_daily = gtk_toggle_button_get_active(t);
    if (cur_due_today()) currency_update_start(1);   /* recién activada: la de hoy */
}

static void on_horiz(GtkToggleButton *t, gpointer ud)
{
    (void)ud;
    if (o_filling) return;
    app_set_landscape(gtk_toggle_button_get_active(t));
}

/* un botón con su ayuda (globo y barra de estado) */
static GtkWidget *tipped(GtkWidget *w, const char *es)
{
    tr_tooltip(w, es);
    return w;
}

/* el usuario eligió otra forma de ayuda (globos, barra de estado, ambas o ninguna) */
static void on_help(GtkComboBox *c, gpointer ud)
{
    (void)ud;
    if (o_filling) return;
    int i = gtk_combo_box_get_active(c);
    if (i >= 0 && i < HELP_COUNT) { help_mode = i; app_help_mode_changed(); }
}

static void on_shortcuts(GtkButton *b, gpointer ud) { (void)b; (void)ud; shortcuts_show(); }
static void on_factory(GtkButton *b, gpointer ud)   { (void)b; (void)ud; app_factory_reset(g.options); }

/* la lógica o los paréntesis cambiaron desde el menú de la calculadora */
void options_sync(void)
{
    if (!g.options) return;
    o_filling = 1;
    gtk_combo_box_set_active(GTK_COMBO_BOX(o_logic), g.logic);
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(o_paren), g.autoparen);
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(o_horiz), g.landscape);
    o_filling = 0;
}

/* Cerrar: devuelve antes el foco a la calculadora */
static void on_close(GtkButton *b, gpointer win)
{
    (void)b;
    if (g.main) gtk_window_present(GTK_WINDOW(g.main));
    gtk_widget_destroy(GTK_WIDGET(win));
}

/* nombre de la fuente del resultado y ejemplo de número con las opciones actuales */
static void update_sample(void)
{
    char buf[200], shown[80];
    if (disp.font[0]) snprintf(buf, sizeof buf, "%s, %d pt", disp.font, disp.font_size ? disp.font_size : DEFAULT_SIZE);
    else snprintf(buf, sizeof buf, "%s (%d pt)", T("Normal"), disp.font_size ? disp.font_size : DEFAULT_SIZE);
    gtk_label_set_text(GTK_LABEL(o_font), buf);
    disp_localize("-1234567.891", shown, sizeof shown);
    snprintf(buf, sizeof buf, "%s  %s", T("Ejemplo:"), shown);
    gtk_label_set_text(GTK_LABEL(o_sample), buf);
}

/* marca en las listas las opciones de pantalla actuales */
static void select_display(void)
{
    o_filling = 1;
    gtk_combo_box_set_active(GTK_COMBO_BOX(o_dec), disp.dec_comma ? 1 : 0);
    gtk_combo_box_set_active(GTK_COMBO_BOX(o_group), (int)disp.group);
    gtk_combo_box_set_active(GTK_COMBO_BOX(o_align), (int)disp.align);
    o_filling = 0;
    update_sample();
}

/* aplica un cambio de las opciones de pantalla a todas las ventanas */
static void display_changed(void)
{
    app_display_changed();   /* también corrige combinaciones imposibles (disp_fix) */
    select_display();
}

static void on_dec(GtkComboBox *c, gpointer ud)
{
    (void)ud;
    if (o_filling) return;
    disp.dec_comma = gtk_combo_box_get_active(c) == 1;
    display_changed();   /* el separador de miles cambia si era el mismo símbolo */
}

static void on_group(GtkComboBox *c, gpointer ud)
{
    (void)ud;
    if (o_filling) return;
    int i = gtk_combo_box_get_active(c);
    if (i < 0 || i >= GROUP_COUNT) return;
    disp.group = (DispGroup)i;
    /* el separador elegido manda: si es el símbolo decimal, éste pasa al otro */
    if (disp.group == GROUP_COMMA) disp.dec_comma = 0;
    if (disp.group == GROUP_DOT) disp.dec_comma = 1;
    display_changed();
}

static void on_align(GtkComboBox *c, gpointer ud)
{
    (void)ud;
    if (o_filling) return;
    int i = gtk_combo_box_get_active(c);
    if (i < 0) return;
    disp.align = (DispAlign)i;
    display_changed();
}

/* texto traducido sin la marca & de la letra de acceso (para títulos de diálogos) */
static void plain(const char *es, char *out, size_t sz)
{
    size_t n = 0;
    for (const char *p = T(es); *p && n + 1 < sz; p++)
        if (*p != '&') out[n++] = *p;
    out[n] = 0;
}

/* Fuente...: cuadro de fuentes de GTK */
static void on_font(GtkButton *b, gpointer ud)
{
    (void)b; (void)ud;
    char title[100], cur[100];
    plain("Fuente del resultado:", title, sizeof title);
    GtkWidget *dlg = gtk_font_chooser_dialog_new(title, GTK_WINDOW(g.options));
    snprintf(cur, sizeof cur, "%s %d", disp.font[0] ? disp.font : "Sans Bold", disp.font_size ? disp.font_size : DEFAULT_SIZE);
    gtk_font_chooser_set_font(GTK_FONT_CHOOSER(dlg), cur);
    if (gtk_dialog_run(GTK_DIALOG(dlg)) == GTK_RESPONSE_OK) {
        PangoFontDescription *fd = gtk_font_chooser_get_font_desc(GTK_FONT_CHOOSER(dlg));
        if (fd) {
            const char *fam = pango_font_description_get_family(fd);
            if (fam) g_strlcpy(disp.font, fam, sizeof disp.font);
            int size = pango_font_description_get_size(fd) / PANGO_SCALE;
            if (size >= 6 && size <= 72) disp.font_size = size;
            pango_font_description_free(fd);
        }
        display_changed();
    }
    gtk_widget_destroy(dlg);
}

/* Fuente normal */
static void on_font_default(GtkButton *b, gpointer ud)
{
    (void)b; (void)ud;
    disp.font[0] = 0;
    disp.font_size = 0;
    display_changed();
}

/* cuadro de colores de GTK; *color en 0xRRGGBB (DISP_COLOR_THEME: el del tema, def) */
static void choose_color(const char *label, unsigned *color, unsigned def)
{
    char title[100];
    plain(label, title, sizeof title);
    GtkWidget *dlg = gtk_color_chooser_dialog_new(title, GTK_WINDOW(g.options));
    gtk_color_chooser_set_use_alpha(GTK_COLOR_CHOOSER(dlg), FALSE);
    unsigned c = *color != DISP_COLOR_THEME ? *color : def;
    GdkRGBA rgba = { ((c >> 16) & 0xFF) / 255.0, ((c >> 8) & 0xFF) / 255.0, (c & 0xFF) / 255.0, 1.0 };
    gtk_color_chooser_set_rgba(GTK_COLOR_CHOOSER(dlg), &rgba);
    if (gtk_dialog_run(GTK_DIALOG(dlg)) == GTK_RESPONSE_OK) {
        gtk_color_chooser_get_rgba(GTK_COLOR_CHOOSER(dlg), &rgba);
        unsigned r = (unsigned)(rgba.red * 255 + 0.5), gr = (unsigned)(rgba.green * 255 + 0.5), bl = (unsigned)(rgba.blue * 255 + 0.5);
        *color = (r << 16) | (gr << 8) | bl;
        display_changed();
    }
    gtk_widget_destroy(dlg);
}

static void on_color_result(GtkButton *b, gpointer ud) { (void)b; (void)ud; choose_color("&Resultado...", &disp.result_color, g.th->text); }
static void on_color_panel(GtkButton *b, gpointer ud)  { (void)b; (void)ud; choose_color("Fondo de la &pantalla...", &disp.panel_color, g.th->panel); }
static void on_color_theme(GtkButton *b, gpointer ud)
{
    (void)b; (void)ud;
    disp.result_color = disp.panel_color = DISP_COLOR_THEME;
    display_changed();
}

/* llena las listas cuyos textos dependen del idioma */
static void fill_lists(void)
{
    o_filling = 1;
    gtk_combo_box_text_remove_all(GTK_COMBO_BOX_TEXT(o_theme));
    for (int i = 0; i < THEME_COUNT; i++) gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(o_theme), T(THEMES[i].name));
    gtk_combo_box_set_active(GTK_COMBO_BOX(o_theme), g.theme);

    gtk_combo_box_text_remove_all(GTK_COMBO_BOX_TEXT(o_logic));
    for (int i = 0; i < LOGIC_COUNT; i++) gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(o_logic), T(logic_name((Logic)i)));
    gtk_combo_box_set_active(GTK_COMBO_BOX(o_logic), g.logic);
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(o_paren), g.autoparen);
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(o_horiz), g.landscape);

    gtk_combo_box_text_remove_all(GTK_COMBO_BOX_TEXT(o_help));
    for (int i = 0; i < HELP_COUNT; i++) gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(o_help), T(help_mode_name(i)));
    gtk_combo_box_set_active(GTK_COMBO_BOX(o_help), help_mode);

    gtk_combo_box_text_remove_all(GTK_COMBO_BOX_TEXT(o_dec));
    gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(o_dec), T("Punto (1.5)"));
    gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(o_dec), T("Coma (1,5)"));

    gtk_combo_box_text_remove_all(GTK_COMBO_BOX_TEXT(o_group));
    for (int i = 0; i < GROUP_COUNT; i++)
        gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(o_group), T(disp_group_name((DispGroup)i)));

    static const char *const al[] = { "Izquierda", "Centro", "Derecha" };
    gtk_combo_box_text_remove_all(GTK_COMBO_BOX_TEXT(o_align));
    for (int i = 0; i < 3; i++) gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(o_align), T(al[i]));
    o_filling = 0;
    select_display();
}

/* cambio de idioma: textos de las listas */
void options_relabel(void)
{
    if (g.options) fill_lists();
}

/* Esc cierra la ventana */
static gboolean on_key(GtkWidget *w, GdkEventKey *ev, gpointer ud)
{
    (void)ud;
    if (ev->keyval == GDK_KEY_Escape) { gtk_widget_destroy(w); return TRUE; }
    return FALSE;
}

/* agrega una fila "etiqueta: control" a la cuadrícula (ctl puede ser NULL) */
static void add_row(GtkWidget *grid, int row, const char *label, GtkWidget *ctl)
{
    GtkWidget *l = gtk_label_new(NULL);
    tr_widget(l, label);
    gtk_label_set_xalign(GTK_LABEL(l), 0.0f);
    if (ctl) {
        gtk_label_set_mnemonic_widget(GTK_LABEL(l), ctl);
        gtk_widget_set_hexpand(ctl, TRUE);
        gtk_grid_attach(GTK_GRID(grid), ctl, 1, row, 1, 1);
    }
    gtk_grid_attach(GTK_GRID(grid), l, 0, row, 1, 1);
}

/* botón traducido que llama a cb */
static GtkWidget *button(const char *label, GCallback cb)
{
    GtkWidget *b = gtk_button_new();
    tr_widget(b, label);
    g_signal_connect(b, "clicked", cb, NULL);
    return b;
}

/* abre la ventana Opciones (o la trae al frente) */
void options_show(void)
{
    if (g.options) {
        gtk_window_present(GTK_WINDOW(g.options));
        return;
    }
    GtkWidget *win = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    g.options = win;
    tr_widget(win, "Opciones — AmazingCalc");
    gtk_window_set_default_size(GTK_WINDOW(win), 440, -1);
    gtk_window_set_resizable(GTK_WINDOW(win), FALSE);
    gtk_window_set_transient_for(GTK_WINDOW(win), GTK_WINDOW(g.main));
    gtk_window_set_destroy_with_parent(GTK_WINDOW(win), TRUE);
    g_signal_connect_swapped(win, "destroy", G_CALLBACK(g_nullify_pointer), &g.options);
    g_signal_connect(win, "key-press-event", G_CALLBACK(on_key), NULL);

    GtkWidget *grid = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(grid), 10);
    gtk_grid_set_column_spacing(GTK_GRID(grid), 12);
    gtk_container_set_border_width(GTK_CONTAINER(grid), 14);
    gtk_container_add(GTK_CONTAINER(win), grid);

    /* los nombres de los idiomas se escriben siempre en su propio idioma */
    o_lang = gtk_combo_box_text_new();
    gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(o_lang), "Español");
    gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(o_lang), "English");
    gtk_combo_box_set_active(GTK_COMBO_BOX(o_lang), (int)calc_get_language());
    add_row(grid, 0, "&Idioma:", o_lang);

    o_theme = gtk_combo_box_text_new();
    add_row(grid, 1, "&Tema:", o_theme);
    o_logic = gtk_combo_box_text_new();
    add_row(grid, 2, "&Lógica:", o_logic);
    o_paren = gtk_check_button_new();
    tr_widget(o_paren, "&Completar paréntesis al calcular");
    gtk_grid_attach(GTK_GRID(grid), o_paren, 1, 3, 1, 1);
    o_horiz = gtk_check_button_new();
    tr_widget(o_horiz, "Teclado &horizontal (funciones a la izquierda)");
    gtk_grid_attach(GTK_GRID(grid), o_horiz, 1, 4, 1, 1);
    o_curauto = gtk_check_button_new();
    tr_widget(o_curauto, "Actualizar las tasas de las &monedas una vez al día al abrir");
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(o_curauto), cur_prefs.auto_daily);
    g_signal_connect(o_curauto, "toggled", G_CALLBACK(on_curauto), NULL);
    tr_tooltip(o_curauto, "Al abrir AmazingCalc, si hay internet y no se hizo hoy, baja las tasas del día de las monedas (en segundo plano).");
    gtk_grid_attach(GTK_GRID(grid), o_curauto, 1, 5, 1, 1);
    o_help = gtk_combo_box_text_new();
    add_row(grid, 6, "A&yuda:", o_help);

    /* recuadro Pantalla */
    GtkWidget *frame = gtk_frame_new(NULL);
    GtkWidget *flbl = gtk_label_new(NULL);
    tr_widget(flbl, "Pantalla");
    gtk_frame_set_label_widget(GTK_FRAME(frame), flbl);
    gtk_grid_attach(GTK_GRID(grid), frame, 0, 7, 2, 1);
    GtkWidget *pg = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(pg), 8);
    gtk_grid_set_column_spacing(GTK_GRID(pg), 12);
    gtk_container_set_border_width(GTK_CONTAINER(pg), 10);
    gtk_container_add(GTK_CONTAINER(frame), pg);

    o_dec = gtk_combo_box_text_new();
    add_row(pg, 0, "Símbolo &decimal:", o_dec);
    o_group = gtk_combo_box_text_new();
    add_row(pg, 1, "Separador de &miles:", o_group);
    o_align = gtk_combo_box_text_new();
    add_row(pg, 2, "&Alineación:", o_align);

    o_font = gtk_label_new("");
    gtk_label_set_xalign(GTK_LABEL(o_font), 0.0f);
    gtk_label_set_ellipsize(GTK_LABEL(o_font), PANGO_ELLIPSIZE_END);
    add_row(pg, 3, "Fuente del resultado:", o_font);
    GtkWidget *fb = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    gtk_box_set_homogeneous(GTK_BOX(fb), TRUE);
    gtk_box_pack_start(GTK_BOX(fb), tipped(button("&Fuente...", G_CALLBACK(on_font)), "Elegir la fuente y el tamaño del resultado."), TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(fb), tipped(button("Fuente normal", G_CALLBACK(on_font_default)), "Volver a la fuente normal del resultado."), TRUE, TRUE, 0);
    gtk_grid_attach(GTK_GRID(pg), fb, 1, 4, 1, 1);

    add_row(pg, 5, "Colores:", NULL);
    GtkWidget *cb = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    gtk_box_set_homogeneous(GTK_BOX(cb), TRUE);
    gtk_box_pack_start(GTK_BOX(cb), tipped(button("&Resultado...", G_CALLBACK(on_color_result)), "Elegir el color del resultado."), TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(cb), tipped(button("Fondo de la &pantalla...", G_CALLBACK(on_color_panel)), "Elegir el color de fondo de la pantalla."), TRUE, TRUE, 0);
    gtk_grid_attach(GTK_GRID(pg), cb, 1, 5, 1, 1);
    gtk_grid_attach(GTK_GRID(pg), tipped(button("Restablecer colores del tema", G_CALLBACK(on_color_theme)), "Volver a los colores del tema."), 1, 6, 1, 1);

    o_sample = gtk_label_new("");
    gtk_label_set_xalign(GTK_LABEL(o_sample), 0.0f);
    gtk_style_context_add_class(gtk_widget_get_style_context(o_sample), "accent-text");
    gtk_grid_attach(GTK_GRID(pg), o_sample, 0, 7, 2, 1);

    GtkWidget *hint = gtk_label_new(NULL);
    tr_widget(hint, "Sólo cambia cómo se muestran los resultados: la entrada se escribe con punto decimal y la coma separa los argumentos, p. ej. max(1.5, 2).");
    gtk_label_set_line_wrap(GTK_LABEL(hint), TRUE);
    gtk_label_set_max_width_chars(GTK_LABEL(hint), 50);
    gtk_label_set_xalign(GTK_LABEL(hint), 0.0f);
    gtk_style_context_add_class(gtk_widget_get_style_context(hint), "dim-label");
    gtk_grid_attach(GTK_GRID(pg), hint, 0, 8, 2, 1);

    GtkWidget *note = gtk_label_new(NULL);
    tr_widget(note, "Los cambios se aplican al momento en todas las ventanas y se guardan al salir.");
    gtk_label_set_line_wrap(GTK_LABEL(note), TRUE);
    gtk_label_set_max_width_chars(GTK_LABEL(note), 50);
    gtk_label_set_xalign(GTK_LABEL(note), 0.0f);
    GtkWidget *bb = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    gtk_box_set_homogeneous(GTK_BOX(bb), TRUE);
    gtk_box_pack_start(GTK_BOX(bb), tipped(button("Atajos de &teclado...", G_CALLBACK(on_shortcuts)), "Cambiar las teclas que abren cada orden."), TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(bb), tipped(button("&Valores de fábrica...", G_CALLBACK(on_factory)), "Borra la configuración (idioma, tema, pantalla, modo, teclado y atajos) y vuelve a abrir AmazingCalc. No toca la memoria, las funciones ni las tablas."), TRUE, TRUE, 0);
    gtk_grid_attach(GTK_GRID(grid), bb, 0, 8, 2, 1);
    gtk_grid_attach(GTK_GRID(grid), note, 0, 9, 2, 1);

    GtkWidget *close = gtk_button_new();
    tr_widget(close, "Cerrar");
    gtk_style_context_add_class(gtk_widget_get_style_context(close), "suggested-action");
    gtk_widget_set_halign(close, GTK_ALIGN_END);
    g_signal_connect(close, "clicked", G_CALLBACK(on_close), win);
    gtk_grid_attach(GTK_GRID(grid), close, 0, 10, 2, 1);

    tr_tooltip(o_lang, "Idioma de los menús, las ventanas, los mensajes y las tablas.");
    tr_tooltip(o_theme, "Colores de todas las ventanas: Claro, Oscuro o Ámbar.");
    tr_tooltip(o_logic, "Algebraica respeta la prioridad (1 + 2 × 3 = 7); como se introduce calcula de izquierda a derecha (= 9); RPN usa una pila (3 Enter 2 +).");
    tr_tooltip(o_paren, "Al calcular, cierra los paréntesis que falten: sin(30 se calcula como sin(30).");
    tr_tooltip(o_horiz, "Pone las funciones a la izquierda y los números a la derecha, en una ventana más ancha.");
    tr_tooltip(o_help, "Qué ayuda se muestra al pasar el ratón por las teclas, los botones y los menús.");
    tr_tooltip(o_dec, "Símbolo con que se muestran los decimales del resultado. Al escribir se usa siempre el punto.");
    tr_tooltip(o_group, "Separador de los miles en el resultado.");
    tr_tooltip(o_align, "Posición del resultado en la pantalla.");
    fill_lists();
    g_signal_connect(o_lang, "changed", G_CALLBACK(on_lang), NULL);
    g_signal_connect(o_theme, "changed", G_CALLBACK(on_theme), NULL);
    g_signal_connect(o_logic, "changed", G_CALLBACK(on_logic), NULL);
    g_signal_connect(o_paren, "toggled", G_CALLBACK(on_paren), NULL);
    g_signal_connect(o_horiz, "toggled", G_CALLBACK(on_horiz), NULL);
    g_signal_connect(o_help, "changed", G_CALLBACK(on_help), NULL);
    g_signal_connect(o_dec, "changed", G_CALLBACK(on_dec), NULL);
    g_signal_connect(o_group, "changed", G_CALLBACK(on_group), NULL);
    g_signal_connect(o_align, "changed", G_CALLBACK(on_align), NULL);
    gtk_widget_show_all(win);
}
