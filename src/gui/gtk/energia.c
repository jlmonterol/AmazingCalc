/* energia.c — ventana "Calorías y proteína" (GTK 3).
 *
 * A la izquierda se escriben los datos (sexo, edad, estatura, peso, % de grasa opcional,
 * actividad y fórmula) y el tipo de actividad para la proteína; a la derecha se ven la tasa
 * metabólica basal, el gasto diario, una lista de objetivos (mantener, bajar o subir de peso)
 * y, para el objetivo elegido en la lista, la proteína y el reparto de las calorías.
 *
 * Las fórmulas están en ../common/energia.c; aquí sólo está la ventana. */
#include "gui.h"
#include "energia.h"
#include "nutricion.h"

#include <stdio.h>
#include <string.h>

enum { GC_NAME, GC_KCAL, GC_DIFF, GC_RATE, GC_NOTE, GC_N };

static GtkWidget *e_sex, *e_age, *e_height, *e_weight, *e_fat, *e_act, *e_actdesc, *e_formula;
static GtkWidget *e_prot, *e_veg, *e_meals, *e_head, *e_list, *e_summary, *e_inskcal, *e_insprot;
static GtkListStore *s_goals;

/* valores que se conservan al cerrar y volver a abrir la ventana */
static int  s_male = 0, s_act = 1, s_formula = EN_MIFFLIN, s_prot = 0, s_veg = 0, s_goal = 0;
static char s_age[16] = "30", s_height[16] = "165", s_weight[16] = "65", s_fat[16] = "", s_meals[16] = "4";
static int  building;
static int  valid;
static double cur_kcal, cur_prot;

static double num_of(GtkWidget *entry)
{
    double v;
    return nut_parse_qty(gtk_entry_get_text(GTK_ENTRY(entry)), &v) ? v : -1;
}

static const char *sex_name(int i) { return i ? "Hombre" : "Mujer"; }

static void combo_fill(GtkWidget *cb, const char *(*name)(int), int n, int sel)
{
    gtk_combo_box_text_remove_all(GTK_COMBO_BOX_TEXT(cb));
    for (int i = 0; i < n; i++) gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(cb), T(name(i)));
    gtk_combo_box_set_active(GTK_COMBO_BOX(cb), sel);
}

