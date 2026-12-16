/* graficas.c — escalas, muestreo y análisis de las gráficas (ver graficas.h). */
#include "graficas.h"

#include <ctype.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "textos.h"

#define PI 3.14159265358979323846
#define HUGE_Y 1e14   /* tan(π/2) da 1.6e16: un punto justo en la asíntota se toma como sin valor */

const unsigned GRAPH_COLORS[GRAPH_NF] = { 0x1f77d4, 0xe0453a, 0x2aa34a, 0xc27c0e };

void graph_view_default(GraphView *v, int deg)
{
    v->deg = deg;
    v->x0 = deg ? -360 : -2 * PI;
    v->x1 = -v->x0;
    v->y0 = -3;
    v->y1 = 3;
}

double graph_px(const GraphView *v, int w, double x) { return (x - v->x0) / (v->x1 - v->x0) * w; }
double graph_py(const GraphView *v, int h, double y) { return (v->y1 - y) / (v->y1 - v->y0) * h; }
double graph_ux(const GraphView *v, int w, double px) { return v->x0 + px / (w > 0 ? w : 1) * (v->x1 - v->x0); }
double graph_uy(const GraphView *v, int h, double py) { return v->y1 - py / (h > 0 ? h : 1) * (v->y1 - v->y0); }

/* un eje entre lo y hi acercado alrededor de la fracción f */
static void zoom_range(double *lo, double *hi, double f, double factor)
{
    double span = *hi - *lo, at = *lo + f * span, ns = span * factor;
    if (ns < 1e-9 || ns > 1e9) return;
    *lo = at - f * ns;
    *hi = *lo + ns;
}

void graph_zoom(GraphView *v, double fx, double fy, double factor)
{
    zoom_range(&v->x0, &v->x1, fx, factor);
    zoom_range(&v->y0, &v->y1, 1 - fy, factor);
}

void graph_zoom_axis(GraphView *v, int axis_x, double f, double factor)
{
    if (axis_x) zoom_range(&v->x0, &v->x1, f, factor);
    else zoom_range(&v->y0, &v->y1, 1 - f, factor);
}

void graph_pan(GraphView *v, double dx, double dy, int w, int h)
{
    double ux = dx / (w > 0 ? w : 1) * (v->x1 - v->x0), uy = dy / (h > 0 ? h : 1) * (v->y1 - v->y0);
    v->x0 -= ux;
    v->x1 -= ux;
    v->y0 += uy;
    v->y1 += uy;
}

/* ---------- números ---------- */

void graph_num(double v, char *out, size_t sz)
{
    if (fabs(v) < 1e-12) v = 0;
    char buf[48];
    if (v != 0 && (fabs(v) >= 1e7 || fabs(v) < 1e-4)) snprintf(buf, sizeof buf, "%.4g", v);
    else {
        snprintf(buf, sizeof buf, "%.4f", v);
        char *p = buf + strlen(buf) - 1;   /* sin ceros de más: 2.5000 -> 2.5, 3.0000 -> 3 */
        while (*p == '0') *p-- = '\0';
        if (*p == '.') *p = '\0';
        if (!strcmp(buf, "-0")) strcpy(buf, "0");
    }
    snprintf(out, sz, "%s", buf);
}

/* v como fracción de π con denominador 1, 2, 3, 4, 6 o 12: "3π/4", "-π", "0"; 0 si no lo es */
static int pi_text(double v, char *out, size_t sz)
{
    static const int DEN[] = { 1, 2, 3, 4, 6, 12 };
    double q = v / PI;
    if (fabs(q) > 1e6) return 0;
    for (size_t i = 0; i < sizeof DEN / sizeof DEN[0]; i++) {
        double num = q * DEN[i];
        long k = lround(num);
        if (fabs(num - k) > 1e-7 * (fabs(num) > 1 ? fabs(num) : 1)) continue;
        if (k == 0) { snprintf(out, sz, "0"); return 1; }
        char nb[24] = "";
        if (labs(k) != 1) snprintf(nb, sizeof nb, "%ld", labs(k));
        if (DEN[i] == 1) snprintf(out, sz, "%s%sπ", k < 0 ? "-" : "", nb);
        else snprintf(out, sz, "%s%sπ/%d", k < 0 ? "-" : "", nb, DEN[i]);
        return 1;
    }
    return 0;
}

