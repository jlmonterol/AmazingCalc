/* nutricion.c — datos y cálculos de la calculadora nutricional (ver nutricion.h). */
#include "nutricion.h"

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "textos.h"

/* una medida casera de la tabla de porciones: a qué alimento pertenece */
typedef struct {
    int        food;   /* índice en foods */
    NutMeasure m;
} Portion;

static NutFood *foods;      /* alimentos leídos */
static int      nfoods;
static Portion *portions;   /* medidas caseras leídas */
static int      nportions;
static NutItem *plate;      /* porciones del plato */
static int      nplate, cap_plate;

/* medidas de peso, válidas para cualquier alimento */
static const NutMeasure WEIGHTS[] = {
    { "g (gramos)", 1.0 },
    { "kg (kilogramos)", 1000.0 },
    { "oz (onzas)", 28.349523125 },
    { "lb (libras)", 453.59237 },
};

static const NutMicro MICROS[NUT_NV - NUT_MICRO0] = {
    { "calcio",       "Calcio",                       "mg", 1300 },
    { "hierro",       "Hierro",                       "mg", 18 },
    { "magnesio",     "Magnesio",                     "mg", 420 },
    { "fosforo",      "Fósforo",                      "mg", 1250 },
    { "potasio",      "Potasio",                      "mg", 4700 },
    { "sodio",        "Sodio (límite)",               "mg", 2300 },
    { "zinc",         "Zinc",                         "mg", 11 },
    { "cobre",        "Cobre",                        "mg", 0.9 },
    { "manganeso",    "Manganeso",                    "mg", 2.3 },
    { "selenio",      "Selenio",                      "µg", 55 },
    { "vitamina_a",   "Vitamina A",                   "µg", 900 },
    { "vitamina_c",   "Vitamina C",                   "mg", 90 },
    { "vitamina_d",   "Vitamina D",                   "µg", 20 },
    { "vitamina_e",   "Vitamina E",                   "mg", 15 },
    { "vitamina_k",   "Vitamina K",                   "µg", 120 },
    { "vitamina_b1",  "Vitamina B1 (tiamina)",        "mg", 1.2 },
    { "vitamina_b2",  "Vitamina B2 (riboflavina)",    "mg", 1.3 },
    { "vitamina_b3",  "Vitamina B3 (niacina)",        "mg", 16 },
    { "vitamina_b5",  "Vitamina B5 (ácido pantoténico)", "mg", 5 },
    { "vitamina_b6",  "Vitamina B6",                  "mg", 1.7 },
    { "folato",       "Vitamina B9 (folato)",         "µg", 400 },
    { "vitamina_b12", "Vitamina B12",                 "µg", 2.4 },
};

const NutMicro *nut_micro(int k)
{
    return k >= NUT_MICRO0 && k < NUT_NV ? &MICROS[k - NUT_MICRO0] : NULL;
}

/* ---------- lectura de las tablas ---------- */

/* número de la columna llamada name en la tabla, o -1 */
static int find_col(Calc *c, const char *table, int cols, const char *name)
{
    char buf[128];
    for (int j = 0; j < cols; j++) {
        if (!calc_table_header(c, table, j, buf, sizeof buf)) continue;
        int same = 1;
        for (const char *a = buf, *b = name; same && (*a || *b); a++, b++)
            same = tolower((unsigned char)*a) == tolower((unsigned char)*b);
        if (same) return j;
    }
    return -1;
}

/* número de una celda; none si está vacía o no es un número */
static double cell_num(Calc *c, const char *table, int row, int col, double none)
{
    char buf[64];
    if (col < 0 || !calc_table_cell(c, table, row, col, buf, sizeof buf)) return none;
    double v;
    return nut_parse_qty(buf, &v) ? v : none;
}

/* traducciones de los datos: cada texto en español de las tablas con su gemela _en */
typedef struct { char *es, *en; } DataPair;
static DataPair *dpairs;
static int ndpairs, capdpairs;

