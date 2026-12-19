/* tasas.c — tasa de interés y porcentajes por omisión de las finanzas (cuadro Tasa).
 *
 * El cuadro guarda una tasa (nominal anual, efectiva anual o por período; vencida o anticipada),
 * su capitalización, los pagos por año, si los pagos son al inicio o al final, y tres
 * porcentajes: impuesto, margen y descuento. De ahí salen:
 *   tasa_periodo()   tasa efectiva por período de pago, en tanto por uno (la que piden pmt, pv...)
 *   tasa_efectiva()  tasa efectiva anual
 *   tasa_nominal()   tasa nominal anual capitalizable en el período de pago (tasa_periodo × pagos)
 *   con_impuesto(x), sin_impuesto(x), con_margen(x), sin_margen(x), con_descuento(x), sin_descuento(x)
 * y el tipo de pago por omisión de pmt, pv, fv, nper, rate, ipmt, ppmt, cumipmt y cumprinc.
 * Los nombres compuestos no chocan con variables del usuario como "tasa" o "descuento".
 *
 * Conversiones (i = tasa vencida, d = anticipada, m = capitalizaciones por año, p = pagos por año):
 *   anticipada → vencida:   i = d / (1 − d)            (por período)
 *   nominal j, m períodos:  i_m = j / m,  EA = (1 + i_m)^m − 1;  continua: EA = e^j − 1
 *   por período de pago:    i_p = (1 + EA)^(1/p) − 1
 */
#include "internal.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void calc_fin_default(CalcFin *f)
{
    memset(f, 0, sizeof *f);
    f->rate = 12;                  /* 12 % nominal anual, mes vencido: 1 % mensual */
    f->kind = FIN_RATE_NOMINAL;
    f->comp = 12;
    f->ppy = 12;
}

void calc_get_fin(const Calc *c, CalcFin *f) { *f = c->fin; }

/* tasa por período de capitalización (o de pago) de una tasa anticipada: d / (1 − d) */
static int advance_to_due(double d, double *i)
{
    if (!(d < 1)) return 0;   /* el 100 % anticipado no tiene tasa vencida */
    *i = d / (1 - d);
    return 1;
}

int calc_fin_rates(const CalcFin *f, double *period, double *eff_annual, double *nominal, const char **why)
{
    const char *dummy;
    if (!why) why = &dummy;
    *why = NULL;
    if (!isfinite(f->rate)) { *why = "la tasa no es un número"; return 0; }
    if (f->ppy < 1 || f->ppy > 366) { *why = "los pagos por año deben estar entre 1 y 366"; return 0; }
    double r = f->rate / 100, ea, ip;
    switch (f->kind) {
    case FIN_RATE_NOMINAL:
        if (f->comp == 0) {   /* capitalización continua */
            if (f->advance) { *why = "la capitalización continua no tiene tasa anticipada"; return 0; }
            ea = exp(r) - 1;
        } else {
            if (f->comp < 1 || f->comp > 366) { *why = "las capitalizaciones por año deben estar entre 1 y 366"; return 0; }
            double im = r / f->comp;
            if (f->advance && !advance_to_due(im, &im)) { *why = "la tasa anticipada por período debe ser menor que el 100 %"; return 0; }
            if (im <= -1) { *why = "la tasa por período debe ser mayor que -100 %"; return 0; }
            ea = pow(1 + im, f->comp) - 1;
        }
        break;
    case FIN_RATE_EFFECTIVE:
        ea = r;
        if (f->advance && !advance_to_due(r, &ea)) { *why = "la tasa anticipada debe ser menor que el 100 %"; return 0; }
        break;
    case FIN_RATE_PERIODIC:
        ip = r;
        if (f->advance && !advance_to_due(r, &ip)) { *why = "la tasa anticipada debe ser menor que el 100 %"; return 0; }
        if (ip <= -1) { *why = "la tasa por período debe ser mayor que -100 %"; return 0; }
        ea = pow(1 + ip, f->ppy) - 1;
        break;
    default:
        *why = "clase de tasa desconocida";
        return 0;
    }
    if (!isfinite(ea) || ea <= -1) { *why = "la tasa efectiva anual no es válida"; return 0; }
    ip = f->kind == FIN_RATE_PERIODIC && !f->advance ? r : pow(1 + ea, 1.0 / f->ppy) - 1;
    if (period) *period = ip;
    if (eff_annual) *eff_annual = ea;
    if (nominal) *nominal = ip * f->ppy;
    return 1;
}

