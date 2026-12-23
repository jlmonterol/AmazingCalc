/* db.c — base de datos de tablas.
 *
 * Todas las tablas están en un solo archivo SQLite: datos/amazingcalc.db.
 *   - cada tabla se carga en memoria la primera vez que se usa y las modificadas se guardan
 *     al terminar cada evaluación (db_flush), cada una en una transacción: nunca queda a medias;
 *   - las celdas son números, textos o nada (las columnas no tienen tipo fijo);
 *   - la tabla oculta _versions cuenta los guardados de cada tabla, para notar los cambios hechos
 *     por otro AmazingCalc abierto a la vez;
 *   - las tablas se pueden importar de archivos CSV y exportar a CSV (separador ',' o ';', con ';'
 *     se acepta la coma decimal), y la función sql() hace consultas de sólo lectura.
 *
 * Nombres y tablas bilingües:
 *   - las tablas que trae el programa tienen nombres en inglés (elements, foods, name, protein...);
 *   - la columna X_es es el texto en español de la columna X (name / name_es); una celda de X_es
 *     vacía significa "igual que en inglés". Las tablas hechas con AmazingCalc 1.1 o antes usan la
 *     convención contraria, X en español y X_en en inglés, y siguen funcionando igual;
 *   - la tabla _titles (table, column, title, title_es, alias_es) da el título de cada tabla y de
 *     cada columna en los dos idiomas, y su nombre en español de versiones anteriores
 *     (elementos, nombre...), que se sigue aceptando: dato("elementos", 79, "nombre") es "Oro";
 *   - una columna se puede nombrar por su encabezado, por su nombre en español o por su título en
 *     cualquiera de los dos idiomas; una tabla, por su nombre, su nombre en español o su título;
 *   - buscar() busca el valor en la columna y en su gemela, así sirve el nombre en cualquier idioma.
 */
#include "internal.h"
#include "sqlite3.h"

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define DB_MAX_ROWS 1000000
#define DB_FILE "amazingcalc.db"
#define TWIN_ES "_es"              /* gemela en español (tablas de la 1.2 en adelante) */
#define TWIN_EN "_en"              /* gemela en inglés (tablas de la 1.1 y anteriores) */
#define TITLES_TABLE "_titles"     /* títulos de tablas y columnas en los dos idiomas */
#define VERSIONS_TABLE "_versions" /* cuántas veces se guardó cada tabla */
#define SQL_MAX_ROWS 2000          /* filas que muestra sql() */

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

/* carpeta donde está la base (la elegida o "datos") */
static const char *data_dir(const Calc *c)
{
    return c->data_dir ? c->data_dir : "datos";
}

/* 1 si el nombre de tabla sólo tiene letras, dígitos, _ y - (internal: también los que empiezan
 * con '_', reservados para las tablas internas como _titles) */
static int valid_name(const char *s, int internal)
{
    size_t n = 0;
    if (s[0] == '_' && !internal) return 0;
    for (; s[n]; n++)
        if (!(isalnum((unsigned char)s[n]) || s[n] == '_' || s[n] == '-')) return 0;
    return n > 0 && n <= 60;
}

static int valid_table_name(const char *s) { return valid_name(s, 1); }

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

/* libera las tablas y cierra la base */
void db_close(Calc *c)
{
    db_free(c);
    if (c->sqldb) sqlite3_close((sqlite3 *)c->sqldb);
    c->sqldb = NULL;
}

/* ---------- la base SQLite ---------- */

/* conexión con datos/amazingcalc.db, abriéndola (o creándola vacía) si hace falta; NULL con el
 * error en err */
static sqlite3 *db_open(Calc *c, char *err, size_t errsz)
{
    if (c->sqldb) return (sqlite3 *)c->sqldb;
    char path[1100];
    calc_mkdir(data_dir(c));
    snprintf(path, sizeof path, "%s/%s", data_dir(c), DB_FILE);
    sqlite3 *db = NULL;
    if (sqlite3_open_v2(path, &db, SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE, NULL) != SQLITE_OK) {
        if (err && errsz) snprintf(err, errsz, TR("no se pudo abrir la base de datos %s: %s"), path, db ? sqlite3_errmsg(db) : "?");
        sqlite3_close(db);
        return NULL;
    }
    sqlite3_busy_timeout(db, 3000);   /* otro AmazingCalc puede estar guardando */
    c->sqldb = db;
    return db;
}

/* identificador entre comillas dobles para SQL ("" dentro), en buf */
static void sql_ident(const char *s, char *buf, size_t sz)
{
    size_t n = 0;
    if (sz < 3) { if (sz) buf[0] = 0; return; }
    buf[n++] = '"';
    for (; *s && n + 3 < sz; s++) {
        if (*s == '"') buf[n++] = '"';
        buf[n++] = *s;
    }
    buf[n++] = '"';
    buf[n] = 0;
}

/* nombre real (con sus mayúsculas) de la tabla name de la base, sin distinguir mayúsculas; 0 si no está */
static int db_table_name(Calc *c, const char *name, char *out, size_t sz)
{
    sqlite3 *db = db_open(c, NULL, 0);
    if (!db) return 0;
    sqlite3_stmt *st;
    int found = 0;
    if (sqlite3_prepare_v2(db, "SELECT name FROM sqlite_master WHERE type = 'table' AND name = ?1 COLLATE NOCASE",
                           -1, &st, NULL) != SQLITE_OK) return 0;
    sqlite3_bind_text(st, 1, name, -1, SQLITE_TRANSIENT);
    if (sqlite3_step(st) == SQLITE_ROW) {
        snprintf(out, sz, "%s", (const char *)sqlite3_column_text(st, 0));
        found = 1;
    }
    sqlite3_finalize(st);
    return found;
}

/* número de veces que se guardó la tabla (0 si nunca desde que existe _versions) */
static long long db_table_version(Calc *c, const char *name)
{
    sqlite3 *db = db_open(c, NULL, 0);
    if (!db) return -1;
    sqlite3_stmt *st;
    long long v = 0;
    if (sqlite3_prepare_v2(db, "SELECT n FROM " VERSIONS_TABLE " WHERE name = ?1", -1, &st, NULL) != SQLITE_OK) return 0;
    sqlite3_bind_text(st, 1, name, -1, SQLITE_TRANSIENT);
    if (sqlite3_step(st) == SQLITE_ROW) v = sqlite3_column_int64(st, 0);
    sqlite3_finalize(st);
    return v;
}

/* agrega una fila vacía al final de la tabla; 0 si falta memoria */
static int table_add_row(Table *t)
{
    if (t->nrows == t->caprows) {
        int nc = t->caprows ? t->caprows * 2 : 32;
        Value *nv = realloc(t->cells, (size_t)nc * (size_t)(t->ncols ? t->ncols : 1) * sizeof *nv);
        if (!nv) return 0;
        t->cells = nv;
        t->caprows = nc;
    }
    Value *row = t->cells + (size_t)t->nrows * (size_t)t->ncols;
    for (int i = 0; i < t->ncols; i++) row[i] = v_none();
    t->nrows++;
    return 1;
}

/* valor de una columna de una fila leída con SQLite */
static Value sql_value(Calc *c, sqlite3_stmt *st, int j)
{
    switch (sqlite3_column_type(st, j)) {
    case SQLITE_INTEGER: return v_num((cnum)sqlite3_column_int64(st, j));
    case SQLITE_FLOAT:   return v_num(sqlite3_column_double(st, j));
    case SQLITE_NULL:    return v_none();
    default: {
        const char *txt = (const char *)sqlite3_column_text(st, j);
        int n = sqlite3_column_bytes(st, j);
        Str *s = str_new(txt ? txt : "", (size_t)n);
        if (!s) { calc_fail(c, TR("memoria insuficiente")); return v_none(); }
        Value v = { V_STR, 0, s, 0, NULL };
        return v;
    }
    }
}

/* lee la tabla name de la conexión db: sus columnas y sus filas en el orden en que se guardaron */
static int table_read(Calc *c, sqlite3 *db, Table *t, const char *name)
{
    char q[200], id[140];
    sql_ident(name, id, sizeof id);
    snprintf(q, sizeof q, "SELECT * FROM %s ORDER BY rowid", id);
    sqlite3_stmt *st;
    if (sqlite3_prepare_v2(db, q, -1, &st, NULL) != SQLITE_OK) {
        calc_fail(c, TR("no existe la tabla '%s'"), name);
        return 0;
    }
    t->sep = ',';
    t->mtime = db == c->sqldb ? db_table_version(c, name) : -1;
    int n = sqlite3_column_count(st), ok = 1;
    t->cols = calloc((size_t)(n > 0 ? n : 1), sizeof *t->cols);
    if (!t->cols) ok = 0;
    for (int j = 0; ok && j < n; j++) {
        const char *cn = sqlite3_column_name(st, j);
        if (!(t->cols[j] = dupstr(cn ? cn : "?"))) ok = 0;
        else t->ncols = j + 1;
    }
    int rc;
    while (ok && (rc = sqlite3_step(st)) == SQLITE_ROW) {
        if (t->nrows >= DB_MAX_ROWS || !table_add_row(t)) { ok = 0; break; }
        Value *row = t->cells + (size_t)(t->nrows - 1) * (size_t)t->ncols;
        for (int j = 0; j < t->ncols; j++) row[j] = sql_value(c, st, j);
        if (c->failed) ok = 0;
    }
    if (ok && rc != SQLITE_DONE) {
        calc_fail(c, TR("error al leer la tabla '%s': %s"), name, sqlite3_errmsg(db));
        ok = 0;
    }
    sqlite3_finalize(st);
    if (!ok && !c->failed) calc_fail(c, TR("memoria insuficiente"));
    return ok;
}

/* lee la tabla name de la base */
static int table_load(Calc *c, Table *t, const char *name)
{
    char err[300] = "";
    sqlite3 *db = db_open(c, err, sizeof err);
    if (!db) { calc_fail(c, "%s", err); return 0; }
    return table_read(c, db, t, name);
}

/* ejecuta una orden SQL sin resultados; 0 con el error en err */
static int sql_exec(sqlite3 *db, const char *q, char *err, size_t errsz)
{
    char *msg = NULL;
    if (sqlite3_exec(db, q, NULL, NULL, &msg) == SQLITE_OK) return 1;
    if (err && errsz) snprintf(err, errsz, "%s", msg ? msg : sqlite3_errmsg(db));
    sqlite3_free(msg);
    return 0;
}

/* escribe la tabla en la base, entera (columnas, filas y su versión), dentro de la transacción
 * que esté abierta; 0 con el error de SQLite en dberr */
static int table_write(sqlite3 *db, const Table *t, char *dberr, size_t dbsz)
{
    char id[140];
    sql_ident(t->name, id, sizeof id);
    size_t qcap = 64 + strlen(id) * 2 + (size_t)t->ncols * 140;
    char *q = malloc(qcap);
    if (!q) { snprintf(dberr, dbsz, "%s", TR("memoria insuficiente")); return 0; }
    int ok = 1;
    {
        snprintf(q, qcap, "DROP TABLE IF EXISTS %s", id);
        ok = sql_exec(db, q, dberr, dbsz);
    }
    if (ok) {   /* columnas sin tipo: cada celda guarda un número, un texto o nada */
        size_t n = (size_t)snprintf(q, qcap, "CREATE TABLE %s (", id);
        for (int j = 0; j < t->ncols && n < qcap; j++) {
            char cid[140];
            sql_ident(t->cols[j], cid, sizeof cid);
            n += (size_t)snprintf(q + n, qcap - n, "%s%s", j ? ", " : "", cid);
        }
        if (n < qcap) snprintf(q + n, qcap - n, ")");
        ok = sql_exec(db, q, dberr, dbsz);
    }
    sqlite3_stmt *st = NULL;
    if (ok && t->ncols > 0) {
        size_t n = (size_t)snprintf(q, qcap, "INSERT INTO %s VALUES (", id);
        for (int j = 0; j < t->ncols && n < qcap; j++) n += (size_t)snprintf(q + n, qcap - n, "%s?", j ? ", " : "");
        if (n < qcap) snprintf(q + n, qcap - n, ")");
        ok = sqlite3_prepare_v2(db, q, -1, &st, NULL) == SQLITE_OK;
        for (int i = 0; ok && i < t->nrows; i++) {
            const Value *row = t->cells + (size_t)i * (size_t)t->ncols;
            sqlite3_reset(st);
            for (int j = 0; j < t->ncols; j++) {
                if (row[j].k == V_NUM) {
                    cnum v = row[j].n;
                    if (v == floor(v) && fabs(v) < 9007199254740992.0 && !(v == 0 && signbit(v))) sqlite3_bind_int64(st, j + 1, (sqlite3_int64)v);
                    else sqlite3_bind_double(st, j + 1, v);
                } else if (row[j].k == V_STR) {
                    sqlite3_bind_text(st, j + 1, row[j].s->data, (int)row[j].s->len, SQLITE_TRANSIENT);
                } else {
                    sqlite3_bind_null(st, j + 1);
                }
            }
            ok = sqlite3_step(st) == SQLITE_DONE;
        }
        if (!ok) snprintf(dberr, dbsz, "%s", sqlite3_errmsg(db));
        sqlite3_finalize(st);
    }
    if (ok) ok = sql_exec(db, "CREATE TABLE IF NOT EXISTS " VERSIONS_TABLE " (name TEXT PRIMARY KEY, n INTEGER)", dberr, dbsz);
    if (ok) {
        sqlite3_stmt *vs;
        ok = sqlite3_prepare_v2(db, "INSERT INTO " VERSIONS_TABLE " VALUES (?1, 1) ON CONFLICT(name) DO UPDATE SET n = n + 1",
                                -1, &vs, NULL) == SQLITE_OK;
        if (ok) {
            sqlite3_bind_text(vs, 1, t->name, -1, SQLITE_TRANSIENT);
            ok = sqlite3_step(vs) == SQLITE_DONE;
            sqlite3_finalize(vs);
        }
        if (!ok) snprintf(dberr, dbsz, "%s", sqlite3_errmsg(db));
    }
    free(q);
    return ok;
}

