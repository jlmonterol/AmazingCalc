/* eval.c — estado del motor, variables, funciones de usuario y ejecución de programas. */
#include "internal.h"

#include <ctype.h>
#include <math.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef enum { FLOW_NORMAL, FLOW_BREAK, FLOW_CONTINUE, FLOW_RETURN } Flow;

static Value eval(Calc *c, const Node *n);
static Flow  exec(Calc *c, const Node *n, Value *last);

/* ---------- utilidades ---------- */

Str *str_new(const char *s, size_t len)
{
    Str *x = malloc(sizeof *x + len + 1);
    if (!x) return NULL;
    x->rc = 1;
    x->len = len;
    memcpy(x->data, s, len);
    x->data[len] = '\0';
    return x;
}

/* valor de texto con una copia de s (len bytes) */
static Value v_text(Calc *c, const char *s, size_t len)
{
    Str *x = str_new(s, len);
    if (!x) { calc_fail(c, TR("memoria insuficiente")); return v_none(); }
    Value v = { V_STR, 0, x, 0, NULL };
    return v;
}

/* marca el cálculo como fallido y guarda el mensaje (sólo el primero); devuelve NAN para poder escribir return calc_fail(...) */
cnum calc_fail(Calc *c, const char *fmt, ...)
{
    if (!c->failed) {
        va_list ap;
        va_start(ap, fmt);
        vsnprintf(c->err, sizeof c->err, fmt, ap);
        va_end(ap);
        if (c->multiline && c->line > 0) {
            size_t n = strlen(c->err);
            snprintf(c->err + n, sizeof c->err - n, TR(" (línea %d)"), c->line);
        }
        c->failed = 1;
    }
    return NAN;
}

/* copia un texto en memoria nueva */
static char *dupstr(const char *s)
{
    size_t len = strlen(s) + 1;
    char *d = malloc(len);
    if (d) memcpy(d, s, len);
    return d;
}

/* ---------- listas de variables (globales y locales) ---------- */

static Var *vars_find(Var *v, int n, const char *name)
{
    for (int i = 0; i < n; i++)
        if (strcmp(v[i].name, name) == 0) return &v[i];
    return NULL;
}

/* guarda una copia de val */
static int vars_set(Var **v, int *n, int *cap, const char *name, Value val)
{
    Var *x = vars_find(*v, *n, name);
    if (x) {
        Value old = x->val;
        x->val = v_copy(val);
        v_free(old);
        return 1;
    }
    if (*n == *cap) {
        int nc = *cap ? *cap * 2 : 16;
        Var *nv = realloc(*v, (size_t)nc * sizeof *nv);
        if (!nv) return 0;
        *v = nv;
        *cap = nc;
    }
    char *nm = dupstr(name);
    if (!nm) return 0;
    (*v)[*n].name = nm;
    (*v)[*n].val = v_copy(val);
    (*n)++;
    return 1;
}

/* libera una lista de n variables (nombres y valores) */
static void vars_free(Var *v, int n)
{
    for (int i = 0; i < n; i++) { free(v[i].name); v_free(v[i].val); }
    free(v);
}

/* libera el marco de una llamada a función: variables locales y nombres declarados global */
static void frame_free(Frame *f)
{
    vars_free(f->vars, f->n);
    for (int i = 0; i < f->ng; i++) free(f->globals[i]);
    free(f->globals);
}

/* 1 si name se declaró global dentro de la función en curso */
static int frame_is_global(const Frame *f, const char *name)
{
    for (int i = 0; i < f->ng; i++)
        if (strcmp(f->globals[i], name) == 0) return 1;
    return 0;
}

/* ---------- ciclo de vida y configuración ---------- */

Calc *calc_new(void)
{
    Calc *c = calloc(1, sizeof *c);
    if (!c) return NULL;
    c->angle = ANG_DEG;
    c->fmt = FMT_NORMAL;
    c->digits = 12;
    c->base = 10;
    c->in_base = 10;
    c->cur_base = 10;
    c->word_signed = 1;
    c->frac_maxden = 10000;
    c->frac_mixed = 1;
    c->step_limit = 100000000;
    calc_fin_default(&c->fin);
    vars_set(&c->vars, &c->nvars, &c->capvars, "ans", v_num(0));
    return c;
}

/* libera el nombre, los parámetros y el cuerpo de una función del usuario */
static void fn_clear(UserFn *f)
{
    free(f->name);
    for (int i = 0; f->params && i < f->nparams; i++) free(f->params[i]);
    free(f->params);
    node_free(f->body);
    free(f->text);
}

/* API: guarda las tablas modificadas y libera el motor completo */
void calc_free(Calc *c)
{
    if (!c) return;
    char err[16];
    db_flush(c, err, sizeof err);
    db_close(c);
    free(c->data_dir);
    free(c->stat);
    vars_free(c->vars, c->nvars);
    for (int i = 0; i < c->nfns; i++) fn_clear(&c->fns[i]);
    free(c->fns);
    v_free(c->retval);
    for (int i = 0; i < c->nrpn; i++) v_free(c->rpn[i]);
    v_free(c->rpn_last);
    free(c);
}

void      calc_set_angle(Calc *c, AngleMode m) { c->angle = m; }
AngleMode calc_get_angle(const Calc *c)        { return c->angle; }
int       calc_get_base(const Calc *c)         { return c->base; }
void      calc_set_print(Calc *c, calc_print_cb cb, void *ud) { c->print_cb = cb; c->print_ud = ud; }
void      calc_set_step_limit(Calc *c, long long steps)       { c->step_limit = steps < 0 ? 0 : steps; }
void      calc_cancel(Calc *c)                                { c->cancel = 1; }

/* API: formato de los números (Normal, Fijo, Científico, Ingeniería) y dígitos (0 a 17) */
void calc_set_format(Calc *c, NumFormat f, int digits)
{
    if (digits < 0) digits = 0;
    if (digits > 17) digits = 17;
    c->fmt = f;
    c->digits = digits;
}

/* API: formato actual; *digits = dígitos */
NumFormat calc_get_format(const Calc *c, int *digits)
{
    if (digits) *digits = c->digits;
    return c->fmt;
}

/* API: base en que se muestran los resultados (2 a 36); 0 si no es válida */
int calc_set_base(Calc *c, int base)
{
    if (base < 2 || base > 36) return 0;
    c->base = base;
    return 1;
}

/* API: base de los números escritos sin prefijo (2 a 36); 0 si no es válida */
int calc_set_input_base(Calc *c, int base)
{
    if (base < 2 || base > 36) return 0;
    c->in_base = base;
    return 1;
}

int calc_get_input_base(const Calc *c) { return c->in_base; }

void calc_set_display(Calc *c, DisplayMode m) { c->disp = m >= DISP_NORMAL && m <= DISP_FRAC ? m : DISP_NORMAL; }

/* API: modo Fracciones: denominador máximo (2 a 1 000 000) y si se muestran mixtas (1 1/2) */
void calc_set_fraction(Calc *c, int max_den, int mixed)
{
    c->frac_maxden = max_den < 2 ? 2 : max_den > 1000000 ? 1000000 : max_den;
    c->frac_mixed = mixed != 0;
}

/* API: denominador máximo; *mixed = 1 si las fracciones se muestran mixtas */
int calc_get_fraction(const Calc *c, int *mixed)
{
    if (mixed) *mixed = c->frac_mixed;
    return c->frac_maxden;
}

int calc_stat_count(const Calc *c) { return c->nstat; }
DisplayMode calc_get_display(const Calc *c) { return c->disp; }

/* API: tamaño de palabra de los modos enteros (8, 16, 32, 64; 0 = sin límite) y si lleva signo */
void calc_set_word(Calc *c, int bits, int is_signed)
{
    c->word_bits = bits == 8 || bits == 16 || bits == 32 || bits == 64 ? bits : 0;
    c->word_signed = is_signed != 0;
}

/* API: tamaño de palabra (0 = sin límite); *is_signed = 1 si lleva signo */
int calc_get_word(const Calc *c, int *is_signed)
{
    if (is_signed) *is_signed = c->word_signed;
    return c->word_bits;
}

/* modo entero: trunca y ajusta v al tamaño de palabra (complemento a dos) */
static cnum wrap_word(const Calc *c, cnum v)
{
    if (!c->word_bits || !isfinite(v)) return v;
    v = trunc(v);
    cnum m = ldexp(1.0, c->word_bits);
    v = fmod(v, m);
    if (v < 0) v += m;
    if (c->word_signed && v >= m / 2) v -= m;
    return v;
}

