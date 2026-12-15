/* db.c — base de datos de tablas.
 *
 * Cada tabla es un archivo CSV en la carpeta de datos: datos/elementos.csv
 *   - primera fila: nombres de las columnas
 *   - separador ',' o ';' (se detecta solo; con ';' se acepta la coma decimal)
 *   - celda sin comillas que es un número -> número; vacía -> nada; lo demás -> texto
 *   - celda entre comillas -> siempre texto ("" dentro de comillas = una comilla)
 *
 * Las tablas se cargan al usarlas por primera vez y las modificadas se guardan
 * al terminar cada evaluación (db_flush).
 *
 * Tablas bilingües:
 *   - la columna X_en es la traducción al inglés de la columna X (nombre / nombre_en); una
 *     celda de X_en vacía significa "igual que en español";
 *   - datos/columnas.csv (tabla, columna, titulo, titulo_en) da el título de cada columna y de
 *     cada tabla (columna vacía) en los dos idiomas;
 *   - una columna se puede nombrar por su encabezado o por su título en cualquiera de los dos
 *     idiomas; el título en inglés lleva a la gemela _en ("name" -> nombre_en). Una tabla se
 *     puede nombrar por su archivo o por su título ("foods" -> alimentos);
 *   - buscar() busca el valor en la columna y en su gemela, así sirve el nombre en cualquier idioma.
 */
#include "internal.h"

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define DB_MAX_ROWS 1000000
#define TWIN_SUFFIX "_en"          /* columna gemela en inglés */
#define TITLES_TABLE "columnas"    /* títulos de tablas y columnas en los dos idiomas */

static Value *cell(Table *t, int row, int col);
static Table *table_find(Calc *c, const char *name);
static Table *get_table(Calc *c, Value v, const char *fn);
static int table_exists(Calc *c, const char *name);
static Value create_table(Calc *c, const Value *a, int n);

#define MAX_NEW_COLS 64            /* columnas de una tabla creada desde la interfaz */

/* copia un texto en memoria nueva */
static char *dupstr(const char *s)
{
    size_t len = strlen(s) + 1;
    char *d = malloc(len);
    if (d) memcpy(d, s, len);
    return d;
}

/* carpeta donde están las tablas (la elegida o "datos") */
static const char *data_dir(const Calc *c)
{
    return c->data_dir ? c->data_dir : "datos";
}

/* 1 si el nombre de tabla sólo tiene letras, dígitos, _ y - (no puede salir de la carpeta) */
static int valid_table_name(const char *s)
{
    size_t n = 0;
    for (; s[n]; n++)
        if (!(isalnum((unsigned char)s[n]) || s[n] == '_' || s[n] == '-')) return 0;
    return n > 0 && n <= 60;
}

/* ruta del archivo de una tabla: carpeta/nombre.csv */
static void table_path(const Calc *c, const char *name, char *buf, size_t sz)
{
    snprintf(buf, sz, "%s/%s.csv", data_dir(c), name);
}

static int ieq(const char *a, const char *b)   /* igualdad sin distinguir mayúsculas (ASCII) */
{
    for (; *a && *b; a++, b++)
        if (tolower((unsigned char)*a) != tolower((unsigned char)*b)) return 0;
    return *a == *b;
}

/* libera todo lo que ocupa una tabla en memoria */
static void table_clear(Table *t)
{
    free(t->name);
    for (int i = 0; i < t->ncols; i++) free(t->cols[i]);
    free(t->cols);
    for (long i = 0; i < (long)t->nrows * t->ncols; i++) v_free(t->cells[i]);
    free(t->cells);
    memset(t, 0, sizeof *t);
}

/* libera todas las tablas cargadas (sin guardarlas) */
void db_free(Calc *c)
{
    for (int i = 0; i < c->ntables; i++) table_clear(&c->tables[i]);
    free(c->tables);
    c->tables = NULL;
    c->ntables = c->captables = 0;
}

/* ---------- lectura de CSV ---------- */

typedef struct {
    const char *s;
    size_t      p;
    char        sep;
    int         line;
    char       *buf;     /* campo actual */
    size_t      len, cap;
} Csv;

/* agrega un carácter al campo CSV que se está leyendo; 0 si falta memoria */
static int csv_put(Csv *r, char ch)
{
    if (r->len + 1 >= r->cap) {
        size_t nc = r->cap ? r->cap * 2 : 64;
        char *nb = realloc(r->buf, nc);
        if (!nb) return 0;
        r->buf = nb;
        r->cap = nc;
    }
    r->buf[r->len++] = ch;
    r->buf[r->len] = '\0';
    return 1;
}

/* Lee un campo. Devuelve 0 si hay error (msg queda en err).
 * *end_rec = 1 si el campo cierra la fila. */
static int csv_field(Csv *r, int *quoted, int *end_rec, const char **err)
{
    const char *s = r->s;
    r->len = 0;
    if (!csv_put(r, '\0')) { *err = TR("memoria insuficiente"); return 0; }
    r->len = 0;
    *quoted = 0;
    while (s[r->p] == ' ' || s[r->p] == '\t') r->p++;

    if (s[r->p] == '"') {
        *quoted = 1;
        r->p++;
        for (;;) {
            char ch = s[r->p];
            if (ch == '\0') { *err = TR("texto entre comillas sin cerrar"); return 0; }
            if (ch == '"') {
                if (s[r->p + 1] == '"') { if (!csv_put(r, '"')) goto oom; r->p += 2; continue; }
                r->p++;
                break;
            }
            if (ch == '\n') r->line++;
            if (ch != '\r' && !csv_put(r, ch)) goto oom;
            r->p++;
        }
        while (s[r->p] == ' ' || s[r->p] == '\t') r->p++;
        if (s[r->p] != r->sep && s[r->p] != '\n' && s[r->p] != '\r' && s[r->p] != '\0') {
            *err = "texto después de cerrar las comillas";
            return 0;
        }
    } else {
        while (s[r->p] && s[r->p] != r->sep && s[r->p] != '\n' && s[r->p] != '\r') {
            if (!csv_put(r, s[r->p])) goto oom;
            r->p++;
        }
        while (r->len && (r->buf[r->len - 1] == ' ' || r->buf[r->len - 1] == '\t')) r->buf[--r->len] = '\0';
    }

    if (s[r->p] == r->sep) { r->p++; *end_rec = 0; return 1; }
    if (s[r->p] == '\r') r->p++;
    if (s[r->p] == '\n') { r->p++; r->line++; }
    *end_rec = 1;
    return 1;
oom:
    *err = "memoria insuficiente";
    return 0;
}

/* separador de la primera línea del CSV: ';' si hay más punto y coma que comas, si no ',' */
static char detect_sep(const char *s)
{
    int comma = 0, semi = 0, q = 0;
    for (; *s && (q || *s != '\n'); s++) {
        if (*s == '"') q = !q;
        else if (!q && *s == ',') comma++;
        else if (!q && *s == ';') semi++;
    }
    return semi > comma ? ';' : ',';
}

/* lee un número de una celda (con separador ';' acepta coma decimal); 0 si no es un número */
static int parse_number(const char *txt, char sep, cnum *out)
{
    char tmp[128];
    size_t n = strlen(txt);
    if (n == 0 || n >= sizeof tmp) return 0;
    memcpy(tmp, txt, n + 1);
    if (sep == ';' && !strchr(tmp, '.')) {   /* coma decimal: 55,845 */
        char *comma = strchr(tmp, ',');
        if (comma && !strchr(comma + 1, ',')) *comma = '.';
    }
    char *end;
    double d = strtod(tmp, &end);
    if (end == tmp || *end != '\0' || isnan(d) || isinf(d)) return 0;
    /* strtod acepta "0x1F", "inf"...: sólo se admiten dígitos, signo, punto y exponente */
    for (const char *p = tmp; *p; p++)
        if (!(isdigit((unsigned char)*p) || *p == '.' || *p == '-' || *p == '+' || *p == 'e' || *p == 'E')) return 0;
    *out = d;
    return 1;
}

/* valor de un campo leído: vacío, número o texto (entre comillas siempre es texto) */
static Value cell_value(Calc *c, const Csv *r, int quoted)
{
    cnum d;
    if (!quoted && r->len == 0) return v_none();
    if (!quoted && parse_number(r->buf, r->sep, &d)) return v_num(d);
    Str *s = str_new(r->buf, r->len);
    if (!s) { calc_fail(c, TR("memoria insuficiente")); return v_none(); }
    Value v = { V_STR, 0, s, 0, NULL };
    return v;
}