static void recompute(void)
{
    if (building || !e_list) return;
    EnPerson p = { s_male, num_of(e_age), num_of(e_height), num_of(e_weight), num_of(e_fat), s_act, s_formula };
    gtk_label_set_text(GTK_LABEL(e_actdesc), T(en_activity_desc(s_act)));
    char err[256], line[1024];
    valid = en_valid(&p, err, sizeof err);
    building = 1;
    gtk_list_store_clear(s_goals);
    building = 0;
    gtk_widget_set_sensitive(e_inskcal, valid);
    gtk_widget_set_sensitive(e_insprot, valid);
    if (!valid) {
        gtk_label_set_text(GTK_LABEL(e_head), err);
        gtk_label_set_text(GTK_LABEL(e_summary), "");
        en_set_targets(0, 0);
        return;
    }
    double bmr = en_bmr(&p), tdee = en_tdee(&p), minimum = en_min_kcal(&p);
    snprintf(line, sizeof line, T("Metabolismo basal: %.0f kcal/día · Gasto diario: %.0f kcal/día (× %.4g)\nÍndice de masa corporal: %.1f kg/m²"),
             bmr, tdee, en_activity_factor(s_act), en_bmi(&p));
    gtk_label_set_text(GTK_LABEL(e_head), line);

    building = 1;
    GtkTreeIter it, sel_it;
    for (int k = 0; k < EN_NGOALS; k++) {
        double kc = en_goal_kcal(&p, k), rate = en_goal_rate(&p, k);
        char kb[32], db[32], rb[32];
        snprintf(kb, sizeof kb, "%.0f", kc);
        snprintf(db, sizeof db, k ? "%+.0f" : "0", kc - tdee);
        snprintf(rb, sizeof rb, k ? "%+.2f kg" : "0", rate);
        const char *note = "";
        if (kc < minimum) note = T("bajo el mínimo");
        else if (rate < 0 && -rate > p.weight * 0.01) note = T("más del 1 % del peso");
        gtk_list_store_insert_with_values(s_goals, &it, -1, GC_NAME, T(en_goal_name(k)), GC_KCAL, kb,
                                          GC_DIFF, db, GC_RATE, rb, GC_NOTE, note, -1);
        if (k == s_goal) sel_it = it;
    }
    gtk_tree_selection_select_iter(gtk_tree_view_get_selection(GTK_TREE_VIEW(e_list)), &sel_it);
    building = 0;

    double meals = num_of(e_meals);
    if (meals < 1 || meals > 10) meals = 4;
    EnProtein pr;
    en_protein(&p, s_prot, s_veg, (int)meals, &pr);
    double kc = en_goal_kcal(&p, s_goal), fat, carb, pct[3];
    if (kc < minimum) kc = minimum;
    en_macros(kc, pr.mid, &fat, &carb, pct);
    int n = snprintf(line, sizeof line, T("Para «%s»: %.0f kcal al día"), T(en_goal_name(s_goal)), kc);
    if (en_goal_kcal(&p, s_goal) < minimum && n > 0 && (size_t)n < sizeof line)
        n += snprintf(line + n, sizeof line - (size_t)n, T(" (se usa el mínimo de %.0f kcal)"), minimum);
    if (n > 0 && (size_t)n < sizeof line)
        n += snprintf(line + n, sizeof line - (size_t)n,
                      T("\nProteína: %.0f a %.0f g al día (%.1f a %.1f g/kg), unos %.0f g en cada una de %.0f comidas"),
                      pr.lo, pr.hi, pr.gkg_lo, pr.gkg_hi, pr.per_meal, meals);
    if (pr.adjusted && n > 0 && (size_t)n < sizeof line)
        n += snprintf(line + n, sizeof line - (size_t)n, T("\n(con IMC de 30 o más se calcula con el peso de referencia: %.0f kg)"), pr.weight_used);
    if (n > 0 && (size_t)n < sizeof line)
        snprintf(line + n, sizeof line - (size_t)n,
                 T("\nReparto: proteína %.0f g (%.0f %%) · grasa %.0f g (%.0f %%) · carbohidratos %.0f g (%.0f %%)"),
                 pr.mid, pct[0], fat, pct[1], carb, pct[2]);
    gtk_label_set_text(GTK_LABEL(e_summary), line);
    cur_kcal = kc;
    cur_prot = pr.mid;
    en_set_targets(kc, pr.mid);
    nutrition_targets_changed();
}

/* ---------- señales ---------- */

static void on_changed(GtkWidget *w, gpointer ud)
{
    (void)ud;
    if (building) return;
    if (GTK_IS_COMBO_BOX(w)) {
        int sel = gtk_combo_box_get_active(GTK_COMBO_BOX(w));
        if (sel < 0) return;
        if (w == e_sex) s_male = sel;
        else if (w == e_act) s_act = sel;
        else if (w == e_formula) s_formula = sel;
        else if (w == e_prot) s_prot = sel;
    } else if (w == e_veg) {
        s_veg = gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(w));
    }
    recompute();
}

static void on_goal(GtkTreeSelection *sel, gpointer ud)
{
    (void)ud;
    if (building) return;
    GtkTreeModel *m;
    GtkTreeIter it;
    if (!gtk_tree_selection_get_selected(sel, &m, &it)) return;
    GtkTreePath *path = gtk_tree_model_get_path(m, &it);
    int row = gtk_tree_path_get_indices(path)[0];
    gtk_tree_path_free(path);
    if (row == s_goal) return;
    s_goal = row;
    recompute();
}

static void insert_number(double v)
{
    char b[64];
    snprintf(b, sizeof b, "%.0f", v);
    app_insert(b);
}

static void on_inskcal(GtkWidget *w, gpointer ud) { (void)w; (void)ud; if (valid) insert_number(cur_kcal); }
static void on_insprot(GtkWidget *w, gpointer ud) { (void)w; (void)ud; if (valid) insert_number(cur_prot); }
static void on_nutri(GtkWidget *w, gpointer ud) { (void)w; (void)ud; nutrition_show(); }

