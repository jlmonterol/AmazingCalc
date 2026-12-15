/* parser.c — analizador sintáctico descendente recursivo.
 *
 * Sentencias (separadas por salto de línea o ';'):
 *   if cond [then] ... {elif cond [then] ...} [else ...] end
 *   while cond [do] ... end
 *   for i = a to b [step s] [do] ... end
 *   func nombre(a, b) ... end
 *   return [expr]     break     continue     global x, y
 *   nombre = expr     f(x) = expr     expr
 *
 * Prioridad de operadores (de menor a mayor):
 *   =                 asignación / definición de función (derecha)
 *   || or   && and
 *   |   &             bits
 *   ==  !=  <>  <  <=  >  >=
 *   <<  >>
 *   +  -
 *   *  /  %   y multiplicación implícita (2pi, 3(4+1))
 *   -  +  ! not  ~    unarios
 *   ^  **             potencia (derecha):  -2^2 = -4,  2^-1 = 0.5
 *   !  %              factorial y porcentaje (postfijos)
 *
 * Con PARSE_FLAT (lógica "como se introduce" de las calculadoras sencillas) + - * / % y ^ tienen
 * todos la misma prioridad y se calculan de izquierda a derecha: 1 + 2*3 = 9, 2 + 3^2 = 25.
 * Los paréntesis siguen agrupando y la multiplicación implícita (2pi) sigue siendo un solo
 * término; los demás operadores (comparaciones, and, or, bits) conservan su prioridad.
 *
 * Porcentaje: % es el módulo si le sigue un operando (7 % 3); si no (fin, operador, paréntesis
 * de cierre), es un porcentaje, como en las calculadoras de bolsillo:
 *   x%  = x/100     a * x% = a·x/100     a / x% = 100·a/x (qué porcentaje de x es a)
 *   a + x% = a·(1 + x/100)  (recargo)    a - x% = a·(1 - x/100)  (descuento)
 */
#include "internal.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    Lexer  L;
    char  *err;
    size_t errsz;
    int    failed;
    int    incomplete;
    int    flat;           /* PARSE_FLAT: aritmética sin prioridad, de izquierda a derecha */
} Parser;

static Node *parse_expr(Parser *P);
static Node *parse_unary(Parser *P);
static Node *parse_block(Parser *P, const char *const *terms);

/* ---------- utilidades ---------- */

static void perr(Parser *P, const char *msg)
{
    if (P->failed) return;
    P->failed = 1;
    if (P->L.cur.k == T_ERROR) {
        snprintf(P->err, P->errsz, "%s", P->L.err);
        return;
    }
    if (P->L.cur.k == T_EOF && P->L.depth > 0) P->incomplete = 1;   /* paréntesis sin cerrar */
    snprintf(P->err, P->errsz, TR("%s (línea %d, columna %d)"), msg, P->L.cur.line, P->L.cur.col);
}

/* copia un texto en memoria nueva (strdup no es estándar en C11) */
static char *dupstr(const char *s)
{
    size_t len = strlen(s) + 1;
    char *d = malloc(len);
    if (d) memcpy(d, s, len);
    return d;
}

/* crea un nodo vacío del tipo k en la línea actual; error "memoria insuficiente" si falla */
static Node *node_new(Parser *P, NodeKind k)
{
    Node *n = calloc(1, sizeof *n);
    if (!n) { perr(P, TR("memoria insuficiente")); return NULL; }
    n->k = k;
    n->line = P->L.cur.line;
    return n;
}

/* libera un nodo y todo el árbol que cuelga de él */
void node_free(Node *n)
{
    if (!n) return;
    node_free(n->a);
    node_free(n->b);
    for (int i = 0; i < n->nargs; i++) node_free(n->args[i]);
    free(n->args);
    free(n->name);
    free(n->text);
    if (n->str && --n->str->rc == 0) free(n->str);
    free(n);
}