/* agrega una fila vacía al final de la tabla; 0 si falta memoria */
static int table_add_row(Table *t)
{
    if (t->nrows == t->caprows) {
        int nc = t->caprows ? t->caprows * 2 : 32;
        Value *nv = realloc(t->cells, (size_t)nc * (size_t)t->ncols * sizeof *nv);
        if (!nv) return 0;
        t->cells = nv;
        t->caprows = nc;
    }
    Value *row = t->cells + (size_t)t->nrows * (size_t)t->ncols;
    for (int i = 0; i < t->ncols; i++) row[i] = v_none();
    t->nrows++;
    return 1;
}

/* lee un archivo CSV: la primera línea son los encabezados y el resto las filas */
static int table_load(Calc *c, Table *t, const char *name, const char *path)
{
    size_t len;
    t->mtime = calc_file_mtime(path);
    char *src = calc_read_file(path, &len);
    if (!src) { calc_fail(c, TR("no existe la tabla '%s' (se buscó %s)"), name, path); return 0; }

    Csv r;
    memset(&r, 0, sizeof r);
    r.s = src;
    r.sep = detect_sep(src);
    r.line = 1;
    t->sep = r.sep;
    const char *err = NULL;
    int quoted, end_rec, ok = 1;

    /* encabezado */
    do {
        if (!csv_field(&r, &quoted, &end_rec, &err)) { ok = 0; break; }
        if (r.len == 0) { err = TR("hay una columna sin nombre en el encabezado"); ok = 0; break; }
        for (int i = 0; i < t->ncols; i++)
            if (ieq(t->cols[i], r.buf)) { err = TR("hay columnas con el mismo nombre"); ok = 0; break; }
        if (!ok) break;
        char **nc = realloc(t->cols, (size_t)(t->ncols + 1) * sizeof *nc);
        if (!nc || !(nc[t->ncols] = dupstr(r.buf))) { if (nc) t->cols = nc; err = TR("memoria insuficiente"); ok = 0; break; }
        t->cols = nc;
        t->ncols++;
    } while (!end_rec);
    if (ok && t->ncols == 0) { err = TR("la tabla no tiene encabezado"); ok = 0; }

    /* filas */
    while (ok && src[r.p]) {
        int line = r.line;
        /* salta líneas vacías */
        if (src[r.p] == '\n' || (src[r.p] == '\r' && src[r.p + 1] == '\n')) {
            r.p += src[r.p] == '\r' ? 2 : 1;
            r.line++;
            continue;
        }
        if (t->nrows >= DB_MAX_ROWS) { err = TR("la tabla tiene demasiadas filas"); ok = 0; break; }
        if (!table_add_row(t)) { err = TR("memoria insuficiente"); ok = 0; break; }
        Value *row = t->cells + (size_t)(t->nrows - 1) * (size_t)t->ncols;
        int col = 0;
        do {
            if (!csv_field(&r, &quoted, &end_rec, &err)) { ok = 0; break; }
            if (col >= t->ncols) {
                if (r.len == 0 && !quoted && end_rec) break;   /* separador sobrante al final */
                calc_fail(c, TR("tabla '%s', línea %d: hay más datos que columnas"), name, line);
                ok = 0;
                break;
            }
            row[col] = cell_value(c, &r, quoted);
            if (c->failed) { ok = 0; break; }
            col++;
        } while (!end_rec);
    }

    if (!ok && err) calc_fail(c, TR("tabla '%s', línea %d: %s"), name, r.line, err);
    free(r.buf);
    free(src);
    return ok;
}

/* ---------- escritura de CSV ---------- */

static void format_number(cnum v, char sep, char *buf, size_t sz)
{
    snprintf(buf, sz, "%.15g", v);
    if (strtod(buf, NULL) != v) snprintf(buf, sz, "%.17g", v);
    if (sep == ';')
        for (char *p = buf; *p; p++) if (*p == '.') *p = ',';
}

/* escribe un texto en el CSV, entre comillas si hace falta (separador, comillas, espacios o parece un número) */
static void write_text(FILE *f, const Str *s, char sep)
{
    cnum d;
    int need = s->len == 0 || s->data[0] == ' ' || s->data[s->len - 1] == ' ' || parse_number(s->data, sep, &d);
    for (size_t i = 0; !need && i < s->len; i++) {
        char ch = s->data[i];
        if (ch == sep || ch == '"' || ch == '\n' || ch == '\r') need = 1;
    }
    if (!need) { fputs(s->data, f); return; }
    fputc('"', f);
    for (size_t i = 0; i < s->len; i++) {
        if (s->data[i] == '"') fputc('"', f);
        fputc(s->data[i], f);
    }
    fputc('"', f);
}

/* guarda una tabla modificada en su archivo CSV */
static int table_save(Calc *c, Table *t, char *err, size_t errsz)
{
    char path[1024];
    calc_mkdir(data_dir(c));
    table_path(c, t->name, path, sizeof path);
    FILE *f = calc_fopen(path, "wb");
    if (!f) { snprintf(err, errsz, TR("no se pudo guardar la tabla '%s' en %s"), t->name, path); return 0; }
    Str *tmp;
    for (int j = 0; j < t->ncols; j++) {
        if (j) fputc(t->sep, f);
        tmp = str_new(t->cols[j], strlen(t->cols[j]));
        if (tmp) { write_text(f, tmp, t->sep); free(tmp); }
    }
    fputc('\n', f);
    for (int i = 0; i < t->nrows; i++) {
        const Value *row = t->cells + (size_t)i * (size_t)t->ncols;
        for (int j = 0; j < t->ncols; j++) {
            if (j) fputc(t->sep, f);
            if (row[j].k == V_NUM) {
                char buf[64];
                format_number(row[j].n, t->sep, buf, sizeof buf);
                fputs(buf, f);
            } else if (row[j].k == V_STR) {
                write_text(f, row[j].s, t->sep);
            }
        }
        fputc('\n', f);
    }
    int ok = !ferror(f);
    if (fclose(f) != 0) ok = 0;
    if (!ok) { snprintf(err, errsz, TR("error al escribir %s"), path); return 0; }
    t->dirty = 0;
    t->mtime = calc_file_mtime(path);
    return 1;
}

/* guarda todas las tablas modificadas; 0 si alguna falla (mensaje en err) */
int db_flush(Calc *c, char *err, size_t errsz)
{
    int ok = 1;
    for (int i = 0; i < c->ntables; i++)
        if (c->tables[i].dirty && !table_save(c, &c->tables[i], err, errsz)) ok = 0;
    return ok;
}

/* ---------- acceso a tablas ---------- */

static Table *table_slot(Calc *c)
{
    if (c->ntables == c->captables) {
        int nc = c->captables ? c->captables * 2 : 8;
        Table *nt = realloc(c->tables, (size_t)nc * sizeof *nt);
        if (!nt) return NULL;
        c->tables = nt;
        c->captables = nc;
    }
    Table *t = &c->tables[c->ntables];
    memset(t, 0, sizeof *t);
    return t;
}

/* tabla ya cargada con ese nombre, o NULL */
static Table *table_find(Calc *c, const char *name)
{
    for (int i = 0; i < c->ntables; i++)
        if (strcmp(c->tables[i].name, name) == 0) return &c->tables[i];
    return NULL;
}

/* exige un texto como argumento (what describe cuál) de la función fn */
static const char *arg_text(Calc *c, Value v, const char *fn, const char *what)
{
    if (v.k == V_STR) return v.s->data;
    calc_fail(c, TR("%s: %s debe ser un texto entre comillas"), fn, what);
    return NULL;
}

/* índice de la columna llamada name (sin distinguir mayúsculas), o -1 */
static int col_index(const Table *t, const char *name)
{
    for (int i = 0; i < t->ncols; i++)
        if (ieq(t->cols[i], name)) return i;
    return -1;
}

/* columna gemela en inglés de col ("nombre" -> "nombre_en"), o -1 */
static int twin_col(const Table *t, int col)
{
    char buf[300];
    snprintf(buf, sizeof buf, "%s" TWIN_SUFFIX, t->cols[col]);
    return col_index(t, buf);
}

