/* tablavista.c - buscar, filtrar, ordenar y copiar en la ventana Tablas (ver tablavista.h) */
#include "tablavista.h"

#include <ctype.h>
#include <stdlib.h>
#include <string.h>

void tv_init(TView *v)
{
    memset(v, 0, sizeof *v);
    v->sort_col = -1;
    v->keep = -1;
}

void tv_free(TView *v)
{
    free(v->map);
    v->map = NULL;
    v->n = v->cap = 0;
}

/* letra sin acento de las vocales acentuadas, la ñ y la ç (el segundo byte de su UTF-8, C3 xx) */
static char plain_letter(unsigned char b)
{
    b |= 0x20;   /* mayúsculas (80-9F) a minúsculas (A0-BF) */
    if (b >= 0xA0 && b <= 0xA5) return 'a';
    if (b == 0xA7) return 'c';
    if (b >= 0xA8 && b <= 0xAB) return 'e';
    if (b >= 0xAC && b <= 0xAF) return 'i';
    if (b == 0xB1) return 'n';
    if ((b >= 0xB2 && b <= 0xB6) || b == 0xB8) return 'o';
    if (b >= 0xB9 && b <= 0xBC) return 'u';
    if (b == 0xBD || b == 0xBF) return 'y';
    return 0;
}

void tv_fold(const char *s, char *out, size_t sz)
{
    size_t n = 0;
    if (!sz) return;
    for (const unsigned char *p = (const unsigned char *)s; *p && n + 1 < sz; p++) {
        char l;
        if (*p == 0xC3 && p[1] && (l = plain_letter(p[1])) != 0) { out[n++] = l; p++; }
        else out[n++] = (char)tolower(*p);
    }
    out[n] = 0;
}

int tv_number(const char *s, char *out, size_t sz)
{
    char tmp[128];
    while (*s == ' ') s++;
    size_t n = strlen(s);
    while (n > 0 && s[n - 1] == ' ') n--;
    if (n == 0 || n >= sizeof tmp) return 0;
    memcpy(tmp, s, n);
    tmp[n] = 0;
    char *comma = strchr(tmp, ',');
    if (comma && !strchr(tmp, '.') && !strchr(comma + 1, ',')) *comma = '.';
    for (const char *p = tmp; *p; p++)
        if (!(isdigit((unsigned char)*p) || *p == '.' || *p == '-' || *p == '+' || *p == 'e' || *p == 'E')) return 0;
    char *end;
    strtod(tmp, &end);
    if (end == tmp || *end) return 0;
    if (out && sz) {
        strncpy(out, tmp, sz - 1);
        out[sz - 1] = 0;
    }
    return 1;
}

/* ---------- buscar y filtrar ---------- */

#define MAX_WORDS 8

/* 1 si la celda (o su gemela en el otro idioma) tiene la palabra, o es igual a ella (exact) */
static int cell_has(Calc *c, const char *table, int row, int col, const char *word, int exact)
{
    char buf[1024], f[1024];
    for (int pass = 0; pass < 2; pass++) {
        int j = pass ? calc_table_twin(c, table, col) : col;
        if (j < 0) continue;
        if (!calc_table_cell_plain(c, table, row, j, buf, sizeof buf)) continue;
        tv_fold(buf, f, sizeof f);
        if (exact ? strcmp(f, word) == 0 : strstr(f, word) != NULL) return 1;
    }
    return 0;
}

/* separa la búsqueda en palabras ya pasadas a minúsculas sin acentos; devuelve cuántas */
static int split_words(const char *query, char words[MAX_WORDS][256], int *exact)
{
    char f[1024];
    tv_fold(query ? query : "", f, sizeof f);
    char *p = f;
    while (*p == ' ') p++;
    *exact = *p == '=';
    if (*exact) {   /* "=Frutas": la celda entera */
        p++;
        while (*p == ' ') p++;
        size_t n = strlen(p);
        while (n > 0 && p[n - 1] == ' ') p[--n] = 0;
        if (!n) return 0;
        strncpy(words[0], p, 255);
        words[0][255] = 0;
        return 1;
    }
    int nw = 0;
    while (*p && nw < MAX_WORDS) {
        while (*p == ' ') p++;
        if (!*p) break;
        size_t k = 0;
        while (*p && *p != ' ' && k < 255) words[nw][k++] = *p++;
        words[nw][k] = 0;
        while (*p && *p != ' ') p++;
        nw++;
    }
    return nw;
}

/* ---------- ordenar ---------- */

typedef struct {
    int row, empty, is_num;
    double num;
    char *text;
} SortKey;

static int sort_desc_flag;

static int cmp_keys(const void *pa, const void *pb)
{
    const SortKey *a = pa, *b = pb;
    if (a->empty != b->empty) return a->empty - b->empty;   /* vacías al final, en los dos sentidos */
    int r = 0;
    if (!a->empty) {
        if (a->is_num && b->is_num) r = (a->num > b->num) - (a->num < b->num);
        else if (a->is_num != b->is_num) r = a->is_num ? -1 : 1;   /* números antes que textos */
        else r = strcmp(a->text ? a->text : "", b->text ? b->text : "");
        if (sort_desc_flag) r = -r;
    }
    return r ? r : (a->row > b->row) - (a->row < b->row);   /* iguales: el orden guardado */
}

