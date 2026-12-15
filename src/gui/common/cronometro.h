/* cronometro.h — cronómetro, cuenta regresiva y hora actual del modo Tiempo (comunes a Windows
 * y Linux).
 *
 * Es sólo la lógica: la interfaz pasa la hora del reloj del sistema en milisegundos (un reloj
 * que no retrocede) y refresca la pantalla mientras corre. Comportamiento:
 *   inicio   pone en marcha el cronómetro desde lo acumulado (o sigue mostrando después de
 *            "vuelta"); si está en cuenta regresiva parada, la reanuda;
 *   parar    lo detiene; inicio sigue desde ahí;
 *   vuelta   congela la pantalla sin detenerlo (para anotar o guardar un tiempo parcial);
 *   cero     lo detiene y lo pone en cero;
 *   cuenta   cuenta hacia atrás desde el tiempo dado (lo escrito o lo mostrado) hasta cero;
 *   ahora    pone la hora local actual; con inicio a continuación queda un reloj.
 * Los tiempos se miden en milisegundos; en la calculadora se usan en horas (modo h:m:s). */
#ifndef AMAZINGCALC_CRONOMETRO_H
#define AMAZINGCALC_CRONOMETRO_H

#include <stddef.h>

typedef enum { WATCH_STOPPED, WATCH_RUNNING, WATCH_LAP } WatchState;

typedef struct {
    WatchState state;
    int        countdown;   /* 1: cuenta hacia atrás */
    double     base_ms;     /* tiempo acumulado (o restante, en la cuenta regresiva) al arrancar */
    double     start_ms;    /* reloj del sistema al arrancar */
    double     lap_ms;      /* tiempo congelado por "vuelta" */
    int        finished;    /* la cuenta regresiva llegó a cero (la interfaz avisa una vez) */
} Watch;

void   watch_init(Watch *w);
void   watch_start(Watch *w, double now_ms);
void   watch_stop(Watch *w, double now_ms);
void   watch_lap(Watch *w, double now_ms);
void   watch_reset(Watch *w);
void   watch_count(Watch *w, double from_ms, double now_ms);   /* cuenta regresiva desde from_ms */
void   watch_set(Watch *w, double ms);                         /* "ahora": fija el tiempo, parado */

/* tiempo actual del cronómetro (el real, aunque la pantalla esté congelada por "vuelta");
 * la cuenta regresiva se detiene sola en cero y marca finished */
double watch_elapsed(Watch *w, double now_ms);
/* lo que muestra la pantalla: el tiempo congelado en "vuelta", si no watch_elapsed */
double watch_shown(Watch *w, double now_ms);
/* 1 si la pantalla cambia sola (hay que refrescarla con un temporizador) */
int    watch_ticking(const Watch *w);

/* "1:02:03.45" (horas sin límite, minutos y segundos con centésimas) */
void   watch_format(double ms, char *out, size_t sz);
/* milisegundos de la hora local h:m:s.ms */
double watch_clock_ms(int h, int m, int s, int ms);

/* estado para la barra de estado: "", "en marcha", "vuelta", "parado", "cuenta atrás"... (español) */
const char *watch_state_text(const Watch *w);

#endif
