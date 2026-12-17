/* nutricion.c — ventana de la calculadora nutricional (GTK 3).
 *
 * Arriba se busca un alimento (por nombre o por grupo) en la lista; abajo se escribe la
 * cantidad en gramos, onzas, libras o en una medida casera (1 taza, 1 huevo grande...) y se
 * ven sus calorías, proteína, grasa, carbohidratos y fibra. "Agregar al plato" suma la
 * porción a la lista inferior, que muestra el total de la comida. A su derecha, el gráfico del
 * "plato saludable" compara el plato con el modelo elegido (Minsa o Harvard y Canadá): la mitad
 * de verduras, un cuarto de proteínas y un cuarto de carbohidratos, con consejos.
 *
 * Los datos y los cálculos están en ../common/nutricion.c; aquí sólo está la ventana. */
#include "gui.h"
#include "nutricion.h"
#include "energia.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_MEASURES 24   /* medidas de un alimento: 4 de peso y sus porciones */

/* columnas de la lista de alimentos: textos que se ven, el índice del alimento y los valores
 * numéricos (ocultos) por los que se ordena al hacer clic en un encabezado */
enum { FC_NAME, FC_KCAL, FC_PROT, FC_FAT, FC_CARB, FC_FIBER, FC_INDEX,
       FC_KCAL_N, FC_PROT_N, FC_FAT_N, FC_CARB_N, FC_FIBER_N, FC_N };
/* columnas de la lista del plato (igual: textos, índice de la porción y valores para ordenar) */
enum { PC_NAME, PC_QTY, PC_GRAMS, PC_KCAL, PC_PROT, PC_FAT, PC_CARB, PC_FIBER, PC_INDEX,
       PC_GRAMS_N, PC_KCAL_N, PC_PROT_N, PC_FAT_N, PC_CARB_N, PC_FIBER_N, PC_N };

static GtkWidget *n_search, *n_group, *n_list, *n_qty, *n_unit, *n_grams, *n_result, *n_add;
static GtkWidget *n_plate, *n_total, *n_remove, *n_clear, *n_insert;
static GtkWidget *n_model, *n_chart;      /* plato saludable */
static int  plate_model = PLATE_MINSA;    /* modelo elegido */
static GtkListStore *s_foods, *s_plate;   /* datos de las dos listas */
static int  loaded;          /* 1 si las tablas se leyeron bien */
static int  cur_food = -1;   /* alimento elegido */
static NutMeasure measures[MAX_MEASURES];
static int  nmeasures;
static double cur_grams = -1;
static int  filling;         /* 1 mientras el programa llena listas (no reaccionar) */

/* número con d decimales */
static void fmt_num(char *buf, size_t n, double v, int d)
{
    snprintf(buf, n, "%.*f", d, v);
    if (strcmp(buf, "-0") == 0 || strcmp(buf, "-0.0") == 0) memmove(buf, buf + 1, strlen(buf));
}

/* agrega una columna de texto a una lista (right: números a la derecha); un clic en su
 * encabezado ordena por la columna sort_col del modelo */
static void add_column(GtkWidget *tree, const char *title, int col, int right, int expand, int sort_col)
{
    GtkCellRenderer *r = gtk_cell_renderer_text_new();
    if (right) g_object_set(r, "xalign", 1.0f, NULL);
    else g_object_set(r, "ellipsize", PANGO_ELLIPSIZE_END, NULL);
    GtkTreeViewColumn *c = gtk_tree_view_column_new_with_attributes("", r, "text", col, NULL);
    tr_column(c, title);
    gtk_tree_view_column_set_resizable(c, TRUE);
    gtk_tree_view_column_set_expand(c, expand);
    if (expand) gtk_tree_view_column_set_min_width(c, 150);
    if (right) gtk_tree_view_column_set_alignment(c, 1.0f);
    gtk_tree_view_column_set_sort_column_id(c, sort_col);
    gtk_tree_view_append_column(GTK_TREE_VIEW(tree), c);
}

/* ---------- plato saludable ---------- */

/* colores de las tres partes del plato */
static const unsigned PART_COLOR[3] = { 0x5DAE4B, 0xD9704F, 0xEBB943 };

/* mezcla de dos colores 0xRRGGBB (k = 0: a, 1: b) */
static unsigned mix(unsigned a, unsigned b, double k)
{
    unsigned r = 0;
    for (int s = 0; s <= 16; s += 8) {
        double ca = (a >> s) & 0xFF, cb = (b >> s) & 0xFF;
        r |= (unsigned)(ca + (cb - ca) * k + 0.5) << s;
    }
    return r;
}

/* texto con saltos de línea automáticos en el ancho w; devuelve su alto */
static double wrap_text(cairo_t *cr, const char *s, double x, double y, double w)
{
    PangoLayout *l = pango_cairo_create_layout(cr);
    PangoFontDescription *fd = pango_font_description_from_string("Sans");
    pango_font_description_set_absolute_size(fd, 12.5 * PANGO_SCALE);
    pango_layout_set_font_description(l, fd);
    pango_layout_set_width(l, (int)(w * PANGO_SCALE));
    pango_layout_set_wrap(l, PANGO_WRAP_WORD_CHAR);
    pango_layout_set_text(l, s, -1);
    int tw, th;
    pango_layout_get_pixel_size(l, &tw, &th);
    cairo_move_to(cr, x, y);
    pango_cairo_show_layout(cr, l);
    pango_font_description_free(fd);
    g_object_unref(l);
    return th;
}