/* copia completa de un árbol (para guardar el cuerpo de una función) */
Node *node_clone(const Node *n)
{
    if (!n) return NULL;
    Node *m = calloc(1, sizeof *m);
    if (!m) return NULL;
    *m = *n;
    m->name = NULL; m->text = NULL; m->a = m->b = NULL; m->args = NULL; m->nargs = m->cap = 0;
    if (m->str) m->str->rc++;
    int ok = 1;
    if (n->name && !(m->name = dupstr(n->name))) ok = 0;
    if (ok && n->text && !(m->text = dupstr(n->text))) ok = 0;
    if (ok && n->a && !(m->a = node_clone(n->a))) ok = 0;
    if (ok && n->b && !(m->b = node_clone(n->b))) ok = 0;
    if (ok && n->nargs) {
        m->args = calloc((size_t)n->nargs, sizeof *m->args);
        if (!m->args) ok = 0;
        else m->cap = n->nargs;
        for (int i = 0; ok && i < n->nargs; i++) {
            /* en N_FOR el paso puede ser NULL */
            if (n->args[i] && !(m->args[i] = node_clone(n->args[i]))) ok = 0;
            m->nargs = i + 1;
        }
    }
    if (!ok) { node_free(m); return NULL; }
    return m;
}

/* agrega un hijo a args; en caso de error libera child y devuelve 0 */
static int push(Parser *P, Node *n, Node *child)
{
    if (n->nargs == n->cap) {
        int cap = n->cap ? n->cap * 2 : 4;
        Node **na = realloc(n->args, (size_t)cap * sizeof *na);
        if (!na) { node_free(child); perr(P, TR("memoria insuficiente")); return 0; }
        n->args = na;
        n->cap = cap;
    }
    n->args[n->nargs++] = child;
    return 1;
}

/* nodo de operación unaria op(a); libera a si falla */
static Node *mk_unary(Parser *P, Op op, Node *a)
{
    if (!a) return NULL;
    Node *n = node_new(P, N_UNARY);
    if (!n) { node_free(a); return NULL; }
    n->op = op;
    n->a = a;
    n->line = a->line;
    return n;
}

/* nodo de operación binaria a op b; libera a y b si falla */
static Node *mk_binary(Parser *P, Op op, Node *a, Node *b)
{
    if (!a || !b) { node_free(a); node_free(b); return NULL; }
    Node *n = node_new(P, N_BINARY);
    if (!n) { node_free(a); node_free(b); return NULL; }
    n->op = op;
    n->a = a;
    n->b = b;
    n->line = a->line;
    return n;
}

/* 1 si el elemento actual es el operador op */
static int is_op(Parser *P, Op op)
{
    return P->L.cur.k == T_OP && P->L.cur.op == op;
}

/* 1 si el elemento actual es la palabra kw */
static int is_kw(Parser *P, const char *kw)
{
    return P->L.cur.k == T_IDENT && strcmp(P->L.cur.text, kw) == 0;
}

/* si el elemento actual es la palabra kw la consume y devuelve 1 */
static int accept_kw(Parser *P, const char *kw)
{
    if (!is_kw(P, kw)) return 0;
    lex_next(&P->L);
    return 1;
}

/* exige la palabra kw (error "se esperaba 'kw'" si no está) */
static int expect_kw(Parser *P, const char *kw)
{
    if (accept_kw(P, kw)) return 1;
    char msg[64];
    snprintf(msg, sizeof msg, TR("se esperaba '%s'"), kw);
    perr(P, msg);
    return 0;
}

/* 1 si el elemento actual separa instrucciones (fin de línea o ;) */
static int at_sep(Parser *P)
{
    TokKind k = P->L.cur.k;
    return k == T_NEWLINE || k == T_SEMI;
}

/* salta los separadores de instrucciones seguidos */
static void skip_seps(Parser *P)
{
    while (at_sep(P)) lex_next(&P->L);
}

/* ---------- expresiones ---------- */

static Node *parse_call_args(Parser *P, Node *n)
{
    lex_next(&P->L);   /* '(' */
    if (P->L.cur.k != T_RPAREN) {
        for (;;) {
            if (n->nargs >= CALC_MAX_ARGS) { perr(P, TR("demasiados argumentos")); node_free(n); return NULL; }
            Node *arg = parse_expr(P);
            if (!arg || !push(P, n, arg)) { node_free(n); return NULL; }
            if (P->L.cur.k == T_COMMA) { lex_next(&P->L); continue; }
            break;
        }
    }
    if (P->L.cur.k != T_RPAREN) { perr(P, TR("falta ')'")); node_free(n); return NULL; }
    lex_next(&P->L);
    return n;
}