/* texto para mostrar un valor */
void value_to_text(const Calc *c, Value v, char *buf, size_t sz, int quote)
{
    if (v.k == V_NUM) {
        if (!calc_format(c, v.n, buf, sz)) snprintf(buf, sz, "%.15g", v.n);
    } else if (v.k == V_CPLX) {
        cplx_to_text(c, v.n, v.im, buf, sz);
    } else if (v.k == V_MAT) {
        if (!mat_to_text(c, v.m, buf, sz)) snprintf(buf, sz, TR("matriz %d×%d"), v.m->rows, v.m->cols);
    } else if (v.k == V_STR) {
        snprintf(buf, sz, quote ? "\"%s\"" : "%s", v.s->data);
    } else {
        snprintf(buf, sz, "%s", quote ? "(nada)" : "");
    }
}

/* API: llama a cb con el nombre y el valor (como texto) de cada variable global */
void calc_each_var(const Calc *c, calc_var_cb cb, void *ud)
{
    char buf[256];
    for (int i = 0; i < c->nvars; i++) {
        value_to_text(c, c->vars[i].val, buf, sizeof buf, 1);
        cb(c->vars[i].name, buf, ud);
    }
}

/* API: llama a cb con la firma "f(x, y)" de cada función del usuario */
void calc_each_func(const Calc *c, calc_fn_cb cb, void *ud)
{
    char sig[512];
    for (int i = 0; i < c->nfns; i++) {
        const UserFn *f = &c->fns[i];
        size_t n = (size_t)snprintf(sig, sizeof sig, "%s(", f->name);
        for (int j = 0; j < f->nparams && n < sizeof sig; j++)
            n += (size_t)snprintf(sig + n, sizeof sig - n, "%s%s", j ? ", " : "", f->params[j]);
        if (n < sizeof sig) snprintf(sig + n, sizeof sig - n, ")");
        cb(sig, ud);
    }
}

/* ---------- nombres ---------- */

static const char *const VALUE_BUILTINS[] = { "if", "print", "str", "num", "len", "type", "romano", "roman", NULL };

/* 1 si name es una función que trabaja con valores de cualquier tipo (if, print, str, num, len, type, romano) */
static int is_value_builtin(const char *name)
{
    for (int i = 0; VALUE_BUILTINS[i]; i++)
        if (strcmp(VALUE_BUILTINS[i], name) == 0) return 1;
    return 0;
}

/* función del usuario con ese nombre, o NULL */
static UserFn *fn_find(Calc *c, const char *name)
{
    for (int i = 0; i < c->nfns; i++)
        if (strcmp(c->fns[i].name, name) == 0) return &c->fns[i];
    return NULL;
}

/* 1 si name es una palabra reservada, constante o función incorporada (no se puede redefinir) */
static int is_reserved(const char *name)
{
    cnum dummy;
    return builtin_find(name) || builtin_const(name, &dummy) || is_keyword(name) || is_value_builtin(name) ||
           db_is_builtin(name) || cplx_is_builtin(name) || mat_is_builtin(name) || date_is_builtin(name);
}

/* guarda (o reemplaza) una función del usuario: f(x) = expr (is_expr) o func ... end */
static void define_function(Calc *c, const Node *def, int is_expr)
{
    if (is_reserved(def->name)) {
        calc_fail(c, TR("'%s' es un nombre reservado y no se puede redefinir"), def->name);
        return;
    }
    if (vars_find(c->vars, c->nvars, def->name)) {
        calc_fail(c, TR("'%s' ya es una variable"), def->name);
        return;
    }
    UserFn f = {0};
    f.name = dupstr(def->name);
    f.params = calloc((size_t)(def->nargs ? def->nargs : 1), sizeof *f.params);
    f.body = node_clone(def->b);
    f.is_expr = is_expr;
    int ok = f.name && f.params && f.body;
    if (ok && def->text && !(f.text = dupstr(def->text))) ok = 0;
    for (int i = 0; ok && i < def->nargs; i++) {
        if (!(f.params[i] = dupstr(def->args[i]->name))) ok = 0;
        f.nparams = i + 1;
    }
    if (!ok) { fn_clear(&f); calc_fail(c, TR("memoria insuficiente")); return; }

    UserFn *old = fn_find(c, def->name);
    if (old) {
        fn_clear(old);
        *old = f;
        return;
    }
    if (c->nfns == c->capfns) {
        int cap = c->capfns ? c->capfns * 2 : 8;
        UserFn *nf = realloc(c->fns, (size_t)cap * sizeof *nf);
        if (!nf) { fn_clear(&f); calc_fail(c, TR("memoria insuficiente")); return; }
        c->fns = nf;
        c->capfns = cap;
    }
    c->fns[c->nfns++] = f;
}

/* valor de una variable: primero las locales de la función en curso, luego las globales y las constantes */
static Value lookup_var(Calc *c, const char *name)
{
    if (c->frame) {
        Var *v = vars_find(c->frame->vars, c->frame->n, name);
        if (v) return v_copy(v->val);
    }
    Var *g = vars_find(c->vars, c->nvars, name);
    if (g) return v_copy(g->val);
    cnum k;
    if (builtin_const(name, &k)) return v_num(k);
    /* en hexadecimal (o más) "ff" es un número si no hay una variable con ese nombre */
    if (c->cur_base > 10) {
        cnum v = 0;
        const char *p = name;
        for (; *p; p++) {
            int d = isdigit((unsigned char)*p) ? *p - '0' : isalpha((unsigned char)*p) ? tolower((unsigned char)*p) - 'a' + 10 : 99;
            if (d >= c->cur_base) break;
            v = v * c->cur_base + d;
        }
        if (!*p) return v_num(v);
    }
    /* en modo romano, XIV es un número si no hay una variable con ese nombre */
    if (c->cur_roman && roman_parse(name, &k)) return v_num(k);
    /* en modo complejo, i es la unidad imaginaria si no hay una variable i */
    if (c->cur_cplx && !strcmp(name, "i")) return v_cplx(0, 1);
    if (builtin_find(name) || fn_find(c, name) || is_value_builtin(name) || db_is_builtin(name) ||
        cplx_is_builtin(name) || mat_is_builtin(name) || date_is_builtin(name))
        calc_fail(c, TR("'%s' es una función: use %s(...)"), name, name);
    else if (c->cur_base != 10) {
        int b = c->cur_base;
        char last = (char)(b <= 10 ? '0' + b - 1 : 'A' + b - 11);
        calc_fail(c, TR("variable no definida: %s (en base %d los dígitos van de 0 a %c)"), name, b, last);
    } else
        calc_fail(c, TR("variable no definida: %s"), name);
    return v_none();
}

/* asigna v a la variable name (local dentro de una función, salvo que sea global); 0 si no se puede */
static int assign(Calc *c, const char *name, Value v)
{
    if (is_reserved(name)) { calc_fail(c, TR("'%s' está reservado"), name); return 0; }
    if (fn_find(c, name))  { calc_fail(c, TR("'%s' ya es una función"), name); return 0; }
    int ok;
    if (c->frame && !frame_is_global(c->frame, name))
        ok = vars_set(&c->frame->vars, &c->frame->n, &c->frame->cap, name, v);
    else
        ok = vars_set(&c->vars, &c->nvars, &c->capvars, name, v);
    if (!ok) calc_fail(c, TR("memoria insuficiente"));
    return ok;
}

/* ---------- evaluación de expresiones ---------- */

static int truthy(Value v)
{
    if (v.k == V_NUM) return v.n != 0;
    if (v.k == V_STR) return v.s->len > 0;
    if (v.k == V_CPLX) return 1;   /* un complejo nunca es 0 (con im = 0 sería real) */
    if (v.k == V_MAT) {
        for (int i = 0; i < v.m->rows * v.m->cols; i++) if (v.m->d[i] != 0) return 1;
        return 0;
    }
    return 0;
}

/* exige un número real (what nombra la operación en el mensaje de error) */
static int need_num(Calc *c, Value v, cnum *out, const char *what)
{
    if (v.k == V_NUM) { *out = v.n; return 1; }
    if (v.k == V_STR) calc_fail(c, TR("%s: se esperaba un número y se recibió un texto"), what);
    else if (v.k == V_CPLX) calc_fail(c, TR("%s: no admite números complejos"), what);
    else if (v.k == V_MAT) calc_fail(c, TR("%s: no admite matrices"), what);
    else calc_fail(c, TR("%s: valor vacío (¿la función no devuelve nada?)"), what);
    return 0;
}

/* paso de ejecución: corta bucles infinitos y atiende calc_cancel */
static int tick(Calc *c)
{
    if (c->cancel) { calc_fail(c, TR("programa detenido")); return 0; }
    if (c->step_limit && ++c->steps > c->step_limit) {
        calc_fail(c, TR("se superó el límite de %lld pasos (¿bucle infinito?)"), c->step_limit);
        return 0;
    }
    return 1;
}

/* convierte x a entero de 64 bits para las operaciones de bits; error si tiene decimales */
static int to_int64(Calc *c, cnum x, int64_t *out, const char *what)
{
    if (isnan(x) || x != floor(x) || x < -9223372036854775808.0 || x >= 9223372036854775808.0) {
        calc_fail(c, TR("%s requiere números enteros"), what);
        return 0;
    }
    *out = (int64_t)x;
    return 1;
}

