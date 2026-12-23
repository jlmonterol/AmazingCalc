/* modos.h — modos de la calculadora y sus teclados (comunes a Windows y Linux).
 * Cada modo define su teclado; las interfaces lo dibujan y reaccionan a las teclas. */
#ifndef AMAZINGCALC_MODOS_H
#define AMAZINGCALC_MODOS_H

#include <stddef.h>

typedef enum {
    K_INS,     /* inserta el texto */
    K_OP,      /* operador: con la entrada vacía, continúa desde 'ans' */
    K_FUNC,    /* función o constante: inserta el texto */
    K_DIGIT,   /* dígito: se desactiva si no es válido en la base del modo */
    K_EVAL,    /* = */
    K_CLEAR,   /* AC */
    K_BACK,    /* borrar un carácter */
    K_NEG,     /* cambiar de signo */
    K_CONV,    /* abre la conversión de unidades */
    K_RUN,     /* calcula al momento: el texto con %s reemplazado por la entrada (o ans) */
    K_MATRIX,  /* abre la ventana de matrices */
    K_MEM,     /* memoria: text = "in" (Min), "rcl" (MR), "plus" (M+), "minus" (M−), "clr" (MC)
                  o "sel" (elegir M0-M9) */
    K_CNV,     /* repite la última conversión de unidades: text = "fwd" (cnv>) o "back" (<cnv) */
    K_WATCH,   /* cronómetro del modo Tiempo: "start", "stop", "lap", "reset", "count" o "now" */
    K_ASCII,   /* abre la tabla ASCII (modos enteros) */
    K_SHIFT,   /* tecla Shift: las teclas muestran su segunda función hasta usar una */
    K_RATE     /* abre el cuadro Tasa (tasa de interés y porcentajes por omisión de las finanzas) */
} KeyKind;

/* Una tecla. La segunda función (slabel, stext, skind) es la que tiene con Shift; sin slabel la
 * tecla no cambia. */
typedef struct {
    const char *label;   /* UTF-8 */
    const char *text;    /* texto que se inserta */
    KeyKind     kind;
    int         span;    /* columnas que ocupa */
    const char *slabel;  /* con Shift: rótulo, texto y clase */
    const char *stext;
    KeyKind     skind;
} Key;

/* la tecla tal como actúa: con shifted y segunda función, una copia en *tmp con ella */
const Key *key_effective(const Key *k, int shifted, Key *tmp);


/* El orden se guarda en la configuración: los modos nuevos van al final. */
typedef enum {
    MODE_DEC, MODE_HEX, MODE_BIN, MODE_OCT, MODE_BASEN,
    MODE_ANGLE, MODE_TIME, MODE_FTIN, MODE_ROMAN, MODE_IP,
    MODE_FRAC, MODE_STAT, MODE_FIN, MODE_CPLX, MODE_MAT,
    MODE_COUNT
} ModeId;

typedef struct {
    const char *name;     /* nombre en el menú */
    const char *tag;      /* abreviatura para la barra de estado */
    int         base;     /* 0: la que elija el usuario (Base N) */
    int         integer;  /* modo entero: tamaño de palabra y división entera */
    int         cols;
    const Key  *keys;
    int         nkeys;
    int         disp;     /* DisplayMode del motor (calc.h): cómo se muestran los resultados */
    int         cplx;     /* modo complejo del motor: 3+4i, sqrt(-1) */
} Mode;

extern const Mode MODES[MODE_COUNT];

#define MAX_KEYS 64

int mode_rows(const Mode *m);
int mode_has_shift(const Mode *m);   /* 1 si alguna tecla del modo tiene segunda función */
/* Teclado horizontal: las teclas de funciones (antes de la fila de memorias) van a la izquierda
 * y las principales (memorias, números y operaciones) a la derecha. mode_split da el índice de la
 * primera tecla principal; mode_rows_part las filas de cada parte (part 0: funciones). */
