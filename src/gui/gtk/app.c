/* app.c — ventana principal de AmazingCalc para Linux (GTK 3).
 *
 * Contiene:
 *  - la calculadora: historial, línea de entrada, resultado, teclado del modo y barra de estado;
 *  - los menús (Archivo, Modo, Formato, Ver, Ayuda) y sus comandos;
 *  - la carpeta de datos y la configuración (en la base de datos; antes ventana.ini);
 *  - el idioma de la interfaz (tr_widget/tr_refresh) y los temas (hoja de estilos CSS);
 *  - main(), el punto de entrada. */
#include "gui.h"

#include <locale.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include <glib/gstdio.h>

#include "atajos.h"
#include "ayuda.h"
#include "monedas.h"
#include "cronometro.h"
#include "pomodoro.h"
#include "modos.h"
#include "pantalla.h"

App g;   /* estado global compartido por todas las ventanas (ver gui.h) */

/* ======================================================================
 * Modo y teclado (los teclados de cada modo están en ../common/modos.c)
 * ====================================================================== */

static ModeId mode = MODE_DEC;                 /* modo actual */
static const Mode *cur = &MODES[MODE_DEC];     /* su descripción: teclas, base, presentación */
static int basen = 12;                         /* base elegida para el modo Base N */
static int word_bits = 32, word_signed = 1;    /* tamaño de palabra y signo de los modos enteros */
static int frac_den = 10000, frac_mixed = 1;   /* modo Fracciones: denominador máximo, 1 1/2 o 3/2 */

/* base de números del modo actual (Base N usa la elegida en el menú) */
static int mode_base(void) { return cur->base ? cur->base : basen; }

/* ======================================================================
 * Estado de la ventana
 * ====================================================================== */

/* tipo de cada línea del historial (decide su estilo y si se puede reutilizar); los números
 * (H_NUMBER) se guardan como los da el motor y se muestran con el símbolo decimal y los
 * separadores elegidos en Opciones */
typedef enum { H_EXPR, H_RESULT, H_PRINT, H_ERROR, H_NUMBER } HistKind;

static GtkWidget *w_hist, *w_hist_scroll;   /* historial (lista) y su barra de desplazamiento */
static GtkWidget *w_stack, *w_stack_scroll; /* pila RPN: se muestra en lugar del historial */
static GtkWidget *mi_logic[LOGIC_COUNT], *mi_rpn_menu;   /* menú Modo: lógica y Pila RPN */
static int logic_before_rpn;                /* lógica a la que vuelve Ctrl+R */
static GtkWidget *w_input, *w_result;       /* línea de entrada y resultado grande */
static GtkWidget *w_status[3];              /* barra de estado: modo · ángulo/palabra · formato */
static GtkWidget *w_status_parts;           /* la caja con esas tres partes */
static GtkWidget *w_status_stack;           /* muestra las tres partes o la ayuda, sin cambiar de tamaño */
static GtkWidget *w_status_help;            /* ayuda de la tecla, el control o el menú bajo el puntero */
static GtkWidget *w_keypad;                 /* cuadrícula de teclas del modo */
static GtkWidget *w_mem_key;                /* tecla M0..M9 (memoria elegida) o NULL */
static GtkWidget *w_mem_menu;               /* menú de esa tecla */
static char result_text[1100];              /* último resultado numérico, tal como lo da el motor */
static int  result_local;                   /* 1: se muestra con el formato de pantalla elegido */
/* elementos de menú que se marcan según el estado (ver update_status) */
static GtkWidget *mi_angle[3], *mi_mode[MODE_COUNT], *mi_basen[37], *mi_word[4], *mi_signed,
                 *mi_fracden[N_FRAC_DEN], *mi_improper, *mi_fmt[4], *mi_dig[6], *mi_top;
static GtkAccelGroup *accel;     /* atajos de teclado de los menús */
static GtkCssProvider *css;      /* hoja de estilos del tema actual */
static int updating;             /* 1: el programa está marcando menús (no reaccionar) */
static int topmost;              /* ventana siempre visible */
static char exe_dir[4096];       /* carpeta del ejecutable */
static int shifted;              /* tecla Shift pulsada: las teclas muestran su segunda función */
static Watch watch;              /* cronómetro del modo Tiempo (../common/cronometro.c) */
static guint watch_source;       /* temporizador que refresca la pantalla mientras corre */
static int no_config_save;       /* valores de fábrica: no volver a guardar la configuración */
static GtkWidget *cmd_items[CMD_COUNT];   /* elemento de menú de cada orden con atajo (atajos.h) */
static GtkWidget *mi_landscape;  /* Ver > Teclado horizontal */

static const int DIGIT_CHOICES[] = { 4, 6, 8, 10, 12, 15 };   /* menú Formato: dígitos */
static const int WORD_CHOICES[] = { 8, 16, 32, 64 };          /* tamaños de palabra */

/* entradas anteriores (flechas arriba/abajo) */
static char **inputs;            /* textos escritos, del más antiguo al más reciente */
static int ninputs, input_pos;   /* cantidad y posición al recorrerlos */

/* textos de Ayuda (los mismos que en Windows: comparten la traducción) */
static const char HELP_TEXT[] =
    "Escriba una expresión y pulse Enter.\n\n"
    "Operadores:  + - * / % ^ !   == != < <= > >=   and or not\n"
    "Funciones:  sin cos tan asin acos atan ln log exp sqrt root abs round\n"
    "                    nCr nPr gamma min max sum avg gcd lcm rand ...\n"
    "Constantes:  pi  e  ans (último resultado)\n"
    "Números:  1.5e3   0xFF   0b1010   0o17\n\n"
    "Variables:  r = 2\n"
    "Funciones propias:  f(x) = x^2 + 1\n"
    "Programas (if, while, for, func...):  Archivo > Editor de programas\n\n"
    "Tablas:  buscar(\"elementos\", \"simbolo\", \"Fe\", \"masa\")\n"
    "              dato(\"elementos\", 79, \"nombre\")      Herramientas > Tablas\n\n"
    "Lógica:  Modo > algebraica, como se introduce (1 + 2 × 3 = 9) o RPN con pila (Ctrl+R)\n"
    "Herramientas > Tabla periódica (Ctrl+P) · Partículas (Ctrl+Mayús+P) · Tabla ASCII (Ctrl+Mayús+A)\n"
        "Shift (⇧ o F2): segunda función de las teclas · Herramientas > Atajos de teclado (Ctrl+Mayús+K)\n"
        "Modo Tiempo: cronómetro (→ inicio, ← parar, ↑ vuelta, ↓ a cero), cuenta y ahora (F4)\n"
        "Herramientas > Pomodoro (Ctrl+D): períodos de estudio y descanso con aviso y sonido\n"
        "Herramientas > Gráficas (Ctrl+Mayús+G): funciones y su análisis · Fechas (Ctrl+Mayús+D): diferencia entre fechas\n\n"
    "Teclas:  Enter = calcular · Esc = borrar · ↑ ↓ = entradas anteriores\n"
    "Las funciones y variables se guardan al salir.\n\n"
    "Documentación completa en la carpeta docs/.";

/* ======================================================================
 * Textos traducibles
 * ====================================================================== */

const char *TG(const char *es)
{
    static char ring[8][2048];   /* varios búferes: se puede usar más de un TG() a la vez */
    static int next;
    char *out = ring[next];
    next = (next + 1) % 8;
    const char *s = T(es);
    size_t n = 0;
    for (; *s && *s != '\t' && n + 2 < sizeof ring[0]; s++) {
        if (*s == '&') out[n++] = '_';                         /* letra de acceso rápido */
        else if (*s == '_') { out[n++] = '_'; out[n++] = '_'; }  /* un _ literal se escribe __ */
        else out[n++] = *s;
    }
    out[n] = 0;
    return out;
}

/* muestra en w el texto (y la ayuda emergente) que tiene guardados, en el idioma actual */
static void tr_apply(GtkWidget *w)
{
    const char *es = g_object_get_data(G_OBJECT(w), "tr-es");
    if (es) {
        if (GTK_IS_WINDOW(w)) {
            gtk_window_set_title(GTK_WINDOW(w), T(es));
        } else if (GTK_IS_MENU_ITEM(w)) {
            gtk_menu_item_set_use_underline(GTK_MENU_ITEM(w), TRUE);
            gtk_menu_item_set_label(GTK_MENU_ITEM(w), TG(es));
        } else if (GTK_IS_BUTTON(w)) {
            gtk_button_set_use_underline(GTK_BUTTON(w), TRUE);
            gtk_button_set_label(GTK_BUTTON(w), TG(es));
        } else if (GTK_IS_LABEL(w)) {
            gtk_label_set_text_with_mnemonic(GTK_LABEL(w), TG(es));
        } else if (GTK_IS_ENTRY(w)) {
            gtk_entry_set_placeholder_text(GTK_ENTRY(w), T(es));
        }
    }
    if (GTK_IS_TREE_VIEW(w)) {   /* títulos de las columnas */
        GList *cols = gtk_tree_view_get_columns(GTK_TREE_VIEW(w));
        for (GList *l = cols; l; l = l->next) {
            const char *ct = g_object_get_data(G_OBJECT(l->data), "tr-es");
            if (ct) gtk_tree_view_column_set_title(l->data, T(ct));
        }
        g_list_free(cols);
    }
}

/* los textos se guardan por puntero: siempre son literales del programa (duran para siempre) */
void tr_widget(GtkWidget *w, const char *es)
{
    g_object_set_data(G_OBJECT(w), "tr-es", (gpointer)es);
    tr_apply(w);
}

/* ---------- ayuda: globos y barra de estado (textos en ../common/ayuda.c) ---------- */

/* globo de un control con tr_tooltip: en el idioma actual, si la opción Ayuda lo permite */
static gboolean on_query_tip(GtkWidget *w, gint x, gint y, gboolean kb, GtkTooltip *tip, gpointer data)
{
    (void)x; (void)y; (void)kb; (void)data;
    const char *es = g_object_get_data(G_OBJECT(w), "tr-tip");
    if (!es) return FALSE;
    app_status_help(T(es));
    if (!help_tips_on()) return FALSE;
    gtk_tooltip_set_text(tip, T(es));
    return TRUE;
}

static gboolean on_tip_enter(GtkWidget *w, GdkEventCrossing *ev, gpointer data)
{
    (void)ev; (void)data;
    const char *es = g_object_get_data(G_OBJECT(w), "tr-tip");
    if (es) app_status_help(T(es));
    return FALSE;
}

static gboolean on_tip_leave(GtkWidget *w, GdkEventCrossing *ev, gpointer data)
{
    (void)w; (void)ev; (void)data;
    app_status_help(NULL);
    return FALSE;
}

/* ayuda traducible de un control: globo y línea de la barra de estado */
void tr_tooltip(GtkWidget *w, const char *es)
{
    int first = !g_object_get_data(G_OBJECT(w), "tr-tip");
    g_object_set_data(G_OBJECT(w), "tr-tip", (gpointer)es);
    gtk_widget_set_has_tooltip(w, TRUE);
    if (first) {
        gtk_widget_add_events(w, GDK_ENTER_NOTIFY_MASK | GDK_LEAVE_NOTIFY_MASK);
        g_signal_connect(w, "query-tooltip", G_CALLBACK(on_query_tip), NULL);
        g_signal_connect(w, "enter-notify-event", G_CALLBACK(on_tip_enter), NULL);
        g_signal_connect(w, "leave-notify-event", G_CALLBACK(on_tip_leave), NULL);
    }
}

/* título de columna traducible */
void tr_column(GtkTreeViewColumn *c, const char *es)
{
    g_object_set_data(G_OBJECT(c), "tr-es", (gpointer)es);
    gtk_tree_view_column_set_title(c, T(es));
}

static void tr_refresh_cb(GtkWidget *w, gpointer ud) { (void)ud; tr_refresh(w); }

/* re-traduce root y, recorriendo el árbol, todos sus controles y submenús */
void tr_refresh(GtkWidget *root)
{
    if (!root) return;
    tr_apply(root);
    if (GTK_IS_MENU_ITEM(root)) {   /* el submenú no es un hijo del elemento: se recorre aparte */
        GtkWidget *sub = gtk_menu_item_get_submenu(GTK_MENU_ITEM(root));
        if (sub) tr_refresh(sub);
    }
    if (GTK_IS_CONTAINER(root)) gtk_container_forall(GTK_CONTAINER(root), tr_refresh_cb, NULL);
}

/* ======================================================================
 * Temas: hoja de estilos generada con los colores del tema
 * ====================================================================== */

/* color 0xRRGGBB como texto CSS "#rrggbb"; usa 16 búferes en rueda para poder pasar varios
 * colores a un mismo printf */
static const char *HEX(unsigned c)
{
    static char buf[16][8];
    static int n;
    char *b = buf[n++ % 16];
    snprintf(b, 8, "#%06x", c & 0xFFFFFFu);
    return b;
}

/* 1 si GTK puede cargar el tema de nombre name (los que trae dentro o una carpeta themes/) */
static int gtk_theme_exists(const char *name)
{
    if (!strcmp(name, "Adwaita") || !strcmp(name, "HighContrast")) return 1;
    char *dirs[3] = {
        g_build_filename(g_get_user_data_dir(), "themes", name, "gtk-3.0", "gtk.css", NULL),
        g_build_filename(g_get_home_dir(), ".themes", name, "gtk-3.0", "gtk.css", NULL),
        NULL,
    };
    int found = 0;
    for (int i = 0; i < 2 && !found; i++) found = g_file_test(dirs[i], G_FILE_TEST_IS_REGULAR);
    for (int i = 0; i < 2; i++) g_free(dirs[i]);
    for (const char *const *d = g_get_system_data_dirs(); *d && !found; d++) {
        char *f = g_build_filename(*d, "themes", name, "gtk-3.0", "gtk.css", NULL);
        found = g_file_test(f, G_FILE_TEST_IS_REGULAR);
        g_free(f);
    }
    return found;
}

/* tema de GTK que va con el de AmazingCalc. Si el del sistema es la variante oscura de un tema
 * (ZorinBlue-Dark, Adwaita-dark...), el tema Claro saldría con entradas, menús y textos oscuros
 * o pálidos: se usa su pareja clara, o Adwaita si no la hay. En los temas oscuros, la variante
 * oscura si existe (si no, el tema del sistema con su preferencia oscura). */
static void theme_pick_gtk(const Theme *t)
{
    static char sys[128];   /* el del sistema, leído antes de cambiarlo */
    GtkSettings *st = gtk_settings_get_default();
    if (!sys[0]) {
        char *name = NULL;
        g_object_get(st, "gtk-theme-name", &name, NULL);
        g_strlcpy(sys, name && *name ? name : "Adwaita", sizeof sys);
        g_free(name);
    }
    /* nombre base y si el del sistema es oscuro: "ZorinBlue-Dark" -> "ZorinBlue", oscuro */
    char base[128];
    g_strlcpy(base, sys, sizeof base);
    int sys_dark = 0;
    static const char *const sfx[] = { "-Dark", "-dark", "-Light", "-light" };
    for (size_t i = 0; i < G_N_ELEMENTS(sfx); i++) {
        size_t n = strlen(base), m = strlen(sfx[i]);
        if (n > m && !strcmp(base + n - m, sfx[i])) { base[n - m] = 0; sys_dark = i < 2; break; }
    }
    char want[160];
    const char *pick = sys;
    if (t->dark) {
        snprintf(want, sizeof want, "%s-Dark", base);
        if (!sys_dark && gtk_theme_exists(want)) pick = want;
        else if (!sys_dark && (snprintf(want, sizeof want, "%s-dark", base), gtk_theme_exists(want))) pick = want;
    } else if (sys_dark) {
        snprintf(want, sizeof want, "%s-Light", base);
        if (gtk_theme_exists(want)) pick = want;
        else if (gtk_theme_exists(base)) pick = base;
        else pick = "Adwaita";
    }
    char *cur = NULL;
    g_object_get(st, "gtk-theme-name", &cur, NULL);
    if (!cur || strcmp(cur, pick)) g_object_set(st, "gtk-theme-name", pick, NULL);
    g_free(cur);
    g_object_set(st, "gtk-application-prefer-dark-theme", t->dark ? TRUE : FALSE, NULL);
}