/* llamada name(args...) creada por el parser: 30° es dms(30), 3i es cplx(0, 3) */
static Node *synth_call(Parser *P, const char *name, Node *a0, Node *a1)
{
    Node *call = node_new(P, N_CALL);
    if (!call) { node_free(a0); node_free(a1); return NULL; }
    call->name = dupstr(name);
    if (!call->name) { node_free(call); node_free(a0); node_free(a1); perr(P, TR("memoria insuficiente")); return NULL; }
    if (!push(P, call, a0)) { node_free(call); node_free(a1); return NULL; }
    if (a1 && !push(P, call, a1)) { node_free(call); return NULL; }
    return call;
}

/* nodo con el número v */
static Node *num_node(Parser *P, cnum v)
{
    Node *n = node_new(P, N_NUM);
    if (n) n->num = v;
    return n;
}

/* [1, 2; 3, 4]: filas separadas por ';', elementos por ',' */
static Node *parse_matrix(Parser *P)
{
    Node *m = node_new(P, N_MATRIX);
    if (!m) return NULL;
    lex_next(&P->L);   /* '[' */
    if (P->L.cur.k == T_RBRACK) { perr(P, TR("matriz vacía")); node_free(m); return NULL; }
    int cols = -1, cur = 0;
    for (;;) {
        Node *e = parse_expr(P);
        if (!e || !push(P, m, e)) { node_free(m); return NULL; }
        cur++;
        TokKind k = P->L.cur.k;
        if (k == T_COMMA) { lex_next(&P->L); continue; }
        if (k == T_SEMI || k == T_RBRACK) {
            if (cols < 0) cols = cur;
            else if (cur != cols) { perr(P, TR("todas las filas de la matriz deben tener los mismos elementos")); node_free(m); return NULL; }
            cur = 0;
            lex_next(&P->L);
            if (k == T_RBRACK) break;
            continue;
        }
        perr(P, TR("falta ']'"));
        node_free(m);
        return NULL;
    }
    m->num = cols;
    return m;
}

/* primario: número, "texto", variable, llamada f(a, b), ( expr ), [matriz] */
static Node *parse_primary(Parser *P)
{
    Token *t = &P->L.cur;
    if (t->k == T_NUM) {
        cnum v = t->num;
        int deg = t->deg, imag = t->imag;
        lex_next(&P->L);
        Node *n = num_node(P, v);
        if (!n) return NULL;
        if (deg) return synth_call(P, "dms", n, NULL);   /* grados -> unidad de ángulo vigente al evaluar */
        if (imag) return synth_call(P, "cplx", num_node(P, 0), n);
        return n;
    }
    if (t->k == T_LBRACK) return parse_matrix(P);
    if (t->k == T_STR) {
        Node *n = node_new(P, N_STR);
        if (!n) return NULL;
        n->str = str_new(P->L.sbuf, P->L.slen);
        if (!n->str) { node_free(n); perr(P, TR("memoria insuficiente")); return NULL; }
        lex_next(&P->L);
        return n;
    }
    if (t->k == T_IDENT) {
        char name[CALC_NAME_MAX];
        memcpy(name, t->text, sizeof name);
        int kw = is_keyword(name);
        Node *n = node_new(P, N_VAR);
        if (!n) return NULL;
        lex_next(&P->L);
        if (kw && !(strcmp(name, "if") == 0 && P->L.cur.k == T_LPAREN)) {
            /* 'if(c, a, b)' es la única palabra clave válida dentro de una expresión */
            char msg[96];
            snprintf(msg, sizeof msg, TR("palabra reservada '%s' fuera de lugar"), name);
            node_free(n);
            perr(P, msg);
            return NULL;
        }
        n->name = dupstr(name);
        if (!n->name) { node_free(n); perr(P, TR("memoria insuficiente")); return NULL; }
        if (P->L.cur.k == T_LPAREN) {
            n->k = N_CALL;
            return parse_call_args(P, n);
        }
        return n;
    }
    if (t->k == T_LPAREN) {
        lex_next(&P->L);
        Node *n = parse_expr(P);
        if (!n) return NULL;
        if (P->L.cur.k != T_RPAREN) { perr(P, TR("falta ')'")); node_free(n); return NULL; }
        lex_next(&P->L);
        return n;
    }
    if (t->k == T_EOF) perr(P, TR("expresión incompleta"));
    else perr(P, TR("se esperaba un número, un nombre o '('"));
    return NULL;
}