void graph_x_text(double x, int deg, char *out, size_t sz)
{
    char n[48], p[32];
    graph_num(x, n, sizeof n);
    if (deg) snprintf(out, sz, "%s°", n);
    else if (pi_text(x, p, sizeof p) && strcmp(p, "0") != 0) snprintf(out, sz, "%s ≈ %s", p, n);
    else snprintf(out, sz, "%s", n);
}

/* el período o paso en forma corta: "2π", "360°", "2.5" */
static void step_text(double t, int deg, char *out, size_t sz)
{
    char n[48];
    graph_num(t, n, sizeof n);
    if (deg) snprintf(out, sz, "%s°", n);
    else if (!pi_text(t, out, sz)) snprintf(out, sz, "%s", n);
}

int graph_parse(Calc *c, const char *text, double *out)
{
    char err[160];
    CalcFn *f = calc_fn_compile(c, text, ANG_RAD, err, sizeof err);
    if (!f) return 0;
    cnum v;
    int ok = calc_fn_eval(c, f, 0, &v);
    calc_fn_free(f);
    if (ok) *out = v;
    return ok;
}

/* ---------- marcas de los ejes ---------- */

int graph_ticks(double lo, double hi, double pixels, GraphAxis kind, GraphTick *out, int max)
{
    double span = hi - lo;
    if (!(span > 0) || pixels < 10) return 0;
    double want = span / (pixels / (kind == GAX_NUM ? 60.0 : 70.0));   /* paso mínimo */
    double step = 0;
    if (kind == GAX_PI) {
        static const double F[] = { 1.0 / 12, 1.0 / 6, 1.0 / 4, 1.0 / 2, 1, 2, 4, 5, 10, 20, 50, 100 };
        for (size_t i = 0; i < sizeof F / sizeof F[0] && !step; i++) if (F[i] * PI >= want) step = F[i] * PI;
        if (!step || want < PI / 12) { kind = GAX_NUM; step = 0; }   /* muy lejos o muy cerca: números */
    } else if (kind == GAX_DEG) {
        static const double F[] = { 1, 5, 10, 15, 30, 45, 90, 180, 360, 720, 1800, 3600 };
        for (size_t i = 0; i < sizeof F / sizeof F[0] && !step; i++) if (F[i] >= want) step = F[i];
        if (!step) kind = GAX_NUM;          /* muy lejos: números */
        else if (want < 1) step = 0;        /* muy cerca: fracciones de grado */
    }
    int decimals = 0;
    if (!step) {   /* 1, 2 o 5 por una potencia de 10 */
        double p = pow(10, floor(log10(want)));
        step = want <= p ? p : want <= 2 * p ? 2 * p : want <= 5 * p ? 5 * p : 10 * p;
        decimals = step < 1 ? (int)ceil(-log10(step) - 1e-9) : 0;
    }
    int n = 0;
    double first = ceil(lo / step - 1e-9);
    for (double k = first; n < max; k++) {
        double v = k * step;
        if (v > hi + step * 1e-9) break;
        if (fabs(v) < step * 1e-9) v = 0;
        out[n].v = v;
        if (kind == GAX_PI) {
            if (!pi_text(v, out[n].label, sizeof out[n].label)) graph_num(v, out[n].label, sizeof out[n].label);
        } else {
            char b[24];
            snprintf(b, sizeof b, "%.*f", decimals > 10 ? 10 : decimals, v);
            if (!strcmp(b, "-0") || (b[0] == '-' && strspn(b + 1, "0.") == strlen(b + 1))) memmove(b, b + 1, strlen(b));
            snprintf(out[n].label, sizeof out[n].label, "%s%s", b, kind == GAX_DEG ? "°" : "");
        }
        n++;
    }
    return n;
}

/* ---------- muestreo ---------- */

static int push_pt(GraphCurve *cv, double x, double y)
{
    if (cv->n == cv->cap) {
        int nc = cv->cap ? cv->cap * 2 : 1024;
        GraphPt *p = realloc(cv->pt, (size_t)nc * sizeof *p);
        if (!p) return 0;
        cv->pt = p;
        cv->cap = nc;
    }
    if (y > 1e5) y = 1e5;   /* GDI y Cairo no dibujan bien coordenadas enormes */
    if (y < -1e5) y = -1e5;
    cv->pt[cv->n].x = (float)x;
    cv->pt[cv->n].y = (float)y;
    cv->n++;
    return 1;
}