/* genera la hoja de estilos del tema actual y la instala para todas las ventanas */
static void theme_load_css(void)
{
    const Theme *t = g.th;
    GString *s = g_string_new(NULL);
    /* el tema de GTK (diálogos, menús, entradas...) claro u oscuro según el de AmazingCalc */
    theme_pick_gtk(t);
    const char *hover = t->dark ? "1.25" : "0.94";   /* aclarar u oscurecer al pasar el ratón */

    if (t->dark) {   /* controles comunes de todas las ventanas */
        g_string_append_printf(s,
            "window, dialog, .background { background-color: %s; color: %s; }\n",
            HEX(t->back), HEX(t->text));
        g_string_append_printf(s,
            "menubar, menu, .menu, .context-menu, popover { background-color: %s; color: %s; }\n"
            "menubar > menuitem:hover, menu menuitem:hover { background-color: %s; color: %s; }\n",
            HEX(t->panel), HEX(t->text), HEX(t->select), HEX(t->text));
        g_string_append_printf(s,
            "entry, spinbutton, textview, textview text, treeview.view { background-color: %s; color: %s; border-color: %s; }\n"
            "treeview.view:selected, entry selection, textview text selection { background-color: %s; color: %s; }\n"
            "treeview.view header button { background-color: %s; color: %s; border-color: %s; }\n",
            HEX(t->panel), HEX(t->text), HEX(t->border),
            HEX(t->accent), HEX(t->on_accent),
            HEX(t->back), HEX(t->dim), HEX(t->border));
        g_string_append_printf(s,
            "button { background-image: none; background-color: %s; color: %s; border-color: %s; box-shadow: none; text-shadow: none; }\n"
            "button:hover { background-color: %s; }\n"
            "button.suggested-action { background-color: %s; color: %s; border-color: %s; }\n"
            "label.dim-label { color: %s; }\n"
            "scrollbar, scrollbar trough { background-color: %s; }\n"
            "scrollbar slider { background-color: %s; }\n",
            HEX(t->button), HEX(t->text), HEX(t->border),
            HEX(t->button_hot),
            HEX(t->accent), HEX(t->on_accent), HEX(t->accent),
            HEX(t->dim), HEX(t->back), HEX(t->border));
    }
    /* la calculadora */
    g_string_append_printf(s,
        "window.amazingcalc { background-color: %s; }\n"
        ".display { background-color: %s; border: 1px solid %s; border-radius: 8px; }\n"
        ".display list, .display row { background-color: %s; }\n"
        ".display row:hover { background-color: %s; }\n",
        HEX(t->back), HEX(t->panel), HEX(t->border), HEX(t->panel), HEX(t->select));
    g_string_append_printf(s,
        ".display entry.calc-input { background-color: %s; background-image: none; border: none; box-shadow: none;\n"
        "                 color: %s; caret-color: %s; font-family: monospace; font-size: 14pt; }\n"
        ".display separator { background-color: %s; }\n"
        ".hist-expr   { font-family: monospace; color: %s; }\n"
        ".hist-result { font-family: monospace; font-size: 13pt; color: %s; }\n"
        ".hist-print  { font-family: monospace; color: %s; }\n",
        HEX(t->panel), HEX(t->text), HEX(t->text), HEX(t->border), HEX(t->dim), HEX(t->text), HEX(t->print));
    g_string_append_printf(s,
        ".hist-error, .error-text { color: %s; }\n"
        ".accent-text { color: %s; }\n"
        ".result { font-size: 24pt; font-weight: 600; color: %s; }\n"
        ".result.error { color: %s; }\n"
        ".status { font-size: 9pt; color: %s; }\n",
        HEX(t->error), HEX(t->accent), HEX(t->text), HEX(t->error), HEX(t->dim));
    /* teclas: un color por tipo; al pasar el ratón, un poco más claro (oscuro) o más oscuro (claro) */
    g_string_append_printf(s,
        "button.key { font-size: 12pt; border-radius: 8px; border: 1px solid %s; background-image: none;\n"
        "             box-shadow: none; text-shadow: none; color: %s; min-height: 26px; padding: 0; }\n"
        "button.key label { color: inherit; }\n",
        HEX(t->key_border), HEX(t->key_text));
    static const char *const kinds[] = { "func", "digit", "op", "clear" };
    const unsigned kcol[] = { t->key_func, t->key_digit, t->key_op, t->key_clear };
    for (int i = 0; i < 4; i++)
        g_string_append_printf(s,
            "button.key-%s { background-color: %s; }\n"
            "button.key-%s:hover { background-color: shade(%s, %s); }\n",
            kinds[i], HEX(kcol[i]), kinds[i], HEX(kcol[i]), hover);
    g_string_append_printf(s,
        "button.key-eval { background-color: %s; border-color: %s; color: %s; }\n"
        "button.key-eval:hover { background-color: shade(%s, %s); }\n"
        "button.key:active { background-color: %s; }\n"
        "button.key-eval:active { background-color: shade(%s, 0.8); }\n"
        "button.key:disabled { background-color: %s; color: %s; border-color: %s; }\n"
        "button.key-shifted { color: %s; }\n"
        "button.key-shift-on { background-color: %s; border-color: %s; color: %s; }\n"
        /* con el ratón encima (siempre, justo después de pulsarla) también se ve activa */
        "button.key-shift-on:hover { background-color: shade(%s, %s); }\n",
        HEX(t->accent), HEX(t->accent), HEX(t->on_accent),
        HEX(t->accent), t->dark ? "1.12" : "1.15",
        HEX(t->key_border), HEX(t->accent),
        HEX(t->key_off_back), HEX(t->key_off_text), HEX(t->key_off_back),
        HEX(t->accent), HEX(t->accent), HEX(t->accent), HEX(t->on_accent),
        HEX(t->accent), t->dark ? "1.12" : "1.15");

    /* opciones de pantalla: fondo, color y fuente del resultado */
    if (disp.panel_color != DISP_COLOR_THEME)
        g_string_append_printf(s,
            ".display, .display list, .display row, .display entry.calc-input { background-color: %s; }\n",
            HEX(disp.panel_color));
    if (disp.result_color != DISP_COLOR_THEME)
        g_string_append_printf(s, ".result:not(.error) { color: %s; }\n", HEX(disp.result_color));
    if (disp.font[0]) {
        char fam[64];   /* sin caracteres que rompan la hoja de estilos */
        int n = 0;
        for (const char *p = disp.font; *p && n < 63; p++)
            if (!strchr("\"\\;{}", *p)) fam[n++] = *p;
        fam[n] = 0;
        g_string_append_printf(s, ".result { font-family: \"%s\"; font-weight: normal; }\n", fam);
    }
    if (disp.font_size > 0) g_string_append_printf(s, ".result { font-size: %dpt; }\n", disp.font_size);

    if (!css) {
        css = gtk_css_provider_new();
        gtk_style_context_add_provider_for_screen(gdk_screen_get_default(), GTK_STYLE_PROVIDER(css),
                                                  GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
    }
    gtk_css_provider_load_from_data(css, s->str, -1, NULL);
    g_string_free(s, TRUE);
}

/* elige el tema y, si la ventana ya existe, regenera la hoja de estilos */
void app_set_theme(ThemeId id)
{
    if (id < 0 || id >= THEME_COUNT) id = THEME_LIGHT;
    g.theme = id;
    g.th = &THEMES[id];
    if (g.main) theme_load_css();   /* el CSS se aplica solo a todas las ventanas abiertas */
    periodic_theme();    /* se dibujan con los colores del tema */
    particles_theme();
    graphs_theme();
}

/* ======================================================================
 * Utilidades
 * ====================================================================== */

void app_message(GtkWidget *parent, GtkMessageType type, const char *title, const char *text)
{
    GtkWidget *d = gtk_message_dialog_new(parent ? GTK_WINDOW(parent) : NULL,
                                          GTK_DIALOG_MODAL | GTK_DIALOG_DESTROY_WITH_PARENT,
                                          type, GTK_BUTTONS_NONE, "%s", title);
    gtk_dialog_add_button(GTK_DIALOG(d), T("Cerrar"), GTK_RESPONSE_CLOSE);
    if (text) gtk_message_dialog_format_secondary_text(GTK_MESSAGE_DIALOG(d), "%s", text);
    gtk_window_set_title(GTK_WINDOW(d), title);
    gtk_dialog_run(GTK_DIALOG(d));
    gtk_widget_destroy(d);
}

/* botones No y Sí en el idioma de la calculadora (GTK_BUTTONS_YES_NO los pone en el del sistema) */
void app_yes_no_buttons(GtkWidget *dialog)
{
    gtk_dialog_add_buttons(GTK_DIALOG(dialog), T("No"), GTK_RESPONSE_NO, T("Sí"), GTK_RESPONSE_YES, NULL);
}

/* agrega a un diálogo de archivos los filtros "Programas de AmazingCalc (*.ncp)" y "Todos los archivos" */
void app_add_ncp_filter(GtkFileChooser *fc)
{
    GtkFileFilter *f = gtk_file_filter_new();
    char *name = g_strdup_printf("%s (*.ncp)", T("Programas de AmazingCalc"));
    gtk_file_filter_set_name(f, name);
    g_free(name);
    gtk_file_filter_add_pattern(f, "*.ncp");
    gtk_file_chooser_add_filter(fc, f);
    f = gtk_file_filter_new();
    gtk_file_filter_set_name(f, T("Todos los archivos"));
    gtk_file_filter_add_pattern(f, "*");
    gtk_file_chooser_add_filter(fc, f);
}

/* agrega una clase de estilo CSS a un control */
static void add_class(GtkWidget *w, const char *cls)
{
    gtk_style_context_add_class(gtk_widget_get_style_context(w), cls);
}

/* da el foco a la línea de entrada sin seleccionar el texto (lo que se inserte no lo reemplaza) */
static void focus_input(void)
{
    gtk_entry_grab_focus_without_selecting(GTK_ENTRY(w_input));
}

/* ======================================================================
 * Carpeta de datos
 * ====================================================================== */

/* huella SHA-256 del contenido de un archivo (liberar con g_free); NULL si no se puede leer */
static char *file_checksum(const char *path)
{
    char *data;
    gsize len;
    if (!g_file_get_contents(path, &data, &len, NULL)) return NULL;
    char *sum = g_compute_checksum_for_data(G_CHECKSUM_SHA256, (const guchar *)data, len);
    g_free(data);
    return sum;
}

/* Copia las tablas instaladas (p. ej. /usr/share/amazingcalc/unidades.csv) a la carpeta del
 * usuario. Las que faltan se copian; las que ya están se reemplazan por la versión instalada
 * nueva sólo si el usuario no las cambió: en .tablas_instaladas se anota la huella de cada
 * tabla copiada, y si la copia del usuario ya no tiene esa huella, es suya y no se toca. */
static void copy_shared_tables(const char *from, const char *to)
{
    GDir *d = g_dir_open(from, 0, NULL);
    if (!d) return;
    char *list_path = g_build_filename(to, ".tablas_instaladas", NULL), *list = NULL;
    GHashTable *known = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, g_free);   /* nombre -> huella */
    if (g_file_get_contents(list_path, &list, NULL, NULL)) {
        char **lines = g_strsplit(list, "\n", -1);
        for (char **l = lines; *l; l++) {
            char *sp = strchr(*l, ' ');
            if (sp && sp > *l) g_hash_table_replace(known, g_strndup(*l, (gsize)(sp - *l)), g_strdup(sp + 1));
        }
        g_strfreev(lines);
        g_free(list);
    }
    int changed = 0;
    const char *name;
    while ((name = g_dir_read_name(d))) {
        if (!(g_str_has_suffix(name, ".csv") || g_str_has_suffix(name, ".db")) || strchr(name, ' ')) continue;
        char *src = g_build_filename(from, name, NULL), *dst = g_build_filename(to, name, NULL);
        char *src_sum = file_checksum(src), *dst_sum = file_checksum(dst);
        const char *old_sum = g_hash_table_lookup(known, name);
        int copy = 0;
        if (!src_sum) copy = 0;
        else if (!g_file_test(dst, G_FILE_TEST_EXISTS)) copy = 1;                       /* falta */
        else if (dst_sum && strcmp(dst_sum, src_sum) == 0) copy = 0;                    /* ya es igual */
        else if (old_sum && dst_sum && strcmp(dst_sum, old_sum) == 0) copy = 1;         /* sin cambios del usuario */
        if (copy) {
            char *data;
            gsize len;
            if (g_file_get_contents(src, &data, &len, NULL)) {
                if (g_file_set_contents(dst, data, (gssize)len, NULL)) {
                    g_hash_table_replace(known, g_strdup(name), g_strdup(src_sum));
                    changed = 1;
                }
                g_free(data);
            }
        } else if (src_sum && dst_sum && strcmp(dst_sum, src_sum) == 0 && (!old_sum || strcmp(old_sum, src_sum) != 0)) {
            g_hash_table_replace(known, g_strdup(name), g_strdup(src_sum));   /* igual a la instalada */
            changed = 1;
        }
        g_free(src_sum);
        g_free(dst_sum);
        g_free(src);
        g_free(dst);
    }
    g_dir_close(d);
    if (changed) {
        GString *s = g_string_new(NULL);
        GHashTableIter it;
        gpointer k, v;
        g_hash_table_iter_init(&it, known);
        while (g_hash_table_iter_next(&it, &k, &v)) g_string_append_printf(s, "%s %s\n", (char *)k, (char *)v);
        g_file_set_contents(list_path, s->str, (gssize)s->len, NULL);
        g_string_free(s, TRUE);
    }
    g_hash_table_destroy(known);
    g_free(list_path);
}

/* Elige la carpeta de datos: NCALC_DATOS (o NCALC_DATA); o datos/ (o data/) junto al ejecutable (versión portátil); o
 * datos/ del proyecto si se ejecuta desde build/Linux (o build/); o ~/.local/share/amazingcalc
 * (instalada). */
static void find_data_dir(void)
{
    const char *env = getenv("NCALC_DATOS");
    if (!env || !*env) env = getenv("NCALC_DATA");
    char exe[4096];
    ssize_t n = readlink("/proc/self/exe", exe, sizeof exe - 1);
    if (n > 0) {
        exe[n] = 0;
        char *dir = g_path_get_dirname(exe);
        g_strlcpy(exe_dir, dir, sizeof exe_dir);
        g_free(dir);
    } else {
        g_strlcpy(exe_dir, ".", sizeof exe_dir);
    }
    if (env && *env) {
        g_strlcpy(g.data_dir, env, sizeof g.data_dir);
        return;
    }
    char *cand = g_build_filename(exe_dir, calc_data_folder(exe_dir), NULL);
    if (g_file_test(cand, G_FILE_TEST_IS_DIR)) {
        g_strlcpy(g.data_dir, cand, sizeof g.data_dir);
        g_free(cand);
        return;
    }
    g_free(cand);
    /* raíz del proyecto: arriba de build/ o dos niveles arriba de build/Linux */
    char *proj = g_path_get_dirname(exe_dir);
    char *base = g_path_get_basename(exe_dir), *pbase = g_path_get_basename(proj);
    int in_build = strcmp(base, "build") == 0;
    if (!in_build && strcmp(base, "Linux") == 0 && strcmp(pbase, "build") == 0) {
        char *up = g_path_get_dirname(proj);
        g_free(proj);
        proj = up;
        in_build = 1;
    }
    g_free(base);
    g_free(pbase);
    if (in_build) {
        cand = g_build_filename(proj, "datos", NULL);
        g_free(proj);
        proj = NULL;
        if (g_file_test(cand, G_FILE_TEST_IS_DIR)) {
            g_strlcpy(g.data_dir, cand, sizeof g.data_dir);
            g_free(cand);
            return;
        }
        g_free(cand);
    }
    g_free(proj);
    char *user = g_build_filename(g_get_user_data_dir(), "amazingcalc", NULL);
    /* antes de la versión 1.0 la carpeta se llamaba nuevacalc: se conserva lo del usuario */
    char *old = g_build_filename(g_get_user_data_dir(), "nuevacalc", NULL);
    if (!g_file_test(user, G_FILE_TEST_EXISTS) && g_file_test(old, G_FILE_TEST_IS_DIR)) g_rename(old, user);
    g_free(old);
    g_mkdir_with_parents(user, 0755);
    char *prefix = g_path_get_dirname(exe_dir);
    char *shared = g_build_filename(prefix, "share", "amazingcalc", NULL);
    copy_shared_tables(shared, user);
    g_free(shared);
    g_free(prefix);
    g_strlcpy(g.data_dir, user, sizeof g.data_dir);
    g_free(user);
}

/* ======================================================================
 * Configuración (ventana.ini, el mismo formato que en Windows)
 * ====================================================================== */

/* valores de ventana.ini; los que falten quedan con su valor por omisión */
typedef struct {
    int x, y, w, h;             /* posición y tamaño de la ventana */
    int angle, base, fmt, digits, top;
    int mode, basen, word, sign, fden, fmixed;
    int lang, theme;            /* idioma (0 español, 1 inglés) y tema (ThemeId) */
    int mem;                    /* memoria elegida (0-9) */
} Config;

/* ruta de ventana.ini en la carpeta de datos (liberar con g_free) */
static char *config_path(void)
{
    return g_build_filename(g.data_dir, "ventana.ini", NULL);
}

/* aplica una línea clave=valor de la configuración */
static void config_line(Config *cf, char *line)
{
    int v;
    unsigned col;
    char key[32];
    /* textos y colores (hexadecimales) de las opciones de pantalla */
    if (!strncmp(line, "fuente=", 7)) { g_strlcpy(disp.font, line + 7, sizeof disp.font); return; }
    if (!strncmp(line, "cnv_de=", 7)) { g_strlcpy(g.cnv_from, line + 7, sizeof g.cnv_from); return; }
    if (!strncmp(line, "cnv_a=", 6)) { g_strlcpy(g.cnv_to, line + 6, sizeof g.cnv_to); return; }
    if (pomo_config_line(line)) return;
    if (calc_fin_config_line(g.calc, line)) return;   /* cuadro Tasa: fin_...= */
    if (cur_config_line(line)) return;                 /* monedas_...= */
    if (sc_config_line(line)) return;   /* atajo.nombre=Ctrl+T */
    if (sscanf(line, "colorresultado=%x", &col) == 1) { disp.result_color = col; return; }
    if (sscanf(line, "colorpantalla=%x", &col) == 1) { disp.panel_color = col; return; }
    if (sscanf(line, "%31[^=]=%d", key, &v) != 2) return;
    if (!strcmp(key, "x")) cf->x = v;
    else if (!strcmp(key, "y")) cf->y = v;
    else if (!strcmp(key, "ancho")) cf->w = v;
    else if (!strcmp(key, "alto")) cf->h = v;
    else if (!strcmp(key, "angulo") && v >= 0 && v <= 2) cf->angle = v;
    else if (!strcmp(key, "base") && v >= 2 && v <= 36) cf->base = v;
    else if (!strcmp(key, "formato") && v >= 0 && v <= 3) cf->fmt = v;
    else if (!strcmp(key, "digitos") && v >= 0 && v <= 17) cf->digits = v;
    else if (!strcmp(key, "encima")) cf->top = v != 0;
    else if (!strcmp(key, "modo") && v >= 0 && v < MODE_COUNT) cf->mode = v;
    else if (!strcmp(key, "basen") && v >= 2 && v <= 36) cf->basen = v;
    else if (!strcmp(key, "palabra") && (v == 8 || v == 16 || v == 32 || v == 64)) cf->word = v;
    else if (!strcmp(key, "signo")) cf->sign = v != 0;
    else if (!strcmp(key, "fracden") && v >= 2 && v <= 1000000) cf->fden = v;
    else if (!strcmp(key, "fracmixta")) cf->fmixed = v != 0;
    else if (!strcmp(key, "idioma") && (v == CALC_LANG_ES || v == CALC_LANG_EN)) cf->lang = v;
    else if (!strcmp(key, "tema") && v >= 0 && v < THEME_COUNT) cf->theme = v;
    else if (!strcmp(key, "memoria") && v >= 0 && v < N_MEMORIES) cf->mem = v;
    else if (!strcmp(key, "comadecimal")) disp.dec_comma = v != 0;
    else if (!strcmp(key, "miles") && v >= 0 && v < GROUP_COUNT) disp.group = (DispGroup)v;
    else if (!strcmp(key, "alineacion") && v >= ALIGN_LEFT && v <= ALIGN_RIGHT) disp.align = (DispAlign)v;
    else if (!strcmp(key, "tamfuente") && v >= 0 && v <= 72) disp.font_size = v;
    else if (!strcmp(key, "logica") && v >= 0 && v < LOGIC_COUNT) g.logic = v;
    else if (!strcmp(key, "parentesis")) g.autoparen = v != 0;
    else if (!strcmp(key, "horizontal")) g.landscape = v != 0;
    else if (!strcmp(key, "ayuda") && v >= 0 && v < HELP_COUNT) help_mode = v;
}

