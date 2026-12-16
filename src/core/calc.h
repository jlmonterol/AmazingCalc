/* calc.h — API pública del motor de AmazingCalc.
 * C11 puro, sin dependencias: la usan la consola, la GUI Win32 y la GUI GTK. */
#ifndef CALC_H
#define CALC_H

#include <stddef.h>

typedef double cnum;  /* tipo numérico; se podrá cambiar a long double o precisión arbitraria */

typedef enum { ANG_DEG, ANG_RAD, ANG_GRAD } AngleMode;
typedef enum { FMT_NORMAL, FMT_FIX, FMT_SCI, FMT_ENG } NumFormat;

/* Cómo se muestran los números (los valores siguen siendo números normales):
 *   DISP_DMS   ángulo en grados, minutos y segundos: 12°30'15"  (el valor está en la unidad de ángulo actual)
 *   DISP_HMS   tiempo en horas, minutos y segundos: 1:30:00  (el valor está en horas)
 *   DISP_FTIN  pies y pulgadas: 5' 7 1/2"                    (el valor está en pulgadas)
 *   DISP_ROMAN números romanos, de 1 a 3999                    (fuera de ese rango, normal)
 *   DISP_IP    dirección IPv4: 192.168.1.10                    (el valor es el entero de 32 bits)
 *   DISP_FRAC  fracciones: 3/4, 1 1/2  (si el valor no es una fracción con denominador hasta
 *              el máximo, se muestra en decimal; ver calc_set_fraction) */
typedef enum { DISP_NORMAL, DISP_DMS, DISP_HMS, DISP_FTIN, DISP_ROMAN, DISP_IP, DISP_FRAC } DisplayMode;

typedef enum {
    CALC_VALUE,    /* el resultado es un número (queda en *out y en "ans") */
    CALC_TEXT,     /* el resultado es un texto (sólo con calc_eval_text) */
    CALC_NOVALUE,  /* no hay valor que mostrar: definición, bucle, print... */
    CALC_ERROR     /* error: el mensaje queda en err */
} CalcStatus;

typedef struct Calc Calc;

Calc      *calc_new(void);
void       calc_free(Calc *c);

/* Ejecuta un programa o una expresión. Puede tener varias líneas y sentencias
 * (if, while, for, func...). El resultado es el de la última expresión. */
CalcStatus calc_eval(Calc *c, const char *src, cnum *out, char *err, size_t errsz);

/* Igual que calc_eval, pero entrega el resultado ya formateado como texto
 * (números según el formato y la base actuales, o el texto tal cual). */
CalcStatus calc_eval_text(Calc *c, const char *src, char *out, size_t outsz,
                          char *err, size_t errsz);

/* Lee y ejecuta un archivo de programa (.ncp). */
CalcStatus calc_run_file(Calc *c, const char *path, char *err, size_t errsz);

/* 1 si la entrada está incompleta (bloque sin 'end', paréntesis abierto):
 * la interfaz debe pedir más líneas antes de evaluar. */
int        calc_needs_more(const char *src);

/* Salida de print(). Sin función asignada, print no muestra nada. */
typedef void (*calc_print_cb)(const char *text, void *ud);
void       calc_set_print(Calc *c, calc_print_cb cb, void *ud);

/* Protección contra bucles infinitos: máximo de pasos por evaluación (0 = sin límite).
 * calc_cancel puede llamarse desde otro hilo para detener un programa en curso. */
void       calc_set_step_limit(Calc *c, long long steps);
void       calc_cancel(Calc *c);

/* Base de datos y sesión. La carpeta de datos (por defecto "datos") contiene las
 * tablas (nombre.csv) y la sesión guardada (sesion.ncp: funciones y variables). */
void       calc_set_data_dir(Calc *c, const char *dir);
const char *calc_get_data_dir(const Calc *c);
CalcStatus calc_load_session(Calc *c, char *err, size_t errsz);  /* CALC_NOVALUE si no existe */
int        calc_save_session(Calc *c, char *err, size_t errsz);  /* también guarda tablas modificadas */
int        calc_delete(Calc *c, const char *name);               /* borra una variable o función */
/* Guardar datos como / Cargar datos: calc_save_session_to escribe funciones y memoria en path
 * (with_stats: también los datos de estadística, como clrdat() y dat(...)); el archivo se carga
 * con calc_run_file. calc_clear_user olvida variables, funciones y datos de estadística. */
int        calc_save_session_to(Calc *c, const char *path, int with_stats, char *err, size_t errsz);
void       calc_clear_user(Calc *c);

