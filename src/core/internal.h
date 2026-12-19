/* internal.h — estructuras internas del motor (no forman parte de la API). */
#ifndef CALC_INTERNAL_H
#define CALC_INTERNAL_H

#include "calc.h"

/* TR("texto en español"): el mensaje en el idioma elegido (ver lang.c) */
#define TR(s) calc_tr(s)

#include <stdio.h>
#include <stdlib.h>

#define CALC_NAME_MAX   64
#define CALC_MAX_DEPTH  200   /* límite de recursión de funciones de usuario */
#define CALC_MAX_ARGS   64    /* argumentos como máximo en una llamada a función */
#define CALC_RPN_MAX    32    /* niveles de la pila RPN (al llenarse se pierde el del fondo) */

/* ---------- Valores: número, texto o nada ---------- */

typedef struct Str {
    int    rc;        /* contador de referencias */
    size_t len;       /* bytes del texto (sin el '\0' final) */
    char   data[];    /* terminado en '\0' */
} Str;

/* tipo de un valor: nada (instrucción sin resultado), número real, texto, complejo o matriz */
typedef enum { V_NONE, V_NUM, V_STR, V_CPLX, V_MAT } VKind;

/* Matriz de números reales, por filas; compartida por cuenta de referencias
 * (quien la modifica con rc > 1 debe copiarla antes: mat_unshare). */
typedef struct {
    int  rc;          /* contador de referencias */
    int  rows, cols;  /* filas y columnas (1 a MAT_MAX_DIM) */
    cnum d[];         /* rows*cols elementos: d[i*cols + j] es el de la fila i, columna j */
} Mat;

/* un valor del lenguaje; sólo tienen sentido los campos de su tipo k. Los textos y las
 * matrices se comparten: v_copy suma una referencia y v_free la resta (y libera en 0). */
typedef struct {
    VKind k;      /* tipo */
    cnum  n;      /* V_NUM; parte real en V_CPLX */
    Str  *s;      /* V_STR */
    cnum  im;     /* V_CPLX: parte imaginaria */
    Mat  *m;      /* V_MAT */
} Value;

/* constructores de valores (v_cplx está en cplx.c) */
static inline Value v_none(void)   { Value v = { V_NONE, 0, NULL, 0, NULL }; return v; }
static inline Value v_num(cnum n)  { Value v = { V_NUM, n, NULL, 0, NULL }; return v; }
static inline Value v_mat(Mat *m)  { Value v = { V_MAT, 0, NULL, 0, m }; return v; }   /* se queda con la referencia */
/* otra referencia al mismo valor */
static inline Value v_copy(Value v)
{
    if (v.k == V_STR) v.s->rc++;
    else if (v.k == V_MAT) v.m->rc++;
    return v;
}
/* suelta una referencia; libera el texto o la matriz con la última */
static inline void v_free(Value v)
{
    if (v.k == V_STR && --v.s->rc == 0) free(v.s);
    else if (v.k == V_MAT && --v.m->rc == 0) free(v.m);
}
Str  *str_new(const char *s, size_t len);   /* rc = 1; NULL si falta memoria */

/* ---------- Léxico ---------- */

/* operadores: binarios, unarios (NEG = -x, POS = +x, NOT = not, BNOT = ~, FACT = x!) y = */
typedef enum {
    OP_NONE,
    OP_ADD, OP_SUB, OP_MUL, OP_DIV, OP_MOD, OP_POW,
    OP_NEG, OP_POS, OP_NOT, OP_BNOT, OP_FACT,
    OP_AND, OP_OR, OP_BAND, OP_BOR, OP_SHL, OP_SHR,
    OP_EQ, OP_NE, OP_LT, OP_LE, OP_GT, OP_GE,
    OP_ASSIGN
} Op;

/* tipos de elemento léxico: número, texto, nombre, operador, ( ) [ ] , ; fin de línea, fin, error */
typedef enum {
    T_NUM, T_STR, T_IDENT, T_OP, T_LPAREN, T_RPAREN, T_LBRACK, T_RBRACK, T_COMMA, T_SEMI, T_NEWLINE,
    T_EOF, T_ERROR
} TokKind;

/* elemento léxico leído (Lexer.cur) */
typedef struct {
    TokKind k;       /* tipo */
    Op      op;      /* T_OP: cuál */
    cnum    num;     /* T_NUM: valor */
    char    text[CALC_NAME_MAX];   /* T_IDENT: el nombre */
    size_t  pos;     /* posición en el código fuente */
    int     line, col;   /* línea y columna (desde 1), para los mensajes de error */
    int     deg;     /* número escrito con °: grados que se pasan a la unidad de ángulo actual */
    int     imag;    /* número imaginario: 3i (sólo con Lexer.imag) */
} Token;

