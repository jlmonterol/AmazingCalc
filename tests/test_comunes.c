/* test_comunes.c — pruebas de la parte común de las interfaces: minerales y vitaminas de la tabla
 * de alimentos y Pomodoro. Se ejecuta con "make test" desde la raíz del proyecto. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "calc.h"
#include "calendario.h"
#include "graficas.h"
#include "nutricion.h"
#include "pomodoro.h"
#include "textos.h"

static int total, fails;

static void ok(int cond, const char *what)
{
    total++;
    if (!cond) { fails++; printf("FALLA  %s\n", what); }
}

static int near_to(double a, double b) { return fabs(a - b) <= 1e-9 * (1 + fabs(b)); }

static int food(const char *name)
{
    for (int i = 0; i < nut_count(); i++) if (!strcmp(nut_food(i)->name, name)) return i;
    return -1;
}

static void test_nutrition(void)
{
    Calc *c = calc_new();
    char err[512] = "", b[200];
    calc_set_data_dir(c, "datos");
    ok(nut_load(c, err, sizeof err), "nut_load");
    int sp = food("Espinaca"), or = food("Naranja"), sh = food("Camarones cocidos");
    ok(sp >= 0 && or >= 0 && sh >= 0, "alimentos conocidos");
    if (sp < 0 || or < 0 || sh < 0) return;

    /* valores del registro 168462 del USDA (Spinach, raw), por 100 g */
    const NutFood *f = nut_food(sp);
    ok(f->fdc == 168462, "registro de la espinaca");
    ok(near_to(f->v[NUT_FE], 2.71) && near_to(f->v[NUT_CA], 99) && near_to(f->v[NUT_VC], 28.1) &&
       near_to(f->v[NUT_VK], 483) && near_to(f->v[NUT_B9], 194), "espinaca: hierro, calcio, C, K y folato");
    ok(nut_source_url(sp, b, sizeof b) && strstr(b, "/168462/"), "dirección de la fuente");
    ok(nut_match(sp, NULL, "spinach") && nut_match(sp, NULL, "espin") && !nut_match(sp, NULL, "orange"),
       "búsqueda en los dos idiomas");

    double v[NUT_NV];
    nut_compute(or, 200, v);
    ok(near_to(v[NUT_VC], 106.4), "200 g de naranja: vitamina C");
    nut_micro_amount(NUT_VC, v[NUT_VC], 0, b, sizeof b);
    ok(!strcmp(b, "106 mg"), "cantidad con su unidad");
    nut_micro_percent(NUT_VC, v[NUT_VC], 0, b, sizeof b);
    ok(!strcmp(b, "118 %"), "porcentaje del valor diario");

    /* sin dato no es cero, y el total del plato lo dice */
    ok(isnan(nut_food(sh)->v[NUT_VC]), "camarones: sin dato de vitamina C");
    nut_micro_amount(NUT_VC, nut_food(sh)->v[NUT_VC], 0, b, sizeof b);
    ok(!strcmp(b, "—"), "sin dato: raya");
    nut_plate_clear();
    nut_plate_total(v);
    ok(v[NUT_KCAL] == 0 && isnan(v[NUT_VC]), "plato vacío");
    nut_plate_add(or, 100, "g (gramos)", 100);
    nut_plate_add(sh, 100, "g (gramos)", 100);
    nut_plate_total(v);
    ok(near_to(v[NUT_VC], 53.2) && nut_plate_missing(NUT_VC) == 1 && nut_plate_missing(NUT_FE) == 0, "plato con un dato que falta");
    nut_micro_amount(NUT_VC, v[NUT_VC], 1, b, sizeof b);
    ok(!strcmp(b, "≥ 53.2 mg"), "suma mínima");
    nut_plate_clear();

    /* toda la tabla: cada alimento tiene registro, y los valores son posibles */
    for (int i = 0; i < nut_count(); i++) {
        f = nut_food(i);
        int good = f->fdc > 0;
        for (int k = 0; k < NUT_NV; k++) good &= isnan(f->v[k]) ? k >= NUT_MICRO0 : f->v[k] >= 0;
        if (!good) printf("  %s\n", f->name);
        ok(good, "fila de alimentos.csv");
    }
    for (int k = NUT_MICRO0; k < NUT_NV; k++) {
        int known = 0;
        for (int i = 0; i < nut_count(); i++) known += !isnan(nut_food(i)->v[k]);
        ok(known > nut_count() / 2, nut_micro(k)->col);
    }
    nut_free();
    calc_free(c);
}