static int new_seg(GraphCurve *cv)
{
    if (cv->nseg && cv->seg[cv->nseg - 1] == cv->n) return 1;   /* el anterior quedó vacío */
    if (cv->nseg == cv->capseg) {
        int nc = cv->capseg ? cv->capseg * 2 : 16;
        int *s = realloc(cv->seg, (size_t)nc * sizeof *s);
        if (!s) return 0;
        cv->seg = s;
        cv->capseg = nc;
    }
    cv->seg[cv->nseg++] = cv->n;
    return 1;
}

void graph_curve_free(GraphCurve *cv)
{
    free(cv->pt);
    free(cv->seg);
    memset(cv, 0, sizeof *cv);
}

/* Entre (xa, ya) y (xb, yb) la curva salta mucho: ¿es continua y empinada, o se corta?
 * Se acerca al salto partiendo el intervalo; si sigue igual de grande con un intervalo
 * mínimo, se corta. *asym = 1 si además los valores se disparan (asíntota) y *ax es su x. */
static int is_break(Calc *c, CalcFn *f, double xa, double ya, double xb, double yb, double limit, int *asym, double *ax)
{
    *asym = 0;
    for (int i = 0; i < 40; i++) {
        double xm = (xa + xb) / 2;
        cnum ym;
        if (!calc_fn_eval(c, f, xm, &ym)) {   /* un punto suelto sin valor (tan 90°): se prueba al lado */
            xm = xa + (xb - xa) * 0.381966;
            if (!calc_fn_eval(c, f, xm, &ym)) { *ax = (xa + xb) / 2; return 1; }   /* sin valor: se corta */
        }
        if (fabs(ym - ya) > fabs(yb - ym)) { xb = xm; yb = ym; } else { xa = xm; ya = ym; }
        if (fabs(yb - ya) < limit) return 0;
        if (xb - xa <= fabs(xa) * 1e-13 + 1e-300) break;
    }
    *ax = (xa + xb) / 2;
    *asym = (ya > 0) != (yb > 0) || fabs(ya) > limit * 1e3 || fabs(yb) > limit * 1e3;
    return 1;
}

int graph_sample(Calc *c, CalcFn *f, const GraphView *v, int w, int h, GraphCurve *cv)
{
    cv->n = cv->nseg = cv->nasym = 0;
    if (w < 2 || h < 2) return 1;
    int n = 2 * w;   /* dos puntos por píxel */
    double dx = (v->x1 - v->x0) / n, limit = (v->y1 - v->y0) * 0.6;
    int have = 0, last = 0, gap = 0;   /* last: hay un punto anterior con valor; gap: con huecos desde él */
    double px = 0, py = 0;
    for (int i = 0; i <= n; i++) {
        double x = v->x0 + i * dx;
        cnum y;
        if (!calc_fn_eval(c, f, x, &y) || fabs(y) > HUGE_Y) { have = 0; gap++; continue; }
        if (last && (gap || fabs(y - py) > limit) && gap <= 2) {
            int asym;
            double ax;
            if (is_break(c, f, px, py, x, y, limit, &asym, &ax)) {
                have = 0;
                if (asym && cv->nasym < GRAPH_MAX_ASYM) cv->asym[cv->nasym++] = ax;
            } else if (gap) {
                have = 1;   /* un punto suelto sin valor dentro de la curva: no se corta */
            }
        }
        gap = 0;
        last = 1;
        if (!have && !new_seg(cv)) return 0;
        if (!push_pt(cv, graph_px(v, w, x), graph_py(v, h, y))) return 0;
        have = 1;
        px = x;
        py = y;
    }
    return 1;
}

static int cmp_double(const void *a, const void *b)
{
    double x = *(const double *)a, y = *(const double *)b;
    return x < y ? -1 : x > y;
}

void graph_auto_y(Calc *c, CalcFn *const *f, int nf, GraphView *v)
{
    enum { N = 400 };
    double *ys = malloc(sizeof *ys * N * (nf > 0 ? nf : 1));
    if (!ys) return;
    int k = 0;
    for (int j = 0; j < nf; j++) {
        if (!f[j]) continue;
        for (int i = 0; i <= N - 1; i++) {
            cnum y;
            if (calc_fn_eval(c, f[j], v->x0 + (v->x1 - v->x0) * i / (N - 1), &y)) ys[k++] = y;
        }
    }
    if (k) {
        qsort(ys, (size_t)k, sizeof *ys, cmp_double);
        double lo = ys[k * 3 / 100], hi = ys[k - 1 - k * 3 / 100];
        if (hi - lo < 1e-9 * (fabs(hi) + 1)) { lo -= 1; hi += 1; }
        double pad = (hi - lo) * 0.12;
        v->y0 = lo - pad;
        v->y1 = hi + pad;
    }
    free(ys);
}

