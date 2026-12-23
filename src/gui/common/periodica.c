/* periodica.c — datos, posición, colores y fichas de la tabla periódica y de las partículas
 * (ver periodica.h) */
#include "periodica.h"
#include "textos.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ---------- lectura de tablas ---------- */

/* columna de la tabla llamada name (su encabezado o su nombre en español de la 1.1, que la tabla
 * _titles traduce: "nombre" es name_es y "nombre_en" es name), o -1 */
static int column(Calc *c, const char *table, int cols, const char *name)
{
    (void)cols;
    return calc_table_find_col(c, table, name);
}

/* celda con todas sus cifras ("" si la columna no existe o está vacía) */
static void cell(Calc *c, const char *table, int row, int col, char *buf, size_t sz)
{
    buf[0] = 0;
    if (col >= 0 && !calc_table_cell_exact(c, table, row, col, buf, sz)) buf[0] = 0;
}

static int english(void) { return calc_get_language() == CALC_LANG_EN; }

/* texto de la tabla en el idioma de la interfaz: la gemela _en si tiene algo; si no, T(es) */
static const char *in_lang(const char *es, const char *en) { return english() && en[0] ? en : T(es); }

/* s es un número completo */
static int is_number(const char *s, double *out)
{
    if (!s || !*s) return 0;
    char *end;
    double d = strtod(s, &end);
    while (*end == ' ') end++;
    if (*end || end == s) return 0;
    if (out) *out = d;
    return 1;
}

/* número con hasta 'dec' decimales, sin ceros sobrantes */
static void fmt_fixed(double d, int dec, char *out, size_t sz)
{
    snprintf(out, sz, "%.*f", dec, d);
    if (strchr(out, '.')) {
        size_t n = strlen(out);
        while (n && out[n - 1] == '0') out[--n] = 0;
        if (n && out[n - 1] == '.') out[--n] = 0;
    }
    if (!strcmp(out, "-0")) snprintf(out, sz, "0");
}

/* ---------- ficha ---------- */

static void det_add(Detail *d, const char *label, const char *value, const char *insert)
{
    if (d->nrows >= DET_ROWS) return;
    DetRow *r = &d->rows[d->nrows++];
    snprintf(r->label, sizeof r->label, "%s", label);
    snprintf(r->value, sizeof r->value, "%s", value && *value ? value : "—");
    snprintf(r->insert, sizeof r->insert, "%s", value && *value && insert ? insert : "");
}

/* fila con un número y su unidad; se inserta el número */
static void det_num(Detail *d, const char *label, const char *num, const char *unit)
{
    char v[200];
    if (!num || !*num) { det_add(d, label, "", NULL); return; }
    snprintf(v, sizeof v, "%s%s%s", num, unit && *unit ? " " : "", unit ? unit : "");
    det_add(d, label, v, is_number(num, NULL) ? num : NULL);
}

char *det_text(const Detail *d, char *out, size_t sz)
{
    size_t n = 0;
    out[0] = 0;
    n += snprintf(out + n, n < sz ? sz - n : 0, "%s (%s)\n%s\n", d->title, d->big, d->subtitle);
    for (int i = 0; i < d->nrows && n < sz; i++)
        n += snprintf(out + n, sz - n, "%s: %s\n", d->rows[i].label, d->rows[i].value);
    return out;
}

/* ---------- tabla periódica ---------- */

