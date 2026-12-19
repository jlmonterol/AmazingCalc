/* monedas.c — lo común de la conversión de monedas (ver monedas.h). */
#include "monedas.h"
#include "textos.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

/* fawazahmed0/exchange-api: tasas diarias gratuitas (más de 200 monedas por base); la segunda
 * dirección es la réplica que el autor recomienda si la primera falla */
static const char *const USD_URLS[] = {
    "https://cdn.jsdelivr.net/npm/@fawazahmed0/currency-api@latest/v1/currencies/usd.json",
    "https://latest.currency-api.pages.dev/v1/currencies/usd.json",
};
/* TRM oficial de Colombia (Superintendencia Financiera, en datos.gov.co): las dos últimas */
static const char TRM_URL[] = "https://www.datos.gov.co/resource/32sa-8pi3.json?$limit=3&$order=vigenciadesde%20DESC";

CurPrefs cur_prefs = { 0, "", "USD", "COP", "1", "USD,EUR,COP" };

void cur_download(CurNetGet get, CurDownload *d)
{
    char err[300] = "";
    size_t len;
    for (size_t i = 0; i < sizeof USD_URLS / sizeof USD_URLS[0] && !d->usd; i++) {
        if (get(USD_URLS[i], &d->usd, &len, err, sizeof err)) {
            snprintf(d->source, sizeof d->source, "%s", "fawazahmed0");
        } else {
            free(d->usd);
            d->usd = NULL;
        }
    }
    if (!d->usd) {
        snprintf(d->err, sizeof d->err, "%s", err);
        return;
    }
    if (!get(TRM_URL, &d->trm, &len, err, sizeof err)) {
        free(d->trm);
        d->trm = NULL;
    }
}

void cur_download_free(CurDownload *d)
{
    free(d->usd);
    free(d->trm);
    d->usd = d->trm = NULL;
}

void cur_today(char *buf, size_t sz)
{
    time_t now = time(NULL);
    struct tm *tm = localtime(&now);
    if (tm) strftime(buf, sz, "%Y-%m-%d", tm);
    else snprintf(buf, sz, "%s", "");
}

int cur_apply(Calc *c, CurDownload *d, char *report, size_t sz)
{
    cur_today(cur_prefs.last, sizeof cur_prefs.last);
    if (!d->usd) {
        snprintf(report, sz, T("No se pudieron bajar las tasas (¿hay conexión a internet?): %s"), d->err);
        return 0;
    }
    char rep[400];
    int n = calc_currency_update(c, d->usd, d->trm, d->source, rep, sizeof rep);
    if (n < 0) {
        snprintf(report, sz, T("No se pudieron actualizar las tasas: %s"), rep);
        return 0;
    }
    snprintf(report, sz, T("Tasas actualizadas: %s."), rep);
    return 1;
}

/* ---------- preferencias ---------- */

static int key_value(const char *line, const char *key, const char **value)
{
    size_t n = strlen(key);
    if (strncmp(line, key, n) || line[n] != '=') return 0;
    *value = line + n + 1;
    return 1;
}

/* copia el valor sin el fin de línea */
static void copy_value(char *dst, size_t sz, const char *v)
{
    size_t n = strcspn(v, "\r\n");
    if (n >= sz) n = sz - 1;
    memcpy(dst, v, n);
    dst[n] = 0;
}

int cur_config_line(const char *line)
{
    const char *v;
    if (key_value(line, "monedas_auto", &v)) { cur_prefs.auto_daily = atoi(v) != 0; return 1; }
    if (key_value(line, "monedas_ultima", &v)) { copy_value(cur_prefs.last, sizeof cur_prefs.last, v); return 1; }
    if (key_value(line, "monedas_desde", &v)) { copy_value(cur_prefs.from, sizeof cur_prefs.from, v); return 1; }
    if (key_value(line, "monedas_hacia", &v)) { copy_value(cur_prefs.to, sizeof cur_prefs.to, v); return 1; }
    if (key_value(line, "monedas_cantidad", &v)) { copy_value(cur_prefs.amount, sizeof cur_prefs.amount, v); return 1; }
    if (key_value(line, "monedas_favoritas", &v)) { copy_value(cur_prefs.favs, sizeof cur_prefs.favs, v); return 1; }
    return !strncmp(line, "monedas_", 8);
}