/* factorial de un entero de 0 a 170 (operador !) */
static cnum factorial(Calc *c, cnum x)
{
    if (x < 0 || x != floor(x)) return calc_fail(c, TR("factorial sólo de enteros no negativos (use gamma)"));
    if (x > 170) return calc_fail(c, TR("factorial demasiado grande"));
    cnum r = 1;
    for (int i = 2; i <= (int)x; i++) r *= i;
    return r;
}

/* operación binaria entre dos números reales (aritmética, comparación, bits) */
static cnum num_binary(Calc *c, Op op, cnum a, cnum b)
{
    int64_t ia, ib;
    switch (op) {
    case OP_ADD: return a + b;
    case OP_SUB: return a - b;
    case OP_MUL: return a * b;
    case OP_DIV:
        if (b == 0) return calc_fail(c, TR("división entre cero"));
        return c->word_bits ? trunc(a / b) : a / b;   /* en los modos enteros la división es entera */
    case OP_MOD: {
        if (b == 0) return calc_fail(c, TR("módulo entre cero"));
        cnum r = fmod(a, b);
        if (r != 0 && ((r < 0) != (b < 0))) r += b;
        return r;
    }
    case OP_POW:
        if (a == 0 && b < 0) return calc_fail(c, TR("división entre cero"));
        if (a < 0 && b != floor(b)) return calc_fail(c, TR("potencia no real (base negativa, exponente fraccionario)"));
        return pow(a, b);
    case OP_EQ: return a == b;
    case OP_NE: return a != b;
    case OP_LT: return a < b;
    case OP_LE: return a <= b;
    case OP_GT: return a > b;
    case OP_GE: return a >= b;
    case OP_BAND:
        if (!to_int64(c, a, &ia, "&") || !to_int64(c, b, &ib, "&")) return NAN;
        return (cnum)(ia & ib);
    case OP_BOR:
        if (!to_int64(c, a, &ia, "|") || !to_int64(c, b, &ib, "|")) return NAN;
        return (cnum)(ia | ib);
    case OP_SHL:
    case OP_SHR: {
        if (!to_int64(c, a, &ia, TR("el desplazamiento")) || !to_int64(c, b, &ib, TR("el desplazamiento"))) return NAN;
        int left = (op == OP_SHL) == (ib >= 0);   /* desplazar por negativo invierte el sentido */
        if (ib < 0) ib = -ib;
        if (ib >= 63) return calc_fail(c, TR("desplazamiento demasiado grande"));
        return left ? (cnum)ia * (cnum)((int64_t)1 << ib) : (cnum)(ia >> ib);
    }
    default:
        return calc_fail(c, TR("operador desconocido"));
    }
}

/* nombres de los tipos que da type(x), en el idioma de los mensajes (TR) */
static const char *const TYPE_NAMES[] = { "número", "texto", "complejo", "matriz", "nada" };

/* s, o el nombre del tipo en el idioma actual si s es uno de esos nombres en español o en inglés */
static const char *type_name_local(const char *s)
{
    for (size_t i = 0; i < sizeof TYPE_NAMES / sizeof TYPE_NAMES[0]; i++)
        if (!strcmp(s, TYPE_NAMES[i]) || !strcmp(s, calc_tr_en(TYPE_NAMES[i]))) return TR(TYPE_NAMES[i]);
    return s;
}

/* 1 si el nodo es una llamada a type() */
static int is_type_call(const Node *n)
{
    return n && n->k == N_CALL && n->name && !strcmp(n->name, "type");
}

/* evalúa a op b: and/or con cortocircuito, textos, complejos, matrices o números */
static Value eval_binary(Calc *c, const Node *n)
{
    if (n->op == OP_AND || n->op == OP_OR) {   /* cortocircuito */
        Value a = eval(c, n->a);
        if (c->failed) return v_none();
        int ta = truthy(a);
        v_free(a);
        if (n->op == OP_AND && !ta) return v_num(0);
        if (n->op == OP_OR && ta) return v_num(1);
        Value b = eval(c, n->b);
        int tb = truthy(b);
        v_free(b);
        return c->failed ? v_none() : v_num(tb);
    }

    Value a = eval(c, n->a);
    if (c->failed) return v_none();
    Value b = eval(c, n->b);
    if (c->failed) { v_free(a); return v_none(); }
    Value r = v_none();

    if (a.k == V_MAT || b.k == V_MAT) {
        r = mat_binary(c, n->op, a, b);
    } else if (a.k == V_CPLX || b.k == V_CPLX) {
        r = cplx_binary(c, n->op, a, b);
    } else if (a.k == V_NUM && b.k == V_NUM && n->op == OP_POW && c->cplx_mode && a.n < 0 && b.n != floor(b.n)) {
        r = cplx_binary(c, n->op, a, b);   /* (-8)^(1/3) en modo complejo */
    } else if (a.k == V_NUM && b.k == V_NUM) {
        r = v_num(num_binary(c, n->op, a.n, b.n));
    } else if (a.k == V_STR && b.k == V_STR) {
        int cmp = strcmp(a.s->data, b.s->data);
        /* type(x) == "texto" y type(x) == "text" valen en los dos idiomas de la interfaz */
        if (cmp && (n->op == OP_EQ || n->op == OP_NE) && (is_type_call(n->a) || is_type_call(n->b)))
            cmp = strcmp(type_name_local(a.s->data), type_name_local(b.s->data));
        switch (n->op) {
        case OP_ADD: {
            size_t len = a.s->len + b.s->len;
            Str *s = malloc(sizeof *s + len + 1);
            if (!s) { calc_fail(c, TR("memoria insuficiente")); break; }
            s->rc = 1;
            s->len = len;
            memcpy(s->data, a.s->data, a.s->len);
            memcpy(s->data + a.s->len, b.s->data, b.s->len + 1);
            r.k = V_STR;
            r.s = s;
            break;
        }
        case OP_EQ: r = v_num(cmp == 0); break;
        case OP_NE: r = v_num(cmp != 0); break;
        case OP_LT: r = v_num(cmp < 0);  break;
        case OP_LE: r = v_num(cmp <= 0); break;
        case OP_GT: r = v_num(cmp > 0);  break;
        case OP_GE: r = v_num(cmp >= 0); break;
        default: calc_fail(c, TR("esa operación no se puede hacer con textos"));
        }
    } else if (a.k != V_NONE && b.k != V_NONE && (n->op == OP_EQ || n->op == OP_NE)) {
        r = v_num(n->op == OP_NE);   /* texto y número nunca son iguales */
    } else if (a.k == V_NONE || b.k == V_NONE) {
        calc_fail(c, TR("operación con un valor vacío (¿la función no devuelve nada?)"));
    } else {
        calc_fail(c, TR("no se puede operar un texto con un número (use str() o num())"));
    }
    v_free(a);
    v_free(b);
    return r;
}

/* evalúa -x, +x, not x, ~x y x! */
static Value eval_unary(Calc *c, const Node *n)
{
    Value a = eval(c, n->a);
    if (c->failed) return v_none();
    if (n->op == OP_NOT) { int t = truthy(a); v_free(a); return v_num(!t); }
    if ((a.k == V_CPLX || a.k == V_MAT) && (n->op == OP_NEG || n->op == OP_POS)) {
        Value r = n->op == OP_POS ? v_copy(a) : a.k == V_CPLX ? v_cplx(-a.n, -a.im) : mat_neg(c, a.m);
        v_free(a);
        return r;
    }
    cnum x;
    int ok = need_num(c, a, &x, "operador");
    v_free(a);
    if (!ok) return v_none();
    int64_t ix;
    switch (n->op) {
    case OP_NEG:  return v_num(-x);
    case OP_POS:  return v_num(x);
    case OP_FACT: return v_num(factorial(c, x));
    case OP_BNOT:
        if (!to_int64(c, x, &ix, "~")) return v_none();
        return v_num((cnum)~ix);
    default:
        calc_fail(c, TR("operador desconocido"));
        return v_none();
    }
}