/* guarda la traducción de es si la tabla la trae y aún no está */
static void dict_add(const char *es, const char *en)
{
    if (!es[0] || !en[0] || strcmp(es, en) == 0) return;
    for (int i = 0; i < ndpairs; i++) if (strcmp(dpairs[i].es, es) == 0) return;
    if (ndpairs == capdpairs) {
        int cap = capdpairs ? capdpairs * 2 : 256;
        DataPair *n = realloc(dpairs, (size_t)cap * sizeof *n);
        if (!n) return;
        dpairs = n;
        capdpairs = cap;
    }
    char *a = malloc(strlen(es) + 1), *b = malloc(strlen(en) + 1);
    if (!a || !b) { free(a); free(b); return; }
    strcpy(a, es);
    strcpy(b, en);
    dpairs[ndpairs].es = a;
    dpairs[ndpairs].en = b;
    ndpairs++;
}

/* lee la celda (row, col) y su gemela en inglés (si la columna la tiene) al diccionario */
static void dict_cell(Calc *c, const char *table, int row, int col, int twin)
{
    if (col < 0 || twin < 0) return;
    char es[128], en[128];
    if (calc_table_cell_plain(c, table, row, col, es, sizeof es) && calc_table_cell_plain(c, table, row, twin, en, sizeof en))
        dict_add(es, en);
}

/* nombre en inglés de un texto de las tablas, sea cual sea el idioma; NULL si no tiene */
static const char *dict_en(const char *es)
{
    for (int i = 0; i < ndpairs; i++)
        if (strcmp(dpairs[i].es, es) == 0) return dpairs[i].en;
    return NULL;
}

const char *nut_tr(const char *es)
{
    if (calc_get_language() == CALC_LANG_EN)
        for (int i = 0; i < ndpairs; i++)
            if (strcmp(dpairs[i].es, es) == 0) return dpairs[i].en;
    return T(es);   /* en español, o un texto fijo del programa ("g", "Todos"...) */
}

void nut_free(void)
{
    for (int i = 0; i < ndpairs; i++) { free(dpairs[i].es); free(dpairs[i].en); }
    free(dpairs);
    dpairs = NULL;
    ndpairs = capdpairs = 0;
    free(foods);
    free(portions);
    foods = NULL;
    portions = NULL;
    nfoods = nportions = 0;
}

