/* builtins.c — funciones y constantes integradas. */
#include "internal.h"

#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif
#ifndef M_E
#define M_E 2.71828182845904523536
#endif

/* ---------- ángulos ---------- */

static cnum full_turn(const Calc *c)
{
    return c->angle == ANG_DEG ? 360.0 : c->angle == ANG_GRAD ? 400.0 : 2 * M_PI;
}

/* convierte un ángulo de la unidad actual (DEG, RAD, GRAD) a radianes */
cnum angle_to_rad(const Calc *c, cnum x)
{
    return c->angle == ANG_RAD ? x : x * (2 * M_PI) / full_turn(c);
}

/* convierte radianes a la unidad de ángulo actual */
cnum rad_to_angle(const Calc *c, cnum x)
{
    return c->angle == ANG_RAD ? x : x * full_turn(c) / (2 * M_PI);
}

/* En grados y gradianes, los múltiplos exactos de un cuarto de vuelta dan
 * resultados exactos: sin(180) = 0 y no 1.2e-16. Devuelve el cuadrante 0..3 o -1. */
static int exact_quadrant(const Calc *c, cnum x)
{
    if (c->angle == ANG_RAD) return -1;
    cnum q = full_turn(c) / 4;
    cnum k = x / q;
    if (k != floor(k) || fabs(k) > 1e15) return -1;
    int r = (int)fmod(k, 4.0);
    return r < 0 ? r + 4 : r;
}

/* sin(x): seno; exacto (0, 1, -1) en múltiplos de 90° */
static cnum f_sin(Calc *c, const cnum *a, int n)
{
    (void)n;
    static const cnum tbl[4] = { 0, 1, 0, -1 };
    int q = exact_quadrant(c, a[0]);
    return q >= 0 ? tbl[q] : sin(angle_to_rad(c, a[0]));
}

/* cos(x): coseno; exacto en múltiplos de 90° */
static cnum f_cos(Calc *c, const cnum *a, int n)
{
    (void)n;
    static const cnum tbl[4] = { 1, 0, -1, 0 };
    int q = exact_quadrant(c, a[0]);
    return q >= 0 ? tbl[q] : cos(angle_to_rad(c, a[0]));
}

/* tan(x): tangente; 0 exacto en múltiplos de 180° y error en 90°, 270°... */
static cnum f_tan(Calc *c, const cnum *a, int n)
{
    (void)n;
    int q = exact_quadrant(c, a[0]);
    if (q == 0 || q == 2) return 0;
    if (q == 1 || q == 3) return calc_fail(c, TR("tangente no definida en ese ángulo"));
    return tan(angle_to_rad(c, a[0]));
}

/* asin(x): arco seno, en la unidad de ángulo actual */
static cnum f_asin(Calc *c, const cnum *a, int n)
{
    (void)n;
    if (a[0] < -1 || a[0] > 1) return calc_fail(c, TR("asin: el argumento debe estar entre -1 y 1"));
    return rad_to_angle(c, asin(a[0]));
}

/* acos(x): arco coseno, en la unidad de ángulo actual */
static cnum f_acos(Calc *c, const cnum *a, int n)
{
    (void)n;
    if (a[0] < -1 || a[0] > 1) return calc_fail(c, TR("acos: el argumento debe estar entre -1 y 1"));
    return rad_to_angle(c, acos(a[0]));
}

static cnum f_atan(Calc *c, const cnum *a, int n)  { (void)n; return rad_to_angle(c, atan(a[0])); }
static cnum f_atan2(Calc *c, const cnum *a, int n) { (void)n; return rad_to_angle(c, atan2(a[0], a[1])); }
static cnum f_todeg(Calc *c, const cnum *a, int n) { (void)c; (void)n; return a[0] * 180.0 / M_PI; }
static cnum f_torad(Calc *c, const cnum *a, int n) { (void)c; (void)n; return a[0] * M_PI / 180.0; }

/* dms(g [, m [, s]]): grados, minutos y segundos en la unidad de ángulo actual.
 * El signo de la primera parte vale para todo: dms(-12, 30) = -12.5°. */
