/* constantes.c — lectura, búsqueda y edición de la tabla de constantes (ver constantes.h). */
#include "constantes.h"

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "nutricion.h"   /* text_search */
#include "textos.h"

#define TABLE "constantes"

static Const *items;          /* constantes leídas */
static int    nitems;
static int    col[CF_N];      /* columna de cada campo en la tabla (-1 si falta) */
static int    col_en[CF_N];   /* su gemela en inglés (-1 si no hay) */
static int    ncols;          /* columnas de la tabla */

static const char *const COL_NAMES[CF_N] = { "simbolo", "nombre", "valor", "unidad", "grupo" };

/* igualdad sin distinguir mayúsculas (ASCII) */
static int same_ci(const char *a, const char *b)
{
    for (; *a || *b; a++, b++)
        if (tolower((unsigned char)*a) != tolower((unsigned char)*b)) return 0;
    return 1;
}

void const_free(void)
{
    free(items);
    items = NULL;
    nitems = 0;
}

int const_load(Calc *c, char *err, size_t errsz)
{
    const_free();
    int rows;
    if (!calc_table_size(c, TABLE, &rows, &ncols, err, errsz)) return 0;
    for (int k = 0; k < CF_N; k++) {
        col[k] = -1;
        char h[128];
        col_en[k] = -1;
        char twin[64];
        snprintf(twin, sizeof twin, "%s_en", COL_NAMES[k]);
        for (int j = 0; j < ncols; j++) {
            if (!calc_table_header(c, TABLE, j, h, sizeof h)) continue;
            if (same_ci(h, COL_NAMES[k])) col[k] = j;
            else if (same_ci(h, twin)) col_en[k] = j;
        }
    }
    if (col[CF_SYM] < 0 || col[CF_VALUE] < 0) {
        snprintf(err, errsz, "%s", T("A la tabla 'constantes' le faltan las columnas simbolo y valor."));
        return 0;
    }
    items = calloc((size_t)(rows > 0 ? rows : 1), sizeof *items);
    if (!items) return 0;
    for (int i = 0; i < rows; i++) {
        Const *k = &items[nitems];
        memset(k, 0, sizeof *k);
        for (int f = 0; f < CF_N; f++)
            if (col[f] >= 0) calc_table_cell_exact(c, TABLE, i, col[f], k->f[f], sizeof k->f[f]);
        for (int f = 0; f < CF_N; f++)
            if (col_en[f] >= 0) calc_table_cell_plain(c, TABLE, i, col_en[f], k->en[f], sizeof k->en[f]);
        char *end;
        k->v = strtod(k->f[CF_VALUE], &end);
        k->row = i;
        if (k->f[CF_SYM][0] && end != k->f[CF_VALUE]) nitems++;   /* sin símbolo o sin número: se omite */
    }
    return 1;
}

int const_count(void) { return nitems; }

const Const *const_get(int i) { return i >= 0 && i < nitems ? &items[i] : NULL; }

const char *const_text(const Const *k, int f)
{
    if (!k || f < 0 || f >= CF_N) return "";
    if (calc_get_language() == CALC_LANG_EN && k->en[f][0]) return k->en[f];
    return f == CF_NAME || f == CF_GROUP ? T(k->f[f]) : k->f[f];
}

const char *const_group_text(const char *group)
{
    for (int i = 0; i < nitems; i++)
        if (strcmp(items[i].f[CF_GROUP], group) == 0) return const_text(&items[i], CF_GROUP);
    return T(group);
}

int const_groups(const char **out, int max)
{
    int n = 0;
    for (int i = 0; i < nitems && n < max; i++) {
        const char *g = items[i].f[CF_GROUP];
        if (!g[0]) continue;
        int seen = 0;
        for (int k = 0; k < n && !seen; k++) seen = strcmp(out[k], g) == 0;
        if (!seen) out[n++] = g;
    }
    return n;
}

int const_match(int i, const char *group, const char *filter)
{
    const Const *k = const_get(i);
    if (!k) return 0;
    if (group && group[0] && strcmp(k->f[CF_GROUP], group) != 0) return 0;
    return text_search(k->f[CF_NAME], filter) || text_search(T(k->f[CF_NAME]), filter) || text_search(k->en[CF_NAME], filter) ||
           text_search(k->f[CF_SYM], filter) || text_search(k->f[CF_UNIT], filter);
}