/* Lectura de tablas para la interfaz (filas y columnas desde 0). Devuelven 0 si hay error. */
int        calc_table_size(Calc *c, const char *table, int *rows, int *cols, char *err, size_t errsz);
int        calc_table_header(Calc *c, const char *table, int col, char *buf, size_t bufsz);
int        calc_table_cell(Calc *c, const char *table, int row, int col, char *buf, size_t bufsz);
int        calc_table_cell_is_text(Calc *c, const char *table, int row, int col);
/* Tablas bilingües: la columna X_en traduce la columna X, y datos/columnas.csv da los títulos
 * de tablas y columnas en los dos idiomas (ver db.c). calc_table_title da el título en el idioma
 * de la interfaz (col < 0: el de la tabla); calc_table_cell_lang, la celda en ese idioma con los
 * números en formato natural (1, 0.98); calc_table_find_col busca una columna por encabezado o
 * por título en cualquier idioma (-1 si no está). */
int        calc_table_title(Calc *c, const char *table, int col, char *buf, size_t bufsz);
int        calc_table_twin(Calc *c, const char *table, int col);      /* gemela _en de col, o -1 */
int        calc_table_is_twin(Calc *c, const char *table, int col);   /* 1 si col es una gemela _en */
int        calc_table_cell_lang(Calc *c, const char *table, int row, int col, char *buf, size_t bufsz);
int        calc_table_find_col(Calc *c, const char *table, const char *name);
int        calc_table_cell_plain(Calc *c, const char *table, int row, int col, char *buf, size_t bufsz);   /* sin traducir */
void       calc_reload_tables(Calc *c);   /* guarda los cambios y relee los archivos al usarlos */

/* Edición de tablas para la interfaz (p. ej. el editor de constantes). calc_table_cell_exact da
 * los números con todas sus cifras y punto decimal; calc_table_set_cell guarda el texto como
 * número si lo es. Los cambios se escriben en el .csv con calc_table_save (o al guardar la sesión). */
int        calc_table_cell_exact(Calc *c, const char *table, int row, int col, char *buf, size_t bufsz);
int        calc_table_set_cell(Calc *c, const char *table, int row, int col, const char *text);
int        calc_table_add_row(Calc *c, const char *table);          /* número de la fila nueva, o -1 */
int        calc_table_delete_row(Calc *c, const char *table, int row);
int        calc_table_save(Calc *c, char *err, size_t errsz);
/* Editor de tablas de la interfaz: celda como texto aunque parezca un número; fila insertada en at
 * (o al final); columna nueva (-1 con el motivo en err); tabla nueva con columnas separadas por
 * comas (se guarda ya); título en columnas.csv de la tabla (col NULL) o de una columna; cambios
 * sin guardar; archivo cambiado por otro programa; quedarse con lo cargado pese a ese cambio (no
 * vuelve a avisar hasta el siguiente); descartar lo cargado; guardar una tabla. */
int        calc_table_set_text(Calc *c, const char *table, int row, int col, const char *text);
int        calc_table_insert_row(Calc *c, const char *table, int at);
int        calc_table_add_column(Calc *c, const char *table, const char *name, char *err, size_t errsz);
int        calc_table_create(Calc *c, const char *name, const char *cols, char *err, size_t errsz);
int        calc_table_set_title(Calc *c, const char *table, const char *col, const char *es, const char *en,
                                char *err, size_t errsz);
int        calc_table_dirty(Calc *c, const char *table);
int        calc_table_changed_on_disk(Calc *c, const char *table);
void       calc_table_keep_loaded(Calc *c, const char *table);
void       calc_table_forget(Calc *c, const char *table);
int        calc_table_save_one(Calc *c, const char *table, char *err, size_t errsz);

/* Constantes físicas de la tabla datos/constantes.csv (columnas simbolo, nombre, valor, unidad,
 * grupo), por símbolo ("h", distinguiendo mayúsculas) o por nombre. En el lenguaje: constante("h"). */
int        calc_constant(Calc *c, const char *name, cnum *out, char *err, size_t errsz);

/* Lógica "como se introduce" (calculadoras sencillas): en calc_eval y calc_eval_text
 * + - * / % ^ se calculan de izquierda a derecha sin prioridad: 1 + 2*3 = 9. Los paréntesis
 * siguen agrupando. No afecta a calc_run_file ni a las funciones ya definidas. */
void       calc_set_as_entered(Calc *c, int on);
int        calc_get_as_entered(const Calc *c);

/* Pila RPN (notación polaca inversa, como en las calculadoras HP). x es el nivel 0 (arriba),
 * y el 1, z el 2 y t el 3; caben 32 niveles y al llenarse se pierde el del fondo. Los valores
 * pueden ser números, complejos o matrices.
 *   calc_rpn_push:  calcula expr (como calc_eval) y pone el resultado arriba (Enter).
 *   calc_rpn_apply: calcula expr con las variables x, y, z, t ligadas a los niveles de la pila
 *                   (need = cuántos hacen falta), quita pop niveles y pone el resultado:
 *                   "y + x" (2, 2), "cos(x)" (1, 1), "y*x/100" (2, 1: porcentaje, y queda).
 *                   Guarda el x usado como "último x".
 *   calc_rpn_store: guarda x en la variable var (add = 1: le suma x); x queda en la pila.
 * Si hay un error la pila no cambia. El resultado también queda en ans. */