static gboolean on_key(GtkWidget *w, GdkEventKey *ev, gpointer ud)
{
    (void)ud;
    if (ev->keyval == GDK_KEY_Escape) { gtk_widget_destroy(w); return TRUE; }
    return FALSE;
}

static void on_destroy(GtkWidget *w, gpointer ud)
{
    (void)w; (void)ud;
    snprintf(s_age, sizeof s_age, "%s", gtk_entry_get_text(GTK_ENTRY(e_age)));
    snprintf(s_height, sizeof s_height, "%s", gtk_entry_get_text(GTK_ENTRY(e_height)));
    snprintf(s_weight, sizeof s_weight, "%s", gtk_entry_get_text(GTK_ENTRY(e_weight)));
    snprintf(s_fat, sizeof s_fat, "%s", gtk_entry_get_text(GTK_ENTRY(e_fat)));
    snprintf(s_meals, sizeof s_meals, "%s", gtk_entry_get_text(GTK_ENTRY(e_meals)));
    g.energy = NULL;
    e_list = NULL;
}

/* ---------- ventana ---------- */

void energy_relabel(void)
{
    if (!g.energy) return;
    building = 1;
    combo_fill(e_sex, sex_name, 2, s_male);
    combo_fill(e_act, en_activity_name, EN_NACTIVITY, s_act);
    combo_fill(e_formula, en_formula_name, EN_NFORMULAS, s_formula);
    combo_fill(e_prot, en_protein_name, EN_NPROTEIN, s_prot);
    building = 0;
    recompute();
}

/* etiqueta traducible alineada a la izquierda; con target, su letra de acceso lleva a él */
static GtkWidget *label(const char *text, GtkWidget *target, const char *css)
{
    GtkWidget *l = gtk_label_new(NULL);
    tr_widget(l, text);
    gtk_label_set_xalign(GTK_LABEL(l), 0.0f);
    if (target) gtk_label_set_mnemonic_widget(GTK_LABEL(l), target);
    if (css) gtk_style_context_add_class(gtk_widget_get_style_context(l), css);
    return l;
}

static GtkWidget *entry(const char *text)
{
    GtkWidget *e = gtk_entry_new();
    gtk_entry_set_text(GTK_ENTRY(e), text);
    gtk_entry_set_width_chars(GTK_ENTRY(e), 7);
    gtk_entry_set_alignment(GTK_ENTRY(e), 1.0f);
    gtk_widget_set_halign(e, GTK_ALIGN_START);
    g_signal_connect(e, "changed", G_CALLBACK(on_changed), NULL);
    return e;
}

static GtkWidget *combo(void)
{
    GtkWidget *c = gtk_combo_box_text_new();
    g_signal_connect(c, "changed", G_CALLBACK(on_changed), NULL);
    return c;
}

/* fila de la cuadrícula: etiqueta, campo y unidad (opcional) */
static void grid_row(GtkWidget *grid, int row, const char *text, GtkWidget *field, const char *unit)
{
    gtk_grid_attach(GTK_GRID(grid), label(text, field, NULL), 0, row, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), field, 1, row, unit ? 1 : 2, 1);
    if (unit) gtk_grid_attach(GTK_GRID(grid), label(unit, NULL, NULL), 2, row, 1, 1);
}

static void add_column(const char *title, int col, int right, int expand)
{
    GtkCellRenderer *r = gtk_cell_renderer_text_new();
    if (right) g_object_set(r, "xalign", 1.0f, NULL);
    GtkTreeViewColumn *c = gtk_tree_view_column_new_with_attributes("", r, "text", col, NULL);
    tr_column(c, title);
    gtk_tree_view_column_set_expand(c, expand);
    if (right) gtk_tree_view_column_set_alignment(c, 1.0f);
    gtk_tree_view_append_column(GTK_TREE_VIEW(e_list), c);
}