/* sectores de un círculo (fracciones que suman 1), desde arriba en el sentido del reloj */
static void draw_pie(cairo_t *cr, double cx, double cy, double r, const double frac[3], const unsigned col[3])
{
    double a = -G_PI / 2;
    for (int k = 0; k < 3; k++) {
        if (frac[k] <= 0) continue;
        double b = a + 2 * G_PI * frac[k];
        cairo_move_to(cr, cx, cy);
        cairo_arc(cr, cx, cy, r, a, b);
        cairo_close_path(cr);
        nc_rgb(cr, col[k]);
        cairo_fill(cr);
        a = b;
    }
}

/* dibuja el gráfico: anillo de afuera = meta del modelo; círculo de adentro = el plato */
static gboolean on_chart_draw(GtkWidget *w, cairo_t *cr, gpointer ud)
{
    (void)ud;
    const Theme *t = g.th;
    double W = gtk_widget_get_allocated_width(w), H = gtk_widget_get_allocated_height(w);
    nc_rgb(cr, t->panel);
    cairo_paint(cr);
    nc_rgb(cr, t->border);
    cairo_set_line_width(cr, 1);
    cairo_rectangle(cr, 0.5, 0.5, W - 1, H - 1);
    cairo_stroke(cr);

    double pad = 10, R = (H - 2 * pad) / 2 > 62 ? 62 : (H - 2 * pad) / 2;
    if (R < 30) R = 30;
    double cx = pad + R, cy = pad + R;
    NutPlateCheck ck;
    int any = nut_plate_check(plate_model, &ck);
    double target[3] = { 0.5, 0.25, 0.25 }, frac[3];
    unsigned tint[3];
    for (int k = 0; k < 3; k++) tint[k] = mix(PART_COLOR[k], t->panel, 0.55);
    draw_pie(cr, cx, cy, R, target, tint);
    nc_rgb(cr, t->panel);
    cairo_arc(cr, cx, cy, R - 7, 0, 2 * G_PI);
    cairo_fill(cr);
    if (any) {
        for (int k = 0; k < 3; k++) frac[k] = ck.pct[k] / 100.0;
        draw_pie(cr, cx, cy, R - 9, frac, PART_COLOR);
    }

    /* textos: las tres partes a la derecha del círculo, lo demás debajo */
    double tx = cx + R + 12, y = pad;
    if (!any) {
        nc_rgb(cr, t->dim);
        wrap_text(cr, T("Agregue alimentos al plato para compararlo con el plato saludable: la mitad de verduras, un cuarto de proteínas y un cuarto de carbohidratos."),
                  tx, pad, W - tx - pad);
        return FALSE;
    }
    char advice[1600];
    nut_plate_advice(plate_model, &ck, advice, sizeof advice);
    char *line = advice;
    for (int k = 0; line && *line; k++) {
        char *nl = strchr(line, '\n');
        if (nl) *nl = 0;
        if (k < 3) {   /* parte del plato: cuadrito de color y su línea */
            nc_rgb(cr, PART_COLOR[k]);
            cairo_rectangle(cr, tx, y + 3, 12, 12);
            cairo_fill(cr);
            nc_rgb(cr, ck.status[k] == 0 ? t->text : t->accent);
            y += wrap_text(cr, line, tx + 18, y, W - tx - 18 - pad) + 6;
        } else {
            if (y < cy + R + 8) y = cy + R + 8;
            nc_rgb(cr, t->dim);
            y += wrap_text(cr, line, pad, y, W - 2 * pad) + 6;
        }
        line = nl ? nl + 1 : NULL;
    }
    return FALSE;
}

/* modelos en la lista (también al cambiar de idioma) */
static void fill_models(void)
{
    filling = 1;
    gtk_combo_box_text_remove_all(GTK_COMBO_BOX_TEXT(n_model));
    for (int k = 0; k < PLATE_NMODELS; k++) gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(n_model), T(nut_plate_model(k)));
    gtk_combo_box_set_active(GTK_COMBO_BOX(n_model), plate_model);
    filling = 0;
}

static void on_model(GtkComboBox *cb, gpointer ud)
{
    (void)ud;
    if (filling) return;
    int sel = gtk_combo_box_get_active(cb);
    if (sel >= 0 && sel < PLATE_NMODELS) plate_model = sel;
    gtk_widget_queue_draw(n_chart);
}

/* ---------- lista de alimentos ---------- */

/* grupo elegido (español), o "" para todos */
static const char *current_group(void)
{
    const char *id = gtk_combo_box_get_active_id(GTK_COMBO_BOX(n_group));
    const NutFood *f = id ? nut_food(atoi(id)) : NULL;
    return f ? f->group : "";
}

