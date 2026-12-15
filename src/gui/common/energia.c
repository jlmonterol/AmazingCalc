/* energia.c — calculadora de calorías y de proteína (las fórmulas están en energia.h) */
#include "energia.h"
#include "textos.h"

#include <stdio.h>

#define KCAL_PER_KG 7700.0

static const double FACTOR[EN_NACTIVITY] = { 1.2, 1.375, 1.55, 1.725, 1.9 };

static const char *const ACT_NAME[EN_NACTIVITY] = {
    "Sedentario", "Actividad ligera", "Actividad moderada", "Actividad intensa", "Actividad muy intensa",
};
static const char *const ACT_DESC[EN_NACTIVITY] = {
    "poco o ningún ejercicio, trabajo sentado",
    "ejercicio ligero 1 a 3 días por semana",
    "ejercicio moderado 3 a 5 días por semana",
    "ejercicio intenso 6 o 7 días por semana",
    "ejercicio muy intenso o trabajo físico y entrenamiento diario",
};

static const char *const FORMULA[EN_NFORMULAS] = {
    "Mifflin-St Jeor (1990)", "Harris-Benedict revisada (1984)", "Harris-Benedict original (1918)",
    "Katch-McArdle (usa el % de grasa)",
};

static const char *const GOAL[EN_NGOALS] = {
    "Mantener el peso", "Bajar 0,25 kg por semana", "Bajar 0,5 kg por semana", "Bajar 1 kg por semana",
    "Ganar músculo (superávit de 5 %)", "Ganar músculo (superávit de 10 %)",
};

static const char *const PROT_NAME[EN_NPROTEIN] = {
    "Poca actividad física", "Ejercicio aeróbico o de resistencia", "Fuerza, para ganar músculo",
    "Bajar grasa entrenando fuerza", "Adulto mayor (65 años o más)",
};
static const double PROT_LO[EN_NPROTEIN] = { 0.8, 1.2, 1.6, 1.8, 1.0 };
static const double PROT_HI[EN_NPROTEIN] = { 1.0, 1.4, 2.2, 2.7, 1.2 };

static double t_kcal, t_prot;   /* metas para la calculadora nutricional */

int en_valid(const EnPerson *p, char *err, size_t errsz)
{
    const char *msg = NULL;
    if (p->age < 15 || p->age > 100) msg = "La edad debe estar entre 15 y 100 años: las fórmulas son para adultos y adolescentes mayores.";
    else if (p->height < 120 || p->height > 230) msg = "La estatura debe estar entre 120 y 230 cm.";
    else if (p->weight < 30 || p->weight > 300) msg = "El peso debe estar entre 30 y 300 kg.";
    else if (p->formula == EN_KATCH && (p->fat_pct < 3 || p->fat_pct > 70)) msg = "La fórmula de Katch-McArdle necesita el % de grasa corporal (entre 3 y 70).";
    if (msg && err && errsz) snprintf(err, errsz, "%s", T(msg));
    return msg == NULL;
}

double en_bmr(const EnPerson *p)
{
    double W = p->weight, H = p->height, A = p->age;
    switch (p->formula) {
    case EN_HB_REVISED:
        return p->male ? 88.362 + 13.397 * W + 4.799 * H - 5.677 * A
                       : 447.593 + 9.247 * W + 3.098 * H - 4.330 * A;
    case EN_HB_ORIGINAL:
        return p->male ? 66.473 + 13.7516 * W + 5.0033 * H - 6.755 * A
                       : 655.0955 + 9.5634 * W + 1.8496 * H - 4.6756 * A;
    case EN_KATCH:
        if (p->fat_pct < 0) return -1;
        return 370 + 21.6 * W * (1 - p->fat_pct / 100);
    default:
        return 10 * W + 6.25 * H - 5 * A + (p->male ? 5 : -161);
    }
}

double en_activity_factor(int a) { return a >= 0 && a < EN_NACTIVITY ? FACTOR[a] : 1.2; }

double en_tdee(const EnPerson *p)
{
    double b = en_bmr(p);
    return b < 0 ? -1 : b * en_activity_factor(p->activity);
}

const char *en_formula_name(int f) { return f >= 0 && f < EN_NFORMULAS ? FORMULA[f] : ""; }
const char *en_activity_name(int a) { return a >= 0 && a < EN_NACTIVITY ? ACT_NAME[a] : ""; }
const char *en_activity_desc(int a) { return a >= 0 && a < EN_NACTIVITY ? ACT_DESC[a] : ""; }
const char *en_goal_name(int g) { return g >= 0 && g < EN_NGOALS ? GOAL[g] : ""; }
const char *en_protein_name(int l) { return l >= 0 && l < EN_NPROTEIN ? PROT_NAME[l] : ""; }

double en_goal_kcal(const EnPerson *p, int goal)
{
    double t = en_tdee(p);
    if (t < 0) return -1;
    switch (goal) {
    case 1: return t - 0.25 * KCAL_PER_KG / 7;
    case 2: return t - 0.5 * KCAL_PER_KG / 7;
    case 3: return t - 1.0 * KCAL_PER_KG / 7;
    case 4: return t * 1.05;
    case 5: return t * 1.10;
    default: return t;
    }
}

double en_goal_rate(const EnPerson *p, int goal)
{
    double t = en_tdee(p);
    return t < 0 ? 0 : (en_goal_kcal(p, goal) - t) * 7 / KCAL_PER_KG;
}

double en_min_kcal(const EnPerson *p)
{
    return p->male ? 1500 : 1200;
}

double en_bmi(const EnPerson *p)
{
    double h = p->height / 100;
    return h > 0 ? p->weight / (h * h) : 0;
}

double en_reference_weight(const EnPerson *p)
{
    double h = p->height / 100;
    return 25 * h * h;
}

void en_protein(const EnPerson *p, int level, int vegetarian, int meals, EnProtein *o)
{
    if (level < 0 || level >= EN_NPROTEIN) level = 0;
    o->adjusted = en_bmi(p) >= 30;
    o->weight_used = o->adjusted ? en_reference_weight(p) : p->weight;
    double k = vegetarian ? 1.10 : 1.0;
    o->gkg_lo = PROT_LO[level] * k;
    o->gkg_hi = PROT_HI[level] * k;
    o->lo = o->gkg_lo * o->weight_used;
    o->hi = o->gkg_hi * o->weight_used;
    o->mid = (o->lo + o->hi) / 2;
    o->per_meal = o->mid / (meals > 0 ? meals : 1);
}

void en_macros(double kcal, double protein_g, double *fat_g, double *carb_g, double pct[3])
{
    double pk = protein_g * 4, fk = kcal * 0.30;
    double ck = kcal - pk - fk;
    if (ck < 0) ck = 0;
    *fat_g = fk / 9;
    *carb_g = ck / 4;
    double sum = pk + fk + ck;
    pct[0] = sum > 0 ? 100 * pk / sum : 0;
    pct[1] = sum > 0 ? 100 * fk / sum : 0;
    pct[2] = sum > 0 ? 100 * ck / sum : 0;
}

void en_set_targets(double kcal, double protein_g) { t_kcal = kcal; t_prot = protein_g; }

int en_get_targets(double *kcal, double *protein_g)
{
    *kcal = t_kcal;
    *protein_g = t_prot;
    return t_kcal > 0;
}
