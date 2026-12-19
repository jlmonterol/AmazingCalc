/* tasa.c — cuadro "Tasa de interés y porcentajes" (GTK): la tecla Tasa… del modo Finanzas y
 * Herramientas > Tasa de interés y porcentajes.
 *
 * Lo que se escribe aquí son los valores por omisión de los cálculos financieros (ver la versión
 * de Windows, src/gui/win32/tasa.c). Los cambios se aplican al momento si son válidos y se
 * guardan con la configuración. Las listas y el resumen están en ../common/tasacuadro.c. */
#include "gui.h"
#include "tasacuadro.h"

#include <stdio.h>
#include <string.h>

static GtkWidget *r_rate, *r_kind, *r_comp, *r_ppy, *r_adv, *r_timing, *r_tax, *r_mu, *r_mubase, *r_dc, *r_summary;
static int building;

static void set_pct(GtkWidget *e, double v)
{
    char buf[48];
    fin_format_pct(v, buf, sizeof buf);
    gtk_entry_set_text(GTK_ENTRY(e), buf);
}

static int active(GtkWidget *cb)
{
    int i = gtk_combo_box_get_active(GTK_COMBO_BOX(cb));
    return i < 0 ? 0 : i;
}

static void fill_combo(GtkWidget *cb, const char *(*name)(int), int n)
{
    gtk_combo_box_text_remove_all(GTK_COMBO_BOX_TEXT(cb));
    for (int i = 0; i < n; i++) gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(cb), T(name(i)));
}

/* pone en los controles la configuración del motor */
static void fill_from_engine(void)
{
    CalcFin f;
    calc_get_fin(g.calc, &f);
    building = 1;
    set_pct(r_rate, f.rate);
    set_pct(r_tax, f.tax);
    set_pct(r_mu, f.markup);
    set_pct(r_dc, f.discount);
    int ci = fin_freq_index(f.comp), pi = fin_freq_index(f.ppy);
    gtk_combo_box_set_active(GTK_COMBO_BOX(r_kind), f.kind);
    gtk_combo_box_set_active(GTK_COMBO_BOX(r_comp), ci < 0 ? 5 : ci);
    gtk_combo_box_set_active(GTK_COMBO_BOX(r_ppy), pi < 0 || pi >= FIN_NFREQ - 1 ? 5 : pi);
    gtk_combo_box_set_active(GTK_COMBO_BOX(r_adv), f.advance);
    gtk_combo_box_set_active(GTK_COMBO_BOX(r_timing), f.pay_begin);
    gtk_combo_box_set_active(GTK_COMBO_BOX(r_mubase), f.markup_on_price);
    building = 0;
}

/* aplica lo escrito si es válido y muestra el resumen (o el motivo por el que no vale) */
static void apply(void)
{
    if (building || !g.rate) return;
    CalcFin f;
    calc_get_fin(g.calc, &f);
    char text[600];
    int valid = 1;
    GtkWidget *nums[] = { r_rate, r_tax, r_mu, r_dc };
    double *vals[] = { &f.rate, &f.tax, &f.markup, &f.discount };
    for (int i = 0; i < 4 && valid; i++)
        if (!fin_parse_pct(gtk_entry_get_text(GTK_ENTRY(nums[i])), vals[i])) valid = 0;
    if (!valid) {
        snprintf(text, sizeof text, "%s", T("Escriba un número (con punto o coma decimal)."));
    } else {
        f.kind = active(r_kind);
        f.comp = FIN_FREQ[active(r_comp)];
        f.ppy = FIN_FREQ[active(r_ppy)];
        f.advance = active(r_adv);
        f.pay_begin = active(r_timing);
        f.markup_on_price = active(r_mubase);
        char err[200];
        if (!fin_summary(&f, text, sizeof text)) valid = 0;
        else if (!calc_set_fin(g.calc, &f, err, sizeof err)) { valid = 0; snprintf(text, sizeof text, "%s", err); }
    }
    gtk_widget_set_sensitive(r_comp, active(r_kind) == FIN_RATE_NOMINAL);
    gtk_label_set_text(GTK_LABEL(r_summary), text);
    GtkStyleContext *sc = gtk_widget_get_style_context(r_summary);
    gtk_style_context_remove_class(sc, valid ? "error-text" : "accent-text");
    gtk_style_context_add_class(sc, valid ? "accent-text" : "error-text");
}