/* lee la configuración (de la base; si aún no está ahí, de ventana.ini); las claves que faltan
 * quedan con su valor por omisión */
static void config_load(Config *cf)
{
    cf->x = cf->y = -100000;
    cf->w = cf->h = 0;
    cf->angle = ANG_DEG; cf->base = 10; cf->fmt = FMT_NORMAL; cf->digits = 12; cf->top = 0;
    cf->mode = -1; cf->basen = 12; cf->word = 32; cf->sign = 1; cf->fden = 10000; cf->fmixed = 1;
    cf->lang = CALC_LANG_EN;   /* la primera vez, en inglés; se cambia en Opciones */
    cf->theme = THEME_LIGHT; cf->mem = 0;
    g.logic = LOGIC_ALGEBRAIC;
    g.autoparen = 1;
    char *text = calc_settings_get(g.calc), *file_text = NULL;
    if (!text) {   /* sin configuración en la base: ventana.ini, si quedó (no se pudo pasar a la base) */
        char *path = config_path();
        g_file_get_contents(path, &file_text, NULL, NULL);
        g_free(path);
    }
    for (char *line = text ? text : file_text; line && *line;) {
        char *e = line + strcspn(line, "\r\n"), end = *e;
        *e = 0;
        config_line(cf, line);
        line = end ? e + 1 : e;
    }
    free(text);
    g_free(file_text);
    disp_fix();
    /* configuración anterior a los modos: se deduce de la base */
    if (cf->mode < 0) {
        cf->mode = cf->base == 16 ? MODE_HEX : cf->base == 2 ? MODE_BIN : cf->base == 8 ? MODE_OCT :
                   cf->base == 10 ? MODE_DEC : MODE_BASEN;
        if (cf->mode == MODE_BASEN) cf->basen = cf->base;
    }
}

/* guarda en la base posición, tamaño, modo, formato, idioma, tema y lo demás (antes ventana.ini) */
static void config_save(void)
{
    if (no_config_save) return;   /* se pidieron los valores de fábrica */
    int x, y, w, h, digits;
    gtk_window_get_position(GTK_WINDOW(g.main), &x, &y);
    gtk_window_get_size(GTK_WINDOW(g.main), &w, &h);
    NumFormat fmt = calc_get_format(g.calc, &digits);
    GString *s = g_string_new(NULL);
    g_string_append_printf(s, "x=%d\ny=%d\nancho=%d\nalto=%d\nangulo=%d\nbase=%d\nformato=%d\ndigitos=%d\nencima=%d\n"
               "modo=%d\nbasen=%d\npalabra=%d\nsigno=%d\nfracden=%d\nfracmixta=%d\nidioma=%d\ntema=%d\n",
            x, y, w, h, (int)calc_get_angle(g.calc), calc_get_base(g.calc), (int)fmt, digits, topmost,
            (int)mode, basen, word_bits, word_signed, frac_den, frac_mixed,
            (int)calc_get_language(), (int)g.theme);
    g_string_append_printf(s, "memoria=%d\ncomadecimal=%d\nmiles=%d\nalineacion=%d\ntamfuente=%d\ncolorresultado=%x\ncolorpantalla=%x\n",
            g.mem_slot, disp.dec_comma, (int)disp.group, (int)disp.align, disp.font_size, disp.result_color, disp.panel_color);
    g_string_append_printf(s, "logica=%d\nparentesis=%d\nhorizontal=%d\nayuda=%d\n", g.logic, g.autoparen, g.landscape, help_mode);
    static char extra[16384];
    extra[0] = 0;
    pomo_config_write(extra, sizeof extra);
    calc_fin_config_write(g.calc, extra, sizeof extra);
    cur_config_write(extra, sizeof extra);
    sc_config_write(extra, sizeof extra);
    g_string_append(s, extra);
    if (disp.font[0]) g_string_append_printf(s, "fuente=%s\n", disp.font);
    if (g.cnv_from[0] && g.cnv_to[0]) g_string_append_printf(s, "cnv_de=%s\ncnv_a=%s\n", g.cnv_from, g.cnv_to);
    char err[300];
    if (calc_settings_put(g.calc, s->str, err, sizeof err)) {   /* ya está en la base: ventana.ini sobra */
        char *ini = config_path();
        g_remove(ini);
        g_free(ini);
    }
    g_string_free(s, TRUE);
}

/* ======================================================================
 * Historial
 * ====================================================================== */

/* baja el historial hasta la última línea (se llama cuando GTK ya calculó el tamaño) */
static gboolean scroll_history_bottom(gpointer ud)
{
    (void)ud;
    GtkAdjustment *a = gtk_scrolled_window_get_vadjustment(GTK_SCROLLED_WINDOW(w_hist_scroll));
    gtk_adjustment_set_value(a, gtk_adjustment_get_upper(a) - gtk_adjustment_get_page_size(a));
    return G_SOURCE_REMOVE;
}

/* agrega una línea al historial (se guardan las últimas 1000) */
static void history_add(const char *text, HistKind kind)
{
    static const char *const cls[] = { "hist-expr", "hist-result", "hist-print", "hist-error", "hist-result" };
    GList *rows = gtk_container_get_children(GTK_CONTAINER(w_hist));
    if (g_list_length(rows) > 1000) gtk_widget_destroy(GTK_WIDGET(rows->data));
    g_list_free(rows);

    char *valid = g_utf8_make_valid(text, -1);
    char shown[1400];
    if (kind == H_NUMBER) disp_localize(valid, shown, sizeof shown);
    else g_strlcpy(shown, valid, sizeof shown);
    GtkWidget *lbl = gtk_label_new(shown);
    gtk_label_set_ellipsize(GTK_LABEL(lbl), PANGO_ELLIPSIZE_END);
    gtk_label_set_xalign(GTK_LABEL(lbl), kind == H_EXPR || kind == H_PRINT ? 0.0f : 1.0f);
    gtk_widget_set_margin_start(lbl, 10);
    gtk_widget_set_margin_end(lbl, 10);
    gtk_widget_set_margin_top(lbl, 3);
    gtk_widget_set_margin_bottom(lbl, 3);
    gtk_widget_set_tooltip_text(lbl, shown);
    add_class(lbl, cls[kind]);

    GtkWidget *row = gtk_list_box_row_new();
    gtk_widget_set_can_focus(row, FALSE);
    gtk_container_add(GTK_CONTAINER(row), lbl);
    g_object_set_data_full(G_OBJECT(row), "texto", valid, g_free);   /* para reutilizarla con doble clic */
    g_object_set_data(G_OBJECT(row), "tipo", GINT_TO_POINTER(kind));
    gtk_widget_show_all(row);
    gtk_container_add(GTK_CONTAINER(w_hist), row);
    g_idle_add_full(G_PRIORITY_LOW, scroll_history_bottom, NULL, NULL);
}

/* aviso del panel de matrices en el historial: en el color de print() o de error */
void app_note(const char *text, int is_error)
{
    history_add(text, is_error ? H_ERROR : H_PRINT);
}

/* agrega al historial el texto de print(), una línea del historial por cada línea */
void app_print_line(const char *text)
{
    /* una línea del historial por cada línea del texto */
    char **lines = g_strsplit(text, "\n", -1);
    for (char **l = lines; *l; l++) history_add(*l, H_PRINT);
    g_strfreev(lines);
}

/* el motor llama a esta función por cada print() de un programa */
static void on_print(const char *text, void *ud)
{
    (void)ud;
    if (g.print_target == PRINT_EDITOR) editor_append_output(text);
    else app_print_line(text);
}

/* muestra el resultado grande (en rojo si es un error) */
static void set_result(const char *text, int is_error)
{
    result_text[0] = 0;   /* set_result_value lo vuelve a poner si es un número */
    gtk_label_set_text(GTK_LABEL(w_result), text);
    GtkStyleContext *sc = gtk_widget_get_style_context(w_result);
    if (is_error) gtk_style_context_add_class(sc, "error");
    else gtk_style_context_remove_class(sc, "error");
}

/* 1 si en el modo actual los números se muestran con el símbolo decimal y separadores elegidos
 * (no en los modos enteros, ni en IP, donde 192.168.1.10 no es un número decimal) */
static int mode_localizes(void)
{
    return mode_base() == 10 && !cur->integer && mode != MODE_IP && mode != MODE_ROMAN;
}

/* muestra un resultado numérico (texto del motor); local: con el formato de pantalla elegido */
static void set_result_value(const char *text, int local)
{
    char shown[1400];
    if (local) disp_localize(text, shown, sizeof shown);
    else g_strlcpy(shown, text, sizeof shown);
    set_result(shown, 0);
    g_strlcpy(result_text, text, sizeof result_text);
    result_local = local;
}

/* doble clic en una línea del historial: la inserta en la entrada (los números, tal como los
 * entiende el motor) */
static void on_history_activated(GtkListBox *box, GtkListBoxRow *row, gpointer ud)
{
    (void)box; (void)ud;
    if (GPOINTER_TO_INT(g_object_get_data(G_OBJECT(row), "tipo")) == H_ERROR) return;
    const char *t = g_object_get_data(G_OBJECT(row), "texto");
    if (t) app_insert(t);
}

/* ======================================================================
 * Barra de estado y marcas de los menús
 * ====================================================================== */

/* escribe la barra de estado y marca en los menús el modo, ángulo, formato... actuales */
static void update_status(void)
{
    static const char *const ang[] = { "DEG", "RAD", "GRAD" };
    static const char *const fmt[] = { "Normal", "Fijo", "Científico", "Ingeniería" };
    char buf[128];
    int digits;
    NumFormat f = calc_get_format(g.calc, &digits);
    AngleMode a = calc_get_angle(g.calc);

    /* modo; en los modos enteros, el tamaño de palabra en lugar de la unidad de ángulo y el formato */
    if (mode == MODE_BASEN) snprintf(buf, sizeof buf, "Base %d", basen);
    else g_strlcpy(buf, T(cur->tag), sizeof buf);
    if (g.logic != LOGIC_ALGEBRAIC) {   /* la lógica va junto al modo: "DEC · RPN" */
        size_t bl = strlen(buf);
        snprintf(buf + bl, sizeof buf - bl, " · %s", T(logic_tag((Logic)g.logic)));
    }
    if (shifted) {   /* Shift pulsado: "DEC · ⇧" */
        size_t bl = strlen(buf);
        snprintf(buf + bl, sizeof buf - bl, " · ⇧");
    }
    gtk_label_set_text(GTK_LABEL(w_status[0]), buf);
    if (mode == MODE_TIME && watch_state_text(&watch)[0]) {   /* el cronómetro, en el lugar del formato */
        gtk_label_set_text(GTK_LABEL(w_status[1]), "⏱");
        gtk_label_set_text(GTK_LABEL(w_status[2]), T(watch_state_text(&watch)));
    } else if (cur->integer) {
        snprintf(buf, sizeof buf, "%d bits %s", word_bits, T(word_signed ? "con signo" : "sin signo"));
        gtk_label_set_text(GTK_LABEL(w_status[1]), buf);
        gtk_label_set_text(GTK_LABEL(w_status[2]), T("Enteros"));
    } else if (mode == MODE_CPLX) {
        gtk_label_set_text(GTK_LABEL(w_status[1]), ang[a]);
        gtk_label_set_text(GTK_LABEL(w_status[2]), calc_has_var(g.calc, "i") ? T("¡i es una variable! use 1i") : "i = √-1");
    } else if (mode == MODE_STAT) {
        gtk_label_set_text(GTK_LABEL(w_status[1]), ang[a]);
        snprintf(buf, sizeof buf, T("datos: %d"), calc_stat_count(g.calc));
        gtk_label_set_text(GTK_LABEL(w_status[2]), buf);
    } else if (mode == MODE_FRAC) {
        gtk_label_set_text(GTK_LABEL(w_status[1]), T(frac_mixed ? "mixtas" : "impropias"));
        snprintf(buf, sizeof buf, T("denominador ≤ %d"), frac_den);
        gtk_label_set_text(GTK_LABEL(w_status[2]), buf);
    } else {
        gtk_label_set_text(GTK_LABEL(w_status[1]), ang[a]);
        snprintf(buf, sizeof buf, T("%s · %d dígitos"), T(fmt[f]), digits);
        gtk_label_set_text(GTK_LABEL(w_status[2]), buf);
    }

    updating = 1;
    gtk_check_menu_item_set_active(GTK_CHECK_MENU_ITEM(mi_angle[a]), TRUE);
    for (int i = 0; i < MODE_COUNT; i++)
        if (i != MODE_BASEN) gtk_check_menu_item_set_active(GTK_CHECK_MENU_ITEM(mi_mode[i]), mode == (ModeId)i);
    for (int b = 2; b <= 36; b++)
        gtk_check_menu_item_set_active(GTK_CHECK_MENU_ITEM(mi_basen[b]), mode == MODE_BASEN && b == basen);
    for (int i = 0; i < 4; i++)
        gtk_check_menu_item_set_active(GTK_CHECK_MENU_ITEM(mi_word[i]), WORD_CHOICES[i] == word_bits);
    gtk_check_menu_item_set_active(GTK_CHECK_MENU_ITEM(mi_signed), word_signed);
    for (int i = 0; i < N_FRAC_DEN; i++)
        gtk_check_menu_item_set_active(GTK_CHECK_MENU_ITEM(mi_fracden[i]), FRAC_DENS[i] == frac_den);
    gtk_check_menu_item_set_active(GTK_CHECK_MENU_ITEM(mi_improper), !frac_mixed);
    gtk_check_menu_item_set_active(GTK_CHECK_MENU_ITEM(mi_fmt[f]), TRUE);
    for (int i = 0; i < 6; i++)
        gtk_check_menu_item_set_active(GTK_CHECK_MENU_ITEM(mi_dig[i]), DIGIT_CHOICES[i] == digits);
    gtk_check_menu_item_set_active(GTK_CHECK_MENU_ITEM(mi_top), topmost);
    gtk_check_menu_item_set_active(GTK_CHECK_MENU_ITEM(mi_landscape), g.landscape);
    for (int i = 0; i < LOGIC_COUNT; i++) gtk_check_menu_item_set_active(GTK_CHECK_MENU_ITEM(mi_logic[i]), g.logic == i);
    gtk_widget_set_sensitive(mi_rpn_menu, g.logic == LOGIC_RPN);
    updating = 0;
}

/* Modo > Grados / Radianes / Gradianes */
static void on_angle(GtkCheckMenuItem *it, gpointer data)
{
    if (updating || !gtk_check_menu_item_get_active(it)) return;
    calc_set_angle(g.calc, (AngleMode)GPOINTER_TO_INT(data));
    update_status();
}

/* globo de la tecla i del teclado: título en negrita, qué hace, sintaxis o ejemplo, Shift y RPN */
static gboolean on_key_tip(GtkWidget *w, gint x, gint y, gboolean kb, GtkTooltip *tip, gpointer data)
{
    (void)w; (void)x; (void)y; (void)kb;
    int i = GPOINTER_TO_INT(data);
    char title[200], body[1200];
    if (i < 0 || i >= cur->nkeys || !help_tips_on() ||
        !help_key(&cur->keys[i], (int)mode, shifted, g.logic == LOGIC_RPN, title, sizeof title, body, sizeof body)) return FALSE;
    char *mt = g_markup_escape_text(title, -1), *mb = g_markup_escape_text(body, -1);
    char *markup = g_strdup_printf("<b>%s</b>\n%s", mt, mb);
    gtk_tooltip_set_markup(tip, markup);
    g_free(markup);
    g_free(mt);
    g_free(mb);
    return TRUE;
}

static gboolean on_key_enter(GtkWidget *w, GdkEventCrossing *ev, gpointer data)
{
    (void)w; (void)ev;
    int i = GPOINTER_TO_INT(data);
    char line[700];
    if (i >= 0 && i < cur->nkeys && help_key_status(&cur->keys[i], (int)mode, shifted, g.logic == LOGIC_RPN, line, sizeof line))
        app_status_help(line);
    return FALSE;
}

/* ======================================================================
 * Modos
 * ====================================================================== */

static void fill_keypad(void);
static void rpn_refresh(void);

/* pasa al motor la base, el tamaño de palabra y la presentación del modo */
static void apply_mode(void)
{
    int b = mode_base();
    calc_set_base(g.calc, b);
    calc_set_input_base(g.calc, b);
    calc_set_word(g.calc, cur->integer ? word_bits : 0, word_signed);
    calc_set_display(g.calc, (DisplayMode)cur->disp);
    calc_set_fraction(g.calc, frac_den, frac_mixed);
    calc_set_complex(g.calc, cur->cplx);
}

/* muestra el último resultado en la base y el tamaño de palabra nuevos */
static void show_ans(void)
{
    char out[256], err[256];
    if (calc_eval_text(g.calc, "ans", out, sizeof out, err, sizeof err) == CALC_VALUE) set_result_value(out, mode_localizes());
}

/* cambia de modo: motor, teclado, barra de estado y resultado */
static void set_mode(ModeId m)
{
    mode = m;
    cur = &MODES[m];
    shifted = 0;
    apply_mode();
    fill_keypad();
    ascii_mode_changed();   /* la tabla ASCII muestra los códigos en la base nueva */
    matrix_set_visible(m == MODE_MAT);   /* el panel de la cuadrícula, sólo en Matrices */
    update_status();
    show_ans();
    if (g.logic == LOGIC_RPN) rpn_refresh();   /* la pila, en la base del modo nuevo */
}

/* los elementos de menú de modo se marcan como opciones: sólo cuenta el que se activa */
static void on_mode(GtkCheckMenuItem *it, gpointer data)
{
    (void)it;
    if (updating) return;
    set_mode((ModeId)GPOINTER_TO_INT(data));
}

/* Modo > Base N > Base b */
static void on_basen(GtkCheckMenuItem *it, gpointer data)
{
    (void)it;
    if (updating) return;
    basen = GPOINTER_TO_INT(data);
    set_mode(MODE_BASEN);
}