static cnum sexagesimal(const cnum *a, int n)
{
    cnum v = fabs(a[0]) + (n > 1 ? a[1] / 60 : 0) + (n > 2 ? a[2] / 3600 : 0);
    return a[0] < 0 || signbit(a[0]) ? -v : v;
}

/* dms(g, m, s): grados, minutos y segundos convertidos a la unidad de ángulo actual */
static cnum f_dms(Calc *c, const cnum *a, int n)
{
    cnum d = sexagesimal(a, n);
    if (c->angle == ANG_DEG) return d;
    if (c->angle == ANG_GRAD) return d * 400.0 / 360.0;
    return d * M_PI / 180.0;
}

/* hms(h [, m [, s]]): tiempo en horas */
static cnum f_hms(Calc *c, const cnum *a, int n) { (void)c; return sexagesimal(a, n); }

/* ip(a, b, c, d): dirección IPv4 como entero de 32 bits */
static cnum f_ip(Calc *c, const cnum *a, int n)
{
    (void)n;
    cnum v = 0;
    for (int i = 0; i < 4; i++) {
        if (a[i] != floor(a[i]) || a[i] < 0 || a[i] > 255) return calc_fail(c, TR("ip: cada parte debe ser un entero de 0 a 255"));
        v = v * 256 + a[i];
    }
    return v;
}

/* ---------- hiperbólicas ---------- */

static cnum f_sinh(Calc *c, const cnum *a, int n)  { (void)c; (void)n; return sinh(a[0]); }
static cnum f_cosh(Calc *c, const cnum *a, int n)  { (void)c; (void)n; return cosh(a[0]); }
static cnum f_tanh(Calc *c, const cnum *a, int n)  { (void)c; (void)n; return tanh(a[0]); }
static cnum f_asinh(Calc *c, const cnum *a, int n) { (void)c; (void)n; return asinh(a[0]); }

/* acosh(x): arco coseno hiperbólico (x >= 1) */
static cnum f_acosh(Calc *c, const cnum *a, int n)
{
    (void)n;
    if (a[0] < 1) return calc_fail(c, TR("acosh: el argumento debe ser >= 1"));
    return acosh(a[0]);
}

/* atanh(x): arco tangente hiperbólica (-1 < x < 1) */
static cnum f_atanh(Calc *c, const cnum *a, int n)
{
    (void)n;
    if (a[0] <= -1 || a[0] >= 1) return calc_fail(c, TR("atanh: el argumento debe estar entre -1 y 1 (exclusivo)"));
    return atanh(a[0]);
}

/* ---------- potencias y logaritmos ---------- */

static cnum f_sqrt(Calc *c, const cnum *a, int n)
{
    (void)n;
    if (a[0] < 0) return calc_fail(c, TR("raíz cuadrada de un número negativo"));
    return sqrt(a[0]);
}

static cnum f_cbrt(Calc *c, const cnum *a, int n) { (void)c; (void)n; return cbrt(a[0]); }

static cnum f_root(Calc *c, const cnum *a, int n)    /* root(x, a) = raíz a-ésima de x */
{
    (void)n;
    cnum x = a[0], k = a[1];
    if (k == 0) return calc_fail(c, TR("root: el índice no puede ser cero"));
    if (x < 0) {
        if (k == floor(k) && fmod(fabs(k), 2.0) == 1.0) return -pow(-x, 1.0 / k);
        return calc_fail(c, TR("root: raíz par de un número negativo"));
    }
    return pow(x, 1.0 / k);
}

static cnum f_exp(Calc *c, const cnum *a, int n) { (void)c; (void)n; return exp(a[0]); }

/* ln(x): logaritmo natural */
static cnum f_ln(Calc *c, const cnum *a, int n)
{
    (void)n;
    if (a[0] <= 0) return calc_fail(c, TR("logaritmo de un número no positivo"));
    return log(a[0]);
}

static cnum f_log(Calc *c, const cnum *a, int n)    /* log(x) base 10, log(x, b) base b */
{
    if (a[0] <= 0) return calc_fail(c, TR("logaritmo de un número no positivo"));
    if (n == 1) return log10(a[0]);
    if (a[1] <= 0 || a[1] == 1) return calc_fail(c, TR("base de logaritmo inválida"));
    return log(a[0]) / log(a[1]);
}

