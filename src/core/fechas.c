/* fechas.c — fechas del calendario gregoriano: diferencias, sumas y día de la semana.
 *
 * Las fechas se pasan a un número de día (días desde el 1 de enero de 1970) con aritmética
 * entera, sin las funciones de hora del sistema: así no influyen la zona horaria, el horario de
 * verano ni el límite del año 2038. Sirve para los años 1 a 9999 (calendario gregoriano
 * proléptico). Las usan la ventana Fechas y las funciones del lenguaje (dias_entre...). */
#include "internal.h"

#include <ctype.h>
#include <string.h>
#include <time.h>

int calc_date_leap(int y) { return (y % 4 == 0 && y % 100 != 0) || y % 400 == 0; }

int calc_date_month_days(int y, int m)
{
    static const int D[12] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
    if (m < 1 || m > 12) return 0;
    return m == 2 && calc_date_leap(y) ? 29 : D[m - 1];
}

int calc_date_valid(int y, int m, int d)
{
    return y >= CALC_DATE_MIN_YEAR && y <= CALC_DATE_MAX_YEAR && m >= 1 && m <= 12 && d >= 1 &&
           d <= calc_date_month_days(y, m);
}

/* días desde el 1/1/1970 (algoritmo days_from_civil de H. Hinnant) */
long calc_date_to_days(int y, int m, int d)
{
    y -= m <= 2;
    long era = (y >= 0 ? y : y - 399) / 400;
    long yoe = y - era * 400;
    long doy = (153L * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    long doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + doe - 719468;
}

void calc_date_from_days(long z, int *y, int *m, int *d)
{
    z += 719468;
    long era = (z >= 0 ? z : z - 146096) / 146097;
    long doe = z - era * 146097;
    long yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    long doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    long mp = (5 * doy + 2) / 153;
    *d = (int)(doy - (153 * mp + 2) / 5 + 1);
    *m = (int)(mp < 10 ? mp + 3 : mp - 9);
    *y = (int)(yoe + era * 400 + (*m <= 2));
}

/* 0 = lunes ... 6 = domingo (el 1/1/1970 fue jueves) */
int calc_date_weekday(int y, int m, int d)
{
    long z = calc_date_to_days(y, m, d);
    long w = (z + 3) % 7;
    return (int)(w < 0 ? w + 7 : w);
}

void calc_date_today(int *y, int *m, int *d)
{
    time_t t = time(NULL);
    struct tm *lt = localtime(&t);
    if (!lt) { *y = 2000; *m = *d = 1; return; }
    *y = lt->tm_year + 1900;
    *m = lt->tm_mon + 1;
    *d = lt->tm_mday;
}

/* suma meses; si el mes de llegada no tiene ese día, queda en su último día (31 ene + 1 = 28 feb) */
static void add_months(int y, int m, int d, long months, int *ry, int *rm, int *rd)
{
    long t = (long)y * 12 + (m - 1) + months;
    *ry = (int)(t >= 0 ? t / 12 : (t - 11) / 12);
    *rm = (int)(t - (long)*ry * 12) + 1;
    int last = calc_date_month_days(*ry, *rm);
    *rd = d > last ? last : d;
}

int calc_date_add(int y, int m, int d, long n, CalcDateUnit u, int *ry, int *rm, int *rd)
{
    if (!calc_date_valid(y, m, d)) return 0;
    if (u == CALC_DATE_MONTHS || u == CALC_DATE_YEARS) {
        if (n > 120000 || n < -120000) return 0;
        add_months(y, m, d, u == CALC_DATE_YEARS ? n * 12 : n, ry, rm, rd);
    } else {
        if (n > 4000000 || n < -4000000) return 0;
        calc_date_from_days(calc_date_to_days(y, m, d) + (u == CALC_DATE_WEEKS ? n * 7 : n), ry, rm, rd);
    }
    return calc_date_valid(*ry, *rm, *rd);
}

/* diferencia de 'desde' a 'hasta': años, meses, semanas y días completos, y el total de días.
 * Un mes cuenta cuando se llega al mismo día del mes (o al último, si ese mes es más corto). */
void calc_date_diff(int y1, int m1, int d1, int y2, int m2, int d2, CalcDateDiff *r)
{
    memset(r, 0, sizeof *r);
    long a = calc_date_to_days(y1, m1, d1), b = calc_date_to_days(y2, m2, d2);
    r->sign = b < a ? -1 : 1;
    if (b < a) {   /* se cuenta siempre de la fecha menor a la mayor */
        int t;
        long tl = a; a = b; b = tl;
        t = y1; y1 = y2; y2 = t;
        t = m1; m1 = m2; m2 = t;
        t = d1; d1 = d2; d2 = t;
    }
    r->total = b - a;
    long months = (long)(y2 - y1) * 12 + (m2 - m1);
    int ty, tm, td;
    add_months(y1, m1, d1, months, &ty, &tm, &td);
    if (months > 0 && calc_date_to_days(ty, tm, td) > b) add_months(y1, m1, d1, --months, &ty, &tm, &td);
    if (months < 0) { months = 0; ty = y1; tm = m1; td = d1; }
    long rest = b - calc_date_to_days(ty, tm, td);
    r->years = (int)(months / 12);
    r->months = (int)(months % 12);
    r->weeks = (int)(rest / 7);
    r->days = (int)(rest % 7);
}

/* lee "2026-08-20", "20/08/2026", "20-08-2026" o "20.08.2026" (día primero), y "hoy" o "today" */
int calc_date_parse(const char *s, int *y, int *m, int *d)
{
    while (isspace((unsigned char)*s)) s++;
    size_t n = strlen(s);
    while (n && isspace((unsigned char)s[n - 1])) n--;
    if ((n == 3 && !strncmp(s, "hoy", 3)) || (n == 5 && !strncmp(s, "today", 5))) {
        calc_date_today(y, m, d);
        return 1;
    }
    long v[3];
    char sep[2] = { 0, 0 };
    int len[3];
    const char *p = s, *end = s + n;
    for (int i = 0; i < 3; i++) {
        if (p >= end || !isdigit((unsigned char)*p)) return 0;
        v[i] = 0;
        len[i] = 0;
        while (p < end && isdigit((unsigned char)*p)) {
            if (++len[i] > 4) return 0;
            v[i] = v[i] * 10 + (*p++ - '0');
        }
        if (i < 2) {
            if (p >= end || !strchr("-/.", *p)) return 0;
            sep[i] = *p++;
        }
    }
    if (p != end || sep[0] != sep[1]) return 0;
    if (len[0] == 4) { *y = (int)v[0]; *m = (int)v[1]; *d = (int)v[2]; }   /* año-mes-día */
    else if (len[2] == 4) { *d = (int)v[0]; *m = (int)v[1]; *y = (int)v[2]; }   /* día/mes/año */
    else return 0;
    return calc_date_valid(*y, *m, *d);
}

/* ---------- funciones del lenguaje ---------- */

static const char *const DATE_FNS[][2] = {
    { "dias_entre", "days_between" }, { "sumar_dias", "add_days" }, { "sumar_meses", "add_months" },
    { "dia_semana", "weekday" },      { "hoy", "today" },
};

static int date_fn(const char *name)
{
    for (size_t i = 0; i < sizeof DATE_FNS / sizeof DATE_FNS[0]; i++)
        if (!strcmp(name, DATE_FNS[i][0]) || !strcmp(name, DATE_FNS[i][1])) return (int)i;
    return -1;
}

int date_is_builtin(const char *name) { return date_fn(name) >= 0; }

static int arg_date(Calc *c, const char *fn, Value v, int *y, int *m, int *d)
{
    if (v.k == V_STR && calc_date_parse(v.s->data, y, m, d)) return 1;
    if (v.k == V_STR)
        calc_fail(c, TR("%s: \"%s\" no es una fecha válida (use \"2026-08-20\" o \"20/08/2026\")"), fn, v.s->data);
    else
        calc_fail(c, TR("%s: la fecha va entre comillas, p. ej. \"2026-08-20\""), fn);
    return 0;
}

static Value date_text(Calc *c, int y, int m, int d)
{
    char buf[16];
    snprintf(buf, sizeof buf, "%04d-%02d-%02d", y, m, d);
    Str *s = str_new(buf, strlen(buf));
    if (!s) { calc_fail(c, TR("memoria insuficiente")); return v_none(); }
    Value v = { V_STR, 0, s, 0, NULL };
    return v;
}

/* dias_entre(desde, hasta), sumar_dias(fecha, n), sumar_meses(fecha, n), dia_semana(fecha), hoy() */
Value date_call(Calc *c, const char *name, const Value *a, int n)
{
    int k = date_fn(name);
    static const int NARGS[] = { 2, 2, 2, 1, 0 };
    if (n != NARGS[k]) { calc_fail(c, TR("%s espera %d argumento(s)"), name, NARGS[k]); return v_none(); }
    int y, m, d, y2, m2, d2;
    if (k == 4) {
        calc_date_today(&y, &m, &d);
        return date_text(c, y, m, d);
    }
    if (!arg_date(c, name, a[0], &y, &m, &d)) return v_none();
    switch (k) {
    case 0:
        if (!arg_date(c, name, a[1], &y2, &m2, &d2)) return v_none();
        return v_num((cnum)(calc_date_to_days(y2, m2, d2) - calc_date_to_days(y, m, d)));
    case 1: case 2: {
        if (a[1].k != V_NUM || a[1].n != (long)a[1].n) { calc_fail(c, TR("%s: la cantidad debe ser un número entero"), name); return v_none(); }
        if (!calc_date_add(y, m, d, (long)a[1].n, k == 1 ? CALC_DATE_DAYS : CALC_DATE_MONTHS, &y2, &m2, &d2)) {
            calc_fail(c, TR("%s: la fecha resultante está fuera de los años 1 a 9999"), name);
            return v_none();
        }
        return date_text(c, y2, m2, d2);
    }
    default:   /* dia_semana: 1 = lunes ... 7 = domingo (ISO 8601) */
        return v_num((cnum)(calc_date_weekday(y, m, d) + 1));
    }
}