void cur_config_write(char *buf, size_t sz)
{
    size_t n = strlen(buf);
    if (n < sz)
        snprintf(buf + n, sz - n,
                 "monedas_auto=%d\nmonedas_ultima=%s\nmonedas_desde=%s\nmonedas_hacia=%s\nmonedas_cantidad=%s\nmonedas_favoritas=%s\n",
                 cur_prefs.auto_daily, cur_prefs.last, cur_prefs.from, cur_prefs.to, cur_prefs.amount, cur_prefs.favs);
}

int cur_due_today(void)
{
    char today[16];
    cur_today(today, sizeof today);
    return cur_prefs.auto_daily && strcmp(cur_prefs.last, today) != 0;
}

/* ---------- favoritas ---------- */

static int same_code(const char *a, const char *b, size_t blen)
{
    size_t i = 0;
    for (; i < blen && a[i]; i++) {
        char x = a[i], y = b[i];
        if (x >= 'a' && x <= 'z') x = (char)(x - 32);
        if (y >= 'a' && y <= 'z') y = (char)(y - 32);
        if (x != y) return 0;
    }
    return i == blen && !a[i];
}

int cur_is_fav(const char *code)
{
    const char *p = cur_prefs.favs;
    while (*p) {
        size_t n = strcspn(p, ",");
        if (n && same_code(code, p, n)) return 1;
        p += n;
        if (*p == ',') p++;
    }
    return 0;
}

void cur_toggle_fav(const char *code)
{
    if (!code[0] || strchr(code, ',')) return;
    char out[sizeof cur_prefs.favs] = "";
    int had = 0;
    const char *p = cur_prefs.favs;
    while (*p) {
        size_t n = strcspn(p, ",");
        if (n && same_code(code, p, n)) had = 1;
        else if (n && strlen(out) + n + 2 < sizeof out) {
            if (out[0]) strcat(out, ",");
            strncat(out, p, n);
        }
        p += n;
        if (*p == ',') p++;
    }
    if (!had && strlen(out) + strlen(code) + 2 < sizeof out) {
        if (out[0]) strcat(out, ",");
        strcat(out, code);
    }
    snprintf(cur_prefs.favs, sizeof cur_prefs.favs, "%s", out);
}

/* ---------- búsqueda ---------- */

/* texto en minúsculas y sin tildes (sólo las letras del español y el portugués) */
static void fold(const char *s, char *out, size_t sz)
{
    static const struct { const char *from; char to; } MAP[] = {
        { "á", 'a' }, { "à", 'a' }, { "â", 'a' }, { "ã", 'a' }, { "ä", 'a' }, { "Á", 'a' },
        { "é", 'e' }, { "è", 'e' }, { "ê", 'e' }, { "É", 'e' }, { "í", 'i' }, { "Í", 'i' },
        { "ó", 'o' }, { "ô", 'o' }, { "õ", 'o' }, { "ö", 'o' }, { "Ó", 'o' }, { "ú", 'u' },
        { "ü", 'u' }, { "Ú", 'u' }, { "ñ", 'n' }, { "Ñ", 'n' }, { "ç", 'c' },
    };
    size_t n = 0;
    while (*s && n + 1 < sz) {
        int done = 0;
        for (size_t i = 0; i < sizeof MAP / sizeof MAP[0] && !done; i++) {
            size_t l = strlen(MAP[i].from);
            if (!strncmp(s, MAP[i].from, l)) { out[n++] = MAP[i].to; s += l; done = 1; }
        }
        if (done) continue;
        char ch = *s++;
        out[n++] = ch >= 'A' && ch <= 'Z' ? (char)(ch + 32) : ch;
    }
    out[n] = 0;
}

