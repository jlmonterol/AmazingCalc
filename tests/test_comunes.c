/* test_comunes.c — pruebas de la parte común de las interfaces: minerales y vitaminas de la tabla
 * de alimentos y Pomodoro. Se ejecuta con "make test" desde la raíz del proyecto. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "calc.h"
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

int main(void)
{
    textos_registrar();
    calc_set_language(CALC_LANG_ES);
    test_nutrition();
    test_pomodoro();
    printf("%d/%d pruebas comunes correctas\n", total - fails, total);
    return fails != 0;
}
