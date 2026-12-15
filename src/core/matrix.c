/* matrix.c — matrices de números reales: operaciones y funciones. */
#include "internal.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define AT(m, i, j) ((m)->d[(size_t)(i) * (size_t)(m)->cols + (size_t)(j)])

/* matriz nueva de rows×cols llena de ceros (referencias = 1); NULL si el tamaño no es válido o falta memoria */
Mat *mat_new(int rows, int cols)
{
    if (rows < 1 || cols < 1 || rows > MAT_MAX_DIM || cols > MAT_MAX_DIM) return NULL;
    Mat *m = calloc(1, sizeof *m + (size_t)rows * (size_t)cols * sizeof(cnum));
    if (!m) return NULL;
    m->rc = 1;
    m->rows = rows;
    m->cols = cols;
    return m;
}

/* como mat_new pero deja el mensaje de error en el motor */
static Mat *new_or_fail(Calc *c, int rows, int cols)
{
    if (rows < 1 || cols < 1) { calc_fail(c, TR("una matriz debe tener al menos una fila y una columna")); return NULL; }
    if (rows > MAT_MAX_DIM || cols > MAT_MAX_DIM) { calc_fail(c, TR("matriz demasiado grande (máximo %d×%d)"), MAT_MAX_DIM, MAT_MAX_DIM); return NULL; }
    Mat *m = mat_new(rows, cols);
    if (!m) calc_fail(c, TR("memoria insuficiente"));
    return m;
}

/* copia de una matriz */
static Mat *clone(Calc *c, const Mat *a)
{
    Mat *m = new_or_fail(c, a->rows, a->cols);
    if (m) memcpy(m->d, a->d, (size_t)a->rows * (size_t)a->cols * sizeof(cnum));
    return m;
}

/* Los resultados de inv y solve dejan restos como 1e-17 donde va un 0: se limpian. */
static void snap_zeros(Mat *m, cnum scale)
{
    size_t n = (size_t)m->rows * (size_t)m->cols;
    for (size_t k = 0; k < n; k++)
        if (fabs(m->d[k]) < 1e-13 * scale) m->d[k] = 0;
}

/* mayor valor absoluto de los elementos (para la tolerancia de las matrices singulares) */
static cnum max_abs(const Mat *m)
{
    cnum s = 0;
    size_t n = (size_t)m->rows * (size_t)m->cols;
    for (size_t k = 0; k < n; k++) if (fabs(m->d[k]) > s) s = fabs(m->d[k]);
    return s;
}

static const char *const NAMES[] = {
    "det", "inv", "trans", "trace", "ident", "zeros", "rows", "cols", "solve", "dot", "cross", "norm", NULL
};

/* 1 si name es una función de matrices (det, inv, trans...) */
int mat_is_builtin(const char *name)
{
    for (int i = 0; NAMES[i]; i++)
        if (!strcmp(NAMES[i], name)) return 1;
    return 0;
}

/* ---------- álgebra ---------- */

static Mat *mul(Calc *c, const Mat *a, const Mat *b)
{
    if (a->cols != b->rows) {
        calc_fail(c, TR("no se pueden multiplicar una matriz %d×%d y una %d×%d (las columnas de la primera deben ser las filas de la segunda)"),
                  a->rows, a->cols, b->rows, b->cols);
        return NULL;
    }
    Mat *r = new_or_fail(c, a->rows, b->cols);
    if (!r) return NULL;
    for (int i = 0; i < a->rows; i++)
        for (int k = 0; k < a->cols; k++) {
            cnum x = AT(a, i, k);
            if (x == 0) continue;
            for (int j = 0; j < b->cols; j++) AT(r, i, j) += x * AT(b, k, j);
        }
    return r;
}

/* Eliminación de Gauss-Jordan con pivoteo parcial sobre [A | B]: deja A^-1·B en B.
 * B = NULL calcula el determinante solamente. Devuelve 0 si A es singular. */
