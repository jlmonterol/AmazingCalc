/* monedas.h — lo común de la conversión de monedas (Windows y Linux): la descarga de las tasas
 * (con la función de red de cada plataforma), las preferencias, la búsqueda y el formato.
 * La tabla y la conversión están en el motor (calc_currency_*). */
#ifndef AMAZINGCALC_MONEDAS_H
#define AMAZINGCALC_MONEDAS_H

#include <stddef.h>
#include "calc.h"

/* baja url (HTTPS) en *body (terminado en 0, liberar con free); 0 con el error en err.
 * Windows: WinHTTP (win32/red.c); Linux: libcurl (gtk/red.c). */
typedef int (*CurNetGet)(const char *url, char **body, size_t *len, char *err, size_t errsz);

/* resultado de una descarga (se hace en otro hilo y se aplica en el principal con cur_apply) */
typedef struct {
    char *usd;            /* respuesta de fawazahmed0 (NULL si falló) */
    char *trm;            /* respuesta de la TRM (NULL si falló: no es imprescindible) */
    char  source[40];     /* de dónde salieron las tasas */
    char  err[400];       /* motivo si no se pudo bajar nada */
    int   automatic;      /* 1 si fue la actualización diaria al abrir el programa */
} CurDownload;

void cur_download(CurNetGet get, CurDownload *d);   /* rellena d (no toca la calculadora) */
void cur_download_free(CurDownload *d);
/* aplica la descarga a la tabla de monedas; report: lo que pasó, en el idioma actual. 1 si se
 * actualizaron las tasas. Anota la fecha de hoy en las preferencias aunque falle. */
int  cur_apply(Calc *c, CurDownload *d, char *report, size_t sz);

/* preferencias (en la configuración: monedas_...=) */
typedef struct {
    int  auto_daily;          /* actualizar una vez al día al abrir AmazingCalc */
    char last[16];            /* última actualización intentada (AAAA-MM-DD) */
    char from[16], to[16];    /* monedas elegidas en la ventana */
    char amount[40];          /* cantidad escrita */
    char favs[400];           /* favoritas: códigos separados por comas */
} CurPrefs;
extern CurPrefs cur_prefs;
int  cur_config_line(const char *line);           /* 1 si la línea era de monedas */
void cur_config_write(char *buf, size_t sz);      /* añade las líneas al final de buf */
int  cur_due_today(void);                         /* 1 si toca la actualización diaria */
void cur_today(char *buf, size_t sz);             /* AAAA-MM-DD */

int  cur_is_fav(const char *code);
void cur_toggle_fav(const char *code);

/* filas de la tabla que coinciden con filter (código o nombre, sin distinguir mayúsculas ni
 * tildes; vacío: todas), primero las favoritas; devuelve cuántas puso en rows */
int  cur_list(Calc *c, const char *filter, int favs_only, int *rows, int max);
/* fila del código, o -1 */
int  cur_find(Calc *c, const char *code);

/* cantidad para mostrar: con hasta 2 decimales si es grande, con 6 cifras si es pequeña */
void cur_format(double v, char *buf, size_t sz);
/* número escrito con punto o coma decimal (y separadores de miles con espacio); 0 si no lo es */
int  cur_parse_amount(const char *s, double *out);
/* resumen de las tasas de dos monedas: "1 USD = 3476.11 COP · 1 COP = 0.000288 USD" y su fecha */
void cur_rate_text(Calc *c, const char *from, const char *to, char *buf, size_t sz);

#endif