static void on_changed(GtkWidget *w, gpointer ud) { (void)w; (void)ud; apply(); }

static void on_insert(GtkWidget *w, gpointer ud) { (void)w; (void)ud; app_insert(T("tasa_periodo()"));   /* period_rate() en inglés */ }

static void on_defaults(GtkWidget *w, gpointer ud)
{
    (void)w; (void)ud;
    CalcFin f;
    calc_fin_default(&f);
    calc_set_fin(g.calc, &f, NULL, 0);
    fill_from_engine();
    apply();
}

static void on_close(GtkWidget *w, gpointer ud) { (void)w; (void)ud; if (g.rate) gtk_widget_destroy(g.rate); }

static gboolean on_key(GtkWidget *w, GdkEventKey *ev, gpointer ud)
{
    (void)ud;
    if (ev->keyval == GDK_KEY_Escape) { gtk_widget_destroy(w); return TRUE; }
    return FALSE;
}

static void on_destroy(GtkWidget *w, gpointer ud) { (void)w; (void)ud; g.rate = NULL; }

static void fill_combos(void)
{
    building = 1;
    fill_combo(r_kind, fin_kind_name, 3);
    fill_combo(r_comp, fin_freq_name, FIN_NFREQ);
    fill_combo(r_ppy, fin_freq_name, FIN_NFREQ - 1);   /* sin "Continua" */
    fill_combo(r_adv, fin_advance_name, 2);
    fill_combo(r_timing, fin_timing_name, 2);
    fill_combo(r_mubase, fin_markup_base_name, 2);
    building = 0;
    fill_from_engine();
}

void rate_relabel(void)
{
    if (!g.rate) return;
    fill_combos();
    apply();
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

static GtkWidget *button(const char *text, GCallback cb)
{
    GtkWidget *b = gtk_button_new();
    tr_widget(b, text);
    g_signal_connect(b, "clicked", cb, NULL);
    return b;
}

static GtkWidget *entry(void)
{
    GtkWidget *e = gtk_entry_new();
    gtk_entry_set_width_chars(GTK_ENTRY(e), 10);
    gtk_entry_set_alignment(GTK_ENTRY(e), 1.0f);
    return e;
}

/* fila: etiqueta, campo y, si unit, "%" */
static void row(GtkWidget *grid, int y, const char *text, GtkWidget *field, int unit)
{
    gtk_grid_attach(GTK_GRID(grid), label(text, field, NULL), 0, y, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), field, 1, y, unit ? 1 : 3, 1);
    if (unit) gtk_grid_attach(GTK_GRID(grid), gtk_label_new("%"), 2, y, 1, 1);
}

