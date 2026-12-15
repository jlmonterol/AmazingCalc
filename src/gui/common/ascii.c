/* ascii.c — tabla ASCII (ver ascii.h). */
#include "ascii.h"

#include <stdio.h>
#include <string.h>

static const char *const ABBR[32] = {
    "NUL", "SOH", "STX", "ETX", "EOT", "ENQ", "ACK", "BEL", "BS", "HT", "LF", "VT", "FF", "CR", "SO", "SI",
    "DLE", "DC1", "DC2", "DC3", "DC4", "NAK", "SYN", "ETB", "CAN", "EM", "SUB", "ESC", "FS", "GS", "RS", "US",
};

/* descripciones en español de los caracteres de control (0-31 y 127) */
static const char *const CONTROL[32] = {
    "nulo", "inicio de encabezado", "inicio de texto", "fin de texto", "fin de transmisión",
    "consulta", "acuse de recibo", "campana", "retroceso", "tabulador horizontal", "salto de línea",
    "tabulador vertical", "salto de página", "retorno de carro", "desplazamiento fuera",
    "desplazamiento dentro", "escape de enlace de datos", "control de dispositivo 1 (XON)",
    "control de dispositivo 2", "control de dispositivo 3 (XOFF)", "control de dispositivo 4",
    "acuse negativo", "espera síncrona", "fin de bloque de transmisión", "cancelar", "fin del medio",
    "sustituto", "escape", "separador de archivos", "separador de grupos", "separador de registros",
    "separador de unidades",
};

void ascii_code_text(int code, int base, char *out, size_t sz)
{
    static const char DIG[] = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ";
    if (base < 2 || base > 36) base = 10;
    char tmp[16];
    int n = 0;
    unsigned v = code < 0 ? 0u : (unsigned)code;
    do { tmp[n++] = DIG[v % (unsigned)base]; v /= (unsigned)base; } while (v && n < 15);
    size_t k = 0;
    while (n > 0 && k + 1 < sz) out[k++] = tmp[--n];
    if (sz) out[k] = 0;
}

const char *ascii_control_abbr(int code)
{
    if (code >= 0 && code < 32) return ABBR[code];
    if (code == 127) return "DEL";
    return NULL;
}

void ascii_char_text(int code, char *out, size_t sz)
{
    if (code >= 0 && code < 32) snprintf(out, sz, "^%c", (char)('@' + code));   /* secuencia de control */
    else if (code == 127) snprintf(out, sz, "^?");
    else if (code == 32) snprintf(out, sz, "␣");
    else snprintf(out, sz, "%c", (char)code);
}

const char *ascii_description(int code)
{
    if (code >= 0 && code < 32) return CONTROL[code];
    if (code == 127) return "borrar";
    if (code == 32) return "espacio";
    if (code >= '0' && code <= '9') return "dígito";
    if (code >= 'A' && code <= 'Z') return "letra mayúscula";
    if (code >= 'a' && code <= 'z') return "letra minúscula";
    return "signo";
}