typedef enum {
    RPN_DUP,        /* Enter sin nada escrito: duplica x */
    RPN_DROP,       /* quita x */
    RPN_SWAP,       /* x <-> y */
    RPN_ROLL_DOWN,  /* R↓: x pasa al fondo */
    RPN_ROLL_UP,    /* R↑: el del fondo pasa a x */
    RPN_CLEAR_X,    /* CLx: x = 0 */
    RPN_CLEAR,      /* vacía la pila */
    RPN_LASTX       /* pone arriba el último x */
} RpnCmd;
int        calc_rpn_depth(const Calc *c);
int        calc_rpn_get(const Calc *c, int level, char *buf, size_t sz);   /* 0 si no existe */
int        calc_rpn_last(const Calc *c, char *buf, size_t sz);             /* 0 si no hay último x */
CalcStatus calc_rpn_push(Calc *c, const char *expr, char *err, size_t errsz);
CalcStatus calc_rpn_apply(Calc *c, const char *expr, int need, int pop, char *err, size_t errsz);
CalcStatus calc_rpn_store(Calc *c, const char *var, int add, char *err, size_t errsz);
int        calc_rpn_cmd(Calc *c, RpnCmd cmd);   /* 0 si faltan valores */

/* Configuración */
void       calc_set_angle(Calc *c, AngleMode m);
AngleMode  calc_get_angle(const Calc *c);
void       calc_set_format(Calc *c, NumFormat f, int digits);
NumFormat  calc_get_format(const Calc *c, int *digits);
int        calc_set_base(Calc *c, int base);   /* 2..36; devuelve 0 si es inválida */
int        calc_get_base(const Calc *c);

/* Modo de presentación (sólo en base 10). En DISP_ROMAN, calc_eval y calc_eval_text también
 * leen como números las palabras en romanos (XIV), si no hay una variable con ese nombre. */
void       calc_set_display(Calc *c, DisplayMode m);
DisplayMode calc_get_display(const Calc *c);

/* Fracciones: denominador máximo (2..1000000) y forma mixta (1 1/2) o impropia (3/2). */
void       calc_set_fraction(Calc *c, int max_den, int mixed);
int        calc_get_fraction(const Calc *c, int *mixed);   /* devuelve el denominador máximo */

/* Estadística: cantidad de datos en el registro (los agrega dat(x), los borra clrdat()). */
int        calc_stat_count(const Calc *c);

/* Base en que calc_eval y calc_eval_text leen los números escritos sin prefijo (2..36),
 * para los modos Hex, Bin, Oct y Base N. En base mayor que 10, una palabra en mayúsculas
 * formada sólo por dígitos válidos (FF, A1) es un número; en minúsculas (ff) también,
 * si no hay una variable con ese nombre. Los archivos y la sesión siempre se leen en base 10. */
int        calc_set_input_base(Calc *c, int base);   /* devuelve 0 si es inválida */
int        calc_get_input_base(const Calc *c);

/* Modo entero: los resultados se truncan y se ajustan a 'bits' (8, 16, 32 o 64) y la
 * división es entera. Con signo, en complemento a dos: en base 16, -1 se ve como FFFF.
 * bits = 0 desactiva el modo entero. */
void       calc_set_word(Calc *c, int bits, int is_signed);
int        calc_get_word(const Calc *c, int *is_signed);   /* devuelve los bits (0 = desactivado) */

/* Conversión de unidades según la tabla datos/unidades.csv (columnas categoria, unidad,
 * nombre, factor, desplazamiento y otros; un factor negativo indica una unidad recíproca de la
 * base, como l/100 km frente a km/l). Las unidades se nombran por su símbolo
 * ("km"), por un nombre alternativo de la columna otros ("m2") o por su nombre ("kilómetro").
 * Devuelve 0 con err lleno si no se puede. */
int        calc_convert(Calc *c, cnum v, const char *from, const char *to, cnum *out, char *err, size_t errsz);

/* Números complejos: en modo complejo, calc_eval y calc_eval_text leen 3i e i (si no hay una
 * variable i) como imaginarios, y sqrt(-4), ln(-1) o (-8)^(1/3) dan complejos en lugar de error.
 * cplx(re, im) funciona siempre. Un resultado complejo o una matriz se muestra como texto
 * ("3+4i", "[1, 2; 3, 4]"): calc_eval_text devuelve CALC_VALUE y calc_eval, CALC_TEXT. */