int mode_split(const Mode *m);
int mode_rows_part(const Mode *m, int part);
int key_enabled(const Key *k, int base);   /* 0 si es un dígito que no existe en esa base */

/* K_RUN: arma lo que se calcula; input vacío = "ans". Devuelve 0 si no cabe. */
int key_run_text(const Key *k, const char *input, char *out, size_t sz);

/* Memorias M0-M9: son las variables mem0..mem9 del motor (se guardan con la sesión y se pueden
 * usar en las expresiones). mem_var da el nombre; mem_run_text arma lo que se calcula para
 * Min (mem3 = entrada), M+ (mem3 = mem3 + entrada; si la memoria no existe, como Min) y M−
 * (mem3 = mem3 − entrada).
 * La entrada vacía es "ans". Devuelven 0 si no cabe. */
#define N_MEMORIES 10
void mem_var(int slot, char *out, size_t sz);
int  mem_run_text(const char *op, int slot, int exists, const char *input, char *out, size_t sz);

/* cnv> y <cnv: convertir(entrada, "de", "a"), o al revés con reverse. 0 si no cabe. */
/* texto de una tecla como se escribe en la calculadora, en el idioma de la interfaz (vale hasta la
 * próxima llamada) */
const char *key_expr(const char *es);
int  cnv_run_text(int reverse, const char *from, const char *to, const char *input, char *out, size_t sz);

/* denominadores máximos que ofrece el menú del modo Fracciones */
#define N_FRAC_DEN 6
extern const int FRAC_DENS[N_FRAC_DEN];

/* ---------- lógica de la calculadora ----------
 * Algebraica: la entrada es una expresión con prioridad de operadores (1 + 2×3 = 7).
 * Como se introduce: sin prioridad, de izquierda a derecha (1 + 2×3 = 9), como las
 * calculadoras sencillas (calc_set_as_entered).
 * RPN: notación polaca inversa con pila (calc_rpn_*): 3 Enter 2 + da 5. */
typedef enum { LOGIC_ALGEBRAIC, LOGIC_AS_ENTERED, LOGIC_RPN, LOGIC_COUNT } Logic;
const char *logic_name(Logic l);   /* en español, para T() */
const char *logic_tag(Logic l);    /* abreviatura para la barra de estado ("" en algebraica) */

/* Qué hace una tecla en modo RPN (rpn_key):
 *   RA_INSERT  escribe su texto en la entrada (dígitos, °, :, letras romanas...)
 *   RA_PUSH    pone en la pila el valor de expr (π, e, ans, una memoria...)
 *   RA_APPLY   aplica expr a la pila: calc_rpn_apply(expr, need, pop)
 *   RA_CMD     orden de la pila: *cmd (x↔y, R↓, R↑, último x)
 *   RA_GUI     la resuelve la interfaz (Enter, CLx, ⌫, ±, memorias, cnv, unid...) */
typedef enum { RA_INSERT, RA_PUSH, RA_APPLY, RA_CMD, RA_GUI } RpnAction;
RpnAction rpn_key(const Key *k, char *expr, size_t sz, int *need, int *pop, int *cmd);

/* rótulo de la tecla en modo RPN (= es Enter, ( es x↔y...), o NULL si no cambia */
const char *rpn_key_label(const Key *k);

/* 1 si la entrada es sólo un número que se está escribiendo (para que + - * / ^ escritos con
 * el teclado operen sobre la pila en lugar de escribirse). En base 10, "1e" es el comienzo de un
 * exponente (1e-5) y no cuenta como número terminado. */
int rpn_plain_number(const char *input, int base);

/* Completa los paréntesis: copia in en out agregando los ')' que faltan (fuera de los textos
 * entre comillas). Devuelve cuántos agregó (0 si no faltaba ninguno o no cabe). */
int close_parens(const char *in, char *out, size_t sz);

#endif