/* llama a una función del usuario: evalúa los argumentos, crea el marco local y ejecuta el cuerpo */
static Value call_user(Calc *c, UserFn *f, const Node *n)
{
    if (n->nargs != f->nparams) {
        calc_fail(c, TR("%s espera %d argumento(s) y recibió %d"), f->name, f->nparams, n->nargs);
        return v_none();
    }
    if (c->depth >= CALC_MAX_DEPTH) { calc_fail(c, TR("demasiada recursión en %s"), f->name); return v_none(); }
    if (!tick(c)) return v_none();

    Frame fr;
    memset(&fr, 0, sizeof fr);
    for (int i = 0; i < n->nargs; i++) {
        Value v = eval(c, n->args[i]);
        if (c->failed) { frame_free(&fr); return v_none(); }
        int ok = vars_set(&fr.vars, &fr.n, &fr.cap, f->params[i], v);
        v_free(v);
        if (!ok) { frame_free(&fr); calc_fail(c, TR("memoria insuficiente")); return v_none(); }
    }

    Frame *saved = c->frame;
    int saved_line = c->line;
    c->frame = &fr;
    c->depth++;

    Value result = v_none();
    if (f->is_expr) {
        result = eval(c, f->body);
    } else {
        Value last = v_none();
        Flow fl = exec(c, f->body, &last);
        v_free(last);
        if (fl == FLOW_RETURN) { result = c->retval; c->retval = v_none(); }
        else if (fl == FLOW_BREAK || fl == FLOW_CONTINUE) calc_fail(c, TR("'break' o 'continue' fuera de un bucle"));
    }

    c->depth--;
    c->frame = saved;
    if (!c->failed) c->line = saved_line;
    frame_free(&fr);
    if (c->failed) { v_free(result); return v_none(); }
    return result;
}

/* cantidad de caracteres (no de bytes) de un texto UTF-8 */
static size_t utf8_len(const Str *s)
{
    size_t n = 0;
    for (size_t i = 0; i < s->len; i++)
        if (((unsigned char)s->data[i] & 0xC0) != 0x80) n++;
    return n;
}

/* funciones de valores de cualquier tipo: if(c, a, b), print, str, num, len, type, romano */
static Value eval_value_builtin(Calc *c, const Node *n)
{
    const char *name = n->name;

    if (!strcmp(name, "if")) {   /* if(cond, a, b): sólo se evalúa la rama elegida */
        if (n->nargs != 3) { calc_fail(c, TR("if espera 3 argumentos: if(condición, sí, no)")); return v_none(); }
        Value cond = eval(c, n->args[0]);
        if (c->failed) return v_none();
        int t = truthy(cond);
        v_free(cond);
        return eval(c, n->args[t ? 1 : 2]);
    }

    if (!strcmp(name, "print")) {
        char *out = NULL;
        size_t len = 0;
        for (int i = 0; i < n->nargs; i++) {
            Value v = eval(c, n->args[i]);
            if (c->failed) { free(out); return v_none(); }
            char numbuf[128];
            const char *piece = numbuf;
            if (v.k == V_STR) piece = v.s->data;
            else value_to_text(c, v, numbuf, sizeof numbuf, 0);
            size_t pl = strlen(piece);
            char *no = realloc(out, len + pl + 2);
            if (!no) { v_free(v); free(out); calc_fail(c, TR("memoria insuficiente")); return v_none(); }
            out = no;
            if (i > 0) out[len++] = ' ';
            memcpy(out + len, piece, pl + 1);
            len += pl;
            v_free(v);
        }
        if (c->print_cb) c->print_cb(out ? out : "", c->print_ud);
        free(out);
        return v_none();
    }

    if (n->nargs != 1) { calc_fail(c, TR("%s espera 1 argumento"), name); return v_none(); }
    Value v = eval(c, n->args[0]);
    if (c->failed) return v_none();
    Value r = v_none();

    if (!strcmp(name, "str")) {
        if (v.k == V_STR) return v;
        char buf[128];
        value_to_text(c, v, buf, sizeof buf, 0);
        r = v_text(c, buf, strlen(buf));
    } else if (!strcmp(name, "num")) {
        if (v.k == V_NUM) return v;
        if (v.k == V_STR) {
            char *end;
            const char *s = v.s->data;
            while (*s == ' ' || *s == '\t') s++;
            double d = strtod(s, &end);
            while (*end == ' ' || *end == '\t') end++;
            if (end == s || *end != '\0' || isnan(d) || isinf(d))
                calc_fail(c, TR("num: \"%s\" no es un número"), v.s->data);
            else
                r = v_num(d);
        } else {
            calc_fail(c, TR("num: valor vacío"));
        }
    } else if (!strcmp(name, "len")) {
        if (v.k == V_STR) r = v_num((cnum)utf8_len(v.s));
        else calc_fail(c, TR("len: se esperaba un texto"));
    } else if (!strcmp(name, "type")) {
        const char *t = TR(TYPE_NAMES[v.k == V_NUM ? 0 : v.k == V_STR ? 1 : v.k == V_CPLX ? 2 : v.k == V_MAT ? 3 : 4]);
        r = v_text(c, t, strlen(t));
    } else if (!strcmp(name, "romano") || !strcmp(name, "roman")) {   /* romano(14) = "XIV", romano("XIV") = 14 */
        char buf[32];
        cnum k;
        if (v.k == V_NUM) {
            if (roman_to_text(v.n, buf, sizeof buf)) r = v_text(c, buf, strlen(buf));
            else calc_fail(c, TR("romano: sólo enteros de 1 a 3999"));
        } else if (v.k == V_STR) {
            if (roman_parse(v.s->data, &k)) r = v_num(k);
            else calc_fail(c, TR("romano: \"%s\" no es un número romano válido"), v.s->data);
        } else {
            calc_fail(c, TR("romano: valor vacío"));
        }
    }
    v_free(v);
    return r;
}

/* evalúa los argumentos y llama a una función de la base de datos */
static Value eval_db_call(Calc *c, const Node *n)
{
    Value vals[CALC_MAX_ARGS];
    int k;
    for (k = 0; k < n->nargs; k++) {
        vals[k] = eval(c, n->args[k]);
        if (c->failed) break;
    }
    Value r = c->failed ? v_none() : db_call(c, n->name, vals, n->nargs);
    for (int i = 0; i < k && i < n->nargs; i++) v_free(vals[i]);
    if (c->failed) { v_free(r); return v_none(); }
    return r;
}

/* funciones que reciben y devuelven valores (complejos, matrices) */
static Value eval_value_call(Calc *c, const Node *n, Value (*fn)(Calc *, const char *, const Value *, int))
{
    Value vals[CALC_MAX_ARGS];
    vals[0] = v_none();   /* hoy() no tiene argumentos */
    int k;
    for (k = 0; k < n->nargs; k++) {
        vals[k] = eval(c, n->args[k]);
        if (c->failed) break;
    }
    Value r = c->failed ? v_none() : fn(c, n->name, vals, n->nargs);
    for (int i = 0; i < k && i < n->nargs; i++) v_free(vals[i]);
    if (c->failed) { v_free(r); return v_none(); }
    return r;
}

/* llamada f(args): función del usuario, de valores, de la base de datos, de matrices, de complejos o matemática */
static Value eval_call(Calc *c, const Node *n)
{
    UserFn *uf = fn_find(c, n->name);
    if (uf) return call_user(c, uf, n);
    if (is_value_builtin(n->name)) return eval_value_builtin(c, n);
    if (db_is_builtin(n->name)) return eval_db_call(c, n);

    if (cplx_is_builtin(n->name) || mat_is_builtin(n->name)) return eval_value_call(c, n, mat_is_builtin(n->name) ? mat_call : cplx_call);
    if (date_is_builtin(n->name)) return eval_value_call(c, n, date_call);

    const Builtin *b = builtin_find(n->name);
    if (!b) { calc_fail(c, TR("función no definida: %s"), n->name); return v_none(); }
    if (n->nargs < b->minargs || (b->maxargs >= 0 && n->nargs > b->maxargs)) {
        if (b->minargs == b->maxargs) calc_fail(c, TR("%s espera %d argumento(s)"), b->name, b->minargs);
        else calc_fail(c, TR("número de argumentos incorrecto para %s"), b->name);
        return v_none();
    }
    cnum vals[CALC_MAX_ARGS];
    for (int i = 0; i < n->nargs; i++) {
        Value v = eval(c, n->args[i]);
        if (c->failed) return v_none();
        /* sqrt(-4), ln(-1) en modo complejo, o cualquier argumento complejo: versión compleja */
        if (cplx_capable(b->name, n->nargs) &&
            (v.k == V_CPLX || (c->cplx_mode && v.k == V_NUM && v.n < 0 &&
             (!strcmp(b->name, "sqrt") || !strcmp(b->name, "ln") || !strcmp(b->name, "log"))))) {
            Value r = cplx_call(c, b->name, &v, 1);
            v_free(v);
            return r;
        }
        int ok = need_num(c, v, &vals[i], b->name);
        v_free(v);
        if (!ok) return v_none();
    }
    cnum r = b->fn(c, vals, n->nargs);
    return c->failed ? v_none() : v_num(r);
}

/* ---------- matrices: literal e índices ---------- */

static Value eval_matrix(Calc *c, const Node *n)
{
    int cols = (int)n->num, rows = n->nargs / cols;
    if (rows > MAT_MAX_DIM || cols > MAT_MAX_DIM) { calc_fail(c, TR("matriz demasiado grande")); return v_none(); }
    Mat *m = mat_new(rows, cols);
    if (!m) { calc_fail(c, TR("memoria insuficiente")); return v_none(); }
    for (int k = 0; k < n->nargs; k++) {
        Value v = eval(c, n->args[k]);
        if (c->failed) { free(m); return v_none(); }
        if (v.k != V_NUM) {
            v_free(v);
            free(m);
            calc_fail(c, TR("los elementos de una matriz deben ser números reales"));
            return v_none();
        }
        m->d[k] = v.n;
    }
    return v_mat(m);
}

