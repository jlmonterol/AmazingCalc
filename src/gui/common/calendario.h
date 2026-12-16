/* calendario.h — textos de la ventana Fechas, comunes a Windows y Linux.
 *
 * El cálculo está en el motor (calc_date_* en calc.h); aquí se arman los textos en el idioma
 * de la interfaz: nombres de meses y días, fechas largas y la diferencia en palabras. */
#ifndef AMAZINGCALC_CALENDARIO_H
#define AMAZINGCALC_CALENDARIO_H

#include <stddef.h>

#include "calc.h"

const char *cal_month_name(int m);     /* 1-12: "enero"... (traducido) */
const char *cal_weekday_name(int w);   /* 0 = lunes ... 6 = domingo (traducido) */

/* "martes, 15 de diciembre de 2026" (en inglés "Tuesday, December 15, 2026"); sin el día de la
 * semana si weekday es 0 */
void cal_long_date(int y, int m, int d, int weekday, char *out, size_t sz);

/* "3 meses, 3 semanas y 4 días" ("0 días" si son iguales) */
void cal_diff_text(const CalcDateDiff *r, char *out, size_t sz);
/* "117 días" o "117 días atrás"; y "16 semanas y 5 días · 2,808 horas" en extra */
void cal_total_text(const CalcDateDiff *r, char *out, size_t sz, char *extra, size_t extrasz);

/* diferencia que muestra la ventana: con include_end se cuenta también el último día */
void cal_diff(int y1, int m1, int d1, int y2, int m2, int d2, int include_end, CalcDateDiff *r);

#endif
