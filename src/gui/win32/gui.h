/* gui.h — interfaz Win32 de AmazingCalc: declaraciones compartidas por sus ventanas.
 *
 * Archivos de la interfaz de Windows:
 *   app.c       ventana principal, menús, configuración, utilidades y wWinMain
 *   editor.c    editor de programas (.ncp)
 *   viewers.c   visores de tablas y de memoria
 *   convert.c   conversión de unidades
 *   nutricion.c calculadora nutricional (datos en ../common/nutricion.c)
 *   energia.c   calorías y proteína (fórmulas en ../common/energia.c)
 *   micronutrientes.c vitaminas y minerales de un alimento y del plato
 *   pomodoro.c  Pomodoro: ventana y avisos (lógica en ../common/pomodoro.c)
 *   graficas.c  gráficas de funciones con GDI+ (escalas y análisis en ../common/graficas.c)
 *   fechas.c    calculadora de fechas (textos en ../common/calendario.c)
 *   acerca.c    ventana Acerca de (datos en ../../core/version.h)
 *   constantes.c constantes físicas y su editor (datos en ../common/constantes.c)
 *   matrices.c  panel de matrices (cuadrícula) de la ventana principal
 *   opciones.c  ventana de opciones: idioma, tema y pantalla (../common/pantalla.c)
 *   ascii.c     tabla ASCII de los modos enteros (../common/ascii.c)
 *   atajos.c    ventana de atajos de teclado configurables (../common/atajos.c)
 *   tema.c      colores de los temas aplicados a los controles de Windows
 * Comparte con la interfaz GTK los teclados (../common/modos.c), los temas (../common/temas.c)
 * y las traducciones (../common/textos.c).
 */
#ifndef NCALC_GUI_H
#define NCALC_GUI_H

#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#define WIN32_LEAN_AND_MEAN
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif

#include <windows.h>
#include <commctrl.h>

#include "calc.h"
#include "temas.h"
#include "textos.h"

#define APP_NAME L"AmazingCalc"

/* Destino de print(): el historial de la calculadora o la salida del editor. */
typedef enum { PRINT_MAIN, PRINT_EDITOR } PrintTarget;

/* Estado compartido por todas las ventanas. */
typedef struct {
    HINSTANCE inst;                /* instancia del programa */
    Calc     *calc;                /* el motor de cálculo */
    UINT      dpi;                 /* resolución actual (96 = 100 %) */
    HWND      main, editor, tables, memory, convert, nutrition, options, constants, periodic, particles, detail, energy,
              ascii, shortcuts, micro, pomodoro, graphs, dates, rate, currency;   /* ventanas (NULL = cerrada) */
    HWND      matrix;     /* panel de matrices dentro de la ventana principal (visible en el modo Matrices) */
    HFONT     font_ui, font_button, font_input, font_result, font_mono; /* fuentes, ver fonts_create */
    PrintTarget print_target;      /* adónde va print() */
    ThemeId   theme;               /* tema elegido */
    const Theme *th;               /* sus colores */
    char      data_dir[2048];      /* carpeta de datos, UTF-8 */
    int       mem_slot;            /* memoria elegida para Min, MR y M+ (0-9) */
    char      cnv_from[48], cnv_to[48];   /* última conversión insertada (para cnv> y <cnv) */
    int       logic;               /* Logic (modos.h): algebraica, como se introduce o RPN */
    int       autoparen;           /* completar los paréntesis que faltan al calcular */
    int       landscape;           /* teclado horizontal: funciones a la izquierda, números a la derecha */
} App;

extern App g;

/* temporizadores de la ventana principal */
#define TIMER_WATCH 1      /* refresca la pantalla mientras corre el cronómetro */
#define TIMER_POMODORO 2   /* refresca el Pomodoro mientras corre un período */

/* escala píxeles de diseño (96 ppp) a la resolución actual */
int      S(int px);

/* conversión UTF-8 <-> UTF-16; el resultado se libera con free() */
wchar_t *u8_to_w(const char *s);
char    *w_to_u8(const wchar_t *w);

/* texto de un control en UTF-8 (liberar con free) */
char    *window_text_u8(HWND h);

/* texto en español traducido al idioma actual, en UTF-16; no se libera */
const wchar_t *TW(const char *es);

/* filtro de archivos .ncp para los cuadros Abrir y Guardar (con los ceros que separan sus partes) */
void     ncp_filter(wchar_t *buf, size_t n);