/* llena la lista de grupos: "Todos" y uno por grupo (id: un alimento del grupo) */
static void fill_groups(void)
{
    int sel = gtk_combo_box_get_active(GTK_COMBO_BOX(n_group));
    filling = 1;
    gtk_combo_box_text_remove_all(GTK_COMBO_BOX_TEXT(n_group));
    gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(n_group), "-1", T("Todos"));
    const char *groups[32];
    int ng = nut_groups(groups, 32);
    for (int k = 0; k < ng; k++) {
        int food = -1;
        for (int i = 0; i < nut_count() && food < 0; i++)
            if (strcmp(nut_food(i)->group, groups[k]) == 0) food = i;
        char id[16];
        snprintf(id, sizeof id, "%d", food);
        gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(n_group), id, nut_tr(groups[k]));
    }
    gtk_combo_box_set_active(GTK_COMBO_BOX(n_group), sel >= 0 && sel <= ng ? sel : 0);
    filling = 0;
}

static void on_food_selected(GtkTreeSelection *sel, gpointer ud);

/* llena la lista de alimentos según la búsqueda y el grupo; conserva el elegido si sigue */
static void fill_foods(void)
{
    const char *filter = gtk_entry_get_text(GTK_ENTRY(n_search));
    const char *group = current_group();
    GtkTreeSelection *sel = gtk_tree_view_get_selection(GTK_TREE_VIEW(n_list));
    filling = 1;
    gtk_list_store_clear(s_foods);
    GtkTreeIter it = { 0 }, keep = { 0 }, first = { 0 };
    int have_keep = 0, rows = 0;
    for (int i = 0; i < nut_count(); i++) {
        if (!nut_match(i, group, filter)) continue;
        const NutFood *f = nut_food(i);
        char k[32], p[32], fa[32], c[32], fi[32];
        fmt_num(k, sizeof k, f->v[NUT_KCAL], 0);
        fmt_num(p, sizeof p, f->v[NUT_PROT], 1);
        fmt_num(fa, sizeof fa, f->v[NUT_FAT], 1);
        fmt_num(c, sizeof c, f->v[NUT_CARB], 1);
        fmt_num(fi, sizeof fi, f->v[NUT_FIBER], 1);
        gtk_list_store_insert_with_values(s_foods, &it, -1, FC_NAME, nut_tr(f->name), FC_KCAL, k, FC_PROT, p,
                                          FC_FAT, fa, FC_CARB, c, FC_FIBER, fi, FC_INDEX, i,
                                          FC_KCAL_N, f->v[NUT_KCAL], FC_PROT_N, f->v[NUT_PROT],
                                          FC_FAT_N, f->v[NUT_FAT], FC_CARB_N, f->v[NUT_CARB],
                                          FC_FIBER_N, f->v[NUT_FIBER], -1);
        if (rows == 0) first = it;
        if (i == cur_food) { keep = it; have_keep = 1; }
        rows++;
    }
    filling = 0;
    if (rows == 0) {
        cur_food = -1;
        nmeasures = 0;
        gtk_combo_box_text_remove_all(GTK_COMBO_BOX_TEXT(n_unit));
        return;
    }
    GtkTreeIter *pick = have_keep ? &keep : &first;
    gtk_tree_selection_select_iter(sel, pick);   /* avisa a on_food_selected */
    GtkTreePath *path = gtk_tree_model_get_path(GTK_TREE_MODEL(s_foods), pick);
    gtk_tree_view_scroll_to_cell(GTK_TREE_VIEW(n_list), path, NULL, FALSE, 0, 0);
    gtk_tree_path_free(path);
}

/* ---------- cantidad y resultado ---------- */

/* muestra un texto en la línea de resultado (color de acento) */
static void set_result(const char *s)
{
    gtk_label_set_text(GTK_LABEL(n_result), s);
}

/* llena las medidas del alimento elegido, conservando la medida anterior si existe */
static void fill_measures(void)
{
    char old[96] = "";
    int sel = gtk_combo_box_get_active(GTK_COMBO_BOX(n_unit));
    if (sel >= 0 && sel < nmeasures) snprintf(old, sizeof old, "%s", measures[sel].label);
    filling = 1;
    gtk_combo_box_text_remove_all(GTK_COMBO_BOX_TEXT(n_unit));
    nmeasures = cur_food >= 0 ? nut_measures(cur_food, measures, MAX_MEASURES) : 0;
    int pick = 0;
    for (int i = 0; i < nmeasures; i++) {
        gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(n_unit), nut_tr(measures[i].label));
        if (old[0] && strcmp(old, measures[i].label) == 0) pick = i;
    }
    if (nmeasures > 0) gtk_combo_box_set_active(GTK_COMBO_BOX(n_unit), pick);
    filling = 0;
}