/* estado del analizador léxico: recorre src y deja cada elemento en cur */
typedef struct {
    const char *src;        /* código fuente completo */
    size_t      pos;        /* posición de lectura */
    int         line;       /* línea actual (desde 1) */
    size_t      line_start; /* posición donde empieza la línea actual (para calcular la columna) */
    int         depth;      /* paréntesis abiertos: dentro de ellos se ignoran los saltos de línea */
    int         base;       /* base de los números escritos sin prefijo (10 salvo en modos enteros) */
    int         imag;       /* modo complejo: 3i es un número imaginario */
    Token       cur;        /* elemento actual */
    char       *sbuf;       /* contenido del último texto entre comillas */
    size_t      slen, scap; /* longitud y capacidad de sbuf */
    char        err[160];   /* mensaje si cur.k == T_ERROR */
} Lexer;

void lex_init(Lexer *L, const char *src, int base, int imag);
void lex_next(Lexer *L);
void lex_done(Lexer *L);
int  is_keyword(const char *name);

/* ---------- Árbol sintáctico ---------- */

/* tipos de nodo del árbol sintáctico (ver el uso de los campos más abajo) */
typedef enum {
    N_NUM, N_STR, N_VAR, N_UNARY, N_BINARY, N_CALL, N_ASSIGN, N_FUNCDEF,
    N_BLOCK, N_IF, N_WHILE, N_FOR, N_FUNC, N_RETURN, N_BREAK, N_CONTINUE, N_GLOBAL,
    N_MATRIX, N_INDEX, N_SETINDEX
} NodeKind;

/* Uso de los campos según el tipo de nodo:
 *   N_NUM       num
 *   N_STR       str
 *   N_VAR       name
 *   N_UNARY     op, a
 *   N_BINARY    op, a, b
 *   N_CALL      name, args
 *   N_ASSIGN    name, a (valor)
 *   N_FUNCDEF   name, args (parámetros N_VAR), b (expresión)      f(x) = ...
 *   N_FUNC      name, args (parámetros N_VAR), b (N_BLOCK)        func f(x) ... end
 *   N_BLOCK     args (sentencias)
 *   N_IF        args = [cond1, bloque1, cond2, bloque2, ..., (else)]
 *   N_WHILE     a (condición), b (bloque)
 *   N_FOR       name, args = [inicio, fin, paso o NULL], b (bloque)
 *   N_RETURN    a (o NULL)
 *   N_GLOBAL    args (nombres N_VAR)
 *   N_MATRIX    args (elementos por filas), num (columnas)          [1, 2; 3, 4]
 *   N_INDEX     a (matriz), args (1 o 2 índices)                    A[i, j]
 *   N_SETINDEX  name, args (índices), a (valor)                     A[i, j] = v
 */
typedef struct Node Node;
struct Node {
    NodeKind k;        /* tipo de nodo */
    Op       op;       /* operador (N_UNARY, N_BINARY) */
    cnum     num;      /* número (N_NUM) o columnas (N_MATRIX) */
    char    *name;     /* nombre de variable o función */
    Str     *str;      /* texto (N_STR) */
    Node    *a, *b;    /* hijos */
    Node   **args;     /* lista de hijos: argumentos, sentencias, elementos... */
    int      nargs, cap;   /* cantidad de args y capacidad reservada */
    int      line;     /* línea del código fuente (para los errores) */
    char    *text;     /* código fuente de N_FUNC / N_FUNCDEF (para guardar la sesión) */
    int      pct;      /* N_BINARY: es x/100 escrito como x% (para a + x% y a - x%) */
};

/* Devuelve un N_BLOCK, o NULL con err lleno. *incomplete = 1 si el error se debe a
 * que la entrada terminó antes de tiempo (falta 'end' o ')'). base: ver Lexer.base. */
#define PARSE_IMAG 1   /* flags: 3i es un número imaginario (modo complejo) */
#define PARSE_FLAT 2   /* flags: "como se introduce": + - * / % ^ sin prioridad (1 + 2*3 = 9) */
Node *parse_program(const char *src, int base, int flags, char *err, size_t errsz, int *incomplete);
void  node_free(Node *n);
Node *node_clone(const Node *n);

/* ---------- Estado del motor ---------- */

/* una variable: nombre y valor */
typedef struct { char *name; Value val; } Var;

/* marco de una llamada a función del usuario */

