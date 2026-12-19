/* gui.h — estado y funciones compartidas por las ventanas de la interfaz GTK 3 (Linux).
 *
 * Archivos de esta interfaz:
 *   app.c       ventana principal (calculadora), menús, configuración, temas e idioma
 *   editor.c    editor de programas .ncp
 *   viewers.c   visor de tablas y visor de memoria/funciones
 *   convert.c   conversión de unidades
 *   nutricion.c calculadora nutricional (datos en ../common/nutricion.c)
 *   energia.c   calorías y proteína (fórmulas en ../common/energia.c)
 *   micronutrientes.c vitaminas y minerales de un alimento y del plato
 *   pomodoro.c  Pomodoro: ventana y avisos (lógica en ../common/pomodoro.c)
 *   graficas.c  gráficas de funciones con cairo (escalas y análisis en ../common/graficas.c)
 *   fechas.c    calculadora de fechas (textos en ../common/calendario.c)
 *   acerca.c    ventana Acerca de (datos en ../../core/version.h)
 *   matrices.c  cuadrícula para escribir y ver matrices
 *   constantes.c constantes físicas: lista, búsqueda y editor (datos en ../common/constantes.c)
 *   opciones.c  ventana Opciones (idioma, tema y pantalla: ../common/pantalla.c)
 *   ascii.c     tabla ASCII de los modos enteros (../common/ascii.c)
 *   atajos.c    atajos de teclado configurables (../common/atajos.c)
 * Los teclados de cada modo, los colores de los temas y las traducciones están en
 * ../common (comunes con la interfaz de Windows). */
#ifndef AMAZINGCALC_GTK_GUI_H
#define AMAZINGCALC_GTK_GUI_H

#include <gtk/gtk.h>

#include "atajos.h"
#include "calc.h"
#include "temas.h"
#include "textos.h"

#define APP_NAME "AmazingCalc"

/* adónde va el texto de print(): al historial de la calculadora o a la salida del editor */
typedef enum { PRINT_MAIN, PRINT_EDITOR } PrintTarget;

/* estado global de la interfaz (una sola instancia: g) */
typedef struct {
    Calc        *calc;          /* el motor de cálculo */
    GtkWidget   *main;          /* ventana de la calculadora */
    GtkWidget   *editor;        /* ventanas secundarias: NULL mientras están cerradas */
    GtkWidget   *tables;
    GtkWidget   *memory;
    GtkWidget   *convert;
    GtkWidget   *nutrition;     /* calculadora nutricional */
    GtkWidget   *energy;        /* calorías y proteína */
    GtkWidget   *options;
    GtkWidget   *constants;     /* constantes físicas */
    GtkWidget   *periodic;      /* tabla periódica gráfica */
    GtkWidget   *particles;     /* partículas elementales */
    GtkWidget   *detail;        /* ficha de datos de un elemento o una partícula */
    GtkWidget   *ascii;         /* tabla ASCII */
    GtkWidget   *shortcuts;     /* atajos de teclado */
    GtkWidget   *micro;         /* vitaminas y minerales */
    GtkWidget   *pomodoro;      /* Pomodoro */
    GtkWidget   *graphs;        /* gráficas de funciones */
    GtkWidget   *dates;         /* calculadora de fechas */
    GtkWidget   *rate;          /* cuadro Tasa de las finanzas */
    GtkWidget   *currency;      /* conversión de monedas */
    int          landscape;     /* teclado horizontal: funciones a la izquierda, números a la derecha */
    int          logic;         /* Logic (modos.h): algebraica, como se introduce o RPN */
    int          autoparen;     /* completar los paréntesis que faltan al calcular */
    int          mem_slot;      /* memoria elegida para Min, MR y M+ (0-9) */
    char         cnv_from[48];  /* última conversión insertada: la repiten cnv> y <cnv */
    char         cnv_to[48];
    PrintTarget  print_target;  /* destino actual de print() */
    ThemeId      theme;         /* tema elegido */
    const Theme *th;            /* sus colores (= &THEMES[theme]) */
    char         data_dir[4096];/* carpeta de datos: tablas, sesión y configuración */
} App;

extern App g;

/* ---- ventana principal (app.c) ---- */
void app_insert(const char *text);       /* inserta en la línea de entrada y le da el foco */
void app_after_run(void);                /* actualiza estado, memoria y tablas tras ejecutar código */
void app_print_line(const char *text);   /* agrega texto de print() al historial */
void app_note(const char *text, int is_error);   /* aviso (o error) en el historial */
void app_message(GtkWidget *parent, GtkMessageType type, const char *title, const char *text);
void app_yes_no_buttons(GtkWidget *dialog);     /* No y Sí traducidos (no GTK_BUTTONS_YES_NO) */
void app_add_ncp_filter(GtkFileChooser *fc);   /* filtros "*.ncp" y "todos" de los diálogos de archivo */
void app_set_language(CalcLang lang);    /* cambia el idioma de todas las ventanas */
void app_set_theme(ThemeId id);          /* cambia el tema de todas las ventanas */
void app_display_changed(void);          /* cambiaron las opciones de pantalla (disp) */
void app_conversion_set(const char *from, const char *to);   /* conversión de cnv> y <cnv */
void app_set_logic(int logic);           /* algebraica, como se introduce o RPN (Logic) */
void app_set_autoparen(int on);          /* opción Completar paréntesis */
int  app_input_base(void);               /* base de entrada del modo actual (2-36) */
void app_set_landscape(int on);          /* teclado horizontal o vertical */
void app_shortcuts_changed(void);        /* cambiaron los atajos: rótulos de los menús */
void app_factory_reset(GtkWidget *parent);   /* valores de fábrica: borra ventana.ini y reinicia */
void app_status_help(const char *text);  /* ayuda en la barra de estado (NULL: la quita); ver ../common/ayuda.h */
void app_help_mode_changed(void);        /* Opciones > Ayuda */
Shortcut sc_from_event(GdkEventKey *ev);  /* tecla pulsada como atajo (atajos.h); key 0 si no sirve */