void energy_show(void)
{
    if (g.energy) {
        gtk_window_present(GTK_WINDOW(g.energy));
        return;
    }
    GtkWidget *win = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    g.energy = win;
    tr_widget(win, "Calorías y proteína — AmazingCalc");
    gtk_window_set_default_size(GTK_WINDOW(win), 1120, 640);
    gtk_window_set_transient_for(GTK_WINDOW(win), GTK_WINDOW(g.main));
    gtk_window_set_destroy_with_parent(GTK_WINDOW(win), TRUE);
    g_signal_connect(win, "destroy", G_CALLBACK(on_destroy), NULL);
    g_signal_connect(win, "key-press-event", G_CALLBACK(on_key), NULL);

    building = 1;
    GtkWidget *outer = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 18);
    gtk_container_set_border_width(GTK_CONTAINER(outer), 12);
    gtk_container_add(GTK_CONTAINER(win), outer);

    /* izquierda: datos */
    GtkWidget *grid = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(grid), 8);
    gtk_grid_set_column_spacing(GTK_GRID(grid), 8);
    gtk_box_pack_start(GTK_BOX(outer), grid, FALSE, FALSE, 0);
    e_sex = combo();
    tr_tooltip(e_sex, "Las fórmulas del metabolismo son distintas para hombres y mujeres.");
    e_age = entry(s_age);
    tr_tooltip(e_age, "Edad en años.");
    e_height = entry(s_height);
    tr_tooltip(e_height, "Estatura en centímetros.");
    e_weight = entry(s_weight);
    tr_tooltip(e_weight, "Peso en kilogramos.");
    e_fat = entry(s_fat);
    tr_tooltip(e_fat, "Porcentaje de grasa corporal (opcional; lo usa la fórmula de Katch-McArdle).");
    e_act = combo();
    tr_tooltip(e_act, "Actividad física habitual: multiplica el metabolismo basal.");
    e_formula = combo();
    tr_tooltip(e_formula, "Fórmula del metabolismo basal: Mifflin-St Jeor, Harris-Benedict o Katch-McArdle.");
    e_prot = combo();
    tr_tooltip(e_prot, "Ejercicio que hace: define los gramos de proteína por kilo.");
    e_meals = entry(s_meals);
    tr_tooltip(e_meals, "Comidas al día, para repartir la proteína.");
    e_veg = gtk_check_button_new();
    tr_tooltip(e_veg, "Suma un 10 % de proteína, porque la vegetal se aprovecha algo menos.");
    tr_widget(e_veg, "Dieta &vegetariana (10 % más)");
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(e_veg), s_veg);
    g_signal_connect(e_veg, "toggled", G_CALLBACK(on_changed), NULL);
    e_actdesc = gtk_label_new("");
    gtk_label_set_xalign(GTK_LABEL(e_actdesc), 0.0f);
    gtk_label_set_line_wrap(GTK_LABEL(e_actdesc), TRUE);
    gtk_label_set_max_width_chars(GTK_LABEL(e_actdesc), 36);
    gtk_style_context_add_class(gtk_widget_get_style_context(e_actdesc), "dim-label");

    int r = 0;
    gtk_grid_attach(GTK_GRID(grid), label("Sus datos", NULL, "accent-text"), 0, r++, 3, 1);
    grid_row(grid, r++, "&Sexo:", e_sex, NULL);
    grid_row(grid, r++, "&Edad:", e_age, "años");
    grid_row(grid, r++, "Es&tatura:", e_height, "cm");
    grid_row(grid, r++, "&Peso:", e_weight, "kg");
    grid_row(grid, r++, "&Grasa:", e_fat, "% (opcional)");
    grid_row(grid, r++, "&Actividad:", e_act, NULL);
    gtk_grid_attach(GTK_GRID(grid), e_actdesc, 1, r++, 2, 1);
    grid_row(grid, r++, "&Fórmula:", e_formula, NULL);
    GtkWidget *sp = gtk_label_new("");
    gtk_grid_attach(GTK_GRID(grid), sp, 0, r++, 3, 1);
    gtk_grid_attach(GTK_GRID(grid), label("Proteína", NULL, "accent-text"), 0, r++, 3, 1);
    grid_row(grid, r++, "&Ejercicio:", e_prot, NULL);
    grid_row(grid, r++, "&Comidas al día:", e_meals, NULL);
    gtk_grid_attach(GTK_GRID(grid), e_veg, 1, r++, 2, 1);

    /* derecha: resultados */
    GtkWidget *right = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    gtk_box_pack_start(GTK_BOX(outer), right, TRUE, TRUE, 0);
    e_head = gtk_label_new("");
    gtk_label_set_xalign(GTK_LABEL(e_head), 0.0f);
    gtk_label_set_selectable(GTK_LABEL(e_head), TRUE);
    gtk_style_context_add_class(gtk_widget_get_style_context(e_head), "accent-text");
    gtk_box_pack_start(GTK_BOX(right), e_head, FALSE, FALSE, 0);

    s_goals = gtk_list_store_new(GC_N, G_TYPE_STRING, G_TYPE_STRING, G_TYPE_STRING, G_TYPE_STRING, G_TYPE_STRING);
    e_list = gtk_tree_view_new_with_model(GTK_TREE_MODEL(s_goals));
    tr_tooltip(e_list, "Calorías para mantener, bajar o subir de peso. Elija el objetivo.");
    g_object_unref(s_goals);
    add_column("Objetivo", GC_NAME, 0, 1);
    add_column("kcal/día", GC_KCAL, 1, 0);
    add_column("Diferencia", GC_DIFF, 1, 0);
    add_column("Cambio por semana", GC_RATE, 1, 0);
    add_column("Nota", GC_NOTE, 0, 0);
    GtkWidget *frame = gtk_frame_new(NULL);
    gtk_container_add(GTK_CONTAINER(frame), e_list);
    gtk_box_pack_start(GTK_BOX(right), frame, FALSE, FALSE, 0);
    g_signal_connect(gtk_tree_view_get_selection(GTK_TREE_VIEW(e_list)), "changed", G_CALLBACK(on_goal), NULL);

    e_summary = gtk_label_new("");
    gtk_label_set_xalign(GTK_LABEL(e_summary), 0.0f);
    gtk_label_set_yalign(GTK_LABEL(e_summary), 0.0f);
    gtk_label_set_line_wrap(GTK_LABEL(e_summary), TRUE);
    gtk_label_set_selectable(GTK_LABEL(e_summary), TRUE);
    gtk_widget_set_vexpand(e_summary, TRUE);
    gtk_style_context_add_class(gtk_widget_get_style_context(e_summary), "accent-text");
    gtk_box_pack_start(GTK_BOX(right), e_summary, TRUE, TRUE, 0);

    GtkWidget *notes = label("Son estimaciones para adultos sanos: el gasto real puede diferir un 10 % o más. Revise su peso de 2 a 4 semanas y ajuste. No sustituye la indicación de un médico o nutricionista (embarazo, lactancia, diabetes, enfermedad renal...).",
                             NULL, "dim-label");
    gtk_label_set_line_wrap(GTK_LABEL(notes), TRUE);
    gtk_box_pack_start(GTK_BOX(right), notes, FALSE, FALSE, 0);

    GtkWidget *bar = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    e_inskcal = gtk_button_new();  tr_widget(e_inskcal, "Insertar &kcal");
    tr_tooltip(e_inskcal, "Escribe en la calculadora las calorías del objetivo elegido en la lista.");
    e_insprot = gtk_button_new();  tr_widget(e_insprot, "Insertar p&roteína (g)");
    tr_tooltip(e_insprot, "Escribe en la calculadora los gramos de proteína diarios (el valor medio del rango).");
    GtkWidget *nutri = gtk_button_new();
    tr_widget(nutri, "Calculadora &nutricional...");
    tr_tooltip(nutri, "Abre la calculadora nutricional, que muestra qué parte de la meta cubre el plato.");
    gtk_box_pack_start(GTK_BOX(bar), e_inskcal, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(bar), e_insprot, FALSE, FALSE, 0);
    gtk_box_pack_end(GTK_BOX(bar), nutri, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(right), bar, FALSE, FALSE, 0);
    g_signal_connect(e_inskcal, "clicked", G_CALLBACK(on_inskcal), NULL);
    g_signal_connect(e_insprot, "clicked", G_CALLBACK(on_insprot), NULL);
    g_signal_connect(nutri, "clicked", G_CALLBACK(on_nutri), NULL);
    building = 0;

    energy_relabel();
    gtk_widget_show_all(win);
    gtk_widget_grab_focus(e_age);
}
