/* format.c — representación de números en pantalla. */
#include "internal.h"

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* "1.5e+05" -> "1.5e5", "2e-07" -> "2e-7" */
static void tidy_exponent(char *s)
{
    char *e = strchr(s, 'e');
    if (!e) return;
    char *p = e + 1;
    int neg = 0;
    if (*p == '+' || *p == '-') { neg = *p == '-'; p++; }
    while (*p == '0' && p[1]) p++;
    char tmp[16];
    snprintf(tmp, sizeof tmp, "%s%s", neg ? "-" : "", p);
    strcpy(e + 1, tmp);
}

/* Entero en base 2..36. En modo entero (word_bits) los negativos se escriben en
 * complemento a dos: -1 en 16 bits es FFFF. */
static int format_base(const Calc *c, cnum v, int base, char *buf, size_t sz)
{
    if (v != floor(v) || v >= 18446744073709551616.0 || v < -9223372036854775808.0) return 0;
    static const char DIG[] = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ";
    uint64_t u;
    int neg = 0;
    if (v >= 0) {
        u = (uint64_t)v;
    } else {
        int64_t x = (int64_t)v;
        if (c->word_bits) {
            u = (uint64_t)x;
            if (c->word_bits < 64) u &= ((uint64_t)1 << c->word_bits) - 1;
        } else {
            u = (uint64_t)0 - (uint64_t)x;
            neg = 1;
        }
    }
    char tmp[72];
    int n = 0;
    do { tmp[n++] = DIG[u % (uint64_t)base]; u /= (uint64_t)base; } while (u);
    if (neg) tmp[n++] = '-';
    if ((size_t)n + 1 > sz) return 0;
    for (int i = 0; i < n; i++) buf[i] = tmp[n - 1 - i];
    buf[n] = '\0';
    return 1;
}

/* notación de ingeniería: exponente múltiplo de 3 y digits cifras significativas */
static void format_eng(cnum v, int digits, char *buf, size_t sz)
{
    if (digits > 17) digits = 17;
    if (v == 0) { snprintf(buf, sz, "%.*f", digits > 1 ? digits - 1 : 0, 0.0); return; }
    if (digits < 1) digits = 1;
    int e = (int)floor(log10(fabs(v)));
    int e3 = (int)floor(e / 3.0) * 3;
    cnum m = v / pow(10, e3);
    int dec = digits - 1 - (e - e3);
    if (dec < 0) dec = 0;
    char mant[64];
    snprintf(mant, sizeof mant, "%.*f", dec, m);
    /* el redondeo puede llevar la mantisa a 1000 */
    if (fabs(atof(mant)) >= 1000) {
        e3 += 3;
        m = v / pow(10, e3);
        dec = digits - 1;
        snprintf(mant, sizeof mant, "%.*f", dec, m);
    }
    if (e3 == 0) snprintf(buf, sz, "%s", mant);
    else snprintf(buf, sz, "%se%d", mant, e3);
}

/* ---------- modos de presentación ---------- */

/* quita los ceros finales de "15.50" -> "15.5", "15.00" -> "15" */
static void trim_zeros(char *s)
{
    char *dot = strchr(s, '.');
    if (!dot) return;
    char *e = s + strlen(s) - 1;
    while (e > dot && *e == '0') *e-- = '\0';
    if (e == dot) *e = '\0';
}

/* a:b:c en base 60 con centésimas en la última parte; sep1/sep2/sep3 van detrás de cada parte */
static int format_sexagesimal(cnum v, const char *sep1, const char *sep2, const char *sep3, int pad,
                              char *buf, size_t sz)
{
    if (fabs(v) >= 1e12) return 0;
    uint64_t total = (uint64_t)llround(fabs(v) * 360000.0);   /* centésimas de segundo */
    uint64_t a = total / 360000, b = total / 6000 % 60, cs = total % 6000;
    char sec[24];
    snprintf(sec, sizeof sec, "%.2f", (double)cs / 100.0);
    trim_zeros(sec);
    const char *sign = v < 0 && total ? "-" : "";
    if (pad) snprintf(buf, sz, "%s%llu%s%02llu%s%s%s%s", sign, (unsigned long long)a, sep1, (unsigned long long)b,
                      sep2, cs < 1000 ? "0" : "", sec, sep3);
    else snprintf(buf, sz, "%s%llu%s%llu%s%s%s", sign, (unsigned long long)a, sep1, (unsigned long long)b, sep2, sec, sep3);
    return 1;
}