/* Modo > Tamaño de palabra > n bits */
static void on_word(GtkCheckMenuItem *it, gpointer data)
{
    (void)it;
    if (updating) return;
    word_bits = GPOINTER_TO_INT(data);
    apply_mode();
    update_status();
    show_ans();
}

/* Modo > Opciones de fracciones > Denominador hasta n */
static void on_fracden(GtkCheckMenuItem *it, gpointer data)
{
    (void)it;
    if (updating) return;
    frac_den = GPOINTER_TO_INT(data);
    apply_mode();
    update_status();
    show_ans();
}

/* Modo > Opciones de fracciones > Fracciones impropias */
static void on_improper(GtkCheckMenuItem *it, gpointer data)
{
    (void)data;
    if (updating) return;
    frac_mixed = !gtk_check_menu_item_get_active(it);
    apply_mode();
    update_status();
    show_ans();
}

/* Modo > Tamaño de palabra > Con signo */
static void on_signed(GtkCheckMenuItem *it, gpointer data)
{
    (void)data;
    if (updating) return;
    word_signed = gtk_check_menu_item_get_active(it);
    apply_mode();
    update_status();
    show_ans();
}

/* Formato > Normal / Fijo / Científico / Ingeniería */
static void on_format(GtkCheckMenuItem *it, gpointer data)
{
    if (updating || !gtk_check_menu_item_get_active(it)) return;
    int d;
    calc_get_format(g.calc, &d);
    calc_set_format(g.calc, (NumFormat)GPOINTER_TO_INT(data), d);
    update_status();
}

/* Formato > n dígitos */
static void on_digits(GtkCheckMenuItem *it, gpointer data)
{
    (void)it;
    if (updating) return;
    int d;
    NumFormat f = calc_get_format(g.calc, &d);
    calc_set_format(g.calc, f, GPOINTER_TO_INT(data));
    update_status();
}

/* Ver > Siempre visible */
static void on_topmost(GtkCheckMenuItem *it, gpointer data)
{
    (void)data;
    if (updating) return;
    topmost = gtk_check_menu_item_get_active(it);
    gtk_window_set_keep_above(GTK_WINDOW(g.main), topmost);
}

/* ======================================================================
 * Evaluación
 * ====================================================================== */

void app_after_run(void)
{
    update_status();
    memory_refresh();
    tables_refresh();
    matrix_refresh();
}

/* guarda una entrada para recuperarla con las flechas (sin repetir la última) */
static void remember_input(const char *s)
{
    if (ninputs > 0 && strcmp(inputs[ninputs - 1], s) == 0) { input_pos = ninputs; return; }
    char **ni = realloc(inputs, (size_t)(ninputs + 1) * sizeof *ni);
    if (!ni) return;
    inputs = ni;
    inputs[ninputs++] = g_strdup(s);
    input_pos = ninputs;
}

/* calcula lo escrito en la línea de entrada y lo agrega al historial */
static void rpn_enter(void);

static void evaluate(void)
{
    if (g.logic == LOGIC_RPN) { rpn_enter(); return; }
    const char *t = gtk_entry_get_text(GTK_ENTRY(w_input));
    if (!*t) return;
    char *src = g_strdup(t);
    if (g.autoparen) {   /* Completar paréntesis: cos(5 se calcula como cos(5) */
        size_t n = strlen(src) + 64;
        char *fixed = g_malloc(n);
        if (close_parens(src, fixed, n) > 0) {
            g_free(src);
            src = fixed;
            gtk_entry_set_text(GTK_ENTRY(w_input), src);
        } else {
            g_free(fixed);
        }
    }
    history_add(src, H_EXPR);
    remember_input(src);

    char out[1024], err[512];
    g.print_target = PRINT_MAIN;
    calc_set_as_entered(g.calc, g.logic == LOGIC_AS_ENTERED);   /* sólo la línea de la calculadora */
    CalcStatus st = calc_eval_text(g.calc, src, out, sizeof out, err, sizeof err);
    calc_set_as_entered(g.calc, 0);
    switch (st) {
    case CALC_VALUE: {   /* número (o complejo, o matriz): con el formato de pantalla si el modo lo usa */
        int local = mode_localizes();
        history_add(out, local ? H_NUMBER : H_RESULT);
        set_result_value(out, local);
        gtk_entry_set_text(GTK_ENTRY(w_input), "");
        break;
    }
    case CALC_TEXT: {
        char *line = g_strdup_printf("\"%s\"", out);
        history_add(line, H_RESULT);
        set_result(line, 0);
        g_free(line);
        gtk_entry_set_text(GTK_ENTRY(w_input), "");
        break;
    }
    case CALC_NOVALUE:
        set_result("✓", 0);
        gtk_entry_set_text(GTK_ENTRY(w_input), "");
        break;
    case CALC_ERROR:
        history_add(err, H_ERROR);
        set_result(T("Error"), 1);
        gtk_editable_select_region(GTK_EDITABLE(w_input), 0, -1);
        break;
    }
    g_free(src);
    app_after_run();   /* también actualiza la barra de estado (Estadística muestra los datos) */
}

/* inserta texto en la posición del cursor (reemplaza la selección) */
static void input_insert(const char *text)
{
    GtkEditable *e = GTK_EDITABLE(w_input);
    gtk_editable_delete_selection(e);
    int pos = gtk_editable_get_position(e);
    gtk_editable_insert_text(e, text, -1, &pos);
    gtk_editable_set_position(e, pos);
}

/* trae la calculadora al frente e inserta text en la línea de entrada */
void app_insert(const char *text)
{
    gtk_window_present(GTK_WINDOW(g.main));
    focus_input();
    input_insert(text);
}

/* pone run en la línea de entrada y lo calcula (teclas de cálculo inmediato) */
static void run_text(const char *run)
{
    gtk_entry_set_text(GTK_ENTRY(w_input), run);
    evaluate();
}

/* ---------- memorias M0-M9 (variables mem0..mem9) ---------- */

/* rótulo de la tecla de la memoria elegida: M0..M9 */
static void update_mem_label(void)
{
    char lbl[8];
    snprintf(lbl, sizeof lbl, "M%d", g.mem_slot);
    if (w_mem_key) gtk_button_set_label(GTK_BUTTON(w_mem_key), lbl);
}

/* busca el valor (ya formateado) de una variable para el menú de memorias */
typedef struct { const char *name; char value[160]; int found; } VarFind;
static void var_find_cb(const char *name, const char *value, void *ud)
{
    VarFind *vf = ud;
    if (strcmp(name, vf->name) == 0) {
        g_strlcpy(vf->value, value, sizeof vf->value);
        vf->found = 1;
    }
}

/* menú de memorias: elegir M0-M9 */
static void on_mem_pick(GtkMenuItem *it, gpointer data)
{
    (void)it;
    g.mem_slot = GPOINTER_TO_INT(data);
    update_mem_label();
}

/* menú de memorias: borrar la elegida (data = 0) o todas (data = 1) */
static void on_mem_clear(GtkMenuItem *it, gpointer data)
{
    (void)it;
    int all = GPOINTER_TO_INT(data);
    for (int s = 0; s < N_MEMORIES; s++) {
        if (!all && s != g.mem_slot) continue;
        char var[16];
        mem_var(s, var, sizeof var);
        calc_delete(g.calc, var);
    }
    app_after_run();
}

/* menú de la tecla de memoria: elegir M0-M9 (con su valor) o borrarlas */
static void memory_menu(GtkWidget *key)
{
    if (w_mem_menu) gtk_widget_destroy(w_mem_menu);
    GtkWidget *m = w_mem_menu = gtk_menu_new();
    for (int s = 0; s < N_MEMORIES; s++) {
        char var[16], shown[260];
        mem_var(s, var, sizeof var);
        VarFind vf = { var, "", 0 };
        calc_each_var(g.calc, var_find_cb, &vf);
        if (vf.found) {
            char loc[200];
            if (mode_localizes()) disp_localize(vf.value, loc, sizeof loc);
            else g_strlcpy(loc, vf.value, sizeof loc);
            snprintf(shown, sizeof shown, "M%d   =  %s", s, loc);
        } else {
            snprintf(shown, sizeof shown, "M%d   %s", s, T("(vacía)"));
        }
        GtkWidget *it = gtk_check_menu_item_new_with_label(shown);
        gtk_check_menu_item_set_draw_as_radio(GTK_CHECK_MENU_ITEM(it), TRUE);
        gtk_check_menu_item_set_active(GTK_CHECK_MENU_ITEM(it), s == g.mem_slot);
        g_signal_connect(it, "activate", G_CALLBACK(on_mem_pick), GINT_TO_POINTER(s));
        gtk_menu_shell_append(GTK_MENU_SHELL(m), it);
    }
    gtk_menu_shell_append(GTK_MENU_SHELL(m), gtk_separator_menu_item_new());
    char lbl[80];
    snprintf(lbl, sizeof lbl, T("Borrar M%d"), g.mem_slot);
    GtkWidget *it = gtk_menu_item_new_with_label(lbl);
    g_signal_connect(it, "activate", G_CALLBACK(on_mem_clear), GINT_TO_POINTER(0));
    gtk_menu_shell_append(GTK_MENU_SHELL(m), it);
    it = gtk_menu_item_new_with_label(T("Borrar todas las memorias"));
    g_signal_connect(it, "activate", G_CALLBACK(on_mem_clear), GINT_TO_POINTER(1));
    gtk_menu_shell_append(GTK_MENU_SHELL(m), it);
    gtk_widget_show_all(m);
    gtk_menu_popup_at_widget(GTK_MENU(m), key, GDK_GRAVITY_SOUTH_WEST, GDK_GRAVITY_NORTH_WEST, NULL);
}

/* Min, MR, M+ y la tecla de la memoria elegida */
static void memory_key(const Key *k, GtkWidget *key)
{
    char var[16], run[1200];
    mem_var(g.mem_slot, var, sizeof var);
    if (!strcmp(k->text, "sel")) { memory_menu(key); return; }
    if (!strcmp(k->text, "clr")) {   /* MC (Shift + Min): borra la memoria elegida */
        calc_delete(g.calc, var);
        char msg[120];
        snprintf(msg, sizeof msg, T("Memoria M%d borrada."), g.mem_slot);
        app_note(msg, 0);
        app_after_run();
        return;
    }
    if (!strcmp(k->text, "rcl")) {   /* MR: escribe el nombre de la memoria en la entrada */
        if (!calc_has_var(g.calc, var)) {
            char msg[120];
            snprintf(msg, sizeof msg, T("La memoria M%d está vacía."), g.mem_slot);
            app_note(msg, 1);
            return;
        }
        input_insert(var);
        return;
    }
    if (mem_run_text(k->text, g.mem_slot, calc_has_var(g.calc, var), gtk_entry_get_text(GTK_ENTRY(w_input)), run, sizeof run))
        run_text(run);
}

/* cnv> y <cnv: repiten la última conversión insertada desde la ventana de conversión */
static void conversion_key(const Key *k)
{
    if (!g.cnv_from[0] || !g.cnv_to[0]) {
        app_note(T("cnv> repite la última conversión: elíjala en la ventana de conversión y pulse Insertar."), 0);
        convert_show();
        return;
    }
    char run[1200];
    if (cnv_run_text(!strcmp(k->text, "back"), g.cnv_from, g.cnv_to, gtk_entry_get_text(GTK_ENTRY(w_input)), run, sizeof run))
        run_text(run);
}

void app_conversion_set(const char *from, const char *to)
{
    g_strlcpy(g.cnv_from, from, sizeof g.cnv_from);
    g_strlcpy(g.cnv_to, to, sizeof g.cnv_to);
}

/* ---------- lógica RPN: pila en lugar del historial (calc_rpn_* del motor) ---------- */

/* doble clic en un nivel de la pila: copia su valor a la entrada */
static void on_stack_activated(GtkListBox *box, GtkListBoxRow *row, gpointer ud)
{
    (void)box; (void)ud;
    const char *t = g_object_get_data(G_OBJECT(row), "texto");
    if (t && *t) app_insert(t);
}

/* vuelve a llenar la pila (X abajo, junto a la entrada, como en las calculadoras HP; al menos
 * X, Y, Z y T) y muestra x en el resultado grande */
static void rpn_refresh(void)
{
    if (!w_stack) return;
    GList *old = gtk_container_get_children(GTK_CONTAINER(w_stack));
    for (GList *l = old; l; l = l->next) gtk_widget_destroy(GTK_WIDGET(l->data));
    g_list_free(old);
    int depth = calc_rpn_depth(g.calc);
    int rows = depth > 4 ? depth : 4;
    static const char *const NAMES[] = { "X", "Y", "Z", "T" };
    char v[1100], shown[1400], name[12];
    for (int lv = rows - 1; lv >= 0; lv--) {
        v[0] = 0;
        if (lv < depth) calc_rpn_get(g.calc, lv, v, sizeof v);
        char *valid = g_utf8_make_valid(v, -1);
        if (valid[0] && mode_localizes()) disp_localize(valid, shown, sizeof shown);
        else g_strlcpy(shown, valid, sizeof shown);
        if (lv < 4) g_strlcpy(name, NAMES[lv], sizeof name);
        else snprintf(name, sizeof name, "%d", lv + 1);
        GtkWidget *box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
        GtkWidget *ln = gtk_label_new(name), *lval = gtk_label_new(shown);
        add_class(ln, lv == 0 ? "accent-text" : "hist-expr");
        gtk_label_set_width_chars(GTK_LABEL(ln), 3);
        gtk_label_set_xalign(GTK_LABEL(ln), 0.0f);
        gtk_label_set_xalign(GTK_LABEL(lval), 1.0f);
        gtk_label_set_ellipsize(GTK_LABEL(lval), PANGO_ELLIPSIZE_END);
        gtk_widget_set_tooltip_text(lval, shown);
        add_class(lval, "hist-result");
        gtk_box_pack_start(GTK_BOX(box), ln, FALSE, FALSE, 0);
        gtk_box_pack_start(GTK_BOX(box), lval, TRUE, TRUE, 0);
        gtk_widget_set_margin_start(box, 10);
        gtk_widget_set_margin_end(box, 10);
        gtk_widget_set_margin_top(box, 3);
        gtk_widget_set_margin_bottom(box, 3);
        GtkWidget *row = gtk_list_box_row_new();
        gtk_widget_set_can_focus(row, FALSE);
        gtk_container_add(GTK_CONTAINER(row), box);
        g_object_set_data_full(G_OBJECT(row), "texto", valid, g_free);
        gtk_widget_show_all(row);
        gtk_container_add(GTK_CONTAINER(w_stack), row);
    }
    GtkAdjustment *a = gtk_scrolled_window_get_vadjustment(GTK_SCROLLED_WINDOW(w_stack_scroll));
    gtk_adjustment_set_value(a, gtk_adjustment_get_upper(a));
    if (g.logic != LOGIC_RPN) return;
    if (depth > 0 && calc_rpn_get(g.calc, 0, v, sizeof v)) set_result_value(v, mode_localizes());
    else set_result("0", 0);
}

/* muestra la pila o el historial según la lógica */
static void show_stack_or_history(void)
{
    int rpn = g.logic == LOGIC_RPN;
    gtk_widget_set_visible(w_stack_scroll, rpn);
    gtk_widget_set_visible(w_hist_scroll, !rpn);
}

/* muestra el error en el resultado (en rojo); la pila no cambia */
static void rpn_fail(const char *err)
{
    set_result(err, 1);
    history_add(err, H_ERROR);
    gtk_widget_error_bell(g.main);
}

/* pone en la pila lo escrito en la entrada (número o expresión). 0 si hubo un error. */
static int rpn_take_input(void)
{
    const char *t = gtk_entry_get_text(GTK_ENTRY(w_input));
    if (!*t) return 1;
    char *src = g_strdup(t);
    size_t n = strlen(src) + 64;
    char *fixed = g_malloc(n);
    if (!g.autoparen || !close_parens(src, fixed, n)) g_strlcpy(fixed, src, n);
    char err[512];
    g.print_target = PRINT_MAIN;
    int ok = calc_rpn_push(g.calc, fixed, err, sizeof err) != CALC_ERROR;
    if (ok) {
        history_add(fixed, H_EXPR);   /* el historial (oculto en RPN) guarda lo que se escribió */
        remember_input(src);
        gtk_entry_set_text(GTK_ENTRY(w_input), "");
    } else {
        rpn_fail(err);
        gtk_editable_select_region(GTK_EDITABLE(w_input), 0, -1);
    }
    g_free(fixed);
    g_free(src);
    return ok;
}

/* órdenes de la pila: x↔y, R↓, R↑, último x, duplicar, quitar, CLx, borrar */
static void rpn_run_cmd(RpnCmd cmd)
{
    if (cmd != RPN_DUP && !rpn_take_input()) return;
    if (!calc_rpn_cmd(g.calc, cmd)) {
        rpn_fail(T(cmd == RPN_LASTX ? "No hay último x todavía." : "No hay valores suficientes en la pila."));
        return;
    }
    rpn_refresh();
}

/* aplica expr a la pila (x, y, z, t son sus niveles); si falla, la pila queda como estaba */
static void rpn_apply(const char *expr, int need, int pop)
{
    if (!rpn_take_input()) return;
    char err[512];
    g.print_target = PRINT_MAIN;
    if (calc_rpn_apply(g.calc, expr, need, pop, err, sizeof err) == CALC_ERROR) { rpn_fail(err); return; }
    rpn_refresh();
    app_after_run();
}

/* pone en la pila el valor de expr (π, una memoria...) */
static void rpn_push_expr(const char *expr)
{
    if (!rpn_take_input()) return;
    char err[512];
    g.print_target = PRINT_MAIN;
    if (calc_rpn_push(g.calc, expr, err, sizeof err) == CALC_ERROR) { rpn_fail(err); return; }
    rpn_refresh();
    app_after_run();
}

/* Enter: pone lo escrito en la pila; sin nada escrito, duplica x */
static void rpn_enter(void)
{
    if (gtk_entry_get_text_length(GTK_ENTRY(w_input)) > 0) {
        if (rpn_take_input()) rpn_refresh();
    } else {
        rpn_run_cmd(RPN_DUP);
    }
}

