/* periodica.h — datos y disposición de las ventanas gráficas Herramientas > Tabla periódica y
 * Herramientas > Partículas elementales, comunes a las interfaces Win32 y GTK. Los datos salen de las
 * tablas datos/elementos.csv y datos/particulas.csv (las mismas de buscar(...)); aquí sólo se
 * decide dónde va cada uno, su color y qué muestra su ficha de datos.
 *
 * Tabla periódica: 18 columnas (grupos) y 10 filas: los períodos 1-7, una fila de separación y
 * las filas de los lantánidos (La-Yb) y actínidos (Ac-No), que en elementos.csv no tienen grupo.
 * Lu y Lr están en el grupo 3, como recomienda la IUPAC.
 *
 * Partículas: una cuadrícula de PP_COLS x PP_ROWS círculos en secciones (quarks, leptones,
 * bosones, bariones, mesones). Las partículas que no están en la disposición (filas que el
 * usuario agregó a particulas.csv) van en la última fila, "otras". */
#ifndef AMAZINGCALC_PERIODICA_H
#define AMAZINGCALC_PERIODICA_H

#include <stddef.h>
#include "calc.h"

/* ---------- ficha de datos (la ventana que se abre al hacer clic) ---------- */

#define DET_ROWS 28

typedef struct {
    char label[64];     /* nombre del dato, ya traducido */
    char value[200];    /* valor como se muestra */
    char insert[64];    /* lo que se inserta en la calculadora al elegirlo ("" = nada) */
} DetRow;

typedef struct Detail {
    char     big[24];       /* símbolo grande */
    char     corner[16];    /* número arriba a la izquierda (Z), o "" */
    char     title[80];     /* nombre */
    char     subtitle[120]; /* categoría o tipo */
    char     window[120];   /* título de la ventana */
    unsigned color;         /* color de fondo del símbolo, 0xRRGGBB */
    int      circle;        /* 1 = símbolo en un círculo (partículas), 0 = cuadrado (elementos) */
    int      radioactive;   /* 1 = se dibuja el símbolo de radiactividad */
    int      nrows;
    DetRow   rows[DET_ROWS];
} Detail;

/* texto de todas las filas de la ficha (para copiar); devuelve out */
char *det_text(const Detail *d, char *out, size_t sz);

/* ---------- tabla periódica ---------- */

#define PT_COLS 18
#define PT_ROWS 10
#define PT_MAX  130

typedef struct {
    int  z, group, period;   /* número atómico; grupo 0 = lantánido o actínido */
    int  radioactive;        /* 1 = no tiene isótopos estables (columna radiactivo) */
    char sym[4], name[40], name_en[40], mass[24], block[4], cat[40], state[24], en[16];
    char conf[64], radius[16], ion[16], aff[16], ox[64], melt[16], boil[16], dens[24], disc[24];
    char cat_en[40], state_en[24], disc_en[24];   /* gemelas en inglés ("" = igual que en español) */
} PtElement;

/* lee la tabla "elementos"; devuelve cuántos elementos leyó (0 y err si no se pudo) */
int pt_load(Calc *c, PtElement *el, int max, char *err, size_t errsz);

/* nombre en el idioma de la interfaz (el español si la tabla no tiene nombre_en) */
const char *pt_name(const PtElement *e);

/* fila (0-9) y columna (0-17) del elemento en la cuadrícula; 0 si no tiene lugar */
int pt_place(const PtElement *e, int *row, int *col);

/* categorías en el orden de la leyenda (nombres en español, como en el CSV; traducir con T) */
#define PT_NCATS 11
const char *pt_category(int i);

/* color de fondo de la categoría, 0xRRGGBB (dark: versión oscura para los temas oscuros) */
unsigned pt_color(const char *cat, int dark);

/* texto para insertar en la calculadora: la masa, o la búsqueda en la tabla (formula = 1) */
void pt_insert_text(const PtElement *e, int formula, char *out, size_t sz);

/* ficha con todos los datos del elemento */
void pt_detail(const PtElement *e, int dark, Detail *d);

/* ---------- partículas ---------- */

#define PP_COLS 12
#define PP_ROWS 8      /* la fila 7 es la de "otras" */
#define PP_MAX  80

typedef struct {
    char sym[16], sign[24], name[48], name_en[48], type[32], type_en[32], gen[8];
    char mass[24], charge[12], spin[12], life[24], mu[24], mu_unit[16], edm[24];
    char anti[24], quarks[64], note[200], note_en[200];
    char life_en[24];   /* vida_s_en: "stable" donde vida_s es "estable" */
    int  row, col;   /* lugar en la cuadrícula */
} PpParticle;

/* lee la tabla "particulas" y les da lugar; devuelve cuántas leyó (0 y err si no se pudo) */
int pp_load(Calc *c, PpParticle *p, int max, char *err, size_t errsz);

/* secciones de la cuadrícula, con su rectángulo en celdas (nombres en español; traducir con T) */
#define PP_NSECTIONS 7
const char *pp_section(int i, int *col0, int *row0, int *col1, int *row1);

/* sección de la celda (col, row), o -1; franjas de título que hay antes de la fila row (cada
 * fila en que empieza una sección lleva encima una franja para los títulos) */
int pp_section_of(int col, int row);
int pp_bands_before(int row);

/* tipos en el orden de la leyenda, como en el CSV (traducir con T) */
#define PP_NTYPES 6
const char *pp_type(int i);
unsigned pp_color(const char *type, int dark);

/* el signo que se dibuja: el de la partícula o el de su antipartícula (anti = 1) */
const char *pp_sign(const PpParticle *p, int anti);

/* resumen de una línea: nombre, masa, carga y espín */
void pp_summary(const PpParticle *p, int anti, char *out, size_t sz);

/* ficha con todos los datos (de la antipartícula si anti = 1) */
void pp_detail(const PpParticle *p, int anti, int dark, Detail *d);

#endif