/* ángulo en grados, minutos y segundos (convierte desde la unidad de ángulo actual) */
static int format_dms(const Calc *c, cnum v, char *buf, size_t sz)
{
    cnum deg = c->angle == ANG_DEG ? v : c->angle == ANG_GRAD ? v * 0.9 : v * 180.0 / 3.14159265358979323846;
    return format_sexagesimal(deg, "\xC2\xB0", "'", "\"", 0, buf, sz);
}

/* pulgadas -> 5' 7 1/2"  (redondeado a 1/16 de pulgada) */
static int format_ftin(cnum v, char *buf, size_t sz)
{
    if (fabs(v) >= 1e14) return 0;
    uint64_t t = (uint64_t)llround(fabs(v) * 16.0);
    uint64_t ft = t / 192, rem = t % 192, in = rem / 16, num = rem % 16, den = 16;
    while (num && num % 2 == 0) { num /= 2; den /= 2; }
    const char *sign = v < 0 && t ? "-" : "";
    char inch[48];
    if (num && in) snprintf(inch, sizeof inch, "%llu %llu/%llu\"", (unsigned long long)in, (unsigned long long)num, (unsigned long long)den);
    else if (num) snprintf(inch, sizeof inch, "%llu/%llu\"", (unsigned long long)num, (unsigned long long)den);
    else snprintf(inch, sizeof inch, "%llu\"", (unsigned long long)in);
    if (ft) snprintf(buf, sz, "%s%llu' %s", sign, (unsigned long long)ft, inch);
    else snprintf(buf, sz, "%s%s", sign, inch);
    return 1;
}

/* número entero 1-3999 en números romanos; 0 si no se puede */
int roman_to_text(cnum v, char *buf, size_t sz)
{
    static const int VAL[] = { 1000, 900, 500, 400, 100, 90, 50, 40, 10, 9, 5, 4, 1 };
    static const char *const SYM[] = { "M", "CM", "D", "CD", "C", "XC", "L", "XL", "X", "IX", "V", "IV", "I" };
    if (v != floor(v) || v < 1 || v > 3999 || sz < 16) return 0;
    int n = (int)v;
    buf[0] = '\0';
    for (int i = 0; i < 13; i++)
        while (n >= VAL[i]) { strcat(buf, SYM[i]); n -= VAL[i]; }
    return 1;
}

/* Lee un número romano en forma correcta (XIV, MCMXCIV; no IIII ni IC). */
int roman_parse(const char *s, cnum *out)
{
    static const char LET[] = "IVXLCDM";
    if (!*s || strlen(s) > 15) return 0;
    for (const char *p = s; *p; p++)
        if (!strchr(LET, *p)) return 0;
    int total = 0;
    for (const char *p = s; *p; p++) {
        static const int VAL[] = { 1, 5, 10, 50, 100, 500, 1000 };
        int a = VAL[strchr(LET, p[0]) - LET];
        int b = p[1] ? VAL[strchr(LET, p[1]) - LET] : 0;
        total += a < b ? -a : a;
    }
    char back[16];
    /* sólo se aceptan las formas canónicas: así "IC" o "VV" no pasan por números */
    if (!roman_to_text(total, back, sizeof back) || strcmp(back, s) != 0) return 0;
    *out = total;
    return 1;
}

/* Fracción p/q más cercana con q <= max_den (fracciones continuas). Devuelve 0 si ninguna
 * representa v con precisión de casi todos sus dígitos (pi no es 355/113). */