/* si col es la gemela en inglés de otra columna, el índice de esa otra; si no, -1 */
static int twin_base(const Table *t, int col)
{
    size_t n = strlen(t->cols[col]), k = strlen(TWIN_SUFFIX);
    if (n <= k || !ieq(t->cols[col] + n - k, TWIN_SUFFIX)) return -1;
    char buf[300];
    snprintf(buf, sizeof buf, "%.*s", (int)(n - k), t->cols[col]);
    return col_index(t, buf);
}

/* texto de una celda de la tabla de títulos ("" si no es un texto) */
static const char *text_of(Table *t, int row, int col)
{
    if (col < 0) return "";
    Value *v = cell(t, row, col);
    return v->k == V_STR ? v->s->data : "";
}

/* carga la tabla de títulos si existe y aún no está cargada (sin error si falta) */
static void titles_load(Calc *c)
{
    if (table_find(c, TITLES_TABLE) || c->failed) return;
    char path[1024];
    table_path(c, TITLES_TABLE, path, sizeof path);
    FILE *f = calc_fopen(path, "rb");
    if (!f) return;
    fclose(f);
    Str *s = str_new(TITLES_TABLE, strlen(TITLES_TABLE));
    if (!s) return;
    Value v = { V_STR, 0, s, 0, NULL };
    if (!get_table(c, v, "columnas")) c->failed = 0;   /* una tabla de títulos dañada no impide nada */
    v_free(v);
}

/* título de la columna col de la tabla table (col NULL: de la tabla misma) en inglés (en = 1)
 * o en español; NULL si la tabla de títulos no lo tiene */
static const char *title_of(Calc *c, const char *table, const char *col, int en)
{
    Table *m = table_find(c, TITLES_TABLE);
    if (!m) return NULL;
    int ct = col_index(m, "tabla"), cc = col_index(m, "columna"), ce = col_index(m, "titulo");
    int cn = col_index(m, "titulo" TWIN_SUFFIX);
    if (ct < 0 || cc < 0 || ce < 0) return NULL;
    for (int i = 0; i < m->nrows; i++) {
        if (!ieq(text_of(m, i, ct), table)) continue;
        const char *cv = text_of(m, i, cc);
        if (col ? !ieq(cv, col) : cv[0] != 0) continue;
        const char *es = text_of(m, i, ce), *tr = text_of(m, i, cn);
        if (en && tr[0]) return tr;
        return es[0] ? es : NULL;
    }
    return NULL;
}

/* columna nombrada por su título: el español lleva a la columna; el inglés, a su gemela _en si
 * la tiene (para leer el dato ya traducido); -1 si ningún título coincide */
static int col_by_title(Calc *c, const Table *t, const char *s)
{
    for (int j = 0; j < t->ncols; j++) {
        const char *es = title_of(c, t->name, t->cols[j], 0);
        if (es && ieq(es, s)) return j;
    }
    for (int j = 0; j < t->ncols; j++) {
        const char *en = title_of(c, t->name, t->cols[j], 1);
        if (en && ieq(en, s)) {
            int tw = twin_col(t, j);
            return tw >= 0 ? tw : j;
        }
    }
    return -1;
}

/* nombre de archivo de la tabla cuyo título (en cualquier idioma) es name; 0 si no hay */
static int table_by_title(Calc *c, const char *name, char *out, size_t sz)
{
    titles_load(c);
    Table *m = table_find(c, TITLES_TABLE);
    if (!m) return 0;
    int ct = col_index(m, "tabla"), cc = col_index(m, "columna"), ce = col_index(m, "titulo");
    int cn = col_index(m, "titulo" TWIN_SUFFIX);
    if (ct < 0 || cc < 0) return 0;
    for (int i = 0; i < m->nrows; i++) {
        if (text_of(m, i, cc)[0]) continue;
        if (ieq(text_of(m, i, ce), name) || (cn >= 0 && ieq(text_of(m, i, cn), name))) {
            snprintf(out, sz, "%s", text_of(m, i, ct));
            return out[0] != 0;
        }
    }
    return 0;
}

/* celda en el idioma de la interfaz: en inglés, la de la gemela _en si tiene algo escrito */
static Value lang_cell(Table *t, int row, int col)
{
    Value v = *cell(t, row, col);
    if (calc_get_language() != CALC_LANG_EN) return v;
    int tw = twin_col(t, col);
    if (tw < 0) return v;
    Value w = *cell(t, row, tw);
    if (w.k == V_NONE || (w.k == V_STR && w.s->len == 0)) return v;
    return w;
}

/* tabla nombrada por el argumento v, cargándola del disco si hace falta. La tabla de títulos se
 * carga antes que cualquier otra (cargar otra después movería las tablas en memoria) */
static Table *get_table(Calc *c, Value v, const char *fn)
{
    const char *name = arg_text(c, v, fn, TR("el nombre de la tabla"));
    if (!name) return NULL;
    char key[128];
    if ((!valid_table_name(name) || !table_exists(c, name)) && table_by_title(c, name, key, sizeof key))
        name = key;   /* "foods" -> alimentos */
    if (strcmp(name, TITLES_TABLE) != 0 && !table_find(c, name)) titles_load(c);
    if (!valid_table_name(name)) {
        calc_fail(c, TR("%s: nombre de tabla inválido \"%s\" (use letras, números, '_' o '-')"), fn, name);
        return NULL;
    }
    Table *t = table_find(c, name);
    if (t) return t;
    char path[1024];
    table_path(c, name, path, sizeof path);
    t = table_slot(c);
    if (!t) { calc_fail(c, TR("memoria insuficiente")); return NULL; }
    if (!(t->name = dupstr(name))) { calc_fail(c, TR("memoria insuficiente")); return NULL; }
    if (!table_load(c, t, name, path)) { table_clear(t); return NULL; }
    c->ntables++;
    return t;
}

/* número de columna (desde 0) dado por número (1, 2...) o por nombre de encabezado */
static int get_col(Calc *c, Table *t, Value v, const char *fn)
{
    if (v.k == V_NUM) {
        if (v.n == floor(v.n) && v.n >= 1 && v.n <= t->ncols) return (int)v.n - 1;
        calc_fail(c, TR("%s: la tabla '%s' tiene columnas de 1 a %d"), fn, t->name, t->ncols);
        return -1;
    }
    if (v.k == V_STR) {
        int i = col_index(t, v.s->data);
        if (i < 0) i = col_by_title(c, t, v.s->data);
        if (i >= 0) return i;
        calc_fail(c, TR("%s: la tabla '%s' no tiene la columna \"%s\""), fn, t->name, v.s->data);
        return -1;
    }
    calc_fail(c, TR("%s: columna inválida"), fn);
    return -1;
}

/* número de fila (desde 0) dado por número (1, 2...) */
static int get_row(Calc *c, Table *t, Value v, const char *fn)
{
    if (v.k == V_NUM && v.n == floor(v.n) && v.n >= 1 && v.n <= t->nrows) return (int)v.n - 1;
    if (t->nrows == 0) calc_fail(c, TR("%s: la tabla '%s' está vacía"), fn, t->name);
    else calc_fail(c, TR("%s: la tabla '%s' tiene filas de 1 a %d"), fn, t->name, t->nrows);
    return -1;
}

/* puntero a la celda (fila, columna) */
static Value *cell(Table *t, int row, int col)
{
    return &t->cells[(size_t)row * (size_t)t->ncols + (size_t)col];
}

/* 1 si la celda es igual a la clave (números iguales o textos iguales sin distinguir mayúsculas) */
static int value_match(Value cellv, Value key)
{
    if (cellv.k == V_NUM && key.k == V_NUM) return cellv.n == key.n;
    if (cellv.k == V_STR && key.k == V_STR) return ieq(cellv.s->data, key.s->data);
    return 0;
}

/* primera fila cuya columna col (o su gemela en el otro idioma) coincide con key, o -1 */
static int find_row(Table *t, int col, Value key)
{
    int other = twin_col(t, col);
    if (other < 0) other = twin_base(t, col);
    for (int i = 0; i < t->nrows; i++)
        if (value_match(*cell(t, i, col), key) || (other >= 0 && value_match(*cell(t, i, other), key))) return i;
    return -1;
}

