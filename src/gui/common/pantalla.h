/* pantalla.h — opciones de la pantalla de la calculadora (comunes a Windows y Linux):
 * símbolo decimal, separador de miles, alineación, fuente y colores del resultado.
 *
 * El motor siempre escribe los números con punto decimal y sin separadores, y la línea de
 * entrada se escribe igual (la coma separa los argumentos: max(1, 2)). Estas opciones sólo
 * cambian cómo se MUESTRAN los resultados: disp_localize pasa "1234567.5" a "1.234.567,5" y
 * disp_unlocalize lo devuelve a la forma que entiende el motor. */
#ifndef AMAZINGCALC_PANTALLA_H
#define AMAZINGCALC_PANTALLA_H

#include <stddef.h>

/* separador de miles (el número se guarda en la configuración) */
typedef enum { GROUP_NONE, GROUP_COMMA, GROUP_DOT, GROUP_SPACE, GROUP_APOS, GROUP_COUNT } DispGroup;

/* alineación del resultado */
typedef enum { ALIGN_LEFT, ALIGN_CENTER, ALIGN_RIGHT } DispAlign;

#define DISP_COLOR_THEME 0xFFFFFFFFu   /* sin color propio: el del tema */

typedef struct {
    int       dec_comma;      /* 1: coma decimal (1,5); 0: punto (1.5) */
    DispGroup group;          /* separador de miles */
    DispAlign align;          /* alineación del resultado grande */
    char      font[64];       /* fuente del resultado (UTF-8); vacío = la normal */
    int       font_size;      /* tamaño en puntos; 0 = el normal */
    unsigned  result_color;   /* color del resultado 0xRRGGBB, o DISP_COLOR_THEME */
    unsigned  panel_color;    /* fondo de la pantalla 0xRRGGBB, o DISP_COLOR_THEME */
} DispPrefs;

extern DispPrefs disp;   /* opciones actuales (valores por omisión: como el motor) */

/* nombre (en español, para T()) y símbolo UTF-8 de cada separador de miles */
const char *disp_group_name(DispGroup g);
const char *disp_group_symbol(DispGroup g);

/* corrige combinaciones imposibles: el separador de miles no puede ser el símbolo decimal */
void disp_fix(void);

/* 1 si hay algo que cambiar al mostrar (coma decimal o separador de miles) */
int  disp_active(void);

/* Escribe en out el texto de un resultado con el símbolo decimal y el separador de miles
 * elegidos. Sólo cambia los números (no los nombres como mem3 ni los exponentes) y deja igual
 * las matrices ([1, 2; 3, 4]), porque ahí la coma separa los elementos. */
void disp_localize(const char *in, char *out, size_t sz);

/* lo contrario: quita los separadores de miles y vuelve a poner el punto decimal */
void disp_unlocalize(const char *in, char *out, size_t sz);

#endif