/* log2(x): logaritmo en base 2 */
static cnum f_log2(Calc *c, const cnum *a, int n)
{
    (void)n;
    if (a[0] <= 0) return calc_fail(c, TR("logaritmo de un número no positivo"));
    return log2(a[0]);
}

/* ---------- redondeo y varios ---------- */

static cnum f_abs(Calc *c, const cnum *a, int n)   { (void)c; (void)n; return fabs(a[0]); }
static cnum f_floor(Calc *c, const cnum *a, int n) { (void)c; (void)n; return floor(a[0]); }
static cnum f_ceil(Calc *c, const cnum *a, int n)  { (void)c; (void)n; return ceil(a[0]); }
static cnum f_trunc(Calc *c, const cnum *a, int n) { (void)c; (void)n; return trunc(a[0]); }
static cnum f_frac(Calc *c, const cnum *a, int n)  { (void)c; (void)n; return a[0] - trunc(a[0]); }
static cnum f_sign(Calc *c, const cnum *a, int n)  { (void)c; (void)n; return (a[0] > 0) - (a[0] < 0); }

static cnum f_round(Calc *c, const cnum *a, int n)   /* round(x) o round(x, decimales) */
{
    if (n == 1) return round(a[0]);
    if (a[1] != floor(a[1]) || fabs(a[1]) > 15) return calc_fail(c, TR("round: decimales debe ser entero entre -15 y 15"));
    cnum p = pow(10, a[1]);
    return round(a[0] * p) / p;
}

/* mod(a, b): resto con el signo del divisor (como en matemáticas: mod(-1, 3) = 2) */
static cnum f_mod(Calc *c, const cnum *a, int n)
{
    (void)n;
    if (a[1] == 0) return calc_fail(c, TR("módulo entre cero"));
    cnum r = fmod(a[0], a[1]);
    if (r != 0 && ((r < 0) != (a[1] < 0))) r += a[1];
    return r;
}

/* hypot(a, b, ...): raíz de la suma de los cuadrados */
static cnum f_hypot(Calc *c, const cnum *a, int n)
{
    (void)c;
    cnum s = 0;
    for (int i = 0; i < n; i++) s = hypot(s, a[i]);
    return s;
}

/* ---------- estadística ----------
 * Sin argumentos, las funciones usan el registro de datos (dat agrega, clrdat borra);
 * con argumentos, usan los argumentos: avg() o avg(1, 2, 3). */

static int data_of(Calc *c, const cnum **a, int *n, const char *fn)
{
    if (*n == 0) { *a = c->stat; *n = c->nstat; }
    if (*n == 0) { calc_fail(c, TR("%s: no hay datos (agréguelos con dat(x))"), fn); return 0; }
    return 1;
}

/* dat(x, ...): agrega datos a la lista de estadística; devuelve cuántos hay */
static cnum f_dat(Calc *c, const cnum *a, int n)
{
    if (c->nstat + n > c->capstat) {
        int cap = c->capstat ? c->capstat : 32;
        while (cap < c->nstat + n) cap *= 2;
        cnum *ns = realloc(c->stat, (size_t)cap * sizeof *ns);
        if (!ns) return calc_fail(c, TR("memoria insuficiente"));
        c->stat = ns;
        c->capstat = cap;
    }
    for (int i = 0; i < n; i++) c->stat[c->nstat++] = a[i];
    return c->nstat;
}

static cnum f_clrdat(Calc *c, const cnum *a, int n) { (void)a; (void)n; c->nstat = 0; return 0; }

static cnum f_count(Calc *c, const cnum *a, int n) { (void)a; return n ? n : c->nstat; }

/* sum(...): suma de los argumentos o, sin argumentos, de los datos de estadística */
static cnum f_sum(Calc *c, const cnum *a, int n)
{
    if (n == 0) { a = c->stat; n = c->nstat; }
    cnum s = 0;
    for (int i = 0; i < n; i++) s += a[i];
    return s;
}

/* sumsq(...): suma de los cuadrados (de los argumentos o de los datos) */
static cnum f_sumsq(Calc *c, const cnum *a, int n)
{
    if (n == 0) { a = c->stat; n = c->nstat; }
    cnum s = 0;
    for (int i = 0; i < n; i++) s += a[i] * a[i];
    return s;
}