/* índices 1..filas, 1..columnas; con un solo índice, un vector se recorre por elementos */
static int mat_offset(Calc *c, const Mat *m, const cnum *ix, int nix, size_t *off)
{
    for (int i = 0; i < nix; i++)
        if (ix[i] != floor(ix[i])) { calc_fail(c, TR("los índices de una matriz son enteros")); return 0; }
    long r, k;
    if (nix == 1) {
        if (m->rows != 1 && m->cols != 1) {
            calc_fail(c, TR("use dos índices, A[fila, columna], en una matriz de %d×%d"), m->rows, m->cols);
            return 0;
        }
        if (ix[0] < 1 || ix[0] > m->rows * m->cols) {
            calc_fail(c, TR("índice %.0f fuera de rango (1 a %d)"), ix[0], m->rows * m->cols);
            return 0;
        }
        *off = (size_t)ix[0] - 1;
        return 1;
    }
    r = (long)ix[0];
    k = (long)ix[1];
    if (r < 1 || r > m->rows || k < 1 || k > m->cols) {
        calc_fail(c, TR("elemento [%.0f, %.0f] fuera de la matriz de %d×%d"), ix[0], ix[1], m->rows, m->cols);
        return 0;
    }
    *off = (size_t)(r - 1) * (size_t)m->cols + (size_t)(k - 1);
    return 1;
}

/* evalúa los índices de A[i] o A[i, j] (deben ser números) */
static int eval_indices(Calc *c, const Node *n, cnum *ix)
{
    for (int i = 0; i < n->nargs; i++) {
        Value v = eval(c, n->args[i]);
        if (c->failed) return 0;
        int ok = need_num(c, v, &ix[i], TR("índice"));
        v_free(v);
        if (!ok) return 0;
    }
    return 1;
}

/* elemento de una matriz: A[i, j] (o A[k] con un solo índice) */
static Value eval_index(Calc *c, const Node *n)
{
    Value m = eval(c, n->a);
    if (c->failed) return v_none();
    if (m.k != V_MAT) { v_free(m); calc_fail(c, TR("sólo las matrices tienen elementos A[i, j]")); return v_none(); }
    cnum ix[2];
    size_t off;
    Value r = v_none();
    if (eval_indices(c, n, ix) && mat_offset(c, m.m, ix, n->nargs, &off)) r = v_num(m.m->d[off]);
    v_free(m);
    return r;
}

/* A[i, j] = v: modifica la variable (copia la matriz si está compartida) */
static Value eval_setindex(Calc *c, const Node *n)
{
    Var *var = NULL;
    if (c->frame && !frame_is_global(c->frame, n->name)) var = vars_find(c->frame->vars, c->frame->n, n->name);
    if (!var) var = vars_find(c->vars, c->nvars, n->name);
    if (!var || var->val.k != V_MAT) {
        calc_fail(c, TR("'%s' no es una matriz (créela antes, por ejemplo con %s = zeros(3, 3))"), n->name, n->name);
        return v_none();
    }
    cnum ix[2];
    size_t off;
    if (!eval_indices(c, n, ix)) return v_none();
    Value v = eval(c, n->a);
    if (c->failed) return v_none();
    if (v.k != V_NUM) { v_free(v); calc_fail(c, TR("los elementos de una matriz deben ser números reales")); return v_none(); }
    /* la evaluación pudo cambiar la lista de variables: se busca de nuevo */
    var = NULL;
    if (c->frame && !frame_is_global(c->frame, n->name)) var = vars_find(c->frame->vars, c->frame->n, n->name);
    if (!var) var = vars_find(c->vars, c->nvars, n->name);
    if (!var || var->val.k != V_MAT) { calc_fail(c, TR("'%s' dejó de ser una matriz"), n->name); return v_none(); }
    Mat *m = var->val.m;
    if (!mat_offset(c, m, ix, n->nargs, &off)) return v_none();
    if (m->rc > 1) {   /* copia al escribir */
        Mat *cp = mat_new(m->rows, m->cols);
        if (!cp) { calc_fail(c, TR("memoria insuficiente")); return v_none(); }
        memcpy(cp->d, m->d, (size_t)m->rows * (size_t)m->cols * sizeof(cnum));
        m->rc--;
        var->val.m = m = cp;
    }
    m->d[off] = v.n;
    return v;
}

static Value eval(Calc *c, const Node *n){
    if (c->failed) return v_none();
    switch (n->k) {
    case N_NUM: return v_num(n->num);
    case N_STR: { Value v = { V_STR, 0, n->str, 0, NULL }; return v_copy(v); }
    case N_VAR: return lookup_var(c, n->name);
    case N_CALL: return eval_call(c, n);
    case N_BINARY: return eval_binary(c, n);
    case N_UNARY: return eval_unary(c, n);
    case N_MATRIX: return eval_matrix(c, n);
    case N_INDEX: return eval_index(c, n);
    case N_SETINDEX: return eval_setindex(c, n);
    case N_ASSIGN: {
        Value v = eval(c, n->a);
        if (c->failed) return v_none();
        if (v.k == V_NONE) { calc_fail(c, TR("no se puede asignar un valor vacío a '%s'"), n->name); return v_none(); }
        if (!assign(c, n->name, v)) { v_free(v); return v_none(); }
        return v;
    }
    default:
        calc_fail(c, TR("sentencia en lugar de expresión"));
        return v_none();
    }
}

/* ---------- ejecución de sentencias ---------- */

static void set_last(Value *last, Value v)
{
    v_free(*last);
    *last = v;
}

/* ejecuta el cuerpo de un bucle; *stop = 1 si hay que salir (error, break o return) */
static Flow exec_loop_body(Calc *c, const Node *body, Value *last, int *stop)
{
    Flow f = exec(c, body, last);
    *stop = c->failed || f == FLOW_BREAK || f == FLOW_RETURN;
    return f == FLOW_RETURN ? FLOW_RETURN : FLOW_NORMAL;
}

/* ejecuta una instrucción o bloque; *last recibe el valor de la última expresión. Devuelve si hubo break, continue o return */
static Flow exec(Calc *c, const Node *n, Value *last)
{
    if (c->failed) return FLOW_NORMAL;
    if (n->k != N_BLOCK) c->line = n->line;

    switch (n->k) {
    case N_BLOCK:
        for (int i = 0; i < n->nargs; i++) {
            Flow f = exec(c, n->args[i], last);
            if (c->failed) return FLOW_NORMAL;
            if (f != FLOW_NORMAL) return f;
        }
        return FLOW_NORMAL;

    case N_IF:
        set_last(last, v_none());
        for (int i = 0; i + 1 < n->nargs; i += 2) {
            Value cv = eval(c, n->args[i]);
            if (c->failed) return FLOW_NORMAL;
            int t = truthy(cv);
            v_free(cv);
            if (t) return exec(c, n->args[i + 1], last);
        }
        if (n->nargs % 2) return exec(c, n->args[n->nargs - 1], last);
        return FLOW_NORMAL;

    case N_WHILE:
        set_last(last, v_none());
        for (;;) {
            if (!tick(c)) return FLOW_NORMAL;
            Value cv = eval(c, n->a);
            if (c->failed) return FLOW_NORMAL;
            int t = truthy(cv);
            v_free(cv);
            if (!t) break;
            int stop;
            Flow f = exec_loop_body(c, n->b, last, &stop);
            if (stop) return f;
        }
        return FLOW_NORMAL;

    case N_FOR: {
        set_last(last, v_none());
        cnum from, to, step = 1;
        Value v = eval(c, n->args[0]);
        int ok = !c->failed && need_num(c, v, &from, "for");
        v_free(v);
        if (!ok) return FLOW_NORMAL;
        v = eval(c, n->args[1]);
        ok = !c->failed && need_num(c, v, &to, "for");
        v_free(v);
        if (!ok) return FLOW_NORMAL;
        if (n->args[2]) {
            v = eval(c, n->args[2]);
            ok = !c->failed && need_num(c, v, &step, "for");
            v_free(v);
            if (!ok) return FLOW_NORMAL;
        }
        if (step == 0) { calc_fail(c, TR("el paso del 'for' no puede ser cero")); return FLOW_NORMAL; }
        /* número de vueltas calculado de antemano: evita errores de redondeo con pasos decimales */
        cnum count = floor((to - from) / step + 1e-9) + 1;
        for (cnum k = 0; k < count; k++) {
            if (!tick(c)) return FLOW_NORMAL;
            if (!assign(c, n->name, v_num(from + k * step))) return FLOW_NORMAL;
            int stop;
            Flow f = exec_loop_body(c, n->b, last, &stop);
            if (stop) return f;
        }
        return FLOW_NORMAL;
    }

    case N_FUNC:
    case N_FUNCDEF:
        set_last(last, v_none());
        if (c->frame) { calc_fail(c, TR("no se puede definir una función dentro de otra")); return FLOW_NORMAL; }
        define_function(c, n, n->k == N_FUNCDEF);
        return FLOW_NORMAL;

    case N_RETURN:
        if (!c->frame) { calc_fail(c, TR("'return' fuera de una función")); return FLOW_NORMAL; }
        v_free(c->retval);
        c->retval = n->a ? eval(c, n->a) : v_none();
        return FLOW_RETURN;

    case N_BREAK:    return FLOW_BREAK;
    case N_CONTINUE: return FLOW_CONTINUE;

    case N_GLOBAL:
        set_last(last, v_none());
        if (!c->frame) return FLOW_NORMAL;   /* en el nivel superior todo es global */
        for (int i = 0; i < n->nargs; i++) {
            Frame *f = c->frame;
            const char *name = n->args[i]->name;
            if (frame_is_global(f, name)) continue;
            if (vars_find(f->vars, f->n, name)) {
                calc_fail(c, TR("'%s' ya es una variable local"), name);
                return FLOW_NORMAL;
            }
            if (f->ng == f->capg) {
                int cap = f->capg ? f->capg * 2 : 4;
                char **ng = realloc(f->globals, (size_t)cap * sizeof *ng);
                if (!ng) { calc_fail(c, TR("memoria insuficiente")); return FLOW_NORMAL; }
                f->globals = ng;
                f->capg = cap;
            }
            if (!(f->globals[f->ng] = dupstr(name))) { calc_fail(c, TR("memoria insuficiente")); return FLOW_NORMAL; }
            f->ng++;
        }
        return FLOW_NORMAL;

    default:
        set_last(last, eval(c, n));
        return FLOW_NORMAL;
    }
}