typedef struct {
    Var  *vars;     int n, cap;     /* variables locales y parámetros */
    char **globals; int ng, capg;   /* nombres declarados con 'global' */
} Frame;

/* función definida por el usuario */
typedef struct {
    char  *name;      /* nombre */
    char **params;    /* nombres de los parámetros */
    int    nparams;   /* cuántos */
    Node  *body;      /* expresión (is_expr) o bloque de instrucciones */
    int    is_expr;   /* 1: f(x) = expr   0: func ... end */
    char  *text;      /* código fuente de la definición */
} UserFn;

/* Tabla de la base de datos (datos/amazingcalc.db), cargada en memoria al usarla */
typedef struct {
    char  *name;                        /* nombre de la tabla en la base */
    char **cols;  int ncols;            /* encabezados de las columnas */
    Value *cells; int nrows, caprows;   /* nrows * ncols valores, por filas */
    char   sep;                         /* separador al exportar a CSV: ',' o ';' */
    int    dirty;                       /* modificada: hay que guardarla */
    long long mtime;                    /* número de versión de la tabla al leerla o guardarla (-1: nueva) */
} Table;

/* el motor completo (la API pública lo ve como tipo opaco: ver calc.h) */
struct Calc {
    AngleMode angle;       /* unidad de ángulo: DEG, RAD o GRAD */
    NumFormat fmt;         /* formato de los números: Normal, Fijo, Científico, Ingeniería */
    int       digits;      /* dígitos de ese formato (0 a 17) */
    int       base;        /* base de salida */
    int       in_base;     /* base de entrada de calc_eval (modos enteros) */
    int       word_bits;   /* modo entero: 8, 16, 32 o 64 bits; 0 = desactivado */
    int       word_signed; /* modo entero con signo (complemento a dos) */
    DisplayMode disp;      /* modo de presentación: ° ′ ″, h:m:s, pies, romanos, IP, fracciones */
    int       frac_maxden; /* fracciones: denominador máximo */
    int       frac_mixed;  /* fracciones: 1 1/2 en lugar de 3/2 */
    cnum     *stat;  int nstat, capstat;   /* registro de datos de estadística */

    Var    *vars;  int nvars, capvars;   /* variables globales */
    UserFn *fns;   int nfns,  capfns;    /* funciones del usuario */

    calc_print_cb print_cb;   /* destino de print() (lo elige la interfaz) */
    void         *print_ud;   /* dato que se le pasa a print_cb */
    long long     step_limit; /* pasos máximos de un programa (0 = sin límite): evita bucles infinitos */
    volatile int  cancel;     /* 1: detener el programa en curso (calc_cancel) */

    /* estado de la evaluación en curso */
    int       failed;      /* 1: hubo un error (el cálculo se abandona) */
    char      err[256];    /* el mensaje del primer error */
    int       depth;       /* profundidad de llamadas a funciones (máximo CALC_MAX_DEPTH) */
    int       line;        /* línea de la sentencia en ejecución */
    int       multiline;   /* el programa tiene más de una línea: errores con número de línea */
    int       cur_base;    /* base de entrada de la evaluación en curso */
    int       cur_roman;   /* la evaluación en curso lee números romanos (XIV) */
    int       cur_cplx;    /* la evaluación en curso lee 3i e i como imaginarios */
    int       cplx_mode;   /* modo complejo: sqrt(-1), ln(-1) y (-8)^(1/3) dan complejos */
    long long steps;       /* pasos ejecutados (para step_limit) */
    Frame    *frame;       /* marco de la función en ejecución (NULL = nivel superior) */
    Value     retval;      /* valor de return que sube hasta la llamada */

    int       as_entered;  /* lógica "como se introduce" para calc_eval/calc_eval_text */
    Value     rpn[CALC_RPN_MAX];   /* pila RPN: rpn[0] es el fondo, rpn[nrpn-1] es x */
    int       nrpn;
    Value     rpn_last;    /* "último x": el x antes de la última operación */

    char     *data_dir;    /* carpeta de las tablas y la sesión (NULL = "datos") */
    Table    *tables;  int ntables, captables;   /* tablas cargadas (se leen al usarlas por primera vez) */
    void     *sqldb;       /* conexión con datos/amazingcalc.db (sqlite3 *), abierta al usarla */
    CalcFin   fin;         /* tasa y porcentajes por omisión de las finanzas (tasas.c) */
};

cnum   calc_fail(Calc *c, const char *fmt, ...);
void   value_to_text(const Calc *c, Value v, char *buf, size_t sz, int quote);