void     fonts_create(void);                /* crea las fuentes para g.dpi */
void     set_font_tree(HWND parent, HFONT font);   /* pone una fuente en todos los controles */

/* ventana principal */
void     app_insert(const wchar_t *text);   /* inserta en la línea de entrada */
void     app_after_run(void);               /* refresca vistas tras ejecutar código */
void     app_print_line(const char *text);  /* línea de print() en el historial */
void     app_note(const char *text, int is_error);   /* aviso (o error) en el historial */
void     app_relayout(void);                /* vuelve a distribuir la ventana principal */
void     app_set_language(CalcLang l);      /* cambia el idioma de toda la interfaz */
void     app_set_theme(ThemeId id);         /* cambia el tema de todas las ventanas */
void     app_display_changed(void);         /* cambiaron las opciones de pantalla (pantalla.h) */
void     app_set_logic(int logic);          /* algebraica, como se introduce o RPN (Logic) */
void     app_set_autoparen(int on);         /* opción Completar paréntesis */
void     app_conversion_set(const char *from, const char *to);   /* la conversión que repite cnv> */
int      app_input_base(void);              /* base de entrada del modo actual (2-36) */
void     app_set_landscape(int on);         /* teclado horizontal o vertical */
void     app_shortcuts_changed(void);       /* cambiaron los atajos: menús y tabla de atajos */
void     app_factory_reset(HWND parent);    /* valores de fábrica: borra ventana.ini y reinicia */
void     app_set_shift(int on);             /* tecla Shift: segunda función de las teclas */

/* ayuda (globos.c; textos en ../common/ayuda.c) */
void     help_init(void);                   /* prepara los globos (se llama sola la primera vez) */
void     help_apply(void);                  /* cambió help_mode o el tema: activa o apaga los globos */
void     tr_tooltip(HWND ctrl, const char *es);   /* globo traducible de un control (texto en español) */
void     help_key_tooltip(HWND key, int index);   /* globo de la tecla index del teclado */
void     app_status_help(const char *text);       /* línea de ayuda en la barra de estado (NULL: la quita) */
int      app_key_help(int index, char *title, size_t tsz, char *body, size_t bsz);   /* globo de una tecla */
int      app_key_status(int index, char *out, size_t sz);   /* línea de estado de una tecla */
void     app_help_mode_changed(void);       /* Opciones > Ayuda */

/* temas (tema.c) */
COLORREF TC(unsigned rgb);                  /* color 0xRRGGBB de temas.h a COLORREF */
void     theme_set(ThemeId id);             /* elige el tema: colores, pinceles, menús */
void     theme_apply(HWND top);             /* aplica el tema a una ventana y sus controles */
LRESULT  theme_ctlcolor(UINT msg, WPARAM wp, LPARAM lp);   /* respuesta a WM_CTLCOLOR* */
HBRUSH   theme_brush_back(void);            /* pincel del fondo de las ventanas */
HBRUSH   theme_brush_panel(void);           /* pincel de paneles, cuadros de texto y listas */
void     theme_menubar_line(HWND hwnd);     /* tapa la línea clara bajo la barra de menús */

/* otras ventanas: *_show la abre (o la trae al frente); *_relabel cambia sus textos al idioma
 * actual; *_fonts_changed aplica las fuentes nuevas tras un cambio de resolución */