/* guarda la tabla en la base, entera y en una transacción (columnas, filas y su versión) */
static int table_save(Calc *c, Table *t, char *err, size_t errsz)
{
    sqlite3 *db = db_open(c, err, errsz);
    if (!db) return 0;
    char dberr[300] = "";
    int ok = sql_exec(db, "BEGIN IMMEDIATE", dberr, sizeof dberr) && table_write(db, t, dberr, sizeof dberr);
    if (ok) ok = sql_exec(db, "COMMIT", dberr, sizeof dberr);
    if (!ok) sql_exec(db, "ROLLBACK", NULL, 0);
    if (!ok) { snprintf(err, errsz, TR("no se pudo guardar la tabla '%s': %s"), t->name, dberr); return 0; }
    t->dirty = 0;
    t->mtime = db_table_version(c, t->name);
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

/* ---------- lectura y escritura de CSV (importar y exportar) ---------- */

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

/* lee el archivo CSV path en t (vacía): la primera línea son los encabezados y el resto las filas */
static int csv_load(Calc *c, Table *t, const char *name, const char *path)
{
    size_t len;
    char *src = calc_read_file(path, &len);
    if (!src) { calc_fail(c, TR("no se pudo leer el archivo %s"), path); return 0; }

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

/* escribe la tabla t en el archivo CSV path con el separador sep (con ';', coma decimal y la
 * marca BOM para que Excel en español la abra bien) */
static int csv_save(const Table *t, const char *path, char sep, char *err, size_t errsz)
{
    FILE *f = calc_fopen(path, "wb");
    if (!f) { snprintf(err, errsz, TR("no se pudo crear el archivo %s"), path); return 0; }
    if (sep == ';') fputs("\xEF\xBB\xBF", f);
    Str *tmp;
    for (int j = 0; j < t->ncols; j++) {
        if (j) fputc(sep, f);
        tmp = str_new(t->cols[j], strlen(t->cols[j]));
        if (tmp) { write_text(f, tmp, sep); free(tmp); }
    }
    fputc('\n', f);
    for (int i = 0; i < t->nrows; i++) {
        const Value *row = t->cells + (size_t)i * (size_t)t->ncols;
        for (int j = 0; j < t->ncols; j++) {
            if (j) fputc(sep, f);
            if (row[j].k == V_NUM) {
                char buf[64];
                format_number(row[j].n, sep, buf, sizeof buf);
                fputs(buf, f);
            } else if (row[j].k == V_STR) {
                write_text(f, row[j].s, sep);
            }
        }
        fputc('\n', f);
    }
    int ok = !ferror(f);
    if (fclose(f) != 0) ok = 0;
    if (!ok) { snprintf(err, errsz, TR("error al escribir %s"), path); return 0; }
    return 1;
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

/* tabla ya cargada con ese nombre (sin distinguir mayúsculas), o NULL */
static Table *table_find(Calc *c, const char *name)
{
    for (int i = 0; i < c->ntables; i++)
        if (ieq(c->tables[i].name, name)) return &c->tables[i];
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

/* columna name + suffix, o -1 */
static int col_suffix(const Table *t, const char *name, const char *suffix)
{
    char buf[300];
    snprintf(buf, sizeof buf, "%s%s", name, suffix);
    return col_index(t, buf);
}

/* gemela de col en el otro idioma (X -> X_es, o X -> X_en en las tablas de la 1.1), o -1 */
static int twin_col(const Table *t, int col)
{
    int tw = col_suffix(t, t->cols[col], TWIN_ES);
    return tw >= 0 ? tw : col_suffix(t, t->cols[col], TWIN_EN);
}

/* si col es la gemela de otra columna (X_es o X_en), el índice de esa otra; si no, -1 */
static int twin_base(const Table *t, int col)
{
    size_t n = strlen(t->cols[col]), k = 3;
    if (n <= k || !(ieq(t->cols[col] + n - k, TWIN_ES) || ieq(t->cols[col] + n - k, TWIN_EN))) return -1;
    char buf[300];
    snprintf(buf, sizeof buf, "%.*s", (int)(n - k), t->cols[col]);
    return col_index(t, buf);
}

/* columna que tiene el texto de col en el idioma de la interfaz: su gemela X_es en español o
 * X_en en inglés, si la tiene; si no, col */
static int lang_col(const Table *t, int col)
{
    int tw = col_suffix(t, t->cols[col], calc_get_language() == CALC_LANG_EN ? TWIN_EN : TWIN_ES);
    return tw >= 0 ? tw : col;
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
    char real[128];
    if (!db_table_name(c, TITLES_TABLE, real, sizeof real)) return;
    Str *s = str_new(TITLES_TABLE, strlen(TITLES_TABLE));
    if (!s) return;
    Value v = { V_STR, 0, s, 0, NULL };
    if (!get_table(c, v, "titles")) c->failed = 0;   /* una tabla de títulos dañada no impide nada */
    v_free(v);
}

/* columnas de la tabla de títulos */
typedef struct { int table, column, title, title_es, alias_es; } TitleCols;

static Table *titles(Calc *c, TitleCols *tc)
{
    Table *m = table_find(c, TITLES_TABLE);
    if (!m) return NULL;
    tc->table = col_index(m, "table");
    tc->column = col_index(m, "column");
    tc->title = col_index(m, "title");
    tc->title_es = col_index(m, "title" TWIN_ES);
    tc->alias_es = col_index(m, "alias" TWIN_ES);
    return tc->table >= 0 && tc->column >= 0 ? m : NULL;
}

/* título de la columna col de la tabla table (col NULL: de la tabla misma) en inglés (en = 1)
 * o en español; NULL si la tabla de títulos no lo tiene */
static const char *title_of(Calc *c, const char *table, const char *col, int en)
{
    TitleCols tc;
    Table *m = titles(c, &tc);
    if (!m) return NULL;
    for (int i = 0; i < m->nrows; i++) {
        if (!ieq(text_of(m, i, tc.table), table)) continue;
        const char *cv = text_of(m, i, tc.column);
        if (col ? !ieq(cv, col) : cv[0] != 0) continue;
        const char *tn = text_of(m, i, tc.title), *te = text_of(m, i, tc.title_es);
        const char *want = en ? tn : te, *other = en ? te : tn;
        return want[0] ? want : other[0] ? other : NULL;
    }
    return NULL;
}

/* columna de t nombrada por su nombre en español de versiones anteriores ("nombre" -> name_es), o -1 */
static int col_by_alias(Calc *c, const Table *t, const char *s)
{
    TitleCols tc;
    Table *m = titles(c, &tc);
    if (!m || tc.alias_es < 0) return -1;
    for (int i = 0; i < m->nrows; i++) {
        const char *col = text_of(m, i, tc.column);
        if (col[0] && ieq(text_of(m, i, tc.table), t->name) && ieq(text_of(m, i, tc.alias_es), s)) return col_index(t, col);
    }
    return -1;
}

/* columna nombrada por su título: el español lleva a la gemela X_es (o a X en las tablas de la
 * 1.1) y el inglés a X (o a la gemela X_en), para leer el dato en ese idioma; -1 si ninguno coincide */
static int col_by_title(Calc *c, const Table *t, const char *s)
{
    for (int j = 0; j < t->ncols; j++) {
        const char *es = title_of(c, t->name, t->cols[j], 0);
        if (es && ieq(es, s)) {
            int tw = col_suffix(t, t->cols[j], TWIN_ES);
            return tw >= 0 ? tw : j;
        }
    }
    for (int j = 0; j < t->ncols; j++) {
        const char *en = title_of(c, t->name, t->cols[j], 1);
        if (en && ieq(en, s)) {
            int tw = col_suffix(t, t->cols[j], TWIN_EN);
            return tw >= 0 ? tw : j;
        }
    }
    return -1;
}

/* columna nombrada por su encabezado, su nombre en español o su título; -1 si no hay */
static int col_named(Calc *c, const Table *t, const char *s)
{
    int i = col_index(t, s);
    if (i < 0) i = col_by_alias(c, t, s);
    if (i < 0) i = col_by_title(c, t, s);
    return i;
}

/* nombre de la tabla cuyo título o nombre en español (en cualquier idioma) es name; 0 si no hay */
static int table_by_title(Calc *c, const char *name, char *out, size_t sz)
{
    titles_load(c);
    TitleCols tc;
    Table *m = titles(c, &tc);
    if (!m) return 0;
    for (int i = 0; i < m->nrows; i++) {
        if (text_of(m, i, tc.column)[0]) continue;
        if (ieq(text_of(m, i, tc.title), name) || ieq(text_of(m, i, tc.title_es), name) || ieq(text_of(m, i, tc.alias_es), name)) {
            snprintf(out, sz, "%s", text_of(m, i, tc.table));
            return out[0] != 0;
        }
    }
    return 0;
}

/* celda en el idioma de la interfaz: la de su gemela en ese idioma si tiene algo escrito */
static Value lang_cell(Table *t, int row, int col)
{
    Value v = *cell(t, row, col);
    int lc = lang_col(t, col);
    if (lc == col) return v;
    Value w = *cell(t, row, lc);
    if (w.k == V_NONE || (w.k == V_STR && w.s->len == 0)) return v;
    return w;
}

/* tabla nombrada por el argumento v, cargándola de la base si hace falta. La tabla de títulos se
 * carga antes que cualquier otra (cargar otra después movería las tablas en memoria) */
static Table *get_table(Calc *c, Value v, const char *fn)
{
    const char *name = arg_text(c, v, fn, TR("el nombre de la tabla"));
    if (!name) return NULL;
    char key[128];
    Table *t = valid_table_name(name) ? table_find(c, name) : NULL;
    if (t) return t;
    if (valid_table_name(name) && db_table_name(c, name, key, sizeof key)) name = key;
    else if (table_by_title(c, name, key, sizeof key)) name = key;   /* "alimentos", "foods" -> foods */
    if (!ieq(name, TITLES_TABLE) && !table_find(c, name)) titles_load(c);
    if (!valid_table_name(name)) {
        calc_fail(c, TR("%s: nombre de tabla inválido \"%s\" (use letras, números, '_' o '-')"), fn, name);
        return NULL;
    }
    t = table_find(c, name);
    if (t) return t;
    char real[128];
    if (!db_table_name(c, name, real, sizeof real)) {
        calc_fail(c, TR("no existe la tabla '%s'"), name);
        return NULL;
    }
    t = table_slot(c);
    if (!t) { calc_fail(c, TR("memoria insuficiente")); return NULL; }
    if (!(t->name = dupstr(real))) { calc_fail(c, TR("memoria insuficiente")); return NULL; }
    if (!table_load(c, t, real)) { table_clear(t); return NULL; }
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
        int i = col_named(c, t, v.s->data);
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

/* 1 si la tabla está cargada o existe en la base */
static int table_exists(Calc *c, const char *name)
{
    if (table_find(c, name)) return 1;
    char real[128];
    return db_table_name(c, name, real, sizeof real);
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
 * gemela en el otro idioma se muestra una sola vez, con el texto del idioma de la interfaz
 * (raw: todas las columnas, tal como están, con su nombre; para el resultado de sql()) */
static Value db_show(Calc *c, Table *t, int from, int count, int raw)
{
    if (!c->print_cb) return v_none();
    int to = from + count;
    if (to > t->nrows) to = t->nrows;
    size_t *w = calloc((size_t)t->ncols, sizeof *w);
    if (!w) { calc_fail(c, TR("memoria insuficiente")); return v_none(); }
    char tb[256];
    for (int j = 0; j < t->ncols; j++) {
        if (!raw && twin_base(t, j) >= 0) continue;
        w[j] = utf8_width(raw ? t->cols[j] : show_header(c, t, j));
        for (int i = from; i < to; i++) {
            cell_text(c, raw ? *cell(t, i, j) : lang_cell(t, i, j), tb, sizeof tb);
            size_t cw = utf8_width(tb);
            if (cw > w[j]) w[j] = cw;
        }
    }
    char *line = NULL;
    size_t len = 0, cap = 0;
    int ok = 1;
    int first = 1;
    for (int j = 0; ok && j < t->ncols; j++) {
        if (!raw && twin_base(t, j) >= 0) continue;
        ok = append(&line, &len, &cap, first ? "" : " | ", 0) && append(&line, &len, &cap, raw ? t->cols[j] : show_header(c, t, j), w[j]);
        first = 0;
    }
    if (ok) c->print_cb(line, c->print_ud);
    len = 0;
    first = 1;
    for (int j = 0; ok && j < t->ncols; j++) {
        if (!raw && twin_base(t, j) >= 0) continue;
        ok = append(&line, &len, &cap, first ? "" : "-+-", 0);
        first = 0;
        for (size_t k = 0; ok && k < w[j]; k++) ok = append(&line, &len, &cap, "-", 0);
    }
    if (ok) c->print_cb(line, c->print_ud);
    for (int i = from; ok && i < to; i++) {
        len = 0;
        first = 1;
        for (int j = 0; ok && j < t->ncols; j++) {
            if (!raw && twin_base(t, j) >= 0) continue;
            cell_text(c, raw ? *cell(t, i, j) : lang_cell(t, i, j), tb, sizeof tb);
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

/* API: columna gemela de col en el otro idioma (X_es, o X_en en tablas de la 1.1), o -1 */
int calc_table_twin(Calc *c, const char *table, int col)
{
    Table *t = api_table(c, table, NULL, 0);
    return t && col >= 0 && col < t->ncols ? twin_col(t, col) : -1;
}

/* API: 1 si col es la gemela de otra columna en el otro idioma */
int calc_table_is_twin(Calc *c, const char *table, int col)
{
    Table *t = api_table(c, table, NULL, 0);
    return t && col >= 0 && col < t->ncols && twin_base(t, col) >= 0;
}

/* API: celda en el idioma de la interfaz (la de su gemela en ese idioma, si tiene algo), con los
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
    return col_named(c, t, name);
}

/* API: columna que tiene el texto de col en el idioma de la interfaz (col o su gemela) */
int calc_table_lang_col(Calc *c, const char *table, int col)
{
    Table *t = api_table(c, table, NULL, 0);
    return t && col >= 0 && col < t->ncols ? lang_col(t, col) : col;
}

/* API: guarda los cambios pendientes y descarta las tablas cargadas (se vuelven a leer al usarlas) */
void calc_reload_tables(Calc *c)
{
    char err[16];
    db_flush(c, err, sizeof err);
    db_free(c);
}

/* ---------- conversión de unidades (tabla "units") ---------- */

enum { U_CAT, U_SYM, U_NAME, U_FACTOR, U_OFFSET, U_ALIASES, U_NAME_ES, U_NCOLS };

/* carga la tabla de unidades y busca sus columnas (unit, category, factor, name...) */
static Table *unit_table(Calc *c, int col[U_NCOLS], const char *fn)
{
    Str *s = str_new("units", 5);
    if (!s) { calc_fail(c, TR("memoria insuficiente")); return NULL; }
    Value v = { V_STR, 0, s, 0, NULL };
    Table *t = get_table(c, v, fn);
    v_free(v);
    if (!t) return NULL;
    static const char *const names[U_NCOLS] = { "category", "unit", "name", "factor", "offset", "aliases", "name_es" };
    for (int i = 0; i < U_NCOLS; i++) {
        col[i] = col_named(c, t, names[i]);
        if (col[i] < 0 && i <= U_FACTOR) {
            calc_fail(c, TR("%s: a la tabla 'units' le falta la columna \"%s\""), fn, names[i]);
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
        if (text_cell_is(t, i, col[U_NAME], u, 1) || text_cell_is(t, i, col[U_NAME_ES], u, 1)) return i;
    calc_fail(c, TR("%s: unidad desconocida \"%s\" (vea la tabla 'units')"), fn, u);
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
    calc_fail(c, TR("%s: valor no numérico en la tabla 'units', fila %d"), fn, row + 1);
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
    if (fa == 0 || fb == 0) { calc_fail(c, TR("%s: factor cero en la tabla 'units'"), fn); return 0; }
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
    int ok = convert_units(c, v, from, to, out, TR("convertir"));
    if (!ok && err && errsz) snprintf(err, errsz, "%s", c->err);
    c->failed = 0;
    return ok;
}

/* ---------- constantes físicas (tabla "constants") ---------- */

/* valor de la constante name de la tabla constants: se busca por símbolo (distinguiendo
 * mayúsculas: h no es H) y después por nombre, en inglés o en español (sin distinguirlas) */
static int constant_value(Calc *c, const char *name, cnum *out, const char *fn)
{
    Str *s = str_new("constants", 9);
    if (!s) { calc_fail(c, TR("memoria insuficiente")); return 0; }
    Value tv = { V_STR, 0, s, 0, NULL };
    Table *t = get_table(c, tv, fn);
    v_free(tv);
    if (!t) return 0;
    int cs = col_named(c, t, "symbol"), cn = col_named(c, t, "name"), cv = col_named(c, t, "value");
    int ce = cn >= 0 ? twin_col(t, cn) : -1;
    if (cs < 0 || cv < 0) {
        calc_fail(c, TR("%s: a la tabla 'constants' le falta la columna \"%s\""), fn, cs < 0 ? "symbol" : "value");
        return 0;
    }
    int row = -1;
    for (int i = 0; i < t->nrows && row < 0; i++) if (text_cell_is(t, i, cs, name, 0)) row = i;
    for (int i = 0; i < t->nrows && row < 0; i++) {
        if (text_cell_is(t, i, cn, name, 1) || text_cell_is(t, i, ce, name, 1)) row = i;
        else if (cn >= 0 && cell(t, i, cn)->k == V_STR && ieq(TR(cell(t, i, cn)->s->data), name)) row = i;
    }
    if (row < 0) { calc_fail(c, TR("%s: constante desconocida \"%s\" (vea la tabla 'constants')"), fn, name); return 0; }
    Value v = *cell(t, row, cv);
    if (v.k != V_NUM) { calc_fail(c, TR("%s: valor no numérico en la tabla 'constants', fila %d"), fn, row + 1); return 0; }
    *out = v.n;
    return 1;
}

/* ---------- monedas (tabla "currencies") ---------- */

/* tabla de monedas; NULL con el error */
static Table *currency_table(Calc *c, const char *fn)
{
    Str *s = str_new("currencies", 10);
    if (!s) { calc_fail(c, TR("memoria insuficiente")); return NULL; }
    Value tv = { V_STR, 0, s, 0, NULL };
    Table *t = get_table(c, tv, fn);
    v_free(tv);
    return t;
}

/* columnas de la tabla de monedas */
typedef struct { int code, name, name_es, symbol, kind, kind_es, rate, date, source; } CurCols;

static int currency_cols(Calc *c, Table *t, CurCols *k, const char *fn)
{
    k->code = col_named(c, t, "code");
    k->name = col_named(c, t, "name");
    k->name_es = k->name >= 0 ? twin_col(t, k->name) : -1;
    k->symbol = col_named(c, t, "symbol");
    k->kind = col_named(c, t, "kind");
    k->kind_es = k->kind >= 0 ? twin_col(t, k->kind) : -1;
    k->rate = col_named(c, t, "per_usd");
    k->date = col_named(c, t, "date");
    k->source = col_named(c, t, "source");
    if (k->code < 0 || k->rate < 0) {
        calc_fail(c, TR("%s: a la tabla 'currencies' le falta la columna \"%s\""), fn, k->code < 0 ? "code" : "per_usd");
        return 0;
    }
    return 1;
}

/* fila de la moneda code (por código ISO, sin distinguir mayúsculas, o por nombre); -1 si no está */
static int currency_row(Table *t, const CurCols *k, const char *code)
{
    while (*code == ' ') code++;
    for (int i = 0; i < t->nrows; i++) if (text_cell_is(t, i, k->code, code, 1)) return i;
    for (int i = 0; i < t->nrows; i++)
        if (text_cell_is(t, i, k->name, code, 1) || text_cell_is(t, i, k->name_es, code, 1)) return i;
    return -1;
}

/* unidades de la moneda code por un dólar */
static int currency_per_usd(Calc *c, const char *code, cnum *out, const char *fn)
{
    Table *t = currency_table(c, fn);
    CurCols k;
    if (!t || !currency_cols(c, t, &k, fn)) return 0;
    int row = currency_row(t, &k, code);
    if (row < 0) { calc_fail(c, TR("%s: moneda desconocida \"%s\" (vea la tabla 'currencies')"), fn, code); return 0; }
    Value v = *cell(t, row, k.rate);
    if (v.k != V_NUM || !(v.n > 0)) { calc_fail(c, TR("%s: la moneda \"%s\" no tiene tasa"), fn, code); return 0; }
    *out = v.n;
    return 1;
}

static int currency_convert(Calc *c, cnum x, const char *from, const char *to, cnum *out, const char *fn)
{
    cnum a, b;
    if (!currency_per_usd(c, from, &a, fn) || !currency_per_usd(c, to, &b, fn)) return 0;
    *out = x / a * b;
    return 1;
}

int calc_currency_convert(Calc *c, double x, const char *from, const char *to, double *out, char *err, size_t errsz)
{
    c->failed = 0;
    c->multiline = 0;
    cnum r;
    int ok = currency_convert(c, x, from, to, &r, TR("divisa"));
    if (ok) *out = r;
    else if (err && errsz) snprintf(err, errsz, "%s", c->err);
    c->failed = 0;
    return ok;
}

int calc_currency_count(Calc *c)
{
    c->failed = 0;
    Table *t = currency_table(c, TR("divisa"));
    c->failed = 0;
    return t ? t->nrows : 0;
}

/* texto de una celda (vacío si no es texto) */
static void cur_cell_text(Table *t, int row, int col, char *buf, size_t sz)
{
    buf[0] = 0;
    if (col < 0 || sz == 0) return;
    Value v = *cell(t, row, col);
    if (v.k == V_STR) snprintf(buf, sz, "%s", v.s->data);
    else if (v.k == V_NUM) format_number(v.n, '.', buf, sz);
}

int calc_currency_info(Calc *c, int row, CalcCurrency *out)
{
    c->failed = 0;
    memset(out, 0, sizeof *out);
    Table *t = currency_table(c, TR("divisa"));
    CurCols k;
    int ok = t && currency_cols(c, t, &k, TR("divisa")) && row >= 0 && row < t->nrows;
    c->failed = 0;
    if (!ok) return 0;
    int es = calc_get_language() == CALC_LANG_ES;
    cur_cell_text(t, row, k.code, out->code, sizeof out->code);
    cur_cell_text(t, row, es && k.name_es >= 0 ? k.name_es : k.name, out->name, sizeof out->name);
    if (!out->name[0]) cur_cell_text(t, row, k.name, out->name, sizeof out->name);
    cur_cell_text(t, row, k.symbol, out->symbol, sizeof out->symbol);
    cur_cell_text(t, row, es && k.kind_es >= 0 ? k.kind_es : k.kind, out->kind, sizeof out->kind);
    cur_cell_text(t, row, k.date, out->date, sizeof out->date);
    cur_cell_text(t, row, k.source, out->source, sizeof out->source);
    Value v = *cell(t, row, k.rate);
    out->per_usd = v.k == V_NUM ? v.n : 0;
    return 1;
}

/* --- lectura de las respuestas JSON (sólo lo que traen las dos fuentes) --- */

static const char *json_ws(const char *p) { while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') p++; return p; }

/* cadena JSON sencilla en buf (sin escapes \u); devuelve lo que sigue o NULL */
static const char *json_str(const char *p, char *buf, size_t sz)
{
    if (*p != '"') return NULL;
    size_t n = 0;
    for (p++; *p && *p != '"'; p++) {
        if (*p == '\\' && p[1]) p++;
        if (n + 1 < sz) buf[n++] = *p;
    }
    if (*p != '"') return NULL;
    buf[n] = 0;
    return p + 1;
}

/* valor "date" de nivel superior y objeto con las tasas ("usd": {...}) */
static const char *json_key(const char *json, const char *key)
{
    char pat[64];
    snprintf(pat, sizeof pat, "\"%s\"", key);
    const char *p = strstr(json, pat);
    if (!p) return NULL;
    p = json_ws(p + strlen(pat));
    return *p == ':' ? json_ws(p + 1) : NULL;
}

/* fecha AAAA-MM-DD válida */
static int iso_date(const char *s)
{
    for (int i = 0; i < 10; i++) {
        if (i == 4 || i == 7) { if (s[i] != '-') return 0; }
        else if (s[i] < '0' || s[i] > '9') return 0;
    }
    return 1;
}

int calc_currency_update(Calc *c, const char *usd_json, const char *trm_json, const char *source,
                         char *report, size_t sz)
{
    report[0] = 0;
    c->failed = 0;
    Table *t = currency_table(c, TR("divisa"));
    CurCols k;
    if (!t || !currency_cols(c, t, &k, TR("divisa"))) {
        snprintf(report, sz, "%s", c->err);
        c->failed = 0;
        return -1;
    }
    char date[32] = "";
    const char *p = usd_json ? json_key(usd_json, "date") : NULL;
    if (!p || !json_str(p, date, sizeof date) || !iso_date(date)) {
        snprintf(report, sz, "%s", TR("la respuesta del servidor de tasas no tiene el formato esperado"));
        return -1;
    }
    date[10] = 0;
    p = json_key(usd_json, "usd");
    if (!p || *p != '{') { snprintf(report, sz, "%s", TR("la respuesta del servidor de tasas no tiene el formato esperado")); return -1; }
    int updated = 0;
    p = json_ws(p + 1);
    while (*p == '"') {
        char code[32];
        const char *q = json_str(p, code, sizeof code);
        if (!q) break;
        q = json_ws(q);
        if (*q != ':') break;
        char *end;
        double v = strtod(json_ws(q + 1), &end);   /* JSON: siempre con punto decimal */
        if (end == json_ws(q + 1)) break;
        int row = v > 0 && isfinite(v) ? currency_row(t, &k, code) : -1;
        if (row >= 0 && !text_cell_is(t, row, k.code, "USD", 1)) {
            Value *cv = cell(t, row, k.rate);
            v_free(*cv);
            *cv = v_num(v);
            const char *txt[2] = { date, source };
            int cols[2] = { k.date, k.source };
            for (int j = 0; j < 2; j++) {
                if (cols[j] < 0) continue;
                Str *s = str_new(txt[j], strlen(txt[j]));
                if (!s) continue;
                Value sv = { V_STR, 0, s, 0, NULL };
                v_free(*cell(t, row, cols[j]));
                *cell(t, row, cols[j]) = sv;
            }
            updated++;
        }
        p = json_ws(end);
        if (*p == ',') p = json_ws(p + 1);
    }
    /* TRM de Colombia (datos.gov.co): la vigente en la fecha de las tasas */
    int trm_ok = 0;
    char trm_date[32] = "";
    double trm = 0;
    for (const char *q = trm_json; q && (q = strstr(q, "\"valor\"")) != NULL; q++) {
        const char *v = json_key(q, "valor"), *d = json_key(q, "vigenciadesde");
        char vs[48], ds[48];
        if (!v || !d || !json_str(v, vs, sizeof vs) || !json_str(d, ds, sizeof ds) || !iso_date(ds)) continue;
        ds[10] = 0;
        double x = strtod(vs, NULL);
        if (x > 0 && strcmp(ds, date) <= 0 && strcmp(ds, trm_date) > 0) {
            trm = x;
            memcpy(trm_date, ds, 11);
        }
    }
    int cop = trm > 0 ? currency_row(t, &k, "COP") : -1;
    if (cop >= 0) {
        Value *cv = cell(t, cop, k.rate);
        v_free(*cv);
        *cv = v_num(trm);
        const char *txt[2] = { trm_date, "TRM" };
        int cols[2] = { k.date, k.source };
        for (int j = 0; j < 2; j++) {
            if (cols[j] < 0) continue;
            Str *s = str_new(txt[j], strlen(txt[j]));
            if (!s) continue;
            Value sv = { V_STR, 0, s, 0, NULL };
            v_free(*cell(t, cop, cols[j]));
            *cell(t, cop, cols[j]) = sv;
        }
        trm_ok = 1;
    }
    if (!updated) { snprintf(report, sz, "%s", TR("la respuesta del servidor de tasas no trae ninguna moneda de la tabla")); return -1; }
    t->dirty = 1;
    char err[400];
    if (!table_save(c, t, err, sizeof err)) { snprintf(report, sz, TR("no se pudieron guardar las tasas: %s"), err); return -1; }
    snprintf(report, sz, TR("%d tasas del %s (%s)"), updated, date, source);
    if (trm_ok) {
        size_t n = strlen(report);
        snprintf(report + n, sz - n, TR("; TRM del %s: %.2f"), trm_date, trm);
    }
    return updated;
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

/* API: escribe en la tabla _titles el título de la tabla (col NULL o "") o de su columna col, en
 * español y en inglés (creando la tabla de títulos si no existe), y lo guarda */
int calc_table_set_title(Calc *c, const char *table, const char *col, const char *es, const char *en,
                         char *err, size_t errsz)
{
    c->failed = 0;
    c->multiline = 0;
    if (!col) col = "";
    titles_load(c);
    Table *m = table_find(c, TITLES_TABLE);
    if (!m) {
        static const char *const heads[] = { TITLES_TABLE, "table", "column", "title", "title" TWIN_ES, "alias" TWIN_ES };
        Value a[6];
        for (int i = 0; i < 6; i++) {
            a[i] = v_none();
            Str *s = str_new(heads[i], strlen(heads[i]));
            if (s) { a[i].k = V_STR; a[i].s = s; }
        }
        create_table(c, a, 6);
        for (int i = 0; i < 6; i++) v_free(a[i]);
        if (c->failed) { snprintf(err, errsz, "%s", c->err); c->failed = 0; return 0; }
        m = table_find(c, TITLES_TABLE);
        if (!m) return 0;
    }
    TitleCols tc;
    if (!titles(c, &tc) || tc.title < 0) {
        snprintf(err, errsz, "%s", TR("la tabla de títulos no tiene las columnas table, column y title"));
        return 0;
    }
    if (tc.title_es < 0 && (tc.title_es = table_add_col(m, "title" TWIN_ES)) < 0) return 0;
    int row = -1;
    for (int i = 0; i < m->nrows && row < 0; i++)
        if (ieq(text_of(m, i, tc.table), table) && ieq(text_of(m, i, tc.column), col)) row = i;
    if (row < 0) {
        if (!table_add_row(m)) return 0;
        row = m->nrows - 1;
    }
    const char *vals[4];
    int idx[4] = { tc.table, tc.column, tc.title_es, tc.title };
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

/* API: 1 si la tabla cambió en la base desde que se leyó o se guardó (por ejemplo, la guardó
 * otro AmazingCalc abierto a la vez) */
int calc_table_changed_on_disk(Calc *c, const char *table)
{
    Table *t = table_find(c, table);
    if (!t || t->mtime < 0) return 0;
    long long now = db_table_version(c, t->name);
    return now >= 0 && now != t->mtime;
}

/* API: el usuario se queda con lo cargado aunque la tabla cambió fuera: esa versión deja de
 * contar como cambio (el próximo guardado la reemplaza); otro cambio sí se nota */
void calc_table_keep_loaded(Calc *c, const char *table)
{
    Table *t = table_find(c, table);
    if (!t) return;
    t->mtime = db_table_version(c, t->name);
}

/* API: descarta la tabla cargada sin guardarla; se vuelve a leer de la base al usarla. Si es la
 * tabla de títulos, se descartan todas (las demás se guardan antes), porque se carga primero */
void calc_table_forget(Calc *c, const char *table)
{
    if (ieq(table, TITLES_TABLE)) {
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
    int ok = constant_value(c, name, out, TR("constante"));
    if (!ok && err && errsz) snprintf(err, errsz, "%s", c->err);
    c->failed = 0;
    return ok;
}

/* ---------- importar, exportar y listar ---------- */

/* importa el archivo CSV path como la tabla name (replace: la reemplaza si ya existe; internal:
 * acepta los nombres reservados, como _titles); devuelve las filas importadas o -1 con el error */
static int import_csv(Calc *c, const char *path, const char *name, int replace, int internal, char *err, size_t errsz)
{
    if (!valid_name(name, internal)) {
        snprintf(err, errsz, TR("nombre de tabla inválido \"%s\" (use letras, números, '_' o '-')"), name);
        return -1;
    }
    char real[128];
    int exists = db_table_name(c, name, real, sizeof real) || table_find(c, name);
    if (exists && !replace) { snprintf(err, errsz, TR("la tabla '%s' ya existe"), name); return -1; }
    Table tmp;
    memset(&tmp, 0, sizeof tmp);
    c->failed = 0;
    if (!(tmp.name = dupstr(exists ? real : name)) || !csv_load(c, &tmp, name, path)) {
        snprintf(err, errsz, "%s", c->failed ? c->err : TR("memoria insuficiente"));
        c->failed = 0;
        table_clear(&tmp);
        return -1;
    }
    if (ieq(name, TITLES_TABLE)) {   /* los títulos se cargan primero: se descarta todo lo cargado */
        char ferr[16];
        db_flush(c, ferr, sizeof ferr);
        db_free(c);
    } else if (table_find(c, name)) {
        Table *t = table_find(c, name);
        long i = (long)(t - c->tables);
        table_clear(t);
        memmove(&c->tables[i], &c->tables[i + 1], (size_t)(c->ntables - i - 1) * sizeof *t);
        c->ntables--;
    }
    int ok = table_save(c, &tmp, err, errsz), rows = tmp.nrows;
    table_clear(&tmp);
    return ok ? rows : -1;
}

/* API: importa un archivo CSV como una tabla nueva (o reemplaza la que tenga ese nombre si replace
 * es 1); devuelve las filas importadas o -1 con el error en err */
int calc_table_import_csv(Calc *c, const char *path, const char *name, int replace, char *err, size_t errsz)
{
    c->multiline = 0;
    return import_csv(c, path, name, replace, 0, err, errsz);
}

/* API: exporta una tabla a un archivo CSV con el separador sep (',' o ';'); 0 con el error */
int calc_table_export_csv(Calc *c, const char *table, const char *path, char sep, char *err, size_t errsz)
{
    char ferr[256];
    if (!db_flush(c, ferr, sizeof ferr)) { snprintf(err, errsz, "%s", ferr); return 0; }
    Table *t = api_table(c, table, err, errsz);
    if (!t) return 0;
    return csv_save(t, path, sep == ';' ? ';' : ',', err, errsz);
}

/* API: nombres de las tablas de la base (sin las internas, que empiezan con '_'), en orden;
 * devuelve cuántas hay (puede ser más que max) */
int calc_table_list(Calc *c, char (*names)[128], int max)
{
    char err[16];
    db_flush(c, err, sizeof err);
    sqlite3 *db = db_open(c, NULL, 0);
    if (!db) return 0;
    sqlite3_stmt *st;
    int n = 0;
    if (sqlite3_prepare_v2(db, "SELECT name FROM sqlite_master WHERE type = 'table' AND substr(name, 1, 1) <> '_' "
                               "AND name NOT LIKE 'sqlite%' ORDER BY name COLLATE NOCASE", -1, &st, NULL) != SQLITE_OK) return 0;
    while (sqlite3_step(st) == SQLITE_ROW) {
        const char *s = (const char *)sqlite3_column_text(st, 0);
        if (n < max && s && strlen(s) < 128) snprintf(names[n], 128, "%s", s);
        n++;
    }
    sqlite3_finalize(st);
    return n;
}

/* API: crea de nuevo la base de la carpeta de datos con las tablas de los archivos CSV dados
 * (cada tabla se llama como su archivo, sin .csv); 0 con el error en err */
int calc_db_create(Calc *c, const char *const *paths, int n, char *err, size_t errsz)
{
    char path[1100];
    db_close(c);
    calc_mkdir(data_dir(c));
    snprintf(path, sizeof path, "%s/%s", data_dir(c), DB_FILE);
    remove(path);
    char jpath[1120];
    snprintf(jpath, sizeof jpath, "%s-journal", path);
    remove(jpath);
    if (!db_open(c, err, errsz)) return 0;
    for (int i = 0; i < n; i++) {
        const char *base = paths[i];
        for (const char *p = paths[i]; *p; p++) if (*p == '/' || *p == '\\') base = p + 1;
        char name[128];
        snprintf(name, sizeof name, "%s", base);
        char *dot = strrchr(name, '.');
        if (dot) *dot = 0;
        char e[400];
        if (import_csv(c, paths[i], name, 1, 1, e, sizeof e) < 0) {
            snprintf(err, errsz, "%s: %s", paths[i], e);
            return 0;
        }
    }
    db_close(c);
    return 1;
}

/* ---------- sql(): consultas de sólo lectura ---------- */

/* sólo deja leer: SELECT, lectura de columnas, funciones y consultas recursivas (WITH) */
static int sql_authorizer(void *ud, int action, const char *a, const char *b, const char *d, const char *e)
{
    (void)ud; (void)a; (void)b; (void)d; (void)e;
    switch (action) {
    case SQLITE_SELECT: case SQLITE_READ: case SQLITE_FUNCTION: case SQLITE_RECURSIVE: return SQLITE_OK;
    default: return SQLITE_DENY;
    }
}

/* sql(consulta): una consulta SELECT. Con una sola fila y una sola columna devuelve ese valor;
 * si no, muestra el resultado como mostrar() y devuelve el número de filas */
static Value db_sql(Calc *c, const char *query, const char *fn)
{
    char err[300] = "";
    if (!db_flush(c, err, sizeof err)) { calc_fail(c, "%s: %s", fn, err); return v_none(); }
    sqlite3 *db = db_open(c, err, sizeof err);
    if (!db) { calc_fail(c, "%s", err); return v_none(); }
    sqlite3_stmt *st = NULL;
    const char *tail = NULL;
    sqlite3_set_authorizer(db, sql_authorizer, NULL);
    int rc = sqlite3_prepare_v2(db, query, -1, &st, &tail);
    sqlite3_set_authorizer(db, NULL, NULL);
    if (rc != SQLITE_OK) {
        const char *m = sqlite3_errmsg(db);
        if (rc == SQLITE_AUTH) calc_fail(c, TR("%s: sólo se permiten consultas que leen (SELECT)"), fn);
        else calc_fail(c, "%s: %s", fn, m);
        sqlite3_finalize(st);
        return v_none();
    }
    while (tail && (*tail == ' ' || *tail == '\t' || *tail == '\n' || *tail == '\r' || *tail == ';')) tail++;
    if (!st || (tail && *tail) || !sqlite3_stmt_readonly(st)) {
        calc_fail(c, TR("%s: escriba una sola consulta SELECT"), fn);
        sqlite3_finalize(st);
        return v_none();
    }
    Table r;
    memset(&r, 0, sizeof r);
    int n = sqlite3_column_count(st), ok = 1, more = 0;
    r.cols = calloc((size_t)(n > 0 ? n : 1), sizeof *r.cols);
    if (!r.cols || !(r.name = dupstr("sql"))) ok = 0;
    for (int j = 0; ok && j < n; j++) {
        const char *cn = sqlite3_column_name(st, j);
        if (!(r.cols[j] = dupstr(cn ? cn : "?"))) ok = 0;
        else r.ncols = j + 1;
    }
    while (ok && (rc = sqlite3_step(st)) == SQLITE_ROW) {
        if (r.nrows >= SQL_MAX_ROWS) { more = 1; continue; }
        if (!table_add_row(&r)) { ok = 0; break; }
        for (int j = 0; j < r.ncols; j++) *cell(&r, r.nrows - 1, j) = sql_value(c, st, j);
        if (c->failed) ok = 0;
    }
    if (ok && rc != SQLITE_DONE && rc != SQLITE_ROW) { calc_fail(c, "%s: %s", fn, sqlite3_errmsg(db)); ok = 0; }
    sqlite3_finalize(st);
    Value res = v_none();
    if (ok) {
        if (r.nrows == 1 && r.ncols == 1) res = v_copy(*cell(&r, 0, 0));
        else {
            db_show(c, &r, 0, r.nrows, 1);
            if (more && c->print_cb) {
                char note[120];
                snprintf(note, sizeof note, TR("(se muestran las primeras %d filas)"), SQL_MAX_ROWS);
                c->print_cb(note, c->print_ud);
            }
            res = v_num(r.nrows);
        }
    } else if (!c->failed) calc_fail(c, TR("memoria insuficiente"));
    table_clear(&r);
    return res;
}

/* ---------- funciones del lenguaje ---------- */

typedef struct { const char *name; int minargs, maxargs; } DbFn;

static const DbFn DB_FUNCS[] = {
    { "filas", 1, 1 },       { "columnas", 1, 1 },     { "columna", 2, 2 },
    { "dato", 3, 3 },        { "buscar", 4, 4 },       { "buscar_fila", 3, 3 },
    { "poner", 4, 4 },       { "agregar", 2, -1 },     { "borrar_fila", 2, 2 },
    { "crear_tabla", 2, -1 }, { "existe_tabla", 1, 1 }, { "mostrar", 1, 3 },
    { "convertir", 3, 3 },   { "constante", 1, 1 },   { "divisa", 3, 3 },
    { "sql", 1, 1 },         { "importar_csv", 2, 3 }, { "exportar_csv", 2, 3 },
    { NULL, 0, 0 }
};

/* nombres en inglés de las mismas funciones (rows y columns ya son de las matrices) */
static const struct { const char *en, *es; } DB_ALIASES[] = {
    { "table_rows", "filas" },      { "table_columns", "columnas" }, { "column_name", "columna" },
    { "cell_value", "dato" },       { "lookup", "buscar" },          { "lookup_row", "buscar_fila" },
    { "set_cell", "poner" },        { "add_row", "agregar" },        { "delete_row", "borrar_fila" },
    { "create_table", "crear_tabla" }, { "table_exists", "existe_tabla" }, { "show_table", "mostrar" },
    { "convert", "convertir" },     { "constant", "constante" }, { "currency", "divisa" },
    { "import_csv", "importar_csv" }, { "export_csv", "exportar_csv" },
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
    const char *name = arg_text(c, a[0], TR("crear_tabla"), TR("el nombre de la tabla"));
    if (!name) return v_none();
    if (!valid_name(name, ieq(name, TITLES_TABLE))) {
        calc_fail(c, TR("crear_tabla: nombre inválido \"%s\" (use letras, números, '_' o '-')"), name);
        return v_none();
    }
    if (table_exists(c, name)) { calc_fail(c, TR("crear_tabla: la tabla '%s' ya existe"), name); return v_none(); }
    for (int i = 1; i < n; i++) {
        const char *col = arg_text(c, a[i], TR("crear_tabla"), TR("cada nombre de columna"));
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
    if (!strcmp(name, "divisa")) {
        if (a[0].k != V_NUM) { calc_fail(c, TR("divisa: el primer argumento debe ser un número")); return v_none(); }
        const char *from = arg_text(c, a[1], call, TR("la moneda de origen"));
        const char *to = from ? arg_text(c, a[2], call, TR("la moneda de destino")) : NULL;
        cnum r;
        if (!to || !currency_convert(c, a[0].n, from, to, &r, call)) return v_none();
        return v_num(r);
    }
    if (!strcmp(name, "sql")) {
        const char *q = arg_text(c, a[0], call, TR("la consulta"));
        return q ? db_sql(c, q, call) : v_none();
    }
    if (!strcmp(name, "importar_csv")) {
        const char *path = arg_text(c, a[0], call, TR("el archivo"));
        const char *tn = path ? arg_text(c, a[1], call, TR("el nombre de la tabla")) : NULL;
        if (!tn) return v_none();
        char err[400];
        int rows = import_csv(c, path, tn, n >= 3 && a[2].k == V_NUM && a[2].n != 0, 0, err, sizeof err);
        if (rows < 0) { calc_fail(c, "%s: %s", call, err); return v_none(); }
        return v_num(rows);
    }
    if (!strcmp(name, "exportar_csv")) {
        Table *t = get_table(c, a[0], call);
        const char *path = t ? arg_text(c, a[1], call, TR("el archivo")) : NULL;
        if (!path) return v_none();
        char sep = ',';
        if (n >= 3) {
            if (a[2].k != V_STR || (strcmp(a[2].s->data, ",") && strcmp(a[2].s->data, ";"))) {
                calc_fail(c, TR("%s: el separador debe ser \",\" o \";\""), call);
                return v_none();
            }
            sep = a[2].s->data[0];
        }
        char err[400];
        if (!csv_save(t, path, sep, err, sizeof err)) { calc_fail(c, "%s: %s", call, err); return v_none(); }
        return v_num(t->nrows);
    }
    if (!strcmp(name, "existe_tabla")) {
        const char *tn = arg_text(c, a[0], call, TR("el nombre de la tabla"));
        if (!tn) return v_none();
        char key[128];
        return v_num((valid_table_name(tn) && table_exists(c, tn)) || table_by_title(c, tn, key, sizeof key));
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
        return db_show(c, t, (int)from - 1, (int)count, 0);
    }

    calc_fail(c, TR("función no definida: %s"), call);
    return v_none();
}

/* ======================================================================
 * Configuración, migración desde la 1.1 y base de fábrica
 *
 * - La configuración de las interfaces (lo que era ventana.ini) se guarda en la tabla interna
 *   _settings (key, value). Las claves que empiezan con '_' son del programa (por ejemplo, la
 *   marca de que ya se migró la carpeta de la 1.1) y las interfaces no las ven ni las borran.
 * - calc_migrate: la primera vez que la 1.2 abre una carpeta datos de la 1.1, pasa sus tablas
 *   .csv y ventana.ini a la base, en una sola transacción, y después los mueve a
 *   datos/respaldo-1.1/ con una copia de la base anterior y un LEEME.txt con lo que se hizo.
 *   Las tablas de fábrica sin cambios se dejan como vienen en la 1.2; las que el usuario cambió
 *   conservan sus cambios (celdas distintas y filas nuevas); las tablas propias se copian
 *   enteras, con sus títulos de columnas.csv. Si algo falla, no se toca ningún archivo.
 * - amazingcalc_default.db: copia de fábrica, de sólo lectura, que el programa nunca abre
 *   para escribir. Si falta amazingcalc.db se crea a partir de ella, y calc_db_restore la usa
 *   para restaurar las tablas de fábrica (todas o una), guardando antes una copia de la base
 *   en datos/respaldos/. Si la base está dañada, se reemplaza entera.
 * ====================================================================== */

#include <stdarg.h>
#include <time.h>

#define DEFAULT_FILE   "amazingcalc_default.db"
#define SETTINGS_TABLE "_settings"
#define MIGRATED_KEY   "_migracion_1_1"
#define BACKUP_11      "respaldo-1.1"    /* en inglés, backup-1.1 */
#define BACKUP_DIR     "respaldos"       /* en inglés, backups */

/* ruta de name dentro de la carpeta de datos ("" si no cabe en out) */
static void data_path(Calc *c, const char *name, char *out, size_t sz)
{
    const char *d = data_dir(c);
    size_t a = strlen(d), b = strlen(name);
    if (a + b + 2 > sz) { if (sz) out[0] = 0; return; }
    memcpy(out, d, a);
    out[a] = '/';
    memcpy(out + a + 1, name, b + 1);
}

/* agrega texto al informe (sin pasarse de su tamaño) */
static void rep_add(char *rep, size_t sz, const char *fmt, ...)
{
    size_t n = strlen(rep);
    if (n + 1 >= sz) return;
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(rep + n, sz - n, fmt, ap);
    va_end(ap);
}

/* huella FNV-1a de un texto, sin contar los '\r' (el mismo archivo con fin de línea de Windows) */
static unsigned long long text_hash(const char *s, size_t n)
{
    unsigned long long h = 0xcbf29ce484222325ULL;
    for (size_t i = 0; i < n; i++) {
        if (s[i] == '\r') continue;
        h ^= (unsigned char)s[i];
        h *= 0x100000001b3ULL;
    }
    return h;
}

/* huellas de las tablas de fábrica de la 1.1: si el archivo del usuario es igual, no cambió nada */
static const struct { const char *file; unsigned long long hash; } FACTORY_11[] = {
    { "alimentos", 0x7edf3df4165d826fULL },
    { "columnas", 0x030954f251863f08ULL },
    { "constantes", 0xffeae8488daef703ULL },
    { "elementos", 0xef3aaf528d7c6a79ULL },
    { "particulas", 0xeb31dcaa03a132caULL },
    { "porciones", 0x9676c48be5477696ULL },
    { "unidades", 0x39bebf3c255f3073ULL },
};

/* columnas que identifican una fila de cada tabla de fábrica (para combinar los cambios) */
static const struct { const char *table, *k1, *k2; } FACTORY_KEYS[] = {
    { "elements", "number", NULL },   { "particles", "symbol", NULL }, { "units", "unit", NULL },
    { "constants", "symbol", NULL },  { "foods", "name_es", NULL },    { "portions", "food_es", "measure_es" },
    { "currencies", "code", NULL },
};

/* ---------- configuración ---------- */

static int settings_ensure(sqlite3 *db, char *dberr, size_t dbsz)
{
    return sql_exec(db, "CREATE TABLE IF NOT EXISTS " SETTINGS_TABLE " (key TEXT PRIMARY KEY, value)", dberr, dbsz);
}

static int settings_set(sqlite3 *db, const char *key, const char *value, char *dberr, size_t dbsz)
{
    sqlite3_stmt *st;
    if (sqlite3_prepare_v2(db, "INSERT INTO " SETTINGS_TABLE " VALUES (?1, ?2) ON CONFLICT(key) DO UPDATE SET value = excluded.value",
                           -1, &st, NULL) != SQLITE_OK) {
        snprintf(dberr, dbsz, "%s", sqlite3_errmsg(db));
        return 0;
    }
    sqlite3_bind_text(st, 1, key, -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(st, 2, value, -1, SQLITE_TRANSIENT);
    int ok = sqlite3_step(st) == SQLITE_DONE;
    if (!ok) snprintf(dberr, dbsz, "%s", sqlite3_errmsg(db));
    sqlite3_finalize(st);
    return ok;
}

/* 1 si la configuración tiene la clave */
static int settings_has(sqlite3 *db, const char *key)
{
    sqlite3_stmt *st;
    if (sqlite3_prepare_v2(db, "SELECT 1 FROM " SETTINGS_TABLE " WHERE key = ?1", -1, &st, NULL) != SQLITE_OK) return 0;
    sqlite3_bind_text(st, 1, key, -1, SQLITE_TRANSIENT);
    int has = sqlite3_step(st) == SQLITE_ROW;
    sqlite3_finalize(st);
    return has;
}

/* guarda las líneas clave=valor de text (las claves que empiezan con '_' se ignoran) */
static int settings_put_lines(sqlite3 *db, const char *text, int *count, char *dberr, size_t dbsz)
{
    const char *p = text;
    while (*p) {
        const char *e = p + strcspn(p, "\r\n");
        const char *eq = memchr(p, '=', (size_t)(e - p));
        if (eq && eq > p && *p != '_' && *p != '#' && *p != ';' && eq - p < 200 && e - eq < 2000) {
            char key[200], val[2000];
            snprintf(key, sizeof key, "%.*s", (int)(eq - p), p);
            snprintf(val, sizeof val, "%.*s", (int)(e - eq - 1), eq + 1);
            if (!settings_set(db, key, val, dberr, dbsz)) return 0;
            if (count) (*count)++;
        }
        p = e;
        while (*p == '\r' || *p == '\n') p++;
    }
    return 1;
}

/* API: la configuración guardada, como líneas clave=valor (liberar con free); NULL si no hay */
char *calc_settings_get(Calc *c)
{
    sqlite3 *db = db_open(c, NULL, 0);
    sqlite3_stmt *st;
    if (!db || sqlite3_prepare_v2(db, "SELECT key, value FROM " SETTINGS_TABLE " WHERE substr(key, 1, 1) <> '_' ORDER BY rowid",
                                  -1, &st, NULL) != SQLITE_OK) return NULL;
    size_t n = 0, cap = 1024;
    char *buf = malloc(cap);
    while (buf && sqlite3_step(st) == SQLITE_ROW) {
        const char *k = (const char *)sqlite3_column_text(st, 0), *v = (const char *)sqlite3_column_text(st, 1);
        size_t need = strlen(k ? k : "") + strlen(v ? v : "") + 3;
        if (n + need >= cap) {
            char *nb = realloc(buf, (cap + need) * 2);
            if (!nb) { free(buf); buf = NULL; break; }
            buf = nb;
            cap = (cap + need) * 2;
        }
        n += (size_t)snprintf(buf + n, cap - n, "%s=%s\n", k ? k : "", v ? v : "");
    }
    sqlite3_finalize(st);
    if (buf && n == 0) { free(buf); buf = NULL; }
    return buf;
}

/* API: reemplaza la configuración por las líneas clave=valor de text; 0 con el error */
int calc_settings_put(Calc *c, const char *text, char *err, size_t errsz)
{
    char dberr[300] = "";
    sqlite3 *db = db_open(c, err, errsz);
    if (!db) return 0;
    int ok = sql_exec(db, "BEGIN IMMEDIATE", dberr, sizeof dberr) && settings_ensure(db, dberr, sizeof dberr) &&
             sql_exec(db, "DELETE FROM " SETTINGS_TABLE " WHERE substr(key, 1, 1) <> '_'", dberr, sizeof dberr) &&
             settings_put_lines(db, text, NULL, dberr, sizeof dberr) && sql_exec(db, "COMMIT", dberr, sizeof dberr);
    if (!ok) {
        sql_exec(db, "ROLLBACK", NULL, 0);
        if (err && errsz) snprintf(err, errsz, "%s", dberr);
    }
    return ok;
}

/* API: borra la configuración (valores de fábrica de las interfaces) */
void calc_settings_clear(Calc *c)
{
    sqlite3 *db = db_open(c, NULL, 0);
    if (db) sql_exec(db, "DELETE FROM " SETTINGS_TABLE " WHERE substr(key, 1, 1) <> '_'", NULL, 0);
}

/* ---------- migración desde la 1.1 ---------- */

/* 1 si los dos valores son iguales (textos distinguiendo mayúsculas) */
static int value_same(Value a, Value b)
{
    if (a.k != b.k) return 0;
    if (a.k == V_NUM) return a.n == b.n;
    if (a.k == V_STR) return a.s->len == b.s->len && memcmp(a.s->data, b.s->data, a.s->len) == 0;
    return a.k == V_NONE;
}

/* combina la tabla u (un .csv de la 1.1 que el usuario cambió) con la tabla de fábrica t: las
 * celdas distintas toman el valor del usuario (una celda vacía no borra nada), las filas que no
 * están se agregan y las columnas que el usuario agregó también. 0 si no se puede combinar
 * (falta la columna que identifica las filas) */
static int merge_table(Calc *c, Table *t, Table *u, int *changed, int *added, int *newcols)
{
    *changed = *added = *newcols = 0;
    const char *k1 = t->cols[0], *k2 = NULL;
    for (size_t i = 0; i < sizeof FACTORY_KEYS / sizeof FACTORY_KEYS[0]; i++)
        if (ieq(FACTORY_KEYS[i].table, t->name)) { k1 = FACTORY_KEYS[i].k1; k2 = FACTORY_KEYS[i].k2; }
    int *map = malloc((size_t)(u->ncols > 0 ? u->ncols : 1) * sizeof *map);
    if (!map) return 0;
    for (int j = 0; j < u->ncols; j++) {
        int k = col_by_alias(c, t, u->cols[j]);
        if (k < 0) k = col_index(t, u->cols[j]);
        if (k < 0 && valid_new_col(t, u->cols[j], NULL, 0) && (k = table_add_col(t, u->cols[j])) >= 0) (*newcols)++;
        map[j] = k;
    }
    int tk1 = col_index(t, k1), tk2 = k2 ? col_index(t, k2) : -1, uk1 = -1, uk2 = -1;
    for (int j = 0; j < u->ncols; j++) {
        if (map[j] >= 0 && map[j] == tk1) uk1 = j;
        if (map[j] >= 0 && map[j] == tk2) uk2 = j;
    }
    if (tk1 < 0 || uk1 < 0 || (k2 && (tk2 < 0 || uk2 < 0))) { free(map); return 0; }
    for (int i = 0; i < u->nrows; i++) {
        Value a = *cell(u, i, uk1), b = uk2 >= 0 ? *cell(u, i, uk2) : v_none();
        if (a.k == V_NONE) continue;
        int r = -1;
        for (int q = 0; q < t->nrows && r < 0; q++)
            if (value_match(*cell(t, q, tk1), a) && (tk2 < 0 || value_match(*cell(t, q, tk2), b))) r = q;
        int is_new = r < 0;
        if (is_new) {
            if (!table_add_row(t)) { free(map); return 0; }
            r = t->nrows - 1;
            (*added)++;
        }
        for (int j = 0; j < u->ncols; j++) {
            Value v = *cell(u, i, j);
            if (map[j] < 0 || v.k == V_NONE) continue;
            Value *p = cell(t, r, map[j]);
            if (value_same(*p, v)) continue;
            v_free(*p);
            *p = v_copy(v);
            if (!is_new) (*changed)++;
        }
    }
    free(map);
    t->dirty = 1;
    return 1;
}

/* 1 si name termina en suffix (sin distinguir mayúsculas) */
static int ends_with(const char *name, const char *suffix)
{
    size_t n = strlen(name), k = strlen(suffix);
    return n > k && ieq(name + n - k, suffix);
}

/* nombre de tabla de fábrica cuyo nombre en la 1.1 era stem ("alimentos" -> foods); 0 si no hay */
static int factory_table_of(Calc *c, const char *stem, char *out, size_t sz)
{
    TitleCols tc;
    Table *m = titles(c, &tc);
    if (!m || tc.alias_es < 0) return 0;
    for (int i = 0; i < m->nrows; i++) {
        if (text_of(m, i, tc.column)[0] || !ieq(text_of(m, i, tc.alias_es), stem)) continue;
        char real[128];
        if (db_table_name(c, text_of(m, i, tc.table), real, sizeof real)) { snprintf(out, sz, "%s", real); return 1; }
    }
    return 0;
}

/* el trabajo de calc_migrate */
static int db_healthy(sqlite3 *db);

/* Tablas de fábrica nuevas (p. ej. currencies, de la 1.3): las que tiene la base de fábrica y no
 * la del usuario se copian a ésta con sus títulos. No toca ninguna tabla que ya exista. Devuelve
 * cuántas copió (0 si ninguna o si algo falló, sin cambios). */
static int add_missing_factory_tables(Calc *c, const char *defp)
{
    sqlite3 *f = NULL;
    if (sqlite3_open_v2(defp, &f, SQLITE_OPEN_READONLY, NULL) != SQLITE_OK || !db_healthy(f)) { sqlite3_close(f); return 0; }
    char missing[16][128], real[128];
    int nm = 0;
    sqlite3_stmt *st;
    if (sqlite3_prepare_v2(f, "SELECT name FROM sqlite_master WHERE type = 'table' AND substr(name, 1, 1) <> '_' "
                              "AND name NOT LIKE 'sqlite%' ORDER BY name", -1, &st, NULL) == SQLITE_OK) {
        while (sqlite3_step(st) == SQLITE_ROW && nm < 16) {
            const char *nm_ = (const char *)sqlite3_column_text(st, 0);
            if (nm_ && strlen(nm_) < 128 && !db_table_name(c, nm_, real, sizeof real)) snprintf(missing[nm++], 128, "%s", nm_);
        }
        sqlite3_finalize(st);
    }
    sqlite3 *db = nm ? db_open(c, NULL, 0) : NULL;
    if (!db || !db_table_name(c, TITLES_TABLE, real, sizeof real)) { sqlite3_close(f); return 0; }
    char dberr[400] = "";
    int ok = sql_exec(db, "BEGIN IMMEDIATE", dberr, sizeof dberr);
    for (int i = 0; ok && i < nm; i++) {
        Table tb;
        memset(&tb, 0, sizeof tb);
        c->failed = 0;
        ok = (tb.name = dupstr(missing[i])) && table_read(c, f, &tb, missing[i]) && table_write(db, &tb, dberr, sizeof dberr);
        table_clear(&tb);
        /* sus títulos, fila por fila (antes se quitan los que hubiera de una tabla que ya no está) */
        sqlite3_stmt *rd = NULL, *wr = NULL, *del = NULL;
        if (ok && sqlite3_prepare_v2(db, "DELETE FROM " TITLES_TABLE " WHERE \"table\" = ?1 COLLATE NOCASE", -1, &del, NULL) == SQLITE_OK) {
            sqlite3_bind_text(del, 1, missing[i], -1, SQLITE_TRANSIENT);
            ok = sqlite3_step(del) == SQLITE_DONE;
        }
        sqlite3_finalize(del);
        if (ok && sqlite3_prepare_v2(f, "SELECT \"table\", \"column\", title, title_es, alias_es FROM " TITLES_TABLE
                                        " WHERE \"table\" = ?1 COLLATE NOCASE", -1, &rd, NULL) == SQLITE_OK &&
            sqlite3_prepare_v2(db, "INSERT INTO " TITLES_TABLE " (\"table\", \"column\", title, title_es, alias_es) "
                                   "VALUES (?1, ?2, ?3, ?4, ?5)", -1, &wr, NULL) == SQLITE_OK) {
            sqlite3_bind_text(rd, 1, missing[i], -1, SQLITE_TRANSIENT);
            while (ok && sqlite3_step(rd) == SQLITE_ROW) {
                for (int j = 0; j < 5; j++) sqlite3_bind_value(wr, j + 1, sqlite3_column_value(rd, j));
                ok = sqlite3_step(wr) == SQLITE_DONE;
                sqlite3_reset(wr);
            }
        }
        sqlite3_finalize(rd);
        sqlite3_finalize(wr);
    }
    if (ok) ok = sql_exec(db, "COMMIT", dberr, sizeof dberr);
    if (!ok) sql_exec(db, "ROLLBACK", NULL, 0);
    sqlite3_close(f);
    db_free(c);
    c->failed = 0;
    return ok ? nm : 0;
}

static int migrate_run(Calc *c, char *report, size_t sz)
{
    report[0] = 0;
    char dbp[1100], defp[1100], dberr[400] = "";
    data_path(c, DB_FILE, dbp, sizeof dbp);
    data_path(c, DEFAULT_FILE, defp, sizeof defp);
    int has_default = calc_file_exists(defp);
    if (has_default) calc_set_readonly(defp, 1);
    if (!calc_file_exists(dbp) && has_default) {   /* primera vez: la base sale de la de fábrica */
        db_close(c);
        if (!calc_copy_file(defp, dbp)) {
            snprintf(report, sz, TR("no se pudo crear %s a partir de la base de fábrica"), dbp);
            return -1;
        }
    }
    if (has_default && calc_file_exists(dbp)) add_missing_factory_tables(c, defp);
    /* archivos de la 1.1: tablas .csv y ventana.ini */
    static char names[512][256];
    int n = calc_list_dir(data_dir(c), names, 512), nmig = 0;
    if (n > 512) n = 512;
    static int mig[512];
    for (int i = 0; i < n; i++) {
        mig[i] = ends_with(names[i], ".csv") || ieq(names[i], "ventana.ini");
        nmig += mig[i];
    }
    if (!nmig) return 0;
    if (!calc_file_exists(dbp)) {
        snprintf(report, sz, TR("no se encontró la base de datos de fábrica (%s); sus archivos de la versión 1.1 no se tocaron"), defp);
        return -1;
    }
    char ferr[16];
    db_flush(c, ferr, sizeof ferr);
    db_free(c);
    sqlite3 *db = db_open(c, dberr, sizeof dberr);
    if (!db) { snprintf(report, sz, "%s", dberr); return -1; }
    if (settings_has(db, MIGRATED_KEY)) return 0;   /* ya se pasó: son archivos que se dejaron después */

    /* carpeta del respaldo (respaldo-1.1, o respaldo-1.1-2... si ya existe) y copia de la base */
    char bdir[1200], bname[64];
    snprintf(bname, sizeof bname, "%s", TR(BACKUP_11));
    data_path(c, bname, bdir, sizeof bdir);
    for (int k = 2; calc_file_exists(bdir) && k < 100; k++) {
        snprintf(bname, sizeof bname, "%s-%d", TR(BACKUP_11), k);
        data_path(c, bname, bdir, sizeof bdir);
    }
    char bdb[1300];
    snprintf(bdb, sizeof bdb, "%s/%s", bdir, TR("amazingcalc-antes.db"));
    if (!calc_mkdir(bdir) || !calc_copy_file(dbp, bdb)) {
        snprintf(report, sz, TR("no se pudo crear la carpeta de respaldo %s; sus archivos de la versión 1.1 no se tocaron"), bdir);
        return -1;
    }

    char body[6000] = "";
    int ok = sql_exec(db, "BEGIN IMMEDIATE", dberr, sizeof dberr);
    c->failed = 0;
    titles_load(c);
    c->failed = 0;
    static char user_from[64][128], user_to[64][128];   /* tablas propias: nombre en la 1.1 -> en la base */
    int nuser = 0, titles_changed = 0;
    for (int i = 0; ok && i < n; i++) {
        if (!mig[i] || !ends_with(names[i], ".csv") || ieq(names[i], "columnas.csv")) continue;
        char stem[256], path[1400], real[128];
        snprintf(stem, sizeof stem, "%.*s", (int)(strlen(names[i]) - 4), names[i]);
        data_path(c, names[i], path, sizeof path);
        size_t len;
        char *text = calc_read_file(path, &len);
        if (!text) { snprintf(dberr, sizeof dberr, TR("no se pudo leer el archivo %s"), path); ok = 0; break; }
        unsigned long long h = text_hash(text, len);
        free(text);
        int same = 0;
        for (size_t k = 0; k < sizeof FACTORY_11 / sizeof FACTORY_11[0]; k++)
            if (ieq(FACTORY_11[k].file, stem) && FACTORY_11[k].hash == h) same = 1;
        Table u;
        memset(&u, 0, sizeof u);
        int factory = factory_table_of(c, stem, real, sizeof real);
        if (factory && same) {
            rep_add(body, sizeof body, TR("- %s: sin cambios; se usa la tabla %s de la 1.2.\n"), names[i], real);
            continue;
        }
        if (!(u.name = dupstr(stem)) || !csv_load(c, &u, stem, path)) {
            snprintf(dberr, sizeof dberr, "%s", c->failed ? c->err : TR("memoria insuficiente"));
            c->failed = 0;
            table_clear(&u);
            ok = 0;
            break;
        }
        if (factory) {
            Str *s = str_new(real, strlen(real));
            Value v = { V_STR, 0, s, 0, NULL };
            Table *t = s ? get_table(c, v, "migrar") : NULL;
            v_free(v);
            int changed, added, newcols;
            if (t && merge_table(c, t, &u, &changed, &added, &newcols)) {
                ok = table_write(db, t, dberr, sizeof dberr);
                rep_add(body, sizeof body, TR("- %s: se conservan sus cambios en la tabla %s (%d celdas cambiadas, %d filas nuevas, %d columnas nuevas).\n"),
                        names[i], real, changed, added, newcols);
                table_clear(&u);
                continue;
            }
            c->failed = 0;   /* no se pudo combinar: se copia como tabla propia, con otro nombre */
        }
        int fallback = factory;
        /* tabla propia: se copia entera, con un nombre que no choque con otra */
        char name[128];
        if (valid_name(stem, 0) && strlen(stem) <= 60) snprintf(name, sizeof name, "%s", stem);
        else {
            size_t k = 0;
            for (const char *p = stem; *p && k < 50; p++)
                name[k++] = (isalnum((unsigned char)*p) || *p == '-') ? *p : '_';
            name[k] = 0;
            if (!k || name[0] == '_') snprintf(name, sizeof name, "tabla_%d", i + 1);
        }
        char base[128];
        snprintf(base, sizeof base, "%s", name);
        if (fallback) snprintf(name, sizeof name, "%.50s_1_1", base);   /* "elementos" sigue siendo la de fábrica */
        for (int k = 2; db_table_name(c, name, real, sizeof real) && k < 1000; k++)
            snprintf(name, sizeof name, "%.50s_1_1%s%.0d", base, k > 2 ? "_" : "", k > 2 ? k : 0);
        free(u.name);
        u.name = dupstr(name);
        ok = u.name && table_write(db, &u, dberr, sizeof dberr);
        if (ok) {
            rep_add(body, sizeof body, TR("- %s: tabla propia copiada como %s (%d filas).\n"), names[i], name, u.nrows);
            if (nuser < 64) {
                snprintf(user_from[nuser], 128, "%.127s", stem);
                snprintf(user_to[nuser], 128, "%s", name);
                nuser++;
            }
        }
        table_clear(&u);
    }
    /* columnas.csv: títulos de las tablas propias */
    for (int i = 0; ok && i < n; i++) {
        if (!mig[i] || !ieq(names[i], "columnas.csv")) continue;
        char path[1400];
        data_path(c, names[i], path, sizeof path);
        Table u;
        memset(&u, 0, sizeof u);
        TitleCols tc;
        Table *m = titles(c, &tc);
        int cu = -1, cc = -1, ct = -1, cte = -1, added = 0;
        if ((u.name = dupstr("columnas")) && csv_load(c, &u, "columnas", path)) {
            cu = col_index(&u, "tabla"); cc = col_index(&u, "columna"); ct = col_index(&u, "titulo"); cte = col_index(&u, "titulo_en");
        }
        c->failed = 0;
        for (int r = 0; m && cu >= 0 && cc >= 0 && r < u.nrows; r++) {
            const char *tb = text_of(&u, r, cu), *to = NULL;
            for (int k = 0; k < nuser; k++) if (ieq(user_from[k], tb)) to = user_to[k];
            if (!to) continue;
            const char *vals[4] = { to, text_of(&u, r, cc), text_of(&u, r, cte), text_of(&u, r, ct) };
            int cols[4] = { tc.table, tc.column, tc.title, tc.title_es };
            if (!table_add_row(m)) { ok = 0; break; }
            for (int k = 0; k < 4; k++) {
                if (cols[k] < 0 || !vals[k][0]) continue;
                Str *s = str_new(vals[k], strlen(vals[k]));
                if (!s) { ok = 0; break; }
                Value v = { V_STR, 0, s, 0, NULL };
                *cell(m, m->nrows - 1, cols[k]) = v;
            }
            added++;
        }
        table_clear(&u);
        if (added) titles_changed = 1;
        if (nuser || added) rep_add(body, sizeof body, TR("- %s: %d títulos de sus tablas propias.\n"), names[i], added);
        else rep_add(body, sizeof body, TR("- %s: los títulos de las tablas de fábrica ya vienen en la 1.2.\n"), names[i]);
    }
    if (ok && titles_changed) {
        TitleCols tc;
        Table *m = titles(c, &tc);
        if (m) ok = table_write(db, m, dberr, sizeof dberr);
    }
    /* ventana.ini: configuración */
    for (int i = 0; ok && i < n; i++) {
        if (!mig[i] || !ieq(names[i], "ventana.ini")) continue;
        char path[1400];
        data_path(c, names[i], path, sizeof path);
        size_t len;
        char *text = calc_read_file(path, &len);
        int count = 0;
        ok = text && settings_ensure(db, dberr, sizeof dberr) && settings_put_lines(db, text, &count, dberr, sizeof dberr);
        free(text);
        if (ok) rep_add(body, sizeof body, TR("- %s: configuración (%d valores).\n"), names[i], count);
    }
    if (ok) {
        char when[32];
        time_t now = time(NULL);
        strftime(when, sizeof when, "%Y-%m-%d %H:%M", localtime(&now));
        ok = settings_ensure(db, dberr, sizeof dberr) && settings_set(db, MIGRATED_KEY, when, dberr, sizeof dberr) &&
             sql_exec(db, "COMMIT", dberr, sizeof dberr);
    }
    if (!ok) {
        sql_exec(db, "ROLLBACK", NULL, 0);
        db_free(c);
        calc_remove(bdb);   /* el respaldo a medias sobra: no se tocó nada */
        calc_rmdir(bdir);
        snprintf(report, sz, TR("No se pudieron pasar sus datos de la versión 1.1 a la base de datos: %s\nSus archivos no se tocaron."), dberr);
        return -1;
    }
    db_free(c);
    /* los archivos de la 1.1 pasan al respaldo */
    for (int i = 0; i < n; i++) {
        if (!mig[i]) continue;
        char from[1400], to[1500];
        data_path(c, names[i], from, sizeof from);
        snprintf(to, sizeof to, "%s/%s", bdir, names[i]);
        if (!calc_rename(from, to)) rep_add(body, sizeof body, TR("- No se pudo mover %s al respaldo; ya no se usa y se puede borrar.\n"), names[i]);
    }
    snprintf(report, sz, "%s", TR("AmazingCalc 1.2 pasó sus datos de la versión 1.1 a la base de datos amazingcalc.db:\n\n"));
    rep_add(report, sz, "%s", body);
    rep_add(report, sz, TR("\nLos archivos originales y una copia de la base anterior quedaron en la carpeta %s.\n"), bdir);
    char leeme[1400];
    snprintf(leeme, sizeof leeme, "%s/%s", bdir, TR("LEEME.txt"));
    FILE *lf = calc_fopen(leeme, "wb");
    if (lf) {
        fputs("\xEF\xBB\xBF", lf);   /* BOM: el Bloc de notas lo abre como UTF-8 */
        fputs(report, lf);
        fclose(lf);
    }
    return 1;
}

/* ---------- base de fábrica ---------- */

/* API: nombre de la carpeta de datos que hay junto a base: "data" si es la que está (con la base
 * de datos dentro) y no hay "datos"; si no, "datos" */
const char *calc_data_folder(const char *base)
{
    static const char *const NAMES[] = { "datos", "data" };
    static const char *const FILES[] = { DB_FILE, DEFAULT_FILE };
    char p[2400];
    for (int i = 0; i < 2; i++)
        for (int k = 0; k < 2; k++) {
            snprintf(p, sizeof p, "%s/%s/%s", base, NAMES[i], FILES[k]);
            if (calc_file_exists(p)) return NAMES[i];
        }
    return NAMES[0];
}

/* 1 si la conexión pasa la revisión rápida de SQLite */
static int db_healthy(sqlite3 *db)
{
    sqlite3_stmt *st;
    if (sqlite3_prepare_v2(db, "PRAGMA quick_check", -1, &st, NULL) != SQLITE_OK) return 0;
    int ok = sqlite3_step(st) == SQLITE_ROW && !strcmp((const char *)sqlite3_column_text(st, 0), "ok");
    sqlite3_finalize(st);
    return ok;
}

/* API: pasa a la base los datos de una carpeta de la 1.1 (ver arriba). Devuelve 0 si no había
 * nada que pasar, 1 si se pasó (informe en report) o -1 si falló (sin tocar los archivos). El
 * informe sale en el idioma que el usuario tenía en la 1.1 (idioma= de ventana.ini); el idioma
 * del programa no cambia */
int calc_migrate(Calc *c, char *report, size_t sz)
{
    CalcLang before = calc_get_language();
    char ini[1200];
    data_path(c, "ventana.ini", ini, sizeof ini);
    FILE *f = ini[0] ? calc_fopen(ini, "rb") : NULL;
    if (f) {
        char line[256];
        while (fgets(line, sizeof line, f))
            if (!strncmp(line, "idioma=", 7)) calc_set_language(atoi(line + 7) == 1 ? CALC_LANG_EN : CALC_LANG_ES);
        fclose(f);
    }
    int r = migrate_run(c, report, sz);
    calc_set_language(before);
    return r;
}

/* API: instala src como la base de fábrica de la carpeta dir (amazingcalc_default.db, de sólo
 * lectura). Lo usan el Makefile y build.ps1 */
int calc_install_default(const char *src, const char *dir, char *err, size_t errsz)
{
    char to[1100];
    snprintf(to, sizeof to, "%s/%s", dir, DEFAULT_FILE);
    calc_mkdir(dir);
    if (!calc_copy_file(src, to)) { snprintf(err, errsz, TR("no se pudo crear el archivo %s"), to); return 0; }
    calc_set_readonly(to, 1);
    return 1;
}

/* carpeta de las copias de la base: la que ya exista (respaldos o backups) o, la primera vez, la
 * del idioma de los mensajes */
static void backup_dir(Calc *c, char *out, size_t sz)
{
    const char *here = TR(BACKUP_DIR);
    data_path(c, here, out, sz);
    if (calc_file_exists(out)) return;
    const char *other = !strcmp(here, BACKUP_DIR) ? calc_tr_en(BACKUP_DIR) : BACKUP_DIR;
    data_path(c, other, out, sz);
    if (!calc_file_exists(out)) data_path(c, here, out, sz);
}

/* guarda las tablas con cambios, cierra la base y la copia en datos/respaldos/amazingcalc-
 * AAAAMMDD-HHMMSS.db (ruta en bpath); 0 si no se pudo (la carpeta queda en rdir) */
static int make_backup(Calc *c, char *bpath, size_t bsz, char *rdir, size_t rsz)
{
    char ferr[16], dbp[1100];
    db_flush(c, ferr, sizeof ferr);
    db_close(c);
    data_path(c, DB_FILE, dbp, sizeof dbp);
    backup_dir(c, rdir, rsz);
    char stamp[32];
    time_t now = time(NULL);
    strftime(stamp, sizeof stamp, "%Y%m%d-%H%M%S", localtime(&now));
    snprintf(bpath, bsz, "%s/amazingcalc-%s.db", rdir, stamp);
    /* dos copias en el mismo segundo: -2, -3... */
    for (int k = 2; calc_file_exists(bpath) && k < 100; k++) snprintf(bpath, bsz, "%s/amazingcalc-%s-%d.db", rdir, stamp, k);
#ifdef _WIN32
    for (char *s = bpath; *s; s++) if (*s == '/') *s = '\\';   /* la ruta se muestra en los mensajes */
#endif
    return calc_mkdir(rdir) && calc_copy_file(dbp, bpath);
}

/* API: restaura las tablas de fábrica (table NULL: todas; si no, sólo esa) desde
 * amazingcalc_default.db. Las tablas propias y la configuración se conservan; antes se copia la
 * base en datos/respaldos/. Si la base está dañada, se reemplaza entera. 0 con el error en report */
int calc_db_restore(Calc *c, const char *table, char *report, size_t sz)
{
    report[0] = 0;
    char dbp[1100], defp[1100], dberr[400] = "";
    data_path(c, DB_FILE, dbp, sizeof dbp);
    data_path(c, DEFAULT_FILE, defp, sizeof defp);
    sqlite3 *f = NULL;
    if (!calc_file_exists(defp)) { snprintf(report, sz, TR("no se encontró la base de fábrica %s"), defp); return 0; }
    if (sqlite3_open_v2(defp, &f, SQLITE_OPEN_READONLY, NULL) != SQLITE_OK || !db_healthy(f)) {
        sqlite3_close(f);
        snprintf(report, sz, TR("la base de fábrica %s está dañada; vuelva a copiarla desde el paquete de AmazingCalc"), defp);
        return 0;
    }
    /* tablas de fábrica que se restauran */
    static char list[64][128];
    int nl = 0;
    char want[128] = "";
    if (table && *table) {
        char key[128];
        if (table_by_title(c, table, key, sizeof key)) snprintf(want, sizeof want, "%s", key);
        else snprintf(want, sizeof want, "%s", table);
    }
    sqlite3_stmt *st;
    if (sqlite3_prepare_v2(f, "SELECT name FROM sqlite_master WHERE type = 'table' AND substr(name, 1, 1) <> '_' "
                              "AND name NOT LIKE 'sqlite%' ORDER BY name", -1, &st, NULL) == SQLITE_OK) {
        while (sqlite3_step(st) == SQLITE_ROW && nl < 64) {
            const char *nm = (const char *)sqlite3_column_text(st, 0);
            if (nm && strlen(nm) < 128 && (!want[0] || ieq(nm, want))) snprintf(list[nl++], 128, "%s", nm);
        }
        sqlite3_finalize(st);
    }
    if (!nl) {
        sqlite3_close(f);
        snprintf(report, sz, TR("la tabla '%s' no es una tabla de fábrica"), want);
        return 0;
    }
    /* copia de la base actual en datos/respaldos */
    char ferr[16], bpath[1400], rdir[1200];
    if (calc_file_exists(dbp) && !make_backup(c, bpath, sizeof bpath, rdir, sizeof rdir)) {
        sqlite3_close(f);
        snprintf(report, sz, TR("no se pudo guardar una copia de la base en %s; no se restauró nada"), rdir);
        return 0;
    }
    sqlite3 *db = calc_file_exists(dbp) ? db_open(c, NULL, 0) : NULL;
    if (!db || !db_healthy(db) || !db_table_name(c, TITLES_TABLE, ferr, sizeof ferr)) {
        /* dañada o vacía: se reemplaza entera */
        db_close(c);
        sqlite3_close(f);
        char j[1120];
        snprintf(j, sizeof j, "%s-journal", dbp);
        calc_remove(j);
        if (!calc_remove(dbp) || !calc_copy_file(defp, dbp)) {
            snprintf(report, sz, TR("no se pudo reemplazar %s"), dbp);
            return 0;
        }
        snprintf(report, sz, "%s", TR("La base de datos estaba dañada y se reemplazó entera por la de fábrica. Sus tablas propias y la configuración no se pudieron conservar.\n"));
        if (calc_file_exists(bpath)) rep_add(report, sz, TR("La base anterior quedó en %s.\n"), bpath);
        return 1;
    }
    int ok = sql_exec(db, "BEGIN IMMEDIATE", dberr, sizeof dberr);
    for (int i = 0; ok && i < nl; i++) {
        Table t;
        memset(&t, 0, sizeof t);
        c->failed = 0;
        ok = (t.name = dupstr(list[i])) && table_read(c, f, &t, list[i]) && table_write(db, &t, dberr, sizeof dberr);
        if (!ok && !dberr[0]) snprintf(dberr, sizeof dberr, "%s", c->failed ? c->err : "?");
        table_clear(&t);
    }
    /* títulos: los de las tablas restauradas vuelven a ser los de fábrica; los demás se conservan */
    if (ok) {
        Table ft, mt;
        memset(&ft, 0, sizeof ft);
        memset(&mt, 0, sizeof mt);
        ok = (ft.name = dupstr(TITLES_TABLE)) && table_read(c, f, &ft, TITLES_TABLE) && table_read(c, db, &mt, TITLES_TABLE);
        int fcol = ok ? col_index(&ft, "table") : -1, mcol = ok ? col_index(&mt, "table") : -1;
        if (ok && fcol >= 0) {
            /* filas propias primero, después las de fábrica de las tablas restauradas */
            Table nt;
            memset(&nt, 0, sizeof nt);
            nt.name = dupstr(TITLES_TABLE);
            nt.ncols = ft.ncols;
            nt.cols = calloc((size_t)ft.ncols, sizeof *nt.cols);
            for (int j = 0; nt.cols && j < ft.ncols; j++) nt.cols[j] = dupstr(ft.cols[j]);
            for (int pass = 0; ok && pass < 2; pass++) {
                Table *src = pass ? &ft : &mt;
                int sc = pass ? fcol : mcol;
                for (int r = 0; ok && sc >= 0 && r < src->nrows; r++) {
                    int restored = 0;
                    for (int k = 0; k < nl; k++) if (ieq(text_of(src, r, sc), list[k])) restored = 1;
                    if (restored != pass) continue;
                    if (!table_add_row(&nt)) { ok = 0; break; }
                    for (int j = 0; j < nt.ncols; j++) {
                        int from = col_index(src, nt.cols[j]);
                        if (from >= 0) *cell(&nt, nt.nrows - 1, j) = v_copy(*cell(src, r, from));
                    }
                }
            }
            if (ok) ok = table_write(db, &nt, dberr, sizeof dberr);
            table_clear(&nt);
        }
        table_clear(&ft);
        table_clear(&mt);
    }
    if (ok) ok = sql_exec(db, "COMMIT", dberr, sizeof dberr);
    if (!ok) sql_exec(db, "ROLLBACK", NULL, 0);
    sqlite3_close(f);
    db_free(c);
    c->failed = 0;
    if (!ok) { snprintf(report, sz, TR("no se pudo restaurar la base de fábrica: %s"), dberr); return 0; }
    snprintf(report, sz, TR("Se restauraron %d tablas de fábrica:"), nl);
    for (int i = 0; i < nl; i++) rep_add(report, sz, "%s %s", i ? "," : "", list[i]);
    rep_add(report, sz, TR(".\nSus tablas propias, funciones, memorias y configuración se conservan.\nCopia de la base anterior: %s\n"), bpath);
    return 1;
}

/* ======================================================================
 * Edición de tablas y columnas desde la ventana Tablas
 *
 * Las tablas de fábrica (las que vienen en amazingcalc_default.db) no se pueden borrar ni
 * renombrar, y sus columnas de fábrica no se pueden borrar: así los programas y las ventanas que
 * las usan siguen funcionando. Siempre se pueden volver a poner como vienen (calc_db_restore y
 * calc_table_restore_row).
 * ====================================================================== */

/* la base de fábrica, sólo para leer (NULL si no está o está dañada) */
static sqlite3 *default_open(Calc *c)
{
    char defp[1100];
    data_path(c, DEFAULT_FILE, defp, sizeof defp);
    sqlite3 *f = NULL;
    if (!defp[0] || !calc_file_exists(defp) || sqlite3_open_v2(defp, &f, SQLITE_OPEN_READONLY, NULL) != SQLITE_OK) {
        sqlite3_close(f);
        return NULL;
    }
    return f;
}

/* 1 si la base de fábrica tiene la tabla (col NULL) o la columna col de la tabla */
static int default_has(sqlite3 *f, const char *table, const char *col)
{
    char id[140], q[220];
    sql_ident(table, id, sizeof id);
    snprintf(q, sizeof q, "PRAGMA table_info(%s)", id);
    sqlite3_stmt *st;
    if (!f || sqlite3_prepare_v2(f, q, -1, &st, NULL) != SQLITE_OK) return 0;
    int found = 0, any = 0;
    while (!found && sqlite3_step(st) == SQLITE_ROW) {
        any = 1;
        const char *nm = (const char *)sqlite3_column_text(st, 1);
        if (col && nm && ieq(nm, col)) found = 1;
    }
    sqlite3_finalize(st);
    return col ? found : any;
}

/* nombre real de una tabla de la base (por nombre, nombre en español o título) */
static int real_table(Calc *c, const char *name, char *out, size_t sz)
{
    char key[128];
    if (db_table_name(c, name, out, sz)) return 1;
    return table_by_title(c, name, key, sizeof key) && db_table_name(c, key, out, sz);
}

/* API: 1 si la tabla viene con AmazingCalc (está en la base de fábrica) */
int calc_table_is_factory(Calc *c, const char *table)
{
    char real[128];
    if (!real_table(c, table, real, sizeof real)) return 0;
    sqlite3 *f = default_open(c);
    int r = default_has(f, real, NULL);
    sqlite3_close(f);
    return r;
}

/* API: 1 si la columna col de la tabla viene con AmazingCalc */
int calc_table_col_is_factory(Calc *c, const char *table, int col)
{
    Table *t = api_table(c, table, NULL, 0);
    if (!t || col < 0 || col >= t->ncols) return 0;
    sqlite3 *f = default_open(c);
    int r = default_has(f, t->name, t->cols[col]);
    sqlite3_close(f);
    return r;
}

/* ejecuta una orden SQL con hasta dos textos (?1, ?2); 0 con el error en err */
static int sql_exec2(sqlite3 *db, const char *q, const char *a, const char *b, char *err, size_t errsz)
{
    sqlite3_stmt *st;
    int ok = sqlite3_prepare_v2(db, q, -1, &st, NULL) == SQLITE_OK;
    if (ok) {
        if (a) sqlite3_bind_text(st, 1, a, -1, SQLITE_TRANSIENT);
        if (b) sqlite3_bind_text(st, 2, b, -1, SQLITE_TRANSIENT);
        ok = sqlite3_step(st) == SQLITE_DONE;
        sqlite3_finalize(st);
    }
    if (!ok && err && errsz) snprintf(err, errsz, "%s", sqlite3_errmsg(db));
    return ok;
}

/* API: borra la columna col (no las de fábrica) y su título, y guarda la tabla */
int calc_table_delete_column(Calc *c, const char *table, int col, char *err, size_t errsz)
{
    Table *t = api_table(c, table, err, errsz);
    if (!t) return 0;
    if (col < 0 || col >= t->ncols) { snprintf(err, errsz, "%s", TR("columna inexistente")); return 0; }
    if (t->ncols == 1) { snprintf(err, errsz, "%s", TR("una tabla necesita al menos una columna")); return 0; }
    if (calc_table_col_is_factory(c, t->name, col)) {
        snprintf(err, errsz, TR("la columna '%s' viene con AmazingCalc y no se puede borrar"), t->cols[col]);
        return 0;
    }
    char name[200];
    snprintf(name, sizeof name, "%s", t->cols[col]);
    for (int i = 0; i < t->nrows; i++) {
        Value *row = t->cells + (size_t)i * (size_t)t->ncols;
        v_free(row[col]);
    }
    /* compacta las celdas sin la columna */
    size_t k = 0;
    for (int i = 0; i < t->nrows; i++)
        for (int j = 0; j < t->ncols; j++)
            if (j != col) t->cells[k++] = t->cells[(size_t)i * (size_t)t->ncols + (size_t)j];
    free(t->cols[col]);
    memmove(&t->cols[col], &t->cols[col + 1], (size_t)(t->ncols - col - 1) * sizeof *t->cols);
    t->ncols--;
    t->dirty = 1;
    char tname[128];
    snprintf(tname, sizeof tname, "%s", t->name);
    if (!table_save(c, t, err, errsz)) return 0;
    char tmp[16];
    if (db_table_name(c, TITLES_TABLE, tmp, sizeof tmp)) {   /* su título ya no sirve */
        calc_reload_tables(c);
        sqlite3 *db = db_open(c, NULL, 0);
        if (db) sql_exec2(db, "DELETE FROM " TITLES_TABLE " WHERE \"table\" = ?1 COLLATE NOCASE AND \"column\" = ?2 COLLATE NOCASE",
                          tname, name, NULL, 0);
    }
    return 1;
}

/* comprueba el nombre de una tabla nueva: válido y sin usar */
static int new_table_name_ok(Calc *c, const char *to, char *err, size_t errsz)
{
    char real[128];
    if (!to || !valid_name(to, 0)) {
        snprintf(err, errsz, TR("nombre de tabla inválido \"%s\" (use letras, números, '_' o '-')"), to ? to : "");
        return 0;
    }
    if (real_table(c, to, real, sizeof real)) { snprintf(err, errsz, TR("ya existe la tabla '%s'"), to); return 0; }
    return 1;
}

/* API: cambia el nombre de una tabla propia (con sus títulos); 0 con el error en err */
int calc_table_rename(Calc *c, const char *from, const char *to, char *err, size_t errsz)
{
    char real[128];
    if (!real_table(c, from, real, sizeof real)) { snprintf(err, errsz, TR("no existe la tabla '%s'"), from); return 0; }
    if (real[0] == '_' || calc_table_is_factory(c, real)) {
        snprintf(err, errsz, TR("la tabla '%s' viene con AmazingCalc y no se puede renombrar ni borrar"), real);
        return 0;
    }
    if (!new_table_name_ok(c, to, err, errsz)) return 0;
    calc_reload_tables(c);
    sqlite3 *db = db_open(c, err, errsz);
    if (!db) return 0;
    char a[140], b[140], q[400], dberr[300] = "";
    sql_ident(real, a, sizeof a);
    sql_ident(to, b, sizeof b);
    snprintf(q, sizeof q, "ALTER TABLE %s RENAME TO %s", a, b);
    int ok = sql_exec(db, "BEGIN IMMEDIATE", dberr, sizeof dberr) && sql_exec(db, q, dberr, sizeof dberr);
    char tmp[16];
    if (ok && db_table_name(c, TITLES_TABLE, tmp, sizeof tmp))
        ok = sql_exec2(db, "UPDATE " TITLES_TABLE " SET \"table\" = ?2 WHERE \"table\" = ?1 COLLATE NOCASE", real, to, dberr, sizeof dberr);
    if (ok && db_table_name(c, VERSIONS_TABLE, tmp, sizeof tmp))
        ok = sql_exec2(db, "DELETE FROM " VERSIONS_TABLE " WHERE name = ?1 COLLATE NOCASE", real, NULL, dberr, sizeof dberr);
    if (ok) ok = sql_exec(db, "COMMIT", dberr, sizeof dberr);
    if (!ok) { sql_exec(db, "ROLLBACK", NULL, 0); snprintf(err, errsz, "%s", dberr); }
    return ok;
}

/* API: copia una tabla (filas y títulos) con otro nombre; 0 con el error en err */
int calc_table_copy(Calc *c, const char *from, const char *to, char *err, size_t errsz)
{
    Table *t = api_table(c, from, err, errsz);
    if (!t) return 0;
    if (!new_table_name_ok(c, to, err, errsz)) return 0;
    char real[128];
    snprintf(real, sizeof real, "%s", t->name);
    calc_reload_tables(c);
    sqlite3 *db = db_open(c, err, errsz);
    if (!db) return 0;
    char a[140], b[140], q[400], dberr[300] = "", tmp[16];
    sql_ident(real, a, sizeof a);
    sql_ident(to, b, sizeof b);
    snprintf(q, sizeof q, "CREATE TABLE %s AS SELECT * FROM %s ORDER BY rowid", b, a);
    int ok = sql_exec(db, "BEGIN IMMEDIATE", dberr, sizeof dberr) && sql_exec(db, q, dberr, sizeof dberr);
    if (ok && db_table_name(c, TITLES_TABLE, tmp, sizeof tmp)) {
        /* los títulos de la copia, con el nombre nuevo; los alias en español no (son de la original) */
        ok = sql_exec2(db, "CREATE TEMP TABLE _copy AS SELECT * FROM " TITLES_TABLE " WHERE \"table\" = ?1 COLLATE NOCASE",
                       real, NULL, dberr, sizeof dberr) &&
             sql_exec2(db, "UPDATE temp._copy SET \"table\" = ?1", to, NULL, dberr, sizeof dberr);
        if (ok) {
            sqlite3_stmt *st;
            if (sqlite3_prepare_v2(db, "SELECT 1 FROM pragma_table_info('" TITLES_TABLE "') WHERE name = 'alias_es'", -1, &st, NULL) == SQLITE_OK) {
                if (sqlite3_step(st) == SQLITE_ROW) ok = sql_exec(db, "UPDATE temp._copy SET alias_es = NULL", dberr, sizeof dberr);
                sqlite3_finalize(st);
            }
        }
        /* el título de la tabla dice que es una copia (así no se confunde con la original) */
        if (ok) {
            sqlite3_stmt *st;
            if (sqlite3_prepare_v2(db, "SELECT 1 FROM pragma_table_info('" TITLES_TABLE "') WHERE name = 'title_es'", -1, &st, NULL) == SQLITE_OK) {
                if (sqlite3_step(st) == SQLITE_ROW)
                    ok = sql_exec(db, "UPDATE temp._copy SET title_es = title_es || ' (copia)' WHERE coalesce(\"column\", '') = '' AND title_es <> ''",
                                  dberr, sizeof dberr);
                sqlite3_finalize(st);
            }
            if (ok) ok = sql_exec(db, "UPDATE temp._copy SET title = title || ' (copy)' WHERE coalesce(\"column\", '') = '' AND title <> ''",
                                  dberr, sizeof dberr);
        }
        if (ok) ok = sql_exec(db, "INSERT INTO " TITLES_TABLE " SELECT * FROM temp._copy", dberr, sizeof dberr);
        sql_exec(db, "DROP TABLE IF EXISTS temp._copy", NULL, 0);
    }
    if (ok) ok = sql_exec(db, "COMMIT", dberr, sizeof dberr);
    if (!ok) { sql_exec(db, "ROLLBACK", NULL, 0); snprintf(err, errsz, "%s", dberr); }
    return ok;
}

/* API: borra una tabla propia y sus títulos; 0 con el error en err */
int calc_table_drop(Calc *c, const char *table, char *err, size_t errsz)
{
    char real[128];
    if (!real_table(c, table, real, sizeof real)) { snprintf(err, errsz, TR("no existe la tabla '%s'"), table); return 0; }
    if (real[0] == '_' || calc_table_is_factory(c, real)) {
        snprintf(err, errsz, TR("la tabla '%s' viene con AmazingCalc y no se puede renombrar ni borrar"), real);
        return 0;
    }
    calc_table_forget(c, real);
    calc_reload_tables(c);
    sqlite3 *db = db_open(c, err, errsz);
    if (!db) return 0;
    char a[140], q[300], dberr[300] = "", tmp[16];
    sql_ident(real, a, sizeof a);
    snprintf(q, sizeof q, "DROP TABLE %s", a);
    int ok = sql_exec(db, "BEGIN IMMEDIATE", dberr, sizeof dberr) && sql_exec(db, q, dberr, sizeof dberr);
    if (ok && db_table_name(c, TITLES_TABLE, tmp, sizeof tmp))
        ok = sql_exec2(db, "DELETE FROM " TITLES_TABLE " WHERE \"table\" = ?1 COLLATE NOCASE", real, NULL, dberr, sizeof dberr);
    if (ok && db_table_name(c, VERSIONS_TABLE, tmp, sizeof tmp))
        ok = sql_exec2(db, "DELETE FROM " VERSIONS_TABLE " WHERE name = ?1 COLLATE NOCASE", real, NULL, dberr, sizeof dberr);
    if (ok) ok = sql_exec(db, "COMMIT", dberr, sizeof dberr);
    if (!ok) { sql_exec(db, "ROLLBACK", NULL, 0); snprintf(err, errsz, "%s", dberr); }
    return ok;
}

/* API: vuelve a poner una fila de una tabla de fábrica como viene (la busca en la base de fábrica
 * por su clave: número del elemento, símbolo, nombre del alimento...). Devuelve 1 si la restauró
 * (sin guardar: la tabla queda con cambios), 0 con el motivo en err */
int calc_table_restore_row(Calc *c, const char *table, int row, char *err, size_t errsz)
{
    Table *t = api_table(c, table, err, errsz);
    if (!t) return 0;
    if (row < 0 || row >= t->nrows) { snprintf(err, errsz, "%s", TR("fila inexistente")); return 0; }
    int fk = -1;
    for (size_t i = 0; i < sizeof FACTORY_KEYS / sizeof FACTORY_KEYS[0]; i++)
        if (ieq(FACTORY_KEYS[i].table, t->name)) fk = (int)i;
    sqlite3 *f = fk >= 0 ? default_open(c) : NULL;
    if (!f) { snprintf(err, errsz, TR("la tabla '%s' no es una tabla de fábrica"), t->name); return 0; }
    Table ft;
    memset(&ft, 0, sizeof ft);
    c->failed = 0;
    int ok = (ft.name = dupstr(t->name)) && table_read(c, f, &ft, t->name);
    sqlite3_close(f);
    c->failed = 0;
    int k1 = ok ? col_index(t, FACTORY_KEYS[fk].k1) : -1, k2 = FACTORY_KEYS[fk].k2 ? col_index(t, FACTORY_KEYS[fk].k2) : -2;
    int f1 = ok ? col_index(&ft, FACTORY_KEYS[fk].k1) : -1, f2 = FACTORY_KEYS[fk].k2 ? col_index(&ft, FACTORY_KEYS[fk].k2) : -2;
    int found = -1;
    if (ok && k1 >= 0 && f1 >= 0 && k2 != -1 && f2 != -1) {
        for (int i = 0; i < ft.nrows && found < 0; i++)
            if (value_same(*cell(t, row, k1), *cell(&ft, i, f1)) && (k2 < 0 || value_same(*cell(t, row, k2), *cell(&ft, i, f2))))
                found = i;
    }
    if (found < 0) {
        snprintf(err, errsz, "%s", TR("esta fila no viene con AmazingCalc (o cambió su clave); no hay valores de fábrica para ella"));
        table_clear(&ft);
        return 0;
    }
    for (int j = 0; j < ft.ncols; j++) {
        int to = col_index(t, ft.cols[j]);
        if (to < 0) continue;
        Value *p = cell(t, row, to);
        v_free(*p);
        *p = v_copy(*cell(&ft, found, j));
    }
    t->dirty = 1;
    table_clear(&ft);
    return 1;
}

/* API: copia la base en datos/respaldos (ruta en out); 0 con el error en err */
int calc_db_backup(Calc *c, char *out, size_t outsz, char *err, size_t errsz)
{
    char rdir[1200];
    if (make_backup(c, out, outsz, rdir, sizeof rdir)) return 1;
    snprintf(err, errsz, TR("no se pudo guardar una copia de la base en %s"), rdir);
    return 0;
}
