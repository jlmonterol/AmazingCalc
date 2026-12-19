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
    *t = n > idx ? a[idx] : fin_default_type(c);   /* sin tipo: el del cuadro Tasa */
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
/* ---------- flujos de caja ----------
 * Los flujos f0, f1, ... son los de cada período (f0 es el del inicio, casi siempre la inversión,
 * negativa). Si sólo se da la tasa (o nada, en irr y payback), se usan los datos del registro de
 * estadística: dat(-1000, 300, 400, 500) y luego npv(0.1) o irr(). */

static int flows_of(Calc *c, const cnum **a, int *n, int skip, const char *fn)
{
    if (*n == skip) { *a = c->stat; *n = c->nstat; }
    else { *a += skip; *n -= skip; }
    if (*n == 0) { calc_fail(c, TR("%s: no hay flujos de caja (escríbalos como argumentos o agréguelos con dat(x))"), fn); return 0; }
    return 1;
}

/* valor presente de los flujos con el primero en el período first (0 o 1) */
static cnum flows_pv(cnum r, const cnum *f, int n, int first)
{
    cnum s = 0, d = 1 + r;
    for (int i = n - 1; i >= 0; i--) s = s / d + f[i];   /* Horner: f0 + f1/d + f2/d² ... */
    return first ? s / d : s;
}

/* npv(tasa [, f0, f1, ...]): valor presente neto, con f0 al inicio (sin descontar) */
static cnum f_npv(Calc *c, const cnum *a, int n)
{
    cnum r = a[0];
    if (r <= -1) return calc_fail(c, TR("%s: la tasa debe ser mayor que -1 (-100 %%)"), "npv");
    if (!flows_of(c, &a, &n, 1, "npv")) return NAN;
    return flows_pv(r, a, n, 0);
}

/* pvcf(tasa [, f1, f2, ...]): valor presente de un flujo de caja con el primer flujo al final del
 * período 1 (es la función VNA / NPV de las hojas de cálculo) */
static cnum f_pvcf(Calc *c, const cnum *a, int n)
{
    cnum r = a[0];
    if (r <= -1) return calc_fail(c, TR("%s: la tasa debe ser mayor que -1 (-100 %%)"), "pvcf");
    if (!flows_of(c, &a, &n, 1, "pvcf")) return NAN;
    return flows_pv(r, a, n, 1);
}

/* derivada del valor presente neto respecto de la tasa */
static cnum flows_dpv(cnum r, const cnum *f, int n)
{
    cnum s = 0;
    for (int i = 1; i < n; i++) s -= i * f[i] / pow(1 + r, i + 1);
    return s;
}

/* irr([f0, f1, ...]): tasa interna de retorno (la tasa con la que el valor presente neto es 0) */
static cnum f_irr(Calc *c, const cnum *a, int n)
{
    if (!flows_of(c, &a, &n, 0, "irr")) return NAN;
    int pos = 0, neg = 0;
    for (int i = 0; i < n; i++) { pos |= a[i] > 0; neg |= a[i] < 0; }
    if (!pos || !neg) return calc_fail(c, TR("irr: hace falta al menos un flujo positivo y uno negativo"));
    cnum scale = 0;
    for (int i = 0; i < n; i++) scale += fabs(a[i]);
    /* Newton desde 10 % */
    cnum r = 0.1;
    for (int it = 0; it < 100; it++) {
        cnum f = flows_pv(r, a, n, 0), d = flows_dpv(r, a, n);
        if (d == 0 || !isfinite(f) || !isfinite(d)) break;
        cnum r2 = r - f / d;
        if (r2 <= -1) r2 = (r - 1) / 2;
        if (fabs(r2 - r) < 1e-12 * (1 + fabs(r))) {
            if (fabs(flows_pv(r2, a, n, 0)) <= 1e-7 * scale) return r2;
            break;
        }
        r = r2;
    }
    /* si Newton no llega: buscar un cambio de signo del 0 hacia arriba y luego hacia abajo, y bisección */
    static const double UP[] = { 0, 0.05, 0.1, 0.2, 0.35, 0.5, 0.75, 1, 1.5, 2, 3, 5, 10, 20, 50, 100 };
    static const double DOWN[] = { 0, -0.05, -0.1, -0.2, -0.3, -0.5, -0.7, -0.9, -0.99, -0.999 };
    for (int side = 0; side < 2; side++) {
        const double *g = side ? DOWN : UP;
        size_t ng = side ? sizeof DOWN / sizeof DOWN[0] : sizeof UP / sizeof UP[0];
        for (size_t k = 0; k + 1 < ng; k++) {
            cnum lo = g[k], hi = g[k + 1];
            cnum flo = flows_pv(lo, a, n, 0), fhi = flows_pv(hi, a, n, 0);
            if (flo == 0) return lo;
            if ((flo < 0) == (fhi < 0)) continue;
            for (int it = 0; it < 200; it++) {
                cnum mid = (lo + hi) / 2, fm = flows_pv(mid, a, n, 0);
                if ((fm < 0) == (flo < 0)) { lo = mid; flo = fm; } else hi = mid;
            }
            return (lo + hi) / 2;
        }
    }
    return calc_fail(c, TR("irr: no se encontró la tasa (los flujos no cambian de signo como se espera)"));
}

