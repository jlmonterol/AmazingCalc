/* test_comunes.c — pruebas de la parte común de las interfaces: minerales y vitaminas de la tabla
 * de alimentos y Pomodoro. Se ejecuta con "make test" desde la raíz del proyecto. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "monedas.h"
#include "ayuda.h"
#include "calc.h"
#include "calendario.h"
#include "constantes.h"
#include "graficas.h"
#include "nutricion.h"
#include "modos.h"
#include "periodica.h"
#include "pomodoro.h"
#include "tablavista.h"
#include "textos.h"

static int total, fails;

static void ok(int cond, const char *what)
{
    total++;
    if (!cond) { fails++; printf("FALLA  %s\n", what); }
}

static int near_to(double a, double b) { return fabs(a - b) <= 1e-9 * (1 + fabs(b)); }

#ifndef FABRICA
#define FABRICA "datos"   /* carpeta con la base de fábrica (el Makefile da build/.../fabrica) */
#endif

static int food(const char *name)
{
    for (int i = 0; i < nut_count(); i++) if (!strcmp(nut_food(i)->name, name)) return i;
    return -1;
}

static void test_nutrition(void)
{
    Calc *c = calc_new();
    char err[512] = "", b[200];
    calc_set_data_dir(c, FABRICA);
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
        ok(good, "fila de la tabla foods");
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

/* tabla periódica, partículas y constantes leídas de la base de fábrica: las columnas se
 * encuentran por sus nombres de la 1.1 (numero, nombre, nombre_en...), que _titles traduce */
static void test_tables(void)
{
    Calc *c = calc_new();
    char err[512] = "";
    calc_set_data_dir(c, FABRICA);
    static PtElement el[130];
    int n = pt_load(c, el, 130, err, sizeof err);
    ok(n == 118, "pt_load: 118 elementos");
    if (n >= 80) {
        PtElement *fe = &el[25], *hg = &el[79];
        ok(fe->z == 26 && !strcmp(fe->sym, "Fe") && !strcmp(fe->name, "Hierro") && !strcmp(fe->name_en, "Iron"), "hierro en los dos idiomas");
        ok(!strcmp(fe->cat, "metal de transición") && !strcmp(fe->cat_en, "transition metal"), "categoría en los dos idiomas");
        ok(!strcmp(fe->disc, "antigüedad") && !strcmp(fe->disc_en, "antiquity") && fe->group == 8 && fe->period == 4, "descubrimiento, grupo y periodo");
        ok(!strcmp(hg->state, "líquido") && !strcmp(hg->state_en, "liquid") && !strcmp(fe->mass, "55.845"), "estado y masa");
    }
    static PpParticle pp[80];
    n = pp_load(c, pp, 80, err, sizeof err);
    ok(n == 51 && !strcmp(pp[0].name, "electrón") && !strcmp(pp[0].name_en, "electron") &&
       !strcmp(pp[0].type, "leptón") && !strcmp(pp[0].life, "estable") && !strcmp(pp[0].life_en, "stable"), "pp_load");
    ok(const_load(c, err, sizeof err) && const_count() == 46, "const_load");
    int found = 0;
    for (int i = 0; i < const_count(); i++) {
        const Const *k = const_get(i);
        if (!strcmp(k->f[CF_SYM], "h"))
            found = !strcmp(k->f[CF_VALUE], "6.62607015e-34") && !strcmp(k->en[CF_NAME], "Planck constant") && k->f[CF_NAME][0];
    }
    ok(found, "constante de Planck en los dos idiomas");
    const_free();
    calc_free(c);
}

/* ---------- ventana Tablas: buscar, ordenar, copiar, pegar y editar tablas ---------- */

static void paste_cell(int r, int col, const char *val, void *ud)
{
    char *out = ud;
    size_t n = strlen(out);
    snprintf(out + n, 512 - n, "[%d,%d:%s]", r, col, val);
}

static void test_table_view(void)
{
#ifdef _WIN32
    system("attrib -r /s build\\test_tv\\* >nul 2>&1 & rmdir /s /q build\\test_tv >nul 2>&1");
#else
    if (system("rm -rf build/test_tv") != 0) { /* puede no existir */ }
#endif
    char err[512] = "", out[512];
    ok(calc_install_default(FABRICA "/amazingcalc.db", "build/test_tv", err, sizeof err), "base de fábrica instalada");
    Calc *c = calc_new();
    calc_set_data_dir(c, "build/test_tv");
    static char rep[4096];
    calc_migrate(c, rep, sizeof rep);

    tv_fold("Ñandú ÁRBOL Ça", out, sizeof out);
    ok(!strcmp(out, "nandu arbol ca"), "tv_fold sin acentos ni mayúsculas");
    ok(tv_number(" 2,5 ", out, sizeof out) && !strcmp(out, "2.5") && !tv_number("2,5,1", out, sizeof out) && !tv_number("abc", NULL, 0), "tv_number");

    /* buscar en los dos idiomas, filtrar y ordenar (elements: number, symbol, name, name_es...) */
    int rows = 0, cols = 0;
    calc_table_size(c, "elements", &rows, &cols, NULL, 0);
    int vc[64], nvc = 0;
    for (int j = 0; j < cols && nvc < 64; j++) if (!calc_table_is_twin(c, "elements", j)) vc[nvc++] = j;
    TView v;
    tv_init(&v);
    int name = calc_table_find_col(c, "elements", "name"), sym = calc_table_find_col(c, "elements", "symbol");
    int fk = -1;
    for (int k = 0; k < nvc; k++) if (vc[k] == sym) fk = k;
    ok(tv_build(&v, c, "elements", vc, nvc, -1, "hierro") == 1 && v.map[0] == 25, "buscar 'hierro' (español)");
    ok(tv_build(&v, c, "elements", vc, nvc, -1, "IRON") == 1 && v.map[0] == 25, "buscar 'IRON' (inglés)");
    ok(tv_build(&v, c, "elements", vc, nvc, fk, "=fe") == 1 && v.map[0] == 25, "filtrar símbolo = Fe");
    ok(tv_build(&v, c, "elements", vc, nvc, fk, "=f") == 1, "'=f' es la celda entera (flúor)");
    ok(tv_build(&v, c, "elements", vc, nvc, -1, "") == 118, "sin búsqueda: todas");
    v.sort_col = name;
    tv_build(&v, c, "elements", vc, nvc, -1, "");
    calc_table_cell_lang(c, "elements", v.map[0], name, out, sizeof out);
    ok(!strcmp(out, "Actinio"), "ordenar por nombre (Actinio primero)");
    v.sort_col = 0;
    v.sort_desc = 1;
    tv_build(&v, c, "elements", vc, nvc, -1, "");
    ok(v.map[0] == 117 && tv_view_of(&v, 0) == 117, "ordenar por número, de mayor a menor");
    v.keep = 3;
    v.sort_col = -1;
    ok(tv_build(&v, c, "elements", vc, nvc, -1, "hierro") == 2 && v.map[0] == 3, "la fila recién agregada se ve aunque no coincida");
    tv_free(&v);

    /* copiar y pegar */
    int rr[2] = { 0, 25 }, cc[2] = { sym, calc_table_find_col(c, "elements", "mass") };
    char *txt = tv_copy_text(c, "elements", rr, 2, cc, 2, 1, 1, 0);
    ok(txt && !strncmp(txt, "H\t1,008\r\nFe\t55,845\r\n", 20), "copiar con coma decimal");
    free(txt);
    out[0] = 0;
    ok(tv_paste_each("a\tb\r\n1\t\r\n", paste_cell, out) == 2 && !strcmp(out, "[0,0:a][0,1:b][1,0:1][1,1:]"), "pegar desde Excel");

    /* tablas: copiar, renombrar, borrar columna y tabla; las de fábrica no se dejan */
    ok(calc_table_is_factory(c, "elements") && calc_table_is_factory(c, "elementos") && !calc_table_is_factory(c, "nada"), "calc_table_is_factory");
    ok(calc_table_copy(c, "elements", "mis_elementos", err, sizeof err), "duplicar tabla");
    ok(!calc_table_is_factory(c, "mis_elementos"), "la copia es propia");
    calc_table_title(c, "mis_elementos", -1, out, sizeof out);
    ok(!strcmp(out, "elementos (copia)"), "la copia tiene título");
    ok(!calc_table_rename(c, "elements", "x", err, sizeof err) && strstr(err, "no se puede"), "no se renombra una de fábrica");
    ok(!calc_table_drop(c, "elements", err, sizeof err), "no se borra una de fábrica");
    ok(!calc_table_copy(c, "elements", "mis_elementos", err, sizeof err) && strstr(err, "ya existe"), "no se repite un nombre");
    ok(calc_table_rename(c, "mis_elementos", "quimica", err, sizeof err), "renombrar tabla propia");
    ok(calc_table_size(c, "quimica", &rows, &cols, NULL, 0) && rows == 118, "la tabla renombrada tiene sus filas");
    int ecols = cols;
    ok(!calc_table_delete_column(c, "elements", sym, err, sizeof err) && strstr(err, "no se puede"), "columna de fábrica no se borra");
    ok(calc_table_add_column(c, "elements", "nota", err, sizeof err) == ecols && calc_table_save_one(c, "elements", err, sizeof err), "columna propia en tabla de fábrica");
    ok(!calc_table_col_is_factory(c, "elements", ecols) && calc_table_col_is_factory(c, "elements", sym), "calc_table_col_is_factory");
    ok(calc_table_delete_column(c, "elements", ecols, err, sizeof err), "borrar la columna propia");
    ok(calc_table_size(c, "elements", NULL, &cols, NULL, 0) && cols == ecols, "la columna ya no está");
    ok(calc_table_delete_column(c, "quimica", 1, err, sizeof err) && calc_table_size(c, "quimica", NULL, &cols, NULL, 0) && cols == ecols - 1,
       "borrar columna de una tabla propia");
    ok(calc_table_drop(c, "quimica", err, sizeof err) && !calc_table_size(c, "quimica", NULL, NULL, NULL, 0), "borrar tabla propia");

    /* restaurar una fila de fábrica */
    calc_table_set_cell(c, "elements", 25, name, "Fierro");
    calc_table_save_one(c, "elements", err, sizeof err);
    ok(calc_table_restore_row(c, "elements", 25, err, sizeof err), "restaurar la fila del hierro");
    calc_table_cell_plain(c, "elements", 25, name, out, sizeof out);
    ok(!strcmp(out, "Iron") && calc_table_dirty(c, "elements"), "la fila vuelve a ser la de fábrica");
    int r = calc_table_add_row(c, "elements");
    ok(!calc_table_restore_row(c, "elements", r, err, sizeof err) && strstr(err, "no viene"), "una fila nueva no tiene valores de fábrica");

    /* copia de la base */
    char path[1400];
    ok(calc_db_backup(c, path, sizeof path, err, sizeof err) && strstr(path, "respaldos"), "copia de la base");
    FILE *f = fopen(path, "rb");
    ok(f != NULL, "la copia existe");
    if (f) fclose(f);
    calc_free(c);
}

/* ayuda: todas las teclas de todos los modos (con y sin Shift, algebraica y RPN) tienen su globo
 * y su línea de la barra de estado en los dos idiomas */
static void test_help(void)
{
    ok(help_check_catalog() == NULL, "el catálogo de ayuda está completo en los dos idiomas");
    char title[200], body[1200], line[600], what[160];
    for (int lang = 0; lang < 2; lang++) {
        calc_set_language(lang ? CALC_LANG_EN : CALC_LANG_ES);
        int missing = 0;
        for (int m = 0; m < MODE_COUNT; m++)
            for (int i = 0; i < MODES[m].nkeys; i++)
                for (int sh = 0; sh < 2; sh++)
                    for (int rpn = 0; rpn < 2; rpn++) {
                        const Key *k = &MODES[m].keys[i];
                        if (sh && !k->slabel) continue;
                        if (!help_key(k, m, sh, rpn, title, sizeof title, body, sizeof body) || !title[0] || !body[0] ||
                            !help_key_status(k, m, sh, rpn, line, sizeof line)) {
                            if (missing++ < 5) {
                                snprintf(what, sizeof what, "ayuda de la tecla %s (modo %s, Shift %d, RPN %d)",
                                         sh ? k->slabel : k->label, MODES[m].name, sh, rpn);
                                ok(0, what);
                            }
                        }
                    }
        ok(missing == 0, lang ? "every key has help" : "todas las teclas tienen ayuda");
    }
    calc_set_language(CALC_LANG_ES);
    /* ejemplos concretos */
    const Key *vpn = NULL, *pct = NULL, *mod = NULL;
    for (int i = 0; i < MODES[MODE_FIN].nkeys; i++) {
        const Key *k = &MODES[MODE_FIN].keys[i];
        if (!strcmp(k->label, "VPN")) vpn = k;
        if (!strcmp(k->label, "%")) pct = k;
    }
    for (int i = 0; i < MODES[MODE_ANGLE].nkeys; i++)
        if (!strcmp(MODES[MODE_ANGLE].keys[i].label, "mod")) mod = &MODES[MODE_ANGLE].keys[i];
    ok(vpn && help_key(vpn, MODE_FIN, 0, 0, title, sizeof title, body, sizeof body) &&
       strstr(title, "VPN") && strstr(body, "npv(tasa") && strstr(body, "Shift: n"), "globo de VPN con sintaxis y Shift");
    ok(vpn && help_key(vpn, MODE_FIN, 1, 0, title, sizeof title, body, sizeof body) &&
       strstr(title, "cantidad") && strstr(body, "Sin Shift: Valor presente neto"), "globo de VPN con Shift");
    ok(pct && help_key(pct, MODE_FIN, 0, 0, title, sizeof title, body, sizeof body) && !strcmp(title, "Porcentaje"), "% es porcentaje");
    ok(mod && help_key(mod, MODE_ANGLE, 0, 0, title, sizeof title, body, sizeof body) && !strcmp(title, "Módulo"), "mod es módulo");
    const Key *pmt = &MODES[MODE_FIN].keys[0];
    ok(help_key(pmt, MODE_FIN, 0, 1, title, sizeof title, body, sizeof body) && strstr(body, "RPN: pmt(tasa_periodo(), y, x)") && strstr(body, "cuadro Tasa"),
       "en RPN dice qué toma de la pila; la tasa sale del cuadro Tasa");
    {   /* cuadro Tasa: teclas que escriben la tasa y RPN de las funciones con la tasa ya puesta */
        const Key *rate = NULL, *cum = NULL, *imp = NULL;
        for (int i = 0; i < MODES[MODE_FIN].nkeys; i++) {
            const Key *k = &MODES[MODE_FIN].keys[i];
            if (k->kind == K_RATE) rate = k;
            if (!strcmp(k->label, "int.ac")) cum = k;
            if (!strcmp(k->label, "+Imp")) imp = k;
        }
        ok(rate && help_key(rate, MODE_FIN, 0, 0, title, sizeof title, body, sizeof body) && strstr(title, "Tasa"), "tecla Tasa… con ayuda");
        char expr[200];
        int need, pop, cmd;
        ok(cum && rpn_key(cum, expr, sizeof expr, &need, &pop, &cmd) == RA_APPLY && need == 4 &&
           !strcmp(expr, "cumipmt(tasa_periodo(), t, z, y, x)"), "int.ac en RPN toma cuatro de la pila");
        ok(vpn && rpn_key(vpn, expr, sizeof expr, &need, &pop, &cmd) == RA_PUSH && !strcmp(expr, "npv(tasa_periodo())"),
           "VPN en RPN usa los flujos del registro");
        ok(imp && rpn_key(imp, expr, sizeof expr, &need, &pop, &cmd) == RA_APPLY && !strcmp(expr, "con_impuesto(x)"), "+Imp en RPN toma x");
    }
    const Key *eq = NULL;
    for (int i = 0; i < MODES[MODE_DEC].nkeys; i++) if (MODES[MODE_DEC].keys[i].kind == K_EVAL) eq = &MODES[MODE_DEC].keys[i];
    ok(eq && help_key(eq, MODE_DEC, 0, 1, title, sizeof title, body, sizeof body) && !strcmp(title, "Enter"), "= es Enter en RPN");
    calc_set_language(CALC_LANG_EN);
    ok(vpn && help_key(vpn, MODE_FIN, 0, 0, title, sizeof title, body, sizeof body) && strstr(title, "Net present value"), "NPV tooltip in English");
    /* en inglés, lo que escriben las teclas y los botones Insertar va con los nombres en inglés */
    {
        PtElement e;
        memset(&e, 0, sizeof e);
        snprintf(e.sym, sizeof e.sym, "Fe");
        char t[200], x[128];
        int need, pop, cmd;
        pt_insert_text(&e, 1, t, sizeof t);
        ok(!strcmp(t, "lookup(\"elements\", \"symbol\", \"Fe\", \"mass\")"), "insert lookup in English");
        ok(cnv_run_text(0, "km", "mi", "5", t, sizeof t) && !strcmp(t, "convert(5, \"km\", \"mi\")"), "cnv> in English");
        ok(!strcmp(key_expr("pmt(tasa_periodo(), "), "pmt(period_rate(), ") && !strcmp(key_expr("sin_margen("), "remove_markup("), "key_expr");
        ok(!strcmp(key_expr("sin("), "sin("), "key_expr leaves sin( alone");
        ok(vpn && rpn_key(vpn, x, sizeof x, &need, &pop, &cmd) == RA_PUSH && !strcmp(x, "npv(period_rate())"), "NPV in RPN, in English");
        ok(!strcmp(T("constante(\"%s\")"), "constant(\"%s\")"), "constant() in English");
        static const char *const ES[] = { "tasa_", "con_impuesto", "sin_impuesto", "con_margen", "sin_margen", "con_descuento", "sin_descuento" };
        for (int m = 0; m < MODE_COUNT; m++)
            for (int i = 0; i < MODES[m].nkeys; i++)
                for (int s = 0; s < 2; s++) {
                    const char *kt = s ? MODES[m].keys[i].stext : MODES[m].keys[i].text;
                    for (size_t q = 0; kt && q < sizeof ES / sizeof ES[0]; q++)
                        if (strstr(key_expr(kt), ES[q])) ok(0, kt);
                }
    }
    calc_set_language(CALC_LANG_ES);
    /* menús */
    ok(help_menu("&Tablas...\tCtrl+T") && strstr(help_menu("&Tablas...\tCtrl+T"), "tablas"), "ayuda del menú Tablas");
    ok(help_menu("_Decimal") != NULL, "ayuda de un menú de GTK (con _)");
    ok(help_menu("Base %d") != NULL && help_menu("%d bits") != NULL, "ayuda de los menús numerados");
    ok(help_menu("no existe") == NULL, "menú sin ayuda");
    help_mode = HELP_STATUS;
    ok(!help_tips_on() && help_status_on(), "sólo barra de estado");
    help_mode = HELP_TIPS;
    ok(help_tips_on() && !help_status_on(), "sólo globos");
    help_mode = HELP_OFF;
    ok(!help_tips_on() && !help_status_on(), "ayuda desactivada");
    help_mode = HELP_BOTH;
}


/* red simulada para cur_download: la primera dirección falla, la réplica y la TRM responden */
static int fake_calls;
static int fake_get(const char *url, char **body, size_t *len, char *err, size_t errsz)
{
    fake_calls++;
    const char *r = NULL;
    if (strstr(url, "jsdelivr")) { snprintf(err, errsz, "sin conexión"); return 0; }
    if (strstr(url, "pages.dev")) r = "{\"date\": \"2026-12-20\", \"usd\": {\"eur\": 0.5, \"cop\": 4000, \"btc\": 0.00001}}";
    if (strstr(url, "datos.gov.co")) r = "[{\"valor\":\"3900\",\"unidad\":\"COP\",\"vigenciadesde\":\"2026-12-20T00:00:00.000\"}]";
    if (!r) return 0;
    *len = strlen(r);
    *body = malloc(*len + 1);
    memcpy(*body, r, *len + 1);
    return 1;
}
static int fail_get(const char *url, char **body, size_t *len, char *err, size_t errsz)
{
    (void)url; (void)body; (void)len;
    snprintf(err, errsz, "sin red");
    return 0;
}

static void test_currency(void)
{
    char err[400], rep[600];
#ifdef _WIN32
    system("attrib -r /s build\\test_cur\\* >nul 2>&1 & rmdir /s /q build\\test_cur >nul 2>&1 & mkdir build\\test_cur");
#else
    if (system("rm -rf build/test_cur; mkdir -p build/test_cur") != 0) { }
#endif
    ok(calc_install_default(FABRICA "/amazingcalc.db", "build/test_cur", err, sizeof err), "monedas: base de fábrica");
    Calc *c = calc_new();
    calc_set_data_dir(c, "build/test_cur");
    calc_migrate(c, rep, sizeof rep);
    int rows[400];
    snprintf(cur_prefs.favs, sizeof cur_prefs.favs, "%s", "COP");
    int n = cur_list(c, "", 0, rows, 400);
    CalcCurrency cc;
    ok(n > 200 && calc_currency_info(c, rows[0], &cc) && !strcmp(cc.code, "COP"), "lista: más de 200 monedas, las favoritas primero");
    n = cur_list(c, "dolar canad", 0, rows, 400);
    ok(n == 1 && calc_currency_info(c, rows[0], &cc) && !strcmp(cc.code, "CAD"), "búsqueda sin tildes ni mayúsculas");
    n = cur_list(c, "jpy", 0, rows, 400);
    ok(n == 1, "búsqueda por código");
    ok(cur_list(c, "", 1, rows, 400) == 1, "sólo favoritas");
    cur_toggle_fav("eur");
    ok(cur_is_fav("EUR") && cur_is_fav("cop"), "favorita nueva");
    cur_toggle_fav("COP");
    ok(!cur_is_fav("COP") && !strcmp(cur_prefs.favs, "eur"), "quitar favorita");
    double v;
    ok(cur_parse_amount("1 234,5", &v) && v == 1234.5 && !cur_parse_amount("12a", &v) && !cur_parse_amount("", &v), "cantidades");
    char buf[64];
    cur_format(3476.114, buf, sizeof buf);
    ok(!strcmp(buf, "3476.11"), "formato de cantidades grandes");
    cur_format(0.000287677, buf, sizeof buf);
    ok(!strcmp(buf, "0.000287677"), "formato de cantidades pequeñas");
    /* preferencias */
    char cfg[1000] = "";
    cur_prefs.auto_daily = 1;
    snprintf(cur_prefs.last, sizeof cur_prefs.last, "%s", "2000-01-01");
    ok(cur_due_today(), "toca la actualización diaria");
    cur_config_write(cfg, sizeof cfg);
    ok(strstr(cfg, "monedas_auto=1\n") && strstr(cfg, "monedas_favoritas=eur\n"), "configuración escrita");
    ok(cur_config_line("monedas_desde=EUR\r") && !strcmp(cur_prefs.from, "EUR") && cur_config_line("monedas_raro=1") &&
       !cur_config_line("fin_tasa=1"), "configuración leída");
    /* descarga: réplica cuando falla la primera dirección; la TRM se aplica al peso */
    CurDownload d = { 0 };
    fake_calls = 0;
    cur_download(fake_get, &d);
    ok(d.usd && d.trm && fake_calls == 3 && !strcmp(d.source, "fawazahmed0"), "descarga con la réplica");
    ok(cur_apply(c, &d, rep, sizeof rep) && strstr(rep, "Tasas actualizadas") && !cur_due_today(), "tasas aplicadas");
    cur_download_free(&d);
    double r;
    ok(calc_currency_convert(c, 1, "USD", "COP", &r, err, sizeof err) && r == 3900, "peso con la TRM");
    cur_rate_text(c, "EUR", "COP", rep, sizeof rep);
    ok(strstr(rep, "1 EUR = 7800.00 COP") && strstr(rep, "2026-12-20") && strstr(rep, "TRM"), "texto de la tasa");
    CurDownload f = { 0 };
    cur_download(fail_get, &f);
    ok(!f.usd && !cur_apply(c, &f, rep, sizeof rep) && strstr(rep, "sin red"), "sin red: se avisa y se conservan las tasas");
    cur_download_free(&f);
    ok(calc_currency_convert(c, 2, "EUR", "USD", &r, err, sizeof err) && r == 4, "las tasas siguen");
    cur_prefs.auto_daily = 0;
    calc_free(c);
}

int main(void)
{
    textos_registrar();
    calc_set_language(CALC_LANG_ES);
    test_nutrition();
    test_tables();
    test_table_view();
    test_pomodoro();
    test_graphs();
    test_dates();
    test_help();
    test_currency();
    printf("%d/%d pruebas comunes correctas\n", total - fails, total);
    return fails != 0;
}