static int format_frac(const Calc *c, cnum v, char *buf, size_t sz)
{
    if (fabs(v) >= 1e15) return 0;
    cnum x = fabs(v);
    if (x == floor(x)) { snprintf(buf, sz, "%.0f", v); return 1; }
    /* convergentes h/k */
    cnum h0 = 1, h1 = floor(x), k0 = 0, k1 = 1, r = x - floor(x);
    int found = 0;
    for (int i = 0; i < 64 && r > 1e-15; i++) {
        r = 1 / r;
        cnum a = floor(r);
        r -= a;
        cnum h2 = a * h1 + h0, k2 = a * k1 + k0;
        if (k2 > c->frac_maxden) break;
        h0 = h1; h1 = h2; k0 = k1; k1 = k2;
        if (fabs(x - h1 / k1) <= 1e-9 * (x > 1 ? x : 1)) { found = 1; break; }
    }
    if (!found || k1 < 2) return 0;
    const char *sign = v < 0 ? "-" : "";
    cnum whole = floor(h1 / k1), num = h1 - whole * k1;
    if (c->frac_mixed && whole > 0) snprintf(buf, sz, "%s%.0f %.0f/%.0f", sign, whole, num, k1);
    else snprintf(buf, sz, "%s%.0f/%.0f", sign, h1, k1);
    return 1;
}
/* entero de 32 bits como dirección IP a.b.c.d; 0 si no cabe */
static int format_ip(cnum v, char *buf, size_t sz)
{
    if (v != floor(v) || v < 0 || v > 4294967295.0) return 0;
    uint32_t u = (uint32_t)v;
    snprintf(buf, sz, "%u.%u.%u.%u", u >> 24, (u >> 16) & 255, (u >> 8) & 255, u & 255);
    return 1;
}

/* escribe v según el modo de presentación actual (base, fracción, ángulo, romanos...); 0 si no es representable */
int calc_format(const Calc *c, cnum v, char *buf, size_t sz)
{
    if (sz == 0) return 0;
    if (isnan(v) || isinf(v)) { snprintf(buf, sz, "Error"); return 0; }
    if (v == 0) v = 0;   /* evita mostrar "-0" */

    if (c->base != 10) return format_base(c, v, c->base, buf, sz);

    switch (c->disp) {   /* si el valor no cabe en el modo (romanos > 3999...), se muestra normal */
    case DISP_DMS:   if (format_dms(c, v, buf, sz)) return 1; break;
    case DISP_HMS:   if (format_sexagesimal(v, ":", ":", "", 1, buf, sz)) return 1; break;
    case DISP_FTIN:  if (format_ftin(v, buf, sz)) return 1; break;
    case DISP_ROMAN: if (roman_to_text(v, buf, sz)) return 1; break;
    case DISP_IP:    if (format_ip(v, buf, sz)) return 1; break;
    case DISP_FRAC:  if (format_frac(c, v, buf, sz)) return 1; break;
    default: break;
    }
    return format_decimal(c, v, buf, sz);
}

/* escribe v en decimal con el formato y los dígitos elegidos (Normal, Fijo, Científico, Ingeniería) */
int format_decimal(const Calc *c, cnum v, char *buf, size_t sz)
{
    if (sz == 0) return 0;
    if (isnan(v) || isinf(v)) { snprintf(buf, sz, "Error"); return 0; }
    if (v == 0) v = 0;
    int d = c->digits;
    switch (c->fmt) {
    case FMT_FIX:
        if (fabs(v) >= 1e15) {
            snprintf(buf, sz, "%.*e", d, v);
            tidy_exponent(buf);
        } else {
            snprintf(buf, sz, "%.*f", d, v);
            if (strspn(buf, "-0.") == strlen(buf) && buf[0] == '-') memmove(buf, buf + 1, strlen(buf));
        }
        return 1;
    case FMT_SCI:
        snprintf(buf, sz, "%.*e", d > 0 ? d - 1 : 0, v);
        tidy_exponent(buf);
        return 1;
    case FMT_ENG:
        format_eng(v, d, buf, sz);
        return 1;
    case FMT_NORMAL:
    default:
        snprintf(buf, sz, "%.*g", d > 0 ? d : 12, v);
        tidy_exponent(buf);
        return 1;
    }
}
