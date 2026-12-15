/* nutricion.h — datos y cálculos de la calculadora nutricional, comunes a las interfaces
 * Win32 y GTK.
 *
 * Los alimentos salen de la tabla datos/alimentos.csv (columnas nombre, grupo, kcal, proteina,
 * grasa, carbohidratos, fibra; valores por 100 g; y plato, la clase para el método del plato) y las medidas caseras de datos/porciones.csv
 * (columnas alimento, medida, gramos). El usuario puede editar ambas tablas.
 *
 * El "plato" es una lista de porciones elegidas (alimento, cantidad y medida) con sus valores
 * ya calculados; la ventana muestra la suma. Guarda copias de los nombres y valores, así que
 * sigue siendo válido si las tablas se vuelven a leer.
 *
 * Los nombres (alimentos, grupos, medidas) se guardan en español, como en los archivos; las
 * interfaces los muestran con T(). */
#ifndef NCALC_NUTRICION_H
#define NCALC_NUTRICION_H

#include <stddef.h>

#include "calc.h"

/* valores nutricionales, en este orden en NutFood.v y en los resultados */
enum {
    NUT_KCAL, NUT_PROT, NUT_FAT, NUT_CARB, NUT_FIBER,
    /* minerales */
    NUT_CA, NUT_FE, NUT_MG, NUT_P, NUT_K, NUT_NA, NUT_ZN, NUT_CU, NUT_MN, NUT_SE,
    /* vitaminas */
    NUT_VA, NUT_VC, NUT_VD, NUT_VE, NUT_VK, NUT_B1, NUT_B2, NUT_B3, NUT_B5, NUT_B6, NUT_B9, NUT_B12,
    NUT_NV,
    NUT_MICRO0 = NUT_CA,        /* el primero de los minerales y vitaminas */
    NUT_VITAMIN0 = NUT_VA
};

/* un mineral o una vitamina. El valor diario de referencia es el de las etiquetas de la FDA para
 * adultos y niños desde 4 años (21 CFR 101.9(c)(8)(iv) y, para el sodio, (c)(9)). */
typedef struct {
    const char *col;     /* columna de alimentos.csv */
    const char *label;   /* nombre (español, para T()) */
    const char *unit;    /* mg o µg */
    double      daily;   /* valor diario de referencia, en esa unidad */
} NutMicro;
const NutMicro *nut_micro(int k);     /* k de NUT_MICRO0 a NUT_NV - 1 */

/* un alimento: nombre, grupo, clase para el método del plato y valores por 100 g */
typedef struct {
    char   name[96];
    char   group[64];
    char   plate[24];   /* verdura, proteína, menestra, carbohidrato, fruta, lácteo, fruto seco, grasa, azúcar */
    long   fdc;         /* número de su registro en USDA FoodData Central (0 = no tiene) */
    double v[NUT_NV];   /* en los minerales y vitaminas, NAN = la tabla no tiene el dato */
} NutFood;

/* una medida para expresar la cantidad: "g", "oz", "1 taza"... y cuántos gramos vale */
typedef struct {
    char   label[96];   /* en español (las fijas tienen traducción en textos.c) */
    double grams;
} NutMeasure;

/* una porción del plato */
typedef struct {
    char   food[96];      /* nombre del alimento (español) */
    char   plate[24];     /* su clase para el método del plato (copia de NutFood.plate) */
    double qty;           /* cantidad escrita */
    char   measure[96];   /* medida elegida (español) */
    double grams;         /* equivalente en gramos (qty × gramos de la medida) */
    double v[NUT_NV];     /* valores de la porción */
} NutItem;

/* Lee las dos tablas. 1 si hay al menos un alimento; si no, 0 con el motivo en err.
 * La tabla de porciones es opcional: sin ella sólo hay medidas de peso. */
int  nut_load(Calc *c, char *err, size_t errsz);
void nut_free(void);                           /* libera los alimentos (no el plato) */
/* nombre, grupo o medida de las tablas en el idioma de la interfaz: en inglés, la columna gemela
 * _en de la tabla (nombre_en, grupo_en, medida_en); si no la hay, T(es) */
const char *nut_tr(const char *es);

int            nut_count(void);                /* cuántos alimentos hay */
const NutFood *nut_food(int i);                /* alimento i (0..nut_count()-1) */

/* Grupos distintos, en el orden de la tabla. Devuelve cuántos copió en out (punteros a los
 * nombres de NutFood, válidos hasta el próximo nut_load). */
