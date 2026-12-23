/* modos.c — teclados de cada modo. */
#include "modos.h"
#include "calc.h"

#include <stdio.h>
#include <string.h>

/* teclas de memoria con su segunda función: Min / MC (borrar la memoria), M+ / M− */
#define MEM_KEYS \
    { "Min", "in", K_MEM, 1, "MC", "clr", K_MEM }, { "MR", "rcl", K_MEM, 1 }, \
    { "M+", "plus", K_MEM, 1, "M−", "minus", K_MEM }
#define SHIFT_KEY { "Shift", NULL, K_SHIFT, 1 }

/* fila de memorias (Min, MR, M+ y la memoria elegida) con cnv> (Shift: <cnv) y Shift, para
 * los modos decimales */
#define MEM_CNV_ROW \
    MEM_KEYS, { "M0", "sel", K_MEM, 1 }, { "cnv>", "fwd", K_CNV, 1, "<cnv", "back", K_CNV }, SHIFT_KEY

/* fila de memorias sin conversión (romanos, IP, fracciones...) */
#define MEM_ROW \
    MEM_KEYS, { "M0", "sel", K_MEM, 2 }, SHIFT_KEY

/* Decimal: funciones científicas */
static const Key DEC_KEYS[] = {
    { "sin",  "sin(",  K_FUNC, 1, "sinh", "sinh(", K_FUNC }, { "cos",  "cos(",  K_FUNC, 1, "cosh", "cosh(", K_FUNC },
    { "tan",  "tan(",  K_FUNC, 1, "tanh", "tanh(", K_FUNC }, { "ln",   "ln(",   K_FUNC, 1, "log₂", "log2(", K_FUNC },
    { "log",  "log(",  K_FUNC, 1, "logₓy", "log(", K_FUNC }, { "√",    "sqrt(", K_FUNC, 1, "∛", "cbrt(", K_FUNC },

    { "asin", "asin(", K_FUNC, 1, "asinh", "asinh(", K_FUNC }, { "acos", "acos(", K_FUNC, 1, "acosh", "acosh(", K_FUNC },
    { "atan", "atan(", K_FUNC, 1, "atanh", "atanh(", K_FUNC }, { "eˣ",   "exp(",  K_FUNC, 1, "2ˣ", "2^", K_FUNC },
    { "10ˣ",  "10^",   K_FUNC, 1, "ʸ√x", "root(", K_FUNC },    { "x²",   "^2",    K_OP, 1, "x³", "^3", K_OP },

    { "(",    "(",     K_FUNC, 1 }, { ")",    ")",     K_FUNC, 1 }, { "xʸ",   "^",     K_OP, 1, "x⁻¹", "^-1", K_OP },
    { "n!",   "!",     K_OP, 1, "nCr", "nCr(", K_FUNC }, { "π",    "pi",    K_FUNC, 1, "nPr", "nPr(", K_FUNC },
    { "e",    "e",     K_FUNC, 1, "rand", "rand()", K_FUNC },

    MEM_CNV_ROW,

    { "7", "7", K_DIGIT, 1 }, { "8", "8", K_DIGIT, 1 }, { "9", "9", K_DIGIT, 1 },
    { "÷", "/", K_OP, 1 },    { "⌫", NULL, K_BACK, 1 }, { "AC", NULL, K_CLEAR, 1 },

    { "4", "4", K_DIGIT, 1 }, { "5", "5", K_DIGIT, 1 }, { "6", "6", K_DIGIT, 1 },
    { "×", "*", K_OP, 1 },    { "%", "%", K_OP, 1 },    { "ans", "ans", K_FUNC, 1 },

    { "1", "1", K_DIGIT, 1 }, { "2", "2", K_DIGIT, 1 }, { "3", "3", K_DIGIT, 1 },
    { "−", "-", K_INS, 1 },   { "unid", NULL, K_CONV, 1 }, { ",", ", ", K_FUNC, 1 },

    { "0", "0", K_DIGIT, 1 }, { ".", ".", K_DIGIT, 1 }, { "±", NULL, K_NEG, 1 },
    { "+", "+", K_OP, 1 },    { "=", NULL, K_EVAL, 2 },
};