int nut_load(Calc *c, char *err, size_t errsz)
{
    nut_free();
    int rows, cols;
    if (!calc_table_size(c, "alimentos", &rows, &cols, err, errsz)) return 0;
    static const char *const vcols[NUT_MICRO0] = { "kcal", "proteina", "grasa", "carbohidratos", "fibra" };
    int cn = find_col(c, "alimentos", cols, "nombre"), cg = find_col(c, "alimentos", cols, "grupo");
    int cpl = find_col(c, "alimentos", cols, "plato");
    int cne = find_col(c, "alimentos", cols, "nombre_en"), cge = find_col(c, "alimentos", cols, "grupo_en");
    int cv[NUT_NV];
    for (int k = 0; k < NUT_NV; k++) cv[k] = find_col(c, "alimentos", cols, k < NUT_MICRO0 ? vcols[k] : nut_micro(k)->col);
    int cfdc = find_col(c, "alimentos", cols, "fdc_id");
    if (cn < 0 || cv[NUT_KCAL] < 0) {
        snprintf(err, errsz, "%s", T("A la tabla 'alimentos' le faltan las columnas nombre y kcal."));
        return 0;
    }
    foods = calloc((size_t)(rows > 0 ? rows : 1), sizeof *foods);
    if (!foods) return 0;
    for (int i = 0; i < rows; i++) {
        NutFood *f = &foods[nfoods];
        calc_table_cell(c, "alimentos", i, cn, f->name, sizeof f->name);
        if (cg >= 0) calc_table_cell(c, "alimentos", i, cg, f->group, sizeof f->group);
        for (int k = 0; k < NUT_NV; k++) f->v[k] = cell_num(c, "alimentos", i, cv[k], k < NUT_MICRO0 ? 0 : NAN);
        f->fdc = (long)cell_num(c, "alimentos", i, cfdc, 0);
        if (cpl >= 0) calc_table_cell(c, "alimentos", i, cpl, f->plate, sizeof f->plate);
        if (!f->plate[0]) snprintf(f->plate, sizeof f->plate, "%s", nut_plate_class_guess(f->name, f->group));
        dict_cell(c, "alimentos", i, cn, cne);
        dict_cell(c, "alimentos", i, cg, cge);
        if (f->name[0]) nfoods++;
    }
    if (nfoods == 0) {
        snprintf(err, errsz, "%s", T("La tabla 'alimentos' está vacía."));
        return 0;
    }

    /* porciones: opcionales */
    char perr[256];
    if (calc_table_size(c, "porciones", &rows, &cols, perr, sizeof perr)) {
        int ca = find_col(c, "porciones", cols, "alimento"), cm = find_col(c, "porciones", cols, "medida");
        int cgr = find_col(c, "porciones", cols, "gramos");
        int cme = find_col(c, "porciones", cols, "medida_en");
        portions = calloc((size_t)(rows > 0 ? rows : 1), sizeof *portions);
        if (portions && ca >= 0 && cm >= 0 && cgr >= 0) {
            for (int i = 0; i < rows; i++) {
                char food[96];
                Portion *p = &portions[nportions];
                calc_table_cell(c, "porciones", i, ca, food, sizeof food);
                calc_table_cell(c, "porciones", i, cm, p->m.label, sizeof p->m.label);
                p->m.grams = cell_num(c, "porciones", i, cgr, 0);
                dict_cell(c, "porciones", i, cm, cme);
                p->food = -1;
                for (int k = 0; k < nfoods && p->food < 0; k++)
                    if (strcmp(foods[k].name, food) == 0) p->food = k;
                if (p->food >= 0 && p->m.label[0] && p->m.grams > 0) nportions++;
            }
        }
    }
    return 1;
}

int nut_count(void) { return nfoods; }

const NutFood *nut_food(int i) { return i >= 0 && i < nfoods ? &foods[i] : NULL; }

int nut_groups(const char **out, int max)
{
    int n = 0;
    for (int i = 0; i < nfoods && n < max; i++) {
        if (!foods[i].group[0]) continue;
        int seen = 0;
        for (int k = 0; k < n && !seen; k++) seen = strcmp(out[k], foods[i].group) == 0;
        if (!seen) out[n++] = foods[i].group;
    }
    return n;
}

/* ---------- búsqueda ---------- */

/* copia s en minúsculas y sin tildes (á→a, ñ→n, ü→u...) para comparar */
static void fold(const char *s, char *out, size_t n)
{
    static const struct { const char *from; char to; } MAP[] = {
        { "á", 'a' }, { "é", 'e' }, { "í", 'i' }, { "ó", 'o' }, { "ú", 'u' }, { "ü", 'u' }, { "ñ", 'n' },
        { "Á", 'a' }, { "É", 'e' }, { "Í", 'i' }, { "Ó", 'o' }, { "Ú", 'u' }, { "Ü", 'u' }, { "Ñ", 'n' },
    };
    size_t o = 0;
    while (*s && o + 1 < n) {
        int done = 0;
        for (size_t k = 0; k < sizeof MAP / sizeof MAP[0] && !done; k++) {
            size_t len = strlen(MAP[k].from);
            if (strncmp(s, MAP[k].from, len) == 0) { out[o++] = MAP[k].to; s += len; done = 1; }
        }
        if (!done) out[o++] = (char)tolower((unsigned char)*s++);
    }
    out[o] = 0;
}

int text_search(const char *text, const char *filter)
{
    if (!filter || !filter[0]) return 1;
    char key[128], a[256];
    fold(filter, key, sizeof key);
    /* quita espacios a los lados */
    char *k = key;
    while (*k == ' ') k++;
    for (char *e = k + strlen(k); e > k && e[-1] == ' ';) *--e = 0;
    if (!*k) return 1;
    fold(text ? text : "", a, sizeof a);
    return strstr(a, k) != NULL;
}