/* ---------- Base de datos (db.c) ---------- */

int    db_is_builtin(const char *name);
Value  db_call(Calc *c, const char *name, const Value *args, int n);
int    db_flush(Calc *c, char *err, size_t errsz);   /* guarda tablas modificadas */
void   db_free(Calc *c);
void   db_close(Calc *c);   /* libera las tablas y cierra la base */

/* ---------- Archivos con rutas UTF-8 (fileio.c) ---------- */

FILE  *calc_fopen(const char *path, const char *mode);
int    calc_mkdir(const char *path);
char  *calc_read_file(const char *path, size_t *len);   /* NULL si no se puede leer */
long long calc_file_mtime(const char *path);             /* fecha de modificación, o -1 */
int    calc_file_exists(const char *path);
int    calc_rename(const char *from, const char *to);     /* no reemplaza un archivo que ya existe */
int    calc_remove(const char *path);                     /* también si es de sólo lectura */
int    calc_rmdir(const char *path);                      /* carpeta vacía */
int    calc_set_readonly(const char *path, int on);
int    calc_copy_file(const char *from, const char *to);  /* reemplaza el destino */
int    calc_list_dir(const char *dir, char (*names)[256], int max);   /* archivos de una carpeta */

/* ---------- Funciones integradas numéricas ---------- */

/* función matemática incorporada: recibe n argumentos numéricos en a */
typedef cnum (*builtin_fn)(Calc *c, const cnum *a, int n);

/* entrada de la tabla de funciones matemáticas (builtins.c) */
typedef struct {
    const char *name;           /* nombre en el lenguaje */
    int         minargs, maxargs;   /* maxargs = -1: número variable */
    builtin_fn  fn;             /* la implementación */
} Builtin;

/* ---------- tasa y porcentajes por omisión (tasas.c) ---------- */
cnum fin_period_rate(Calc *c, const cnum *a, int n);
cnum fin_effective_rate(Calc *c, const cnum *a, int n);
cnum fin_nominal_rate(Calc *c, const cnum *a, int n);
cnum fin_add_tax(Calc *c, const cnum *a, int n);
cnum fin_remove_tax(Calc *c, const cnum *a, int n);
cnum fin_add_markup(Calc *c, const cnum *a, int n);
cnum fin_remove_markup(Calc *c, const cnum *a, int n);
cnum fin_add_discount(Calc *c, const cnum *a, int n);
cnum fin_remove_discount(Calc *c, const cnum *a, int n);
int  fin_default_type(const Calc *c);

const Builtin *builtin_find(const char *name);
int            builtin_const(const char *name, cnum *out);

cnum angle_to_rad(const Calc *c, cnum x);
cnum rad_to_angle(const Calc *c, cnum x);

/* ---------- fechas (fechas.c) ---------- */

int   date_is_builtin(const char *name);        /* dias_entre sumar_dias sumar_meses dia_semana hoy (y en inglés) */
Value date_call(Calc *c, const char *name, const Value *a, int n);

/* ---------- números complejos (cplx.c) ---------- */

Value v_cplx(cnum re, cnum im);                 /* con im = 0 devuelve un número real */
int   cplx_is_builtin(const char *name);        /* cplx real imag arg conj polar */
int   cplx_capable(const char *name, int nargs);/* sqrt exp ln log sin cos tan sinh cosh tanh abs */
Value cplx_call(Calc *c, const char *name, const Value *a, int n);
Value cplx_binary(Calc *c, Op op, Value a, Value b);
void  cplx_to_text(const Calc *c, cnum re, cnum im, char *buf, size_t sz);

/* ---------- matrices (matrix.c) ---------- */

#define MAT_MAX_DIM 1000
Mat  *mat_new(int rows, int cols);              /* llena de ceros, rc = 1; NULL si falta memoria */
int   mat_is_builtin(const char *name);         /* det inv trans trace ident zeros rows cols solve dot cross norm */
Value mat_call(Calc *c, const char *name, const Value *a, int n);
Value mat_binary(Calc *c, Op op, Value a, Value b);
Value mat_neg(Calc *c, const Mat *m);
int   mat_to_text(const Calc *c, const Mat *m, char *buf, size_t sz);   /* 0 si no cabe */

/* formato decimal según el formato actual, sin base ni modo de presentación (format.c) */
int   format_decimal(const Calc *c, cnum v, char *buf, size_t sz);

/* números romanos (format.c): devuelve 0 si no se puede */
int  roman_to_text(cnum v, char *buf, size_t sz);
int  roman_parse(const char *s, cnum *out);

#endif