int cur_list(Calc *c, const char *filter, int favs_only, int *rows, int max)
{
    char f[96], name[160], code[32];
    fold(filter ? filter : "", f, sizeof f);
    char *start = f;
    while (*start == ' ') start++;
    size_t fl = strlen(start);
    while (fl && start[fl - 1] == ' ') start[--fl] = 0;
    int total = calc_currency_count(c), n = 0;
    for (int pass = 0; pass < 2; pass++) {   /* primero las favoritas */
        for (int i = 0; i < total && n < max; i++) {
            CalcCurrency cc;
            if (!calc_currency_info(c, i, &cc)) continue;
            int fav = cur_is_fav(cc.code);
            if (fav != !pass || (favs_only && !fav)) continue;
            if (fl) {
                fold(cc.name, name, sizeof name);
                fold(cc.code, code, sizeof code);
                if (!strstr(name, start) && !strstr(code, start)) continue;
            }
            rows[n++] = i;
        }
    }
    return n;
}

int cur_find(Calc *c, const char *code)
{
    int total = calc_currency_count(c);
    for (int i = 0; i < total; i++) {
        CalcCurrency cc;
        if (calc_currency_info(c, i, &cc) && same_code(cc.code, code, strlen(code))) return i;
    }
    return -1;
}

/* ---------- números ---------- */

void cur_format(double v, char *buf, size_t sz)
{
    double a = fabs(v);
    if (a >= 1e15 || (a > 0 && a < 1e-9)) snprintf(buf, sz, "%.6g", v);
    else if (a >= 1) snprintf(buf, sz, "%.2f", v);
    else snprintf(buf, sz, "%.6g", v);
    for (char *p = buf; *p; p++) if (*p == ',') *p = '.';   /* locale: siempre punto */
}

int cur_parse_amount(const char *s, double *out)
{
    char buf[64];
    size_t n = 0;
    for (; *s && n + 1 < sizeof buf; s++) {
        if (*s == ' ' || *s == '\'' || *s == '_') continue;
        buf[n++] = *s == ',' ? '.' : *s;
    }
    buf[n] = 0;
    if (!n) return 0;
    double v = 0, scale = 1;
    int digits = 0, sign = 1;
    const char *p = buf;
    if (*p == '-' || *p == '+') sign = *p++ == '-' ? -1 : 1;
    for (; *p >= '0' && *p <= '9'; p++, digits++) v = v * 10 + (*p - '0');
    if (*p == '.') for (p++; *p >= '0' && *p <= '9'; p++, digits++) { scale /= 10; v += (*p - '0') * scale; }
    if (!digits || *p) return 0;
    *out = sign * v;
    return 1;
}

void cur_rate_text(Calc *c, const char *from, const char *to, char *buf, size_t sz)
{
    double ab, ba;
    char e[200], x[48], y[48];
    if (!calc_currency_convert(c, 1, from, to, &ab, e, sizeof e) || !calc_currency_convert(c, 1, to, from, &ba, e, sizeof e)) {
        snprintf(buf, sz, "%s", e);
        return;
    }
    cur_format(ab, x, sizeof x);
    cur_format(ba, y, sizeof y);
    /* fecha y fuente: las de la moneda que no es el dólar (el dólar no cambia) */
    CalcCurrency m;
    int row = cur_find(c, to);
    if (row < 0 || (calc_currency_info(c, row, &m) && !strcmp(m.code, "USD"))) row = cur_find(c, from);
    if (row < 0 || !calc_currency_info(c, row, &m)) memset(&m, 0, sizeof m);
    snprintf(buf, sz, T("1 %s = %s %s · 1 %s = %s %s\nTasa del %s (fuente: %s)"), from, x, to, to, y, from,
             m.date[0] ? m.date : "?", m.source[0] ? m.source : "?");
}
