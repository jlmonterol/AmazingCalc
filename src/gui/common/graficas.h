/* graficas.h — gráficas de funciones: escalas, muestreo y análisis (comunes a Windows y Linux).
 *
 * Las ventanas sólo dibujan: este módulo calcula las marcas de los ejes (en múltiplos de π, en
 * grados o en números), los puntos de cada curva en píxeles, cortados donde la función no tiene
 * valor o salta (asíntotas de tan), y el análisis de la función: período, amplitud, desfase,
 * línea media, ceros, máximos, mínimos y asíntotas. Las funciones se calculan con el motor
 * (calc_fn_compile / calc_fn_eval). */
#ifndef AMAZINGCALC_GRAFICAS_H
#define AMAZINGCALC_GRAFICAS_H

#include <stddef.h>

#include "calc.h"

#define GRAPH_NF 4        /* funciones a la vez: y1 a y4 */
#define GRAPH_MAX_ASYM 64

extern const unsigned GRAPH_COLORS[GRAPH_NF];   /* 0xRRGGBB, visibles en los tres temas */

/* lo que se ve: x de x0 a x1 e y de y0 a y1; deg = 1 si x está en grados */
typedef struct { double x0, x1, y0, y1; int deg; } GraphView;

void graph_view_default(GraphView *v, int deg);   /* x de -2π a 2π (o -360° a 360°), y de -3 a 3 */

/* de unidades a píxeles y al revés (w y h: tamaño del área de dibujo) */
double graph_px(const GraphView *v, int w, double x);
double graph_py(const GraphView *v, int h, double y);
double graph_ux(const GraphView *v, int w, double px);
double graph_uy(const GraphView *v, int h, double py);

/* acerca (factor < 1) o aleja (> 1) alrededor de un punto: fx, fy de 0 a 1 desde la esquina
 * superior izquierda; mueve la vista dx, dy píxeles */
void graph_zoom(GraphView *v, double fx, double fy, double factor);
void graph_zoom_axis(GraphView *v, int axis_x, double f, double factor);   /* sólo un eje */
void graph_pan(GraphView *v, double dx, double dy, int w, int h);

/* marcas de un eje: valor y rótulo ("3π/2", "90°", "0.5") */
typedef struct { double v; char label[24]; } GraphTick;
typedef enum { GAX_NUM, GAX_PI, GAX_DEG } GraphAxis;
int  graph_ticks(double lo, double hi, double pixels, GraphAxis kind, GraphTick *out, int max);

/* curva en píxeles: tramos continuos (seg[i] es el primer punto del tramo i) y las x de las
 * asíntotas visibles, para dibujarlas punteadas */
typedef struct { float x, y; } GraphPt;
typedef struct {
    GraphPt *pt;   int n, cap;
    int     *seg;  int nseg, capseg;
    double   asym[GRAPH_MAX_ASYM];  int nasym;
} GraphCurve;
int  graph_sample(Calc *c, CalcFn *f, const GraphView *v, int w, int h, GraphCurve *out);   /* 0 si falta memoria */
void graph_curve_free(GraphCurve *cv);

/* alto que muestra bien las funciones en el ancho de la vista (deja fuera los picos de tan) */
void graph_auto_y(Calc *c, CalcFn *const *f, int nf, GraphView *v);

/* número para mostrar ("2.3562", "-1", "1e-7"); y una x: "3π/4 ≈ 2.3562" o "90°" */
void graph_num(double v, char *out, size_t sz);
void graph_x_text(double x, int deg, char *out, size_t sz);
/* lee lo escrito en un campo de la vista ("-2pi", "360"); 0 si no es un número */
int  graph_parse(Calc *c, const char *text, double *out);

/* análisis de la función en la vista, en varias líneas, en el idioma de la interfaz */
void graph_analyze(Calc *c, CalcFn *f, const GraphView *v, char *out, size_t sz);

/* expresión del modelo A·fn(B·x + C) + D (fn: 0 sin, 1 cos, 2 tan); los campos pueden ser
 * expresiones ("pi/4"); un campo vacío vale lo neutro (A = B = 1, C = D = 0) */
void graph_model_expr(int fn, const char *a, const char *b, const char *c, const char *d, char *out, size_t sz);

#endif
