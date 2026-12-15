/* textos.h — traducciones de la interfaz (comunes a Windows y Linux).
 *
 * Las interfaces escriben sus textos en español y los pasan por T() (o TW() en Windows, que
 * además los convierte a UTF-16). La tabla con las traducciones al inglés está en textos.c; la
 * de los mensajes del motor, en src/core/textos_en.c. */
#ifndef AMAZINGCALC_TEXTOS_H
#define AMAZINGCALC_TEXTOS_H

#include "calc.h"

/* texto de la interfaz en el idioma elegido */
#define T(s) calc_tr(s)

/* registra la tabla de traducciones de la interfaz; se llama una vez al empezar */
void textos_registrar(void);

#endif
