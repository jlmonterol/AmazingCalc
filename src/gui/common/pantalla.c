/* pantalla.c — símbolo decimal y separador de miles de los resultados (ver pantalla.h). */
#include "pantalla.h"

#include <string.h>

DispPrefs disp = { 0, GROUP_NONE, ALIGN_RIGHT, "", 0, DISP_COLOR_THEME, DISP_COLOR_THEME };

static const char *const GROUP_NAMES[GROUP_COUNT] = {
    "Ninguno", "Coma (1,234,567)", "Punto (1.234.567)", "Espacio (1 234 567)", "Apóstrofo (1'234'567)"
};
/* el espacio es U+202F (espacio fino que no corta la línea), como en la norma ISO 31-0 */
static const char *const GROUP_SYMBOLS[GROUP_COUNT] = { "", ",", ".", "\xE2\x80\xAF", "'" };

const char *disp_group_name(DispGroup g)   { return g >= 0 && g < GROUP_COUNT ? GROUP_NAMES[g] : ""; }
const char *disp_group_symbol(DispGroup g) { return g >= 0 && g < GROUP_COUNT ? GROUP_SYMBOLS[g] : ""; }

void disp_fix(void)
{
    if ((int)disp.group < 0 || disp.group >= GROUP_COUNT) disp.group = GROUP_NONE;
    if ((int)disp.align < 0 || disp.align > ALIGN_RIGHT) disp.align = ALIGN_RIGHT;
    disp.dec_comma = disp.dec_comma != 0;
    if (disp.dec_comma && disp.group == GROUP_COMMA) disp.group = GROUP_DOT;
    if (!disp.dec_comma && disp.group == GROUP_DOT) disp.group = GROUP_COMMA;
    if (disp.font_size < 0 || disp.font_size > 72) disp.font_size = 0;
    disp.font[sizeof disp.font - 1] = 0;
}

int disp_active(void)
{
    return disp.dec_comma || disp.group != GROUP_NONE;
}

static int is_digit(char c) { return c >= '0' && c <= '9'; }

/* 1 si c puede formar parte de un nombre (entonces los dígitos que siguen son del nombre: mem3) */
static int is_name_char(char c)
{
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_' || (unsigned char)c >= 0x80;
}

/* agrega n bytes de s a out (sin pasarse de sz, dejando lugar para el 0 final) */
static void put(char *out, size_t sz, size_t *len, const char *s, size_t n)
{
    if (*len + n >= sz) n = sz - 1 - *len;
    memcpy(out + *len, s, n);
    *len += n;
}

void disp_localize(const char *in, char *out, size_t sz)
{
    if (sz == 0) return;
    if (!disp_active() || strchr(in, '[')) {   /* sin cambios, o una matriz */
        size_t n = strlen(in);
        if (n >= sz) n = sz - 1;
        memcpy(out, in, n);
        out[n] = 0;
        return;
    }
    const char *gs = disp_group_symbol(disp.group);
    size_t gl = strlen(gs), len = 0;
    const char *p = in;
    while (*p && len + 1 < sz) {
        /* un número empieza con un dígito que no es parte de un nombre ni de otro número */
        int starts = is_digit(*p) && (p == in || (!is_name_char(p[-1]) && !is_digit(p[-1]) && p[-1] != '.'));
        if (!starts) { put(out, sz, &len, p, 1); p++; continue; }
        const char *q = p;
        while (is_digit(*q)) q++;
        size_t nd = (size_t)(q - p);   /* dígitos de la parte entera, agrupados de a tres */
        for (size_t i = 0; i < nd; i++) {
            if (i > 0 && gl && (nd - i) % 3 == 0) put(out, sz, &len, gs, gl);
            put(out, sz, &len, p + i, 1);
        }
        p = q;
        if (*p == '.' && is_digit(p[1])) {   /* parte decimal, sin agrupar */
            put(out, sz, &len, disp.dec_comma ? "," : ".", 1);
            p++;
            while (is_digit(*p)) put(out, sz, &len, p++, 1);
        }
        if ((*p == 'e' || *p == 'E') && (is_digit(p[1]) || ((p[1] == '-' || p[1] == '+') && is_digit(p[2])))) {
            put(out, sz, &len, p++, 1);   /* exponente tal cual: 1,5e-10 */
            if (*p == '-' || *p == '+') put(out, sz, &len, p++, 1);
            while (is_digit(*p)) put(out, sz, &len, p++, 1);
        }
    }
    out[len] = 0;
}

void disp_unlocalize(const char *in, char *out, size_t sz)
{
    if (sz == 0) return;
    const char *gs = disp_group_symbol(disp.group);
    size_t gl = strlen(gs), len = 0;
    if (!disp_active() || strchr(in, '[')) gl = 0;
    int dec = disp_active() && !strchr(in, '[') && disp.dec_comma;
    for (const char *p = in; *p && len + 1 < sz; ) {
        /* separador de miles entre dígitos: se quita */
        if (gl && p > in && is_digit(p[-1]) && !strncmp(p, gs, gl) && is_digit(p[gl])) { p += gl; continue; }
        if (dec && *p == ',' && p > in && is_digit(p[-1]) && is_digit(p[1])) { out[len++] = '.'; p++; continue; }
        out[len++] = *p++;
    }
    out[len] = 0;
}