int  nut_groups(const char **out, int max);

/* 1 si el alimento pertenece al grupo (NULL o "" = todos) y su nombre contiene filter (sin
 * distinguir mayúsculas ni tildes; se busca en el nombre en español y en el traducido) */
int  nut_match(int food, const char *group, const char *filter);

/* Medidas para un alimento: primero las de peso (g, kg, oz, lb) y luego sus porciones de la
 * tabla. Devuelve cuántas copió en out. */
int  nut_measures(int food, NutMeasure *out, int max);

/* valores de grams gramos del alimento */
void nut_compute(int food, double grams, double out[NUT_NV]);

/* porcentaje de las calorías que aporta cada macronutriente (4, 9 y 4 kcal por gramo);
 * pct[0] proteína, pct[1] grasa, pct[2] carbohidratos. 0 si no hay calorías. */
int  nut_energy_split(const double v[NUT_NV], double pct[3]);

/* el plato */
void           nut_plate_add(int food, double qty, const char *measure, double grams);
void           nut_plate_remove(int i);
void           nut_plate_clear(void);
int            nut_plate_count(void);
const NutItem *nut_plate_item(int i);
void           nut_plate_total(double out[NUT_NV]);   /* suma lo conocido; NAN si de nada hay dato */
int            nut_plate_missing(int k);       /* porciones del plato sin dato de ese nutriente */

/* textos de la ventana de vitaminas y minerales: la cantidad con su unidad ("2.71 mg", o "—" sin
 * dato) y el porcentaje del valor diario ("15 %"). partial: falta algún dato, así que es un
 * mínimo y va con "≥" */
void nut_micro_amount(int k, double v, int partial, char *out, size_t sz);
void nut_micro_percent(int k, double v, int partial, char *out, size_t sz);
/* dirección del registro del alimento en la página del USDA; 0 si no tiene */
int  nut_source_url(int food, char *out, size_t sz);

/* ---------- método del plato ----------
 * El plato se compara con un modelo de plato saludable: la mitad de verduras, un cuarto de
 * proteínas y un cuarto de carbohidratos. Los modelos difieren en dónde van las menestras y la
 * fruta:
 *   - Minsa (Perú, Guías Alimentarias para la Población Peruana; también el de la ADA): las
 *     menestras van con los carbohidratos (cereales, granos andinos, menestras o tubérculos) y la
 *     fruta es acompañamiento, fuera del plato.
 *   - Harvard y Canadá: la fruta va con las verduras (la mitad del plato) y las menestras y los
 *     frutos secos con las proteínas.
 * Lácteos, grasas y azúcares quedan fuera del plato en los dos. La comparación es por peso; el
 * método original mide la superficie de un plato de 23 cm, así que es aproximada. */
enum { PLATE_VEG, PLATE_PROT, PLATE_CARB, PLATE_SIDE, PLATE_NPARTS };
enum { PLATE_MINSA, PLATE_HARVARD, PLATE_NMODELS };

const char *nut_plate_model(int model);          /* nombre del modelo (español; traducir con T) */
const char *nut_plate_part(int part);            /* "Verduras", "Proteínas"... (español) */
int         nut_plate_target(int part);          /* meta en %: 50, 25, 25 (0 para fuera del plato) */
int         nut_plate_part_of(const char *cls, int model);   /* parte del plato de una clase */

/* clase que corresponde a un alimento cuando la tabla no tiene la columna plato */
const char *nut_plate_class_guess(const char *name, const char *group);

typedef struct {
    double grams[PLATE_NPARTS];   /* gramos de cada parte */
    double on_plate;              /* gramos de las tres partes del plato */
    double pct[3];                /* % de cada parte dentro del plato */
    int    status[3];             /* -1 falta, 0 bien (±5 puntos), 1 sobra */
    double add[3];                /* gramos que faltan (> 0) o sobran (< 0) para equilibrar */
} NutPlateCheck;

/* analiza el plato con el modelo; 0 si no hay nada en las tres partes del plato */
int  nut_plate_check(int model, NutPlateCheck *out);

/* consejo de varias líneas, en el idioma de la interfaz */
void nut_plate_advice(int model, const NutPlateCheck *ck, char *out, size_t sz);

/* 1 si text contiene filter, sin distinguir mayúsculas ni tildes (filter vacío: siempre) */
int  text_search(const char *text, const char *filter);

/* número escrito por el usuario (acepta coma decimal); 1 si es válido y >= 0 */
int  nut_parse_qty(const char *s, double *out);

#endif