/* min(...): el menor (de los argumentos o de los datos) */
static cnum f_min(Calc *c, const cnum *a, int n)
{
    if (!data_of(c, &a, &n, "min")) return NAN;
    cnum m = a[0];
    for (int i = 1; i < n; i++) if (a[i] < m) m = a[i];
    return m;
}

/* max(...): el mayor (de los argumentos o de los datos) */
static cnum f_max(Calc *c, const cnum *a, int n)
{
    if (!data_of(c, &a, &n, "max")) return NAN;
    cnum m = a[0];
    for (int i = 1; i < n; i++) if (a[i] > m) m = a[i];
    return m;
}

/* media aritmética de n valores */
static cnum mean(const cnum *a, int n)
{
    cnum s = 0;
    for (int i = 0; i < n; i++) s += a[i];
    return s / n;
}

/* avg(...): media aritmética (de los argumentos o de los datos) */
static cnum f_avg(Calc *c, const cnum *a, int n)
{
    if (!data_of(c, &a, &n, "avg")) return NAN;
    return mean(a, n);
}

/* geomean(...): media geométrica (todos los valores deben ser positivos) */
static cnum f_geomean(Calc *c, const cnum *a, int n)
{
    if (!data_of(c, &a, &n, "geomean")) return NAN;
    cnum s = 0;
    for (int i = 0; i < n; i++) {
        if (a[i] <= 0) return calc_fail(c, TR("geomean: los datos deben ser positivos"));
        s += log(a[i]);
    }
    return exp(s / n);
}

/* suma de cuadrados de las desviaciones (en dos pasadas: más precisa) */
static cnum sq_dev(const cnum *a, int n)
{
    cnum m = mean(a, n), s = 0;
    for (int i = 0; i < n; i++) s += (a[i] - m) * (a[i] - m);
    return s;
}

/* varianza muestral (sample = 1, divide entre n-1) o poblacional (divide entre n) */
static cnum variance(Calc *c, const cnum *a, int n, int sample, const char *fn)
{
    if (!data_of(c, &a, &n, fn)) return NAN;
    if (sample && n < 2) return calc_fail(c, TR("%s: hacen falta al menos 2 datos"), fn);
    return sq_dev(a, n) / (sample ? n - 1 : n);
}

static cnum f_var(Calc *c, const cnum *a, int n)    { return variance(c, a, n, 1, "var"); }
static cnum f_varp(Calc *c, const cnum *a, int n)   { return variance(c, a, n, 0, "varp"); }
static cnum f_stdev(Calc *c, const cnum *a, int n)  { return sqrt(variance(c, a, n, 1, "stdev")); }
static cnum f_stdevp(Calc *c, const cnum *a, int n) { return sqrt(variance(c, a, n, 0, "stdevp")); }

/* comparación de números para qsort (orden ascendente) */
static int cmp_cnum(const void *x, const void *y)
{
    cnum a = *(const cnum *)x, b = *(const cnum *)y;
    return (a > b) - (a < b);
}

/* median(...): mediana (de los argumentos o de los datos) */
static cnum f_median(Calc *c, const cnum *a, int n)
{
    if (!data_of(c, &a, &n, "median")) return NAN;
    cnum *s = malloc((size_t)n * sizeof *s);
    if (!s) return calc_fail(c, TR("memoria insuficiente"));
    memcpy(s, a, (size_t)n * sizeof *s);
    qsort(s, (size_t)n, sizeof *s, cmp_cnum);
    cnum m = n % 2 ? s[n / 2] : (s[n / 2 - 1] + s[n / 2]) / 2;
    free(s);
    return m;
}

/* ---------- finanzas ----------
 * Como en las hojas de cálculo: tasa por período en tanto por uno (5 % mensual = 0.05),
 * el dinero que se paga es negativo y el que se recibe positivo, tipo 0 = pagos al final
 * del período, 1 = al principio. */

static int fin_type(Calc *c, const cnum *a, int n, int idx, cnum *t)
{
    *t = n > idx ? a[idx] : 0;
    if (*t != 0 && *t != 1) { calc_fail(c, TR("el tipo de pago debe ser 0 (al final) o 1 (al principio)")); return 0; }
    return 1;
}