/* ---------- API ---------- */

/* interactive: entrada de la calculadora (no un archivo): en modo romano lee XIV como número
 * y usa la lógica "como se introduce" si está elegida. frame: variables locales con que se
 * calcula (la pila RPN liga x, y, z, t), o NULL. */
static CalcStatus run_frame(Calc *c, const char *src, int base, int interactive, Frame *frame, Value *res, char *err, size_t errsz)
{
    int incomplete;
    *res = v_none();
    int cplx_lit = interactive && c->cplx_mode && base == 10;
    int flags = (cplx_lit ? PARSE_IMAG : 0) | (interactive && c->as_entered && !frame ? PARSE_FLAT : 0);
    Node *prog = parse_program(src, base, flags, err, errsz, &incomplete);
    if (!prog) return CALC_ERROR;

    c->failed = 0;
    c->err[0] = '\0';
    c->depth = 0;
    c->frame = frame;
    c->steps = 0;
    c->cancel = 0;
    c->line = 0;
    c->cur_base = base;
    c->cur_roman = interactive && c->disp == DISP_ROMAN && base == 10;
    c->cur_cplx = cplx_lit;
    c->multiline = strchr(src, '\n') != NULL;

    Value last = v_none();
    Flow f = exec(c, prog, &last);
    if (!c->failed && (f == FLOW_BREAK || f == FLOW_CONTINUE))
        calc_fail(c, TR("'break' o 'continue' fuera de un bucle"));
    c->frame = NULL;
    node_free(prog);
    v_free(c->retval);
    c->retval = v_none();

    /* guarda las tablas modificadas, aunque el programa haya fallado a la mitad */
    char dberr[256];
    if (!db_flush(c, dberr, sizeof dberr) && !c->failed) {
        c->failed = 1;
        snprintf(c->err, sizeof c->err, "%s", dberr);
    }

    if (c->failed) {
        v_free(last);
        if (errsz) snprintf(err, errsz, "%s", c->err);
        return CALC_ERROR;
    }
    *res = last;
    return CALC_VALUE;
}

static CalcStatus run(Calc *c, const char *src, int base, int interactive, Value *res, char *err, size_t errsz)
{
    return run_frame(c, src, base, interactive, NULL, res, err, errsz);
}

/* comprueba un resultado final (número, complejo o matriz) y lo guarda en 'ans' */
static int finish_value(Calc *c, Value *r, char *err, size_t errsz)
{
    if (r->k == V_NUM) {
        cnum v = r->n = wrap_word(c, r->n);
        if (isnan(v)) { if (errsz) snprintf(err, errsz, "%s", TR("resultado no definido")); return 0; }
        if (isinf(v)) { if (errsz) snprintf(err, errsz, "%s", TR("desbordamiento")); return 0; }
    } else if (r->k == V_CPLX) {
        if (!isfinite(r->n) || !isfinite(r->im)) { if (errsz) snprintf(err, errsz, "%s", TR("desbordamiento")); return 0; }
    } else if (r->k == V_MAT) {
        for (int i = 0; i < r->m->rows * r->m->cols; i++)
            if (!isfinite(r->m->d[i])) { if (errsz) snprintf(err, errsz, "%s", TR("la matriz tiene elementos no definidos o infinitos")); return 0; }
    }
    vars_set(&c->vars, &c->nvars, &c->capvars, "ans", *r);
    return 1;
}

/* API: evalúa src y deja el resultado numérico en *out; CALC_TEXT si el resultado no es un número real */
CalcStatus calc_eval(Calc *c, const char *src, cnum *out, char *err, size_t errsz)
{
    Value r;
    if (run(c, src, c->in_base, 1, &r, err, errsz) == CALC_ERROR) return CALC_ERROR;
    if (r.k == V_STR) { v_free(r); return CALC_TEXT; }
    if (r.k == V_NONE) return CALC_NOVALUE;
    int ok = finish_value(c, &r, err, errsz);
    CalcStatus st = !ok ? CALC_ERROR : r.k == V_NUM ? CALC_VALUE : CALC_TEXT;   /* complejo o matriz: no es un real */
    if (st == CALC_VALUE && out) *out = r.n;
    v_free(r);
    return st;
}

/* API: evalúa src y escribe el resultado (de cualquier tipo) como texto en out */
CalcStatus calc_eval_text(Calc *c, const char *src, char *out, size_t outsz, char *err, size_t errsz)
{
    Value r;
    if (outsz) out[0] = '\0';
    if (run(c, src, c->in_base, 1, &r, err, errsz) == CALC_ERROR) return CALC_ERROR;
    if (r.k == V_STR) {
        snprintf(out, outsz, "%s", r.s->data);
        v_free(r);
        return CALC_TEXT;
    }
    if (r.k == V_NONE) return CALC_NOVALUE;
    if (!finish_value(c, &r, err, errsz)) { v_free(r); return CALC_ERROR; }
    if (r.k != V_NUM) {   /* 3+4i, [1, 2; 3, 4] */
        value_to_text(c, r, out, outsz, 0);
        v_free(r);
        return CALC_VALUE;
    }
    if (!calc_format(c, r.n, out, outsz)) {
        if (errsz) snprintf(err, errsz, TR("el resultado (%.15g) no es entero: no se puede mostrar en base %d"), r.n, c->base);
        return CALC_ERROR;
    }
    return CALC_VALUE;
}

/* ---------- funciones de una variable (gráficas) ---------- */

struct CalcFn {
    Node     *expr;    /* la expresión (dentro de prog) */
    Node     *prog;    /* el programa analizado */
    AngleMode angle;   /* unidad de ángulo al calcular */
};

/* nodos que cambian el estado de la calculadora: no se aceptan en una gráfica */
static int changes_state(const Node *n)
{
    if (!n) return 0;
    if (n->k == N_ASSIGN || n->k == N_SETINDEX || n->k == N_FUNCDEF || n->k == N_FUNC) return 1;
    if (n->k == N_CALL && !strcmp(n->name, "print")) return 1;
    if (changes_state(n->a) || changes_state(n->b)) return 1;
    for (int i = 0; i < n->nargs; i++) if (changes_state(n->args[i])) return 1;
    return 0;
}

static int is_expression(const Node *n)
{
    switch (n->k) {
    case N_NUM: case N_STR: case N_VAR: case N_UNARY: case N_BINARY: case N_CALL: case N_MATRIX: case N_INDEX: return 1;
    default: return 0;
    }
}

CalcFn *calc_fn_compile(Calc *c, const char *src, AngleMode angle, char *err, size_t errsz)
{
    (void)c;
    int incomplete;
    if (errsz) err[0] = '\0';
    Node *prog = parse_program(src, 10, 0, err, errsz, &incomplete);
    if (!prog) return NULL;
    if (prog->nargs != 1 || !is_expression(prog->args[0]) || changes_state(prog->args[0])) {
        if (errsz) snprintf(err, errsz, "%s", prog->nargs == 0 ? TR("escriba una expresión en x, p. ej. sin(x)")
                                                                : TR("se espera sólo una expresión en x, p. ej. 2*sin(x) + 1"));
        node_free(prog);
        return NULL;
    }
    CalcFn *f = malloc(sizeof *f);
    if (!f) { node_free(prog); if (errsz) snprintf(err, errsz, "%s", TR("memoria insuficiente")); return NULL; }
    f->prog = prog;
    f->expr = prog->args[0];
    f->angle = angle;
    return f;
}

