/* tasacuadro.h — lo común del cuadro Tasa de las finanzas (Windows y Linux): las listas de
 * frecuencias y opciones, la lectura de los porcentajes y el resumen de las tasas equivalentes.
 * La configuración y las conversiones están en el motor (src/core/tasas.c). */
#ifndef AMAZINGCALC_TASACUADRO_H
#define AMAZINGCALC_TASACUADRO_H

#include <stddef.h>
#include "calc.h"

/* frecuencias de las listas Capitalización y Pagos por año (veces por año; 0 = continua, sólo
 * en Capitalización, la última de la lista) */
#define FIN_NFREQ 11
extern const int FIN_FREQ[FIN_NFREQ];
const char *fin_freq_name(int i);        /* "Mensual (12 al año)"..., en español para T() */
int         fin_freq_index(int value);   /* posición en FIN_FREQ; -1 si no está */

/* textos de las listas, en español para T() */
const char *fin_kind_name(int i);        /* FinRateKind: nominal anual, efectiva anual, por período */
const char *fin_advance_name(int i);     /* 0 vencida, 1 anticipada */
const char *fin_timing_name(int i);      /* 0 al final, 1 al inicio */
const char *fin_markup_base_name(int i); /* 0 sobre el costo, 1 sobre el precio de venta */

/* porcentaje escrito por el usuario (con punto o coma decimal; vacío = 0); 0 si no es un número */
int  fin_parse_pct(const char *s, double *out);
/* número para un campo del cuadro: sin ceros de más, con punto decimal */
void fin_format_pct(double v, char *buf, size_t sz);

/* resumen en el idioma actual: tasa por período de pago, efectiva anual y nominal anual; si la
 * configuración no es válida, el motivo. Devuelve 1 si es válida. */
int  fin_summary(const CalcFin *f, char *buf, size_t sz);

#endif