static void sort_view(TView *v, Calc *c, const char *table)
{
    if (v->sort_col < 0 || v->n < 2) return;
    SortKey *k = calloc((size_t)v->n, sizeof *k);
    if (!k) return;
    char buf[1024], f[1024];
    for (int i = 0; i < v->n; i++) {
        int row = v->map[i];
        k[i].row = row;
        buf[0] = 0;
        calc_table_cell_lang(c, table, row, v->sort_col, buf, sizeof buf);
        k[i].empty = buf[0] == 0;
        if (k[i].empty) continue;
        if (!calc_table_cell_is_text(c, table, row, v->sort_col) &&
            calc_table_cell_exact(c, table, row, v->sort_col, f, sizeof f)) {
            k[i].is_num = 1;
            k[i].num = strtod(f, NULL);
        } else {
            tv_fold(buf, f, sizeof f);
            size_t n = strlen(f) + 1;
            k[i].text = malloc(n);
            if (k[i].text) memcpy(k[i].text, f, n);
        }
    }
    sort_desc_flag = v->sort_desc;
    qsort(k, (size_t)v->n, sizeof *k, cmp_keys);
    for (int i = 0; i < v->n; i++) {
        v->map[i] = k[i].row;
        free(k[i].text);
    }
    free(k);
}

int tv_build(TView *v, Calc *c, const char *table, const int *cols, int ncols, int fcol, const char *query)
{
    v->n = 0;
    int rows = 0;
    if (!table || !table[0] || !calc_table_size(c, table, &rows, NULL, NULL, 0)) return 0;
    if (rows > v->cap) {
        int *m = realloc(v->map, (size_t)rows * sizeof *m);
        if (!m) return 0;
        v->map = m;
        v->cap = rows;
    }
    static char words[MAX_WORDS][256];
    int exact = 0, nw = split_words(query, words, &exact);
    for (int r = 0; r < rows; r++) {
        int ok = 1;
        for (int w = 0; ok && w < nw; w++) {
            ok = 0;
            for (int k = (fcol >= 0 ? fcol : 0); !ok && k < (fcol >= 0 ? fcol + 1 : ncols); k++)
                if (k < ncols) ok = cell_has(c, table, r, cols[k], words[w], exact);
        }
        if (ok || r == v->keep) v->map[v->n++] = r;
    }
    sort_view(v, c, table);
    return v->n;
}

int tv_view_of(const TView *v, int row)
{
    for (int i = 0; i < v->n; i++)
        if (v->map[i] == row) return i;
    return -1;
}

/* ---------- copiar y pegar ---------- */

typedef struct { char *s; size_t n, cap; } Buf;

static void buf_add(Buf *b, const char *s, size_t len)
{
    if (!b->s && b->cap) return;   /* faltó memoria antes */
    if (b->n + len + 1 > b->cap) {
        size_t cap = (b->n + len + 1) * 2;
        char *ns = realloc(b->s, cap);
        if (!ns) { free(b->s); b->s = NULL; b->cap = 1; return; }
        b->s = ns;
        b->cap = cap;
    }
    memcpy(b->s + b->n, s, len);
    b->n += len;
    b->s[b->n] = 0;
}

/* agrega un valor sin tabuladores ni saltos de línea (romperían las celdas) */
static void buf_cell(Buf *b, const char *s)
{
    for (; *s; s++) {
        char ch = (*s == '\t' || *s == '\r' || *s == '\n') ? ' ' : *s;
        buf_add(b, &ch, 1);
    }
}

char *tv_copy_text(Calc *c, const char *table, const int *rows, int nrows, const int *cols, int ncols,
                   int lang, int comma, int header)
{
    Buf b = { 0 };
    char buf[1024];
    if (header) {
        for (int k = 0; k < ncols; k++) {
            buf[0] = 0;
            if (lang) calc_table_title(c, table, cols[k], buf, sizeof buf);
            else calc_table_header(c, table, cols[k], buf, sizeof buf);
            if (k) buf_add(&b, "\t", 1);
            buf_cell(&b, buf);
        }
        buf_add(&b, "\r\n", 2);
    }
    for (int i = 0; i < nrows; i++) {
        for (int k = 0; k < ncols; k++) {
            int r = rows[i], j = cols[k];
            buf[0] = 0;
            if (calc_table_cell_is_text(c, table, r, j)) {
                if (lang) calc_table_cell_lang(c, table, r, j, buf, sizeof buf);
                else calc_table_cell_plain(c, table, r, j, buf, sizeof buf);
            } else {
                calc_table_cell_exact(c, table, r, j, buf, sizeof buf);
                if (comma) for (char *p = buf; *p; p++) if (*p == '.') *p = ',';
            }
            if (k) buf_add(&b, "\t", 1);
            buf_cell(&b, buf);
        }
        buf_add(&b, "\r\n", 2);
    }
    if (!b.s) {   /* nada que copiar, o faltó memoria */
        b.s = malloc(1);
        if (b.s) b.s[0] = 0;
    }
    return b.s;
}

int tv_paste_each(const char *text, void (*cell)(int r, int col, const char *val, void *ud), void *ud)
{
    int r = 0;
    const char *p = text;
    char val[1024];
    while (*p) {
        const char *eol = p + strcspn(p, "\r\n");
        if (eol == p && !*eol) break;
        int col = 0;
        const char *q = p;
        for (;;) {
            const char *e = q;
            while (e < eol && *e != '\t') e++;
            size_t n = (size_t)(e - q);
            if (n >= sizeof val) n = sizeof val - 1;
            memcpy(val, q, n);
            val[n] = 0;
            cell(r, col++, val, ud);
            if (e >= eol) break;
            q = e + 1;
        }
        r++;
        p = eol;
        if (*p == '\r') p++;
        if (*p == '\n') p++;
    }
    return r;
}