/* calcula los valores de la cantidad escrita y los muestra en esta ventana */
static void compute_portion(void)
{
    cur_grams = -1;
    gtk_widget_set_sensitive(n_add, FALSE);
    const NutFood *f = nut_food(cur_food);
    int m = gtk_combo_box_get_active(GTK_COMBO_BOX(n_unit));
    double qty;
    int ok = nut_parse_qty(gtk_entry_get_text(GTK_ENTRY(n_qty)), &qty);
    if (!f || m < 0 || m >= nmeasures) {
        gtk_label_set_text(GTK_LABEL(n_grams), "");
        if (loaded) set_result(T("Elija un alimento de la lista."));
        return;
    }
    if (!ok) {
        gtk_label_set_text(GTK_LABEL(n_grams), "");
        set_result(T("Escriba un número."));
        return;
    }
    cur_grams = qty * measures[m].grams;
    double v[NUT_NV], pct[3];
    nut_compute(cur_food, cur_grams, v);
    char line[512], g1[32];
    fmt_num(g1, sizeof g1, cur_grams, cur_grams == (long long)cur_grams ? 0 : 1);
    snprintf(line, sizeof line, "= %s g", g1);
    gtk_label_set_text(GTK_LABEL(n_grams), line);

    char k[32], p[32], fa[32], c[32], fi[32];
    fmt_num(k, sizeof k, v[NUT_KCAL], 0);
    fmt_num(p, sizeof p, v[NUT_PROT], 1);
    fmt_num(fa, sizeof fa, v[NUT_FAT], 1);
    fmt_num(c, sizeof c, v[NUT_CARB], 1);
    fmt_num(fi, sizeof fi, v[NUT_FIBER], 1);
    int n = snprintf(line, sizeof line, T("%s kcal · Proteína %s g · Grasa %s g · Carbohidratos %s g · Fibra %s g"),
                     k, p, fa, c, fi);
    if (nut_energy_split(v, pct) && n > 0 && (size_t)n < sizeof line)
        snprintf(line + n, sizeof line - (size_t)n, T("\nCalorías de: proteína %.0f %% · grasa %.0f %% · carbohidratos %.0f %%"),
                 pct[0], pct[1], pct[2]);
    set_result(line);
    gtk_widget_set_sensitive(n_add, cur_grams > 0);
}

/* vuelve a calcular la porción, aquí y en la ventana de vitaminas y minerales */
static void recompute(void)
{
    compute_portion();
    micro_update(cur_food, cur_grams);
}

/* cambió el alimento elegido en la lista */
static void on_food_selected(GtkTreeSelection *sel, gpointer ud)
{
    (void)ud;
    if (filling) return;
    GtkTreeModel *m;
    GtkTreeIter it;
    if (!gtk_tree_selection_get_selected(sel, &m, &it)) return;
    int idx;
    gtk_tree_model_get(m, &it, FC_INDEX, &idx, -1);
    if (idx == cur_food && nmeasures > 0) return;
    cur_food = idx;
    fill_measures();
    recompute();
}

/* ---------- plato ---------- */

/* muestra las porciones del plato y el total */
static void fill_plate(void)
{
    gtk_list_store_clear(s_plate);
    for (int i = 0; i < nut_plate_count(); i++) {
        const NutItem *it = nut_plate_item(i);
        char q[32], qty[160], gr[32], k[32], p[32], fa[32], c[32], fi[32];
        fmt_num(q, sizeof q, it->qty, it->qty == (long long)it->qty ? 0 : 2);
        snprintf(qty, sizeof qty, "%s × %s", q, nut_tr(it->measure));
        fmt_num(gr, sizeof gr, it->grams, 0);
        fmt_num(k, sizeof k, it->v[NUT_KCAL], 0);
        fmt_num(p, sizeof p, it->v[NUT_PROT], 1);
        fmt_num(fa, sizeof fa, it->v[NUT_FAT], 1);
        fmt_num(c, sizeof c, it->v[NUT_CARB], 1);
        fmt_num(fi, sizeof fi, it->v[NUT_FIBER], 1);
        gtk_list_store_insert_with_values(s_plate, NULL, -1, PC_NAME, nut_tr(it->food), PC_QTY, qty, PC_GRAMS, gr,
                                          PC_KCAL, k, PC_PROT, p, PC_FAT, fa, PC_CARB, c, PC_FIBER, fi,
                                          PC_INDEX, i, PC_GRAMS_N, it->grams, PC_KCAL_N, it->v[NUT_KCAL],
                                          PC_PROT_N, it->v[NUT_PROT], PC_FAT_N, it->v[NUT_FAT],
                                          PC_CARB_N, it->v[NUT_CARB], PC_FIBER_N, it->v[NUT_FIBER], -1);
    }
    double t[NUT_NV], pct[3];
    nut_plate_total(t);
    char line[512], k[32], p[32], fa[32], c[32], fi[32];
    fmt_num(k, sizeof k, t[NUT_KCAL], 0);
    fmt_num(p, sizeof p, t[NUT_PROT], 1);
    fmt_num(fa, sizeof fa, t[NUT_FAT], 1);
    fmt_num(c, sizeof c, t[NUT_CARB], 1);
    fmt_num(fi, sizeof fi, t[NUT_FIBER], 1);
    int n = snprintf(line, sizeof line, T("Total: %s kcal · Proteína %s g · Grasa %s g · Carbohidratos %s g · Fibra %s g"),
                     k, p, fa, c, fi);
    if (nut_energy_split(t, pct) && n > 0 && (size_t)n < sizeof line)
        n += snprintf(line + n, sizeof line - (size_t)n, T("\nCalorías de: proteína %.0f %% · grasa %.0f %% · carbohidratos %.0f %%"),
                      pct[0], pct[1], pct[2]);
    double goal_kcal, goal_prot;   /* meta diaria de la ventana Calorías y proteína */
    if (en_get_targets(&goal_kcal, &goal_prot) && n > 0 && (size_t)n < sizeof line)
        snprintf(line + n, sizeof line - (size_t)n, T("\nEste plato cubre el %.0f %% de su meta de %.0f kcal y el %.0f %% de sus %.0f g de proteína."),
                 100 * t[NUT_KCAL] / goal_kcal, goal_kcal, goal_prot > 0 ? 100 * t[NUT_PROT] / goal_prot : 0, goal_prot);
    gtk_label_set_text(GTK_LABEL(n_total),
                       nut_plate_count() ? line : T("El plato está vacío: elija un alimento y pulse Agregar al plato."));
    gtk_widget_set_sensitive(n_remove, nut_plate_count() > 0);
    gtk_widget_set_sensitive(n_clear, nut_plate_count() > 0);
    gtk_widget_set_sensitive(n_insert, nut_plate_count() > 0);
    if (n_chart) gtk_widget_queue_draw(n_chart);
    micro_update(cur_food, cur_grams);
}