int pt_load(Calc *c, PtElement *el, int max, char *err, size_t errsz)
{
    const char *tb = "elements";
    int rows, cols;
    if (!calc_table_size(c, tb, &rows, &cols, err, errsz)) return 0;
#define COL(v, name) int v = column(c, tb, cols, name)
    COL(cz, "numero"); COL(cs, "simbolo"); COL(cn, "nombre"); COL(cne, "nombre_en");
    COL(cce, "categoria_en"); COL(cee, "estado_en"); COL(cde, "descubrimiento_en");
    COL(cm, "masa"); COL(cg, "grupo"); COL(cp, "periodo"); COL(cb, "bloque");
    COL(cc, "categoria"); COL(ce, "estado"); COL(cx, "electronegatividad");
    COL(cconf, "configuracion"); COL(crad, "radio_pm"); COL(cion, "ionizacion_eV");
    COL(caff, "afinidad_eV"); COL(cox, "oxidacion"); COL(cmelt, "fusion_K");
    COL(cboil, "ebullicion_K"); COL(cdens, "densidad_g_cm3"); COL(cdisc, "descubrimiento");
    COL(cradio, "radiactivo");
#undef COL
    if (cz < 0 || cs < 0 || cp < 0) {
        snprintf(err, errsz, "%s", T("La tabla elementos no tiene las columnas numero, simbolo y periodo."));
        return 0;
    }
    int n = 0;
    char buf[128];
    for (int i = 0; i < rows && n < max; i++) {
        PtElement *e = &el[n];
        memset(e, 0, sizeof *e);
        cell(c, tb, i, cz, buf, sizeof buf); e->z = atoi(buf);
        cell(c, tb, i, cp, buf, sizeof buf); e->period = atoi(buf);
        cell(c, tb, i, cg, buf, sizeof buf); e->group = atoi(buf);
        if (e->z <= 0 || e->period <= 0) continue;
        cell(c, tb, i, cs, e->sym, sizeof e->sym);
        cell(c, tb, i, cn, e->name, sizeof e->name);
        cell(c, tb, i, cne, e->name_en, sizeof e->name_en);
        cell(c, tb, i, cce, e->cat_en, sizeof e->cat_en);
        cell(c, tb, i, cee, e->state_en, sizeof e->state_en);
        cell(c, tb, i, cde, e->disc_en, sizeof e->disc_en);
        cell(c, tb, i, cm, e->mass, sizeof e->mass);
        cell(c, tb, i, cb, e->block, sizeof e->block);
        cell(c, tb, i, cc, e->cat, sizeof e->cat);
        cell(c, tb, i, ce, e->state, sizeof e->state);
        cell(c, tb, i, cx, e->en, sizeof e->en);
        cell(c, tb, i, cconf, e->conf, sizeof e->conf);
        cell(c, tb, i, crad, e->radius, sizeof e->radius);
        cell(c, tb, i, cion, e->ion, sizeof e->ion);
        cell(c, tb, i, caff, e->aff, sizeof e->aff);
        cell(c, tb, i, cox, e->ox, sizeof e->ox);
        cell(c, tb, i, cmelt, e->melt, sizeof e->melt);
        cell(c, tb, i, cboil, e->boil, sizeof e->boil);
        cell(c, tb, i, cdens, e->dens, sizeof e->dens);
        cell(c, tb, i, cdisc, e->disc, sizeof e->disc);
        cell(c, tb, i, cradio, buf, sizeof buf); e->radioactive = atoi(buf) != 0;
        n++;
    }
    return n;
}

const char *pt_name(const PtElement *e)
{
    return english() && e->name_en[0] ? e->name_en : e->name;
}

int pt_place(const PtElement *e, int *row, int *col)
{
    if (e->group >= 1 && e->group <= 18 && e->period >= 1 && e->period <= 7) {
        *row = e->period - 1;
        *col = e->group - 1;
        return 1;
    }
    /* sin grupo: lantánidos (57-70) y actínidos (89-102) en las filas de abajo */
    if (e->period == 6 && e->z >= 57 && e->z <= 70) { *row = 8; *col = 2 + (e->z - 57); return 1; }
    if (e->period == 7 && e->z >= 89 && e->z <= 102) { *row = 9; *col = 2 + (e->z - 89); return 1; }
    return 0;
}