/* mirr(tasa_financiamiento, tasa_reinversión [, f0, f1, ...]): tasa interna de retorno modificada */
static cnum f_mirr(Calc *c, const cnum *a, int n)
{
    cnum fr = a[0], rr = a[1];
    if (fr <= -1 || rr <= -1) return calc_fail(c, TR("%s: la tasa debe ser mayor que -1 (-100 %%)"), "mirr");
    if (!flows_of(c, &a, &n, 2, "mirr")) return NAN;
    if (n < 2) return calc_fail(c, TR("mirr: hacen falta al menos dos flujos"));
    cnum fvpos = 0, pvneg = 0;
    int last = n - 1;
    for (int i = 0; i < n; i++) {
        if (a[i] > 0) fvpos += a[i] * pow(1 + rr, last - i);
        else pvneg += a[i] / pow(1 + fr, i);
    }
    if (fvpos == 0 || pvneg == 0) return calc_fail(c, TR("irr: hace falta al menos un flujo positivo y uno negativo"));
    return pow(fvpos / -pvneg, 1.0 / last) - 1;
}

/* período en que el acumulado de los flujos llega a 0 (con interpolación dentro del período) */
static cnum payback_of(Calc *c, const cnum *f, int n, cnum r, const char *fn)
{
    cnum acc = 0;
    for (int i = 0; i < n; i++) {
        cnum v = f[i] / pow(1 + r, i), prev = acc;
        acc += v;
        if (i > 0 && prev < 0 && acc >= 0) return (i - 1) + (-prev) / v;
        if (i == 0 && acc >= 0) return 0;
    }
    return calc_fail(c, TR("%s: la inversión no se recupera con esos flujos"), fn);
}

/* payback([f0, f1, ...]): período de recuperación de la inversión */
static cnum f_payback(Calc *c, const cnum *a, int n)
{
    if (!flows_of(c, &a, &n, 0, "payback")) return NAN;
    return payback_of(c, a, n, 0, "payback");
}

/* dpayback(tasa [, f0, f1, ...]): período de recuperación con los flujos descontados */
static cnum f_dpayback(Calc *c, const cnum *a, int n)
{
    cnum r = a[0];
    if (r <= -1) return calc_fail(c, TR("%s: la tasa debe ser mayor que -1 (-100 %%)"), "dpayback");
    if (!flows_of(c, &a, &n, 1, "dpayback")) return NAN;
    return payback_of(c, a, n, r, "dpayback");
}

/* ---------- depreciación ----------
 * costo, valor residual (de salvamento), vida útil en períodos y el período que se calcula. */

static int dep_check(Calc *c, cnum cost, cnum salvage, cnum life, const char *fn)
{
    if (life <= 0) { calc_fail(c, TR("%s: la vida útil debe ser positiva"), fn); return 0; }
    if (cost < 0 || salvage < 0) { calc_fail(c, TR("%s: el costo y el valor residual no pueden ser negativos"), fn); return 0; }
    return 1;
}

static int dep_period(Calc *c, cnum per, cnum max, const char *fn)
{
    if (per < 1 || per > max || per != floor(per)) {
        calc_fail(c, TR("%s: el período debe ser un entero de 1 a %g"), fn, (double)max);
        return 0;
    }
    return 1;
}

/* sln(costo, residual, vida): depreciación en línea recta, igual en cada período */
static cnum f_sln(Calc *c, const cnum *a, int n)
{
    (void)n;
    if (!dep_check(c, a[0], a[1], a[2], "sln")) return NAN;
    return (a[0] - a[1]) / a[2];
}

/* syd(costo, residual, vida, período): suma de los dígitos de los años */
static cnum f_syd(Calc *c, const cnum *a, int n)
{
    (void)n;
    cnum cost = a[0], salvage = a[1], life = a[2], per = a[3];
    if (!dep_check(c, cost, salvage, life, "syd") || !dep_period(c, per, ceil(life), "syd")) return NAN;
    return (cost - salvage) * (life - per + 1) * 2 / (life * (life + 1));
}