/* una tecla en modo RPN; 0 si la resuelve el teclado normal (dígitos, ⌫ escribiendo...) */
static int rpn_key_pressed(const Key *k, GtkWidget *key)
{
    int typing = gtk_entry_get_text_length(GTK_ENTRY(w_input)) > 0;
    switch (k->kind) {
    case K_EVAL:
        rpn_enter();
        return 1;
    case K_CLEAR:   /* CLx: borra lo escrito o, si no hay nada, pone x a 0 */
        if (typing) { gtk_entry_set_text(GTK_ENTRY(w_input), ""); rpn_refresh(); }
        else rpn_run_cmd(RPN_CLEAR_X);
        return 1;
    case K_BACK:
        if (typing) return 0;
        rpn_run_cmd(RPN_DROP);
        return 1;
    case K_NEG:
        if (typing) return 0;
        rpn_apply("-(x)", 1, 1);
        return 1;
    case K_MEM: {   /* STO, RCL y M+ trabajan con x */
        char var[16];
        mem_var(g.mem_slot, var, sizeof var);
        if (!strcmp(k->text, "sel")) { memory_menu(key); return 1; }
        if (!strcmp(k->text, "rcl")) {
            if (!calc_has_var(g.calc, var)) {
                char msg[120];
                snprintf(msg, sizeof msg, T("La memoria M%d está vacía."), g.mem_slot);
                app_note(msg, 1);
            } else {
                rpn_push_expr(var);
            }
            return 1;
        }
        if (!strcmp(k->text, "clr")) { calc_delete(g.calc, var); app_after_run(); return 1; }
        if (!rpn_take_input()) return 1;
        char err[512];
        if (!strcmp(k->text, "minus")) {   /* M−: memoria = memoria − x */
            char x[256], run[600];
            cnum r;
            if (calc_rpn_depth(g.calc) < 1 || !calc_rpn_get(g.calc, 0, x, sizeof x)) { rpn_fail(T("No hay valores suficientes en la pila.")); return 1; }
            if (mem_run_text("minus", g.mem_slot, calc_has_var(g.calc, var), x, run, sizeof run) &&
                calc_eval(g.calc, run, &r, err, sizeof err) == CALC_ERROR) rpn_fail(err);
            else { rpn_refresh(); app_after_run(); }
            return 1;
        }
        if (calc_rpn_store(g.calc, var, !strcmp(k->text, "plus"), err, sizeof err) == CALC_ERROR) rpn_fail(err);
        else { rpn_refresh(); app_after_run(); }
        return 1;
    }
    case K_CNV: {   /* cnv> y <cnv convierten x */
        if (!g.cnv_from[0] || !g.cnv_to[0]) return 0;   /* el teclado normal explica cómo elegirla */
        char run[400];
        if (cnv_run_text(!strcmp(k->text, "back"), g.cnv_from, g.cnv_to, "x", run, sizeof run)) rpn_apply(run, 1, 1);
        return 1;
    }
    case K_CONV:
    case K_MATRIX:
        return 0;
    default:
        break;
    }
    char expr[1200];
    int need, pop, cmd;
    switch (rpn_key(k, expr, sizeof expr, &need, &pop, &cmd)) {
    case RA_PUSH:  rpn_push_expr(expr); return 1;
    case RA_APPLY: rpn_apply(expr, need, pop); return 1;
    case RA_CMD:   rpn_run_cmd((RpnCmd)cmd); return 1;
    default:       return 0;   /* RA_INSERT: se escribe como siempre */
    }
}

/* cambia la lógica de cálculo: algebraica, como se introduce o RPN (Opciones, menú Modo, Ctrl+R) */
void app_set_logic(int logic)
{
    if (logic < 0 || logic >= LOGIC_COUNT) return;
    if (logic == LOGIC_RPN && g.logic != LOGIC_RPN) logic_before_rpn = g.logic;
    int was_rpn = g.logic == LOGIC_RPN;
    g.logic = logic;
    if (!g.main) return;
    fill_keypad();   /* en RPN, = es Enter, ( es x↔y... */
    show_stack_or_history();
    update_status();
    if (logic == LOGIC_RPN) rpn_refresh();
    else if (was_rpn) show_ans();
    options_sync();
}

void app_set_autoparen(int on)
{
    g.autoparen = on != 0;
    options_sync();
}

/* Modo > Lógica ...: el elemento de RPN activado otra vez (Ctrl+R) vuelve a la lógica anterior */
static void on_logic(GtkCheckMenuItem *it, gpointer data)
{
    if (updating) return;
    int v = GPOINTER_TO_INT(data);
    if (gtk_check_menu_item_get_active(it)) app_set_logic(v);
    else if (v == LOGIC_RPN && g.logic == LOGIC_RPN) app_set_logic(logic_before_rpn);
    else update_status();   /* no se puede desmarcar la lógica actual */
    focus_input();
}

/* Modo > Pila RPN > orden; data = RpnCmd */
static void on_rpn_cmd(GtkMenuItem *it, gpointer data)
{
    (void)it;
    if (g.logic == LOGIC_RPN) rpn_run_cmd((RpnCmd)GPOINTER_TO_INT(data));
    focus_input();
}

/* ======================================================================
 * Cronómetro del modo Tiempo (lógica en ../common/cronometro.c)
 * ====================================================================== */

static double now_ms(void) { return (double)(g_get_monotonic_time() / 1000); }

/* muestra el tiempo del cronómetro en el resultado grande */
static void watch_show(void)
{
    char b[64];
    watch_format(watch_shown(&watch, now_ms()), b, sizeof b);
    set_result(b, 0);
}

/* deja el tiempo mostrado en ans (en horas), para usarlo en un cálculo o guardarlo en una memoria */
static void watch_to_ans(void)
{
    char num[64], err[256];
    cnum r;
    snprintf(num, sizeof num, "%.17g", watch_shown(&watch, now_ms()) / 3600000.0);
    calc_eval(g.calc, num, &r, err, sizeof err);
}

static gboolean watch_tick(gpointer ud);

/* el temporizador que refresca la pantalla corre sólo mientras el cronómetro avanza */
static void watch_timer(void)
{
    if (watch_ticking(&watch) && !watch_source) watch_source = g_timeout_add(40, watch_tick, NULL);
    else if (!watch_ticking(&watch) && watch_source) { g_source_remove(watch_source); watch_source = 0; }
}

/* temporizador: refresca el tiempo y avisa cuando la cuenta regresiva llega a cero */
static gboolean watch_tick(gpointer ud)
{
    (void)ud;
    int was = watch.finished;
    watch_elapsed(&watch, now_ms());   /* detiene la cuenta regresiva en cero */
    if (mode == MODE_TIME) watch_show();
    if (watch.finished && !was) {
        gdk_display_beep(gdk_display_get_default());
        watch_to_ans();
        app_note(T("La cuenta regresiva llegó a cero."), 0);
    }
    if (watch_ticking(&watch)) return G_SOURCE_CONTINUE;
    watch_source = 0;
    update_status();
    return G_SOURCE_REMOVE;
}

/* tiempo de partida de la cuenta regresiva, en horas: lo escrito (1:30:00), si no el tiempo del
 * cronómetro, si no ans. 0 si no hay ninguno (o hay un error, que queda en el historial) */
static double count_from_hours(int *failed)
{
    const char *in = gtk_entry_get_text(GTK_ENTRY(w_input));
    char err[512];
    cnum r = 0;
    double h = 0;
    *failed = 0;
    if (in[0]) {
        if (calc_eval(g.calc, in, &r, err, sizeof err) == CALC_ERROR) {
            history_add(err, H_ERROR);
            set_result(T("Error"), 1);
            *failed = 1;
        } else {
            h = r;
            gtk_entry_set_text(GTK_ENTRY(w_input), "");
        }
    } else if (watch.base_ms > 0) {
        h = watch.base_ms / 3600000.0;
    } else if (calc_eval(g.calc, "ans", &r, err, sizeof err) != CALC_ERROR) {
        h = r;
    }
    return h > 0 ? h : 0;
}

/* orden del cronómetro: start, stop, lap, reset, count o now (cambia al modo Tiempo si hace falta) */
static void watch_command(const char *c)
{
    if (mode != MODE_TIME) set_mode(MODE_TIME);
    double t = now_ms();
    if (!strcmp(c, "start")) watch_start(&watch, t);
    else if (!strcmp(c, "stop")) { watch_stop(&watch, t); watch_to_ans(); }
    else if (!strcmp(c, "lap")) { watch_lap(&watch, t); watch_to_ans(); }
    else if (!strcmp(c, "reset")) watch_reset(&watch);
    else if (!strcmp(c, "count")) {
        int failed;
        double h = count_from_hours(&failed);
        if (h <= 0) {
            if (!failed) app_note(T("Escriba el tiempo de la cuenta regresiva (por ejemplo 0:05:00) y pulse cuenta."), 0);
            return;
        }
        watch_count(&watch, h * 3600000.0, t);
    } else if (!strcmp(c, "now")) {   /* hora local; con inicio a continuación queda un reloj */
        GDateTime *d = g_date_time_new_now_local();
        watch_set(&watch, watch_clock_ms(g_date_time_get_hour(d), g_date_time_get_minute(d),
                                         g_date_time_get_second(d), g_date_time_get_microsecond(d) / 1000));
        g_date_time_unref(d);
        watch_to_ans();
    }
    watch_show();
    watch_timer();
    update_status();
}

/* ---------- tecla Shift ---------- */

static void app_set_shift(int on)
{
    if (on && !mode_has_shift(cur)) on = 0;
    if (shifted == on) return;
    shifted = on;
    fill_keypad();   /* rótulos de la segunda función */
    update_status();
}

int app_input_base(void) { return mode_base(); }

/* una tecla del teclado de la pantalla; data = su índice en cur->keys */
static void key_pressed(GtkButton *b, gpointer data)
{
    int i = GPOINTER_TO_INT(data);
    if (i < 0 || i >= cur->nkeys) return;
    if (cur->keys[i].kind == K_SHIFT) { app_set_shift(!shifted); focus_input(); return; }
    Key tmp;
    const Key *k = key_effective(&cur->keys[i], shifted, &tmp);   /* con Shift, su segunda función */
    if (shifted) {   /* Shift vale para una sola tecla; rehace el teclado, así que b ya no existe */
        app_set_shift(0);
        b = k->kind == K_MEM && !strcmp(k->text, "sel") ? GTK_BUTTON(w_mem_key) : NULL;
    }
    if (k->kind == K_WATCH) { watch_command(k->text); focus_input(); return; }
    if (k->kind == K_ASCII) { ascii_show(); return; }
    if (k->kind == K_RATE) { rate_show(); return; }
    if (g.logic == LOGIC_RPN && rpn_key_pressed(k, GTK_WIDGET(b))) {
        if (!(k->kind == K_MEM && !strcmp(k->text, "sel"))) focus_input();
        return;
    }
    GtkEditable *e = GTK_EDITABLE(w_input);
    switch (k->kind) {
    case K_MEM:
        memory_key(k, GTK_WIDGET(b));
        if (!strcmp(k->text, "sel")) return;   /* el menú se queda abierto */
        break;
    case K_CNV:
        conversion_key(k);
        break;
    case K_CONV:
        convert_show();
        return;
    case K_MATRIX:   /* Cuadrícula: lleva el foco a la primera celda */
        matrix_focus();
        return;
    case K_EVAL:
        evaluate();
        break;
    case K_RUN: {   /* Dat, x̄, σ...: calcula al momento con la entrada (o ans) */
        char run[1200];
        if (key_run_text(k, gtk_entry_get_text(GTK_ENTRY(w_input)), run, sizeof run)) {
            gtk_entry_set_text(GTK_ENTRY(w_input), run);
            evaluate();
        }
        break;
    }
    case K_CLEAR:
        gtk_entry_set_text(GTK_ENTRY(w_input), "");
        set_result("0", 0);
        break;
    case K_BACK: {
        int s, en;
        if (gtk_editable_get_selection_bounds(e, &s, &en)) {
            gtk_editable_delete_text(e, s, en);
        } else {
            int pos = gtk_editable_get_position(e);
            if (pos > 0) gtk_editable_delete_text(e, pos - 1, pos);
        }
        break;
    }
    case K_NEG: {   /* ±: envuelve la entrada en -( ) o la desenvuelve */
        const char *t = gtk_entry_get_text(GTK_ENTRY(w_input));
        size_t n = strlen(t);
        char *nt;
        if (n == 0) nt = g_strdup("-");
        else if (n >= 3 && strncmp(t, "-(", 2) == 0 && t[n - 1] == ')') nt = g_strndup(t + 2, n - 3);
        else nt = g_strdup_printf("-(%s)", t);
        gtk_entry_set_text(GTK_ENTRY(w_input), nt);
        g_free(nt);
        gtk_editable_set_position(e, -1);
        break;
    }
    case K_OP:
        /* un operador al empezar continúa desde el último resultado */
        if (gtk_entry_get_text_length(GTK_ENTRY(w_input)) == 0) input_insert("ans");
        input_insert(key_expr(k->text));
        break;
    default:
        if (k->text) input_insert(key_expr(k->text));
        break;
    }
    focus_input();
}

/* ======================================================================
 * Línea de entrada: Enter, flechas, Escape
 * ====================================================================== */

static void on_input_activate(GtkEntry *e, gpointer ud)
{
    (void)e; (void)ud;
    evaluate();
}

/* teclas de la entrada: Esc borra; flechas arriba/abajo recorren las entradas anteriores */
static gboolean on_input_key(GtkWidget *w, GdkEventKey *ev, gpointer ud)
{
    (void)ud;
    switch (ev->keyval) {
    case GDK_KEY_Escape:
        gtk_entry_set_text(GTK_ENTRY(w), "");
        return TRUE;
    case GDK_KEY_BackSpace:   /* RPN: sin nada escrito, quita x */
        if (g.logic == LOGIC_RPN && gtk_entry_get_text_length(GTK_ENTRY(w)) == 0) { rpn_run_cmd(RPN_DROP); return TRUE; }
        return FALSE;
    case GDK_KEY_plus: case GDK_KEY_KP_Add: case GDK_KEY_minus: case GDK_KEY_KP_Subtract:
    case GDK_KEY_asterisk: case GDK_KEY_KP_Multiply: case GDK_KEY_slash: case GDK_KEY_KP_Divide:
    case GDK_KEY_asciicircum: {
        /* RPN: + - * / ^ escritos después de un número (o sin nada escrito) operan sobre la pila */
        if (g.logic != LOGIC_RPN || (ev->state & GDK_CONTROL_MASK)) return FALSE;
        if (!rpn_plain_number(gtk_entry_get_text(GTK_ENTRY(w)), mode_base())) return FALSE;
        guint32 ch = gdk_keyval_to_unicode(ev->keyval);
        char t[2] = { (char)(ch ? ch : '+'), 0 };
        Key k = { t, t, K_OP, 1 };
        rpn_key_pressed(&k, NULL);
        return TRUE;
    }
    case GDK_KEY_Left: case GDK_KEY_Right:
        /* modo Tiempo sin nada escrito: → inicio, ← parar (y ↑ vuelta, ↓ a cero) */
        if (mode == MODE_TIME && gtk_entry_get_text_length(GTK_ENTRY(w)) == 0 && !(ev->state & GDK_CONTROL_MASK)) {
            watch_command(ev->keyval == GDK_KEY_Right ? "start" : "stop");
            return TRUE;
        }
        return FALSE;
    case GDK_KEY_Up:
    case GDK_KEY_Down:
        if (mode == MODE_TIME && gtk_entry_get_text_length(GTK_ENTRY(w)) == 0) {
            watch_command(ev->keyval == GDK_KEY_Up ? "lap" : "reset");
            return TRUE;
        }
        if (ninputs == 0) return TRUE;
        if (ev->keyval == GDK_KEY_Up && input_pos > 0) input_pos--;
        if (ev->keyval == GDK_KEY_Down && input_pos < ninputs) input_pos++;
        gtk_entry_set_text(GTK_ENTRY(w), input_pos < ninputs ? inputs[input_pos] : "");
        gtk_editable_set_position(GTK_EDITABLE(w), -1);
        return TRUE;
    }
    return FALSE;
}

/* ======================================================================
 * Comandos de los menús
 * ====================================================================== */

/* guarda variables y funciones en sesion.ncp; quiet: sin aviso en la barra de estado */
static void save_session(int quiet)
{
    char err[512];
    if (!calc_save_session(g.calc, err, sizeof err))
        app_message(g.main, GTK_MESSAGE_WARNING, T("No se pudo guardar la sesión"), err);
    else if (!quiet)
        gtk_label_set_text(GTK_LABEL(w_status[2]), T("Sesión guardada"));
}

/* al cerrar la calculadora: pregunta por el programa sin guardar, guarda sesión y configuración */
static gboolean on_main_delete(GtkWidget *w, GdkEvent *ev, gpointer ud)
{
    (void)w; (void)ev; (void)ud;
    if (pomodoro_active()) {
        GtkWidget *d = gtk_message_dialog_new(GTK_WINDOW(g.main), GTK_DIALOG_MODAL, GTK_MESSAGE_QUESTION, GTK_BUTTONS_NONE,
                                              "%s", T("Hay un Pomodoro en marcha. ¿Detenerlo y cerrar la calculadora?"));
        app_yes_no_buttons(d);
        gtk_dialog_set_default_response(GTK_DIALOG(d), GTK_RESPONSE_NO);
        int r = gtk_dialog_run(GTK_DIALOG(d));
        gtk_widget_destroy(d);
        if (r != GTK_RESPONSE_YES) return TRUE;
    }
    if (!editor_confirm_close()) return TRUE;   /* el usuario canceló */
    save_session(1);
    config_save();
    return FALSE;
}

/* Archivo > Salir (igual que cerrar la ventana) */
static void cmd_quit(GtkMenuItem *it, gpointer ud)
{
    (void)it; (void)ud;
    if (!on_main_delete(NULL, NULL, NULL)) gtk_widget_destroy(g.main);
}

