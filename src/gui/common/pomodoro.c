/* pomodoro.c — lógica, textos y sonidos del Pomodoro (ver pomodoro.h). */
#include "pomodoro.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "textos.h"

PomoConfig pomo_cfg = { 25, 5, 4, 15 };

static int clamp(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

void pomo_config_fix(PomoConfig *c)
{
    c->study = clamp(c->study, 1, POMO_MAX_STUDY);
    c->rest = clamp(c->rest, 1, POMO_MAX_REST);
    c->cycles = clamp(c->cycles, 1, POMO_MAX_CYCLES);
    c->final_rest = clamp(c->final_rest, 0, POMO_MAX_FINAL);
}

int pomo_total_minutes(const PomoConfig *c)
{
    return c->study * c->cycles + c->rest * (c->cycles - 1) + c->final_rest;
}

int pomo_config_line(const char *line)
{
    if (strncmp(line, "pomodoro=", 9) != 0) return 0;
    PomoConfig c;
    if (sscanf(line + 9, "%d,%d,%d,%d", &c.study, &c.rest, &c.cycles, &c.final_rest) == 4) {
        pomo_config_fix(&c);
        pomo_cfg = c;
    }
    return 1;
}

void pomo_config_write(char *buf, size_t sz)
{
    size_t n = strlen(buf);
    if (n < sz) snprintf(buf + n, sz - n, "pomodoro=%d,%d,%d,%d\n", pomo_cfg.study, pomo_cfg.rest, pomo_cfg.cycles, pomo_cfg.final_rest);
}

/* duración de un período, en ms */
static double phase_ms(const PomoConfig *c, PomoPhase ph)
{
    int m = ph == POMO_STUDY ? c->study : ph == POMO_BREAK ? c->rest : ph == POMO_FINAL ? c->final_rest : 0;
    return m * 60000.0;
}

static void begin(Pomo *p, PomoPhase ph, double now)
{
    p->phase = ph;
    p->left_ms = phase_ms(&p->cfg, ph);
    p->start_ms = now;
    p->running = 1;
    p->waiting = 0;
}

void pomo_start(Pomo *p, const PomoConfig *c, double now)
{
    memset(p, 0, sizeof *p);
    p->cfg = *c;
    pomo_config_fix(&p->cfg);
    p->cycle = 1;
    begin(p, POMO_STUDY, now);
}

void pomo_stop(Pomo *p) { memset(p, 0, sizeof *p); }

double pomo_left(const Pomo *p, double now)
{
    if (!p->running) return p->left_ms;
    double d = now - p->start_ms, left = p->left_ms - (d > 0 ? d : 0);
    return left > 0 ? left : 0;
}

double pomo_done_part(const Pomo *p, double now)
{
    double all = phase_ms(&p->cfg, p->phase);
    return all > 0 ? 1 - pomo_left(p, now) / all : 0;
}

void pomo_pause(Pomo *p, double now)
{
    if (!p->running) return;
    p->left_ms = pomo_left(p, now);
    p->running = 0;
}

void pomo_resume(Pomo *p, double now)
{
    if (p->phase == POMO_IDLE || p->running || p->waiting) return;
    p->start_ms = now;
    p->running = 1;
}

int pomo_tick(Pomo *p, double now)
{
    if (!p->running || pomo_left(p, now) > 0) return 0;
    p->left_ms = 0;
    p->running = 0;
    p->waiting = 1;
    if (p->phase == POMO_STUDY) p->studied++;
    return 1;
}

PomoPhase pomo_upcoming(const Pomo *p)
{
    if (p->phase == POMO_BREAK) return POMO_STUDY;
    if (p->phase != POMO_STUDY) return POMO_IDLE;
    if (p->cycle < p->cfg.cycles) return POMO_BREAK;
    return p->cfg.final_rest > 0 ? POMO_FINAL : POMO_IDLE;
}

int pomo_next(Pomo *p, double now)
{
    PomoPhase n = pomo_upcoming(p);
    if (n == POMO_IDLE) { pomo_stop(p); return 0; }
    if (n == POMO_STUDY) p->cycle++;
    begin(p, n, now);
    return 1;
}

/* ---------- textos ---------- */

void pomo_clock(double ms, char *out, size_t sz)
{
    long s = (long)ceil(ms / 1000.0 - 1e-6);   /* hacia arriba: 25:00 al empezar y 0:00 sólo al final */
    if (s < 0) s = 0;
    if (s >= 3600) snprintf(out, sz, "%ld:%02ld:%02ld", s / 3600, s / 60 % 60, s % 60);
    else snprintf(out, sz, "%ld:%02ld", s / 60, s % 60);
}

void pomo_state(const Pomo *p, char *out, size_t sz)
{
    switch (p->phase) {
    case POMO_STUDY: snprintf(out, sz, T("Estudio %d de %d"), p->cycle, p->cfg.cycles); break;
    case POMO_BREAK: snprintf(out, sz, T("Descanso %d de %d"), p->cycle, p->cfg.cycles - 1); break;
    case POMO_FINAL: snprintf(out, sz, "%s", T("Descanso final")); break;
    default:         snprintf(out, sz, "%s", T("Listo para empezar")); break;
    }
}

void pomo_title(const Pomo *p, double now, char *out, size_t sz)
{
    if (sz) out[0] = 0;
    if (p->phase == POMO_IDLE) return;
    char t[32], s[96];
    pomo_clock(pomo_left(p, now), t, sizeof t);
    pomo_state(p, s, sizeof s);
    snprintf(out, sz, "%s · %s%s — ", t, s, p->running || p->waiting ? "" : T(" (en pausa)"));
}

void pomo_summary(const PomoConfig *c, char *out, size_t sz)
{
    int m = pomo_total_minutes(c), st = c->study * c->cycles;
    snprintf(out, sz, T("Duración total: %d h %02d min, con %d h %02d min de estudio."), m / 60, m % 60, st / 60, st % 60);
}

void pomo_finished_title(const Pomo *p, char *out, size_t sz)
{
    switch (p->phase) {
    case POMO_STUDY: snprintf(out, sz, T("Terminó el estudio %d de %d"), p->cycle, p->cfg.cycles); break;
    case POMO_BREAK: snprintf(out, sz, T("Terminó el descanso %d de %d"), p->cycle, p->cfg.cycles - 1); break;
    default:         snprintf(out, sz, "%s", T("Terminó el descanso final")); break;
    }
}

void pomo_finished_text(const Pomo *p, char *out, size_t sz)
{
    int n = snprintf(out, sz, T("Ciclos de estudio completados: %d de %d (%d min)."), p->studied, p->cfg.cycles,
                     p->studied * p->cfg.study);
    if (n < 0 || (size_t)n >= sz) return;
    out += n;
    sz -= (size_t)n;
    switch (pomo_upcoming(p)) {
    case POMO_STUDY: snprintf(out, sz, T("\n\nSigue: estudio %d de %d, %d min."), p->cycle + 1, p->cfg.cycles, p->cfg.study); break;
    case POMO_BREAK: snprintf(out, sz, T("\n\nSigue: descanso de %d min."), p->cfg.rest); break;
    case POMO_FINAL: snprintf(out, sz, T("\n\nSigue: descanso final de %d min."), p->cfg.final_rest); break;
    default:         snprintf(out, sz, "%s", T("\n\n¡Pomodoro completo! Buen trabajo.")); break;
    }
}

const char *pomo_next_button(const Pomo *p)
{
    switch (pomo_upcoming(p)) {
    case POMO_STUDY: return "&Empezar estudio";
    case POMO_BREAK: case POMO_FINAL: return "&Empezar descanso";
    default: return "Aceptar";
    }
}

/* ---------- sonidos ---------- */

typedef struct { double at, freq, len; } Note;   /* segundo en que empieza, Hz y duración */

static void put32(unsigned char *b, unsigned v) { for (int i = 0; i < 4; i++) b[i] = (unsigned char)(v >> (8 * i)); }
static void put16(unsigned char *b, unsigned v) { b[0] = (unsigned char)v; b[1] = (unsigned char)(v >> 8); }

unsigned char *pomo_wav(PomoSound snd, size_t *len)
{
    static const Note STUDY_END[] = { { 0, 783.99, 1.1 }, { 0.45, 659.26, 1.1 }, { 0.9, 523.25, 1.7 } };   /* sol mi do */
    static const Note REST_END[] = {
        { 0, 659.26, 0.16 }, { 0.15, 783.99, 0.16 }, { 0.30, 1046.50, 0.35 },   /* mi sol do', dos veces */
        { 0.75, 659.26, 0.16 }, { 0.90, 783.99, 0.16 }, { 1.05, 1046.50, 0.6 },
    };
    const Note *n = snd == POMO_SND_STUDY_END ? STUDY_END : REST_END;
    int count = snd == POMO_SND_STUDY_END ? 3 : 6;
    const unsigned rate = 22050;
    const double pi = 3.14159265358979;
    unsigned samples = (unsigned)((n[count - 1].at + n[count - 1].len + 0.05) * rate);
    unsigned data = samples * 2;
    unsigned char *w = malloc(44 + data);
    if (!w) return NULL;
    memcpy(w, "RIFF", 4);  put32(w + 4, 36 + data);
    memcpy(w + 8, "WAVEfmt ", 8);
    put32(w + 16, 16);  put16(w + 20, 1);  put16(w + 22, 1);        /* PCM, un canal */
    put32(w + 24, rate);  put32(w + 28, rate * 2);  put16(w + 32, 2);  put16(w + 34, 16);
    memcpy(w + 36, "data", 4);  put32(w + 40, data);
    for (unsigned i = 0; i < samples; i++) {
        double t = (double)i / rate, v = 0;
        for (int k = 0; k < count; k++) {
            double u = t - n[k].at;
            if (u < 0 || u >= n[k].len) continue;
            /* entrada de 5 ms y caída hasta cero, para que no haga clic */
            double env = (u < 0.005 ? u / 0.005 : 1) * exp(-3 * u / n[k].len) * (1 - u / n[k].len);
            v += env * (sin(2 * pi * n[k].freq * u) + 0.35 * sin(4 * pi * n[k].freq * u) + 0.12 * sin(6 * pi * n[k].freq * u));
        }
        v *= 0.38;
        if (v > 1) v = 1;
        if (v < -1) v = -1;
        put16(w + 44 + 2 * i, (unsigned)(int)(v * 32000) & 0xFFFF);
    }
    *len = 44 + data;
    return w;
}