/* agrega la porción calculada al plato */
static void add_to_plate(void)
{
    int m = gtk_combo_box_get_active(GTK_COMBO_BOX(n_unit));
    if (cur_food < 0 || cur_grams <= 0 || m < 0 || m >= nmeasures) return;
    double qty = 0;
    nut_parse_qty(gtk_entry_get_text(GTK_ENTRY(n_qty)), &qty);
    nut_plate_add(cur_food, qty, measures[m].label, cur_grams);
    fill_plate();
    /* busca la fila de la porción nueva (con la lista ordenada puede no ser la última) */
    GtkTreeModel *pm = GTK_TREE_MODEL(s_plate);
    GtkTreeIter it;
    for (gboolean ok = gtk_tree_model_get_iter_first(pm, &it); ok; ok = gtk_tree_model_iter_next(pm, &it)) {
        int idx;
        gtk_tree_model_get(pm, &it, PC_INDEX, &idx, -1);
        if (idx != nut_plate_count() - 1) continue;
        GtkTreePath *path = gtk_tree_model_get_path(pm, &it);
        gtk_tree_view_scroll_to_cell(GTK_TREE_VIEW(n_plate), path, NULL, FALSE, 0, 0);
        gtk_tree_path_free(path);
        break;
    }
}

/* porción elegida en el plato (su índice, aunque la lista esté ordenada), o -1 */
static int plate_selected(void)
{
    GtkTreeModel *m;
    GtkTreeIter it;
    if (!gtk_tree_selection_get_selected(gtk_tree_view_get_selection(GTK_TREE_VIEW(n_plate)), &m, &it)) return -1;
    int i;
    gtk_tree_model_get(m, &it, PC_INDEX, &i, -1);
    return i;
}

/* ---------- señales ---------- */

static void on_search(GtkWidget *w, gpointer ud) { (void)w; (void)ud; if (!filling) fill_foods(); recompute(); }
static void on_qty(GtkWidget *w, gpointer ud) { (void)w; (void)ud; recompute(); }
static void on_add(GtkWidget *w, gpointer ud) { (void)w; (void)ud; add_to_plate(); }

/* Enter en la búsqueda: pasa a la cantidad */
static void on_search_activate(GtkEntry *e, gpointer ud)
{
    (void)e; (void)ud;
    gtk_widget_grab_focus(n_qty);
}

/* doble clic (o Enter) en un alimento: lo agrega al plato */
static void on_food_activated(GtkTreeView *tv, GtkTreePath *p, GtkTreeViewColumn *c, gpointer ud)
{
    (void)tv; (void)p; (void)c; (void)ud;
    add_to_plate();
}

/* otra medida: con una medida casera la cantidad típica es 1; con gramos, 100 */
static void on_unit(GtkComboBox *cb, gpointer ud)
{
    (void)ud;
    if (filling) return;
    int sel = gtk_combo_box_get_active(cb);
    if (sel >= 4) gtk_entry_set_text(GTK_ENTRY(n_qty), "1");
    else if (sel == 0) gtk_entry_set_text(GTK_ENTRY(n_qty), "100");
    recompute();
}

/* botón Quitar: la porción elegida (o la última) */
static void on_remove(GtkWidget *w, gpointer ud)
{
    (void)w; (void)ud;
    int sel = plate_selected();
    if (sel < 0) sel = nut_plate_count() - 1;
    nut_plate_remove(sel);
    fill_plate();
}

static void on_micro(GtkWidget *w, gpointer ud) { (void)w; (void)ud; micro_show(); }
static void on_energy(GtkWidget *w, gpointer ud) { (void)w; (void)ud; energy_show(); }

static void on_clear(GtkWidget *w, gpointer ud) { (void)w; (void)ud; nut_plate_clear(); fill_plate(); }

/* botón Insertar: el total de calorías va a la línea de entrada de la calculadora */
static void on_insert(GtkWidget *w, gpointer ud)
{
    (void)w; (void)ud;
    double t[NUT_NV];
    nut_plate_total(t);
    char buf[64];
    snprintf(buf, sizeof buf, "%.10g", t[NUT_KCAL]);
    app_insert(buf);
}