/* Hexadecimal, binario, octal y base N: enteros, dígitos A-F y operaciones de bits */
static const Key INT_KEYS[] = {
    { "AND", "&",    K_OP, 1 },   { "OR",  "|",    K_OP, 1 },   { "XOR", "xor(", K_FUNC, 1 },
    { "NOT", "~",    K_FUNC, 1 }, { "<<",  "<<",   K_OP, 1, "<<1", "<<1", K_OP }, { ">>",  ">>",   K_OP, 1, ">>1", ">>1", K_OP },

    { "A", "A", K_DIGIT, 1 }, { "B", "B", K_DIGIT, 1 }, { "C", "C", K_DIGIT, 1 },
    { "D", "D", K_DIGIT, 1 }, { "E", "E", K_DIGIT, 1 }, { "F", "F", K_DIGIT, 1 },

    MEM_KEYS, { "M0", "sel", K_MEM, 1 }, SHIFT_KEY, { "ASCII", NULL, K_ASCII, 1 },

    { "7", "7", K_DIGIT, 1 }, { "8", "8", K_DIGIT, 1 }, { "9", "9", K_DIGIT, 1 },
    { "÷", "/", K_OP, 1 },    { "⌫", NULL, K_BACK, 1 }, { "AC", NULL, K_CLEAR, 1 },

    { "4", "4", K_DIGIT, 1 }, { "5", "5", K_DIGIT, 1 }, { "6", "6", K_DIGIT, 1 },
    { "×", "*", K_OP, 1 },    { "mod", "%", K_OP, 1 }, { "ans", "ans", K_FUNC, 1 },

    { "1", "1", K_DIGIT, 1 }, { "2", "2", K_DIGIT, 1 }, { "3", "3", K_DIGIT, 1 },
    { "−", "-", K_INS, 1 },   { "(", "(", K_FUNC, 1 },  { ")", ")", K_FUNC, 1 },

    { "0", "0", K_DIGIT, 1 }, { ",", ", ", K_FUNC, 1 }, { "±", NULL, K_NEG, 1 },
    { "+", "+", K_OP, 1 },    { "=", NULL, K_EVAL, 2 },
};

/* parte baja común a los modos Ángulo, Tiempo, Pies y pulgadas, Romanos e IP (va después de
 * MEM_ROW o MEM_CNV_ROW) */
#define LOWER_KEYS \
    { "7", "7", K_DIGIT, 1 }, { "8", "8", K_DIGIT, 1 }, { "9", "9", K_DIGIT, 1 }, \
    { "÷", "/", K_OP, 1 },    { "⌫", NULL, K_BACK, 1 }, { "AC", NULL, K_CLEAR, 1 }, \
    { "4", "4", K_DIGIT, 1 }, { "5", "5", K_DIGIT, 1 }, { "6", "6", K_DIGIT, 1 }, \
    { "×", "*", K_OP, 1 },    { "(", "(", K_FUNC, 1 },  { ")", ")", K_FUNC, 1 }, \
    { "1", "1", K_DIGIT, 1 }, { "2", "2", K_DIGIT, 1 }, { "3", "3", K_DIGIT, 1 }, \
    { "−", "-", K_INS, 1 },   { "ans", "ans", K_FUNC, 1 }, { ",", ", ", K_FUNC, 1 }, \
    { "0", "0", K_DIGIT, 1 }, { ".", ".", K_DIGIT, 1 }, { "±", NULL, K_NEG, 1 }, \
    { "+", "+", K_OP, 1 },    { "=", NULL, K_EVAL, 2 }

/* Ángulo: 12°30'15" */
static const Key ANGLE_KEYS[] = {
    { "°",    "°",     K_INS, 1 },  { "′",    "'",     K_INS, 1 },  { "″",    "\"",    K_INS, 1 },
    { "sin",  "sin(",  K_FUNC, 1 }, { "cos",  "cos(",  K_FUNC, 1 }, { "tan",  "tan(",  K_FUNC, 1 },
    { "asin", "asin(", K_FUNC, 1 }, { "acos", "acos(", K_FUNC, 1 }, { "atan", "atan(", K_FUNC, 1 },
    { "π",    "pi",    K_FUNC, 1 }, { "mod",  "%",     K_OP, 1 },   { "unid", NULL,    K_CONV, 1 },
    MEM_CNV_ROW, LOWER_KEYS
};