/* ---------- análisis ---------- */

typedef struct {
    Calc   *c;
    CalcFn *f;
    double  span;             /* alto de los valores, para las tolerancias */
} Ctx;

static int fx(Ctx *k, double x, double *y)
{
    cnum v;
    if (!calc_fn_eval(k->c, k->f, x, &v) || fabs(v) > HUGE_Y) return 0;
    *y = v;
    return 1;
}

/* máximo (sign = 1) o mínimo (-1) en [a, b] por sección áurea */
static double golden(Ctx *k, double a, double b, int sign, double *yo)
{
    const double r = 0.6180339887498949;
    double c1 = b - r * (b - a), c2 = a + r * (b - a), y1 = 0, y2 = 0;
    fx(k, c1, &y1);
    fx(k, c2, &y2);
    for (int i = 0; i < 80 && b - a > 1e-12 * (fabs(a) + 1); i++) {
        if (sign * y1 > sign * y2) { b = c2; c2 = c1; y2 = y1; c1 = b - r * (b - a); fx(k, c1, &y1); }
        else { a = c1; c1 = c2; y1 = y2; c2 = a + r * (b - a); fx(k, c2, &y2); }
    }
    double x = (a + b) / 2;
    fx(k, x, yo);
    return x;
}

/* cero entre a y b (con signos distintos) por bisección */
static double bisect(Ctx *k, double a, double ya, double b)
{
    for (int i = 0; i < 100; i++) {
        double m = (a + b) / 2, ym;
        if (!fx(k, m, &ym)) break;
        if ((ym > 0) == (ya > 0)) { a = m; ya = ym; } else b = m;
        if (b - a <= 1e-14 * (fabs(a) + 1)) break;
    }
    return (a + b) / 2;
}

typedef struct { double x, y; } XY;
typedef struct {
    XY     zeros[64], maxs[32], mins[32];
    int    nz, nmax, nmin;
    double asym[GRAPH_MAX_ASYM];  int nasym;
    int    gaps;                  /* hay x sin valor */
    double lo, hi;                /* valores mínimo y máximo vistos (sin las asíntotas) */
} Found;

/* recorre la vista: ceros, máximos, mínimos, asíntotas y huecos */
static void scan(Ctx *k, double x0, double x1, int n, Found *F)
{
    memset(F, 0, sizeof *F);
    F->lo = INFINITY;
    F->hi = -INFINITY;
    double *xs = malloc(sizeof *xs * (size_t)(n + 1)), *ys = malloc(sizeof *ys * (size_t)(n + 1));
    char *ok = malloc((size_t)n + 1);
    if (!xs || !ys || !ok) { free(xs); free(ys); free(ok); return; }
    for (int i = 0; i <= n; i++) {
        xs[i] = x0 + (x1 - x0) * i / n;
        ok[i] = (char)fx(k, xs[i], &ys[i]);
    }
    int lonely_asym = 0;
    double limit = k->span * 0.6;
    char *cut = calloc((size_t)n + 1, 1);   /* cut[i]: la curva se corta entre i-1 e i */
    for (int i = 1; i <= n && cut; i++) {
        if (!ok[i] && ok[i - 1] && i < n && ok[i + 1]) {   /* un punto suelto sin valor: ¿asíntota? */
            int asym;
            double ax;
            if (is_break(k->c, k->f, xs[i - 1], ys[i - 1], xs[i + 1], ys[i + 1], limit, &asym, &ax) && asym) {
                if (F->nasym < GRAPH_MAX_ASYM) F->asym[F->nasym++] = ax;
                lonely_asym = 1;
            }
        }
        if (!ok[i] || !ok[i - 1]) { cut[i] = 1; continue; }
        if (fabs(ys[i] - ys[i - 1]) > limit) {
            int asym;
            double ax;
            if (is_break(k->c, k->f, xs[i - 1], ys[i - 1], xs[i], ys[i], limit, &asym, &ax)) {
                cut[i] = 1;
                if (asym && F->nasym < GRAPH_MAX_ASYM) F->asym[F->nasym++] = ax;
            }
        }
    }
    for (int i = 0; i <= n; i++) {
        if (!ok[i]) continue;
        int near_cut = cut && ((i > 0 && cut[i]) || (i < n && cut[i + 1]));
        if (!near_cut) {
            if (ys[i] < F->lo) F->lo = ys[i];
            if (ys[i] > F->hi) F->hi = ys[i];
        }
        if (i == 0 || i == n || !cut || cut[i] || cut[i + 1]) continue;
        double tiny = k->span * 1e-12;
        /* ceros: cambio de signo, o un valor 0 exacto */
        if (ys[i] == 0 && F->nz < 64) F->zeros[F->nz++] = (XY){ xs[i], 0 };
        else if ((ys[i] > 0) != (ys[i + 1] > 0) && ys[i + 1] != 0 && F->nz < 64)
            F->zeros[F->nz++] = (XY){ bisect(k, xs[i], ys[i], xs[i + 1]), 0 };
        /* máximos y mínimos locales (con mesetas de un punto) */
        if (ys[i] > ys[i - 1] + tiny && ys[i] >= ys[i + 1] && F->nmax < 32) {
            double y;
            double x = golden(k, xs[i - 1], xs[i + 1], 1, &y);
            F->maxs[F->nmax++] = (XY){ x, y };
        } else if (ys[i] < ys[i - 1] - tiny && ys[i] <= ys[i + 1] && F->nmin < 32) {
            double y;
            double x = golden(k, xs[i - 1], xs[i + 1], -1, &y);
            F->mins[F->nmin++] = (XY){ x, y };
            if (fabs(y) < k->span * 1e-9 && F->nz < 64) F->zeros[F->nz++] = (XY){ x, 0 };   /* toca el eje */
        }
    }
    if (F->lo > F->hi) F->lo = F->hi = 0;
    /* huecos: x sin valor que no son el punto de una asíntota */
    for (int i = 0; i <= n; i++) {
        if (ok[i]) continue;
        int alone = i > 0 && i < n && ok[i - 1] && ok[i + 1];
        if (!(alone && lonely_asym)) F->gaps = 1;
    }
    free(cut);
    free(xs);
    free(ys);
    free(ok);
}