/* 1 si la tabla está cargada o su archivo existe */
static int table_exists(Calc *c, const char *name)
{
    if (table_find(c, name)) return 1;
    char path[1024];
    table_path(c, name, path, sizeof path);
    FILE *f = calc_fopen(path, "rb");
    if (!f) return 0;
    fclose(f);
    return 1;
}

/* ---------- mostrar(tabla [, desde [, cuantas]]) ---------- */

static size_t utf8_width(const char *s)
{
    size_t n = 0;
    for (; *s; s++) if (((unsigned char)*s & 0xC0) != 0x80) n++;
    return n;
}

/* agrega s al texto que se está armando, rellenando con espacios hasta width columnas */
static int append(char **buf, size_t *len, size_t *cap, const char *s, size_t width)
{
    size_t sl = strlen(s), w = utf8_width(s), pad = width > w ? width - w : 0;
    if (*len + sl + pad + 1 > *cap) {
        size_t nc = (*len + sl + pad + 1) * 2;
        char *nb = realloc(*buf, nc);
        if (!nb) return 0;
        *buf = nb;
        *cap = nc;
    }
    memcpy(*buf + *len, s, sl);
    *len += sl;
    memset(*buf + *len, ' ', pad);
    *len += pad;
    (*buf)[*len] = '\0';
    return 1;
}

#define SHOW_MAXW 28

/* texto de una celda para mostrar() (los muy largos se recortan con …) */
static void cell_text(const Calc *c, Value v, char *buf, size_t sz)
{
    value_to_text(c, v, buf, sz, 0);
    if (utf8_width(buf) > SHOW_MAXW) {   /* recorta textos largos */
        size_t n = 0, w = 0;
        while (buf[n] && w < SHOW_MAXW - 1) { n++; while (((unsigned char)buf[n] & 0xC0) == 0x80) n++; w++; }
        snprintf(buf + n, sz - n, "…");
    }
}

/* encabezado de una columna para mostrar(): su título en el idioma de la interfaz */
static const char *show_header(Calc *c, const Table *t, int j)
{
    const char *s = title_of(c, t->name, t->cols[j], calc_get_language() == CALC_LANG_EN);
    return s ? s : t->cols[j];
}

/* mostrar(tabla): imprime count filas desde from, en columnas alineadas. Cada columna con
 * gemela en inglés se muestra una sola vez, con el texto del idioma de la interfaz */
static Value db_show(Calc *c, Table *t, int from, int count)
{
    if (!c->print_cb) return v_none();
    int to = from + count;
    if (to > t->nrows) to = t->nrows;
    size_t *w = calloc((size_t)t->ncols, sizeof *w);
    if (!w) { calc_fail(c, TR("memoria insuficiente")); return v_none(); }
    char tb[256];
    for (int j = 0; j < t->ncols; j++) {
        if (twin_base(t, j) >= 0) continue;
        w[j] = utf8_width(show_header(c, t, j));
        for (int i = from; i < to; i++) {
            cell_text(c, lang_cell(t, i, j), tb, sizeof tb);
            size_t cw = utf8_width(tb);
            if (cw > w[j]) w[j] = cw;
        }
    }
    char *line = NULL;
    size_t len = 0, cap = 0;
    int ok = 1;
    int first = 1;
    for (int j = 0; ok && j < t->ncols; j++) {
        if (twin_base(t, j) >= 0) continue;
        ok = append(&line, &len, &cap, first ? "" : " | ", 0) && append(&line, &len, &cap, show_header(c, t, j), w[j]);
        first = 0;
    }
    if (ok) c->print_cb(line, c->print_ud);
    len = 0;
    first = 1;
    for (int j = 0; ok && j < t->ncols; j++) {
        if (twin_base(t, j) >= 0) continue;
        ok = append(&line, &len, &cap, first ? "" : "-+-", 0);
        first = 0;
        for (size_t k = 0; ok && k < w[j]; k++) ok = append(&line, &len, &cap, "-", 0);
    }
    if (ok) c->print_cb(line, c->print_ud);
    for (int i = from; ok && i < to; i++) {
        len = 0;
        first = 1;
        for (int j = 0; ok && j < t->ncols; j++) {
            if (twin_base(t, j) >= 0) continue;
            cell_text(c, lang_cell(t, i, j), tb, sizeof tb);
            ok = append(&line, &len, &cap, first ? "" : " | ", 0) && append(&line, &len, &cap, tb, w[j]);
            first = 0;
        }
        if (ok) c->print_cb(line, c->print_ud);
    }
    if (ok) {
        snprintf(tb, sizeof tb, TR("(%d de %d filas)"), to > from ? to - from : 0, t->nrows);
        c->print_cb(tb, c->print_ud);
    }
    free(line);
    free(w);
    if (!ok) calc_fail(c, TR("memoria insuficiente"));
    return v_none();
}

/* ---------- API para la interfaz ---------- */

static Table *api_table(Calc *c, const char *name, char *err, size_t errsz)
{
    Str *s = str_new(name, strlen(name));
    if (!s) return NULL;
    Value v = { V_STR, 0, s, 0, NULL };
    c->failed = 0;
    c->multiline = 0;
    Table *t = get_table(c, v, "tabla");
    if (!t && err && errsz) snprintf(err, errsz, "%s", c->err);
    c->failed = 0;
    v_free(v);
    return t;
}

/* API: cantidad de filas y columnas de una tabla; 0 con el error en err si no existe */
int calc_table_size(Calc *c, const char *table, int *rows, int *cols, char *err, size_t errsz)
{
    Table *t = api_table(c, table, err, errsz);
    if (!t) return 0;
    if (rows) *rows = t->nrows;
    if (cols) *cols = t->ncols;
    return 1;
}

/* API: encabezado de la columna col (desde 0) */
int calc_table_header(Calc *c, const char *table, int col, char *buf, size_t bufsz)
{
    Table *t = api_table(c, table, NULL, 0);
    if (!t || col < 0 || col >= t->ncols) return 0;
    snprintf(buf, bufsz, "%s", t->cols[col]);
    return 1;
}

/* API: texto de la celda (fila, columna), contando desde 0 */
int calc_table_cell(Calc *c, const char *table, int row, int col, char *buf, size_t bufsz)
{
    Table *t = api_table(c, table, NULL, 0);
    if (!t || row < 0 || row >= t->nrows || col < 0 || col >= t->ncols) return 0;
    Value v = *cell(t, row, col);
    if (v.k == V_NUM && c->base != 10) snprintf(buf, bufsz, "%.15g", v.n);   /* las tablas, siempre en decimal */
    else value_to_text(c, v, buf, bufsz, 0);
    return 1;
}

/* API: 1 si la celda guarda un texto (no un número) */
int calc_table_cell_is_text(Calc *c, const char *table, int row, int col)
{
    Table *t = api_table(c, table, NULL, 0);
    if (!t || row < 0 || row >= t->nrows || col < 0 || col >= t->ncols) return 0;
    return cell(t, row, col)->k == V_STR;
}

/* número con hasta 12 cifras significativas y sin ceros de relleno (1, 0.98, 6.62607015e-34) */
static void natural_number(cnum v, char *buf, size_t sz)
{
    snprintf(buf, sz, "%.12g", v);
    if (strcmp(buf, "-0") == 0) snprintf(buf, sz, "0");
}

/* API: título de la columna col (col < 0: de la tabla) en el idioma de la interfaz; si la tabla
 * de títulos no lo tiene, el encabezado (o el nombre de la tabla) */
int calc_table_title(Calc *c, const char *table, int col, char *buf, size_t bufsz)
{
    Table *t = api_table(c, table, NULL, 0);
    if (!t || col >= t->ncols || bufsz == 0) return 0;
    const char *s = title_of(c, t->name, col < 0 ? NULL : t->cols[col], calc_get_language() == CALC_LANG_EN);
    snprintf(buf, bufsz, "%s", s ? s : col < 0 ? t->name : t->cols[col]);
    return 1;
}

/* API: columna gemela en inglés de col, o -1 */
int calc_table_twin(Calc *c, const char *table, int col)
{
    Table *t = api_table(c, table, NULL, 0);
    return t && col >= 0 && col < t->ncols ? twin_col(t, col) : -1;
}

/* API: 1 si col es la gemela en inglés de otra columna */
int calc_table_is_twin(Calc *c, const char *table, int col)
{
    Table *t = api_table(c, table, NULL, 0);
    return t && col >= 0 && col < t->ncols && twin_base(t, col) >= 0;
}

