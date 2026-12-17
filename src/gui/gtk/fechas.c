/* fechas.c — calculadora de fechas (GTK).
 *
 * Dos fechas (Desde y Hasta), cada una con día, mes y año, y la diferencia entre ellas en años,
 * meses, semanas y días, más el total de días. Abajo, sumar o restar días, semanas, meses o años
 * a la fecha Desde. El cálculo está en el motor (calc_date_*) y los textos en
 * ../common/calendario.c, compartidos con la versión de Windows. */
#include "gui.h"

#include <stdio.h>
#include <string.h>

#include "calendario.h"

typedef struct { int y, m, d; } Date;

static GtkWidget *d_day[2], *d_month[2], *d_year[2], *d_weekday[2];
static GtkWidget *d_include, *d_diff, *d_total, *d_extra, *d_insert;
static GtkWidget *d_add_n, *d_add_unit, *d_add_result, *d_add_use;
static Date dt[2];
static int  include_end, add_n = 30, add_unit, have_dates, building;
static long total_days;
static Date added;
static int  added_ok;

static void put_date(int i)
{
    building = 1;
    gtk_combo_box_set_active(GTK_COMBO_BOX(d_month[i]), dt[i].m - 1);
    gtk_spin_button_set_value(GTK_SPIN_BUTTON(d_year[i]), dt[i].y);
    gtk_spin_button_set_range(GTK_SPIN_BUTTON(d_day[i]), 1, calc_date_month_days(dt[i].y, dt[i].m));
    gtk_spin_button_set_value(GTK_SPIN_BUTTON(d_day[i]), dt[i].d);
    building = 0;
}

static Date read_date(int i)
{
    Date r;
    r.d = gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(d_day[i]));
    r.m = gtk_combo_box_get_active(GTK_COMBO_BOX(d_month[i])) + 1;
    r.y = gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(d_year[i]));
    return r;
}

static void recalc(void)
{
    if (!g.dates || building) return;
    char a[300], b[200], e[200];
    for (int i = 0; i < 2; i++) {
        Date r = read_date(i);
        if (r.m < 1) r.m = 1;
        int last = calc_date_month_days(r.y, r.m);   /* el día máximo depende del mes y del año */
        building = 1;
        gtk_spin_button_set_range(GTK_SPIN_BUTTON(d_day[i]), 1, last);
        building = 0;
        if (r.d > last) r.d = last;
        dt[i] = r;
        cal_long_date(r.y, r.m, r.d, 1, a, sizeof a);
        gtk_label_set_text(GTK_LABEL(d_weekday[i]), a);
    }
    CalcDateDiff r;
    cal_diff(dt[0].y, dt[0].m, dt[0].d, dt[1].y, dt[1].m, dt[1].d, include_end, &r);
    cal_diff_text(&r, a, sizeof a);
    if (r.sign < 0 && r.total) {
        size_t n = strlen(a);
        snprintf(a + n, sizeof a - n, " %s", T("(atrás)"));
    }
    gtk_label_set_text(GTK_LABEL(d_diff), a);
    cal_total_text(&r, b, sizeof b, e, sizeof e);
    snprintf(a, sizeof a, T("Total: %s"), b);
    gtk_label_set_text(GTK_LABEL(d_total), a);
    gtk_label_set_text(GTK_LABEL(d_extra), e);
    total_days = r.sign * r.total;

    add_n = gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(d_add_n));
    add_unit = gtk_combo_box_get_active(GTK_COMBO_BOX(d_add_unit));
    if (add_unit < 0) add_unit = 0;
    added_ok = calc_date_add(dt[0].y, dt[0].m, dt[0].d, add_n, (CalcDateUnit)add_unit, &added.y, &added.m, &added.d);
    if (added_ok) {
        cal_long_date(added.y, added.m, added.d, 1, b, sizeof b);
        snprintf(a, sizeof a, "= %s", b);
        gtk_label_set_text(GTK_LABEL(d_add_result), a);
    } else {
        gtk_label_set_text(GTK_LABEL(d_add_result), T("= fuera del calendario (años 1 a 9999)"));
    }
    gtk_widget_set_sensitive(d_add_use, added_ok);
    have_dates = 1;
}

static void on_changed(GtkWidget *w, gpointer ud) { (void)w; (void)ud; recalc(); }

static void on_today(GtkWidget *w, gpointer ud)
{
    (void)w;
    int i = GPOINTER_TO_INT(ud);
    calc_date_today(&dt[i].y, &dt[i].m, &dt[i].d);
    put_date(i);
    recalc();
}

static void on_swap(GtkWidget *w, gpointer ud)
{
    (void)w; (void)ud;
    Date a = dt[0];
    dt[0] = dt[1];
    dt[1] = a;
    put_date(0);
    put_date(1);
    recalc();
}

static void on_include(GtkToggleButton *t, gpointer ud)
{
    (void)ud;
    include_end = gtk_toggle_button_get_active(t);
    recalc();
}