/* ---- textos traducibles (app.c) ----
 * Los textos se escriben en español con & delante de la letra de acceso rápido (como en la
 * versión de Windows, para compartir las traducciones). tr_widget() muestra el texto en el
 * idioma actual y lo recuerda en el control; tr_refresh() vuelve a traducir todos los
 * controles de una ventana cuando cambia el idioma. */
const char *TG(const char *es);                      /* traducido, con _ en lugar de & y sin "\t atajo" */
void tr_widget(GtkWidget *w, const char *es);        /* etiqueta, botón, elemento de menú, título o texto guía */
void tr_tooltip(GtkWidget *w, const char *es);       /* texto de ayuda emergente */
void tr_column(GtkTreeViewColumn *c, const char *es);/* título de una columna */
void tr_refresh(GtkWidget *root);                    /* re-traduce root y todo lo que contiene */

/* ---- otras ventanas ---- */
void editor_show(void);
int  editor_confirm_close(void);         /* 0 si el usuario cancela */
void editor_append_output(const char *text);
void editor_relabel(void);               /* textos que no se re-traducen solos (título) */
void tables_show(void);
void tables_show_named(const char *name);   /* abre el visor de tablas con esa tabla */
void periodic_show(void);                /* tabla periódica gráfica (periodica.c) */
void periodic_relabel(void);
void periodic_theme(void);               /* cambió el tema: vuelve a dibujar */
void particles_show(void);               /* partículas elementales (particulas.c) */
void particles_relabel(void);
void particles_theme(void);
/* ficha de datos (detalle.c): una sola ventana para elementos y partículas */
enum { DETAIL_ELEMENT = 1, DETAIL_PARTICLE = 2 };
struct Detail;
void detail_show(const struct Detail *d, int owner, GtkWidget *beside);
int  detail_owner(void);                 /* quién la llenó (0 = cerrada) */
/* dibujo con cairo, comunes a las ventanas gráficas (periodica.c) */
void nc_rgb(cairo_t *cr, unsigned rgb);
void nc_rounded(cairo_t *cr, double x, double y, double w, double h, double r);
void nc_text(cairo_t *cr, const char *s, double x, double y, double w, double size, int bold, double align);
double nc_text_width(cairo_t *cr, const char *s, double size, int bold);
void nc_trefoil(cairo_t *cr, double x, double y, double s, int frame);   /* símbolo de radiactividad */
void tables_refresh(void);
/* una tabla se editó en el visor: las ventanas que la leen la vuelven a leer (si están abiertas) */
void periodic_data_changed(void);
void particles_data_changed(void);
void convert_data_changed(void);
void constants_data_changed(void);
void nutrition_data_changed(void);
void memory_show(void);
void memory_refresh(void);
void convert_show(void);
void convert_relabel(void);              /* vuelve a llenar las listas con los nombres traducidos */
void nutrition_show(void);               /* calculadora nutricional (nutricion.c) */
void nutrition_relabel(void);            /* vuelve a llenar las listas con los nombres traducidos */
void nutrition_targets_changed(void);    /* cambió la meta diaria de energia.c */
void energy_show(void);                  /* calorías y proteína (energia.c) */
void energy_relabel(void);
void rate_show(void);                    /* cuadro Tasa de las finanzas (tasa.c) */
void rate_relabel(void);
void currency_show(void);                /* conversión de monedas (monedas.c) */
void currency_relabel(void);
void currency_update_start(int automatic);   /* baja las tasas en otro hilo */
int  net_get(const char *url, char **body, size_t *len, char *err, size_t errsz);   /* red.c (libcurl) */
void micro_show(void);                   /* vitaminas y minerales (micronutrientes.c) */
void micro_relabel(void);
void micro_update(int food, double grams);   /* otro alimento, otra cantidad (-1 = no válida) u otro plato */
void pomodoro_show(void);                /* Pomodoro (pomodoro.c) */
void pomodoro_relabel(void);
int  pomodoro_active(void);              /* 1 si hay un Pomodoro en marcha, en pausa o esperando */
void graphs_show(void);                  /* gráficas de funciones (graficas.c) */
void graphs_relabel(void);
void graphs_theme(void);                 /* cambió el tema: vuelve a dibujar */
void dates_show(void);                   /* calculadora de fechas (fechas.c) */
void dates_relabel(void);
void about_show(void);                   /* Acerca de (acerca.c), modal */
/* panel de matrices dentro de la pantalla (matrices.c) */
GtkWidget *matrix_create(void);          /* crea el panel; se muestra con matrix_set_visible */
void matrix_set_visible(int visible);    /* sólo en el modo Matrices */
void matrix_refresh(void);               /* lista de nombres: A-D y las matrices que existen */
void matrix_relabel(void);               /* textos en el idioma actual */
void matrix_focus(void);                 /* foco en la primera celda */
void options_show(void);
void options_relabel(void);              /* nombres de los temas y de las opciones de pantalla */
void options_sync(void);                 /* la lógica, los paréntesis o el teclado horizontal cambiaron */
void ascii_show(void);                   /* tabla ASCII (ascii.c) */
void ascii_relabel(void);
void ascii_mode_changed(void);           /* cambió la base: vuelve a llenar la tabla */
void shortcuts_show(void);               /* atajos de teclado (atajos.c) */
void shortcuts_relabel(void);
void constants_show(void);               /* constantes físicas (constantes.c) */
void constants_relabel(void);            /* textos que dependen del idioma */

#endif