/* Tiempo: 1:30:15 (horas), con el cronómetro (ver cronometro.h) */
static const Key TIME_KEYS[] = {
    { ":",    ":",      K_INS, 1 },  { "h:m:s", "hms(",  K_FUNC, 1 }, { "mod",  "%",      K_OP, 1 },
    { "abs",  "abs(",   K_FUNC, 1 }, { "redond", "round(", K_FUNC, 1 }, { "unid", NULL,   K_CONV, 1 },
    { "inicio", "start", K_WATCH, 1 }, { "parar", "stop", K_WATCH, 1 }, { "vuelta", "lap", K_WATCH, 1 },
    { "a cero", "reset", K_WATCH, 1 }, { "cuenta", "count", K_WATCH, 1 }, { "ahora", "now", K_WATCH, 1 },
    MEM_CNV_ROW, LOWER_KEYS
};

/* Pies y pulgadas: 5' 7 1/2" (pulgadas) */
static const Key FTIN_KEYS[] = {
    { "pie ′", "'",  K_INS, 1 },  { "pulg ″", "\"", K_INS, 1 },  { "a/b", "/",    K_INS, 1 },
    { "x²",    "^2", K_OP, 1 },   { "√",      "sqrt(", K_FUNC, 1 }, { "unid", NULL, K_CONV, 1 },
    MEM_CNV_ROW, LOWER_KEYS
};

/* Romanos: las letras son números */
static const Key ROMAN_KEYS[] = {
    { "I", "I", K_INS, 1 }, { "V", "V", K_INS, 1 }, { "X", "X", K_INS, 1 },
    { "L", "L", K_INS, 1 }, { "C", "C", K_INS, 1 }, { "D", "D", K_INS, 1 },
    { "M", "M", K_INS, 1 }, { "mod", "%", K_OP, 1 }, { "x²", "^2", K_OP, 1 },
    { "xʸ", "^", K_OP, 1 }, { "√", "sqrt(", K_FUNC, 1 }, { "n!", "!", K_OP, 1 },
    MEM_ROW, LOWER_KEYS
};

/* Dirección IP: 192.168.1.10, máscaras con AND */
static const Key IP_KEYS[] = {
    { "AND", "&", K_OP, 1 },   { "OR", "|", K_OP, 1 },   { "XOR", "xor(", K_FUNC, 1 },
    { "NOT", "~", K_FUNC, 1 }, { "<<", "<<", K_OP, 1 },  { ">>", ">>", K_OP, 1 },
    { "ip(", "ip(", K_FUNC, 1 }, { "255", "255", K_INS, 1 }, { "mod", "%", K_OP, 1 },
    { "/24", "ip(255, 255, 255, 0)", K_FUNC, 1 }, { "/16", "ip(255, 255, 0, 0)", K_FUNC, 1 }, { "/8", "ip(255, 0, 0, 0)", K_FUNC, 1 },
    MEM_ROW, LOWER_KEYS
};

/* Fracciones: 1 1/2 se escribe con un espacio entre el entero y la fracción */
static const Key FRAC_KEYS[] = {
    { "a b/c", " ",    K_INS, 1 },  { "a/b",  "/",    K_INS, 1 },  { "1/x",  "1/(",  K_FUNC, 1 },
    { "x²",    "^2",   K_OP, 1 },   { "xʸ",   "^",    K_OP, 1 },   { "%",    "%",    K_OP, 1 },
    MEM_ROW, LOWER_KEYS
};

/* Estadística: Dat agrega la entrada (o el último resultado) al registro de datos */
static const Key STAT_KEYS[] = {
    { "Dat",  "dat(%s)",   K_RUN, 1 }, { "CD",   "clrdat()",  K_RUN, 1 }, { "n",    "count()",   K_RUN, 1 },
    { "Σx",   "sum()",     K_RUN, 1 }, { "Σx²",  "sumsq()",   K_RUN, 1 }, { "x̄",    "avg()",     K_RUN, 1 },
    { "σn",   "stdevp()",  K_RUN, 1 }, { "σn−1", "stdev()",   K_RUN, 1 }, { "med",  "median()",  K_RUN, 1 },
    { "mín",  "min()",     K_RUN, 1 }, { "máx",  "max()",     K_RUN, 1 }, { "x̄g",   "geomean()", K_RUN, 1 },
    MEM_ROW, LOWER_KEYS
};

/* Finanzas: como en las hojas de cálculo (tasa por período, pagos negativos). Los flujos de caja
 * se agregan con Dat (o se escriben: npv(0.1, -1000, 300, 400)); VPN, TIR y recup los usan. Las
 * depreciaciones usan los nombres de las hojas de cálculo (SLN, DDB, SYD, DB). */