static const struct { const char *name; unsigned light, dark; } CATS[PT_NCATS] = {
    { "metal alcalino",        0xFFA8A0, 0x7A3530 },
    { "metal alcalinotérreo",  0xFFD49E, 0x7A5528 },
    { "metal de transición",   0xF6E49A, 0x6E6228 },
    { "metal del bloque p",    0xC9E5A5, 0x44602C },
    { "metaloide",             0xA9DCC6, 0x2E6352 },
    { "no metal",              0xA9D0F5, 0x2E5277 },
    { "halógeno",              0x9EE2E6, 0x266A6E },
    { "gas noble",             0xD2BCF2, 0x56407A },
    { "lantánido",             0xF6BCDA, 0x7A3A5C },
    { "actínido",              0xE9C2B4, 0x6A4436 },
    { "desconocida",           0xD9D9D9, 0x4A4A4A },
};

const char *pt_category(int i)
{
    return i >= 0 && i < PT_NCATS ? CATS[i].name : "";
}

unsigned pt_color(const char *cat, int dark)
{
    for (int i = 0; i < PT_NCATS; i++)
        if (!strcmp(cat, CATS[i].name)) return dark ? CATS[i].dark : CATS[i].light;
    return dark ? CATS[PT_NCATS - 1].dark : CATS[PT_NCATS - 1].light;
}

void pt_insert_text(const PtElement *e, int formula, char *out, size_t sz)
{
    if (formula) snprintf(out, sz, calc_tr("buscar(\"elementos\", \"simbolo\", \"%s\", \"masa\")"), e->sym);
    else snprintf(out, sz, "%s", e->mass[0] ? e->mass : "0");
}

/* temperatura en kelvin, con su valor en grados Celsius */
static void det_kelvin(Detail *d, const char *label, const char *k)
{
    double v;
    if (!is_number(k, &v)) { det_add(d, label, k, NULL); return; }
    char cel[32], txt[96];
    fmt_fixed(v - 273.15, 2, cel, sizeof cel);
    snprintf(txt, sizeof txt, "%s K  (%s °C)", k, cel);
    det_add(d, label, txt, k);
}

void pt_detail(const PtElement *e, int dark, Detail *d)
{
    memset(d, 0, sizeof *d);
    snprintf(d->big, sizeof d->big, "%s", e->sym);
    snprintf(d->corner, sizeof d->corner, "%d", e->z);
    snprintf(d->title, sizeof d->title, "%s", pt_name(e));
    snprintf(d->subtitle, sizeof d->subtitle, "%s", in_lang(e->cat, e->cat_en));
    snprintf(d->window, sizeof d->window, "%s — %s", pt_name(e), T("Datos del elemento"));
    d->color = pt_color(e->cat, dark);
    d->radioactive = e->radioactive;

    char num[32];
    if (english()) det_add(d, T("Nombre en español"), e->name, NULL);
    else det_add(d, T("Nombre en inglés"), e->name_en, NULL);
    snprintf(num, sizeof num, "%d", e->z);
    det_add(d, T("Número atómico"), num, num);
    det_num(d, T("Masa atómica"), e->mass, "u");
    if (e->group) { snprintf(num, sizeof num, "%d", e->group); det_add(d, T("Grupo"), num, num); }
    else det_add(d, T("Grupo"), T(e->period == 6 ? "lantánido" : "actínido"), NULL);
    snprintf(num, sizeof num, "%d", e->period);
    det_add(d, T("Período"), num, num);
    det_add(d, T("Bloque"), e->block, NULL);
    det_add(d, T("Categoría"), in_lang(e->cat, e->cat_en), NULL);
    det_add(d, T("Estado a 25 °C"), in_lang(e->state, e->state_en), NULL);
    det_add(d, T("Radiactivo"), e->radioactive ? T("sí: no tiene isótopos estables") : T("no"), NULL);
    det_add(d, T("Configuración electrónica"), e->conf, NULL);
    det_num(d, T("Electronegatividad (Pauling)"), e->en, "");
    det_num(d, T("Radio de van der Waals"), e->radius, "pm");
    det_num(d, T("Energía de ionización"), e->ion, "eV");
    det_num(d, T("Afinidad electrónica"), e->aff, "eV");
    det_add(d, T("Estados de oxidación"), e->ox, NULL);
    det_kelvin(d, T("Punto de fusión"), e->melt);
    det_kelvin(d, T("Punto de ebullición"), e->boil);
    det_num(d, T("Densidad"), e->dens, "g/cm³");
    det_add(d, T("Descubrimiento"), e->disc[0] && !is_number(e->disc, NULL) ? in_lang(e->disc, e->disc_en) : e->disc, NULL);
}

