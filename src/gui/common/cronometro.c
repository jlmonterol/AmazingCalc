/* cronometro.c — lógica del cronómetro del modo Tiempo (ver cronometro.h). */
#include "cronometro.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

void watch_init(Watch *w)
{
    memset(w, 0, sizeof *w);
    w->state = WATCH_STOPPED;
}

double watch_elapsed(Watch *w, double now_ms)
{
    if (w->state == WATCH_STOPPED) return w->base_ms;
    double d = now_ms - w->start_ms;
    if (d < 0) d = 0;
    if (!w->countdown) return w->base_ms + d;
    double left = w->base_ms - d;
    if (left <= 0) {   /* llegó a cero: se detiene ahí */
        w->base_ms = 0;
        w->state = WATCH_STOPPED;
        w->finished = 1;
        return 0;
    }
    return left;
}

double watch_shown(Watch *w, double now_ms)
{
    double e = watch_elapsed(w, now_ms);
    return w->state == WATCH_LAP ? w->lap_ms : e;
}

int watch_ticking(const Watch *w) { return w->state == WATCH_RUNNING; }

void watch_start(Watch *w, double now_ms)
{
    if (w->state == WATCH_LAP) { w->state = WATCH_RUNNING; return; }   /* la pantalla sigue al reloj */
    if (w->state == WATCH_RUNNING) return;
    if (w->countdown && w->base_ms <= 0) w->countdown = 0;   /* terminada: inicio cronometra desde cero */
    w->start_ms = now_ms;
    w->finished = 0;
    w->state = WATCH_RUNNING;
}

void watch_stop(Watch *w, double now_ms)
{
    if (w->state == WATCH_STOPPED) return;
    double e = watch_elapsed(w, now_ms);
    w->base_ms = e;
    w->state = WATCH_STOPPED;
}

void watch_lap(Watch *w, double now_ms)
{
    if (w->state == WATCH_STOPPED) return;
    w->lap_ms = watch_elapsed(w, now_ms);
    if (w->state == WATCH_RUNNING) w->state = WATCH_LAP;   /* vuelta otra vez: nuevo tiempo parcial */
}

void watch_reset(Watch *w)
{
    watch_init(w);
}

void watch_count(Watch *w, double from_ms, double now_ms)
{
    watch_init(w);
    if (!(from_ms > 0)) return;
    w->countdown = 1;
    w->base_ms = from_ms;
    w->start_ms = now_ms;
    w->state = WATCH_RUNNING;
}

void watch_set(Watch *w, double ms)
{
    watch_init(w);
    w->base_ms = ms > 0 ? ms : 0;
}

void watch_format(double ms, char *out, size_t sz)
{
    if (!(ms >= 0)) ms = 0;
    long long cs = (long long)floor(ms / 10.0 + 1e-9);   /* centésimas, sin redondear hacia arriba */
    long long h = cs / 360000, m = cs / 6000 % 60, s = cs / 100 % 60, c = cs % 100;
    snprintf(out, sz, "%lld:%02lld:%02lld.%02lld", h, m, s, c);
}

double watch_clock_ms(int h, int m, int s, int ms)
{
    return ((h * 60.0 + m) * 60.0 + s) * 1000.0 + ms;
}

const char *watch_state_text(const Watch *w)
{
    if (w->finished && w->state == WATCH_STOPPED) return "cuenta terminada";
    switch (w->state) {
    case WATCH_RUNNING: return w->countdown ? "cuenta atrás" : "cronómetro en marcha";
    case WATCH_LAP:     return "vuelta (sigue en marcha)";
    default:            return w->base_ms > 0 ? "cronómetro parado" : "";
    }
}
