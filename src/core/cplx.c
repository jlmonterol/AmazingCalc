/* cplx.c — números complejos: valores, aritmética y funciones. */
#include "internal.h"

#include <complex.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

typedef double complex cx;

/* Las funciones trascendentes dejan restos como 1.2e-16 en lugar de 0 (e^(iπ) = -1 + 1.2e-16i);
 * una parte mucho menor que la otra se toma como cero. */
Value v_cplx(cnum re, cnum im)
{
    if (im != 0 && re != 0) {
        if (fabs(im) < 1e-14 * fabs(re)) im = 0;
        else if (fabs(re) < 1e-14 * fabs(im)) re = 0;
    }
    if (re == 0) re = 0;   /* sin -0 */
    if (im == 0) return v_num(re);
    Value v = { V_CPLX, re, NULL, im, NULL };
    return v;
}

static Value from_cx(cx z) { return v_cplx(creal(z), cimag(z)); }

/* número real o complejo -> cx; 0 (con error) si es texto, matriz o vacío */
static int to_cx(Calc *c, Value v, cx *out, const char *what)
{
    if (v.k == V_NUM)  { *out = v.n; return 1; }
    if (v.k == V_CPLX) { *out = v.n + v.im * I; return 1; }
    if (v.k == V_MAT)  calc_fail(c, TR("%s: las matrices sólo tienen números reales"), what);
    else if (v.k == V_STR) calc_fail(c, TR("%s: se esperaba un número y se recibió un texto"), what);
    else calc_fail(c, TR("%s: valor vacío"), what);
    return 0;
}

static const char *const OWN[] = { "cplx", "real", "imag", "arg", "conj", "polar", NULL };
static const char *const CAPABLE[] = { "sqrt", "exp", "ln", "log", "sin", "cos", "tan", "sinh", "cosh", "tanh", "abs", NULL };

/* 1 si name es una función propia de los complejos (re, im, conj, arg...) */
int cplx_is_builtin(const char *name)
{
    for (int i = 0; OWN[i]; i++)
        if (!strcmp(OWN[i], name)) return 1;
    return 0;
}

/* 1 si la función matemática name acepta un argumento complejo */
int cplx_capable(const char *name, int nargs)
{
    if (nargs != 1) return 0;
    for (int i = 0; CAPABLE[i]; i++)
        if (!strcmp(CAPABLE[i], name)) return 1;
    return 0;
}

/* exige un número real como argumento de fn; lo deja en *out */
static int real_arg(Calc *c, Value v, cnum *out, const char *fn)
{
    if (v.k == V_NUM) { *out = v.n; return 1; }
    calc_fail(c, TR("%s: se esperaba un número real"), fn);
    return 0;
}

/* entero pequeño: las potencias se calculan multiplicando (i^2 = -1 exacto) */
static cx cx_ipow(cx z, long k)
{
    int neg = k < 0;
    unsigned long e = (unsigned long)(neg ? -k : k);
    cx r = 1;
    while (e) {
        if (e & 1) r *= z;
        z *= z;
        e >>= 1;
    }
    return neg ? 1 / r : r;
}