/* ¿f(x + t) = f(x) en toda la vista? */
static int check_period(Ctx *k, double x0, double x1, double t)
{
    if (!(t > 0) || x1 - x0 < t * 1.05) return 0;
    int tested = 0;
    for (int i = 0; i <= 60; i++) {
        double x = x0 + (x1 - t - x0) * i / 60, a, b;
        if (!fx(k, x, &a) || !fx(k, x + t, &b)) continue;
        if (fabs(a) > k->span * 20 || fabs(b) > k->span * 20) continue;   /* cerca de una asíntota */
        if (fabs(a - b) > k->span * 1e-6 + 1e-12) return 0;
        tested++;
    }
    return tested >= 10;
}

/* período: la menor distancia entre máximos, asíntotas o ceros seguidos que se repite */
static double find_period(Ctx *k, const Found *F, double x0, double x1, int deg)
{
    double cand[96];
    int nc = 0;
    /* distancias entre puntos parecidos, hasta 6 lugares de separación (sin x + sin 2x: dos máximos por período) */
    for (int s = 1; s <= 6; s++) {
        for (int i = s; i < F->nmax && nc < 96; i++) cand[nc++] = F->maxs[i].x - F->maxs[i - s].x;
        for (int i = s; i < F->nasym && nc < 96; i++) cand[nc++] = F->asym[i] - F->asym[i - s];
        for (int i = s; i < F->nz && nc < 96; i++) cand[nc++] = F->zeros[i].x - F->zeros[i - s].x;
    }
    qsort(cand, (size_t)nc, sizeof *cand, cmp_double);
    for (int i = 0; i < nc; i++) {
        double t = cand[i];
        if (t <= (x1 - x0) * 1e-6) continue;
        /* lo más probable es un múltiplo sencillo de π (o de 1° en grados): se prueba primero */
        double snap = t;
        if (deg && round(t) > 0 && fabs(round(t) - t) < t * 1e-5) snap = round(t);
        if (!deg) {
            static const int DEN[] = { 1, 2, 3, 4, 6, 12 };
            for (size_t j = 0; j < sizeof DEN / sizeof DEN[0]; j++) {
                double q = round(t / PI * DEN[j]) * PI / DEN[j];
                if (q > 0 && fabs(q - t) < t * 1e-5) { snap = q; break; }
            }
        }
        if (check_period(k, x0, x1, snap)) return snap;
        if (check_period(k, x0, x1, t)) return t;
    }
    return 0;
}