static void on_insert(GtkWidget *w, gpointer ud)
{
    (void)w; (void)ud;
    char t[32];
    snprintf(t, sizeof t, "%ld", total_days);
    app_insert(t);
}

static void on_use(GtkWidget *w, gpointer ud)
{
    (void)w; (void)ud;
    if (!added_ok) return;
    dt[1] = added;
    put_date(1);
    recalc();
}

static gboolean on_key(GtkWidget *w, GdkEventKey *ev, gpointer ud)
{
    (void)ud;
    if (ev->keyval == GDK_KEY_Escape) { gtk_widget_destroy(w); return TRUE; }
    return FALSE;
}

static void on_destroy(GtkWidget *w, gpointer ud) { (void)w; (void)ud; g.dates = NULL; }

static void fill_combos(void)
{
    building = 1;
    for (int i = 0; i < 2; i++) {
        gtk_combo_box_text_remove_all(GTK_COMBO_BOX_TEXT(d_month[i]));
        for (int m = 1; m <= 12; m++) gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(d_month[i]), cal_month_name(m));
        gtk_combo_box_set_active(GTK_COMBO_BOX(d_month[i]), dt[i].m - 1);
    }
    static const char *const UNITS[] = { "días", "semanas", "meses", "años" };
    gtk_combo_box_text_remove_all(GTK_COMBO_BOX_TEXT(d_add_unit));
    for (int u = 0; u < 4; u++) gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(d_add_unit), T(UNITS[u]));
    gtk_combo_box_set_active(GTK_COMBO_BOX(d_add_unit), add_unit);
    building = 0;
}

void dates_relabel(void)
{
    if (!g.dates) return;
    fill_combos();
    recalc();
}

static GtkWidget *label(const char *text, GtkWidget *target, const char *cls)
{
    GtkWidget *l = gtk_label_new(NULL);
    if (text) tr_widget(l, text);
    gtk_label_set_xalign(GTK_LABEL(l), 0.0f);
    if (target) gtk_label_set_mnemonic_widget(GTK_LABEL(l), target);
    if (cls) gtk_style_context_add_class(gtk_widget_get_style_context(l), cls);
    return l;
}

static GtkWidget *button(const char *text, GCallback cb, gpointer ud)
{
    GtkWidget *b = gtk_button_new();
    tr_widget(b, text);
    g_signal_connect(b, "clicked", cb, ud);
    return b;
}