/* ejecuta una función con argumentos complejos (cplx, re, im, conj, sqrt, exp...) */
Value cplx_call(Calc *c, const char *name, const Value *a, int n)
{
    cnum x = 0, y = 0;
    if (!strcmp(name, "cplx")) {   /* cplx(re, im) */
        if (n != 2) { calc_fail(c, TR("cplx espera 2 argumentos: cplx(real, imaginaria)")); return v_none(); }
        if (!real_arg(c, a[0], &x, "cplx") || !real_arg(c, a[1], &y, "cplx")) return v_none();
        return v_cplx(x, y);
    }
    if (!strcmp(name, "polar")) {  /* polar(módulo, ángulo) en la unidad de ángulo actual */
        if (n != 2) { calc_fail(c, TR("polar espera 2 argumentos: polar(módulo, ángulo)")); return v_none(); }
        if (!real_arg(c, a[0], &x, "polar") || !real_arg(c, a[1], &y, "polar")) return v_none();
        cnum t = angle_to_rad(c, y);
        return v_cplx(x * cos(t), x * sin(t));
    }
    if (n != 1) { calc_fail(c, TR("%s espera 1 argumento"), name); return v_none(); }
    cx z;
    if (!to_cx(c, a[0], &z, name)) return v_none();

    if (!strcmp(name, "real")) return v_num(creal(z));
    if (!strcmp(name, "imag")) return v_num(cimag(z));
    if (!strcmp(name, "conj")) return v_cplx(creal(z), -cimag(z));
    if (!strcmp(name, "abs"))  return v_num(cabs(z));
    if (!strcmp(name, "arg")) {
        if (z == 0) { calc_fail(c, TR("arg: el argumento de 0 no está definido")); return v_none(); }
        return v_num(rad_to_angle(c, carg(z)));
    }
    if (!strcmp(name, "sqrt")) return from_cx(csqrt(z));
    if (!strcmp(name, "exp"))  return from_cx(cexp(z));
    if (!strcmp(name, "ln") || !strcmp(name, "log")) {
        if (z == 0) { calc_fail(c, TR("logaritmo de cero")); return v_none(); }
        cx l = clog(z);
        return from_cx(!strcmp(name, "log") ? l / log(10.0) : l);
    }
    if (!strcmp(name, "sinh")) return from_cx(csinh(z));
    if (!strcmp(name, "cosh")) return from_cx(ccosh(z));
    if (!strcmp(name, "tanh")) return from_cx(ctanh(z));
    /* trigonométricas: el argumento está en la unidad de ángulo actual */
    cx r = angle_to_rad(c, 1) * z;
    if (!strcmp(name, "sin")) return from_cx(csin(r));
    if (!strcmp(name, "cos")) return from_cx(ccos(r));
    if (!strcmp(name, "tan")) return from_cx(ctan(r));
    calc_fail(c, TR("%s no admite números complejos"), name);
    return v_none();
}

/* operación binaria en que al menos un operando es complejo */
Value cplx_binary(Calc *c, Op op, Value a, Value b)
{
    if (op == OP_EQ || op == OP_NE) {
        int eq = (a.k == V_NUM || a.k == V_CPLX) && (b.k == V_NUM || b.k == V_CPLX) &&
                 a.n == b.n && (a.k == V_CPLX ? a.im : 0) == (b.k == V_CPLX ? b.im : 0);
        return v_num(op == OP_EQ ? eq : !eq);
    }
    cx x, y;
    if (!to_cx(c, a, &x, TR("operación")) || !to_cx(c, b, &y, TR("operación"))) return v_none();
    switch (op) {
    case OP_ADD: return from_cx(x + y);
    case OP_SUB: return from_cx(x - y);
    case OP_MUL: return from_cx(x * y);
    case OP_DIV:
        if (y == 0) { calc_fail(c, TR("división entre cero")); return v_none(); }
        return from_cx(x / y);
    case OP_POW:
        if (cimag(y) == 0 && creal(y) == floor(creal(y)) && fabs(creal(y)) <= 1024) {
            if (x == 0 && creal(y) < 0) { calc_fail(c, TR("división entre cero")); return v_none(); }
            return from_cx(cx_ipow(x, (long)creal(y)));
        }
        if (x == 0) {
            if (creal(y) > 0) return v_num(0);
            calc_fail(c, TR("potencia de cero no definida"));
            return v_none();
        }
        return from_cx(cpow(x, y));
    case OP_LT: case OP_LE: case OP_GT: case OP_GE:
        calc_fail(c, TR("los números complejos no se pueden comparar con < o >"));
        return v_none();
    default:
        calc_fail(c, TR("esa operación no existe para números complejos"));
        return v_none();
    }
}

/* 3+4i, 3-4i, 4i, -1i (el coeficiente siempre se escribe: "i" sola podría ser una variable) */
void cplx_to_text(const Calc *c, cnum re, cnum im, char *buf, size_t sz)
{
    char r[64], i[64];
    format_decimal(c, fabs(im), i, sizeof i);
    if (re == 0) {
        snprintf(buf, sz, "%s%si", im < 0 ? "-" : "", i);
        return;
    }
    format_decimal(c, re, r, sizeof r);
    snprintf(buf, sz, "%s%s%si", r, im < 0 ? "-" : "+", i);
}