/* API: celda en el idioma de la interfaz (la gemela _en en inglés, si tiene algo), con los
 * números en formato natural */
int calc_table_cell_lang(Calc *c, const char *table, int row, int col, char *buf, size_t bufsz)
{
    Table *t = api_table(c, table, NULL, 0);
    if (!t || row < 0 || row >= t->nrows || col < 0 || col >= t->ncols || bufsz == 0) return 0;
    Value v = lang_cell(t, row, col);
    if (v.k == V_NUM) natural_number(v.n, buf, bufsz);
    else if (v.k == V_STR) snprintf(buf, bufsz, "%s", v.s->data);
    else buf[0] = 0;
    return 1;
}

/* API: celda tal como está en el archivo (sin cambiar de idioma), con los números en formato natural */
int calc_table_cell_plain(Calc *c, const char *table, int row, int col, char *buf, size_t bufsz)
{
    Table *t = api_table(c, table, NULL, 0);
    if (!t || row < 0 || row >= t->nrows || col < 0 || col >= t->ncols || bufsz == 0) return 0;
    Value v = *cell(t, row, col);
    if (v.k == V_NUM) natural_number(v.n, buf, bufsz);
    else if (v.k == V_STR) snprintf(buf, bufsz, "%s", v.s->data);
    else buf[0] = 0;
    return 1;
}

/* API: columna llamada name (encabezado o título en cualquier idioma), o -1 */
int calc_table_find_col(Calc *c, const char *table, const char *name)
{
    Table *t = api_table(c, table, NULL, 0);
    if (!t) return -1;
    int i = col_index(t, name);
    return i >= 0 ? i : col_by_title(c, t, name);
}

/* API: guarda los cambios pendientes y descarta las tablas cargadas (se vuelven a leer al usarlas) */
void calc_reload_tables(Calc *c)
{
    char err[16];
    db_flush(c, err, sizeof err);
    db_free(c);
}

/* ---------- conversión de unidades (tabla "unidades") ---------- */

enum { U_CAT, U_SYM, U_NAME, U_FACTOR, U_OFFSET, U_ALIASES, U_NAME_EN, U_NCOLS };

/* carga la tabla de unidades y busca sus columnas (unidad, categoria, factor, nombre...) */
static Table *unit_table(Calc *c, int col[U_NCOLS], const char *fn)
{
    Str *s = str_new("unidades", 8);
    if (!s) { calc_fail(c, TR("memoria insuficiente")); return NULL; }
    Value v = { V_STR, 0, s, 0, NULL };
    Table *t = get_table(c, v, fn);
    v_free(v);
    if (!t) return NULL;
    static const char *const names[U_NCOLS] = { "categoria", "unidad", "nombre", "factor", "desplazamiento", "otros", "nombre_en" };
    for (int i = 0; i < U_NCOLS; i++) {
        col[i] = -1;
        for (int j = 0; j < t->ncols; j++)
            if (ieq(t->cols[j], names[i])) col[i] = j;
        if (col[i] < 0 && i <= U_FACTOR) {
            calc_fail(c, TR("%s: a la tabla 'unidades' le falta la columna \"%s\""), fn, names[i]);
            return NULL;
        }
    }
    return t;
}

/* 1 si la celda es el texto s (any_case: sin distinguir mayúsculas) */
static int text_cell_is(Table *t, int row, int col, const char *s, int any_case)
{
    if (col < 0) return 0;
    Value v = *cell(t, row, col);
    if (v.k != V_STR) return 0;
    return any_case ? ieq(v.s->data, s) : strcmp(v.s->data, s) == 0;
}

/* ¿s es uno de los nombres alternativos (separados por espacios) de la columna otros? */
static int alias_is(Table *t, int row, int col, const char *s)
{
    if (col < 0) return 0;
    Value v = *cell(t, row, col);
    if (v.k != V_STR) return 0;
    size_t n = strlen(s);
    for (const char *p = v.s->data; *p; ) {
        while (*p == ' ') p++;
        size_t w = strcspn(p, " ");
        if (w == n && w > 0 && strncmp(p, s, n) == 0) return 1;
        p += w;
    }
    return 0;
}

/* fila de una unidad buscada por símbolo, otros nombres o nombre; error si no existe */
static int unit_row(Calc *c, Table *t, const int col[U_NCOLS], const char *u, const char *fn)
{
    for (int i = 0; i < t->nrows; i++) if (text_cell_is(t, i, col[U_SYM], u, 0)) return i;
    for (int i = 0; i < t->nrows; i++) if (alias_is(t, i, col[U_ALIASES], u)) return i;
    for (int i = 0; i < t->nrows; i++)
        if (text_cell_is(t, i, col[U_NAME], u, 1) || text_cell_is(t, i, col[U_NAME_EN], u, 1)) return i;
    calc_fail(c, TR("%s: unidad desconocida \"%s\" (vea la tabla 'unidades')"), fn, u);
    return -1;
}

/* required: el factor es obligatorio; el desplazamiento vacío vale 0 */
static int unit_number(Calc *c, Table *t, int row, int col, int required, cnum *out, const char *fn)
{
    *out = 0;
    if (col < 0) return !required;
    Value v = *cell(t, row, col);
    if (v.k == V_NUM) { *out = v.n; return 1; }
    if (!required && (v.k == V_NONE || (v.k == V_STR && v.s->len == 0))) return 1;
    calc_fail(c, TR("%s: valor no numérico en la tabla 'unidades', fila %d"), fn, row + 1);
    return 0;
}

/* convierte v de la unidad from a la unidad to (misma magnitud); 1 si pudo */
static int convert_units(Calc *c, cnum v, const char *from, const char *to, cnum *out, const char *fn)
{
    int col[U_NCOLS];
    Table *t = unit_table(c, col, fn);
    if (!t) return 0;
    int a = unit_row(c, t, col, from, fn);
    if (a < 0) return 0;
    int b = unit_row(c, t, col, to, fn);
    if (b < 0) return 0;
    Value ca = *cell(t, a, col[U_CAT]), cb = *cell(t, b, col[U_CAT]);
    if (!value_match(ca, cb)) {
        Value la = lang_cell(t, a, col[U_CAT]), lb = lang_cell(t, b, col[U_CAT]);   /* magnitudes en el idioma */
        calc_fail(c, TR("%s: no se puede convertir %s en %s (%s y %s son magnitudes distintas)"), fn, from, to,
                  la.k == V_STR ? la.s->data : "?", lb.k == V_STR ? lb.s->data : "?");
        return 0;
    }
    cnum fa, da, fb, db;
    if (!unit_number(c, t, a, col[U_FACTOR], 1, &fa, fn) || !unit_number(c, t, a, col[U_OFFSET], 0, &da, fn) ||
        !unit_number(c, t, b, col[U_FACTOR], 1, &fb, fn) || !unit_number(c, t, b, col[U_OFFSET], 0, &db, fn))
        return 0;
    if (fa == 0 || fb == 0) { calc_fail(c, TR("%s: factor cero en la tabla 'unidades'"), fn); return 0; }
    /* valor en la unidad base = valor * factor + desplazamiento. Un factor negativo indica una
     * unidad recíproca de la base (como l/100 km frente a km/l): base = |factor| / valor. */
    cnum base;
    if (fa < 0) {
        if (v == 0) { calc_fail(c, TR("%s: no se puede convertir 0 %s (unidad recíproca)"), fn, from); return 0; }
        base = -fa / v;
    } else {
        base = v * fa + da;
    }
    if (fb < 0) {
        if (base == 0) { calc_fail(c, TR("%s: el resultado en %s sería infinito"), fn, to); return 0; }
        *out = -fb / base;
    } else {
        *out = (base - db) / fb;
    }
    return 1;
}

/* API: conversión de unidades para las interfaces; 0 con el error en err */
int calc_convert(Calc *c, cnum v, const char *from, const char *to, cnum *out, char *err, size_t errsz)
{
    c->failed = 0;
    c->multiline = 0;
    int ok = convert_units(c, v, from, to, out, "convertir");
    if (!ok && err && errsz) snprintf(err, errsz, "%s", c->err);
    c->failed = 0;
    return ok;
}

/* ---------- constantes físicas (tabla "constantes") ---------- */