static void test_pomodoro(void)
{
    const double MIN = 60000;
    PomoConfig c = { 25, 5, 2, 15 };
    Pomo p;
    char b[500];
    ok(pomo_total_minutes(&c) == 70, "duración total");
    memset(&p, 0, sizeof p);
    ok(!pomo_tick(&p, 0) && pomo_upcoming(&p) == POMO_IDLE, "sin empezar");
    pomo_title(&p, 0, b, sizeof b);
    ok(!b[0], "sin empezar no hay título");

    pomo_start(&p, &c, 1000);
    pomo_clock(pomo_left(&p, 1000), b, sizeof b);
    ok(p.phase == POMO_STUDY && p.cycle == 1 && !strcmp(b, "25:00"), "primer estudio");
    /* la pausa no cuenta */
    pomo_pause(&p, 1000 + 10 * MIN);
    ok(near_to(pomo_left(&p, 1000 + 500 * MIN), 15 * MIN), "en pausa el tiempo no corre");
    ok(!pomo_tick(&p, 1000 + 500 * MIN), "en pausa no termina");
    double t = 1000 + 500 * MIN;
    pomo_resume(&p, t);
    ok(!pomo_tick(&p, t + 15 * MIN - 1), "todavía no");
    t += 15 * MIN;
    ok(pomo_tick(&p, t) && p.waiting && !pomo_tick(&p, t + 1), "termina y avisa una sola vez");
    pomo_resume(&p, t);
    ok(p.waiting && !p.running, "esperando, continuar no hace nada");
    pomo_finished_title(&p, b, sizeof b);
    ok(!strcmp(b, "Terminó el estudio 1 de 2"), "título del aviso");
    ok(pomo_next(&p, t) && p.phase == POMO_BREAK, "descanso");
    t += 5 * MIN;
    ok(pomo_tick(&p, t) && pomo_next(&p, t) && p.phase == POMO_STUDY && p.cycle == 2, "segundo estudio");
    t += 25 * MIN;
    ok(pomo_tick(&p, t) && pomo_upcoming(&p) == POMO_FINAL && pomo_next(&p, t), "descanso final");
    ok(near_to(pomo_left(&p, t), 15 * MIN), "minutos del descanso final");
    t += 15 * MIN;
    ok(pomo_tick(&p, t) && pomo_upcoming(&p) == POMO_IDLE && !pomo_next(&p, t) && p.phase == POMO_IDLE, "fin");

    /* detener del todo; sin descanso final termina con el último estudio */
    pomo_start(&p, &c, 0);
    pomo_stop(&p);
    ok(p.phase == POMO_IDLE && !pomo_tick(&p, 1e9), "detener por completo");
    c = (PomoConfig){ 10, 5, 1, 0 };
    pomo_start(&p, &c, 0);
    ok(pomo_tick(&p, 10 * MIN) && pomo_upcoming(&p) == POMO_IDLE, "sin descanso final");

    /* un estudio saltado no cuenta como completado */
    c = (PomoConfig){ 10, 5, 2, 5 };
    pomo_start(&p, &c, 0);
    pomo_next(&p, 0);
    pomo_next(&p, 0);
    pomo_tick(&p, 10 * MIN);
    pomo_finished_text(&p, b, sizeof b);
    ok(strstr(b, "completados: 1 de 2 (10 min)") && strstr(b, "Sigue: descanso final de 5 min"), "texto del aviso");

    /* configuración */
    c = (PomoConfig){ 0, 999, -3, -1 };
    pomo_config_fix(&c);
    ok(c.study == 1 && c.rest == POMO_MAX_REST && c.cycles == 1 && c.final_rest == 0, "límites");
    ok(pomo_config_line("pomodoro=50,10,3,20") && pomo_cfg.study == 50 && pomo_cfg.final_rest == 20, "leer ventana.ini");
    ok(pomo_config_line("pomodoro=mal") && pomo_cfg.study == 50 && !pomo_config_line("tema=1"), "línea dañada");

    /* sonidos: dos .wav distintos y bien formados */
    size_t n1, n2;
    unsigned char *w1 = pomo_wav(POMO_SND_STUDY_END, &n1), *w2 = pomo_wav(POMO_SND_REST_END, &n2);
    ok(w1 && w2 && !memcmp(w1, "RIFF", 4) && !memcmp(w2 + 8, "WAVE", 4), "cabecera de los sonidos");
    ok(w1 && w2 && (n1 != n2 || memcmp(w1, w2, n1)), "los dos sonidos son distintos");
    ok(w1 && (size_t)(w1[4] | w1[5] << 8 | w1[6] << 16) + 8 == n1, "tamaño del sonido");
    free(w1);
    free(w2);
}