/* ---------- partículas ---------- */

/* lugar de cada partícula en la cuadrícula (columna, fila) */
static const struct { const char *sym; signed char col, row; } PLACES[] = {
    /* quarks y leptones: una columna por generación */
    { "u", 0, 0 }, { "c", 1, 0 }, { "t", 2, 0 },
    { "d", 0, 1 }, { "s", 1, 1 }, { "b", 2, 1 },
    { "e", 0, 2 }, { "mu", 1, 2 }, { "tau", 2, 2 },
    { "nue", 0, 3 }, { "numu", 1, 3 }, { "nutau", 2, 3 },
    /* bosones */
    { "g", 3, 0 }, { "gamma", 4, 0 }, { "Z", 3, 1 }, { "W", 4, 1 },
    { "H", 3, 2 },
    /* bariones: una fila por carga (+2, +1, 0, -1); el octete, el decuplete y los encantados */
    { "Delta++", 10, 0 },
    { "p", 6, 1 }, { "Sigma+", 7, 1 }, { "Delta+", 10, 1 }, { "Lambdac+", 11, 1 },
    { "n", 6, 2 }, { "Lambda", 7, 2 }, { "Sigma0", 8, 2 }, { "Xi0", 9, 2 }, { "Delta0", 10, 2 },
    { "Sigma-", 7, 3 }, { "Xi-", 9, 3 }, { "Delta-", 10, 3 }, { "Omega-", 11, 3 },
    /* mesones: cargados, neutros sin sabor y neutros con sabor */
    { "pi+", 0, 4 }, { "K+", 1, 4 }, { "Kstar+", 2, 4 }, { "D+", 3, 4 }, { "Ds+", 4, 4 }, { "B+", 5, 4 },
    { "pi0", 0, 5 }, { "eta", 1, 5 }, { "etap", 2, 5 }, { "rho0", 3, 5 }, { "omega", 4, 5 },
    { "phi", 5, 5 }, { "Jpsi", 6, 5 }, { "Upsilon", 7, 5 },
    { "K0", 0, 6 }, { "KS", 1, 6 }, { "KL", 2, 6 }, { "D0", 3, 6 }, { "B0", 4, 6 }, { "Bs0", 5, 6 },
};

static const struct { const char *name; signed char c0, r0, c1, r1; } SECTIONS[PP_NSECTIONS] = {
    { "Quarks", 0, 0, 2, 1 },
    { "Bosones de gauge", 3, 0, 4, 1 },
    { "Leptones", 0, 2, 2, 3 },
    { "Higgs", 3, 2, 3, 2 },
    { "Bariones", 6, 0, 11, 3 },
    { "Mesones", 0, 4, 7, 6 },
    { "Otras", 0, 7, 11, 7 },
};

int pp_section_of(int col, int row)
{
    for (int i = 0; i < PP_NSECTIONS; i++)
        if (col >= SECTIONS[i].c0 && col <= SECTIONS[i].c1 && row >= SECTIONS[i].r0 && row <= SECTIONS[i].r1) return i;
    return -1;
}