/* Editar alimentos: abre la tabla foods en la ventana Tablas */
static void on_edit_table(GtkWidget *w, gpointer ud)
{
    (void)w; (void)ud;
    tables_show_named("foods");
}

/* Esc cierra la ventana; Supr en el plato quita la porción elegida */
static gboolean on_key(GtkWidget *w, GdkEventKey *ev, gpointer ud)
{
    (void)ud;
    if (ev->keyval == GDK_KEY_Escape) { gtk_widget_destroy(w); return TRUE; }
    if (ev->keyval == GDK_KEY_Delete && gtk_widget_has_focus(n_plate)) { on_remove(NULL, NULL); return TRUE; }
    return FALSE;
}

/* lee las tablas y llena todo; un error queda en la línea de resultado */
static void load_all(void)
{
    char err[512] = "";
    loaded = nut_load(g.calc, err, sizeof err);
    cur_food = -1;
    nmeasures = 0;
    fill_groups();
    fill_foods();
    if (!loaded) set_result(err);
    else recompute();
}

/* al volver a la ventana: si la tabla no se pudo leer, se intenta de nuevo */
static gboolean on_focus_in(GtkWidget *w, GdkEvent *ev, gpointer ud)
{
    (void)w; (void)ev; (void)ud;
    if (!loaded) load_all();
    return FALSE;
}

static void on_destroy(GtkWidget *w, gpointer ud)
{
    (void)w; (void)ud;
    g.nutrition = NULL;
    n_chart = NULL;
    nut_free();   /* el plato se conserva hasta cerrar la calculadora */
    loaded = 0;
}

/* ---------- ventana ---------- */

/* la ventana Calorías y proteína cambió la meta diaria: se actualiza el total */
void nutrition_targets_changed(void)
{
    if (g.nutrition && loaded) fill_plate();
}

void nutrition_relabel(void)
{
    if (!g.nutrition || !loaded) return;
    fill_groups();
    fill_foods();
    fill_measures();
    fill_models();
    fill_plate();
    recompute();
}

/* etiqueta traducible con letra de acceso que lleva al control target */
static GtkWidget *mnemonic_label(const char *text, GtkWidget *target)
{
    GtkWidget *l = gtk_label_new(NULL);
    tr_widget(l, text);
    gtk_label_set_xalign(GTK_LABEL(l), 0.0f);
    if (target) gtk_label_set_mnemonic_widget(GTK_LABEL(l), target);
    return l;
}

/* lista con barras de desplazamiento */
static GtkWidget *scrolled(GtkWidget *tree, int min_h)
{
    GtkWidget *sw = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(sw), GTK_POLICY_AUTOMATIC, GTK_POLICY_AUTOMATIC);
    gtk_scrolled_window_set_shadow_type(GTK_SCROLLED_WINDOW(sw), GTK_SHADOW_IN);
    gtk_scrolled_window_set_min_content_height(GTK_SCROLLED_WINDOW(sw), min_h);
    gtk_widget_set_vexpand(sw, TRUE);
    gtk_container_add(GTK_CONTAINER(sw), tree);
    return sw;
}

/* etiqueta de resultado: color de acento, se puede seleccionar y copiar */
static GtkWidget *result_label(void)
{
    GtkWidget *l = gtk_label_new("");
    gtk_label_set_xalign(GTK_LABEL(l), 0.0f);
    gtk_label_set_selectable(GTK_LABEL(l), TRUE);
    gtk_label_set_line_wrap(GTK_LABEL(l), TRUE);
    gtk_style_context_add_class(gtk_widget_get_style_context(l), "accent-text");
    return l;
}