/* Finanzas: las teclas de pago, valores y flujos escriben la tasa del cuadro Tasa (tasa_periodo()),
 * que se puede reemplazar por un número; sin tipo de pago, las funciones usan el del cuadro */
#define TP "tasa_periodo()"
static const Key FIN_KEYS[] = {
    { "pago", "pmt(" TP ", ",  K_FUNC, 1, "int",   "ipmt(" TP ", ", K_FUNC },
    { "VA",   "pv(" TP ", ",   K_FUNC, 1, "amort", "ppmt(" TP ", ", K_FUNC },
    { "VF",   "fv(" TP ", ",   K_FUNC, 1, "VAFC",  "pvcf(" TP, K_FUNC },
    { "nper", "nper(" TP ", ", K_FUNC, 1, "durac", "pduration(" TP ", ", K_FUNC },
    { "i?",   "rate(", K_FUNC, 1, "crec",  "rri(",  K_FUNC },  { "%",    "%",     K_OP, 1,   "TEA",   "effect(", K_FUNC },

    { "Dat",  "dat(%s)", K_RUN, 1, "CD",   "clrdat()", K_RUN }, { "VPN",  "npv(" TP,  K_FUNC, 1, "n",  "count()", K_RUN },
    { "TIR",  "irr()",   K_RUN, 1, "TIRM", "mirr(",  K_FUNC },  { "recup", "payback()", K_RUN, 1, "recupD", "dpayback(" TP, K_FUNC },
    { "int.ac", "cumipmt(" TP ", ", K_FUNC, 1, "cap.ac", "cumprinc(" TP ", ", K_FUNC }, { "redond", "round(", K_FUNC, 1, "TNA", "nominal(", K_FUNC },

    { "Tasa…", NULL, K_RATE, 2 }, { "i", TP, K_FUNC, 1, "EA", "tasa_efectiva()", K_FUNC },
    { "+Imp", "con_impuesto(", K_FUNC, 1, "−Imp", "sin_impuesto(", K_FUNC },
    { "M/U",  "con_margen(", K_FUNC, 1, "−M/U", "sin_margen(", K_FUNC },
    { "D/C",  "con_descuento(", K_FUNC, 1, "−D/C", "sin_descuento(", K_FUNC },

    { "SLN",  "sln(",  K_FUNC, 1 }, { "DDB",  "ddb(",  K_FUNC, 1 }, { "SYD",  "syd(",  K_FUNC, 1 },
    { "DB",   "db(",   K_FUNC, 1 }, { "÷12",  "/12",   K_OP, 1, "×12", "*12", K_OP }, { "xʸ", "^", K_OP, 1, "abs", "abs(", K_FUNC },
    MEM_CNV_ROW, LOWER_KEYS
};

/* Complejos: 3+4i; i sola es la unidad imaginaria si no hay una variable i */
static const Key CPLX_KEYS[] = {
    { "i",     "i",      K_INS, 1 },  { "cplx",  "cplx(",  K_FUNC, 1 }, { "√",    "sqrt(",  K_FUNC, 1 },
    { "x²",    "^2",     K_OP, 1 },   { "xʸ",    "^",      K_OP, 1 },   { "π",    "pi",     K_FUNC, 1 },
    { "|z|",   "abs(",   K_FUNC, 1 }, { "arg",   "arg(",   K_FUNC, 1 }, { "conj", "conj(",  K_FUNC, 1 },
    { "Re",    "real(",  K_FUNC, 1 }, { "Im",    "imag(",  K_FUNC, 1 }, { "polar", "polar(", K_FUNC, 1 },
    { "eˣ",    "exp(",   K_FUNC, 1 }, { "ln",    "ln(",    K_FUNC, 1 }, { "sin",  "sin(",   K_FUNC, 1 },
    { "cos",   "cos(",   K_FUNC, 1 }, { "tan",   "tan(",   K_FUNC, 1 }, { "1/x",  "1/(",    K_FUNC, 1 },
    MEM_ROW, LOWER_KEYS
};