/* 1 si el % actual es un porcentaje y no el módulo: después no viene un operando (número,
 * nombre, paréntesis o corchete de apertura, texto); "12% - 3" es porcentaje y luego resta */
static int percent_follows(Parser *P)
{
    const char *s = P->L.src + P->L.cur.pos + 1;
    while (*s == ' ' || *s == '\t') s++;
    unsigned char ch = (unsigned char)*s;
    if ((ch >= '0' && ch <= '9') || ch == '.' || ch == '(' || ch == '[' || ch == '"' || ch == '~' || ch == '_') return 0;
    if ((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || ch >= 0x80) return 0;   /* nombre (también π) */
    return 1;
}

/* valor primario seguido de índices: A[i], A[i, j] */
static Node *parse_postfix(Parser *P)
{
    Node *n = parse_primary(P);
    while (n && P->L.cur.k == T_LBRACK) {   /* A[i], A[i, j] */
        Node *ix = node_new(P, N_INDEX);
        if (!ix) { node_free(n); return NULL; }
        ix->a = n;
        n = ix;
        lex_next(&P->L);
        for (;;) {
            Node *e = parse_expr(P);
            if (!e || !push(P, ix, e)) { node_free(ix); return NULL; }
            if (P->L.cur.k == T_COMMA && ix->nargs < 2) { lex_next(&P->L); continue; }
            break;
        }
        if (P->L.cur.k != T_RBRACK) { perr(P, TR("falta ']' (se usan uno o dos índices: A[i] o A[i, j])")); node_free(ix); return NULL; }
        lex_next(&P->L);
    }
    for (;;) {
        if (n && is_op(P, OP_NOT) && P->L.src[P->L.cur.pos] == '!') {   /* 5! = factorial */
            lex_next(&P->L);
            n = mk_unary(P, OP_FACT, n);
        } else if (n && is_op(P, OP_MOD) && percent_follows(P)) {        /* 12% = 0.12 */
            lex_next(&P->L);
            Node *hundred = node_new(P, N_NUM);
            if (hundred) hundred->num = 100;
            n = mk_binary(P, OP_DIV, n, hundred);
            if (n) n->pct = 1;
        } else {
            break;
        }
    }
    return n;
}

/* potencia a^b (asociativa por la derecha: 2^3^2 = 2^9) */
static Node *parse_power(Parser *P)
{
    Node *base = parse_postfix(P);
    if (base && !P->flat && is_op(P, OP_POW)) {
        lex_next(&P->L);
        Node *exp = parse_unary(P);    /* permite 2^-1 y es asociativa por la derecha */
        return mk_binary(P, OP_POW, base, exp);
    }
    return base;
}

/* operadores de un solo operando: -x, +x, not x, ~x */
static Node *parse_unary(Parser *P)
{
    if (P->L.cur.k == T_OP) {
        Op op = P->L.cur.op;
        Op u = op == OP_SUB ? OP_NEG : op == OP_ADD ? OP_POS :
               op == OP_NOT ? OP_NOT : op == OP_BNOT ? OP_BNOT : OP_NONE;
        if (u != OP_NONE) {
            lex_next(&P->L);
            return mk_unary(P, u, parse_unary(P));
        }
    }
    return parse_power(P);
}

/* multiplicación, división, módulo y multiplicación implícita (2pi, 3(x+1)) */
static Node *parse_mul(Parser *P)
{
    Node *n = parse_unary(P);
    while (n) {
        if (is_op(P, OP_MUL) || is_op(P, OP_DIV) || is_op(P, OP_MOD)) {
            Op op = P->L.cur.op;
            lex_next(&P->L);
            n = mk_binary(P, op, n, parse_unary(P));
        } else if ((P->L.cur.k == T_IDENT && !is_keyword(P->L.cur.text)) || P->L.cur.k == T_LPAREN) {
            /* multiplicación implícita: 2pi, 3(1+2), (1+2)(3+4) */
            n = mk_binary(P, OP_MUL, n, parse_power(P));
        } else if (P->L.cur.k == T_NUM || P->L.cur.k == T_STR) {
            perr(P, TR("falta un operador"));
            node_free(n);
            return NULL;
        } else {
            break;
        }
    }
    return n;
}

typedef struct { Op ops[6]; } OpSet;

/* niveles binarios genéricos, de menor (0) a mayor prioridad */
static const OpSet LEVELS[] = {
    {{ OP_OR }},
    {{ OP_AND }},
    {{ OP_BOR }},
    {{ OP_BAND }},
    {{ OP_EQ, OP_NE, OP_LT, OP_LE, OP_GT, OP_GE }},
    {{ OP_SHL, OP_SHR }},
    {{ OP_ADD, OP_SUB }},
};
#define NLEVELS ((int)(sizeof LEVELS / sizeof LEVELS[0]))

/* 1 si el operador op pertenece al nivel de precedencia level */
static int level_has(int level, Op op)
{
    for (int i = 0; i < 6; i++)
        if (LEVELS[level].ops[i] == op && op != OP_NONE) return 1;
    return 0;
}

/* a + x% = a·(1 + x/100) y a - x% = a·(1 - x/100): a se calcula una sola vez */
static Node *percent_node(Parser *P, Op op, Node *a, Node *pct)
{
    Node *one = node_new(P, N_NUM);
    if (one) one->num = 1;
    return mk_binary(P, OP_MUL, a, mk_binary(P, op, one, pct));
}

/* "como se introduce": un término es un número con signo, potencia o no, y las
 * multiplicaciones implícitas que lo siguen (2pi, 3(4+1)) */
static Node *parse_flat_term(Parser *P)
{
    Node *n = parse_unary(P);
    while (n && ((P->L.cur.k == T_IDENT && !is_keyword(P->L.cur.text)) || P->L.cur.k == T_LPAREN))
        n = mk_binary(P, OP_MUL, n, parse_power(P));
    if (n && (P->L.cur.k == T_NUM || P->L.cur.k == T_STR)) {
        perr(P, TR("falta un operador"));
        node_free(n);
        return NULL;
    }
    return n;
}

/* "como se introduce": + - * / % ^ de izquierda a derecha, sin prioridad */
static Node *parse_flat(Parser *P)
{
    Node *n = parse_flat_term(P);
    while (n && P->L.cur.k == T_OP) {
        Op op = P->L.cur.op;
        if (op != OP_ADD && op != OP_SUB && op != OP_MUL && op != OP_DIV && op != OP_MOD && op != OP_POW) break;
        lex_next(&P->L);
        Node *rhs = parse_flat_term(P);
        if ((op == OP_ADD || op == OP_SUB) && rhs && rhs->k == N_BINARY && rhs->pct) n = percent_node(P, op, n, rhs);
        else n = mk_binary(P, op, n, rhs);
    }
    return n;
}

/* operadores binarios del nivel level y siguientes (de menor a mayor precedencia) */
static Node *parse_level(Parser *P, int level)
{
    if (P->flat && level == NLEVELS - 1) return parse_flat(P);   /* el nivel de + - */
    Node *n = level + 1 < NLEVELS ? parse_level(P, level + 1) : parse_mul(P);
    while (n && P->L.cur.k == T_OP && level_has(level, P->L.cur.op)) {
        Op op = P->L.cur.op;
        lex_next(&P->L);
        Node *rhs = level + 1 < NLEVELS ? parse_level(P, level + 1) : parse_mul(P);
        if ((op == OP_ADD || op == OP_SUB) && rhs && rhs->k == N_BINARY && rhs->pct) {
            n = percent_node(P, op, n, rhs);
            continue;
        }
        n = mk_binary(P, op, n, rhs);
    }
    return n;
}

/* comprueba que los parámetros de una definición f(x, y) = ... sean nombres */
static int check_params(Parser *P, Node *def)
{
    for (int i = 0; i < def->nargs; i++) {
        if (def->args[i]->k != N_VAR) {
            perr(P, TR("los parámetros de una función deben ser nombres"));
            return 0;
        }
        for (int j = 0; j < i; j++)
            if (strcmp(def->args[j]->name, def->args[i]->name) == 0) {
                perr(P, TR("parámetro repetido"));
                return 0;
            }
    }
    return 1;
}

/* asignación:  x = expr   |   f(a, b) = expr */
static Node *parse_expr(Parser *P)
{
    Node *lhs = parse_level(P, 0);
    if (!lhs || !is_op(P, OP_ASSIGN)) return lhs;
    lex_next(&P->L);

    if (lhs->k == N_VAR) {
        Node *rhs = parse_expr(P);
        if (!rhs) { node_free(lhs); return NULL; }
        lhs->k = N_ASSIGN;
        lhs->a = rhs;
        return lhs;
    }
    if (lhs->k == N_INDEX && lhs->a->k == N_VAR) {   /* A[i, j] = v */
        Node *rhs = parse_expr(P);
        if (!rhs) { node_free(lhs); return NULL; }
        lhs->k = N_SETINDEX;
        lhs->name = lhs->a->name;
        lhs->a->name = NULL;
        node_free(lhs->a);
        lhs->a = rhs;
        return lhs;
    }
    if (lhs->k == N_CALL) {
        if (!check_params(P, lhs)) { node_free(lhs); return NULL; }
        Node *body = parse_expr(P);
        if (!body) { node_free(lhs); return NULL; }
        lhs->k = N_FUNCDEF;
        lhs->b = body;
        return lhs;
    }
    perr(P, TR("sólo se puede asignar a una variable, a un elemento de matriz o definir una función"));
    node_free(lhs);
    return NULL;
}

/* ---------- sentencias ---------- */

static const char *const TERM_END[]  = { "end", NULL };
static const char *const TERM_IF[]   = { "end", "elif", "else", NULL };

/* 1 si el elemento actual es una de las palabras que terminan el bloque (end, else...) */
static int at_term(Parser *P, const char *const *terms)
{
    if (!terms) return 0;
    for (int i = 0; terms[i]; i++)
        if (is_kw(P, terms[i])) return 1;
    return 0;
}

/* nombre de variable (no palabra reservada) */
static int expect_name(Parser *P, char *out, const char *what)
{
    if (P->L.cur.k != T_IDENT || is_keyword(P->L.cur.text)) {
        char msg[96];
        snprintf(msg, sizeof msg, TR("se esperaba %s"), what);
        perr(P, msg);
        return 0;
    }
    memcpy(out, P->L.cur.text, CALC_NAME_MAX);
    lex_next(&P->L);
    return 1;
}

/* 'if' al inicio de sentencia: ¿es el if(c, a, b) de expresión?
 * Lo es si va seguido de '(' y el paréntesis contiene una coma en su primer nivel. */
static int if_is_expression(Parser *P)
{
    const char *s = P->L.src;
    size_t p = P->L.cur.pos + 2;
    while (s[p] == ' ' || s[p] == '\t') p++;
    if (s[p] != '(') return 0;
    int depth = 0, in_str = 0;
    for (; s[p]; p++) {
        char ch = s[p];
        if (in_str) {
            if (ch == '\\' && s[p + 1]) p++;
            else if (ch == '"') in_str = 0;
            continue;
        }
        if (ch == '"') in_str = 1;
        else if (ch == '(') depth++;
        else if (ch == ')') { if (--depth == 0) return 0; }
        else if (ch == ',' && depth == 1) return 1;
    }
    return 0;
}

/* if cond ... elif cond ... else ... end */
static Node *parse_if(Parser *P)
{
    Node *n = node_new(P, N_IF);
    if (!n) return NULL;
    lex_next(&P->L);   /* if */
    for (;;) {
        Node *cond = parse_expr(P);
        if (!cond || !push(P, n, cond)) { node_free(n); return NULL; }
        accept_kw(P, "then");
        Node *body = parse_block(P, TERM_IF);
        if (!body || !push(P, n, body)) { node_free(n); return NULL; }
        if (accept_kw(P, "elif")) continue;
        if (accept_kw(P, "else")) {
            Node *eb = parse_block(P, TERM_END);
            if (!eb || !push(P, n, eb)) { node_free(n); return NULL; }
        }
        break;
    }
    if (!expect_kw(P, "end")) { node_free(n); return NULL; }
    return n;
}

/* while cond ... end */
static Node *parse_while(Parser *P)
{
    Node *n = node_new(P, N_WHILE);
    if (!n) return NULL;
    lex_next(&P->L);
    if (!(n->a = parse_expr(P))) { node_free(n); return NULL; }
    accept_kw(P, "do");
    if (!(n->b = parse_block(P, TERM_END)) || !expect_kw(P, "end")) { node_free(n); return NULL; }
    return n;
}

/* for i = a to b [step s] ... end */
static Node *parse_for(Parser *P)
{
    char name[CALC_NAME_MAX];
    Node *n = node_new(P, N_FOR);
    if (!n) return NULL;
    lex_next(&P->L);
    if (!expect_name(P, name, TR("el nombre de la variable del 'for'"))) { node_free(n); return NULL; }
    if (!(n->name = dupstr(name))) { node_free(n); perr(P, TR("memoria insuficiente")); return NULL; }
    if (!is_op(P, OP_ASSIGN)) { perr(P, TR("se esperaba '='")); node_free(n); return NULL; }
    lex_next(&P->L);
    Node *from = parse_level(P, 0);
    if (!from || !push(P, n, from)) { node_free(n); return NULL; }
    if (!expect_kw(P, "to")) { node_free(n); return NULL; }
    Node *to = parse_level(P, 0);
    if (!to || !push(P, n, to)) { node_free(n); return NULL; }
    Node *step = NULL;
    if (accept_kw(P, "step") && !(step = parse_level(P, 0))) { node_free(n); return NULL; }
    if (!push(P, n, step)) { node_free(n); return NULL; }
    accept_kw(P, "do");
    if (!(n->b = parse_block(P, TERM_END)) || !expect_kw(P, "end")) { node_free(n); return NULL; }
    return n;
}

/* func nombre(params) ... end */
static Node *parse_func(Parser *P)
{
    char name[CALC_NAME_MAX];
    Node *n = node_new(P, N_FUNC);
    if (!n) return NULL;
    lex_next(&P->L);
    if (!expect_name(P, name, TR("el nombre de la función"))) { node_free(n); return NULL; }
    if (!(n->name = dupstr(name))) { node_free(n); perr(P, TR("memoria insuficiente")); return NULL; }
    if (P->L.cur.k != T_LPAREN) { perr(P, TR("se esperaba '(' después del nombre de la función")); node_free(n); return NULL; }
    lex_next(&P->L);
    if (P->L.cur.k != T_RPAREN) {
        for (;;) {
            char pname[CALC_NAME_MAX];
            if (!expect_name(P, pname, TR("el nombre de un parámetro"))) { node_free(n); return NULL; }
            Node *p = node_new(P, N_VAR);
            if (!p) { node_free(n); return NULL; }
            if (!(p->name = dupstr(pname))) { node_free(p); node_free(n); perr(P, TR("memoria insuficiente")); return NULL; }
            if (!push(P, n, p)) { node_free(n); return NULL; }
            if (P->L.cur.k == T_COMMA) { lex_next(&P->L); continue; }
            break;
        }
    }
    if (P->L.cur.k != T_RPAREN) { perr(P, TR("falta ')'")); node_free(n); return NULL; }
    lex_next(&P->L);
    if (!check_params(P, n)) { node_free(n); return NULL; }
    if (!(n->b = parse_block(P, TERM_END)) || !expect_kw(P, "end")) { node_free(n); return NULL; }
    return n;
}

/* una instrucción: if, while, for, func, return, break, continue o una expresión */
static Node *parse_stmt(Parser *P)
{
    if (is_kw(P, "if") && !if_is_expression(P)) return parse_if(P);
    if (is_kw(P, "while")) return parse_while(P);
    if (is_kw(P, "for"))   return parse_for(P);
    if (is_kw(P, "func"))  return parse_func(P);
    if (is_kw(P, "break") || is_kw(P, "continue")) {
        Node *n = node_new(P, is_kw(P, "break") ? N_BREAK : N_CONTINUE);
        if (n) lex_next(&P->L);
        return n;
    }
    if (is_kw(P, "return")) {
        Node *n = node_new(P, N_RETURN);
        if (!n) return NULL;
        lex_next(&P->L);
        if (!at_sep(P) && P->L.cur.k != T_EOF && !at_term(P, TERM_IF)) {
            if (!(n->a = parse_expr(P))) { node_free(n); return NULL; }
        }
        return n;
    }
    if (is_kw(P, "global")) {
        Node *n = node_new(P, N_GLOBAL);
        if (!n) return NULL;
        lex_next(&P->L);
        for (;;) {
            char name[CALC_NAME_MAX];
            if (!expect_name(P, name, TR("un nombre de variable"))) { node_free(n); return NULL; }
            Node *v = node_new(P, N_VAR);
            if (!v) { node_free(n); return NULL; }
            if (!(v->name = dupstr(name))) { node_free(v); node_free(n); perr(P, TR("memoria insuficiente")); return NULL; }
            if (!push(P, n, v)) { node_free(n); return NULL; }
            if (P->L.cur.k == T_COMMA) { lex_next(&P->L); continue; }
            break;
        }
        return n;
    }
    if (is_kw(P, "end") || is_kw(P, "elif") || is_kw(P, "else")) {
        char msg[96];
        snprintf(msg, sizeof msg, TR("'%s' sin un bloque abierto"), P->L.cur.text);
        perr(P, msg);
        return NULL;
    }
    if (is_kw(P, "then") || is_kw(P, "do") || is_kw(P, "to") || is_kw(P, "step")) {
        char msg[96];
        snprintf(msg, sizeof msg, TR("'%s' fuera de lugar"), P->L.cur.text);
        perr(P, msg);
        return NULL;
    }
    return parse_expr(P);
}

/* guarda el texto fuente de una definición de función (desde start hasta el token actual) */
static int keep_text(Parser *P, Node *s, size_t start)
{
    size_t end = P->L.cur.k == T_EOF ? strlen(P->L.src) : P->L.cur.pos;
    while (end > start && (P->L.src[end - 1] == ' ' || P->L.src[end - 1] == '\t' ||
                           P->L.src[end - 1] == '\r' || P->L.src[end - 1] == '\n')) end--;
    s->text = malloc(end - start + 1);
    if (!s->text) { perr(P, TR("memoria insuficiente")); return 0; }
    memcpy(s->text, P->L.src + start, end - start);
    s->text[end - start] = '\0';
    return 1;
}

/* Sentencias hasta EOF (terms == NULL) o hasta una palabra de cierre de terms. */
static Node *parse_block(Parser *P, const char *const *terms)
{
    Node *blk = node_new(P, N_BLOCK);
    if (!blk) return NULL;
    skip_seps(P);
    while (!at_term(P, terms)) {
        if (P->L.cur.k == T_EOF) {
            if (!terms) break;
            perr(P, TR("falta 'end' para cerrar el bloque"));
            P->incomplete = 1;
            node_free(blk);
            return NULL;
        }
        if (P->L.cur.k == T_ERROR) { perr(P, ""); node_free(blk); return NULL; }
        size_t start = P->L.cur.pos;
        Node *s = parse_stmt(P);
        if (s && (s->k == N_FUNC || s->k == N_FUNCDEF) && !keep_text(P, s, start)) { node_free(s); s = NULL; }
        if (!s || !push(P, blk, s)) { node_free(blk); return NULL; }
        if (at_sep(P)) { skip_seps(P); continue; }
        if (P->L.cur.k == T_EOF || at_term(P, terms)) continue;
        if (P->L.cur.k == T_RPAREN) perr(P, TR("sobra ')'"));
        else perr(P, TR("se esperaba un operador o fin de línea"));
        node_free(blk);
        return NULL;
    }
    return blk;
}

/* analiza un programa completo y devuelve su árbol; NULL con el mensaje en err si hay un error. *incomplete = 1 si sólo falta texto (bloque sin end) */
Node *parse_program(const char *src, int base, int flags, char *err, size_t errsz, int *incomplete)
{
    Parser P;
    memset(&P, 0, sizeof P);
    P.err = err;
    P.errsz = errsz;
    if (errsz) err[0] = '\0';
    P.flat = (flags & PARSE_FLAT) != 0;
    lex_init(&P.L, src, base, (flags & PARSE_IMAG) != 0);
    Node *prog = parse_block(&P, NULL);
    if (prog && P.L.cur.k != T_EOF) {   /* p. ej. 'end' sobrante */
        parse_stmt(&P);
        if (!P.failed) perr(&P, TR("texto sobrante"));
        node_free(prog);
        prog = NULL;
    }
    if (incomplete) *incomplete = P.incomplete;
    lex_done(&P.L);
    return prog;
}
