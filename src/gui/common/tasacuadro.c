/* tasacuadro.c — lo común del cuadro Tasa (ver tasacuadro.h). */
#include "tasacuadro.h"
#include "textos.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

const int FIN_FREQ[FIN_NFREQ] = { 1, 2, 3, 4, 6, 12, 24, 52, 360, 365, 0 };

const char *fin_freq_name(int i)
{
    static const char *const N[FIN_NFREQ] = {
        "Anual (1 al año)", "Semestral (2 al año)", "Cuatrimestral (3 al año)", "Trimestral (4 al año)",
        "Bimestral (6 al año)", "Mensual (12 al año)", "Quincenal (24 al año)", "Semanal (52 al año)",
        "Diaria (360 al año)", "Diaria (365 al año)", "Continua",
    };
    return i >= 0 && i < FIN_NFREQ ? N[i] : "";
}

int fin_freq_index(int value)
{
    for (int i = 0; i < FIN_NFREQ; i++) if (FIN_FREQ[i] == value) return i;
    return -1;
}

const char *fin_kind_name(int i)
{
    static const char *const N[] = { "Nominal anual", "Efectiva anual", "Por período de pago" };
    return i >= 0 && i < 3 ? N[i] : "";
}

const char *fin_advance_name(int i)
{
    return i ? "Anticipada (descuento)" : "Vencida (interés bancario)";
}

const char *fin_timing_name(int i)
{
    return i ? "Al inicio de cada período" : "Al final de cada período";
}

const char *fin_markup_base_name(int i)
{
    return i ? "sobre el precio de venta" : "sobre el costo";
}

int fin_parse_pct(const char *s, double *out)
{
    double v = 0, scale = 1;
    int sign = 1, digits = 0;
    while (*s == ' ') s++;
    if (!*s) { *out = 0; return 1; }
    if (*s == '-' || *s == '+') sign = *s++ == '-' ? -1 : 1;
    for (; *s >= '0' && *s <= '9'; s++, digits++) v = v * 10 + (*s - '0');
    if (*s == '.' || *s == ',') {
        for (s++; *s >= '0' && *s <= '9'; s++, digits++) { scale /= 10; v += (*s - '0') * scale; }
    }
    while (*s == ' ' || *s == '%') s++;
    if (!digits || *s) return 0;
    *out = sign * v;
    return 1;
}

void fin_format_pct(double v, char *buf, size_t sz)
{
    snprintf(buf, sz, "%.10g", v);
    for (char *p = buf; *p; p++) if (*p == ',') *p = '.';
}

/* nombre del período de pago: "mensual", "trimestral"... */
static const char *period_word(int ppy)
{
    switch (ppy) {
    case 1:   return "anual";
    case 2:   return "semestral";
    case 3:   return "cuatrimestral";
    case 4:   return "trimestral";
    case 6:   return "bimestral";
    case 12:  return "mensual";
    case 24:  return "quincenal";
    case 52:  return "semanal";
    case 360: case 365: return "diaria";
    default:  return "por período";
    }
}

/* porcentaje con hasta 6 cifras decimales, sin ceros de más */
static void pct(double v, char *buf, size_t sz)
{
    snprintf(buf, sz, "%.6f", v * 100);
    char *dot = strchr(buf, '.');
    if (!dot) dot = strchr(buf, ',');
    if (dot) {
        char *e = buf + strlen(buf) - 1;
        while (e > dot && *e == '0') *e-- = 0;
        if (e == dot) *e = 0;
        else *dot = '.';
    }
}

int fin_summary(const CalcFin *f, char *buf, size_t sz)
{
    double ip, ea, nom;
    const char *why;
    if (!calc_fin_rates(f, &ip, &ea, &nom, &why)) {
        snprintf(buf, sz, "%s", T(why));
        return 0;
    }
    char a[48], b[48], c[48];
    pct(ip, a, sizeof a);
    pct(ea, b, sizeof b);
    pct(nom, c, sizeof c);
    snprintf(buf, sz, T("Tasa por período de pago: %s %% %s\nEfectiva anual: %s %%\nNominal anual (capitalizable en el período de pago): %s %%"),
             a, T(period_word(f->ppy)), b, c);
    return 1;
}