/* Matrices: [1, 2; 3, 4]; la ventana de matrices las edita en una cuadrícula */
static const Key MAT_KEYS[] = {
    { "[",     "[",      K_INS, 1 },  { "]",     "]",      K_INS, 1 },  { "; fila", "; ",   K_INS, 1 },
    { "A",     "A",      K_FUNC, 1 }, { "B",     "B",      K_FUNC, 1 }, { "C",     "C",      K_FUNC, 1 },
    { "det",   "det(",   K_FUNC, 1 }, { "inv",   "inv(",   K_FUNC, 1 }, { "trans", "trans(", K_FUNC, 1 },
    { "solve", "solve(", K_FUNC, 1 }, { "ident", "ident(", K_FUNC, 1 }, { "zeros", "zeros(", K_FUNC, 1 },
    { "Cuadrícula", NULL, K_MATRIX, 2 }, { "x²", "^2", K_OP, 1 }, { "x⁻¹", "^-1", K_OP, 1 },
    { "dot",   "dot(",   K_FUNC, 1 }, { "norm",  "norm(",  K_FUNC, 1 },
    MEM_ROW, LOWER_KEYS
};

#define N(a) ((int)(sizeof a / sizeof a[0]))

/* los valores de disp son los de DisplayMode en calc.h: 1 DMS, 2 HMS, 3 FTIN, 4 ROMAN, 5 IP, 6 FRAC */
const Mode MODES[MODE_COUNT] = {
    [MODE_DEC]   = { "Decimal",     "DEC", 10, 0, 6, DEC_KEYS, N(DEC_KEYS), 0 },
    [MODE_HEX]   = { "Hexadecimal", "HEX", 16, 1, 6, INT_KEYS, N(INT_KEYS), 0 },
    [MODE_BIN]   = { "Binario",     "BIN", 2,  1, 6, INT_KEYS, N(INT_KEYS), 0 },
    [MODE_OCT]   = { "Octal",       "OCT", 8,  1, 6, INT_KEYS, N(INT_KEYS), 0 },
    [MODE_BASEN] = { "Base N",      "BASE", 0, 1, 6, INT_KEYS, N(INT_KEYS), 0 },
    [MODE_ANGLE] = { "Ángulo (° ′ ″)",  "° ′ ″",  10, 0, 6, ANGLE_KEYS, N(ANGLE_KEYS), 1 },
    [MODE_TIME]  = { "Tiempo (h:m:s)",  "h:m:s",  10, 0, 6, TIME_KEYS,  N(TIME_KEYS),  2 },
    [MODE_FTIN]  = { "Pies y pulgadas", "pie-pulg", 10, 0, 6, FTIN_KEYS, N(FTIN_KEYS), 3 },
    [MODE_ROMAN] = { "Números romanos", "ROM",    10, 0, 6, ROMAN_KEYS, N(ROMAN_KEYS), 4 },
    [MODE_IP]    = { "Dirección IP",    "IP",     10, 0, 6, IP_KEYS,    N(IP_KEYS),    5 },
    [MODE_FRAC]  = { "Fracciones",      "FRAC",   10, 0, 6, FRAC_KEYS,  N(FRAC_KEYS),  6 },
    [MODE_STAT]  = { "Estadística",     "EST",    10, 0, 6, STAT_KEYS,  N(STAT_KEYS),  0 },
    [MODE_FIN]   = { "Finanzas",        "FIN",    10, 0, 6, FIN_KEYS,   N(FIN_KEYS),   0 },
    [MODE_CPLX]  = { "Complejos",       "CPLX",   10, 0, 6, CPLX_KEYS,  N(CPLX_KEYS),  0, 1 },
    [MODE_MAT]   = { "Matrices",        "MAT",    10, 0, 6, MAT_KEYS,   N(MAT_KEYS),   0 },
};
/* filas que ocupan las teclas from..to-1 (las teclas anchas ocupan varias columnas) */
static int rows_of(const Mode *m, int from, int to)
{
    int cells = 0;
    for (int i = from; i < to; i++) cells += m->keys[i].span;
    return (cells + m->cols - 1) / m->cols;
}

/* cantidad de filas de teclas de un modo */
int mode_rows(const Mode *m) { return rows_of(m, 0, m->nkeys); }

int mode_split(const Mode *m)
{
    for (int i = 0; i < m->nkeys; i++)
        if (m->keys[i].kind == K_MEM && m->keys[i].text && !strcmp(m->keys[i].text, "in")) return i;
    return 0;
}

int mode_rows_part(const Mode *m, int part)
{
    int s = mode_split(m);
    return part == 0 ? rows_of(m, 0, s) : rows_of(m, s, m->nkeys);
}