void       calc_set_complex(Calc *c, int on);
int        calc_get_complex(const Calc *c);

/* Matrices guardadas en variables (para la ventana de matrices). calc_get_matrix copia hasta
 * maxcells elementos por filas y devuelve 0 si la variable no existe o no es una matriz. */
int        calc_get_matrix(const Calc *c, const char *name, int *rows, int *cols, cnum *data, int maxcells);
typedef void (*calc_name_cb)(const char *name, void *ud);
void       calc_each_matrix(const Calc *c, calc_name_cb cb, void *ud);

/* Escribe v según el formato y la base actuales. Devuelve 0 si no se puede
 * representar (p. ej. un número no entero en hexadecimal). */
int        calc_format(const Calc *c, cnum v, char *buf, size_t bufsz);

/* Recorrido de variables y funciones de usuario (para listarlas en la interfaz).
 * El valor de cada variable llega ya formateado como texto. */
typedef void (*calc_var_cb)(const char *name, const char *value, void *ud);
typedef void (*calc_fn_cb)(const char *signature, void *ud);
void       calc_each_var(const Calc *c, calc_var_cb cb, void *ud);
/* 1 si existe la variable (en modo complejo, una variable i tapa la unidad imaginaria) */
int        calc_has_var(const Calc *c, const char *name);
void       calc_each_func(const Calc *c, calc_fn_cb cb, void *ud);

/* ---------- funciones de una variable (gráficas) ---------- */

/* Una expresión en x, preparada una sola vez para calcularla con muchos valores de x (gráficas).
 * Puede usar las funciones y variables del usuario; x es local y tapa una variable x global.
 * angle: unidad de los ángulos al calcular (sin(x) con x en radianes o en grados).
 * calc_fn_compile devuelve NULL y deja el mensaje en err si la expresión no es válida.
 * calc_fn_eval devuelve 1 y el valor en *y, o 0 donde no hay un resultado real (ln(-1), 1/0...). */
typedef struct CalcFn CalcFn;
CalcFn    *calc_fn_compile(Calc *c, const char *expr, AngleMode angle, char *err, size_t errsz);
int        calc_fn_eval(Calc *c, CalcFn *f, cnum x, cnum *y);
void       calc_fn_free(CalcFn *f);

/* ---------- fechas (calendario gregoriano, años 1 a 9999) ---------- */

#define CALC_DATE_MIN_YEAR 1
#define CALC_DATE_MAX_YEAR 9999
typedef enum { CALC_DATE_DAYS, CALC_DATE_WEEKS, CALC_DATE_MONTHS, CALC_DATE_YEARS } CalcDateUnit;
/* diferencia entre dos fechas: sign = -1 si 'hasta' es anterior a 'desde'; los demás campos
 * son siempre positivos. total: días; years, months, weeks, days: la misma diferencia en
 * años, meses, semanas y días completos (20 ago - 15 dic: 3 meses, 3 semanas y 4 días) */
typedef struct { int sign, years, months, weeks, days; long total; } CalcDateDiff;
int        calc_date_leap(int y);
int        calc_date_month_days(int y, int m);
int        calc_date_valid(int y, int m, int d);
long       calc_date_to_days(int y, int m, int d);   /* días desde el 1/1/1970 */
void       calc_date_from_days(long z, int *y, int *m, int *d);
int        calc_date_weekday(int y, int m, int d);   /* 0 = lunes ... 6 = domingo */
void       calc_date_today(int *y, int *m, int *d);
/* suma n unidades (negativo: resta); con meses y años, 31 ene + 1 mes = 28 (o 29) feb */
int        calc_date_add(int y, int m, int d, long n, CalcDateUnit u, int *ry, int *rm, int *rd);
void       calc_date_diff(int y1, int m1, int d1, int y2, int m2, int d2, CalcDateDiff *r);
/* "2026-08-20", "20/08/2026", "20-08-2026", "hoy"; 0 si no es una fecha válida */
int        calc_date_parse(const char *s, int *y, int *m, int *d);

/* ---------- idioma de los mensajes ---------- */

/* Idioma de los mensajes del motor y de las interfaces. Es uno para todo el programa. */
typedef enum { CALC_LANG_ES, CALC_LANG_EN } CalcLang;
void        calc_set_language(CalcLang l);
CalcLang    calc_get_language(void);

/* Traduce un texto escrito en español al idioma actual; si no hay traducción, lo devuelve igual.
 * El puntero devuelto es permanente (no se libera). */
const char *calc_tr(const char *es);

/* Par de textos {español, inglés}. Una interfaz registra con calc_add_texts su propia tabla de
 * traducciones (que debe existir mientras dure el programa). */
typedef struct { const char *es, *en; } CalcText;
void        calc_add_texts(const CalcText *t, size_t n);

#endif
