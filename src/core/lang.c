/* lang.c — idioma de los mensajes (español o inglés).
 *
 * El texto en español es la clave: el código escribe TR("división entre cero") y, si el idioma
 * elegido es el inglés, recibe "division by zero". Si un texto no tiene traducción, se devuelve
 * el original, de modo que un texto olvidado se ve en español en lugar de perderse.
 *
 * Las traducciones están en tablas de pares {español, inglés}: la del motor (textos_en.c) se
 * registra sola; cada interfaz agrega la suya con calc_add_texts. Para buscar rápido se arma un
 * índice ordenado de todos los pares la primera vez que se pide una traducción. */
#include "internal.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_TABLES 8   /* tablas de textos registradas (motor, interfaz, ...) */

/* idioma actual; es global porque toda la aplicación usa el mismo */
static CalcLang lang = CALC_LANG_ES;

/* tablas registradas: puntero al primer par y cantidad de pares */
static const CalcText *tables[MAX_TABLES];
static size_t          table_len[MAX_TABLES];
static int             ntables;

/* índice ordenado por el texto en español de todos los pares de todas las tablas */
static const CalcText **index_;
static size_t           nindex;
static int              index_ok;   /* 0: hay que (re)construir el índice */

/* tabla del motor (textos_en.c) */
extern const CalcText CALC_TEXTS_CORE[];
extern const size_t   CALC_TEXTS_CORE_N;

/* elige el idioma de los mensajes (español o inglés) */
void calc_set_language(CalcLang l)
{
    lang = (l == CALC_LANG_EN) ? CALC_LANG_EN : CALC_LANG_ES;
}

/* idioma actual de los mensajes */
CalcLang calc_get_language(void)
{
    return lang;
}

/* registra una tabla de traducciones (hasta MAX_TABLES); el índice se rehace en la próxima búsqueda */
void calc_add_texts(const CalcText *t, size_t n)
{
    if (ntables >= MAX_TABLES) return;
    tables[ntables] = t;
    table_len[ntables] = n;
    ntables++;
    index_ok = 0;
}

/* compara dos pares por su texto en español (para qsort) */
static int cmp_pair(const void *a, const void *b)
{
    return strcmp((*(const CalcText *const *)a)->es, (*(const CalcText *const *)b)->es);
}

/* arma el índice ordenado con los pares de todas las tablas */
static void build_index(void)
{
    static int core_added;
    if (!core_added) { core_added = 1; calc_add_texts(CALC_TEXTS_CORE, CALC_TEXTS_CORE_N); }
    size_t total = 0;
    for (int i = 0; i < ntables; i++) total += table_len[i];
    const CalcText **ni = realloc(index_, (total ? total : 1) * sizeof *ni);
    if (!ni) return;
    index_ = ni;
    nindex = 0;
    for (int i = 0; i < ntables; i++)
        for (size_t j = 0; j < table_len[i]; j++) index_[nindex++] = &tables[i][j];
    qsort(index_, nindex, sizeof *index_, cmp_pair);
    index_ok = 1;
}

/* Para quien mantiene las traducciones: con la variable de entorno NCALC_FALTANTES=archivo,
 * cada texto sin traducir se anota (una vez) en ese archivo. */
static void note_missing(const char *es)
{
    static const char *path;
    static int checked;
    if (!checked) { checked = 1; path = getenv("NCALC_FALTANTES"); }
    if (!path || !*path) return;
    static const char *seen[512];   /* textos ya anotados (por dirección) */
    static int nseen;
    for (int i = 0; i < nseen; i++) if (seen[i] == es) return;
    if (nseen < 512) seen[nseen++] = es;
    FILE *f = fopen(path, "a");
    if (f) { fprintf(f, "%s\n", es); fclose(f); }
}

/* traducción del texto en español es al idioma actual; si no hay traducción, el mismo texto */
const char *calc_tr(const char *es)
{
    return lang == CALC_LANG_ES ? es : calc_tr_en(es);
}

/* traducción al inglés, sea cual sea el idioma elegido */
const char *calc_tr_en(const char *es)
{
    if (!es || !*es) return es;
    if (!index_ok) build_index();
    size_t lo = 0, hi = nindex;
    while (lo < hi) {   /* búsqueda binaria */
        size_t mid = (lo + hi) / 2;
        int c = strcmp(es, index_[mid]->es);
        if (c == 0) return index_[mid]->en;
        if (c < 0) hi = mid; else lo = mid + 1;
    }
    note_missing(es);
    return es;
}