const Key *key_effective(const Key *k, int shifted, Key *tmp)
{
    if (!shifted || !k->slabel) return k;
    *tmp = *k;
    tmp->label = k->slabel;
    tmp->text = k->stext;
    tmp->kind = k->skind;
    tmp->slabel = NULL;
    return tmp;
}

int mode_has_shift(const Mode *m)
{
    for (int i = 0; i < m->nkeys; i++) if (m->keys[i].slabel) return 1;
    return 0;
}

/* 1 si la tecla se puede usar en la base dada (los dígitos mayores que la base se desactivan) */
int key_enabled(const Key *k, int base)
{
    if (k->kind != K_DIGIT || !k->text || strlen(k->text) != 1) return 1;
    char ch = k->text[0];
    if (ch == '.') return base == 10;
    int d = ch >= '0' && ch <= '9' ? ch - '0' : ch >= 'A' && ch <= 'Z' ? ch - 'A' + 10 : 99;
    return d < base;
}

const int FRAC_DENS[N_FRAC_DEN] = { 8, 16, 64, 100, 1000, 10000 };

/* Texto de una tecla (en español en MODES) tal como se escribe en la calculadora: con la interfaz en
 * inglés, los nombres de función en español pasan a inglés (tasa_periodo() es period_rate()).
 * El resultado vale hasta la próxima llamada */
const char *key_expr(const char *es)
{
    static const char *const NAMES[][2] = {
        { "tasa_periodo", "period_rate" }, { "tasa_efectiva", "effective_rate" },
        { "con_impuesto", "add_tax" },     { "sin_impuesto", "remove_tax" },
        { "con_margen", "add_markup" },    { "sin_margen", "remove_markup" },
        { "con_descuento", "add_discount" }, { "sin_descuento", "remove_discount" },
    };
    static char out[1400];
    if (!es || calc_get_language() == CALC_LANG_ES) return es;
    size_t n = 0;
    for (const char *p = es; *p && n + 1 < sizeof out;) {
        const char *to = NULL;
        for (size_t i = 0; i < sizeof NAMES / sizeof NAMES[0] && !to; i++) {
            size_t len = strlen(NAMES[i][0]);
            if (!strncmp(p, NAMES[i][0], len) && p[len] == '(') { to = NAMES[i][1]; p += len; }
        }
        if (!to) { out[n++] = *p++; continue; }
        size_t len = strlen(to);
        if (n + len + 1 > sizeof out) break;
        memcpy(out + n, to, len);
        n += len;
    }
    out[n] = '\0';
    return out;
}

/* texto a calcular para una tecla de cálculo inmediato (Dat, x̄, σ...) con la entrada actual o ans; 0 si no aplica */
int key_run_text(const Key *k, const char *input, char *out, size_t sz)
{
    const char *in = input && input[0] ? input : "ans";
    const char *t = k->text ? k->text : "";
    const char *hole = strstr(t, "%s");
    size_t n = hole ? (size_t)(hole - t) + strlen(in) + strlen(hole + 2) : strlen(t);
    if (n + 1 > sz) return 0;
    if (hole) {
        memcpy(out, t, (size_t)(hole - t));
        strcpy(out + (hole - t), in);
        strcat(out, hole + 2);
    } else {
        strcpy(out, t);
    }
    return 1;
}
/* nombre de la variable de la memoria slot (0-9): mem0..mem9 */
void mem_var(int slot, char *out, size_t sz)
{
    snprintf(out, sz, "mem%d", slot >= 0 && slot < N_MEMORIES ? slot : 0);
}

/* Min: memN = (entrada);  M+: memN = memN + (entrada) (o como Min si la memoria no existe) */
int mem_run_text(const char *op, int slot, int exists, const char *input, char *out, size_t sz)
{
    char v[16];
    mem_var(slot, v, sizeof v);
    const char *in = input && input[0] ? input : "ans";
    int n;
    if (!strcmp(op, "plus") && exists) n = snprintf(out, sz, "%s = %s + (%s)", v, v, in);
    else if (!strcmp(op, "minus")) n = exists ? snprintf(out, sz, "%s = %s - (%s)", v, v, in) : snprintf(out, sz, "%s = -(%s)", v, in);
    else n = snprintf(out, sz, "%s = (%s)", v, in);
    return n > 0 && (size_t)n < sz;
}