int nut_match(int food, const char *group, const char *filter)
{
    const NutFood *f = nut_food(food);
    if (!f) return 0;
    if (group && group[0] && strcmp(f->group, group) != 0) return 0;
    /* en los dos idiomas: lo escrito en Buscar sigue valiendo al cambiar de idioma */
    const char *en = dict_en(f->name);
    return text_search(f->name, filter) || (en && text_search(en, filter));
}

/* ---------- medidas y cálculo ---------- */

int nut_measures(int food, NutMeasure *out, int max)
{
    int n = 0;
    for (size_t k = 0; k < sizeof WEIGHTS / sizeof WEIGHTS[0] && n < max; k++) out[n++] = WEIGHTS[k];
    for (int i = 0; i < nportions && n < max; i++)
        if (portions[i].food == food) out[n++] = portions[i].m;
    return n;
}

void nut_compute(int food, double grams, double out[NUT_NV])
{
    const NutFood *f = nut_food(food);
    for (int k = 0; k < NUT_NV; k++) out[k] = f ? f->v[k] * grams / 100.0 : 0;
}

int nut_energy_split(const double v[NUT_NV], double pct[3])
{
    double p = v[NUT_PROT] * 4, f = v[NUT_FAT] * 9, c = v[NUT_CARB] * 4;
    double sum = p + f + c;   /* se reparte sobre la suma, para que den 100 % */
    if (sum <= 0) { pct[0] = pct[1] = pct[2] = 0; return 0; }
    pct[0] = 100 * p / sum;
    pct[1] = 100 * f / sum;
    pct[2] = 100 * c / sum;
    return 1;
}

int nut_parse_qty(const char *s, double *out)
{
    char buf[64];
    size_t n = 0;
    while (*s == ' ') s++;
    for (; *s && n + 1 < sizeof buf; s++) buf[n++] = *s == ',' ? '.' : *s;
    buf[n] = 0;
    while (n > 0 && buf[n - 1] == ' ') buf[--n] = 0;
    if (!buf[0]) return 0;
    char *end;
    double v = strtod(buf, &end);
    if (*end || v < 0) return 0;
    *out = v;
    return 1;
}

/* ---------- plato ---------- */

void nut_plate_add(int food, double qty, const char *measure, double grams)
{
    const NutFood *f = nut_food(food);
    if (!f) return;
    if (nplate == cap_plate) {
        int nc = cap_plate ? cap_plate * 2 : 16;
        NutItem *np = realloc(plate, (size_t)nc * sizeof *np);
        if (!np) return;
        plate = np;
        cap_plate = nc;
    }
    NutItem *it = &plate[nplate++];
    snprintf(it->food, sizeof it->food, "%s", f->name);
    snprintf(it->measure, sizeof it->measure, "%s", measure);
    snprintf(it->plate, sizeof it->plate, "%s", f->plate);
    it->qty = qty;
    it->grams = grams;
    nut_compute(food, grams, it->v);
}

void nut_plate_remove(int i)
{
    if (i < 0 || i >= nplate) return;
    memmove(&plate[i], &plate[i + 1], (size_t)(nplate - i - 1) * sizeof *plate);
    nplate--;
}

void nut_plate_clear(void) { nplate = 0; }

int nut_plate_count(void) { return nplate; }

const NutItem *nut_plate_item(int i) { return i >= 0 && i < nplate ? &plate[i] : NULL; }

void nut_plate_total(double out[NUT_NV])
{
    for (int k = 0; k < NUT_NV; k++) {
        int known = 0;
        out[k] = 0;
        for (int i = 0; i < nplate; i++)
            if (!isnan(plate[i].v[k])) { out[k] += plate[i].v[k]; known++; }
        if (k >= NUT_MICRO0 && known == 0) out[k] = NAN;
    }
}

int nut_plate_missing(int k)
{
    int n = 0;
    for (int i = 0; i < nplate; i++) n += k >= 0 && k < NUT_NV && isnan(plate[i].v[k]);
    return n;
}

/* ---------- vitaminas y minerales ---------- */

