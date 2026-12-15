/* constantes.h — datos de la ventana de constantes físicas (comunes a Windows y Linux).
 *
 * Las constantes están en la tabla datos/constantes.csv (columnas simbolo, nombre, valor,
 * unidad y grupo; valores CODATA 2022). Esta parte las lee, las filtra para la búsqueda y
 * guarda los cambios del editor (agregar, modificar, borrar) en el mismo .csv. En el
 * lenguaje se usan con constante("h"). */
#ifndef AMAZINGCALC_CONSTANTES_H
#define AMAZINGCALC_CONSTANTES_H

#include <stddef.h>

#include "calc.h"

/* campos de una constante, en el orden del editor */
enum { CF_SYM, CF_NAME, CF_VALUE, CF_UNIT, CF_GROUP, CF_N };

typedef struct {
    char   f[CF_N][128];   /* textos tal como están en la tabla (el valor con todas sus cifras) */
    char   en[CF_N][128];  /* gemelas en inglés (nombre_en, grupo_en); "" si no hay */
    double v;              /* valor numérico */
    int    row;            /* fila de la tabla (desde 0) */
} Const;

/* lee la tabla; 1 si se pudo (aunque esté vacía), si no 0 con el motivo en err */
int  const_load(Calc *c, char *err, size_t errsz);
void const_free(void);
int  const_count(void);
const Const *const_get(int i);

/* campo f en el idioma de la interfaz: en inglés, la gemela _en si la tiene; nombre y grupo
 * sin gemela pasan por T(). Es también lo que muestra y guarda el editor */
const char *const_text(const Const *k, int f);
/* grupo (en español, como lo da const_groups) en el idioma de la interfaz */
const char *const_group_text(const char *group);

/* grupos distintos en el orden de la tabla, en español (punteros válidos hasta el próximo const_load) */
int  const_groups(const char **out, int max);

/* 1 si la constante está en el grupo (NULL o "" = todos) y filter aparece en su nombre (en
 * español o traducido), su símbolo o su unidad, sin distinguir mayúsculas ni tildes */
int  const_match(int i, const char *group, const char *filter);

/* Guarda una constante: index = -1 agrega una nueva, si no modifica la constante index.
 * Comprueba los campos (símbolo sin espacios ni comillas y no repetido, nombre, valor numérico;
 * acepta coma decimal) y escribe el .csv. 1 si se guardó; si no, 0 con el motivo en err.
 * Con la interfaz en inglés, el nombre y el grupo se guardan en sus gemelas _en (una constante
 * nueva los recibe también en las columnas en español, que no pueden quedar vacías).
 * Después de guardar se vuelve a leer la tabla (los índices pueden cambiar). */
int  const_save(Calc *c, int index, const char *fields[CF_N], char *err, size_t errsz);

/* borra la constante index y guarda la tabla */
int  const_delete(Calc *c, int index, char *err, size_t errsz);

#endif