static int gauss(Calc *c, Mat *a, Mat *b, cnum *det_out)
{
    int n = a->rows;
    cnum det = 1, scale = max_abs(a);
    for (int col = 0; col < n; col++) {
        int piv = col;
        for (int i = col + 1; i < n; i++)
            if (fabs(AT(a, i, col)) > fabs(AT(a, piv, col))) piv = i;
        if (fabs(AT(a, piv, col)) <= 1e-13 * scale) { if (det_out) *det_out = 0; return 0; }
        if (piv != col) {
            for (int j = 0; j < n; j++) { cnum t = AT(a, col, j); AT(a, col, j) = AT(a, piv, j); AT(a, piv, j) = t; }
            if (b) for (int j = 0; j < b->cols; j++) { cnum t = AT(b, col, j); AT(b, col, j) = AT(b, piv, j); AT(b, piv, j) = t; }
            det = -det;
        }
        cnum p = AT(a, col, col);
        det *= p;
        for (int i = b ? 0 : col + 1; i < n; i++) {
            if (i == col) continue;
            cnum f = AT(a, i, col) / p;
            if (f == 0) continue;
            for (int j = col; j < n; j++) AT(a, i, j) -= f * AT(a, col, j);
            if (b) for (int j = 0; j < b->cols; j++) AT(b, i, j) -= f * AT(b, col, j);
        }
        if (b) {
            for (int j = 0; j < b->cols; j++) AT(b, col, j) /= p;
            for (int j = col; j < n; j++) AT(a, col, j) /= p;
        }
    }
    (void)c;
    if (det_out) *det_out = det;
    return 1;
}

/* exige una matriz cuadrada para la función fn */
static int need_square(Calc *c, const Mat *a, const char *fn)
{
    if (a->rows == a->cols) return 1;
    calc_fail(c, TR("%s: la matriz debe ser cuadrada (es %d×%d)"), fn, a->rows, a->cols);
    return 0;
}

/* matriz inversa por eliminación de Gauss-Jordan; error si es singular */
static Mat *inverse(Calc *c, const Mat *a)
{
    if (!need_square(c, a, "inv")) return NULL;
    Mat *w = clone(c, a);
    Mat *r = w ? new_or_fail(c, a->rows, a->rows) : NULL;
    if (!r) { free(w); return NULL; }
    for (int i = 0; i < a->rows; i++) AT(r, i, i) = 1;
    int ok = gauss(c, w, r, NULL);
    free(w);
    if (!ok) { free(r); calc_fail(c, TR("la matriz es singular: no tiene inversa")); return NULL; }
    snap_zeros(r, max_abs(r));
    return r;
}

/* potencia entera de una matriz cuadrada (negativa: de la inversa) */
static Mat *power(Calc *c, const Mat *a, cnum e)
{
    if (!need_square(c, a, "^")) return NULL;
    if (e != floor(e) || fabs(e) > 1e6) { calc_fail(c, TR("una matriz sólo se eleva a potencias enteras")); return NULL; }
    Mat *base = e < 0 ? inverse(c, a) : clone(c, a);
    if (!base) return NULL;
    Mat *r = new_or_fail(c, a->rows, a->rows);
    if (!r) { free(base); return NULL; }
    for (int i = 0; i < a->rows; i++) AT(r, i, i) = 1;
    unsigned long k = (unsigned long)fabs(e);
    while (k && !c->failed) {
        if (k & 1) { Mat *t = mul(c, r, base); free(r); r = t; if (!r) break; }
        k >>= 1;
        if (k) { Mat *t = mul(c, base, base); free(base); base = t; if (!base) break; }
    }
    free(base);
    if (c->failed) { free(r); return NULL; }
    return r;
}

/* ---------- operadores ---------- */

static int same_size(const Mat *a, const Mat *b) { return a->rows == b->rows && a->cols == b->cols; }

/* 1 si dos matrices tienen el mismo tamaño y los mismos elementos */
static int mat_equal(const Mat *a, const Mat *b)
{
    if (!same_size(a, b)) return 0;
    size_t n = (size_t)a->rows * (size_t)a->cols;
    for (size_t k = 0; k < n; k++) if (a->d[k] != b->d[k]) return 0;
    return 1;
}

/* matriz multiplicada (o dividida, si divide) por un número */
static Value scaled(Calc *c, const Mat *a, cnum f, int divide)
{
    Mat *r = clone(c, a);
    if (!r) return v_none();
    size_t n = (size_t)a->rows * (size_t)a->cols;
    for (size_t k = 0; k < n; k++) r->d[k] = divide ? r->d[k] / f : r->d[k] * f;
    return v_mat(r);
}

Value mat_neg(Calc *c, const Mat *m) { return scaled(c, m, -1, 0); }