/* ddb(costo, residual, vida, período [, factor]): saldo doblemente decreciente (factor 2) o con
 * otro factor; nunca deja el valor en libros por debajo del residual */
static cnum f_ddb(Calc *c, const cnum *a, int n)
{
    cnum cost = a[0], salvage = a[1], life = a[2], per = a[3], factor = n > 4 ? a[4] : 2;
    if (!dep_check(c, cost, salvage, life, "ddb") || !dep_period(c, per, ceil(life), "ddb")) return NAN;
    if (factor <= 0) return calc_fail(c, TR("ddb: el factor debe ser positivo"));
    cnum book = cost, dep = 0;
    for (int i = 1; i <= (int)per; i++) {
        dep = book * factor / life;
        if (dep > book - salvage) dep = book - salvage;
        if (dep < 0) dep = 0;
        book -= dep;
    }
    return dep;
}

/* db(costo, residual, vida, período [, meses]): saldo fijo decreciente (como DB de las hojas de
 * cálculo; meses = los del primer año, 12 si se omite) */
static cnum f_db(Calc *c, const cnum *a, int n)
{
    cnum cost = a[0], salvage = a[1], life = a[2], per = a[3], months = n > 4 ? a[4] : 12;
    if (!dep_check(c, cost, salvage, life, "db")) return NAN;
    if (months < 1 || months > 12) return calc_fail(c, TR("db: los meses del primer año van de 1 a 12"));
    if (!dep_period(c, per, ceil(life) + (months < 12), "db")) return NAN;
    if (cost == 0) return 0;
    cnum rate = round((1 - pow(salvage / cost, 1 / life)) * 1000) / 1000, total = 0, dep = 0;
    for (int i = 1; i <= (int)per; i++) {
        if (i == 1) dep = cost * rate * months / 12;
        else if (i == (int)ceil(life) + 1) dep = (cost - total) * rate * (12 - months) / 12;
        else dep = (cost - total) * rate;
        total += dep;
    }
    return dep;
}

/* ---------- préstamos: interés y capital de cada cuota, tasas ---------- */

/* ipmt(tasa, período, n, va [, vf [, tipo]]): parte de la cuota del período que es interés */
static cnum ipmt_of(Calc *c, cnum r, cnum per, cnum np, cnum pv, cnum fv, cnum t, const char *fn)
{
    if (per < 1 || per > np) return calc_fail(c, TR("%s: el período debe estar entre 1 y n"), fn);
    cnum args[5] = { r, np, pv, fv, t };
    cnum pm = f_pmt(c, args, 5);
    if (t == 1 && per == 1) return 0;   /* el primer pago, al principio, no tiene interés */
    cnum b[5] = { r, t == 1 ? per - 2 : per - 1, pm, pv, t };
    cnum bal = f_fv(c, b, 5);           /* lo que se debe antes del pago (con el signo de fv) */
    return t == 1 ? (bal - pm) * r : bal * r;
}

static cnum f_ipmt(Calc *c, const cnum *a, int n)
{
    cnum t;
    if (!fin_type(c, a, n, 5, &t)) return NAN;
    return ipmt_of(c, a[0], a[1], a[2], a[3], n > 4 ? a[4] : 0, t, "ipmt");
}

/* ppmt(tasa, período, n, va [, vf [, tipo]]): parte de la cuota del período que es capital */
static cnum f_ppmt(Calc *c, const cnum *a, int n)
{
    cnum t, fv = n > 4 ? a[4] : 0;
    if (!fin_type(c, a, n, 5, &t)) return NAN;
    cnum args[5] = { a[0], a[2], a[3], fv, t };
    return f_pmt(c, args, 5) - ipmt_of(c, a[0], a[1], a[2], a[3], fv, t, "ppmt");
}

/* suma de ipmt (o ppmt) entre dos períodos */
static cnum cum_of(Calc *c, const cnum *a, int n, int principal, const char *fn)
{
    cnum r = a[0], np = a[1], pv = a[2], from = a[3], to = a[4], t;
    if (!fin_type(c, a, n, 5, &t)) return NAN;
    if (from < 1 || to < from || to > np || from != floor(from) || to != floor(to))
        return calc_fail(c, TR("%s: los períodos deben ser enteros con 1 ≤ inicio ≤ fin ≤ n"), fn);
    cnum args[5] = { r, np, pv, 0, t };
    cnum pm = f_pmt(c, args, 5), s = 0;
    for (cnum p = from; p <= to; p++) {
        cnum i = ipmt_of(c, r, p, np, pv, 0, t, fn);
        s += principal ? pm - i : i;
    }
    return s;
}