/* agrega una línea a out */
static void line(char *out, size_t sz, size_t *len, const char *fmt, ...)
{
    if (*len >= sz) return;
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(out + *len, sz - *len, fmt, ap);
    va_end(ap);
    if (n > 0) *len += (size_t)n < sz - *len ? (size_t)n : sz - *len - 1;
    if (*len + 1 < sz) { out[(*len)++] = '\n'; out[*len] = '\0'; }
}

/* lista de x: "x = 0, π/2, π" (hasta max) */
static void xs_text(const XY *p, int n, int deg, char *out, size_t sz)
{
    size_t len = 0;
    out[0] = '\0';
    for (int i = 0; i < n && i < 6 && len < sz; i++) {
        char t[64];
        graph_x_text(fabs(p[i].x) < 1e-7 ? 0 : p[i].x, deg, t, sizeof t);
        len += (size_t)snprintf(out + len, sz - len, "%s%s", i ? "; " : "", t);
    }
    if (n > 6 && len < sz) snprintf(out + len, sz - len, "; …");
}

/* x en el intervalo [0, t) */
static double wrap(double x, double t) { double r = fmod(x, t); if (r < 0) r += t; if (t - r < t * 1e-9) r = 0; return r; }

/* "x = π/4 + k·2π" para los puntos de un período; si van a igual distancia, una sola fórmula */
static void periodic_text(const XY *p, int n, double t, int deg, char *out, size_t sz)
{
    double r[16];
    int m = 0;
    for (int i = 0; i < n && m < 16; i++) {
        double w = wrap(p[i].x, t);
        int dup = 0;
        for (int j = 0; j < m; j++) if (fabs(r[j] - w) < t * 1e-6 || fabs(fabs(r[j] - w) - t) < t * 1e-6) dup = 1;
        if (!dup) r[m++] = w;
    }
    qsort(r, (size_t)m, sizeof *r, cmp_double);
    char step[32], x0[64];
    double s = t;
    if (m > 1) {   /* igual distancia: sin(x) = 0 en x = kπ */
        int even = 1;
        for (int i = 1; i < m; i++) if (fabs(r[i] - r[i - 1] - t / m) > t * 1e-6) even = 0;
        if (even) { s = t / m; m = 1; r[0] = wrap(r[0], s); }
    }
    step_text(s, deg, step, sizeof step);
    size_t len = 0;
    out[0] = '\0';
    for (int i = 0; i < m && i < 4 && len < sz; i++) {
        /* el representante más cercano a 0 */
        double v = r[i] > s / 2 + s * 1e-9 ? r[i] - s : r[i];
        if (fabs(v) < s * 1e-6) len += (size_t)snprintf(out + len, sz - len, "%sx = k·%s", i ? "; " : "", step);
        else {
            graph_x_text(v, deg, x0, sizeof x0);
            char *approx = strstr(x0, " ≈");   /* en la fórmula basta "π/4" */
            if (approx) *approx = '\0';
            len += (size_t)snprintf(out + len, sz - len, "%sx = %s + k·%s", i ? "; " : "", x0, step);
        }
    }
}