/* pmt(tasa, n, va [, vf [, tipo]]): pago periódico */
static cnum f_pmt(Calc *c, const cnum *a, int n)
{
    cnum r = a[0], np = a[1], pv = a[2], fv = n > 3 ? a[3] : 0, t;
    if (!fin_type(c, a, n, 4, &t)) return NAN;
    if (np == 0) return calc_fail(c, TR("pmt: el número de períodos no puede ser 0"));
    if (r == 0) return -(pv + fv) / np;
    cnum g = pow(1 + r, np);
    return -(r * (fv + pv * g)) / ((1 + r * t) * (g - 1));
}

/* fv(tasa, n, pago [, va [, tipo]]): valor futuro */
static cnum f_fv(Calc *c, const cnum *a, int n)
{
    cnum r = a[0], np = a[1], pm = a[2], pv = n > 3 ? a[3] : 0, t;
    if (!fin_type(c, a, n, 4, &t)) return NAN;
    if (r == 0) return -(pv + pm * np);
    cnum g = pow(1 + r, np);
    return -(pv * g + pm * (1 + r * t) * (g - 1) / r);
}

/* pv(tasa, n, pago [, vf [, tipo]]): valor presente */
static cnum f_pv(Calc *c, const cnum *a, int n)
{
    cnum r = a[0], np = a[1], pm = a[2], fv = n > 3 ? a[3] : 0, t;
    if (!fin_type(c, a, n, 4, &t)) return NAN;
    if (r == 0) return -(fv + pm * np);
    cnum g = pow(1 + r, np);
    return -(fv + pm * (1 + r * t) * (g - 1) / r) / g;
}

/* nper(tasa, pago, va [, vf [, tipo]]): número de períodos */
static cnum f_nper(Calc *c, const cnum *a, int n)
{
    cnum r = a[0], pm = a[1], pv = a[2], fv = n > 3 ? a[3] : 0, t;
    if (!fin_type(c, a, n, 4, &t)) return NAN;
    if (r == 0) {
        if (pm == 0) return calc_fail(c, TR("nper: con tasa 0 el pago no puede ser 0"));
        return -(pv + fv) / pm;
    }
    cnum k = pm * (1 + r * t);
    cnum q = (k - fv * r) / (k + pv * r);
    if (q <= 0 || r <= -1) return calc_fail(c, TR("nper: con esos valores la deuda nunca se salda"));
    return log(q) / log(1 + r);
}

/* saldo al final con tasa r: 0 cuando r es la tasa buscada */
static cnum tvm_balance(cnum r, cnum np, cnum pm, cnum pv, cnum fv, cnum t)
{
    if (fabs(r) < 1e-12) return pv + pm * np + fv;
    cnum g = pow(1 + r, np);
    return pv * g + pm * (1 + r * t) * (g - 1) / r + fv;
}

/* rate(n, pago, va [, vf [, tipo [, estimación]]]): tasa por período (método de la secante) */
static cnum f_rate(Calc *c, const cnum *a, int n)
{
    cnum np = a[0], pm = a[1], pv = a[2], fv = n > 3 ? a[3] : 0, t;
    if (!fin_type(c, a, n, 4, &t)) return NAN;
    if (np <= 0) return calc_fail(c, TR("rate: el número de períodos debe ser positivo"));
    cnum r0 = n > 5 ? a[5] : 0.1, r1 = r0 * 1.1 + 1e-4;
    cnum f0 = tvm_balance(r0, np, pm, pv, fv, t), f1 = tvm_balance(r1, np, pm, pv, fv, t);
    for (int i = 0; i < 200; i++) {
        if (f1 == f0) break;
        cnum r2 = r1 - f1 * (r1 - r0) / (f1 - f0);
        if (r2 <= -1) r2 = (r1 - 1) / 2;   /* no bajar de -100 % */
        r0 = r1; f0 = f1;
        r1 = r2; f1 = tvm_balance(r1, np, pm, pv, fv, t);
        if (fabs(r1 - r0) < 1e-13 * (1 + fabs(r1))) {
            if (fabs(f1) > 1e-6 * (1 + fabs(pv) + fabs(fv) + fabs(pm) * np)) break;
            return r1;
        }
    }
    return calc_fail(c, TR("rate: no se encontró la tasa (pruebe otra estimación como 6.º argumento)"));
}
/* ---------- combinatoria ---------- */