/* valor de la constante name de la tabla constantes: se busca por símbolo (distinguiendo
 * mayúsculas: h no es H) y después por nombre, en español o traducido (sin distinguirlas) */
static int constant_value(Calc *c, const char *name, cnum *out, const char *fn)
{
    Str *s = str_new("constantes", 10);
    if (!s) { calc_fail(c, TR("memoria insuficiente")); return 0; }
    Value tv = { V_STR, 0, s, 0, NULL };
    Table *t = get_table(c, tv, fn);
    v_free(tv);
    if (!t) return 0;
    int cs = col_index(t, "simbolo"), cn = col_index(t, "nombre"), cv = col_index(t, "valor");
    int ce = col_index(t, "nombre" TWIN_SUFFIX);
    if (cs < 0 || cv < 0) {
        calc_fail(c, TR("%s: a la tabla 'constantes' le falta la columna \"%s\""), fn, cs < 0 ? "simbolo" : "valor");
        return 0;
    }
    int row = -1;
    for (int i = 0; i < t->nrows && row < 0; i++) if (text_cell_is(t, i, cs, name, 0)) row = i;
    for (int i = 0; i < t->nrows && row < 0; i++) {
        if (text_cell_is(t, i, cn, name, 1) || text_cell_is(t, i, ce, name, 1)) row = i;
        else if (cn >= 0 && cell(t, i, cn)->k == V_STR && ieq(TR(cell(t, i, cn)->s->data), name)) row = i;
    }
    if (row < 0) { calc_fail(c, TR("%s: constante desconocida \"%s\" (vea la tabla 'constantes')"), fn, name); return 0; }
    Value v = *cell(t, row, cv);
    if (v.k != V_NUM) { calc_fail(c, TR("%s: valor no numérico en la tabla 'constantes', fila %d"), fn, row + 1); return 0; }
    *out = v.n;
    return 1;
}

/* ---------- edición de tablas desde la interfaz ---------- */

/* API: texto de la celda con todas las cifras (los números en decimal, sin el formato de pantalla) */
int calc_table_cell_exact(Calc *c, const char *table, int row, int col, char *buf, size_t bufsz)
{
    Table *t = api_table(c, table, NULL, 0);
    if (!t || row < 0 || row >= t->nrows || col < 0 || col >= t->ncols || bufsz == 0) return 0;
    Value v = *cell(t, row, col);
    if (v.k == V_NUM) format_number(v.n, '.', buf, bufsz);
    else if (v.k == V_STR) snprintf(buf, bufsz, "%s", v.s->data);
    else buf[0] = 0;
    return 1;
}

/* API: cambia una celda; el texto se guarda como número si lo es (con punto o coma decimal) */
int calc_table_set_cell(Calc *c, const char *table, int row, int col, const char *text)
{
    Table *t = api_table(c, table, NULL, 0);
    if (!t || row < 0 || row >= t->nrows || col < 0 || col >= t->ncols || !text) return 0;
    Value nv;
    cnum d;
    if (!*text) {
        nv = v_none();
    } else if (parse_number(text, ';', &d)) {   /* ';': también acepta 3,5 */
        nv = v_num(d);
    } else {
        Str *s = str_new(text, strlen(text));
        if (!s) return 0;
        Value sv = { V_STR, 0, s, 0, NULL };
        nv = sv;
    }
    Value *p = cell(t, row, col);
    v_free(*p);
    *p = nv;
    t->dirty = 1;
    return 1;
}

/* API: agrega una fila vacía al final; devuelve su número (desde 0) o -1 */
int calc_table_add_row(Calc *c, const char *table)
{
    Table *t = api_table(c, table, NULL, 0);
    if (!t || t->nrows >= DB_MAX_ROWS || !table_add_row(t)) return -1;
    t->dirty = 1;
    return t->nrows - 1;
}

/* API: borra una fila */
int calc_table_delete_row(Calc *c, const char *table, int row)
{
    Table *t = api_table(c, table, NULL, 0);
    if (!t || row < 0 || row >= t->nrows) return 0;
    for (int j = 0; j < t->ncols; j++) v_free(*cell(t, row, j));
    memmove(cell(t, row, 0), cell(t, row + 1, 0), (size_t)(t->nrows - row - 1) * (size_t)t->ncols * sizeof(Value));
    t->nrows--;
    t->dirty = 1;
    return 1;
}

/* API: escribe ya en sus archivos las tablas modificadas */
int calc_table_save(Calc *c, char *err, size_t errsz)
{
    return db_flush(c, err, errsz);
}

/* API: cambia una celda guardando siempre texto (aunque parezca un número); "" la deja vacía */
int calc_table_set_text(Calc *c, const char *table, int row, int col, const char *text)
{
    Table *t = api_table(c, table, NULL, 0);
    if (!t || row < 0 || row >= t->nrows || col < 0 || col >= t->ncols || !text) return 0;
    Value nv = v_none();
    if (*text) {
        Str *s = str_new(text, strlen(text));
        if (!s) return 0;
        Value sv = { V_STR, 0, s, 0, NULL };
        nv = sv;
    }
    Value *p = cell(t, row, col);
    v_free(*p);
    *p = nv;
    t->dirty = 1;
    return 1;
}

/* API: inserta una fila vacía en la posición at (at >= filas: al final); su número o -1 */
int calc_table_insert_row(Calc *c, const char *table, int at)
{
    Table *t = api_table(c, table, NULL, 0);
    if (!t || t->nrows >= DB_MAX_ROWS || !table_add_row(t)) return -1;
    if (at < 0 || at >= t->nrows - 1) at = t->nrows - 1;
    if (at < t->nrows - 1) {
        Value *row = cell(t, at, 0);
        memmove(row + t->ncols, row, (size_t)(t->nrows - 1 - at) * (size_t)t->ncols * sizeof *row);
        for (int j = 0; j < t->ncols; j++) row[j] = v_none();
    }
    t->dirty = 1;
    return at;
}

/* agrega a t la columna name (vacía en todas las filas); su índice o -1 si falta memoria */
static int table_add_col(Table *t, const char *name)
{
    char *nm = dupstr(name);
    char **nc = nm ? realloc(t->cols, (size_t)(t->ncols + 1) * sizeof *nc) : NULL;
    if (!nc) { free(nm); return -1; }
    t->cols = nc;
    int cap = t->caprows > 0 ? t->caprows : 1;
    Value *cells = malloc((size_t)cap * (size_t)(t->ncols + 1) * sizeof *cells);
    if (!cells) { free(nm); return -1; }
    for (int i = 0; i < t->nrows; i++) {
        memcpy(cells + (size_t)i * (size_t)(t->ncols + 1), t->cells + (size_t)i * (size_t)t->ncols,
               (size_t)t->ncols * sizeof *cells);
        cells[(size_t)i * (size_t)(t->ncols + 1) + (size_t)t->ncols] = v_none();
    }
    free(t->cells);
    t->cells = cells;
    t->caprows = cap;
    t->cols[t->ncols] = nm;
    t->dirty = 1;
    return t->ncols++;
}

/* 1 si name sirve como encabezado de una columna nueva de t (mensaje en err si no) */
static int valid_new_col(const Table *t, const char *name, char *err, size_t errsz)
{
    const char *why = NULL;
    if (!name || !*name) why = TR("falta el nombre de la columna");
    else if (strlen(name) > 60) why = TR("el nombre de la columna es demasiado largo");
    else if (strpbrk(name, "\r\n\"")) why = TR("el nombre de la columna no puede tener comillas ni saltos de línea");
    else if (col_index(t, name) >= 0) why = TR("ya hay una columna con ese nombre");
    if (why && err && errsz) snprintf(err, errsz, "%s", why);
    return why == NULL;
}

/* API: agrega una columna vacía al final; su número (desde 0) o -1 con el motivo en err */
int calc_table_add_column(Calc *c, const char *table, const char *name, char *err, size_t errsz)
{
    Table *t = api_table(c, table, err, errsz);
    if (!t) return -1;
    if (!valid_new_col(t, name, err, errsz)) return -1;
    int j = table_add_col(t, name);
    if (j < 0 && err && errsz) snprintf(err, errsz, "%s", TR("memoria insuficiente"));
    return j;
}