int pp_bands_before(int row)
{
    int n = 0;
    for (int r = 0; r < row; r++)
        for (int i = 0; i < PP_NSECTIONS; i++)
            if (SECTIONS[i].r0 == r) { n++; break; }
    return n;
}

const char *pp_section(int i, int *col0, int *row0, int *col1, int *row1)
{
    if (i < 0 || i >= PP_NSECTIONS) return "";
    *col0 = SECTIONS[i].c0; *row0 = SECTIONS[i].r0;
    *col1 = SECTIONS[i].c1; *row1 = SECTIONS[i].r1;
    return SECTIONS[i].name;
}

int pp_load(Calc *c, PpParticle *p, int max, char *err, size_t errsz)
{
    const char *tb = "particles";
    int rows, cols;
    if (!calc_table_size(c, tb, &rows, &cols, err, errsz)) return 0;
#define COL(v, name) int v = column(c, tb, cols, name)
    COL(cs, "simbolo"); COL(csg, "signo"); COL(cn, "nombre"); COL(cne, "nombre_en");
    COL(ct, "tipo"); COL(cte, "tipo_en"); COL(cg, "generacion"); COL(cm, "masa_MeV");
    COL(cq, "carga"); COL(csp, "espin"); COL(cl, "vida_s"); COL(cmu, "momento_mag");
    COL(cmuu, "unidad_mag"); COL(cedm, "dipolo_ecm"); COL(ca, "antiparticula");
    COL(cqk, "quarks"); COL(cno, "nota"); COL(cnoe, "nota_en"); COL(cle, "vida_s_en");
#undef COL
    if (cs < 0 || cn < 0) {
        snprintf(err, errsz, "%s", T("La tabla particulas no tiene las columnas simbolo y nombre."));
        return 0;
    }
    int n = 0, extra = 0;
    for (int i = 0; i < rows && n < max; i++) {
        PpParticle *q = &p[n];
        memset(q, 0, sizeof *q);
        cell(c, tb, i, cs, q->sym, sizeof q->sym);
        if (!q->sym[0]) continue;
        cell(c, tb, i, csg, q->sign, sizeof q->sign);
        if (!q->sign[0]) snprintf(q->sign, sizeof q->sign, "%s", q->sym);
        cell(c, tb, i, cn, q->name, sizeof q->name);
        cell(c, tb, i, cne, q->name_en, sizeof q->name_en);
        cell(c, tb, i, ct, q->type, sizeof q->type);
        cell(c, tb, i, cte, q->type_en, sizeof q->type_en);
        cell(c, tb, i, cg, q->gen, sizeof q->gen);
        cell(c, tb, i, cm, q->mass, sizeof q->mass);
        cell(c, tb, i, cq, q->charge, sizeof q->charge);
        cell(c, tb, i, csp, q->spin, sizeof q->spin);
        cell(c, tb, i, cl, q->life, sizeof q->life);
        cell(c, tb, i, cmu, q->mu, sizeof q->mu);
        cell(c, tb, i, cmuu, q->mu_unit, sizeof q->mu_unit);
        cell(c, tb, i, cedm, q->edm, sizeof q->edm);
        cell(c, tb, i, ca, q->anti, sizeof q->anti);
        cell(c, tb, i, cqk, q->quarks, sizeof q->quarks);
        cell(c, tb, i, cno, q->note, sizeof q->note);
        cell(c, tb, i, cnoe, q->note_en, sizeof q->note_en);
        cell(c, tb, i, cle, q->life_en, sizeof q->life_en);
        q->row = -1;
        for (size_t k = 0; k < sizeof PLACES / sizeof PLACES[0]; k++)
            if (!strcmp(q->sym, PLACES[k].sym)) { q->col = PLACES[k].col; q->row = PLACES[k].row; break; }
        if (q->row < 0) {   /* no está en la disposición: a la fila de "otras" */
            if (extra >= PP_COLS) continue;
            q->col = extra++;
            q->row = SECTIONS[PP_NSECTIONS - 1].r0;
        }
        n++;
    }
    return n;
}