void nut_micro_amount(int k, double v, int partial, char *out, size_t sz)
{
    const NutMicro *m = nut_micro(k);
    if (!m || isnan(v)) { snprintf(out, sz, "—"); return; }
    int d = v == 0 || v >= 100 ? 0 : v >= 10 ? 1 : v >= 1 ? 2 : 3;
    snprintf(out, sz, "%s%.*f %s", partial ? "≥ " : "", d, v, m->unit);
}

void nut_micro_percent(int k, double v, int partial, char *out, size_t sz)
{
    const NutMicro *m = nut_micro(k);
    if (!m || isnan(v)) { snprintf(out, sz, "—"); return; }
    double p = 100 * v / m->daily;
    if (p > 0 && p < 1 && !partial) snprintf(out, sz, "< 1 %%");
    else snprintf(out, sz, "%s%.0f %%", partial ? "≥ " : "", p);
}

int nut_source_url(int food, char *out, size_t sz)
{
    const NutFood *f = nut_food(food);
    if (!f || f->fdc <= 0) return 0;
    snprintf(out, sz, "https://fdc.nal.usda.gov/food-details/%ld/nutrients", f->fdc);
    return 1;
}

/* ---------- método del plato ---------- */

static int starts(const char *s, const char *prefix) { return strncmp(s, prefix, strlen(prefix)) == 0; }

const char *nut_plate_class_guess(const char *name, const char *group)
{
    if (!strcmp(group, "Verduras")) return "verdura";
    if (!strcmp(group, "Frutas")) return starts(name, "Aguacate") ? "grasa" : "fruta";
    if (!strcmp(group, "Carnes y pescados")) return "proteína";
    if (!strcmp(group, "Legumbres")) return "menestra";
    if (!strcmp(group, "Cereales y tubérculos")) return "carbohidrato";
    if (!strcmp(group, "Frutos secos y semillas")) return "fruto seco";
    if (!strcmp(group, "Grasas y azúcares"))
        return starts(name, "Azúcar") || starts(name, "Miel") || starts(name, "Chocolate") ? "azúcar" : "grasa";
    if (!strcmp(group, "Huevos y lácteos")) {
        if (starts(name, "Huevo") || starts(name, "Clara") || starts(name, "Queso")) return "proteína";
        return starts(name, "Mantequilla") ? "grasa" : "lácteo";
    }
    return "";
}

const char *nut_plate_model(int model)
{
    return model == PLATE_HARVARD ? "Harvard y Canadá" : "Minsa (Perú)";
}

const char *nut_plate_part(int part)
{
    static const char *const N[PLATE_NPARTS] = { "Verduras", "Proteínas", "Carbohidratos", "Acompañamiento" };
    return part >= 0 && part < PLATE_NPARTS ? N[part] : "";
}

int nut_plate_target(int part)
{
    return part == PLATE_VEG ? 50 : part == PLATE_PROT || part == PLATE_CARB ? 25 : 0;
}

int nut_plate_part_of(const char *cls, int model)
{
    if (!strcmp(cls, "verdura")) return PLATE_VEG;
    if (!strcmp(cls, "proteína")) return PLATE_PROT;
    if (!strcmp(cls, "carbohidrato")) return PLATE_CARB;
    if (model == PLATE_HARVARD) {
        if (!strcmp(cls, "fruta")) return PLATE_VEG;
        if (!strcmp(cls, "menestra") || !strcmp(cls, "fruto seco")) return PLATE_PROT;
    } else if (!strcmp(cls, "menestra")) return PLATE_CARB;
    return PLATE_SIDE;
}