void graph_analyze(Calc *c, CalcFn *f, const GraphView *v, char *out, size_t sz)
{
    Ctx k = { c, f, v->y1 - v->y0 };
    Found F;
    size_t len = 0;
    char a[160], b[160], t[64];
    if (sz) out[0] = '\0';
    scan(&k, v->x0, v->x1, 2000, &F);
    if (F.hi > F.lo) k.span = F.hi - F.lo;   /* tolerancias según los valores de la función */

    double y0;
    if (v->x0 <= 0 && v->x1 >= 0 && fx(&k, 0, &y0)) {
        graph_num(y0, a, sizeof a);
        line(out, sz, &len, T("Corte con el eje y: y = %s"), a);
    } else if (v->x0 <= 0 && v->x1 >= 0) {
        line(out, sz, &len, "%s", T("No corta el eje y (no tiene valor en x = 0)"));
    }

    double per = find_period(&k, &F, v->x0, v->x1, v->deg);
    int bounded = F.nasym == 0;
    if (per > 0) {
        step_text(per, v->deg, a, sizeof a);
        graph_num(per, b, sizeof b);
        if (strcmp(a, b) != 0 && !v->deg) line(out, sz, &len, T("Período: %s ≈ %s"), a, b);
        else line(out, sz, &len, T("Período: %s"), a);

        if (bounded) {
            /* máximo y mínimo exactos en un período */
            Found one;
            scan(&k, v->x0, v->x0 + per * 1.02, 600, &one);
            double mx = F.hi, mn = F.lo;
            for (int i = 0; i < one.nmax; i++) if (one.maxs[i].y > mx || i == 0) mx = one.maxs[i].y;
            for (int i = 0; i < one.nmin; i++) if (one.mins[i].y < mn || i == 0) mn = one.mins[i].y;
            if (!one.nmax) mx = F.hi;
            if (!one.nmin) mn = F.lo;
            double amp = (mx - mn) / 2, mid = (mx + mn) / 2;
            graph_num(amp, a, sizeof a);
            line(out, sz, &len, T("Amplitud: %s"), a);
            graph_num(mid, a, sizeof a);
            line(out, sz, &len, T("Línea media: y = %s"), a);

            /* ¿es una sinusoide A·sen(B(x − φ)) + D? Desfase: el corte ascendente con la línea media */
            double B = 2 * PI / per, phi = 0;
            int found = 0;
            for (int i = 0; i < 400 && !found; i++) {
                double xa = -per / 2 + per * i / 400, xb = xa + per / 400, ya, yb;
                if (!fx(&k, xa, &ya) || !fx(&k, xb, &yb)) continue;
                if (ya - mid <= 0 && yb - mid > 0) {   /* sube y cruza la línea media (puede tocarla en xa) */
                    for (int j = 0; j < 100; j++) {
                        double m = (xa + xb) / 2, ym = mid;
                        fx(&k, m, &ym);
                        if (ym - mid <= 0) xa = m; else xb = m;
                    }
                    phi = (xa + xb) / 2;
                    found = 1;
                }
            }
            int sinus = found && amp > 0;
            for (int i = 0; i <= 50 && sinus; i++) {
                double x = v->x0 + (v->x1 - v->x0) * i / 50, y;
                if (!fx(&k, x, &y) || fabs(y - (mid + amp * sin(B * (x - phi)))) > amp * 1e-5 + 1e-12) sinus = 0;
            }
            if (sinus) {
                if (fabs(phi) < per * 1e-9) phi = 0;
                graph_num((v->deg ? 360.0 : 2 * PI) / per, b, sizeof b);
                line(out, sz, &len, T("Frecuencia angular: B = %s"), b);
                if (phi == 0) line(out, sz, &len, "%s", T("Desfase: ninguno (empieza como sen x)"));
                else {
                    graph_x_text(fabs(phi), v->deg, t, sizeof t);
                    line(out, sz, &len, T(phi > 0 ? "Desfase: %s a la derecha (respecto de sen x)"
                                                  : "Desfase: %s a la izquierda (respecto de sen x)"), t);
                }
            }
        } else {
            line(out, sz, &len, "%s", T("Amplitud: no tiene (los valores no tienen límite)"));
        }
    } else {
        line(out, sz, &len, "%s", T("Período: no se encontró en la vista (amplíela para ver al menos dos ciclos)"));
        if (F.hi > F.lo) {
            graph_num(F.lo, a, sizeof a);
            graph_num(F.hi, b, sizeof b);
            line(out, sz, &len, T("Valores en la vista: de %s a %s"), a, b);
        }
    }

    /* máximos, mínimos, ceros y asíntotas: en un período, o los de la vista */
    if (per > 0) {
        if (F.nmax) {
            graph_num(F.maxs[0].y, a, sizeof a);
            for (int i = 1; i < F.nmax; i++) if (F.maxs[i].y > F.maxs[0].y + k.span * 1e-6) F.maxs[0] = F.maxs[i];
            graph_num(F.maxs[0].y, a, sizeof a);
            XY only[32];
            int m = 0;
            for (int i = 0; i < F.nmax; i++) if (fabs(F.maxs[i].y - F.maxs[0].y) < k.span * 1e-6) only[m++] = F.maxs[i];
            periodic_text(only, m, per, v->deg, b, sizeof b);
            line(out, sz, &len, T("Máximo: y = %s en %s"), a, b);
        }
        if (F.nmin) {
            for (int i = 1; i < F.nmin; i++) if (F.mins[i].y < F.mins[0].y - k.span * 1e-6) F.mins[0] = F.mins[i];
            graph_num(F.mins[0].y, a, sizeof a);
            XY only[32];
            int m = 0;
            for (int i = 0; i < F.nmin; i++) if (fabs(F.mins[i].y - F.mins[0].y) < k.span * 1e-6) only[m++] = F.mins[i];
            periodic_text(only, m, per, v->deg, b, sizeof b);
            line(out, sz, &len, T("Mínimo: y = %s en %s"), a, b);
        }
        if (F.nz) { periodic_text(F.zeros, F.nz, per, v->deg, b, sizeof b); line(out, sz, &len, T("Ceros: %s"), b); }
        else line(out, sz, &len, "%s", T("Ceros: no corta el eje x"));
        if (F.nasym) {
            XY as[GRAPH_MAX_ASYM];
            for (int i = 0; i < F.nasym; i++) as[i] = (XY){ F.asym[i], 0 };
            periodic_text(as, F.nasym, per, v->deg, b, sizeof b);
            line(out, sz, &len, T("Asíntotas verticales: %s"), b);
        }
    } else {
        if (F.nmax) { xs_text(F.maxs, F.nmax, v->deg, b, sizeof b); line(out, sz, &len, T("Máximos en la vista: x = %s"), b); }
        if (F.nmin) { xs_text(F.mins, F.nmin, v->deg, b, sizeof b); line(out, sz, &len, T("Mínimos en la vista: x = %s"), b); }
        if (F.nz) { xs_text(F.zeros, F.nz, v->deg, b, sizeof b); line(out, sz, &len, T("Ceros en la vista: x = %s"), b); }
        else line(out, sz, &len, "%s", T("Ceros: no corta el eje x en la vista"));
        if (F.nasym) {
            XY as[GRAPH_MAX_ASYM];
            for (int i = 0; i < F.nasym; i++) as[i] = (XY){ F.asym[i], 0 };
            xs_text(as, F.nasym, v->deg, b, sizeof b);
            line(out, sz, &len, T("Asíntotas verticales: x = %s"), b);
        }
    }
    if (F.gaps) line(out, sz, &len, "%s", T("En parte de la vista la función no tiene valor real."));
    if (len && out[len - 1] == '\n') out[len - 1] = '\0';
}