int calc_fn_eval(Calc *c, CalcFn *f, cnum x, cnum *y)
{
    Frame fr;
    memset(&fr, 0, sizeof fr);
    if (!vars_set(&fr.vars, &fr.n, &fr.cap, "x", v_num(x))) return 0;
    AngleMode saved_angle = c->angle;
    long long saved_limit = c->step_limit;
    int saved_bits = c->word_bits;
    c->angle = f->angle;
    c->word_bits = 0;   /* la gráfica calcula siempre en decimal, aunque la calculadora esté en un modo entero */
    if (!c->step_limit || c->step_limit > 200000) c->step_limit = 200000;   /* una función recursiva no cuelga la gráfica */
    c->failed = 0;
    c->err[0] = '\0';
    c->depth = 0;
    c->steps = 0;
    c->cancel = 0;
    c->line = 0;
    c->cur_base = 10;
    c->cur_roman = 0;
    c->cur_cplx = 0;
    c->multiline = 0;
    c->frame = &fr;
    Value v = eval(c, f->expr);
    c->frame = NULL;
    c->angle = saved_angle;
    c->word_bits = saved_bits;
    c->step_limit = saved_limit;
    v_free(c->retval);
    c->retval = v_none();
    frame_free(&fr);
    int ok = !c->failed && v.k == V_NUM && isfinite(v.n);
    if (ok) *y = v.n;
    v_free(v);
    c->failed = 0;
    return ok;
}

void calc_fn_free(CalcFn *f)
{
    if (!f) return;
    node_free(f->prog);
    free(f);
}

/* ---------- complejos y matrices para la interfaz ---------- */

void calc_set_complex(Calc *c, int on) { c->cplx_mode = on != 0; }
int  calc_has_var(const Calc *c, const char *name) { return vars_find(c->vars, c->nvars, name) != NULL; }
int  calc_get_complex(const Calc *c) { return c->cplx_mode; }

/* API: tamaño de la matriz guardada en la variable name y, si data no es NULL, sus elementos por filas; 0 si no es una matriz */
int calc_get_matrix(const Calc *c, const char *name, int *rows, int *cols, cnum *data, int maxcells)
{
    Var *v = vars_find(c->vars, c->nvars, name);
    if (!v || v->val.k != V_MAT) return 0;
    const Mat *m = v->val.m;
    *rows = m->rows;
    *cols = m->cols;
    int n = m->rows * m->cols;
    if (data) for (int i = 0; i < n && i < maxcells; i++) data[i] = m->d[i];
    return 1;
}

/* API: llama a cb con el nombre de cada variable que guarda una matriz */
void calc_each_matrix(const Calc *c, calc_name_cb cb, void *ud)
{
    for (int i = 0; i < c->nvars; i++)
        if (c->vars[i].val.k == V_MAT) cb(c->vars[i].name, ud);
}
/* API: ejecuta un archivo de programa .ncp */
CalcStatus calc_run_file(Calc *c, const char *path, char *err, size_t errsz)
{
    char *src = calc_read_file(path, NULL);
    if (!src) { if (errsz) snprintf(err, errsz, TR("no se puede abrir %s"), path); return CALC_ERROR; }
    Value r;
    CalcStatus st = run(c, src, 10, 0, &r, err, errsz);   /* los archivos siempre en base 10 */
    free(src);
    if (st == CALC_ERROR) return st;
    v_free(r);
    return CALC_NOVALUE;
}

/* ---------- carpeta de datos y sesión ---------- */

void calc_set_data_dir(Calc *c, const char *dir)
{
    char *d = dir ? dupstr(dir) : NULL;
    if (dir && !d) return;
    char err[16];
    db_flush(c, err, sizeof err);   /* las tablas abiertas pertenecen a la carpeta anterior */
    db_close(c);
    free(c->data_dir);
    c->data_dir = d;
}

/* API: carpeta de datos actual */
const char *calc_get_data_dir(const Calc *c)
{
    return c->data_dir ? c->data_dir : "datos";
}

/* ruta del archivo de sesión (carpeta de datos/sesion.ncp) */
static void session_path(const Calc *c, char *buf, size_t sz)
{
    snprintf(buf, sz, "%s/sesion.ncp", calc_get_data_dir(c));
}

/* API: ejecuta sesion.ncp para recuperar variables y funciones guardadas; sin archivo no es un error */
CalcStatus calc_load_session(Calc *c, char *err, size_t errsz)
{
    char path[1024];
    session_path(c, path, sizeof path);
    FILE *f = calc_fopen(path, "rb");
    if (!f) return CALC_NOVALUE;   /* todavía no hay sesión guardada */
    fclose(f);
    CalcStatus st = calc_run_file(c, path, err, errsz);
    if (st == CALC_ERROR && errsz) {
        char tmp[1400];
        snprintf(tmp, sizeof tmp, TR("al cargar %s: %s"), path, err);
        snprintf(err, errsz, "%s", tmp);
    }
    return st;
}

/* escribe un texto entre comillas como en el lenguaje: \" \\ \n y \t escapados, sin \r */
static void write_string_literal(FILE *f, const Str *s)
{
    fputc('"', f);
    for (size_t i = 0; i < s->len; i++) {
        char ch = s->data[i];
        if (ch == '"' || ch == '\\') { fputc('\\', f); fputc(ch, f); }
        else if (ch == '\n') fputs("\\n", f);
        else if (ch == '\t') fputs("\\t", f);
        else if (ch != '\r') fputc(ch, f);
    }
    fputc('"', f);
}

/* número con los dígitos justos para leerse igual */
static void write_number(FILE *f, cnum v)
{
    char buf[64];
    snprintf(buf, sizeof buf, "%.15g", v);
    if (strtod(buf, NULL) != v) snprintf(buf, sizeof buf, "%.17g", v);
    fputs(buf, f);
}

/* API: guarda tablas, variables y funciones; sesion.ncp es un programa que las vuelve a crear */
int calc_save_session(Calc *c, char *err, size_t errsz)
{
    char path[1024];
    if (!db_flush(c, err, errsz)) return 0;
    calc_mkdir(calc_get_data_dir(c));
    session_path(c, path, sizeof path);
    return calc_save_session_to(c, path, 0, err, errsz);
}

/* API: escribe funciones y memoria (y, con with_stats, los datos de estadística) en path */
int calc_save_session_to(Calc *c, const char *path, int with_stats, char *err, size_t errsz)
{
    FILE *f = calc_fopen(path, "wb");
    if (!f) { if (errsz) snprintf(err, errsz, TR("no se pudo escribir %s"), path); return 0; }

    if (with_stats)
        fputs("# Datos de AmazingCalc: funciones, memoria (variables) y datos de estadística.\n"
              "# Archivo > Cargar datos los recupera. Se puede editar a mano.\n", f);
    else
        fputs("# Sesión de AmazingCalc: funciones y memoria (variables).\n"
              "# Se guarda al salir y se carga al iniciar. Se puede editar a mano.\n", f);
    if (c->nfns) fputs("\n# --- funciones ---\n", f);
    for (int i = 0; i < c->nfns; i++) {
        if (!c->fns[i].text) continue;
        fputs(c->fns[i].text, f);
        fputs(c->fns[i].is_expr ? "\n" : "\n\n", f);
    }
    if (c->nvars) fputs("\n# --- memoria ---\n", f);
    for (int i = 0; i < c->nvars; i++) {
        Value v = c->vars[i].val;
        if (v.k == V_NONE) continue;
        fprintf(f, "%s = ", c->vars[i].name);
        if (v.k == V_NUM) {
            write_number(f, v.n);
        } else if (v.k == V_CPLX) {   /* cplx(): se lee igual aunque no se esté en modo complejo */
            fputs("cplx(", f);
            write_number(f, v.n);
            fputs(", ", f);
            write_number(f, v.im);
            fputc(')', f);
        } else if (v.k == V_MAT) {
            fputc('[', f);
            for (int k = 0; k < v.m->rows * v.m->cols; k++) {
                if (k) fputs(k % v.m->cols ? ", " : "; ", f);
                write_number(f, v.m->d[k]);
            }
            fputc(']', f);
        } else {
            write_string_literal(f, v.s);
        }
        fputc('\n', f);
    }
    if (with_stats && c->nstat) {   /* clrdat() y dat(...) de a 10 valores por línea */
        fputs("\n# --- estadística ---\nclrdat()\n", f);
        for (int i = 0; i < c->nstat; i++) {
            fputs(i % 10 ? ", " : "dat(", f);
            write_number(f, c->stat[i]);
            if (i % 10 == 9 || i == c->nstat - 1) fputs(")\n", f);
        }
    }
    int ok = !ferror(f);
    if (fclose(f) != 0) ok = 0;
    if (!ok && errsz) snprintf(err, errsz, TR("error al escribir %s"), path);
    return ok;
}