static const struct { const char *name; unsigned light, dark; } TYPES[PP_NTYPES] = {
    { "quark",          0xF4B6C2, 0x7A3A48 },
    { "leptón",         0xB9D7F7, 0x2F5378 },
    { "bosón de gauge", 0xF7E08F, 0x6E5F22 },
    { "bosón escalar",  0xF5C08A, 0x7A5228 },
    { "barión",         0xB8E3B0, 0x3D6636 },
    { "mesón",          0xD6C6F2, 0x55447A },
};

const char *pp_type(int i)
{
    return i >= 0 && i < PP_NTYPES ? TYPES[i].name : "";
}

unsigned pp_color(const char *type, int dark)
{
    for (int i = 0; i < PP_NTYPES; i++)
        if (!strcmp(type, TYPES[i].name)) return dark ? TYPES[i].dark : TYPES[i].light;
    return dark ? 0x4A4A4A : 0xD9D9D9;
}

static int self_conjugate(const PpParticle *p)
{
    return !p->anti[0] || !strcmp(p->anti, p->sign);
}

const char *pp_sign(const PpParticle *p, int anti)
{
    return anti && p->anti[0] ? p->anti : p->sign;
}

/* cambia el signo de un número escrito como texto ("+2/3" -> "-2/3", "0" se queda) */
static void negate(const char *s, char *out, size_t sz)
{
    double v;
    if (!s[0] || (is_number(s, &v) && v == 0) || !strcmp(s, "0")) { snprintf(out, sz, "%s", s); return; }
    if (s[0] == '-') snprintf(out, sz, "+%s", s + 1);
    else if (s[0] == '+') snprintf(out, sz, "-%s", s + 1);
    else snprintf(out, sz, "-%s", s);
}

/* el contenido de quarks de la antipartícula: cada quark por su antiquark y al revés */
static void conjugate_quarks(const char *s, char *out, size_t sz)
{
    size_t n = 0;
    for (const unsigned char *q = (const unsigned char *)s; *q && n + 4 < sz; q++) {
        if (q[0] == 0xC5 && q[1] == 0xAB) { out[n++] = 'u'; q++; continue; }   /* ū precompuesta */
        out[n++] = (char)*q;
        if (strchr("udscbt", *q) && *q) {
            if (q[1] == 0xCC && q[2] == 0x84) q += 2;                         /* tenía raya: se quita */
            else { out[n++] = (char)0xCC; out[n++] = (char)0x84; }            /* se le pone */
        }
    }
    out[n] = 0;
}

/* nombre en un idioma (en = 1: inglés), de la partícula o de su antipartícula */
static void pp_name_lang(const PpParticle *p, int anti, int en, char *out, size_t sz)
{
    const char *base = en && p->name_en[0] ? p->name_en : p->name;
    if (!anti || self_conjugate(p) || !strcmp(p->type, "mesón") || !strncmp(p->type, "bosón", 6)) {
        snprintf(out, sz, "%s", base);
        return;
    }
    if (!strcmp(p->sym, "e")) { snprintf(out, sz, "%s", en ? "positron" : "positrón"); return; }
    snprintf(out, sz, "%s%s", "anti", base);
}

/* carga o espín para insertar: sin el + y entre paréntesis si es una fracción */
static void as_insert(const char *s, char *out, size_t sz)
{
    if (s[0] == '+') s++;
    if (strchr(s, '/')) snprintf(out, sz, "(%s)", s);
    else snprintf(out, sz, "%s", s);
}