static int nonneg_int(cnum x) { return x >= 0 && x == floor(x) && x < 1e9; }

/* fact(n): factorial de un entero de 0 a 170 */
static cnum f_fact(Calc *c, const cnum *a, int n)
{
    (void)n;
    if (!nonneg_int(a[0])) return calc_fail(c, TR("factorial sólo de enteros no negativos (use gamma)"));
    if (a[0] > 170) return calc_fail(c, TR("factorial demasiado grande"));
    cnum r = 1;
    for (int i = 2; i <= (int)a[0]; i++) r *= i;
    return r;
}

/* nPr(n, r): permutaciones de n elementos tomados de r en r */
static cnum f_npr(Calc *c, const cnum *a, int n)
{
    (void)n;
    if (!nonneg_int(a[0]) || !nonneg_int(a[1])) return calc_fail(c, TR("nPr requiere enteros no negativos"));
    if (a[1] > a[0]) return calc_fail(c, TR("nPr: r no puede ser mayor que n"));
    cnum r = 1;
    for (cnum i = a[0] - a[1] + 1; i <= a[0]; i++) r *= i;
    return r;
}

/* nCr(n, r): combinaciones de n elementos tomados de r en r */
static cnum f_ncr(Calc *c, const cnum *a, int n)
{
    (void)n;
    if (!nonneg_int(a[0]) || !nonneg_int(a[1])) return calc_fail(c, TR("nCr requiere enteros no negativos"));
    if (a[1] > a[0]) return calc_fail(c, TR("nCr: r no puede ser mayor que n"));
    cnum k = a[1] < a[0] - a[1] ? a[1] : a[0] - a[1];
    cnum r = 1;
    for (cnum i = 1; i <= k; i++) r = r * (a[0] - k + i) / i;
    return round(r);
}

/* gamma(x): función gamma (gamma(n) = (n-1)!) */
static cnum f_gamma(Calc *c, const cnum *a, int n)
{
    (void)n;
    if (a[0] <= 0 && a[0] == floor(a[0])) return calc_fail(c, TR("gamma no definida en enteros no positivos"));
    return tgamma(a[0]);
}

/* convierte x a entero de 64 bits; error si tiene decimales o es demasiado grande */
static int as_int64(Calc *c, cnum x, int64_t *out, const char *fn)
{
    if (x != floor(x) || fabs(x) >= 9.2e18) { calc_fail(c, TR("%s requiere números enteros"), fn); return 0; }
    *out = (int64_t)x;
    return 1;
}

/* gcd(a, b, ...): máximo común divisor */
static cnum f_gcd(Calc *c, const cnum *a, int n)
{
    int64_t x, y;
    if (!as_int64(c, a[0], &x, "gcd")) return NAN;
    if (x < 0) x = -x;
    for (int i = 1; i < n; i++) {
        if (!as_int64(c, a[i], &y, "gcd")) return NAN;
        if (y < 0) y = -y;
        while (y) { int64_t t = x % y; x = y; y = t; }
    }
    return (cnum)x;
}

/* lcm(a, b, ...): mínimo común múltiplo */
static cnum f_lcm(Calc *c, const cnum *a, int n)
{
    cnum l = fabs(a[0]);
    for (int i = 1; i < n; i++) {
        cnum pair[2] = { l, a[i] };
        cnum g = f_gcd(c, pair, 2);
        if (c->failed) return NAN;
        l = g == 0 ? 0 : fabs(l / g * a[i]);
    }
    return l;
}

/* xor(a, b): o exclusivo bit a bit */
static cnum f_xor(Calc *c, const cnum *a, int n)
{
    (void)n;
    int64_t x, y;
    if (!as_int64(c, a[0], &x, "xor") || !as_int64(c, a[1], &y, "xor")) return NAN;
    return (cnum)(x ^ y);
}

