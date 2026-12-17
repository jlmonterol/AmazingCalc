/*
 * tablavista.h - lo que la ventana Tablas muestra de una tabla (común a Windows y Linux):
 * qué filas se ven y en qué orden (buscar, filtrar por una columna, ordenar por una columna), y
 * el texto para copiar y pegar celdas con Excel (columnas separadas por tabuladores).
 *
 * La tabla no cambia: la vista es una lista de números de fila (map). La fila n de la lista
 * muestra la fila map[n] de la tabla.
 */
#ifndef TABLAVISTA_H
#define TABLAVISTA_H

#include <stddef.h>

#include "calc.h"

typedef struct {
    int *map;         /* filas de la tabla, en el orden en que se ven */
    int  n, cap;
    int  sort_col;    /* columna de la tabla por la que se ordena (-1: el orden guardado) */
    int  sort_desc;   /* 1: de mayor a menor */
    int  keep;        /* fila que se ve aunque no coincida con la búsqueda (la recién agregada), o -1 */
} TView;

void tv_init(TView *v);
void tv_free(TView *v);

/* arma la vista: las filas que coinciden con query en las columnas cols (o sólo en cols[fcol] si
 * fcol >= 0), ordenadas por v->sort_col. query: palabras que tienen que estar todas (en
 * cualquier columna, sin distinguir mayúsculas ni acentos, en los dos idiomas); si empieza con
 * '=', la celda tiene que ser igual al resto. Devuelve la cantidad de filas que se ven */
int  tv_build(TView *v, Calc *c, const char *table, const int *cols, int ncols, int fcol, const char *query);

/* posición en la vista de la fila row de la tabla, o -1 si no se ve */
int  tv_view_of(const TView *v, int row);

/* texto en minúsculas y sin acentos (para buscar y ordenar) */
void tv_fold(const char *s, char *out, size_t sz);

/* 1 si el texto es un número, con punto o coma decimal ("2,5"); en out queda con punto */
int  tv_number(const char *s, char *out, size_t sz);

/* texto para el portapapeles: las filas y columnas pedidas, separadas por tabuladores y saltos de
 * línea (header: con los títulos). Los números salen con coma decimal si comma. Liberar con free */
char *tv_copy_text(Calc *c, const char *table, const int *rows, int nrows, const int *cols, int ncols,
                   int lang, int comma, int header);

/* recorre un texto pegado (de Excel o de otra tabla): llama a cell(fila, columna, texto) por cada
 * celda. Devuelve la cantidad de filas */
int  tv_paste_each(const char *text, void (*cell)(int r, int col, const char *val, void *ud), void *ud);

#endif