/* cnv>: convertir(entrada, "de", "a");  <cnv: la conversión inversa */
int cnv_run_text(int reverse, const char *from, const char *to, const char *input, char *out, size_t sz)
{
    const char *in = input && input[0] ? input : "ans";
    int n = snprintf(out, sz, "%s(%s, \"%s\", \"%s\")", calc_tr("convertir"), in, reverse ? to : from, reverse ? from : to);
    return n > 0 && (size_t)n < sz;
}
/* ---------- lógica de la calculadora ---------- */

const char *logic_name(Logic l)
{
    static const char *const names[] = { "Algebraica (1 + 2 × 3 = 7)", "Como se introduce (1 + 2 × 3 = 9)", "RPN (pila, como las HP)" };
    return l >= 0 && l < LOGIC_COUNT ? names[l] : names[0];
}

const char *logic_tag(Logic l)
{
    return l == LOGIC_RPN ? "RPN" : l == LOGIC_AS_ENTERED ? "SEC" : "";
}

/* funciones de las teclas que reciben más de un argumento (en RPN se toman de la pila) */
static int func_arity(const char *name, size_t len)
{
    static const struct { const char *name; int n; } AR[] = {
        { "xor", 2 }, { "cplx", 2 }, { "polar", 2 }, { "solve", 2 }, { "dot", 2 }, { "cross", 2 },
        { "pmt", 3 }, { "pv", 3 }, { "fv", 3 }, { "nper", 3 }, { "rate", 3 }, { "ip", 4 },
        { "ipmt", 4 }, { "ppmt", 4 }, { "pduration", 3 }, { "rri", 3 }, { "effect", 2 }, { "nominal", 2 },
        { "mirr", 2 }, { "sln", 3 }, { "ddb", 4 }, { "syd", 4 }, { "db", 4 },
        { "cumipmt", 5 }, { "cumprinc", 5 },
    };
    for (size_t i = 0; i < sizeof AR / sizeof AR[0]; i++)
        if (strlen(AR[i].name) == len && !strncmp(AR[i].name, name, len)) return AR[i].n;
    return 1;
}

static RpnAction rpn_key_es(const Key *k, char *expr, size_t sz, int *need, int *pop, int *cmd)
{
    static const char *const LV[] = { "x", "y, x", "z, y, x", "t, z, y, x" };
    const char *t = k->text ? k->text : "";
    *need = *pop = 0;
    *cmd = 0;
    if (sz) expr[0] = '\0';
    switch (k->kind) {
    case K_DIGIT:
        return RA_INSERT;
    case K_INS:
        if (!strcmp(t, "-")) break;   /* la tecla − es la resta */
        return RA_INSERT;             /* °, ′, :, a/b, letras romanas, [ ]... forman el número */
    case K_OP:
    case K_FUNC:
        break;
    case K_RUN:   /* Dat (con %s): toma x; n, Σx, x̄...: ponen su resultado */
        if (strstr(t, "%s")) {
            key_run_text(k, "x", expr, sz);
            *need = *pop = 1;
            return RA_APPLY;
        }
        snprintf(expr, sz, "%s", t);
        return RA_PUSH;
    default:
        return RA_GUI;
    }
    /* órdenes de la pila en las teclas de paréntesis, coma y ans */
    if (!strcmp(t, "(")) { *cmd = RPN_SWAP; return RA_CMD; }
    if (!strcmp(t, ")")) { *cmd = RPN_ROLL_DOWN; return RA_CMD; }
    if (!strcmp(t, ", ")) { *cmd = RPN_ROLL_UP; return RA_CMD; }
    if (!strcmp(t, "ans")) { *cmd = RPN_LASTX; return RA_CMD; }
    if (!strcmp(t, "%") && !strcmp(k->label, "%")) {      /* porcentaje: x% de y, y queda */
        snprintf(expr, sz, "y*x/100");
        *need = 2; *pop = 1;
        return RA_APPLY;
    }
    size_t n = strlen(t);
    /* funciones con el primer argumento ya escrito, "pmt(tasa_periodo(), ": el resto, de la pila */
    if (n > 2 && t[n - 2] == ',' && t[n - 1] == ' ' && strchr(t, '(')) {
        size_t len = (size_t)(strchr(t, '(') - t);
        int a = func_arity(t, len) - 1;
        if (a < 1) a = 1;
        if (a > 4) a = 4;
        snprintf(expr, sz, "%.*s%s)", (int)n, t, LV[a - 1]);
        *need = *pop = a;
        return RA_APPLY;
    }
    /* "npv(tasa_periodo()": con los flujos del registro (Dat); se cierra el paréntesis */
    {
        int open = 0;
        for (const char *p = t; *p; p++) open += *p == '(' ? 1 : *p == ')' ? -1 : 0;
        if (open > 0 && t[n - 1] != '(') {
            snprintf(expr, sz, "%s%.*s", t, open, "))))");
            return RA_PUSH;
        }
    }
    /* operadores que siguen al número: x², n!, x⁻¹, ÷12, ×12 */
    if (t[0] == '!' || (t[0] == '^' && n > 1) || ((t[0] == '*' || t[0] == '/') && n > 1)) {
        snprintf(expr, sz, "(x)%s", t);
        *need = *pop = 1;
        return RA_APPLY;
    }
    /* operadores binarios: y op x */
    if (k->kind == K_OP || !strcmp(t, "-")) {
        snprintf(expr, sz, "(y) %s (x)", t);
        *need = *pop = 2;
        return RA_APPLY;
    }
    /* unarios escritos delante: NOT (~), 10^ */
    if (!strcmp(t, "~") || !strcmp(t, "10^")) {
        snprintf(expr, sz, "%s(x)", t);
        *need = *pop = 1;
        return RA_APPLY;
    }
    /* funciones: "cos(" toma x; las de varios argumentos toman los de la pila en orden */
    if (n > 1 && t[n - 1] == '(') {
        size_t len = n - 1;
        while (len > 0 && t[len - 1] == ' ') len--;
        int a = func_arity(t, len);
        if (len == 1 && t[0] == '1') {   /* 1/( */
            snprintf(expr, sz, "1/(x)");
            a = 1;
        } else {
            snprintf(expr, sz, "%.*s(%s)", (int)len, t, LV[a - 1]);
        }
        *need = *pop = a;
        return RA_APPLY;
    }
    /* constantes y nombres: π, e, i, A, ip(255, 255, 255, 0)... */
    snprintf(expr, sz, "%s", t);
    return RA_PUSH;
}