/* ---------- modelo A·fn(B·x + C) + D ---------- */

/* el texto de un campo: sin espacios a los lados; entre paréntesis si no es un número o un nombre */
static void term(const char *s, const char *neutral, char *out, size_t sz, int *is_neutral)
{
    while (isspace((unsigned char)*s)) s++;
    size_t n = strlen(s);
    while (n && isspace((unsigned char)s[n - 1])) n--;
    *is_neutral = n == 0 || (n == strlen(neutral) && !strncmp(s, neutral, n));
    int simple = 1;   /* sin + ni - en medio no hace falta paréntesis: 2*sin(pi/2*x) */
    for (size_t i = 1; i < n; i++)
        if ((s[i] == '+' || s[i] == '-') && s[i - 1] != 'e' && s[i - 1] != 'E') simple = 0;
    if (simple) snprintf(out, sz, "%.*s", (int)n, s);
    else snprintf(out, sz, "(%.*s)", (int)n, s);
}

void graph_model_expr(int fn, const char *a, const char *b, const char *c, const char *d, char *out, size_t sz)
{
    static const char *const FN[] = { "sin", "cos", "tan" };
    char A[80], B[80], C[80], D[80], in[200];
    int na, nb, nc, nd;
    term(a, "1", A, sizeof A, &na);
    term(b, "1", B, sizeof B, &nb);
    term(c, "0", C, sizeof C, &nc);
    term(d, "0", D, sizeof D, &nd);
    snprintf(in, sizeof in, "%s%sx", nb ? "" : B, nb ? "" : "*");
    if (!nc) {
        size_t l = strlen(in);
        if (C[0] == '-') snprintf(in + l, sizeof in - l, " - %s", C + 1);
        else snprintf(in + l, sizeof in - l, " + %s", C);
    }
    size_t l = 0;
    if (!na) {
        if (!strcmp(A, "-1")) l += (size_t)snprintf(out, sz, "-");
        else l += (size_t)snprintf(out, sz, "%s*", A);
    }
    if (l < sz) l += (size_t)snprintf(out + l, sz - l, "%s(%s)", FN[fn >= 0 && fn <= 2 ? fn : 0], in);
    if (!nd && l < sz) {
        if (D[0] == '-') snprintf(out + l, sz - l, " - %s", D + 1);
        else snprintf(out + l, sz - l, " + %s", D);
    }
}