/* API: crea la tabla name con las columnas de la lista cols (separadas por comas) y la guarda */
int calc_table_create(Calc *c, const char *name, const char *cols, char *err, size_t errsz)
{
    Value a[MAX_NEW_COLS + 1];
    int n = 0, ok = 1;
    c->failed = 0;
    c->multiline = 0;
    a[n++] = v_none();
    Str *s = str_new(name, strlen(name));
    if (!s) return 0;
    a[0].k = V_STR;
    a[0].s = s;
    const char *p = cols;
    while (ok && *p) {
        while (*p == ' ' || *p == ',' || *p == ';') p++;
        if (!*p) break;
        const char *e = p;
        while (*e && *e != ',' && *e != ';') e++;
        const char *q = e;
        while (q > p && q[-1] == ' ') q--;
        if (n > MAX_NEW_COLS) { ok = 0; snprintf(err, errsz, "%s", TR("demasiadas columnas")); break; }
        Str *cs = str_new(p, (size_t)(q - p));
        if (!cs) { ok = 0; snprintf(err, errsz, "%s", TR("memoria insuficiente")); break; }
        a[n] = v_none();
        a[n].k = V_STR;
        a[n].s = cs;
        n++;
        p = e;
    }
    if (ok && n < 2) { ok = 0; snprintf(err, errsz, "%s", TR("escriba al menos una columna")); }
    if (ok) {
        create_table(c, a, n);
        if (c->failed) { ok = 0; snprintf(err, errsz, "%s", c->err); }
    }
    c->failed = 0;
    for (int i = 0; i < n; i++) v_free(a[i]);
    if (ok) {
        Table *t = table_find(c, name);
        ok = t && table_save(c, t, err, errsz);
    }
    return ok;
}

/* API: escribe en datos/columnas.csv el título de la tabla (col NULL o "") o de su columna col, en
 * español y en inglés (creando el archivo de títulos si no existe), y lo guarda */
int calc_table_set_title(Calc *c, const char *table, const char *col, const char *es, const char *en,
                         char *err, size_t errsz)
{
    c->failed = 0;
    c->multiline = 0;
    if (!col) col = "";
    titles_load(c);
    Table *m = table_find(c, TITLES_TABLE);
    if (!m) {
        static const char *const heads[] = { TITLES_TABLE, "tabla", "columna", "titulo", "titulo" TWIN_SUFFIX };
        Value a[5];
        for (int i = 0; i < 5; i++) {
            a[i] = v_none();
            Str *s = str_new(heads[i], strlen(heads[i]));
            if (s) { a[i].k = V_STR; a[i].s = s; }
        }
        create_table(c, a, 5);
        for (int i = 0; i < 5; i++) v_free(a[i]);
        if (c->failed) { snprintf(err, errsz, "%s", c->err); c->failed = 0; return 0; }
        m = table_find(c, TITLES_TABLE);
        if (!m) return 0;
    }
    int ct = col_index(m, "tabla"), cc = col_index(m, "columna"), ce = col_index(m, "titulo");
    if (ct < 0 || cc < 0 || ce < 0) {
        snprintf(err, errsz, "%s", TR("la tabla de títulos no tiene las columnas tabla, columna y titulo"));
        return 0;
    }
    int cn = col_index(m, "titulo" TWIN_SUFFIX);
    if (cn < 0 && (cn = table_add_col(m, "titulo" TWIN_SUFFIX)) < 0) return 0;
    int row = -1;
    for (int i = 0; i < m->nrows && row < 0; i++)
        if (ieq(text_of(m, i, ct), table) && ieq(text_of(m, i, cc), col)) row = i;
    if (row < 0) {
        if (!table_add_row(m)) return 0;
        row = m->nrows - 1;
    }
    const char *vals[4];
    int idx[4] = { ct, cc, ce, cn };
    vals[0] = table; vals[1] = col; vals[2] = es ? es : ""; vals[3] = en ? en : "";
    for (int k = 0; k < 4; k++) {
        Value nv = v_none();
        if (vals[k][0]) {
            Str *s = str_new(vals[k], strlen(vals[k]));
            if (!s) return 0;
            nv.k = V_STR;
            nv.s = s;
        }
        Value *p = cell(m, row, idx[k]);
        v_free(*p);
        *p = nv;
    }
    m->dirty = 1;
    return table_save(c, m, err, errsz);
}

/* API: 1 si la tabla tiene cambios que aún no se pudieron guardar */
int calc_table_dirty(Calc *c, const char *table)
{
    Table *t = table_find(c, table);
    return t && t->dirty;
}

/* API: 1 si el archivo de la tabla cambió desde que se leyó o se guardó (p. ej. en Excel) */
int calc_table_changed_on_disk(Calc *c, const char *table)
{
    Table *t = table_find(c, table);
    if (!t) return 0;
    char path[1024];
    table_path(c, t->name, path, sizeof path);
    long long now = calc_file_mtime(path);
    return now != -1 && now != t->mtime;
}

/* API: el usuario se queda con lo cargado aunque el archivo cambió fuera: esa versión del archivo
 * deja de contar como cambio (el próximo guardado la reemplaza); otro cambio sí se nota */
void calc_table_keep_loaded(Calc *c, const char *table)
{
    Table *t = table_find(c, table);
    if (!t) return;
    char path[1024];
    table_path(c, t->name, path, sizeof path);
    t->mtime = calc_file_mtime(path);
}

/* API: descarta la tabla cargada sin guardarla; se vuelve a leer del archivo al usarla. Si es la
 * tabla de títulos, se descartan todas (las demás se guardan antes), porque se carga primero */
void calc_table_forget(Calc *c, const char *table)
{
    if (strcmp(table, TITLES_TABLE) == 0) {
        Table *m = table_find(c, TITLES_TABLE);
        if (m) m->dirty = 0;
        calc_reload_tables(c);
        return;
    }
    Table *t = table_find(c, table);
    if (!t) return;
    long i = (long)(t - c->tables);
    table_clear(t);
    memmove(&c->tables[i], &c->tables[i + 1], (size_t)(c->ntables - i - 1) * sizeof *t);
    c->ntables--;
}

/* API: guarda ya una tabla (si tiene cambios); 0 con el error en err */
int calc_table_save_one(Calc *c, const char *table, char *err, size_t errsz)
{
    Table *t = table_find(c, table);
    if (!t || !t->dirty) return 1;
    return table_save(c, t, err, errsz);
}

/* API: valor de una constante de la tabla constantes (por símbolo o nombre) */
int calc_constant(Calc *c, const char *name, cnum *out, char *err, size_t errsz)
{
    c->failed = 0;
    c->multiline = 0;
    int ok = constant_value(c, name, out, "constante");
    if (!ok && err && errsz) snprintf(err, errsz, "%s", c->err);
    c->failed = 0;
    return ok;
}

/* ---------- funciones del lenguaje ---------- */

typedef struct { const char *name; int minargs, maxargs; } DbFn;

static const DbFn DB_FUNCS[] = {
    { "filas", 1, 1 },       { "columnas", 1, 1 },     { "columna", 2, 2 },
    { "dato", 3, 3 },        { "buscar", 4, 4 },       { "buscar_fila", 3, 3 },
    { "poner", 4, 4 },       { "agregar", 2, -1 },     { "borrar_fila", 2, 2 },
    { "crear_tabla", 2, -1 }, { "existe_tabla", 1, 1 }, { "mostrar", 1, 3 },
    { "convertir", 3, 3 },   { "constante", 1, 1 },
    { NULL, 0, 0 }
};

/* nombres en inglés de las mismas funciones (rows y columns ya son de las matrices) */
static const struct { const char *en, *es; } DB_ALIASES[] = {
    { "table_rows", "filas" },      { "table_columns", "columnas" }, { "column_name", "columna" },
    { "cell_value", "dato" },       { "lookup", "buscar" },          { "lookup_row", "buscar_fila" },
    { "set_cell", "poner" },        { "add_row", "agregar" },        { "delete_row", "borrar_fila" },
    { "create_table", "crear_tabla" }, { "table_exists", "existe_tabla" }, { "show_table", "mostrar" },
    { "convert", "convertir" },     { "constant", "constante" },
    { NULL, NULL }
};

/* nombre en español de una función de tablas escrita en inglés (o el mismo nombre) */
static const char *db_canonical(const char *name)
{
    for (int i = 0; DB_ALIASES[i].en; i++)
        if (strcmp(DB_ALIASES[i].en, name) == 0) return DB_ALIASES[i].es;
    return name;
}