void dates_show(void)
{
    if (g.dates) {
        gtk_window_present(GTK_WINDOW(g.dates));
        return;
    }
    if (!have_dates) {   /* la primera vez: de hoy al 1 de enero del año que viene */
        calc_date_today(&dt[0].y, &dt[0].m, &dt[0].d);
        dt[1] = (Date){ dt[0].y < CALC_DATE_MAX_YEAR ? dt[0].y + 1 : dt[0].y, 1, 1 };
    }
    GtkWidget *win = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    tr_widget(win, "Calculadora de fechas — AmazingCalc");
    gtk_window_set_transient_for(GTK_WINDOW(win), GTK_WINDOW(g.main));
    gtk_window_set_destroy_with_parent(GTK_WINDOW(win), TRUE);
    g_signal_connect(win, "destroy", G_CALLBACK(on_destroy), NULL);
    g_signal_connect(win, "key-press-event", G_CALLBACK(on_key), NULL);

    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    gtk_container_set_border_width(GTK_CONTAINER(box), 16);
    gtk_container_add(GTK_CONTAINER(win), box);

    building = 1;
    GtkWidget *grid = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(grid), 4);
    gtk_grid_set_column_spacing(GTK_GRID(grid), 8);
    for (int i = 0; i < 2; i++) {
        d_day[i] = gtk_spin_button_new_with_range(1, 31, 1);
        gtk_spin_button_set_wrap(GTK_SPIN_BUTTON(d_day[i]), TRUE);
        d_month[i] = gtk_combo_box_text_new();
        d_year[i] = gtk_spin_button_new_with_range(CALC_DATE_MIN_YEAR, CALC_DATE_MAX_YEAR, 1);
        gtk_entry_set_width_chars(GTK_ENTRY(d_year[i]), 5);
        GtkWidget *today = button(i ? "Ho&y" : "H&oy", G_CALLBACK(on_today), GINT_TO_POINTER(i));
        tr_tooltip(d_day[i], "Día del mes.");
        tr_tooltip(d_month[i], "Mes.");
        tr_tooltip(d_year[i], "Año.");
        tr_tooltip(today, "Pone la fecha de hoy.");
        gtk_grid_attach(GTK_GRID(grid), label(i ? "&Hasta:" : "&Desde:", d_day[i], NULL), 0, 2 * i, 1, 1);
        gtk_grid_attach(GTK_GRID(grid), d_day[i], 1, 2 * i, 1, 1);
        gtk_grid_attach(GTK_GRID(grid), d_month[i], 2, 2 * i, 1, 1);
        gtk_grid_attach(GTK_GRID(grid), d_year[i], 3, 2 * i, 1, 1);
        gtk_grid_attach(GTK_GRID(grid), today, 4, 2 * i, 1, 1);
        d_weekday[i] = label(NULL, NULL, "dim-label");
        gtk_widget_set_margin_bottom(d_weekday[i], 8);
        gtk_grid_attach(GTK_GRID(grid), d_weekday[i], 1, 2 * i + 1, 4, 1);
    }
    gtk_box_pack_start(GTK_BOX(box), grid, FALSE, FALSE, 0);

    GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12);
    GtkWidget *d_swap = button("⇅ &Intercambiar", G_CALLBACK(on_swap), NULL);
    tr_tooltip(d_swap, "Intercambia las fechas Desde y Hasta.");
    gtk_box_pack_start(GTK_BOX(row), d_swap, FALSE, FALSE, 0);
    d_include = gtk_check_button_new();
    tr_tooltip(d_include, "Cuenta el día final como un día más (por ejemplo, para días de vacaciones).");
    tr_widget(d_include, "Contar también el ú&ltimo día");
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(d_include), include_end);
    g_signal_connect(d_include, "toggled", G_CALLBACK(on_include), NULL);
    gtk_box_pack_start(GTK_BOX(row), d_include, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(box), row, FALSE, FALSE, 0);

    GtkWidget *dl = label("Diferencia:", NULL, "dim-label");
    gtk_widget_set_margin_top(dl, 12);
    gtk_box_pack_start(GTK_BOX(box), dl, FALSE, FALSE, 0);
    d_diff = label(NULL, NULL, "accent-text");
    d_total = label(NULL, NULL, "accent-text");
    PangoAttrList *big = pango_attr_list_new();
    pango_attr_list_insert(big, pango_attr_scale_new(1.4));
    pango_attr_list_insert(big, pango_attr_weight_new(PANGO_WEIGHT_SEMIBOLD));
    gtk_label_set_attributes(GTK_LABEL(d_diff), big);
    gtk_label_set_attributes(GTK_LABEL(d_total), big);
    pango_attr_list_unref(big);
    gtk_label_set_line_wrap(GTK_LABEL(d_diff), TRUE);
    gtk_box_pack_start(GTK_BOX(box), d_diff, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(box), d_total, FALSE, FALSE, 0);
    d_extra = label(NULL, NULL, "dim-label");
    gtk_box_pack_start(GTK_BOX(box), d_extra, FALSE, FALSE, 0);
    d_insert = button("I&nsertar el total en la calculadora", G_CALLBACK(on_insert), NULL);
    tr_tooltip(d_insert, "Escribe el total de días en la calculadora.");
    gtk_widget_set_halign(d_insert, GTK_ALIGN_START);
    gtk_box_pack_start(GTK_BOX(box), d_insert, FALSE, FALSE, 4);

    GtkWidget *al = label("Sumar a la fecha Desde (con signo menos, restar):", NULL, NULL);
    gtk_widget_set_margin_top(al, 12);
    gtk_box_pack_start(GTK_BOX(box), al, FALSE, FALSE, 0);
    row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    d_add_n = gtk_spin_button_new_with_range(-3650000, 3650000, 1);
    tr_tooltip(d_add_n, "Cantidad que se suma a la fecha Desde; con signo menos, se resta.");
    gtk_spin_button_set_value(GTK_SPIN_BUTTON(d_add_n), add_n);
    d_add_unit = gtk_combo_box_text_new();
    tr_tooltip(d_add_unit, "Días, semanas, meses o años.");
    d_add_use = button("&Poner en Hasta", G_CALLBACK(on_use), NULL);
    tr_tooltip(d_add_use, "Pone la fecha calculada en Hasta.");
    gtk_box_pack_start(GTK_BOX(row), d_add_n, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(row), d_add_unit, FALSE, FALSE, 0);
    gtk_box_pack_end(GTK_BOX(row), d_add_use, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(box), row, FALSE, FALSE, 0);
    d_add_result = label(NULL, NULL, "dim-label");
    gtk_box_pack_start(GTK_BOX(box), d_add_result, FALSE, FALSE, 0);

    g.dates = win;
    fill_combos();
    put_date(0);
    put_date(1);
    for (int i = 0; i < 2; i++) {
        g_signal_connect(d_day[i], "value-changed", G_CALLBACK(on_changed), NULL);
        g_signal_connect(d_month[i], "changed", G_CALLBACK(on_changed), NULL);
        g_signal_connect(d_year[i], "value-changed", G_CALLBACK(on_changed), NULL);
    }
    g_signal_connect(d_add_n, "value-changed", G_CALLBACK(on_changed), NULL);
    g_signal_connect(d_add_unit, "changed", G_CALLBACK(on_changed), NULL);
    building = 0;
    recalc();
    gtk_widget_show_all(win);
    gtk_widget_grab_focus(d_day[0]);
}