static void cmd_editor(GtkMenuItem *it, gpointer ud)  { (void)it; (void)ud; editor_show(); }
static void cmd_tables(GtkMenuItem *it, gpointer ud)  { (void)it; (void)ud; tables_show(); }
static void cmd_memory(GtkMenuItem *it, gpointer ud)  { (void)it; (void)ud; memory_show(); }
static void cmd_convert(GtkMenuItem *it, gpointer ud) { (void)it; (void)ud; convert_show(); }
static void cmd_nutrition(GtkMenuItem *it, gpointer ud) { (void)it; (void)ud; nutrition_show(); }
static void cmd_constants(GtkMenuItem *it, gpointer ud) { (void)it; (void)ud; constants_show(); }
static void cmd_periodic(GtkMenuItem *it, gpointer ud)  { (void)it; (void)ud; periodic_show(); }
static void cmd_particles(GtkMenuItem *it, gpointer ud) { (void)it; (void)ud; particles_show(); }
static void cmd_energy(GtkMenuItem *it, gpointer ud) { (void)it; (void)ud; energy_show(); }
static void cmd_pomodoro(GtkMenuItem *it, gpointer ud) { (void)it; (void)ud; pomodoro_show(); }
static void cmd_graphs(GtkMenuItem *it, gpointer ud)   { (void)it; (void)ud; graphs_show(); }
static void cmd_dates(GtkMenuItem *it, gpointer ud)    { (void)it; (void)ud; dates_show(); }
static void cmd_rate(GtkMenuItem *it, gpointer ud)     { (void)it; (void)ud; rate_show(); }
static void cmd_currency(GtkMenuItem *it, gpointer ud) { (void)it; (void)ud; currency_show(); }
/* Ver > Cuadrícula de matrices: pasa al modo Matrices y lleva el foco a la cuadrícula */
static void cmd_matrix(GtkMenuItem *it, gpointer ud)
{
    (void)it; (void)ud;
    if (mode != MODE_MAT) set_mode(MODE_MAT);
    matrix_focus();
}
static void cmd_options(GtkMenuItem *it, gpointer ud) { (void)it; (void)ud; options_show(); }
static void cmd_save(GtkMenuItem *it, gpointer ud)    { (void)it; (void)ud; save_session(0); }

/* Ver > Limpiar historial */
static void cmd_clear_history(GtkMenuItem *it, gpointer ud)
{
    (void)it; (void)ud;
    GList *rows = gtk_container_get_children(GTK_CONTAINER(w_hist));
    for (GList *l = rows; l; l = l->next) gtk_widget_destroy(GTK_WIDGET(l->data));
    g_list_free(rows);
}

/* Archivo > Ejecutar archivo de programa: elige un .ncp y lo ejecuta */
static void cmd_run_file(GtkMenuItem *it, gpointer ud)
{
    (void)it; (void)ud;
    GtkWidget *d = gtk_file_chooser_dialog_new(T("Ejecutar archivo de programa"), GTK_WINDOW(g.main),
                                               GTK_FILE_CHOOSER_ACTION_OPEN, TG("&Cancelar"), GTK_RESPONSE_CANCEL,
                                               TG("&Ejecutar"), GTK_RESPONSE_ACCEPT, NULL);
    app_add_ncp_filter(GTK_FILE_CHOOSER(d));
    char *path = NULL;
    if (gtk_dialog_run(GTK_DIALOG(d)) == GTK_RESPONSE_ACCEPT) path = gtk_file_chooser_get_filename(GTK_FILE_CHOOSER(d));
    gtk_widget_destroy(d);
    if (!path) return;

    char *name = g_filename_display_basename(path);
    history_add(name, H_EXPR);
    g_free(name);
    char err[512];
    g.print_target = PRINT_MAIN;
    if (calc_run_file(g.calc, path, err, sizeof err) == CALC_ERROR) {
        history_add(err, H_ERROR);
        set_result(T("Error"), 1);
    } else {
        set_result("✓", 0);
    }
    g_free(path);
    app_after_run();
}

/* abre un archivo o carpeta con el programa que tenga asociado el sistema */
static void open_path(GtkWidget *parent, const char *path)
{
    GError *err = NULL;
    char *uri = g_filename_to_uri(path, NULL, &err);
    if (uri && gtk_show_uri_on_window(GTK_WINDOW(parent), uri, GDK_CURRENT_TIME, &err)) {
        g_free(uri);
        return;
    }
    app_message(parent, GTK_MESSAGE_WARNING, T("No se pudo abrir"), err ? err->message : path);
    if (err) g_error_free(err);
    g_free(uri);
}

/* Archivo > Abrir carpeta de datos */
static void cmd_open_data(GtkMenuItem *it, gpointer ud)
{
    (void)it; (void)ud;
    g_mkdir_with_parents(g.data_dir, 0755);
    open_path(g.main, g.data_dir);
}

/* Ayuda > Referencia rápida */
static void cmd_help(GtkMenuItem *it, gpointer ud)
{
    (void)it; (void)ud;
    app_message(g.main, GTK_MESSAGE_INFO, T("Referencia rápida"), T(HELP_TEXT));
}

/* Ayuda > Acerca de AmazingCalc */
static void cmd_about(GtkMenuItem *it, gpointer ud)
{
    (void)it; (void)ud;
    about_show();
}

/* ---------- guardar y cargar datos, teclado horizontal, valores de fábrica ---------- */

/* pregunta sí o no; 1 si el usuario elige sí */
static int ask_yes_no(GtkWidget *parent, const char *title, const char *text)
{
    GtkWidget *d = gtk_message_dialog_new(GTK_WINDOW(parent), GTK_DIALOG_MODAL | GTK_DIALOG_DESTROY_WITH_PARENT,
                                          GTK_MESSAGE_QUESTION, GTK_BUTTONS_NONE, "%s", title);
    app_yes_no_buttons(d);
    gtk_message_dialog_format_secondary_text(GTK_MESSAGE_DIALOG(d), "%s", text);
    gtk_window_set_title(GTK_WINDOW(d), title);
    gtk_dialog_set_default_response(GTK_DIALOG(d), GTK_RESPONSE_NO);
    int yes = gtk_dialog_run(GTK_DIALOG(d)) == GTK_RESPONSE_YES;
    gtk_widget_destroy(d);
    return yes;
}

/* Archivo > Guardar datos como: funciones, memorias, variables y datos de estadística */
static void cmd_save_data(GtkMenuItem *it, gpointer ud)
{
    (void)it; (void)ud;
    GtkWidget *d = gtk_file_chooser_dialog_new(T("Guardar datos como"), GTK_WINDOW(g.main), GTK_FILE_CHOOSER_ACTION_SAVE,
                                               TG("&Cancelar"), GTK_RESPONSE_CANCEL, TG("&Guardar"), GTK_RESPONSE_ACCEPT, NULL);
    app_add_ncp_filter(GTK_FILE_CHOOSER(d));
    gtk_file_chooser_set_do_overwrite_confirmation(GTK_FILE_CHOOSER(d), TRUE);
    gtk_file_chooser_set_current_folder(GTK_FILE_CHOOSER(d), g.data_dir);
    gtk_file_chooser_set_current_name(GTK_FILE_CHOOSER(d), T("datos.ncp"));
    char *path = NULL;
    if (gtk_dialog_run(GTK_DIALOG(d)) == GTK_RESPONSE_ACCEPT) path = gtk_file_chooser_get_filename(GTK_FILE_CHOOSER(d));
    gtk_widget_destroy(d);
    if (!path) return;
    char err[512];
    if (!calc_save_session_to(g.calc, path, 1, err, sizeof err)) {
        app_message(g.main, GTK_MESSAGE_WARNING, T("No se pudieron guardar los datos"), err);
    } else {
        char *msg = g_strdup_printf(T("Datos guardados en %s"), path);
        app_note(msg, 0);
        g_free(msg);
    }
    g_free(path);
}

/* Archivo > Cargar datos: reemplaza funciones, memoria y estadística por las del archivo; antes
 * guarda lo actual en sesion_anterior.ncp por si hiciera falta volver atrás */
static void cmd_load_data(GtkMenuItem *it, gpointer ud)
{
    (void)it; (void)ud;
    GtkWidget *d = gtk_file_chooser_dialog_new(T("Cargar datos"), GTK_WINDOW(g.main), GTK_FILE_CHOOSER_ACTION_OPEN,
                                               TG("&Cancelar"), GTK_RESPONSE_CANCEL, TG("&Abrir"), GTK_RESPONSE_ACCEPT, NULL);
    app_add_ncp_filter(GTK_FILE_CHOOSER(d));
    gtk_file_chooser_set_current_folder(GTK_FILE_CHOOSER(d), g.data_dir);
    char *path = NULL;
    if (gtk_dialog_run(GTK_DIALOG(d)) == GTK_RESPONSE_ACCEPT) path = gtk_file_chooser_get_filename(GTK_FILE_CHOOSER(d));
    gtk_widget_destroy(d);
    if (!path) return;
    if (!ask_yes_no(g.main, T("Cargar datos"),
                    T("Los datos del archivo reemplazan las funciones, memorias, variables y datos de "
                      "estadística actuales. Lo actual se guarda antes en sesion_anterior.ncp "
                      "(carpeta de datos). ¿Continuar?"))) { g_free(path); return; }
    char err[1200];
    char *backup = g_build_filename(g.data_dir, "sesion_anterior.ncp", NULL);
    int ok = calc_save_session_to(g.calc, backup, 1, err, sizeof err);
    g_free(backup);
    if (!ok) {
        app_message(g.main, GTK_MESSAGE_WARNING, T("No se pudieron cargar los datos"), err);
        g_free(path);
        return;
    }
    calc_clear_user(g.calc);
    char *name = g_filename_display_basename(path);
    history_add(name, H_EXPR);
    g_free(name);
    g.print_target = PRINT_MAIN;
    if (calc_run_file(g.calc, path, err, sizeof err) == CALC_ERROR) {
        history_add(err, H_ERROR);
        set_result(T("Error"), 1);
    } else {
        app_note(T("Datos cargados."), 0);
        set_result("✓", 0);
    }
    g_free(path);
    app_after_run();
}

/* teclado horizontal (Ver > Teclado horizontal u Opciones): ensancha o estrecha la ventana */
void app_set_landscape(int on)
{
    g.landscape = on != 0;
    if (!g.main) return;
    fill_keypad();
    int w, h;
    gtk_window_get_size(GTK_WINDOW(g.main), &w, &h);
    if (!gtk_window_is_maximized(GTK_WINDOW(g.main))) {
        if (g.landscape && w < 760) gtk_window_resize(GTK_WINDOW(g.main), 840, h);
        else if (!g.landscape && w > 600) gtk_window_resize(GTK_WINDOW(g.main), 430, h < 600 ? 640 : h);
    }
    update_status();
    options_sync();
}

static void on_landscape(GtkCheckMenuItem *it, gpointer ud)
{
    (void)ud;
    if (updating) return;
    app_set_landscape(gtk_check_menu_item_get_active(it));
}

/* Archivo > Hacer copia de la base de datos: la copia en datos/respaldos */
static void cmd_backup_db(GtkMenuItem *it, gpointer ud)
{
    (void)it; (void)ud;
    char path[1400], err[600] = "";
    if (!calc_db_backup(g.calc, path, sizeof path, err, sizeof err)) {
        app_message(g.main, GTK_MESSAGE_WARNING, T("Hacer copia de la base de datos"), err);
        return;
    }
    char *m = g_strdup_printf(T("Copia de la base de datos guardada en:\n%s"), path);
    app_message(g.main, GTK_MESSAGE_INFO, T("Hacer copia de la base de datos"), m);
    g_free(m);
    if (g.tables) tables_refresh();
}

/* Archivo > Restaurar base de datos de fábrica: vuelve a poner las tablas de fábrica desde
 * amazingcalc_default.db (las tablas propias y la configuración se conservan) */
static void cmd_restore_db(GtkMenuItem *it, gpointer ud)
{
    (void)it; (void)ud;
    if (!ask_yes_no(g.main, T("Restaurar base de datos de fábrica"),
                    T("Las tablas de fábrica (elementos, partículas, unidades, constantes, alimentos y porciones) "
                      "volverán a quedar como vienen con AmazingCalc, desde la copia amazingcalc_default.db.\n\n"
                      "Sus tablas propias, funciones, memorias y configuración se conservan, y antes se guarda "
                      "una copia de la base actual en la carpeta de respaldos.\n\n¿Continuar?"))) return;
    static char report[4096];
    int ok = calc_db_restore(g.calc, NULL, report, sizeof report);
    if (g.tables) tables_refresh();
    periodic_data_changed();
    particles_data_changed();
    convert_data_changed();
    constants_data_changed();
    nutrition_data_changed();
    app_message(g.main, ok ? GTK_MESSAGE_INFO : GTK_MESSAGE_WARNING, T("Restaurar base de datos de fábrica"), report);
}

/* Opciones > Valores de fábrica: borra la configuración (idioma, tema, pantalla, modo, atajos...) y
 * vuelve a abrir AmazingCalc. Las funciones, memorias y tablas no se tocan. */
void app_factory_reset(GtkWidget *parent)
{
    if (!ask_yes_no(parent, T("Valores de fábrica"),
                    T("Se borrará la configuración (idioma, tema, pantalla, modo, teclado y atajos "
                      "de teclado) y AmazingCalc se abrirá de nuevo con los valores de fábrica.\n\n"
                      "Sus funciones, memorias, variables y tablas no se tocan.\n\n¿Continuar?"))) return;
    if (!editor_confirm_close()) return;
    save_session(1);
    char *ini = config_path();
    g_remove(ini);
    g_free(ini);
    calc_settings_clear(g.calc);
    no_config_save = 1;
    char exe[4096];
    ssize_t n = readlink("/proc/self/exe", exe, sizeof exe - 1);
    if (n > 0) {
        exe[n] = 0;
        char *argv[] = { exe, NULL };
        g_spawn_async(NULL, argv, NULL, G_SPAWN_DEFAULT, NULL, NULL, NULL, NULL);
    }
    gtk_widget_destroy(g.main);
}

static void cmd_ascii(GtkMenuItem *it, gpointer ud)     { (void)it; (void)ud; ascii_show(); }
static void cmd_shortcuts(GtkMenuItem *it, gpointer ud) { (void)it; (void)ud; shortcuts_show(); }

/* ---------- atajos de teclado configurables (../common/atajos.c) ---------- */

/* atajo de atajos.h a tecla y modificadores de GDK */
static void sc_to_gdk(Shortcut s, guint *key, GdkModifierType *mods)
{
    *key = 0;
    *mods = 0;
    if (s.key >= 'A' && s.key <= 'Z') *key = GDK_KEY_a + (guint)(s.key - 'A');
    else if (s.key >= '0' && s.key <= '9') *key = GDK_KEY_0 + (guint)(s.key - '0');
    else if (s.key >= SC_F(1) && s.key <= SC_F(12)) *key = GDK_KEY_F1 + (guint)(s.key - SC_F(1));
    if (s.mods & SC_CTRL) *mods |= GDK_CONTROL_MASK;
    if (s.mods & SC_SHIFT) *mods |= GDK_SHIFT_MASK;
    if (s.mods & SC_ALT) *mods |= GDK_MOD1_MASK;
}

/* tecla pulsada a atajo de atajos.h (con la tecla sin Mayús: Ctrl+Mayús+1 es "1", no "!") */
Shortcut sc_from_event(GdkEventKey *ev)
{
    Shortcut s = { 0, 0 };
    guint kv = ev->keyval;
    gdk_keymap_translate_keyboard_state(gdk_keymap_get_for_display(gdk_display_get_default()), ev->hardware_keycode,
                                        0, ev->group, &kv, NULL, NULL, NULL);
    kv = gdk_keyval_to_upper(kv);
    if (kv >= GDK_KEY_A && kv <= GDK_KEY_Z) s.key = 'A' + (int)(kv - GDK_KEY_A);
    else if (kv >= GDK_KEY_0 && kv <= GDK_KEY_9) s.key = '0' + (int)(kv - GDK_KEY_0);
    else if (kv >= GDK_KEY_F1 && kv <= GDK_KEY_F12) s.key = SC_F(1 + (int)(kv - GDK_KEY_F1));
    if (ev->state & GDK_CONTROL_MASK) s.mods |= SC_CTRL;
    if (ev->state & GDK_SHIFT_MASK) s.mods |= SC_SHIFT;
    if (ev->state & GDK_MOD1_MASK) s.mods |= SC_ALT;
    return s;
}

/* muestra en cada elemento de menú el atajo actual de su orden */
static void menu_shortcuts_refresh(void)
{
    for (int c = 0; c < CMD_COUNT; c++) {
        if (!cmd_items[c]) continue;
        GtkWidget *lbl = gtk_bin_get_child(GTK_BIN(cmd_items[c]));
        if (!GTK_IS_ACCEL_LABEL(lbl)) continue;
        guint key;
        GdkModifierType mods;
        sc_to_gdk(sc_get((CmdId)c), &key, &mods);
        gtk_accel_label_set_accel(GTK_ACCEL_LABEL(lbl), key, mods);
    }
}

void app_shortcuts_changed(void)
{
    menu_shortcuts_refresh();
}

/* ejecuta la orden c (la de un atajo de teclado) */
static void run_cmd(int c)
{
    if (c >= CMD_WATCH_START && c <= CMD_WATCH_NOW) {
        static const char *const W[] = { "start", "stop", "lap", "reset", "count", "now" };
        watch_command(W[c - CMD_WATCH_START]);
    } else if (c == CMD_SHIFT) {
        app_set_shift(!shifted);
    } else if (cmd_items[c]) {
        gtk_menu_item_activate(GTK_MENU_ITEM(cmd_items[c]));
    }
}

/* teclas de la ventana principal: los atajos configurados, antes que la línea de entrada */
static gboolean on_main_key(GtkWidget *w, GdkEventKey *ev, gpointer ud)
{
    (void)w; (void)ud;
    Shortcut s = sc_from_event(ev);
    if (!s.key || !sc_allowed(s)) return FALSE;
    int c = sc_find(s);
    if (c < 0) return FALSE;
    run_cmd(c);
    return TRUE;
}

/* ======================================================================
 * Construcción de la ventana
 * ====================================================================== */

/* ayuda de una opción de menú en la barra de estado mientras está marcada (es: su texto en
 * español, como en ayuda.c) */
static void on_menu_select(GtkMenuItem *it, gpointer es)
{
    (void)it;
    app_status_help(help_menu(es));
}

static void on_menu_deselect(GtkMenuItem *it, gpointer es)
{
    (void)it; (void)es;
    app_status_help(NULL);
}

static void menu_help(GtkWidget *it, const char *es)
{
    if (!it || !es) return;
    g_signal_connect(it, "select", G_CALLBACK(on_menu_select), (gpointer)es);
    g_signal_connect(it, "deselect", G_CALLBACK(on_menu_deselect), (gpointer)es);
}