/* análisis de una función: la línea que empieza con prefix contiene want */
static int analysis_has(Calc *c, const char *expr, int deg, const char *want)
{
    char err[200], out[3000];
    GraphView v;
    graph_view_default(&v, deg);
    CalcFn *f = calc_fn_compile(c, expr, deg ? ANG_DEG : ANG_RAD, err, sizeof err);
    if (!f) return 0;
    graph_auto_y(c, &f, 1, &v);
    graph_analyze(c, f, &v, out, sizeof out);
    calc_fn_free(f);
    if (strstr(out, want)) return 1;
    printf("       análisis de %s:\n%s\n", expr, out);
    return 0;
}

static void test_graphs(void)
{
    Calc *c = calc_new();
    GraphTick tk[64];
    GraphView v;
    graph_view_default(&v, 0);
    int n = graph_ticks(v.x0, v.x1, 800, GAX_PI, tk, 64);
    ok(n == 9 && !strcmp(tk[0].label, "-2π") && !strcmp(tk[4].label, "0") && !strcmp(tk[5].label, "π/2"), "gráficas: marcas en π");
    n = graph_ticks(-360, 360, 800, GAX_DEG, tk, 64);
    ok(n == 9 && !strcmp(tk[8].label, "360°"), "gráficas: marcas en grados");
    n = graph_ticks(-3, 3, 500, GAX_NUM, tk, 64);
    ok(n == 7 && !strcmp(tk[3].label, "0"), "gráficas: marcas numéricas");
    n = graph_ticks(0.1, 0.2, 500, GAX_PI, tk, 64);
    ok(n > 2 && !strcmp(tk[0].label, "0.10"), "gráficas: muy cerca, números");
    ok(near_to(graph_ux(&v, 800, graph_px(&v, 800, 1.25)), 1.25) && near_to(graph_uy(&v, 500, graph_py(&v, 500, -2)), -2),
       "gráficas: píxeles y unidades");
    graph_zoom(&v, 0.5, 0.5, 0.5);
    ok(near_to(v.x1 - v.x0, 2 * 3.14159265358979323846) && near_to(v.y1, 1.5), "gráficas: acercar");
    graph_pan(&v, 400, 0, 800, 500);
    ok(near_to(v.x1, 0), "gráficas: mover");

    char s[64];
    graph_x_text(3 * 3.14159265358979323846 / 4, 0, s, sizeof s);
    ok(!strcmp(s, "3π/4 ≈ 2.3562"), "gráficas: x en π");
    graph_num(2.50000, s, sizeof s);
    ok(!strcmp(s, "2.5"), "gráficas: número");
    double d;
    ok(graph_parse(c, "-2pi", &d) && near_to(d, -2 * 3.14159265358979323846) && !graph_parse(c, "abc(", &d), "gráficas: campo de la vista");
    graph_model_expr(0, "2", "1", "-pi/4", "1", s, sizeof s);
    ok(!strcmp(s, "2*sin(x - pi/4) + 1"), "gráficas: modelo");
    graph_model_expr(2, "-1", "2", "", "0", s, sizeof s);
    ok(!strcmp(s, "-tan(2*x)"), "gráficas: modelo con tan");
    graph_model_expr(1, "", "", "", "", s, sizeof s);
    ok(!strcmp(s, "cos(x)"), "gráficas: modelo vacío");

    /* curvas: tan se corta en las asíntotas */
    char err[200];
    graph_view_default(&v, 0);
    CalcFn *f = calc_fn_compile(c, "tan(x)", ANG_RAD, err, sizeof err);
    GraphCurve cv = { 0 };
    ok(graph_sample(c, f, &v, 800, 500, &cv) && cv.nseg == 5 && cv.nasym == 4, "gráficas: tan en tramos");
    calc_fn_free(f);
    f = calc_fn_compile(c, "sin(x)", ANG_RAD, err, sizeof err);
    ok(graph_sample(c, f, &v, 800, 500, &cv) && cv.nseg == 1 && cv.nasym == 0 && cv.n == 1601, "gráficas: sin en un tramo");
    calc_fn_free(f);
    graph_curve_free(&cv);

    ok(analysis_has(c, "sin(x)", 0, "Período: 2π ≈ 6.2832"), "análisis: período de sin");
    ok(analysis_has(c, "sin(x)", 0, "Máximo: y = 1 en x = π/2 + k·2π"), "análisis: máximo de sin");
    ok(analysis_has(c, "sin(x)", 0, "Ceros: x = k·π"), "análisis: ceros de sin");
    ok(analysis_has(c, "2*sin(x - pi/4) + 1", 0, "Desfase: π/4 ≈ 0.7854 a la derecha"), "análisis: desfase");
    ok(analysis_has(c, "2*sin(x - pi/4) + 1", 0, "Amplitud: 2"), "análisis: amplitud");
    ok(analysis_has(c, "2*sin(x - pi/4) + 1", 0, "Línea media: y = 1"), "análisis: línea media");
    ok(analysis_has(c, "3*cos(2*x)-1", 0, "Período: π ≈ 3.1416"), "análisis: período de cos 2x");
    ok(analysis_has(c, "tan(x)", 0, "Asíntotas verticales: x = π/2 + k·π"), "análisis: asíntotas de tan");
    ok(analysis_has(c, "tan(x)", 1, "Asíntotas verticales: x = 90° + k·180°"), "análisis: tan en grados");
    ok(analysis_has(c, "cos(x)", 1, "Máximo: y = 1 en x = k·360°"), "análisis: cos en grados");
    ok(analysis_has(c, "x^2-2", 0, "Ceros en la vista: x = -1.4142; 1.4142"), "análisis: no periódica");
    ok(analysis_has(c, "1/x", 0, "Asíntotas verticales: x = 0"), "análisis: 1/x");
    {   /* vista acercada (un poco más de un período): el desfase se sigue encontrando */
        char out[3000];
        GraphView z = { -199.0062, 261.7938, -0.8, 0.8, 1 };
        CalcFn *s = calc_fn_compile(c, "sin(x)", ANG_DEG, out, sizeof out);
        graph_analyze(c, s, &z, out, sizeof out);
        calc_fn_free(s);
        ok(strstr(out, "Desfase: ninguno") != NULL, "análisis: vista acercada");
    }
    calc_free(c);
}