void rate_show(void)
{
    if (g.rate) {
        gtk_window_present(GTK_WINDOW(g.rate));
        return;
    }
    GtkWidget *win = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    tr_widget(win, "Tasa de interés y porcentajes — AmazingCalc");
    gtk_window_set_transient_for(GTK_WINDOW(win), GTK_WINDOW(g.main));
    gtk_window_set_destroy_with_parent(GTK_WINDOW(win), TRUE);
    g_signal_connect(win, "destroy", G_CALLBACK(on_destroy), NULL);
    g_signal_connect(win, "key-press-event", G_CALLBACK(on_key), NULL);

    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    gtk_container_set_border_width(GTK_CONTAINER(box), 16);
    gtk_container_add(GTK_CONTAINER(win), box);

    GtkWidget *grid = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(grid), 6);
    gtk_grid_set_column_spacing(GTK_GRID(grid), 8);
    r_rate = entry();
    r_kind = gtk_combo_box_text_new();
    r_comp = gtk_combo_box_text_new();
    r_ppy = gtk_combo_box_text_new();
    r_adv = gtk_combo_box_text_new();
    r_timing = gtk_combo_box_text_new();
    r_tax = entry();
    r_mu = entry();
    r_mubase = gtk_combo_box_text_new();
    r_dc = entry();
    int y = 0;
    gtk_grid_attach(GTK_GRID(grid), label("Tasa de interés", NULL, "accent-text"), 0, y++, 4, 1);
    row(grid, y++, "&Tasa:", r_rate, 1);
    row(grid, y++, "&Clase de tasa:", r_kind, 0);
    row(grid, y++, "Ca&pitalización:", r_comp, 0);
    row(grid, y++, "Pa&gos por año:", r_ppy, 0);
    row(grid, y++, "&Modalidad:", r_adv, 0);
    row(grid, y++, "&Los pagos son:", r_timing, 0);
    GtkWidget *sp = label("Porcentajes", NULL, "accent-text");
    gtk_widget_set_margin_top(sp, 10);
    gtk_grid_attach(GTK_GRID(grid), sp, 0, y++, 4, 1);
    row(grid, y++, "&Impuesto (TAX):", r_tax, 1);
    row(grid, y, "Ma&rgen (M/U):", r_mu, 1);
    gtk_grid_attach(GTK_GRID(grid), r_mubase, 3, y++, 1, 1);
    row(grid, y++, "&Descuento (D/C):", r_dc, 1);
    gtk_box_pack_start(GTK_BOX(box), grid, FALSE, FALSE, 0);

    r_summary = label(NULL, NULL, "accent-text");
    gtk_label_set_line_wrap(GTK_LABEL(r_summary), TRUE);
    gtk_label_set_max_width_chars(GTK_LABEL(r_summary), 60);
    gtk_widget_set_margin_top(r_summary, 10);
    gtk_box_pack_start(GTK_BOX(box), r_summary, FALSE, FALSE, 0);

    GtkWidget *buttons = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    GtkWidget *ins = button("I&nsertar tasa_periodo()", G_CALLBACK(on_insert));
    GtkWidget *def = button("&Valores por omisión", G_CALLBACK(on_defaults));
    GtkWidget *cls = button("Cerrar", G_CALLBACK(on_close));
    gtk_box_pack_start(GTK_BOX(buttons), ins, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(buttons), def, FALSE, FALSE, 0);
    gtk_box_pack_end(GTK_BOX(buttons), cls, FALSE, FALSE, 0);
    gtk_widget_set_margin_top(buttons, 10);
    gtk_box_pack_end(GTK_BOX(box), buttons, FALSE, FALSE, 0);

    tr_tooltip(r_rate, "Tasa de interés en %. Con la clase de tasa y la capitalización da la tasa por período que usan pago, VA, VF, nper y VPN.");
    tr_tooltip(r_kind, "Nominal anual: se divide entre las capitalizaciones (24 % nominal mensual = 2 % al mes). Efectiva anual: la que se gana en un año. Por período de pago: la tasa de cada pago.");
    tr_tooltip(r_comp, "Cuántas veces al año se capitaliza la tasa nominal (sólo para la tasa nominal).");
    tr_tooltip(r_ppy, "Cuántos pagos hay al año. tasa_periodo() es la tasa equivalente de cada pago.");
    tr_tooltip(r_adv, "Vencida: el interés se paga al final del período. Anticipada: se cobra al comienzo, como un descuento; se convierte con i = d / (1 − d).");
    tr_tooltip(r_timing, "Cuándo se hacen los pagos en pmt, pv, fv, nper, rate, ipmt, ppmt, cumipmt y cumprinc si no se escribe el tipo.");
    tr_tooltip(r_tax, "Impuesto en % (p. ej. IVA 19) para las teclas +Imp y −Imp.");
    tr_tooltip(r_mu, "Margen en % para las teclas M/U y −M/U.");
    tr_tooltip(r_mubase, "Sobre el costo: costo 100 con 25 % = 125. Sobre el precio de venta: el 25 % del precio es ganancia, 100 / 0.75 = 133.33.");
    tr_tooltip(r_dc, "Descuento en % para las teclas D/C y −D/C.");
    tr_tooltip(r_summary, "Las tasas equivalentes de lo escrito. Los cambios se aplican al momento y se guardan al salir.");
    tr_tooltip(ins, "Escribe tasa_periodo() en la calculadora: la tasa por período de pago del cuadro.");
    tr_tooltip(def, "Vuelve a 12 % nominal mes vencido, pagos al final, sin impuesto, margen ni descuento.");

    g.rate = win;
    fill_combos();
    GtkWidget *edits[] = { r_rate, r_tax, r_mu, r_dc };
    for (int i = 0; i < 4; i++) g_signal_connect(edits[i], "changed", G_CALLBACK(on_changed), NULL);
    GtkWidget *combos[] = { r_kind, r_comp, r_ppy, r_adv, r_timing, r_mubase };
    for (int i = 0; i < 6; i++) g_signal_connect(combos[i], "changed", G_CALLBACK(on_changed), NULL);
    apply();
    gtk_widget_show_all(win);
    gtk_widget_grab_focus(r_rate);
}
