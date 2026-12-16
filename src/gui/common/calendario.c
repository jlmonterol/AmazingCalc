/* calendario.c — textos de la ventana Fechas (ver calendario.h). */
#include "calendario.h"

#include <stdio.h>
#include <string.h>

#include "textos.h"

static const char *const MONTHS[12] = {
    "enero", "febrero", "marzo", "abril", "mayo", "junio",
    "julio", "agosto", "septiembre", "octubre", "noviembre", "diciembre",
};
static const char *const WEEKDAYS[7] = { "lunes", "martes", "miércoles", "jueves", "viernes", "sábado", "domingo" };

const char *cal_month_name(int m) { return m >= 1 && m <= 12 ? T(MONTHS[m - 1]) : ""; }
const char *cal_weekday_name(int w) { return w >= 0 && w <= 6 ? T(WEEKDAYS[w]) : ""; }

void cal_long_date(int y, int m, int d, int weekday, char *out, size_t sz)
{
    char date[96];
    if (calc_get_language() == CALC_LANG_EN) {
        char month[32];
        snprintf(month, sizeof month, "%s", cal_month_name(m));
        snprintf(date, sizeof date, "%s %d, %d", month, d, y);
    } else {
        snprintf(date, sizeof date, "%d de %s de %d", d, cal_month_name(m), y);
    }
    if (weekday) snprintf(out, sz, "%s, %s", cal_weekday_name(calc_date_weekday(y, m, d)), date);
    else snprintf(out, sz, "%s", date);
}

/* "3 meses" o "1 mes" */
static void part(char *out, size_t sz, long n, const char *one, const char *many)
{
    char num[32];
    if (n >= 1000) snprintf(num, sizeof num, "%ld,%03ld", n / 1000, n % 1000);
    else snprintf(num, sizeof num, "%ld", n);
    snprintf(out, sz, "%s %s", num, T(n == 1 ? one : many));
}

/* une las partes: "a, b y c" ("a, b and c") */
static void join(char parts[][48], int n, char *out, size_t sz)
{
    out[0] = '\0';
    size_t len = 0;
    for (int i = 0; i < n && len < sz; i++) {
        const char *sep = i == 0 ? "" : i == n - 1 ? T(" y ") : ", ";
        len += (size_t)snprintf(out + len, sz - len, "%s%s", sep, parts[i]);
    }
}

void cal_diff_text(const CalcDateDiff *r, char *out, size_t sz)
{
    char parts[4][48];
    int n = 0;
    if (r->years) part(parts[n++], 48, r->years, "año", "años");
    if (r->months) part(parts[n++], 48, r->months, "mes", "meses");
    if (r->weeks) part(parts[n++], 48, r->weeks, "semana", "semanas");
    if (r->days || n == 0) part(parts[n++], 48, r->days, "día", "días");
    join(parts, n, out, sz);
}

void cal_total_text(const CalcDateDiff *r, char *out, size_t sz, char *extra, size_t extrasz)
{
    char days[48];
    part(days, sizeof days, r->total, "día", "días");
    if (r->sign < 0 && r->total) snprintf(out, sz, T("%s atrás"), days);
    else snprintf(out, sz, "%s", days);

    char parts[2][48], weeks[120], hours[48];
    int n = 0;
    if (r->total / 7) part(parts[n++], 48, r->total / 7, "semana", "semanas");
    if (r->total % 7 || n == 0) part(parts[n++], 48, r->total % 7, "día", "días");
    join(parts, n, weeks, sizeof weeks);
    part(hours, sizeof hours, r->total * 24, "hora", "horas");
    snprintf(extra, extrasz, "%s · %s", weeks, hours);
}

void cal_diff(int y1, int m1, int d1, int y2, int m2, int d2, int include_end, CalcDateDiff *r)
{
    if (include_end) {   /* el último día cuenta: se corre un día la fecha más lejana */
        long a = calc_date_to_days(y1, m1, d1), b = calc_date_to_days(y2, m2, d2);
        calc_date_from_days(b >= a ? b + 1 : b - 1, &y2, &m2, &d2);
    }
    calc_date_diff(y1, m1, d1, y2, m2, d2, r);
}