/* menú de primer nivel (Archivo, Modo...); devuelve el menú donde van sus elementos */
static GtkWidget *add_menu(GtkWidget *bar, const char *label)
{
    GtkWidget *top = gtk_menu_item_new();
    tr_widget(top, label);
    menu_help(top, label);
    GtkWidget *menu = gtk_menu_new();
    gtk_menu_set_accel_group(GTK_MENU(menu), accel);
    gtk_menu_item_set_submenu(GTK_MENU_ITEM(top), menu);
    gtk_menu_shell_append(GTK_MENU_SHELL(bar), top);
    return menu;
}

/* elemento de menú con su comando y, si key no es 0, un atajo con Ctrl (o la tecla sola) */
static GtkWidget *add_item(GtkWidget *menu, const char *label, GCallback cb, guint key, GdkModifierType mods)
{
    GtkWidget *it = gtk_menu_item_new();
    tr_widget(it, label);
    menu_help(it, label);
    if (cb) g_signal_connect(it, "activate", cb, NULL);
    if (key) gtk_widget_add_accelerator(it, "activate", accel, key, mods, GTK_ACCEL_VISIBLE);
    gtk_menu_shell_append(GTK_MENU_SHELL(menu), it);
    return it;
}

/* elemento con marca de opción (sólo uno del grupo marcado); value se pasa al comando */
static GtkWidget *add_radio(GtkWidget *menu, GSList **group, const char *label, GCallback cb, int value)
{
    GtkWidget *it = gtk_radio_menu_item_new(*group);
    tr_widget(it, label);
    menu_help(it, label);
    *group = gtk_radio_menu_item_get_group(GTK_RADIO_MENU_ITEM(it));
    g_signal_connect(it, "toggled", cb, GINT_TO_POINTER(value));
    gtk_menu_shell_append(GTK_MENU_SHELL(menu), it);
    return it;
}

/* elemento marcable dibujado como opción; los marca update_status */
static GtkWidget *add_check(GtkWidget *menu, const char *label, int radio, GCallback cb, int value)
{
    GtkWidget *it = gtk_check_menu_item_new();
    if (label) { tr_widget(it, label); menu_help(it, label); }
    gtk_check_menu_item_set_draw_as_radio(GTK_CHECK_MENU_ITEM(it), radio);
    g_signal_connect(it, "toggled", cb, GINT_TO_POINTER(value));
    if (menu) gtk_menu_shell_append(GTK_MENU_SHELL(menu), it);
    return it;
}

/* elemento de una orden con atajo configurable (el atajo lo pone menu_shortcuts_refresh) */
static GtkWidget *add_cmd(GtkWidget *menu, const char *label, GCallback cb, CmdId c)
{
    GtkWidget *it = add_item(menu, label, cb, 0, 0);
    cmd_items[c] = it;
    return it;
}

/* línea separadora en un menú */
static void add_separator(GtkWidget *menu)
{
    gtk_menu_shell_append(GTK_MENU_SHELL(menu), gtk_separator_menu_item_new());
}

/* textos con números que no se traducen con tr_widget: "Denominador hasta %d", "%d dígitos" */
static void label_numbered_items(void)
{
    char lbl[64];
    for (int i = 0; i < N_FRAC_DEN; i++) {
        snprintf(lbl, sizeof lbl, T("Denominador hasta %d"), FRAC_DENS[i]);
        gtk_menu_item_set_label(GTK_MENU_ITEM(mi_fracden[i]), lbl);
    }
    for (int i = 0; i < 6; i++) {
        snprintf(lbl, sizeof lbl, T("%d dígitos"), DIGIT_CHOICES[i]);
        gtk_menu_item_set_label(GTK_MENU_ITEM(mi_dig[i]), lbl);
    }
}

static GtkWidget *menubar;   /* barra de menús (se re-traduce al cambiar de idioma) */

static GtkWidget *build_menu(void)
{
    GtkWidget *bar = menubar = gtk_menu_bar_new();

    GtkWidget *m = add_menu(bar, "&Archivo");
    add_cmd(m, "&Editor de programas\tCtrl+E", G_CALLBACK(cmd_editor), CMD_EDITOR);
    add_cmd(m, "E&jecutar archivo de programa...", G_CALLBACK(cmd_run_file), CMD_RUNFILE);
    add_separator(m);
    add_cmd(m, "&Guardar sesión ahora\tCtrl+S", G_CALLBACK(cmd_save), CMD_SAVESESSION);
    add_cmd(m, "Guardar datos &como...", G_CALLBACK(cmd_save_data), CMD_SAVEDATA);
    add_cmd(m, "C&argar datos...", G_CALLBACK(cmd_load_data), CMD_LOADDATA);
    add_cmd(m, "Abrir carpeta de &datos", G_CALLBACK(cmd_open_data), CMD_OPENDATA);
    add_item(m, "&Hacer copia de la base de datos", G_CALLBACK(cmd_backup_db), 0, 0);
    add_item(m, "&Restaurar base de datos de fábrica...", G_CALLBACK(cmd_restore_db), 0, 0);
    add_separator(m);
    add_cmd(m, "&Salir", G_CALLBACK(cmd_quit), CMD_QUIT);

    m = add_menu(bar, "&Modo");
    /* Decimal, Hexadecimal, Binario y Octal: Ctrl+1 a Ctrl+4 */
    static const char *const mode_lbl[] = { "&Decimal\tCtrl+1", "&Hexadecimal\tCtrl+2", "&Binario\tCtrl+3", "&Octal\tCtrl+4" };
    for (int i = 0; i < MODE_BASEN; i++) {
        mi_mode[i] = add_check(m, mode_lbl[i], 1, G_CALLBACK(on_mode), i);
        cmd_items[CMD_MODE_DEC + i] = mi_mode[i];
    }
    /* Base N: bases 2 a 36 en tres columnas */
    GtkWidget *bn_item = gtk_menu_item_new();
    tr_widget(bn_item, "Base &N");
    menu_help(bn_item, "Base &N");
    GtkWidget *bn = gtk_menu_new();
    for (int b = 2; b <= 36; b++) {
        char lbl[24];
        snprintf(lbl, sizeof lbl, "Base %d", b);
        mi_basen[b] = add_check(NULL, NULL, 1, G_CALLBACK(on_basen), b);
        menu_help(mi_basen[b], "Base %d");
        gtk_menu_item_set_label(GTK_MENU_ITEM(mi_basen[b]), lbl);
        int col = (b - 2) / 12, row = (b - 2) % 12;
        gtk_menu_attach(GTK_MENU(bn), mi_basen[b], (guint)col, (guint)col + 1, (guint)row, (guint)row + 1);
    }
    gtk_menu_item_set_submenu(GTK_MENU_ITEM(bn_item), bn);
    gtk_menu_shell_append(GTK_MENU_SHELL(m), bn_item);
    add_separator(m);
    /* modos de presentación (Ctrl+5 a Ctrl+9) y de cálculo; mismo orden que ModeId */
    static const char *const extra_lbl[] = {
        "Á&ngulo (° ′ ″)\tCtrl+5", "&Tiempo (h:m:s)\tCtrl+6", "&Pies y pulgadas\tCtrl+7",
        "Números &romanos\tCtrl+8", "Dirección &IP\tCtrl+9",
        "&Fracciones", "&Estadística", "F&inanzas", "&Complejos", "&Matrices" };
    _Static_assert(sizeof extra_lbl / sizeof extra_lbl[0] == MODE_COUNT - MODE_ANGLE, "falta el nombre de un modo");
    for (int i = MODE_ANGLE; i < MODE_COUNT; i++) {
        mi_mode[i] = add_check(m, extra_lbl[i - MODE_ANGLE], 1, G_CALLBACK(on_mode), i);
        cmd_items[CMD_MODE_ANGLE + (i - MODE_ANGLE)] = mi_mode[i];
    }
    GtkWidget *fr_item = gtk_menu_item_new();
    tr_widget(fr_item, "&Opciones de fracciones");
    menu_help(fr_item, "&Opciones de fracciones");
    GtkWidget *fr = gtk_menu_new();
    for (int i = 0; i < N_FRAC_DEN; i++) {
        mi_fracden[i] = add_check(fr, NULL, 1, G_CALLBACK(on_fracden), FRAC_DENS[i]);
        menu_help(mi_fracden[i], "Denominador hasta %d");
    }
    add_separator(fr);
    mi_improper = add_check(fr, "Fracciones &impropias (3/2 en vez de 1 1/2)", 0, G_CALLBACK(on_improper), 0);
    gtk_menu_item_set_submenu(GTK_MENU_ITEM(fr_item), fr);
    gtk_menu_shell_append(GTK_MENU_SHELL(m), fr_item);
    add_separator(m);
    GtkWidget *wd_item = gtk_menu_item_new();
    tr_widget(wd_item, "&Tamaño de palabra (modos enteros)");
    menu_help(wd_item, "&Tamaño de palabra (modos enteros)");
    GtkWidget *wd = gtk_menu_new();
    for (int i = 0; i < 4; i++) {
        char lbl[16];
        snprintf(lbl, sizeof lbl, "%d bits", WORD_CHOICES[i]);
        mi_word[i] = add_check(wd, NULL, 1, G_CALLBACK(on_word), WORD_CHOICES[i]);
        menu_help(mi_word[i], "%d bits");
        gtk_menu_item_set_label(GTK_MENU_ITEM(mi_word[i]), lbl);
    }
    add_separator(wd);
    mi_signed = add_check(wd, "Con &signo (complemento a dos)", 0, G_CALLBACK(on_signed), 0);
    gtk_menu_item_set_submenu(GTK_MENU_ITEM(wd_item), wd);
    gtk_menu_shell_append(GTK_MENU_SHELL(m), wd_item);
    add_separator(m);
    /* lógica de cálculo y órdenes de la pila RPN */
    mi_logic[LOGIC_ALGEBRAIC] = add_check(m, "Lógica &algebraica (1 + 2 × 3 = 7)", 1, G_CALLBACK(on_logic), LOGIC_ALGEBRAIC);
    mi_logic[LOGIC_AS_ENTERED] = add_check(m, "Lógica co&mo se introduce (1 + 2 × 3 = 9)", 1, G_CALLBACK(on_logic), LOGIC_AS_ENTERED);
    mi_logic[LOGIC_RPN] = add_check(m, "Lógica R&PN (pila)\tCtrl+R", 1, G_CALLBACK(on_logic), LOGIC_RPN);
    cmd_items[CMD_RPN_TOGGLE] = mi_logic[LOGIC_RPN];
    mi_rpn_menu = gtk_menu_item_new();
    tr_widget(mi_rpn_menu, "Pila RP&N");
    menu_help(mi_rpn_menu, "Pila RP&N");
    GtkWidget *st = gtk_menu_new();
    static const struct { const char *label; int cmd; } RPN_ITEMS[] = {
        { "&Intercambiar x e y (x↔y)", RPN_SWAP }, { "Rotar hacia &abajo (R↓)", RPN_ROLL_DOWN },
        { "Rotar hacia a&rriba (R↑)", RPN_ROLL_UP }, { "&Último x (LASTx)", RPN_LASTX },
        { "&Duplicar x (Enter)", RPN_DUP }, { "&Quitar x (⌫)", RPN_DROP }, { "&Borrar la pila", RPN_CLEAR },
    };
    for (size_t i = 0; i < G_N_ELEMENTS(RPN_ITEMS); i++) {
        GtkWidget *it = gtk_menu_item_new();
        tr_widget(it, RPN_ITEMS[i].label);
        menu_help(it, RPN_ITEMS[i].label);
        g_signal_connect(it, "activate", G_CALLBACK(on_rpn_cmd), GINT_TO_POINTER(RPN_ITEMS[i].cmd));
        gtk_menu_shell_append(GTK_MENU_SHELL(st), it);
    }
    gtk_menu_item_set_submenu(GTK_MENU_ITEM(mi_rpn_menu), st);
    gtk_menu_shell_append(GTK_MENU_SHELL(m), mi_rpn_menu);
    add_separator(m);
    GSList *ga = NULL;
    mi_angle[ANG_DEG]  = add_radio(m, &ga, "&Grados (DEG)", G_CALLBACK(on_angle), ANG_DEG);
    mi_angle[ANG_RAD]  = add_radio(m, &ga, "&Radianes (RAD)", G_CALLBACK(on_angle), ANG_RAD);
    mi_angle[ANG_GRAD] = add_radio(m, &ga, "Gr&adianes (GRAD)", G_CALLBACK(on_angle), ANG_GRAD);

    m = add_menu(bar, "&Formato");
    GSList *gf = NULL;
    static const char *const fmt_lbl[] = { "&Normal", "&Fijo", "&Científico", "&Ingeniería" };
    for (int i = 0; i < 4; i++) mi_fmt[i] = add_radio(m, &gf, fmt_lbl[i], G_CALLBACK(on_format), i);
    add_separator(m);
    for (int i = 0; i < 6; i++) {
        mi_dig[i] = add_check(m, NULL, 1, G_CALLBACK(on_digits), DIGIT_CHOICES[i]);
        menu_help(mi_dig[i], "%d dígitos");
    }

    /* Ver: lo que cambia la ventana de la calculadora */
    m = add_menu(bar, "&Ver");
    add_cmd(m, "&Memoria y funciones...\tCtrl+M", G_CALLBACK(cmd_memory), CMD_MEMORY);
    add_cmd(m, "Cuadrícula de matri&ces\tCtrl+K", G_CALLBACK(cmd_matrix), CMD_MATRIX);
    add_separator(m);
    add_cmd(m, "&Limpiar historial", G_CALLBACK(cmd_clear_history), CMD_CLEARHIST);
    mi_top = add_check(m, "Siempre &visible", 0, G_CALLBACK(on_topmost), 0);
    cmd_items[CMD_TOPMOST] = mi_top;
    mi_landscape = add_check(m, "Teclado &horizontal", 0, G_CALLBACK(on_landscape), 0);
    cmd_items[CMD_LANDSCAPE] = mi_landscape;

    /* Herramientas: datos y ciencia, gráficas y fechas, nutrición, Pomodoro, configuración */
    m = add_menu(bar, "&Herramientas");
    add_cmd(m, "&Tablas...\tCtrl+T", G_CALLBACK(cmd_tables), CMD_TABLES);
    add_cmd(m, "&Conversión de unidades...\tCtrl+U", G_CALLBACK(cmd_convert), CMD_CONVERT);
    add_cmd(m, "Conversión de &monedas...", G_CALLBACK(cmd_currency), CMD_CURRENCY);
    add_cmd(m, "Constantes &físicas...\tCtrl+F", G_CALLBACK(cmd_constants), CMD_CONSTANTS);
    add_cmd(m, "Tabla &periódica...\tCtrl+P", G_CALLBACK(cmd_periodic), CMD_PERIODIC);
    add_cmd(m, "P&artículas elementales...", G_CALLBACK(cmd_particles), CMD_PARTICLES);
    add_cmd(m, "Tabla A&SCII...", G_CALLBACK(cmd_ascii), CMD_ASCII);
    add_separator(m);
    add_cmd(m, "&Gráficas de funciones...", G_CALLBACK(cmd_graphs), CMD_GRAPHS);
    add_cmd(m, "Calculadora de f&echas...", G_CALLBACK(cmd_dates), CMD_DATES);
    add_separator(m);
    add_cmd(m, "Calculadora &nutricional...\tCtrl+N", G_CALLBACK(cmd_nutrition), CMD_NUTRITION);
    add_cmd(m, "Calculadora de calorías y p&roteína...\tCtrl+G", G_CALLBACK(cmd_energy), CMD_ENERGY);
    add_separator(m);
    add_cmd(m, "Tasa de &interés y porcentajes...", G_CALLBACK(cmd_rate), CMD_RATE);
    add_separator(m);
    add_cmd(m, "Pomo&doro...", G_CALLBACK(cmd_pomodoro), CMD_POMODORO);
    add_separator(m);
    add_cmd(m, "&Opciones (idioma, tema y pantalla)...", G_CALLBACK(cmd_options), CMD_OPTIONS);
    add_cmd(m, "Atajos de tec&lado...", G_CALLBACK(cmd_shortcuts), CMD_SHORTCUTS);

    m = add_menu(bar, "A&yuda");
    add_cmd(m, "&Referencia rápida\tF1", G_CALLBACK(cmd_help), CMD_HELP);
    add_item(m, "&Acerca de AmazingCalc", G_CALLBACK(cmd_about), 0, 0);

    label_numbered_items();
    menu_shortcuts_refresh();
    return bar;
}