/* cumipmt(tasa, n, va, inicio, fin [, tipo]): interés pagado entre dos períodos */
static cnum f_cumipmt(Calc *c, const cnum *a, int n) { return cum_of(c, a, n, 0, "cumipmt"); }

/* cumprinc(tasa, n, va, inicio, fin [, tipo]): capital pagado entre dos períodos */
static cnum f_cumprinc(Calc *c, const cnum *a, int n) { return cum_of(c, a, n, 1, "cumprinc"); }

/* effect(tasa_nominal, períodos_por_año): tasa efectiva anual */
static cnum f_effect(Calc *c, const cnum *a, int n)
{
    (void)n;
    if (a[1] < 1) return calc_fail(c, TR("%s: los períodos por año deben ser 1 o más"), "effect");
    cnum m = floor(a[1]);
    return pow(1 + a[0] / m, m) - 1;
}

/* nominal(tasa_efectiva, períodos_por_año): tasa nominal anual */
static cnum f_nominal(Calc *c, const cnum *a, int n)
{
    (void)n;
    if (a[1] < 1) return calc_fail(c, TR("%s: los períodos por año deben ser 1 o más"), "nominal");
    cnum m = floor(a[1]);
    return m * (pow(1 + a[0], 1 / m) - 1);
}

/* rri(n, va, vf): tasa de crecimiento por período equivalente */
static cnum f_rri(Calc *c, const cnum *a, int n)
{
    (void)n;
    if (a[0] <= 0) return calc_fail(c, TR("rate: el número de períodos debe ser positivo"));
    if (a[1] == 0 || a[2] / a[1] < 0) return calc_fail(c, TR("%s: el valor presente y el futuro deben tener el mismo signo (y no ser 0)"), "rri");
    return pow(a[2] / a[1], 1 / a[0]) - 1;
}

/* pduration(tasa, va, vf): períodos para que va llegue a vf con esa tasa */
static cnum f_pduration(Calc *c, const cnum *a, int n)
{
    (void)n;
    if (a[0] <= 0) return calc_fail(c, TR("pduration: la tasa debe ser positiva"));
    if (a[1] == 0 || a[2] / a[1] <= 0) return calc_fail(c, TR("%s: el valor presente y el futuro deben tener el mismo signo (y no ser 0)"), "pduration");
    return log(a[2] / a[1]) / log(1 + a[0]);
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
    { "npv",   1, -1, f_npv },  { "pvcf",  1, -1, f_pvcf }, { "irr",   0, -1, f_irr },
    { "mirr",  2, -1, f_mirr }, { "payback", 0, -1, f_payback }, { "dpayback", 1, -1, f_dpayback },
    { "sln",   3, 3, f_sln },   { "sld",   3, 3, f_sln },   { "syd",   4, 4, f_syd },
    { "ddb",   4, 5, f_ddb },   { "db",    4, 5, f_db },
    { "ipmt",  4, 6, f_ipmt },  { "ppmt",  4, 6, f_ppmt },  { "cumipmt", 5, 6, f_cumipmt },
    { "cumprinc", 5, 6, f_cumprinc }, { "effect", 2, 2, f_effect }, { "nominal", 2, 2, f_nominal },
    { "rri",   3, 3, f_rri },   { "pduration", 3, 3, f_pduration },
    /* cuadro Tasa (tasas.c): nombre en español y en inglés */
    { "tasa_periodo", 0, 0, fin_period_rate },      { "period_rate", 0, 0, fin_period_rate },
    { "tasa_efectiva", 0, 0, fin_effective_rate },  { "effective_rate", 0, 0, fin_effective_rate },
    { "tasa_nominal", 0, 0, fin_nominal_rate },     { "nominal_rate", 0, 0, fin_nominal_rate },
    { "con_impuesto", 1, 1, fin_add_tax },          { "add_tax", 1, 1, fin_add_tax },
    { "sin_impuesto", 1, 1, fin_remove_tax },       { "remove_tax", 1, 1, fin_remove_tax },
    { "con_margen", 1, 1, fin_add_markup },         { "add_markup", 1, 1, fin_add_markup },
    { "sin_margen", 1, 1, fin_remove_markup },      { "remove_markup", 1, 1, fin_remove_markup },
    { "con_descuento", 1, 1, fin_add_discount },    { "add_discount", 1, 1, fin_add_discount },
    { "sin_descuento", 1, 1, fin_remove_discount }, { "remove_discount", 1, 1, fin_remove_discount },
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