/* API: olvida todas las variables, funciones y datos de estadística (antes de cargar datos) */
void calc_clear_user(Calc *c)
{
    for (int i = 0; i < c->nvars; i++) { free(c->vars[i].name); v_free(c->vars[i].val); }
    c->nvars = 0;
    for (int i = 0; i < c->nfns; i++) fn_clear(&c->fns[i]);
    c->nfns = 0;
    c->nstat = 0;
}

/* API: olvida una variable o función del usuario; 0 si no existe */
int calc_delete(Calc *c, const char *name)
{
    for (int i = 0; i < c->nvars; i++) {
        if (strcmp(c->vars[i].name, name) != 0) continue;
        free(c->vars[i].name);
        v_free(c->vars[i].val);
        memmove(&c->vars[i], &c->vars[i + 1], (size_t)(c->nvars - i - 1) * sizeof *c->vars);
        c->nvars--;
        return 1;
    }
    for (int i = 0; i < c->nfns; i++) {
        if (strcmp(c->fns[i].name, name) != 0) continue;
        fn_clear(&c->fns[i]);
        memmove(&c->fns[i], &c->fns[i + 1], (size_t)(c->nfns - i - 1) * sizeof *c->fns);
        c->nfns--;
        return 1;
    }
    return 0;
}

/* API: 1 si el texto es un bloque sin terminar (falta end): la consola pide más líneas */
int calc_needs_more(const char *src)
{
    char err[8];
    int incomplete = 0;
    Node *prog = parse_program(src, 10, 0, err, sizeof err, &incomplete);
    int more = prog ? 0 : incomplete;
    node_free(prog);
    return more;
}

/* ---------- lógica "como se introduce" y pila RPN ---------- */

void calc_set_as_entered(Calc *c, int on) { c->as_entered = on != 0; }
int  calc_get_as_entered(const Calc *c)   { return c->as_entered; }

int calc_rpn_depth(const Calc *c) { return c->nrpn; }

/* pone v arriba de la pila (se queda con la referencia); llena, se pierde el valor del fondo */
static void rpn_push(Calc *c, Value v)
{
    if (c->nrpn == CALC_RPN_MAX) {
        v_free(c->rpn[0]);
        memmove(c->rpn, c->rpn + 1, (size_t)(CALC_RPN_MAX - 1) * sizeof c->rpn[0]);
        c->nrpn--;
    }
    c->rpn[c->nrpn++] = v;
}

/* texto de un valor como lo muestra calc_eval_text */
static void rpn_text(const Calc *c, Value v, char *buf, size_t sz)
{
    if (v.k == V_NUM) {
        if (!calc_format(c, v.n, buf, sz)) format_decimal(c, v.n, buf, sz);
    } else {
        value_to_text(c, v, buf, sz, 1);
    }
}

int calc_rpn_get(const Calc *c, int level, char *buf, size_t sz)
{
    if (sz) buf[0] = '\0';
    if (level < 0 || level >= c->nrpn) return 0;
    rpn_text(c, c->rpn[c->nrpn - 1 - level], buf, sz);
    return 1;
}

int calc_rpn_last(const Calc *c, char *buf, size_t sz)
{
    if (sz) buf[0] = '\0';
    if (c->rpn_last.k == V_NONE) return 0;
    rpn_text(c, c->rpn_last, buf, sz);
    return 1;
}

/* Calcula expr con los niveles de la pila ligados a las variables locales x (arriba), y, z, t;
 * need = cuántos niveles hacen falta. Deja el resultado (comprobado y guardado en ans) en *out. */
static CalcStatus rpn_calc(Calc *c, const char *expr, int base, int need, Value *out, char *err, size_t errsz)
{
    static const char *const names[] = { "x", "y", "z", "t" };
    *out = v_none();
    if (need > c->nrpn) {
        if (errsz) snprintf(err, errsz, TR("faltan valores en la pila (hacen falta %d)"), need);
        return CALC_ERROR;
    }
    Frame f;
    memset(&f, 0, sizeof f);
    for (int i = 0; i < need && i < 4; i++)
        if (!vars_set(&f.vars, &f.n, &f.cap, names[i], c->rpn[c->nrpn - 1 - i])) {
            frame_free(&f);
            if (errsz) snprintf(err, errsz, "%s", TR("memoria insuficiente"));
            return CALC_ERROR;
        }
    Value r;
    CalcStatus st = run_frame(c, expr, base, need == 0, need ? &f : NULL, &r, err, errsz);
    frame_free(&f);
    if (st == CALC_ERROR) return st;
    if (r.k == V_NONE || r.k == V_STR) {
        v_free(r);
        if (errsz) snprintf(err, errsz, "%s", TR("el resultado no es un número"));
        return CALC_ERROR;
    }
    if (!finish_value(c, &r, err, errsz)) { v_free(r); return CALC_ERROR; }
    *out = r;
    return CALC_VALUE;
}

CalcStatus calc_rpn_push(Calc *c, const char *expr, char *err, size_t errsz)
{
    Value r;
    CalcStatus st = rpn_calc(c, expr, c->in_base, 0, &r, err, errsz);
    if (st == CALC_VALUE) rpn_push(c, r);
    return st;
}

CalcStatus calc_rpn_apply(Calc *c, const char *expr, int need, int pop, char *err, size_t errsz)
{
    if (pop > need) pop = need;
    Value r;
    CalcStatus st = rpn_calc(c, expr, 10, need, &r, err, errsz);
    if (st != CALC_VALUE) return st;
    if (pop > 0) {   /* último x: el x que se usó */
        v_free(c->rpn_last);
        c->rpn_last = v_copy(c->rpn[c->nrpn - 1]);
    }
    for (int i = 0; i < pop; i++) v_free(c->rpn[--c->nrpn]);
    rpn_push(c, r);
    return CALC_VALUE;
}

CalcStatus calc_rpn_store(Calc *c, const char *var, int add, char *err, size_t errsz)
{
    if (c->nrpn == 0) {
        if (errsz) snprintf(err, errsz, "%s", TR("la pila está vacía"));
        return CALC_ERROR;
    }
    Value v;
    CalcStatus st;
    if (add && vars_find(c->vars, c->nvars, var)) {
        char expr[CALC_NAME_MAX + 8];
        snprintf(expr, sizeof expr, "%s + x", var);
        st = rpn_calc(c, expr, 10, 1, &v, err, errsz);
        if (st != CALC_VALUE) return st;
    } else {
        v = v_copy(c->rpn[c->nrpn - 1]);
    }
    c->failed = 0;
    c->frame = NULL;
    int ok = assign(c, var, v);
    v_free(v);
    if (!ok) {
        if (errsz) snprintf(err, errsz, "%s", c->err);
        return CALC_ERROR;
    }
    return CALC_VALUE;
}

int calc_rpn_cmd(Calc *c, RpnCmd cmd)
{
    int n = c->nrpn;
    Value t;
    switch (cmd) {
    case RPN_DUP:
        if (n < 1) return 0;
        rpn_push(c, v_copy(c->rpn[n - 1]));
        return 1;
    case RPN_DROP:
        if (n < 1) return 0;
        v_free(c->rpn[--c->nrpn]);
        return 1;
    case RPN_SWAP:
        if (n < 2) return 0;
        t = c->rpn[n - 1]; c->rpn[n - 1] = c->rpn[n - 2]; c->rpn[n - 2] = t;
        return 1;
    case RPN_ROLL_DOWN:   /* x pasa al fondo y los demás suben */
        if (n < 2) return 0;
        t = c->rpn[n - 1];
        memmove(c->rpn + 1, c->rpn, (size_t)(n - 1) * sizeof c->rpn[0]);
        c->rpn[0] = t;
        return 1;
    case RPN_ROLL_UP:     /* el del fondo pasa a x */
        if (n < 2) return 0;
        t = c->rpn[0];
        memmove(c->rpn, c->rpn + 1, (size_t)(n - 1) * sizeof c->rpn[0]);
        c->rpn[n - 1] = t;
        return 1;
    case RPN_CLEAR_X:
        if (n < 1) return 0;
        v_free(c->rpn[n - 1]);
        c->rpn[n - 1] = v_num(0);
        return 1;
    case RPN_CLEAR:
        for (int i = 0; i < n; i++) v_free(c->rpn[i]);
        c->nrpn = 0;
        return 1;
    case RPN_LASTX:
        if (c->rpn_last.k == V_NONE) return 0;
        rpn_push(c, v_copy(c->rpn_last));
        return 1;
    }
    return 0;
}