RpnAction rpn_key(const Key *k, char *expr, size_t sz, int *need, int *pop, int *cmd)
{
    RpnAction r = rpn_key_es(k, expr, sz, need, pop, cmd);
    if (sz && calc_get_language() == CALC_LANG_EN) snprintf(expr, sz, "%s", key_expr(expr));
    return r;
}

const char *rpn_key_label(const Key *k)
{
    const char *t = k->text ? k->text : "";
    switch (k->kind) {
    case K_EVAL:  return "Enter";
    case K_CLEAR: return "CLx";
    case K_MEM:
        if (!strcmp(t, "in")) return "STO";
        if (!strcmp(t, "rcl")) return "RCL";
        return NULL;
    case K_FUNC:
        if (!strcmp(t, "(")) return "x↔y";
        if (!strcmp(t, ")")) return "R↓";
        if (!strcmp(t, ", ")) return "R↑";
        if (!strcmp(t, "ans")) return "LASTx";
        return NULL;
    default:
        return NULL;
    }
}

int rpn_plain_number(const char *input, int base)
{
    if (!input || !*input) return 1;
    for (const char *p = input; *p; p++) {
        unsigned char ch = (unsigned char)*p;
        if (!((ch >= '0' && ch <= '9') || ch == '.' || (ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z'))) return 0;
    }
    size_t n = strlen(input);
    return base != 10 || !(n > 1 && (input[n - 1] == 'e' || input[n - 1] == 'E') && input[0] >= '0' && input[0] <= '9');   /* 1e (exponente) */
}

int close_parens(const char *in, char *out, size_t sz)
{
    int depth = 0, quoted = 0;
    for (const char *p = in; *p; p++) {
        if (*p == '"') quoted = !quoted;
        else if (!quoted && *p == '(') depth++;
        else if (!quoted && *p == ')' && depth > 0) depth--;
    }
    size_t n = strlen(in);
    if (depth <= 0 || quoted || n + (size_t)depth + 1 > sz) {
        if (n + 1 <= sz) memcpy(out, in, n + 1);
        return 0;
    }
    memcpy(out, in, n);
    for (int i = 0; i < depth; i++) out[n + (size_t)i] = ')';
    out[n + (size_t)depth] = '\0';
    return depth;
}