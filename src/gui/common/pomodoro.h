/* pomodoro.h — técnica Pomodoro: períodos de estudio y de descanso (común a Windows y Linux).
 *
 * Es sólo la lógica: la interfaz pasa la hora de un reloj que no retrocede, en milisegundos.
 * Un Pomodoro es: estudio, descanso, estudio, descanso... (cycles estudios) y, después del
 * último estudio, el descanso final en lugar del corto.
 *
 * Cuando un período termina, pomo_tick devuelve 1 una sola vez y el reloj queda detenido
 * (waiting): la interfaz toca el sonido y muestra el aviso, y el período siguiente empieza con
 * pomo_next, para no perder tiempo de descanso ni de estudio mientras nadie ha visto el aviso. */
#ifndef AMAZINGCALC_POMODORO_H
#define AMAZINGCALC_POMODORO_H

#include <stddef.h>
#include <stdio.h>

typedef enum { POMO_IDLE, POMO_STUDY, POMO_BREAK, POMO_FINAL } PomoPhase;

/* minutos de estudio, de descanso y de descanso final (0 = sin él), y cantidad de ciclos */
typedef struct { int study, rest, cycles, final_rest; } PomoConfig;

/* límites de cada campo, para los cuadros de la ventana */
enum { POMO_MAX_STUDY = 240, POMO_MAX_REST = 120, POMO_MAX_CYCLES = 20, POMO_MAX_FINAL = 240 };

typedef struct {
    PomoConfig cfg;       /* con la que empezó */
    PomoPhase  phase;     /* período actual; POMO_IDLE: no hay Pomodoro en marcha */
    int        cycle;     /* ciclo actual, desde 1 */
    int        studied;   /* estudios terminados (los saltados no cuentan) */
    int        running;   /* 1: el tiempo corre; 0: en pausa o esperando */
    int        waiting;   /* 1: el período terminó y falta empezar el siguiente */
    double     left_ms;   /* lo que faltaba al arrancar o al pausar */
    double     start_ms;  /* reloj al arrancar */
} Pomo;

extern PomoConfig pomo_cfg;            /* la elegida por el usuario (se guarda en ventana.ini) */

void   pomo_config_fix(PomoConfig *c);             /* lleva cada valor a sus límites */
int    pomo_total_minutes(const PomoConfig *c);    /* duración de todo el Pomodoro */
int    pomo_config_line(const char *line);         /* 1 si era la línea pomodoro=... de ventana.ini */
void   pomo_config_write(char *buf, size_t sz);   /* agrega la línea pomodoro=... al texto buf */

void   pomo_start(Pomo *p, const PomoConfig *c, double now);   /* empieza el primer estudio */
void   pomo_pause(Pomo *p, double now);
void   pomo_resume(Pomo *p, double now);
void   pomo_stop(Pomo *p);                         /* lo detiene por completo */
double pomo_left(const Pomo *p, double now);       /* ms que faltan del período */
double pomo_done_part(const Pomo *p, double now);  /* parte del período ya hecha, de 0 a 1 */
int    pomo_tick(Pomo *p, double now);             /* 1 (una vez) cuando el período termina */
PomoPhase pomo_upcoming(const Pomo *p);            /* lo que sigue; POMO_IDLE si ya es el final */
int    pomo_next(Pomo *p, double now);             /* empieza lo que sigue (también para saltar el
                                                      período actual); 0 si el Pomodoro terminó */

/* textos en el idioma de la interfaz */
void   pomo_clock(double ms, char *out, size_t sz);           /* "24:59" (o "1:05:00") */
void   pomo_state(const Pomo *p, char *out, size_t sz);       /* "Estudio 2 de 4" */
void   pomo_title(const Pomo *p, double now, char *out, size_t sz);   /* "24:59 · Estudio 2 de 4 — " o "" */
void   pomo_summary(const PomoConfig *c, char *out, size_t sz);       /* duración de lo elegido */
void   pomo_finished_title(const Pomo *p, char *out, size_t sz);      /* "Terminó el estudio 2 de 4" */
void   pomo_finished_text(const Pomo *p, char *out, size_t sz);       /* lo hecho y lo que sigue */
const char *pomo_next_button(const Pomo *p);      /* rótulo del botón del aviso (español) */

/* sonidos: un archivo .wav en memoria (liberar con free). Al terminar un estudio, tres
 * campanadas que bajan; al terminar un descanso, dos llamadas rápidas que suben. */
typedef enum { POMO_SND_STUDY_END, POMO_SND_REST_END } PomoSound;
unsigned char *pomo_wav(PomoSound s, size_t *len);

#endif