/* copia s sin espacios a los lados */
static void trim_copy(const char *s, char *out, size_t n)
{
    while (*s == ' ' || *s == '\t') s++;
    size_t len = strlen(s);
    while (len > 0 && (s[len - 1] == ' ' || s[len - 1] == '\t')) len--;
    if (len >= n) len = n - 1;
    memcpy(out, s, len);
    out[len] = 0;
}

int const_save(Calc *c, int index, const char *fields[CF_N], char *err, size_t errsz)
{
    char v[CF_N][128];
    for (int f = 0; f < CF_N; f++) trim_copy(fields[f] ? fields[f] : "", v[f], sizeof v[f]);

    /* símbolo: lo que se escribe en constante("..."): sin espacios ni comillas, y no repetido */
    if (!v[CF_SYM][0]) { snprintf(err, errsz, "%s", T("Escriba el símbolo de la constante.")); return 0; }
    for (const char *p = v[CF_SYM]; *p; p++)
        if (*p == ' ' || *p == '"' || *p == ',' || *p == ';') {
            snprintf(err, errsz, "%s", T("El símbolo no puede tener espacios, comillas, comas ni punto y coma."));
            return 0;
        }
    for (int i = 0; i < nitems; i++)
        if (i != index && strcmp(items[i].f[CF_SYM], v[CF_SYM]) == 0) {
            snprintf(err, errsz, T("Ya existe una constante con el símbolo %s."), v[CF_SYM]);
            return 0;
        }
    if (!v[CF_NAME][0]) { snprintf(err, errsz, "%s", T("Escriba el nombre de la constante.")); return 0; }

    /* valor: un número (con punto o coma decimal, y exponente: 6,626e-34) */
    char num[128];
    snprintf(num, sizeof num, "%s", v[CF_VALUE]);
    for (char *p = num; *p; p++) if (*p == ',') *p = '.';
    char *end;
    double d = strtod(num, &end);
    while (*end == ' ') end++;
    int is_num = end != num && *end == 0 && isfinite(d);
    for (const char *p = num; is_num && *p; p++)
        if (!(isdigit((unsigned char)*p) || *p == '.' || *p == '-' || *p == '+' || *p == 'e' || *p == 'E')) is_num = 0;
    if (!is_num) { snprintf(err, errsz, "%s", T("El valor debe ser un número (por ejemplo 6.62607015e-34).")); return 0; }
    snprintf(v[CF_VALUE], sizeof v[CF_VALUE], "%s", num);

    int is_new = !(index >= 0 && index < nitems);
    int row = is_new ? calc_table_add_row(c, TABLE) : items[index].row;
    if (row < 0) { snprintf(err, errsz, "%s", T("No se pudo agregar la fila a la tabla.")); return 0; }
    int en = calc_get_language() == CALC_LANG_EN;
    for (int f = 0; f < CF_N; f++) {
        /* en inglés, los campos con gemela van a la gemela (y a la columna base si es nueva) */
        int to_twin = en && col_en[f] >= 0;
        int ok = 1;
        if (to_twin) ok = calc_table_set_cell(c, TABLE, row, col_en[f], v[f]);
        if (ok && col[f] >= 0 && (!to_twin || is_new)) ok = calc_table_set_cell(c, TABLE, row, col[f], v[f]);
        if (!ok) {
            snprintf(err, errsz, "%s", T("No se pudo cambiar la tabla."));
            return 0;
        }
    }
    if (!calc_table_save(c, err, errsz)) return 0;
    return const_load(c, err, errsz);
}

int const_delete(Calc *c, int index, char *err, size_t errsz)
{
    const Const *k = const_get(index);
    if (!k) return 0;
    if (!calc_table_delete_row(c, TABLE, k->row)) { snprintf(err, errsz, "%s", T("No se pudo cambiar la tabla.")); return 0; }
    if (!calc_table_save(c, err, errsz)) return 0;
    return const_load(c, err, errsz);
}
