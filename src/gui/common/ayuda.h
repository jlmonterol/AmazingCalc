/* ayuda.h — ayuda de la interfaz: globos sobre el puntero y línea en la barra de estado
 * (comunes a Windows y Linux).
 *
 *  - Teclas de la calculadora: help_key arma el título y el texto del globo (qué hace, sintaxis y
 *    ejemplo, la segunda función con Shift y lo que toma de la pila en RPN) y help_key_status la
 *    línea de la barra de estado. Las descripciones están en ayuda.c, en español y en inglés.
 *  - Menús: help_menu da la descripción de una opción a partir de su texto en español (el mismo
 *    que se pasa a T()); la barra de estado la muestra al recorrer el menú.
 *  - Controles de las demás ventanas: cada interfaz les pone su globo con tr_tooltip(control,
 *    "texto en español"), traducido con la tabla de textos.c.
 * help_mode dice qué se muestra (Herramientas > Opciones); se guarda con la configuración. */
#ifndef AMAZINGCALC_AYUDA_H
#define AMAZINGCALC_AYUDA_H

#include <stddef.h>

#include "modos.h"

typedef enum {
    HELP_BOTH,     /* globos y barra de estado */
    HELP_STATUS,   /* sólo barra de estado */
    HELP_TIPS,     /* sólo globos */
    HELP_OFF,      /* desactivada */
    HELP_COUNT
} HelpMode;

extern int help_mode;                     /* HelpMode elegido */
int help_tips_on(void);                   /* 1 si se muestran globos */
int help_status_on(void);                 /* 1 si se usa la barra de estado */
const char *help_mode_name(HelpMode m);   /* en español, para T() */

/* Ayuda de una tecla del teclado del modo `mode` (Mode de modos.h). k es la tecla tal como
 * está definida (sin aplicar Shift); shifted dice si Shift está activo y rpn si la lógica es
 * RPN. Escribe el título y el cuerpo del globo (líneas separadas por \n) en el idioma actual.
 * Devuelve 0 si la tecla no tiene ayuda. */
int help_key(const Key *k, int mode, int shifted, int rpn, char *title, size_t tsz, char *body, size_t bsz);

/* Lo mismo en una sola línea para la barra de estado: "Título — descripción". */
int help_key_status(const Key *k, int mode, int shifted, int rpn, char *out, size_t sz);

/* Descripción de una opción de menú, en el idioma actual, a partir de su texto en español con
 * o sin & o _, atajo (\tCtrl+E) ni "..." (también "Base %d", "%d bits"...). NULL si no tiene. */
const char *help_menu(const char *es_label);

/* Para las pruebas: cantidad de entradas y si a alguna le falta el texto en inglés (devuelve la
 * primera incompleta, o NULL). */
const char *help_check_catalog(void);

#endif