void     editor_show(void);
int      editor_confirm_close(void);        /* 0 si el usuario cancela */
void     editor_append_output(const char *text);
void     editor_fonts_changed(void);
void     editor_relabel(void);
void     tables_show(void);
void     tables_fonts_changed(void);
void     tables_refresh(void);              /* recarga la tabla mostrada */
/* una tabla se editó en el visor: las ventanas que la leen la vuelven a leer (si están abiertas) */
void     periodic_data_changed(void);
void     particles_data_changed(void);
void     convert_data_changed(void);
void     constants_data_changed(void);
void     nutrition_data_changed(void);
void     tables_relabel(void);
void     tables_show_named(const char *name);   /* abre el visor de tablas con esa tabla */
void     periodic_show(void);               /* tabla periódica gráfica (periodica.c) */
void     periodic_relabel(void);
void     periodic_fonts_changed(void);
void     periodic_theme(void);              /* cambió el tema: vuelve a pintar */
void     particles_show(void);              /* partículas elementales (particulas.c) */
void     particles_relabel(void);
void     particles_fonts_changed(void);
void     particles_theme(void);
/* ficha de datos de un elemento o una partícula (detalle.c); una sola ventana para los dos */
enum { DETAIL_ELEMENT = 1, DETAIL_PARTICLE = 2 };
struct Detail;
void     detail_show(const struct Detail *d, int owner, HWND beside, int activate);
int      detail_owner(void);                /* quién la llenó (0 = cerrada) */
void     detail_relabel(void);
void     detail_fonts_changed(void);
void     detail_theme(void);
void     draw_trefoil(HDC dc, RECT r, int frame);   /* símbolo de radiactividad (detalle.c) */
void     memory_show(void);
void     memory_refresh(void);              /* recarga la lista de variables y funciones */
void     memory_fonts_changed(void);
void     memory_relabel(void);
void     convert_show(void);
void     convert_fonts_changed(void);
void     convert_relabel(void);
void     nutrition_show(void);
void     nutrition_fonts_changed(void);
void     nutrition_relabel(void);
void     nutrition_targets_changed(void);   /* cambió la meta diaria de energia.c */
void     energy_show(void);                 /* calorías y proteína (energia.c) */
void     energy_relabel(void);
void     energy_fonts_changed(void);
void     rate_show(void);                   /* cuadro Tasa de las finanzas (tasa.c) */
void     rate_relabel(void);
void     rate_fonts_changed(void);
void     currency_show(void);               /* conversión de monedas (monedas.c) */
void     currency_relabel(void);
void     currency_fonts_changed(void);
void     currency_update_start(int automatic);   /* baja las tasas en otro hilo */
void     currency_download_done(void *d);        /* al llegar WM_CURRENCY_DONE a la ventana principal */
#define  WM_CURRENCY_DONE (WM_APP + 0x60)          /* lParam: CurDownload* (monedas.h) */
int      net_get(const char *url, char **body, size_t *len, char *err, size_t errsz);   /* red.c */
void     micro_show(void);                  /* vitaminas y minerales (micronutrientes.c) */
void     micro_relabel(void);
void     micro_fonts_changed(void);
void     micro_update(int food, double grams);   /* otro alimento, otra cantidad (-1 = no válida) u otro plato */
void     pomodoro_show(void);               /* Pomodoro (pomodoro.c) */
void     pomodoro_relabel(void);
void     pomodoro_fonts_changed(void);
void     pomodoro_tick(void);               /* temporizador TIMER_POMODORO */
int      pomodoro_active(void);             /* 1 si hay un Pomodoro en marcha, en pausa o esperando */
void     graphs_show(void);                 /* gráficas de funciones (graficas.c) */
void     graphs_relabel(void);
void     graphs_fonts_changed(void);
void     graphs_theme(void);                /* cambió el tema: vuelve a pintar */
void     graphs_shutdown(void);             /* al salir: libera GDI+ */
void     dates_show(void);                  /* calculadora de fechas (fechas.c) */
void     dates_relabel(void);
void     dates_fonts_changed(void);
void     about_show(void);                  /* Acerca de (acerca.c), modal */
/* panel de matrices (matrices.c) */
void     matrix_create(HWND parent);        /* crea el panel (oculto) dentro de la ventana principal */
int      matrix_height(int width);          /* alto que necesita el panel para mostrar todo */
void     matrix_place(int x, int y, int w, int h, int visible);   /* lo coloca, o lo oculta */
void     matrix_refresh(void);              /* lista de nombres: A-D y las matrices que existen */
void     matrix_focus(void);                /* foco en la primera celda */
void     matrix_theme(void);                /* barras de desplazamiento del tema */
void     matrix_fonts_changed(void);
void     matrix_relabel(void);
void     constants_show(void);
void     constants_fonts_changed(void);
void     constants_relabel(void);
void     options_show(void);
void     options_fonts_changed(void);
void     options_relabel(void);
void     options_sync(void);   /* la lógica, los paréntesis o el teclado horizontal cambiaron desde el menú */
void     ascii_show(void);                  /* tabla ASCII (ascii.c) */
void     ascii_relabel(void);
void     ascii_fonts_changed(void);
void     ascii_mode_changed(void);          /* cambió la base: vuelve a llenar la tabla */
void     shortcuts_show(void);              /* atajos de teclado (atajos.c) */
void     shortcuts_relabel(void);
void     shortcuts_fonts_changed(void);

#endif