void pp_summary(const PpParticle *p, int anti, char *out, size_t sz)
{
    char name[64], q[16];
    pp_name_lang(p, anti, english(), name, sizeof name);
    if (anti && !self_conjugate(p)) negate(p->charge, q, sizeof q);
    else snprintf(q, sizeof q, "%s", p->charge);
    char mass[64];
    if (p->mass[0]) snprintf(mass, sizeof mass, "%s MeV/c²", p->mass);
    else snprintf(mass, sizeof mass, "—");
    snprintf(out, sz, T("%s  ·  masa %s  ·  carga %s  ·  espín %s"), name, mass, q[0] ? q : "—", p->spin[0] ? p->spin : "—");
}

void pp_detail(const PpParticle *p, int anti, int dark, Detail *d)
{
    memset(d, 0, sizeof *d);
    int en = english(), flip = anti && !self_conjugate(p);
    const char *type = en && p->type_en[0] ? p->type_en : p->type;
    char name[64], other[64], buf[200], ins[64];
    pp_name_lang(p, flip, en, name, sizeof name);
    pp_name_lang(p, flip, !en, other, sizeof other);
    snprintf(d->big, sizeof d->big, "%s", pp_sign(p, flip));
    snprintf(d->title, sizeof d->title, "%s", name);
    if (flip) snprintf(d->subtitle, sizeof d->subtitle, "%s  ·  %s %s", type, T("antipartícula de"), p->sign);
    else snprintf(d->subtitle, sizeof d->subtitle, "%s", type);
    snprintf(d->window, sizeof d->window, "%s — %s", name, T("Datos de la partícula"));
    d->color = pp_color(p->type, dark);
    d->circle = 1;

    det_add(d, en ? T("Nombre en español") : T("Nombre en inglés"), other, NULL);
    det_add(d, T("Tipo"), type, NULL);
    if (p->gen[0]) det_add(d, T("Generación"), p->gen, p->gen);
    det_num(d, T("Masa"), p->mass, "MeV/c²");
    double m;
    if (is_number(p->mass, &m)) {
        char v[48];
        snprintf(v, sizeof v, "%.9g", m * 1.78266192162790e-30);   /* 1 MeV/c² en kg (exacto en el SI) */
        det_num(d, T("Masa en kilogramos"), v, "kg");
        snprintf(v, sizeof v, "%.10g", m / 931.49410372);          /* CODATA 2022 */
        det_num(d, T("Masa en unidades de masa atómica"), v, "u");
    }
    char q[16];
    if (flip) negate(p->charge, q, sizeof q); else snprintf(q, sizeof q, "%s", p->charge);
    as_insert(q, ins, sizeof ins);
    snprintf(buf, sizeof buf, "%s e", q);
    det_add(d, T("Carga eléctrica"), q[0] ? buf : "", ins);
    as_insert(p->spin, ins, sizeof ins);
    det_add(d, T("Espín"), p->spin, ins);
    if (!strcmp(p->life, "estable")) det_add(d, T("Vida media"), in_lang(p->life, p->life_en), NULL);
    else det_num(d, T("Vida media"), p->life, "s");
    char mu[32];
    if (flip) negate(p->mu, mu, sizeof mu); else snprintf(mu, sizeof mu, "%s", p->mu);
    det_num(d, T("Momento magnético"), mu, p->mu_unit);
    if (p->edm[0]) { snprintf(buf, sizeof buf, "%s e·cm", p->edm); det_add(d, T("Momento dipolar eléctrico"), buf, NULL); }
    else det_add(d, T("Momento dipolar eléctrico"), "", NULL);
    if (self_conjugate(p)) det_add(d, T("Antipartícula"), T("es su propia antipartícula"), NULL);
    else det_add(d, T("Antipartícula"), flip ? p->sign : p->anti, NULL);
    if (p->quarks[0]) {
        if (flip) conjugate_quarks(p->quarks, buf, sizeof buf); else snprintf(buf, sizeof buf, "%s", p->quarks);
        det_add(d, T("Contenido de quarks"), buf, NULL);
    }
    const char *note = en && p->note_en[0] ? p->note_en : p->note;
    if (note[0]) det_add(d, T("Nota"), note, NULL);
}