/* 1 si name es una función de la base de datos (buscar, dato, crear_tabla... o lookup...) */
int db_is_builtin(const char *name)
{
    name = db_canonical(name);
    for (int i = 0; DB_FUNCS[i].name; i++)
        if (strcmp(DB_FUNCS[i].name, name) == 0) return 1;
    return 0;
}

/* crear_tabla(nombre, "col1", "col2", ...): crea una tabla vacía con esos encabezados */
static Value create_table(Calc *c, const Value *a, int n)
{
    const char *name = arg_text(c, a[0], "crear_tabla", TR("el nombre de la tabla"));
    if (!name) return v_none();
    if (!valid_table_name(name)) {
        calc_fail(c, TR("crear_tabla: nombre inválido \"%s\" (use letras, números, '_' o '-')"), name);
        return v_none();
    }
    if (table_exists(c, name)) { calc_fail(c, TR("crear_tabla: la tabla '%s' ya existe"), name); return v_none(); }
    for (int i = 1; i < n; i++) {
        const char *col = arg_text(c, a[i], "crear_tabla", TR("cada nombre de columna"));
        if (!col) return v_none();
        if (!*col || strchr(col, '\n')) { calc_fail(c, TR("crear_tabla: nombre de columna inválido")); return v_none(); }
        for (int j = 1; j < i; j++)
            if (ieq(a[j].s->data, col)) { calc_fail(c, TR("crear_tabla: columna repetida \"%s\""), col); return v_none(); }
    }
    Table *t = table_slot(c);
    if (!t) { calc_fail(c, TR("memoria insuficiente")); return v_none(); }
    t->sep = ',';
    t->dirty = 1;
    t->mtime = -1;
    t->name = dupstr(name);
    t->cols = calloc((size_t)(n - 1), sizeof *t->cols);
    int ok = t->name && t->cols;
    for (int i = 1; ok && i < n; i++) {
        if (!(t->cols[i - 1] = dupstr(a[i].s->data))) ok = 0;
        t->ncols = i;
    }
    if (!ok) { table_clear(t); calc_fail(c, TR("memoria insuficiente")); return v_none(); }
    c->ntables++;
    return v_num(t->ncols);
}

/* ejecuta una función de la base de datos con sus argumentos */
Value db_call(Calc *c, const char *call, const Value *a, int n)
{
    const char *name = db_canonical(call);   /* call: como lo escribió el usuario, para los mensajes */
    for (int i = 0; i < n; i++)
        if (a[i].k == V_CPLX || a[i].k == V_MAT) {
            calc_fail(c, TR("%s: las tablas sólo guardan números reales y textos"), call);
            return v_none();
        }
    const DbFn *fn = NULL;
    for (int i = 0; DB_FUNCS[i].name; i++)
        if (strcmp(DB_FUNCS[i].name, name) == 0) fn = &DB_FUNCS[i];
    if (!fn) { calc_fail(c, TR("función no definida: %s"), call); return v_none(); }
    if (n < fn->minargs || (fn->maxargs >= 0 && n > fn->maxargs)) {
        calc_fail(c, TR("número de argumentos incorrecto para %s"), call);
        return v_none();
    }

    if (!strcmp(name, "crear_tabla")) return create_table(c, a, n);
    if (!strcmp(name, "convertir")) {
        if (a[0].k != V_NUM) { calc_fail(c, TR("convertir: el primer argumento debe ser un número")); return v_none(); }
        const char *from = arg_text(c, a[1], call, TR("la unidad de origen"));
        const char *to = from ? arg_text(c, a[2], call, TR("la unidad de destino")) : NULL;
        cnum r;
        if (!to || !convert_units(c, a[0].n, from, to, &r, call)) return v_none();
        return v_num(r);
    }
    if (!strcmp(name, "constante")) {
        const char *cn = arg_text(c, a[0], call, TR("el nombre de la constante"));
        cnum r;
        if (!cn || !constant_value(c, cn, &r, call)) return v_none();
        return v_num(r);
    }
    if (!strcmp(name, "existe_tabla")) {
        const char *tn = arg_text(c, a[0], call, TR("el nombre de la tabla"));
        if (!tn) return v_none();
        return v_num(valid_table_name(tn) && table_exists(c, tn));
    }

    Table *t = get_table(c, a[0], call);
    if (!t) return v_none();

    if (!strcmp(name, "filas"))    return v_num(t->nrows);
    if (!strcmp(name, "columnas")) return v_num(t->ncols);

    if (!strcmp(name, "columna")) {
        int col = get_col(c, t, a[1], call);
        if (col < 0) return v_none();
        Str *s = str_new(t->cols[col], strlen(t->cols[col]));
        if (!s) { calc_fail(c, TR("memoria insuficiente")); return v_none(); }
        Value v = { V_STR, 0, s, 0, NULL };
        return v;
    }

    if (!strcmp(name, "dato")) {
        int row = get_row(c, t, a[1], call);
        int col = row < 0 ? -1 : get_col(c, t, a[2], call);
        if (col < 0) return v_none();
        return v_copy(*cell(t, row, col));
    }

    if (!strcmp(name, "buscar") || !strcmp(name, "buscar_fila")) {
        int key = get_col(c, t, a[1], call);
        if (key < 0) return v_none();
        if (a[2].k == V_NONE) { calc_fail(c, TR("%s: el valor buscado está vacío"), call); return v_none(); }
        int row = find_row(t, key, a[2]);
        if (!strcmp(name, "buscar_fila")) return v_num(row + 1);   /* 0 si no está */
        int res = get_col(c, t, a[3], call);
        if (res < 0) return v_none();
        if (row < 0) {
            char kb[128];
            value_to_text(c, a[2], kb, sizeof kb, 1);
            calc_fail(c, TR("buscar: no se encontró %s en la columna \"%s\" de la tabla '%s'"), kb, t->cols[key], t->name);
            return v_none();
        }
        return v_copy(*cell(t, row, res));
    }

    if (!strcmp(name, "poner")) {
        int row = get_row(c, t, a[1], call);
        int col = row < 0 ? -1 : get_col(c, t, a[2], call);
        if (col < 0) return v_none();
        Value *p = cell(t, row, col);
        v_free(*p);
        *p = v_copy(a[3]);
        t->dirty = 1;
        return v_copy(a[3]);
    }

    if (!strcmp(name, "agregar")) {
        if (n - 1 > t->ncols) {
            calc_fail(c, TR("agregar: la tabla '%s' tiene %d columnas y se dieron %d valores"), t->name, t->ncols, n - 1);
            return v_none();
        }
        if (t->nrows >= DB_MAX_ROWS || !table_add_row(t)) { calc_fail(c, TR("agregar: no se pudo agregar la fila")); return v_none(); }
        for (int j = 0; j < n - 1; j++) *cell(t, t->nrows - 1, j) = v_copy(a[j + 1]);
        t->dirty = 1;
        return v_num(t->nrows);
    }

    if (!strcmp(name, "borrar_fila")) {
        int row = get_row(c, t, a[1], call);
        if (row < 0) return v_none();
        for (int j = 0; j < t->ncols; j++) v_free(*cell(t, row, j));
        memmove(cell(t, row, 0), cell(t, row + 1, 0),
                (size_t)(t->nrows - row - 1) * (size_t)t->ncols * sizeof(Value));
        t->nrows--;
        t->dirty = 1;
        return v_num(t->nrows);
    }

    if (!strcmp(name, "mostrar")) {
        cnum from = 1, count = 20;
        if (n >= 2) { if (a[1].k != V_NUM) { calc_fail(c, TR("mostrar: 'desde' debe ser un número")); return v_none(); } from = a[1].n; }
        if (n >= 3) { if (a[2].k != V_NUM) { calc_fail(c, TR("mostrar: 'cuántas' debe ser un número")); return v_none(); } count = a[2].n; }
        if (from < 1) from = 1;
        if (from > (cnum)t->nrows + 1) from = (cnum)t->nrows + 1;
        if (count < 0) count = 0;
        if (count > DB_MAX_ROWS) count = DB_MAX_ROWS;
        return db_show(c, t, (int)from - 1, (int)count);
    }

    calc_fail(c, TR("función no definida: %s"), call);
    return v_none();
}