int calc_set_fin(Calc *c, const CalcFin *f, char *err, size_t errsz)
{
    const char *why;
    if (!calc_fin_rates(f, NULL, NULL, NULL, &why)) {
        if (err && errsz) snprintf(err, errsz, "%s", TR(why));
        return 0;
    }
    if (!isfinite(f->tax) || f->tax <= -100 || !isfinite(f->markup) || !isfinite(f->discount) ||
        (f->markup_on_price && f->markup >= 100)) {
        if (err && errsz) snprintf(err, errsz, "%s", TR("revise el impuesto, el margen y el descuento"));
        return 0;
    }
    c->fin = *f;
    c->fin.advance = f->advance != 0;
    c->fin.pay_begin = f->pay_begin != 0;
    c->fin.markup_on_price = f->markup_on_price != 0;
    return 1;
}

/* ---------- configuración: líneas fin_...=valor (las guarda la interfaz con las demás) ---------- */

/* número con punto (o coma) decimal, sin depender del idioma del sistema */
static int parse_number(const char *s, double *out)
{
    double v = 0, scale = 1;
    int sign = 1, digits = 0;
    if (*s == '-' || *s == '+') sign = *s++ == '-' ? -1 : 1;
    for (; *s >= '0' && *s <= '9'; s++, digits++) v = v * 10 + (*s - '0');
    if (*s == '.' || *s == ',') {
        for (s++; *s >= '0' && *s <= '9'; s++, digits++) { scale /= 10; v += (*s - '0') * scale; }
    }
    if (!digits) return 0;
    if (*s == 'e' || *s == 'E') {
        int es = 1, e = 0;
        s++;
        if (*s == '-' || *s == '+') es = *s++ == '-' ? -1 : 1;
        if (*s < '0' || *s > '9') return 0;
        for (; *s >= '0' && *s <= '9'; s++) if (e < 400) e = e * 10 + (*s - '0');
        v *= pow(10, es * e);
    }
    while (*s == ' ' || *s == '\r') s++;
    if (*s) return 0;
    *out = sign * v;
    return 1;
}

static const struct { const char *key; int is_int; size_t off; } FIN_KEYS[] = {
    { "fin_tasa=",            0, offsetof(CalcFin, rate) },
    { "fin_clase=",           1, offsetof(CalcFin, kind) },
    { "fin_capitalizacion=",  1, offsetof(CalcFin, comp) },
    { "fin_pagos=",           1, offsetof(CalcFin, ppy) },
    { "fin_anticipada=",      1, offsetof(CalcFin, advance) },
    { "fin_inicio=",          1, offsetof(CalcFin, pay_begin) },
    { "fin_impuesto=",        0, offsetof(CalcFin, tax) },
    { "fin_margen=",          0, offsetof(CalcFin, markup) },
    { "fin_margen_precio=",   1, offsetof(CalcFin, markup_on_price) },
    { "fin_descuento=",       0, offsetof(CalcFin, discount) },
};

int calc_fin_config_line(Calc *c, const char *line)
{
    if (strncmp(line, "fin_", 4) != 0) return 0;
    for (size_t i = 0; i < sizeof FIN_KEYS / sizeof FIN_KEYS[0]; i++) {
        size_t n = strlen(FIN_KEYS[i].key);
        if (strncmp(line, FIN_KEYS[i].key, n) != 0) continue;
        double v;
        if (!parse_number(line + n, &v)) return 1;   /* clave conocida con un valor raro: se ignora */
        CalcFin f = c->fin;
        char *p = (char *)&f + FIN_KEYS[i].off;
        if (FIN_KEYS[i].is_int) {
            if (v != floor(v) || fabs(v) > 1000) return 1;
            *(int *)p = (int)v;
        } else {
            *(double *)p = v;
        }
        calc_set_fin(c, &f, NULL, 0);   /* sólo se acepta si deja una configuración válida */
        return 1;
    }
    return 1;   /* otra clave fin_ (de una versión futura): no es de nadie más */
}

