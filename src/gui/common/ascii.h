/* ascii.h — datos de la tabla ASCII de los modos enteros (comunes a Windows y Linux).
 * La tabla tiene los códigos 0 a 127; cada uno se muestra en la base del modo y al elegirlo se
 * escribe ese valor en la calculadora. */
#ifndef AMAZINGCALC_ASCII_H
#define AMAZINGCALC_ASCII_H

#include <stddef.h>

#define ASCII_COUNT 128

/* código en la base dada (2 a 36), con letras mayúsculas: 65 -> "41" en base 16 */
void        ascii_code_text(int code, int base, char *out, size_t sz);
/* lo que se ve en la columna del carácter: "A", "espacio", "^C" (control)... (UTF-8) */
void        ascii_char_text(int code, char *out, size_t sz);
/* nombre: "Mayúscula A", o para los de control su sigla y descripción en español ("ETX  fin
 * de texto"); pasa por T() en la interfaz */
const char *ascii_description(int code);
/* sigla de un carácter de control ("NUL", "DEL"), o NULL si es imprimible */
const char *ascii_control_abbr(int code);

#endif