/* operación binaria en que al menos un operando es una matriz (+, -, *, /, ^, ==...) */
Value mat_binary(Calc *c, Op op, Value a, Value b)
{
    if (op == OP_EQ || op == OP_NE) {
        int eq = a.k == V_MAT && b.k == V_MAT && mat_equal(a.m, b.m);
        return v_num(op == OP_EQ ? eq : !eq);
    }
    if (a.k == V_CPLX || b.k == V_CPLX) { calc_fail(c, TR("las matrices sólo tienen números reales")); return v_none(); }
    if (a.k != V_MAT && a.k != V_NUM) { calc_fail(c, TR("no se puede operar una matriz con un texto")); return v_none(); }
    if (b.k != V_MAT && b.k != V_NUM) { calc_fail(c, TR("no se puede operar una matriz con un texto")); return v_none(); }

    if (a.k == V_MAT && b.k == V_MAT) {
        switch (op) {
        case OP_ADD: case OP_SUB: {
            if (!same_size(a.m, b.m)) {
                calc_fail(c, TR("para sumar o restar, las matrices deben ser del mismo tamaño (%d×%d y %d×%d)"),
                          a.m->rows, a.m->cols, b.m->rows, b.m->cols);
                return v_none();
            }
            Mat *r = clone(c, a.m);
            if (!r) return v_none();
            size_t n = (size_t)r->rows * (size_t)r->cols;
            for (size_t k = 0; k < n; k++) r->d[k] = op == OP_ADD ? r->d[k] + b.m->d[k] : r->d[k] - b.m->d[k];
            return v_mat(r);
        }
        case OP_MUL: { Mat *r = mul(c, a.m, b.m); return r ? v_mat(r) : v_none(); }
        case OP_DIV: {   /* A / B = A · B^-1 */
            Mat *inv = inverse(c, b.m);
            if (!inv) return v_none();
            Mat *r = mul(c, a.m, inv);
            free(inv);
            return r ? v_mat(r) : v_none();
        }
        default: break;
        }
    } else if (a.k == V_MAT) {   /* matriz op número */
        switch (op) {
        case OP_MUL: return scaled(c, a.m, b.n, 0);
        case OP_DIV:
            if (b.n == 0) { calc_fail(c, TR("división entre cero")); return v_none(); }
            return scaled(c, a.m, b.n, 1);
        case OP_POW: { Mat *r = power(c, a.m, b.n); return r ? v_mat(r) : v_none(); }
        default: break;
        }
    } else {                     /* número op matriz */
        if (op == OP_MUL) return scaled(c, b.m, a.n, 0);
        if (op == OP_DIV) {      /* k / A = k · A^-1 */
            Mat *inv = inverse(c, b.m);
            if (!inv) return v_none();
            Value r = scaled(c, inv, a.n, 0);
            free(inv);
            return r;
        }
    }
    calc_fail(c, TR("esa operación no existe para matrices (sume matrices del mismo tamaño, multiplique, divida o eleve a una potencia entera)"));
    return v_none();
}

/* ---------- funciones ---------- */

static int arg_mat(Calc *c, Value v, const Mat **out, const char *fn)
{
    if (v.k == V_MAT) { *out = v.m; return 1; }
    calc_fail(c, TR("%s: se esperaba una matriz"), fn);
    return 0;
}

/* lee un tamaño (entero de 1 a MAT_MAX_DIM) como argumento de fn */
static int arg_dim(Calc *c, Value v, int *out, const char *fn)
{
    if (v.k != V_NUM || v.n != floor(v.n) || v.n < 1 || v.n > MAT_MAX_DIM) {
        calc_fail(c, TR("%s: el tamaño debe ser un entero entre 1 y %d"), fn, MAT_MAX_DIM);
        return 0;
    }
    *out = (int)v.n;
    return 1;
}

static int is_vector(const Mat *m) { return m->rows == 1 || m->cols == 1; }
static int vlen(const Mat *m) { return m->rows * m->cols; }

