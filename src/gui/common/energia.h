/* energia.h — calculadora de calorías y de proteína (parte común a Win32 y GTK).
 *
 * Calorías: la tasa metabólica basal (TMB) se estima con una de cuatro ecuaciones y se
 * multiplica por el factor de actividad para obtener el gasto diario total. A partir de él se
 * calculan las calorías para mantener, bajar o subir de peso.
 *   - Mifflin-St Jeor (1990), la que se usa por omisión:
 *       hombres 10 P + 6.25 E - 5 A + 5;  mujeres 10 P + 6.25 E - 5 A - 161
 *   - Harris-Benedict revisada por Roza y Shizgal (1984):
 *       hombres 88.362 + 13.397 P + 4.799 E - 5.677 A;  mujeres 447.593 + 9.247 P + 3.098 E - 4.330 A
 *   - Harris-Benedict original (1918):
 *       hombres 66.473 + 13.7516 P + 5.0033 E - 6.755 A;  mujeres 655.0955 + 9.5634 P + 1.8496 E - 4.6756 A
 *   - Katch-McArdle (con el % de grasa): 370 + 21.6 MM, MM = masa magra en kg
 *   (P peso en kg, E estatura en cm, A edad en años)
 * Factores de actividad: 1.2, 1.375, 1.55, 1.725 y 1.9.
 * Un kilo de peso corporal se cuenta como unas 7700 kcal (aproximación clásica).
 *
 * Proteína: gramos por kilo de peso según la actividad, con un rango (mínimo y máximo):
 *   poca actividad 0.8 a 1.0 (ingesta recomendada de 0.8 g/kg); ejercicio aeróbico 1.2 a 1.4;
 *   fuerza para ganar músculo 1.6 a 2.2; bajar grasa entrenando fuerza 1.8 a 2.7;
 *   adulto mayor 1.0 a 1.2. La dieta vegetariana suma un 10 %. Con obesidad (IMC >= 30) se
 *   usa el peso de referencia (el de un IMC de 25 para la estatura). */
#ifndef NC_ENERGIA_H
#define NC_ENERGIA_H

#include <stddef.h>

enum { EN_MIFFLIN, EN_HB_REVISED, EN_HB_ORIGINAL, EN_KATCH, EN_NFORMULAS };
enum { EN_NACTIVITY = 5 };
enum { EN_NGOALS = 6 };
enum { EN_NPROTEIN = 5 };

typedef struct {
    int    male;        /* 1 hombre, 0 mujer */
    double age;         /* años */
    double height;      /* cm */
    double weight;      /* kg */
    double fat_pct;     /* % de grasa corporal; < 0 si no se conoce */
    int    activity;    /* 0..EN_NACTIVITY-1 */
    int    formula;     /* EN_MIFFLIN... */
} EnPerson;

/* 1 si los datos son razonables; si no, deja en err un mensaje (en el idioma de la interfaz) */
int en_valid(const EnPerson *p, char *err, size_t errsz);

/* tasa metabólica basal (kcal/día); < 0 si la fórmula no se puede usar (Katch-McArdle sin %) */
double en_bmr(const EnPerson *p);
/* gasto diario total = TMB × factor de actividad */
double en_tdee(const EnPerson *p);

const char *en_formula_name(int f);          /* nombres en español: traducir con T() */
const char *en_activity_name(int a);
const char *en_activity_desc(int a);
double      en_activity_factor(int a);

/* objetivos: 0 mantener, 1..3 bajar 0.25, 0.5 y 1 kg por semana, 4 y 5 subir (superávit
 * ligero de 5 % y de 10 % para ganar músculo) */
const char *en_goal_name(int goal);
double      en_goal_kcal(const EnPerson *p, int goal);
/* cambio de peso por semana del objetivo (kg; negativo al bajar), estimado con 7700 kcal/kg */
double      en_goal_rate(const EnPerson *p, int goal);
/* mínimo de calorías sin supervisión profesional: 1200 kcal (mujeres) o 1500 (hombres) */
double      en_min_kcal(const EnPerson *p);

/* índice de masa corporal y peso de referencia (IMC 25) */
double en_bmi(const EnPerson *p);
double en_reference_weight(const EnPerson *p);

typedef struct {
    double weight_used;   /* kg con los que se calculó */
    int    adjusted;      /* 1 si se usó el peso de referencia (obesidad) */
    double gkg_lo, gkg_hi;/* g por kg */
    double lo, hi, mid;   /* g por día */
    double per_meal;      /* g por comida (mid / comidas) */
} EnProtein;

const char *en_protein_name(int level);
void en_protein(const EnPerson *p, int level, int vegetarian, int meals, EnProtein *out);

/* reparto de las calorías de un objetivo: proteína (g), grasa (30 % de las kcal) y
 * carbohidratos (el resto); devuelve también los porcentajes */
void en_macros(double kcal, double protein_g, double *fat_g, double *carb_g, double pct[3]);

/* metas diarias que calculó la ventana (las usa la calculadora nutricional); 0 = sin calcular */
void en_set_targets(double kcal, double protein_g);
int  en_get_targets(double *kcal, double *protein_g);

#endif