/* pantalla: historial, separador, línea de entrada y resultado grande */
static GtkWidget *build_display(void)
{
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    add_class(box, "display");
    gtk_box_pack_start(GTK_BOX(box), matrix_create(), FALSE, FALSE, 0);   /* modo Matrices */

    w_hist = gtk_list_box_new();
    gtk_list_box_set_selection_mode(GTK_LIST_BOX(w_hist), GTK_SELECTION_NONE);
    gtk_list_box_set_activate_on_single_click(GTK_LIST_BOX(w_hist), FALSE);
    g_signal_connect(w_hist, "row-activated", G_CALLBACK(on_history_activated), NULL);
    tr_tooltip(w_hist, "Historial: doble clic en una línea la vuelve a escribir en la entrada.");
    w_hist_scroll = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(w_hist_scroll), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_container_add(GTK_CONTAINER(w_hist_scroll), w_hist);
    gtk_widget_set_vexpand(w_hist_scroll, TRUE);
    gtk_widget_set_margin_top(w_hist_scroll, 4);
    gtk_box_pack_start(GTK_BOX(box), w_hist_scroll, TRUE, TRUE, 0);

    /* pila RPN: en el mismo lugar, se ve en lugar del historial (show_stack_or_history) */
    w_stack = gtk_list_box_new();
    gtk_list_box_set_selection_mode(GTK_LIST_BOX(w_stack), GTK_SELECTION_NONE);
    gtk_list_box_set_activate_on_single_click(GTK_LIST_BOX(w_stack), FALSE);
    gtk_widget_set_valign(w_stack, GTK_ALIGN_END);   /* X abajo, junto a la entrada */
    g_signal_connect(w_stack, "row-activated", G_CALLBACK(on_stack_activated), NULL);
    tr_tooltip(w_stack, "Pila RPN: x es el nivel de abajo. Doble clic copia un valor a la entrada.");
    w_stack_scroll = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(w_stack_scroll), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_container_add(GTK_CONTAINER(w_stack_scroll), w_stack);
    gtk_widget_set_vexpand(w_stack_scroll, TRUE);
    gtk_widget_set_margin_top(w_stack_scroll, 4);
    gtk_box_pack_start(GTK_BOX(box), w_stack_scroll, TRUE, TRUE, 0);

    GtkWidget *sep = gtk_separator_new(GTK_ORIENTATION_HORIZONTAL);
    gtk_widget_set_margin_start(sep, 10);
    gtk_widget_set_margin_end(sep, 10);
    gtk_box_pack_start(GTK_BOX(box), sep, FALSE, FALSE, 0);

    w_input = gtk_entry_new();
    tr_widget(w_input, "Escriba una expresión y pulse Enter");   /* texto guía */
    tr_tooltip(w_input, "Escriba aquí la expresión o el programa de una línea y pulse Enter. ↑ y ↓ recorren lo escrito antes.");
    add_class(w_input, "calc-input");
    gtk_widget_set_margin_start(w_input, 6);
    gtk_widget_set_margin_end(w_input, 6);
    gtk_widget_set_margin_top(w_input, 4);
    g_signal_connect(w_input, "activate", G_CALLBACK(on_input_activate), NULL);
    g_signal_connect(w_input, "key-press-event", G_CALLBACK(on_input_key), NULL);
    gtk_box_pack_start(GTK_BOX(box), w_input, FALSE, FALSE, 0);

    w_result = gtk_label_new("0");
    gtk_label_set_xalign(GTK_LABEL(w_result), disp.align == ALIGN_LEFT ? 0.0f : disp.align == ALIGN_CENTER ? 0.5f : 1.0f);
    gtk_label_set_ellipsize(GTK_LABEL(w_result), PANGO_ELLIPSIZE_END);
    gtk_label_set_selectable(GTK_LABEL(w_result), TRUE);
    gtk_widget_set_can_focus(w_result, FALSE);
    gtk_widget_set_margin_start(w_result, 12);
    gtk_widget_set_margin_end(w_result, 12);
    gtk_widget_set_margin_bottom(w_result, 6);
    add_class(w_result, "result");
    gtk_box_pack_start(GTK_BOX(box), w_result, FALSE, FALSE, 0);
    return box;
}

/* crea las teclas del modo actual (los dígitos que no existen en la base quedan desactivados) */
static void fill_keypad(void)
{
    /* clase CSS de cada tipo de tecla (decide su color) */
    static const char *const cls[] = {
        [K_INS] = "key-op", [K_OP] = "key-op", [K_FUNC] = "key-func", [K_DIGIT] = "key-digit",
        [K_EVAL] = "key-eval", [K_CLEAR] = "key-clear", [K_BACK] = "key-clear", [K_NEG] = "key-func",
        [K_CONV] = "key-func", [K_RUN] = "key-func", [K_MATRIX] = "key-func",
        [K_MEM] = "key-func", [K_CNV] = "key-func",
        [K_WATCH] = "key-func", [K_ASCII] = "key-func", [K_SHIFT] = "key-func", [K_RATE] = "key-func",
    };
    GList *old = gtk_container_get_children(GTK_CONTAINER(w_keypad));
    for (GList *l = old; l; l = l->next) gtk_widget_destroy(GTK_WIDGET(l->data));
    g_list_free(old);
    app_status_help(NULL);   /* la tecla bajo el puntero ya no existe y no avisará al salir */
    int base = mode_base();
    int col = 0, row = 0;
    w_mem_key = NULL;
    /* teclado horizontal: las funciones (hasta la fila de memorias) en una cuadrícula a la
     * izquierda y las teclas principales en otra a la derecha */
    int split = g.landscape ? mode_split(cur) : 0;
    if (split <= 0 || split >= cur->nkeys) split = 0;
    GtkWidget *grid = NULL;
    for (int i = 0; i < cur->nkeys; i++) {
        if (i == 0 || (split && i == split)) {
            grid = gtk_grid_new();
            gtk_grid_set_row_spacing(GTK_GRID(grid), 5);
            gtk_grid_set_column_spacing(GTK_GRID(grid), 5);
            gtk_grid_set_row_homogeneous(GTK_GRID(grid), TRUE);
            gtk_grid_set_column_homogeneous(GTK_GRID(grid), TRUE);
            gtk_widget_set_hexpand(grid, TRUE);
            gtk_widget_set_vexpand(grid, TRUE);
            gtk_box_pack_start(GTK_BOX(w_keypad), grid, TRUE, TRUE, 0);
            col = row = 0;
        }
        const Key *k = &cur->keys[i];
        const char *rl = g.logic == LOGIC_RPN ? rpn_key_label(k) : NULL;   /* = es Enter, ( es x↔y... */
        if (shifted && k->slabel) rl = k->slabel;   /* Shift: rótulo de la segunda función */
        GtkWidget *b = gtk_button_new_with_label(T(rl ? rl : k->label));
        if (k->kind == K_MEM && !strcmp(k->text, "sel")) w_mem_key = b;   /* rótulo M0..M9 */
        gtk_widget_set_focus_on_click(b, FALSE);
        gtk_widget_set_can_focus(b, FALSE);
        gtk_widget_set_hexpand(b, TRUE);
        gtk_widget_set_vexpand(b, TRUE);
        gtk_widget_set_sensitive(b, key_enabled(k, base));
        add_class(b, "key");
        if (cls[k->kind]) add_class(b, cls[k->kind]);
        if (k->kind == K_SHIFT && shifted) add_class(b, "key-shift-on");
        else if (shifted && k->slabel) add_class(b, "key-shifted");   /* las teclas que cambian con Shift */
        g_signal_connect(b, "clicked", G_CALLBACK(key_pressed), GINT_TO_POINTER(i));
        /* GTK no da el puntero a un control desactivado: una tecla desactivada va dentro de una
         * caja de eventos invisible, por encima de ella, que lleva su globo y su ayuda */
        GtkWidget *cell = b;
        if (!key_enabled(k, base)) {
            cell = gtk_event_box_new();
            gtk_event_box_set_visible_window(GTK_EVENT_BOX(cell), FALSE);
            gtk_event_box_set_above_child(GTK_EVENT_BOX(cell), TRUE);
            gtk_widget_set_hexpand(cell, TRUE);
            gtk_widget_set_vexpand(cell, TRUE);
            gtk_container_add(GTK_CONTAINER(cell), b);
        }
        gtk_widget_set_has_tooltip(cell, TRUE);
        gtk_widget_add_events(cell, GDK_ENTER_NOTIFY_MASK | GDK_LEAVE_NOTIFY_MASK);
        g_signal_connect(cell, "query-tooltip", G_CALLBACK(on_key_tip), GINT_TO_POINTER(i));
        g_signal_connect(cell, "enter-notify-event", G_CALLBACK(on_key_enter), GINT_TO_POINTER(i));
        g_signal_connect(cell, "leave-notify-event", G_CALLBACK(on_tip_leave), NULL);
        gtk_grid_attach(GTK_GRID(grid), cell, col, row, k->span, 1);
        col += k->span;
        if (col >= cur->cols) { col = 0; row++; }
    }
    update_mem_label();
    gtk_widget_show_all(w_keypad);
}

/* teclado: una cuadrícula de teclas (todas del mismo tamaño), o dos en el teclado horizontal */
static GtkWidget *build_keypad(void)
{
    w_keypad = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 16);
    gtk_box_set_homogeneous(GTK_BOX(w_keypad), TRUE);
    gtk_widget_set_vexpand(w_keypad, TRUE);
    fill_keypad();
    return w_keypad;
}

/* barra de estado: tres textos separados por líneas verticales */
void app_status_help(const char *text)
{
    if (!w_status_help) return;
    int on = text && text[0] && help_status_on();
    if (on) gtk_label_set_text(GTK_LABEL(w_status_help), text);
    gtk_stack_set_visible_child(GTK_STACK(w_status_stack), on ? w_status_help : w_status_parts);
}

void app_help_mode_changed(void)
{
    app_status_help(NULL);
}

static GtkWidget *build_status(void)
{
    GtkWidget *outer = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_widget_set_margin_start(outer, 10);
    gtk_widget_set_margin_end(outer, 10);
    gtk_widget_set_margin_bottom(outer, 4);
    /* la ayuda y las tres partes comparten una pila del mismo alto y la misma letra: mostrar
     * la ayuda no cambia el tamaño de la barra ni mueve el teclado */
    w_status_stack = gtk_stack_new();
    gtk_stack_set_homogeneous(GTK_STACK(w_status_stack), TRUE);
    gtk_stack_set_transition_type(GTK_STACK(w_status_stack), GTK_STACK_TRANSITION_TYPE_NONE);
    gtk_widget_set_hexpand(w_status_stack, TRUE);
    gtk_box_pack_start(GTK_BOX(outer), w_status_stack, TRUE, TRUE, 0);
    GtkWidget *box = w_status_parts = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_container_add(GTK_CONTAINER(w_status_stack), box);
    w_status_help = gtk_label_new("");   /* ocupa la barra mientras hay ayuda que mostrar */
    gtk_label_set_xalign(GTK_LABEL(w_status_help), 0.0f);
    gtk_label_set_ellipsize(GTK_LABEL(w_status_help), PANGO_ELLIPSIZE_END);
    gtk_label_set_max_width_chars(GTK_LABEL(w_status_help), 1);   /* un texto largo no pide una ventana más ancha */
    add_class(w_status_help, "status");
    gtk_container_add(GTK_CONTAINER(w_status_stack), w_status_help);
    static const int widths[] = { 6, 8, -1 };   /* ancho en caracteres; -1 ocupa el resto */
    for (int i = 0; i < 3; i++) {
        w_status[i] = gtk_label_new("");
        gtk_label_set_xalign(GTK_LABEL(w_status[i]), 0.0f);
        if (widths[i] > 0) gtk_label_set_width_chars(GTK_LABEL(w_status[i]), widths[i]);
        add_class(w_status[i], "status");
        gtk_box_pack_start(GTK_BOX(box), w_status[i], widths[i] < 0, TRUE, 0);
        if (i < 2) {
            GtkWidget *sep = gtk_separator_new(GTK_ORIENTATION_VERTICAL);
            gtk_widget_set_margin_start(sep, 4);
            gtk_widget_set_margin_end(sep, 8);
            gtk_box_pack_start(GTK_BOX(box), sep, FALSE, FALSE, 0);
        }
    }
    return outer;
}

/* icono de las ventanas: el instalado o, sin instalar, el del proyecto */
static void set_app_icon(void)
{
    gtk_window_set_default_icon_name("amazingcalc");
    char *cands[] = {
        g_build_filename(exe_dir, "amazingcalc.png", NULL),
        g_build_filename(exe_dir, "..", "src", "gui", "gtk", "amazingcalc.png", NULL),
        g_build_filename(exe_dir, "..", "..", "src", "gui", "gtk", "amazingcalc.png", NULL),   /* build/Linux */
    };
    for (size_t i = 0; i < G_N_ELEMENTS(cands); i++) {
        if (g_file_test(cands[i], G_FILE_TEST_IS_REGULAR) && gtk_window_set_default_icon_from_file(cands[i], NULL)) {
            for (size_t j = i; j < G_N_ELEMENTS(cands); j++) g_free(cands[j]);
            return;
        }
        g_free(cands[i]);
    }
}

/* ======================================================================
 * Idioma
 * ====================================================================== */

void app_set_language(CalcLang lang)
{
    calc_set_language(lang);
    if (!g.main) return;
    /* ventana principal: menús, texto guía, teclas y barra de estado */
    tr_refresh(menubar);
    label_numbered_items();
    menu_shortcuts_refresh();
    tr_refresh(w_input);
    fill_keypad();
    update_status();
    /* otras ventanas abiertas: sus textos fijos y luego lo que cada una calcula */
    matrix_relabel();
    GtkWidget *wins[] = { g.editor, g.tables, g.memory, g.convert, g.nutrition, g.options, g.constants, g.periodic, g.particles, g.detail, g.energy, g.ascii, g.shortcuts, g.micro, g.pomodoro, g.graphs, g.dates, g.rate, g.currency };
    for (size_t i = 0; i < G_N_ELEMENTS(wins); i++) tr_refresh(wins[i]);
    editor_relabel();
    tables_refresh();
    memory_refresh();
    convert_relabel();
    nutrition_relabel();
    micro_relabel();
    energy_relabel();
    rate_relabel();
    currency_relabel();
    pomodoro_relabel();
    graphs_relabel();
    dates_relabel();
    constants_relabel();
    periodic_relabel();
    particles_relabel();
    options_relabel();
    ascii_relabel();
    shortcuts_relabel();
    if (g.logic == LOGIC_RPN) rpn_refresh();
}

/* cambiaron las opciones de pantalla: fuente, alineación, colores y separadores */
void app_display_changed(void)
{
    disp_fix();
    if (!g.main) return;
    theme_load_css();   /* fondo, color y fuente del resultado */
    gtk_label_set_xalign(GTK_LABEL(w_result), disp.align == ALIGN_LEFT ? 0.0f : disp.align == ALIGN_CENTER ? 0.5f : 1.0f);
    if (result_text[0]) {
        char keep[1100];
        g_strlcpy(keep, result_text, sizeof keep);
        set_result_value(keep, result_local && mode_localizes());
    }
    /* los números del historial con el nuevo formato */
    GList *rows = gtk_container_get_children(GTK_CONTAINER(w_hist));
    for (GList *l = rows; l; l = l->next) {
        if (GPOINTER_TO_INT(g_object_get_data(G_OBJECT(l->data), "tipo")) != H_NUMBER) continue;
        const char *t = g_object_get_data(G_OBJECT(l->data), "texto");
        GtkWidget *lbl = gtk_bin_get_child(GTK_BIN(l->data));
        char shown[1400];
        disp_localize(t ? t : "", shown, sizeof shown);
        gtk_label_set_text(GTK_LABEL(lbl), shown);
        gtk_widget_set_tooltip_text(lbl, shown);
    }
    g_list_free(rows);
    if (g.logic == LOGIC_RPN) rpn_refresh();   /* los niveles de la pila con el nuevo formato */
}

/* ======================================================================
 * Punto de entrada
 * ====================================================================== */

int main(int argc, char **argv)
{
    /* nombre fijo de la aplicación (clase de ventana en X11, app_id en Wayland): el escritorio
     * lo busca en amazingcalc.desktop para poner el icono, aunque el ejecutable tenga otro nombre */
    g_set_prgname("amazingcalc");
    g_set_application_name("AmazingCalc");
    gtk_init(&argc, &argv);
    /* gtk_init activa la configuración regional; con LC_NUMERIC en español printf y strtod
     * usarían coma decimal y el motor dejaría de entender "1.5". */
    setlocale(LC_NUMERIC, "C");
    textos_registrar();

    g.calc = calc_new();
    if (!g.calc) return 1;
    calc_set_print(g.calc, on_print, NULL);
    find_data_dir();
    calc_set_data_dir(g.calc, g.data_dir);
    /* la primera vez: base a partir de la de fábrica y datos de la 1.1 (se avisa al abrir) */
    static char mig_report[8192];
    int migrated = calc_migrate(g.calc, mig_report, sizeof mig_report);

    Config cf;
    config_load(&cf);
    calc_set_language((CalcLang)cf.lang);
    app_set_theme((ThemeId)cf.theme);
    calc_set_angle(g.calc, (AngleMode)cf.angle);
    calc_set_format(g.calc, (NumFormat)cf.fmt, cf.digits);
    topmost = cf.top;
    mode = (ModeId)cf.mode;
    cur = &MODES[mode];
    basen = cf.basen;
    word_bits = cf.word;
    word_signed = cf.sign;
    frac_den = cf.fden;
    frac_mixed = cf.fmixed;
    g.mem_slot = cf.mem;
    apply_mode();

    char err[1500];
    int session_error = calc_load_session(g.calc, err, sizeof err) == CALC_ERROR;

    theme_load_css();
    set_app_icon();

    g.main = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_title(GTK_WINDOW(g.main), APP_NAME);
    add_class(g.main, "amazingcalc");
    gtk_window_set_default_size(GTK_WINDOW(g.main), cf.w > 0 ? cf.w : 430, cf.h > 0 ? cf.h : 640);
    if (cf.x > -100000 && cf.y > -100000) gtk_window_move(GTK_WINDOW(g.main), cf.x, cf.y);
    if (g.landscape && cf.w <= 0) gtk_window_set_default_size(GTK_WINDOW(g.main), 840, 560);
    accel = gtk_accel_group_new();
    gtk_window_add_accel_group(GTK_WINDOW(g.main), accel);
    g_signal_connect(g.main, "delete-event", G_CALLBACK(on_main_delete), NULL);
    g_signal_connect(g.main, "key-press-event", G_CALLBACK(on_main_key), NULL);   /* atajos configurables */
    g_signal_connect(g.main, "destroy", G_CALLBACK(gtk_main_quit), NULL);

    GtkWidget *vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_container_add(GTK_CONTAINER(g.main), vbox);
    gtk_box_pack_start(GTK_BOX(vbox), build_menu(), FALSE, FALSE, 0);

    GtkWidget *body = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    gtk_container_set_border_width(GTK_CONTAINER(body), 10);
    gtk_box_pack_start(GTK_BOX(body), build_display(), TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(body), build_keypad(), TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(vbox), body, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(vbox), build_status(), FALSE, FALSE, 0);

    update_status();
    gtk_window_set_keep_above(GTK_WINDOW(g.main), topmost);
    gtk_widget_show_all(g.main);
    show_stack_or_history();
    if (g.logic == LOGIC_RPN) rpn_refresh();
    matrix_set_visible(mode == MODE_MAT);
    focus_input();
    if (session_error) history_add(err, H_ERROR);
    if (migrated)
        app_message(g.main, migrated > 0 ? GTK_MESSAGE_INFO : GTK_MESSAGE_WARNING,
                    migrated > 0 ? T("Datos de la versión 1.1") : T("Base de datos"), mig_report);

    if (cur_due_today()) currency_update_start(1);   /* tasas de las monedas, una vez al día */
    gtk_main();
    calc_free(g.calc);
    return 0;
}