/* rand(): [0, 1)   rand(a, b): entero entre a y b */
static cnum f_rand(Calc *c, const cnum *a, int n)
{
    static uint64_t s = 0;
    if (s == 0) s = (uint64_t)time(NULL) * 0x9E3779B97F4A7C15ull | 1;
    s ^= s << 13; s ^= s >> 7; s ^= s << 17;
    cnum u = (cnum)(s >> 11) / 9007199254740992.0;
    if (n == 0) return u;
    if (n != 2 || a[0] != floor(a[0]) || a[1] != floor(a[1]) || a[1] < a[0])
        return calc_fail(c, TR("rand(a, b) requiere enteros a <= b"));
    return a[0] + floor(u * (a[1] - a[0] + 1));
}

/* ---------- tabla ---------- */

static const Builtin TABLE[] = {
    { "sin",   1, 1, f_sin },   { "cos",   1, 1, f_cos },   { "tan",   1, 1, f_tan },
    { "asin",  1, 1, f_asin },  { "acos",  1, 1, f_acos },  { "atan",  1, 1, f_atan },
    { "atan2", 2, 2, f_atan2 },
    { "sinh",  1, 1, f_sinh },  { "cosh",  1, 1, f_cosh },  { "tanh",  1, 1, f_tanh },
    { "asinh", 1, 1, f_asinh }, { "acosh", 1, 1, f_acosh }, { "atanh", 1, 1, f_atanh },
    { "todeg", 1, 1, f_todeg }, { "torad", 1, 1, f_torad },
    { "dms",   1, 3, f_dms },   { "hms",   1, 3, f_hms },   { "ip",    4, 4, f_ip },
    { "sqrt",  1, 1, f_sqrt },  { "cbrt",  1, 1, f_cbrt },  { "root",  2, 2, f_root },
    { "exp",   1, 1, f_exp },   { "ln",    1, 1, f_ln },    { "log",   1, 2, f_log },
    { "log2",  1, 1, f_log2 },
    { "abs",   1, 1, f_abs },   { "floor", 1, 1, f_floor }, { "ceil",  1, 1, f_ceil },
    { "round", 1, 2, f_round }, { "trunc", 1, 1, f_trunc }, { "frac",  1, 1, f_frac },
    { "sign",  1, 1, f_sign },  { "mod",   2, 2, f_mod },   { "hypot", 1, -1, f_hypot },
    { "min",   0, -1, f_min },  { "max",   0, -1, f_max },
    { "sum",   0, -1, f_sum },  { "avg",   0, -1, f_avg },
    { "dat",   1, -1, f_dat },  { "clrdat", 0, 0, f_clrdat }, { "count", 0, -1, f_count },
    { "sumsq", 0, -1, f_sumsq }, { "geomean", 0, -1, f_geomean }, { "median", 0, -1, f_median },
    { "var",   0, -1, f_var },  { "varp",  0, -1, f_varp }, { "stdev", 0, -1, f_stdev },
    { "stdevp", 0, -1, f_stdevp },
    { "pmt",   3, 5, f_pmt },   { "pv",    3, 5, f_pv },    { "fv",    3, 5, f_fv },
    { "nper",  3, 5, f_nper },  { "rate",  3, 6, f_rate },
    { "fact",  1, 1, f_fact },  { "nPr",   2, 2, f_npr },   { "nCr",   2, 2, f_ncr },
    { "gamma", 1, 1, f_gamma },
    { "gcd",   1, -1, f_gcd },  { "lcm",   1, -1, f_lcm },  { "xor",   2, 2, f_xor },
    { "rand",  0, 2, f_rand },
};

/* busca una función matemática por nombre en la tabla; NULL si no existe */
const Builtin *builtin_find(const char *name)
{
    for (size_t i = 0; i < sizeof TABLE / sizeof TABLE[0]; i++)
        if (strcmp(TABLE[i].name, name) == 0) return &TABLE[i];
    return NULL;
}

/* valor de una constante incorporada (pi, e); 0 si name no es una */
int builtin_const(const char *name, cnum *out)
{
    if (strcmp(name, "pi") == 0) { *out = M_PI; return 1; }
    if (strcmp(name, "e") == 0)  { *out = M_E;  return 1; }
    return 0;
}