/* ejecuta una función de matrices (det, inv, trans, solve, ident, zeros, dot, norm...) */
Value mat_call(Calc *c, const char *name, const Value *a, int n)
{
    const Mat *m, *m2;
    int r, k;
    #define ARGS(lo, hi) if (n < (lo) || n > (hi)) { calc_fail(c, TR("número de argumentos incorrecto para %s"), name); return v_none(); }

    if (!strcmp(name, "ident")) {
        ARGS(1, 1);
        if (!arg_dim(c, a[0], &r, name)) return v_none();
        Mat *x = new_or_fail(c, r, r);
        if (!x) return v_none();
        for (int i = 0; i < r; i++) AT(x, i, i) = 1;
        return v_mat(x);
    }
    if (!strcmp(name, "zeros")) {
        ARGS(1, 2);
        if (!arg_dim(c, a[0], &r, name)) return v_none();
        k = r;
        if (n == 2 && !arg_dim(c, a[1], &k, name)) return v_none();
        Mat *x = new_or_fail(c, r, k);
        return x ? v_mat(x) : v_none();
    }
    if (!strcmp(name, "dot") || !strcmp(name, "cross") || !strcmp(name, "solve")) {
        ARGS(2, 2);
        if (!arg_mat(c, a[0], &m, name) || !arg_mat(c, a[1], &m2, name)) return v_none();
        if (!strcmp(name, "solve")) {   /* solve(A, B): X tal que A·X = B */
            if (!need_square(c, m, name)) return v_none();
            if (m2->rows != m->rows) { calc_fail(c, TR("solve: B debe tener %d filas"), m->rows); return v_none(); }
            Mat *w = clone(c, m), *x = w ? clone(c, m2) : NULL;
            if (!x) { free(w); return v_none(); }
            int ok = gauss(c, w, x, NULL);
            free(w);
            if (!ok) { free(x); calc_fail(c, TR("solve: el sistema no tiene solución única (matriz singular)")); return v_none(); }
            snap_zeros(x, max_abs(x));
            return v_mat(x);
        }
        if (!is_vector(m) || !is_vector(m2) || vlen(m) != vlen(m2)) { calc_fail(c, TR("%s: se esperaban dos vectores del mismo tamaño"), name); return v_none(); }
        if (!strcmp(name, "dot")) {
            cnum s = 0;
            for (int i = 0; i < vlen(m); i++) s += m->d[i] * m2->d[i];
            return v_num(s);
        }
        if (vlen(m) != 3) { calc_fail(c, TR("cross: el producto vectorial es para vectores de 3 elementos")); return v_none(); }
        Mat *x = new_or_fail(c, m->rows, m->cols);
        if (!x) return v_none();
        const cnum *u = m->d, *v = m2->d;
        x->d[0] = u[1] * v[2] - u[2] * v[1];
        x->d[1] = u[2] * v[0] - u[0] * v[2];
        x->d[2] = u[0] * v[1] - u[1] * v[0];
        return v_mat(x);
    }

    ARGS(1, 1);
    if (!arg_mat(c, a[0], &m, name)) return v_none();
    if (!strcmp(name, "rows")) return v_num(m->rows);
    if (!strcmp(name, "cols")) return v_num(m->cols);
    if (!strcmp(name, "norm")) {   /* euclídea (Frobenius) */
        cnum s = 0;
        for (int i = 0; i < vlen(m); i++) s += m->d[i] * m->d[i];
        return v_num(sqrt(s));
    }
    if (!strcmp(name, "trans")) {
        Mat *x = new_or_fail(c, m->cols, m->rows);
        if (!x) return v_none();
        for (int i = 0; i < m->rows; i++)
            for (int j = 0; j < m->cols; j++) AT(x, j, i) = AT(m, i, j);
        return v_mat(x);
    }
    if (!need_square(c, m, name)) return v_none();
    if (!strcmp(name, "trace")) {
        cnum s = 0;
        for (int i = 0; i < m->rows; i++) s += AT(m, i, i);
        return v_num(s);
    }
    if (!strcmp(name, "det")) {
        Mat *w = clone(c, m);
        if (!w) return v_none();
        cnum d;
        gauss(c, w, NULL, &d);
        free(w);
        /* matrices de enteros: determinante entero (sin el 5.9999999 de la eliminación) */
        int ints = 1;
        for (int i = 0; i < vlen(m) && ints; i++) ints = m->d[i] == floor(m->d[i]);
        if (ints && fabs(d) < 1e15 && fabs(d - round(d)) < 1e-9 * (1 + fabs(d))) d = round(d);
        return v_num(d);
    }
    if (!strcmp(name, "inv")) {
        Mat *x = inverse(c, m);
        return x ? v_mat(x) : v_none();
    }
    #undef ARGS
    calc_fail(c, TR("función de matrices desconocida: %s"), name);
    return v_none();
}

/* [1, 2; 3, 4] */
int mat_to_text(const Calc *c, const Mat *m, char *buf, size_t sz)
{
    size_t len = 0;
    if (sz < 3) return 0;
    buf[len++] = '[';
    for (int i = 0; i < m->rows; i++)
        for (int j = 0; j < m->cols; j++) {
            char num[64];
            format_decimal(c, AT(m, i, j), num, sizeof num);
            const char *sep = j > 0 ? ", " : i > 0 ? "; " : "";
            size_t need = strlen(sep) + strlen(num);
            if (len + need + 2 > sz) return 0;
            memcpy(buf + len, sep, strlen(sep));
            len += strlen(sep);
            memcpy(buf + len, num, strlen(num));
            len += strlen(num);
        }
    buf[len++] = ']';
    buf[len] = '\0';
    return 1;
}