void nutrition_show(void)
{
    if (g.nutrition) {
        gtk_window_present(GTK_WINDOW(g.nutrition));
        return;
    }
    GtkWidget *win = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    g.nutrition = win;
    tr_widget(win, "Calculadora nutricional — AmazingCalc");
    gtk_window_set_default_size(GTK_WINDOW(win), 940, 760);
    gtk_window_set_transient_for(GTK_WINDOW(win), GTK_WINDOW(g.main));
    gtk_window_set_destroy_with_parent(GTK_WINDOW(win), TRUE);
    gtk_window_set_type_hint(GTK_WINDOW(win), GDK_WINDOW_TYPE_HINT_NORMAL);
    g_signal_connect(win, "destroy", G_CALLBACK(on_destroy), NULL);
    g_signal_connect(win, "key-press-event", G_CALLBACK(on_key), NULL);
    g_signal_connect(win, "focus-in-event", G_CALLBACK(on_focus_in), NULL);

    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    gtk_container_set_border_width(GTK_CONTAINER(box), 12);
    gtk_container_add(GTK_CONTAINER(win), box);

    /* búsqueda y grupo */
    GtkWidget *top = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    n_search = gtk_search_entry_new();
    tr_tooltip(n_search, "Busca el alimento mientras escribe, sin tildes ni mayúsculas, en español o en inglés.");
    gtk_widget_set_hexpand(n_search, TRUE);
    n_group = gtk_combo_box_text_new();
    tr_tooltip(n_group, "Muestra sólo los alimentos de un grupo.");
    gtk_box_pack_start(GTK_BOX(top), mnemonic_label("&Buscar:", n_search), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(top), n_search, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(top), mnemonic_label("&Grupo:", n_group), FALSE, FALSE, 4);
    gtk_box_pack_start(GTK_BOX(top), n_group, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(box), top, FALSE, FALSE, 0);

    /* alimentos */
    s_foods = gtk_list_store_new(FC_N, G_TYPE_STRING, G_TYPE_STRING, G_TYPE_STRING, G_TYPE_STRING, G_TYPE_STRING,
                                 G_TYPE_STRING, G_TYPE_INT, G_TYPE_DOUBLE, G_TYPE_DOUBLE, G_TYPE_DOUBLE,
                                 G_TYPE_DOUBLE, G_TYPE_DOUBLE);
    n_list = gtk_tree_view_new_with_model(GTK_TREE_MODEL(s_foods));
    tr_tooltip(n_list, "Alimentos con sus valores por 100 g. Clic en un título ordena por esa columna.");
    g_object_unref(s_foods);
    add_column(n_list, "Alimento", FC_NAME, 0, 1, FC_NAME);
    add_column(n_list, "kcal/100 g", FC_KCAL, 1, 0, FC_KCAL_N);
    add_column(n_list, "Proteína", FC_PROT, 1, 0, FC_PROT_N);
    add_column(n_list, "Grasa", FC_FAT, 1, 0, FC_FAT_N);
    add_column(n_list, "Carbohidratos", FC_CARB, 1, 0, FC_CARB_N);
    add_column(n_list, "Fibra", FC_FIBER, 1, 0, FC_FIBER_N);
    gtk_box_pack_start(GTK_BOX(box), scrolled(n_list, 180), TRUE, TRUE, 0);

    /* cantidad, medida y gramos */
    GtkWidget *qrow = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    n_qty = gtk_entry_new();
    tr_tooltip(n_qty, "Cantidad del alimento elegido.");
    gtk_entry_set_text(GTK_ENTRY(n_qty), "100");
    gtk_entry_set_width_chars(GTK_ENTRY(n_qty), 7);
    gtk_entry_set_alignment(GTK_ENTRY(n_qty), 1.0f);
    n_unit = gtk_combo_box_text_new();
    tr_tooltip(n_unit, "Unidad de la cantidad: g, kg, oz, lb o una medida casera del alimento.");
    n_grams = gtk_label_new("");
    gtk_style_context_add_class(gtk_widget_get_style_context(n_grams), "accent-text");
    gtk_box_pack_start(GTK_BOX(qrow), mnemonic_label("&Cantidad:", n_qty), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(qrow), n_qty, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(qrow), n_unit, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(qrow), n_grams, FALSE, FALSE, 4);
    gtk_box_pack_start(GTK_BOX(box), qrow, FALSE, FALSE, 0);

    n_result = result_label();
    gtk_box_pack_start(GTK_BOX(box), n_result, FALSE, FALSE, 0);

    GtkWidget *arow = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    n_add = gtk_button_new();
    tr_tooltip(n_add, "Suma esta porción al plato.");
    tr_widget(n_add, "&Agregar al plato");
    gtk_style_context_add_class(gtk_widget_get_style_context(n_add), "suggested-action");
    gtk_box_pack_start(GTK_BOX(arow), n_add, FALSE, FALSE, 0);
    GtkWidget *micro = gtk_button_new();
    tr_widget(micro, "Vitaminas y &minerales...");
    tr_tooltip(micro, "Minerales y vitaminas de la porción y del plato, con el % del valor diario.");
    gtk_box_pack_start(GTK_BOX(arow), micro, FALSE, FALSE, 0);
    g_signal_connect(micro, "clicked", G_CALLBACK(on_micro), NULL);
    gtk_box_pack_start(GTK_BOX(box), arow, FALSE, FALSE, 0);

    /* plato a la izquierda; a la derecha, el modelo y el gráfico del plato saludable */
    GtkWidget *prow = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    GtkWidget *pleft = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
    GtkWidget *pright = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
    gtk_box_pack_start(GTK_BOX(prow), pleft, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(prow), pright, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(box), prow, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(pleft), mnemonic_label("Plato (suma de las porciones agregadas):", NULL), FALSE, FALSE, 4);
    GtkWidget *mrow = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    n_model = gtk_combo_box_text_new();
    tr_tooltip(n_model, "Modelo del plato saludable con que se compara la comida.");
    gtk_box_pack_start(GTK_BOX(mrow), mnemonic_label("Plato saludable:", n_model), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(mrow), n_model, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(pright), mrow, FALSE, FALSE, 0);
    n_chart = gtk_drawing_area_new();
    tr_tooltip(n_chart, "Plato saludable: compara la comida con el método del plato y dice cuánto agregar o quitar.");
    gtk_widget_set_size_request(n_chart, 390, 220);
    gtk_widget_set_vexpand(n_chart, TRUE);
    gtk_box_pack_start(GTK_BOX(pright), n_chart, TRUE, TRUE, 0);
    g_signal_connect(n_chart, "draw", G_CALLBACK(on_chart_draw), NULL);
    g_signal_connect(n_model, "changed", G_CALLBACK(on_model), NULL);
    s_plate = gtk_list_store_new(PC_N, G_TYPE_STRING, G_TYPE_STRING, G_TYPE_STRING, G_TYPE_STRING,
                                 G_TYPE_STRING, G_TYPE_STRING, G_TYPE_STRING, G_TYPE_STRING, G_TYPE_INT,
                                 G_TYPE_DOUBLE, G_TYPE_DOUBLE, G_TYPE_DOUBLE, G_TYPE_DOUBLE, G_TYPE_DOUBLE,
                                 G_TYPE_DOUBLE);
    n_plate = gtk_tree_view_new_with_model(GTK_TREE_MODEL(s_plate));
    tr_tooltip(n_plate, "Porciones del plato.");
    g_object_unref(s_plate);
    add_column(n_plate, "Alimento", PC_NAME, 0, 1, PC_NAME);
    add_column(n_plate, "Cantidad", PC_QTY, 0, 0, PC_QTY);
    add_column(n_plate, "g", PC_GRAMS, 1, 0, PC_GRAMS_N);
    add_column(n_plate, "kcal", PC_KCAL, 1, 0, PC_KCAL_N);
    add_column(n_plate, "Proteína", PC_PROT, 1, 0, PC_PROT_N);
    add_column(n_plate, "Grasa", PC_FAT, 1, 0, PC_FAT_N);
    add_column(n_plate, "Carbohidratos", PC_CARB, 1, 0, PC_CARB_N);
    add_column(n_plate, "Fibra", PC_FIBER, 1, 0, PC_FIBER_N);
    gtk_box_pack_start(GTK_BOX(pleft), scrolled(n_plate, 120), TRUE, TRUE, 0);

    n_total = result_label();
    gtk_box_pack_start(GTK_BOX(pleft), n_total, FALSE, FALSE, 0);

    GtkWidget *bar = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    n_remove = gtk_button_new();  tr_widget(n_remove, "&Quitar");
    tr_tooltip(n_remove, "Quita del plato la porción elegida.");
    n_clear = gtk_button_new();   tr_widget(n_clear, "&Vaciar");
    tr_tooltip(n_clear, "Quita todas las porciones del plato.");
    n_insert = gtk_button_new();  tr_widget(n_insert, "&Insertar total de kcal");
    tr_tooltip(n_insert, "Escribe las calorías totales del plato en la calculadora.");
    GtkWidget *edit = gtk_button_new();
    tr_widget(edit, "&Editar alimentos...");
    tr_tooltip(edit, "Abre la tabla de alimentos para agregar o corregir alimentos.");
    gtk_box_pack_start(GTK_BOX(bar), n_remove, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(bar), n_clear, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(bar), n_insert, FALSE, FALSE, 0);
    gtk_box_pack_end(GTK_BOX(bar), edit, FALSE, FALSE, 0);
    GtkWidget *energy = gtk_button_new();
    tr_widget(energy, "Calorías y p&roteína...");
    tr_tooltip(energy, "Calcula las calorías y la proteína diarias que necesita.");
    gtk_box_pack_end(GTK_BOX(bar), energy, FALSE, FALSE, 0);
    g_signal_connect(energy, "clicked", G_CALLBACK(on_energy), NULL);
    gtk_box_pack_start(GTK_BOX(box), bar, FALSE, FALSE, 0);

    g_signal_connect(n_search, "search-changed", G_CALLBACK(on_search), NULL);
    g_signal_connect(n_search, "activate", G_CALLBACK(on_search_activate), NULL);
    g_signal_connect(n_group, "changed", G_CALLBACK(on_search), NULL);
    g_signal_connect(gtk_tree_view_get_selection(GTK_TREE_VIEW(n_list)), "changed", G_CALLBACK(on_food_selected), NULL);
    g_signal_connect(n_list, "row-activated", G_CALLBACK(on_food_activated), NULL);
    g_signal_connect(n_qty, "changed", G_CALLBACK(on_qty), NULL);
    g_signal_connect(n_qty, "activate", G_CALLBACK(on_add), NULL);   /* Enter en la cantidad: agrega */
    g_signal_connect(n_unit, "changed", G_CALLBACK(on_unit), NULL);
    g_signal_connect(n_add, "clicked", G_CALLBACK(on_add), NULL);
    g_signal_connect(n_remove, "clicked", G_CALLBACK(on_remove), NULL);
    g_signal_connect(n_clear, "clicked", G_CALLBACK(on_clear), NULL);
    g_signal_connect(n_insert, "clicked", G_CALLBACK(on_insert), NULL);
    g_signal_connect(edit, "clicked", G_CALLBACK(on_edit_table), NULL);

    load_all();
    fill_models();
    fill_plate();
    gtk_widget_show_all(win);
    gtk_widget_grab_focus(n_search);
}

/* las tablas de alimentos cambiaron (se editaron en el visor de tablas): se vuelven a leer */
void nutrition_data_changed(void)
{
    if (g.nutrition && n_list) load_all();
}