static void test_dates(void)
{
    CalcDateDiff d;
    char a[200], b[200], e[200];
    cal_diff(2026, 8, 20, 2026, 12, 15, 0, &d);
    cal_diff_text(&d, a, sizeof a);
    cal_total_text(&d, b, sizeof b, e, sizeof e);
    ok(!strcmp(a, "3 meses, 3 semanas y 4 días") && !strcmp(b, "117 días") && !strcmp(e, "16 semanas y 5 días · 2,808 horas"),
       "fechas: el ejemplo");
    cal_diff(2026, 12, 15, 2026, 8, 20, 1, &d);
    cal_diff_text(&d, a, sizeof a);
    cal_total_text(&d, b, sizeof b, e, sizeof e);
    ok(!strcmp(a, "3 meses, 3 semanas y 5 días") && !strcmp(b, "118 días atrás"), "fechas: al revés con el último día");
    cal_diff(2025, 1, 1, 2026, 1, 2, 0, &d);
    cal_diff_text(&d, a, sizeof a);
    ok(!strcmp(a, "1 año y 1 día"), "fechas: singular");
    cal_diff(2026, 3, 3, 2026, 3, 3, 0, &d);
    cal_diff_text(&d, a, sizeof a);
    ok(!strcmp(a, "0 días"), "fechas: el mismo día");
    cal_long_date(2026, 12, 15, 1, a, sizeof a);
    ok(!strcmp(a, "martes, 15 de diciembre de 2026"), "fechas: fecha larga");
    calc_set_language(CALC_LANG_EN);
    cal_long_date(2026, 12, 15, 1, a, sizeof a);
    cal_diff(2026, 8, 20, 2026, 12, 15, 0, &d);
    cal_diff_text(&d, b, sizeof b);
    cal_total_text(&d, e, sizeof e, a + 100, 100);
    ok(!strcmp(a, "Tuesday, December 15, 2026") && !strcmp(b, "3 months, 3 weeks and 4 days") && !strcmp(e, "117 days"),
       "fechas: en inglés");
    calc_set_language(CALC_LANG_ES);
}

int main(void)
{
    textos_registrar();
    calc_set_language(CALC_LANG_ES);
    test_nutrition();
    test_pomodoro();
    test_graphs();
    test_dates();
    printf("%d/%d pruebas comunes correctas\n", total - fails, total);
    return fails != 0;
}