void calc_fin_config_write(const Calc *c, char *buf, size_t sz)
{
    size_t n = strlen(buf);
    if (n >= sz) return;
    const CalcFin *f = &c->fin;
    snprintf(buf + n, sz - n,
             "fin_tasa=%.15g\nfin_clase=%d\nfin_capitalizacion=%d\nfin_pagos=%d\nfin_anticipada=%d\nfin_inicio=%d\n"
             "fin_impuesto=%.15g\nfin_margen=%.15g\nfin_margen_precio=%d\nfin_descuento=%.15g\n",
             f->rate, f->kind, f->comp, f->ppy, f->advance, f->pay_begin, f->tax, f->markup,
             f->markup_on_price, f->discount);
    /* el separador decimal de %g depende del idioma del sistema: se fuerza el punto */
    for (char *p = buf + n; *p; p++) if (*p == ',') *p = '.';
}

void calc_fin_load_settings(Calc *c)
{
    char *text = calc_settings_get(c);
    for (char *line = text; line && *line;) {
        char *e = line + strcspn(line, "\r\n"), end = *e;
        *e = 0;
        calc_fin_config_line(c, line);
        line = end ? e + 1 : e;
    }
    free(text);
}

/* ---------- funciones del lenguaje ---------- */

static cnum fin_rate_or_fail(Calc *c, int which)
{
    double r[3];
    const char *why;
    if (!calc_fin_rates(&c->fin, &r[0], &r[1], &r[2], &why))
        return calc_fail(c, TR("tasa del cuadro Tasa: %s"), TR(why));
    return r[which];
}

cnum fin_period_rate(Calc *c, const cnum *a, int n)    { (void)a; (void)n; return fin_rate_or_fail(c, 0); }
cnum fin_effective_rate(Calc *c, const cnum *a, int n) { (void)a; (void)n; return fin_rate_or_fail(c, 1); }
cnum fin_nominal_rate(Calc *c, const cnum *a, int n)   { (void)a; (void)n; return fin_rate_or_fail(c, 2); }

cnum fin_add_tax(Calc *c, const cnum *a, int n)    { (void)n; return a[0] * (1 + c->fin.tax / 100); }
cnum fin_remove_tax(Calc *c, const cnum *a, int n) { (void)n; return a[0] / (1 + c->fin.tax / 100); }

/* margen sobre el costo: precio = costo × (1 + m); sobre el precio de venta: precio = costo / (1 − m) */
cnum fin_add_markup(Calc *c, const cnum *a, int n)
{
    (void)n;
    double m = c->fin.markup / 100;
    if (!c->fin.markup_on_price) return a[0] * (1 + m);
    if (m >= 1) return calc_fail(c, TR("el margen sobre el precio debe ser menor que el 100 %"));
    return a[0] / (1 - m);
}

cnum fin_remove_markup(Calc *c, const cnum *a, int n)
{
    (void)n;
    double m = c->fin.markup / 100;
    if (c->fin.markup_on_price) return a[0] * (1 - m);
    if (m <= -1) return calc_fail(c, TR("el margen sobre el costo debe ser mayor que -100 %"));
    return a[0] / (1 + m);
}

cnum fin_add_discount(Calc *c, const cnum *a, int n) { (void)n; return a[0] * (1 - c->fin.discount / 100); }

cnum fin_remove_discount(Calc *c, const cnum *a, int n)
{
    (void)n;
    double d = c->fin.discount / 100;
    if (d >= 1) return calc_fail(c, TR("con un descuento del 100 % no se puede saber el precio original"));
    return a[0] / (1 - d);
}

/* tipo de pago por omisión (0 = al final, 1 = al principio) */
int fin_default_type(const Calc *c) { return c->fin.pay_begin; }