int nut_plate_check(int model, NutPlateCheck *ck)
{
    memset(ck, 0, sizeof *ck);
    for (int i = 0; i < nplate; i++) ck->grams[nut_plate_part_of(plate[i].plate, model)] += plate[i].grams;
    ck->on_plate = ck->grams[PLATE_VEG] + ck->grams[PLATE_PROT] + ck->grams[PLATE_CARB];
    if (ck->on_plate <= 0) return 0;
    for (int k = 0; k < 3; k++) {
        ck->pct[k] = 100.0 * ck->grams[k] / ck->on_plate;
        double diff = ck->pct[k] - nut_plate_target(k);
        ck->status[k] = diff < -5 ? -1 : diff > 5 ? 1 : 0;
    }
    /* tamaño del plato: el de la parte más llena entre las que no sobran (si una porción es
     * grande, se sugiere reducirla en lugar de agrandar todo lo demás), y al menos lo que ya
     * hay servido, para repartirlo mejor sin achicar el plato */
    double size = ck->on_plate;
    for (int k = 0; k < 3; k++) {
        double s = ck->grams[k] * 100.0 / nut_plate_target(k);
        if (ck->status[k] <= 0 && s > size) size = s;
    }
    for (int k = 0; k < 3; k++) ck->add[k] = size * nut_plate_target(k) / 100.0 - ck->grams[k];
    return 1;
}

/* n redondeado a 10 g (al menos 10) */
static double round10(double n)
{
    double r = (double)(long)((n + 5) / 10) * 10;
    return r < 10 ? 10 : r;
}

void nut_plate_advice(int model, const NutPlateCheck *ck, char *out, size_t sz)
{
    size_t n = 0;
    out[0] = 0;
    for (int k = 0; k < 3 && n < sz; k++) {
        char line[200];
        const char *name = T(nut_plate_part(k));
        if (ck->status[k] == 0)
            snprintf(line, sizeof line, T("%s: %.0f %% (meta %d %%) · bien"), name, ck->pct[k], nut_plate_target(k));
        else if (ck->status[k] < 0)
            snprintf(line, sizeof line, T("%s: %.0f %% (meta %d %%) · agregue unos %.0f g"), name, ck->pct[k],
                     nut_plate_target(k), round10(ck->add[k]));
        else
            snprintf(line, sizeof line, T("%s: %.0f %% (meta %d %%) · porción grande: unos %.0f g de más"), name, ck->pct[k],
                     nut_plate_target(k), round10(-ck->add[k]));
        n += snprintf(out + n, sz - n, "%s\n", line);
    }
    if (ck->grams[PLATE_SIDE] > 0 && n < sz) {
        /* lo que va fuera del plato, por clase */
        static const char *const SIDES[] = { "fruta", "lácteo", "fruto seco", "menestra", "grasa", "azúcar" };
        static const char *const LABELS[] = { "fruta", "lácteos", "frutos secos", "menestras", "grasas", "azúcares" };
        char list[300] = "";
        size_t ln = 0;
        for (size_t s = 0; s < sizeof SIDES / sizeof SIDES[0]; s++) {
            double gsum = 0;
            for (int i = 0; i < nplate; i++)
                if (!strcmp(plate[i].plate, SIDES[s]) && nut_plate_part_of(plate[i].plate, model) == PLATE_SIDE) gsum += plate[i].grams;
            if (gsum > 0 && ln < sizeof list)
                ln += snprintf(list + ln, sizeof list - ln, "%s%s %.0f g", ln ? " · " : "", T(LABELS[s]), gsum);
        }
        double other = ck->grams[PLATE_SIDE];
        for (int i = 0; i < nplate; i++) {
            int known = 0;
            for (size_t s = 0; s < sizeof SIDES / sizeof SIDES[0]; s++) known |= !strcmp(plate[i].plate, SIDES[s]);
            if (known && nut_plate_part_of(plate[i].plate, model) == PLATE_SIDE) other -= plate[i].grams;
        }
        if (other > 0.5 && ln < sizeof list)
            ln += snprintf(list + ln, sizeof list - ln, "%s%s %.0f g", ln ? " · " : "", T("otros"), other);
        n += snprintf(out + n, sz - n, T("Fuera del plato: %s\n"), list);
    }
    if (n < sz) snprintf(out + n, sz - n, "%s", T("Se compara por peso: el método mide la superficie del plato y las hojas pesan poco. Guía educativa: no reemplaza la indicación de su médico o nutricionista."));
}