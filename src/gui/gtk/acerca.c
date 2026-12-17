/* acerca.c — ventana Acerca de AmazingCalc (GTK).
 *
 * Diálogo modal con el ícono, el nombre, la versión, una descripción y los datos del autor
 * (correo y GitHub como enlaces), la fecha de la versión y la licencia. Los datos están en
 * ../../core/version.h, compartidos con la versión de Windows. */
#include "gui.h"

#include <stdio.h>

#include "calendario.h"
#include "version.h"

/* el ícono del programa a 64 píxeles (el más grande de los íconos de las ventanas) */
static GtkWidget *app_icon(void)
{
    GList *icons = gtk_window_get_default_icon_list();
    GdkPixbuf *best = NULL;
    for (GList *l = icons; l; l = l->next)
        if (!best || gdk_pixbuf_get_width(l->data) > gdk_pixbuf_get_width(best)) best = l->data;
    GtkWidget *img;
    if (best) {
        GdkPixbuf *p = gdk_pixbuf_scale_simple(best, 64, 64, GDK_INTERP_BILINEAR);
        img = gtk_image_new_from_pixbuf(p);
        g_object_unref(p);
    } else {
        img = gtk_image_new_from_icon_name("amazingcalc", GTK_ICON_SIZE_DIALOG);
        gtk_image_set_pixel_size(GTK_IMAGE(img), 64);
    }
    g_list_free(icons);
    gtk_widget_set_valign(img, GTK_ALIGN_START);
    return img;
}

static GtkWidget *left_label(const char *markup)
{
    GtkWidget *l = gtk_label_new(NULL);
    gtk_label_set_markup(GTK_LABEL(l), markup);
    gtk_label_set_xalign(GTK_LABEL(l), 0.0f);
    return l;
}

void about_show(void)
{
    GtkWidget *dlg = gtk_dialog_new();
    gtk_window_set_title(GTK_WINDOW(dlg), T("Acerca de"));
    gtk_window_set_modal(GTK_WINDOW(dlg), TRUE);
    gtk_window_set_resizable(GTK_WINDOW(dlg), FALSE);
    if (g.main) gtk_window_set_transient_for(GTK_WINDOW(dlg), GTK_WINDOW(g.main));
    gtk_dialog_add_button(GTK_DIALOG(dlg), TG("Cerrar"), GTK_RESPONSE_CLOSE);
    gtk_dialog_set_default_response(GTK_DIALOG(dlg), GTK_RESPONSE_CLOSE);

    GtkWidget *area = gtk_dialog_get_content_area(GTK_DIALOG(dlg));
    GtkWidget *top = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 18);
    gtk_container_set_border_width(GTK_CONTAINER(top), 18);
    gtk_box_pack_start(GTK_BOX(area), top, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(top), app_icon(), FALSE, FALSE, 0);

    GtkWidget *col = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
    gtk_box_pack_start(GTK_BOX(top), col, TRUE, TRUE, 0);
    char *m = g_markup_printf_escaped("<span size='xx-large' weight='bold'>%s</span>", AC_NAME);
    gtk_box_pack_start(GTK_BOX(col), left_label(m), FALSE, FALSE, 0);
    g_free(m);
    char b[300];
    snprintf(b, sizeof b, T("Versión %s"), AC_VERSION);
    GtkWidget *ver = gtk_label_new(b);
    gtk_label_set_xalign(GTK_LABEL(ver), 0.0f);
    gtk_style_context_add_class(gtk_widget_get_style_context(ver), "dim-label");
    gtk_box_pack_start(GTK_BOX(col), ver, FALSE, FALSE, 0);

    GtkWidget *desc = gtk_label_new(T("Calculadora científica programable, escrita desde cero en C. Motor portable (Windows y Linux) "
                                      "con lenguaje de programación, gráficas de funciones, cálculo de fechas y base de datos de tablas."));
    gtk_label_set_xalign(GTK_LABEL(desc), 0.0f);
    gtk_label_set_line_wrap(GTK_LABEL(desc), TRUE);
    gtk_label_set_max_width_chars(GTK_LABEL(desc), 56);
    gtk_widget_set_margin_top(desc, 10);
    gtk_widget_set_margin_bottom(desc, 10);
    gtk_box_pack_start(GTK_BOX(col), desc, FALSE, FALSE, 0);

    GtkWidget *grid = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(grid), 6);
    gtk_grid_set_column_spacing(GTK_GRID(grid), 24);
    gtk_box_pack_start(GTK_BOX(col), grid, FALSE, FALSE, 0);
    char date[96];
    cal_long_date(AC_YEAR, AC_MONTH, AC_DAY, 0, date, sizeof date);
    const char *labels[] = { "Autores", "Correo electrónico", "GitHub", "Fecha", "Licencia" };
    for (int r = 0; r < 5; r++) {
        m = g_markup_printf_escaped("<b>%s</b>", T(labels[r]));
        GtkWidget *lab = left_label(m);
        gtk_widget_set_valign(lab, GTK_ALIGN_START);   /* "Autores" a la altura del primer nombre */
        gtk_grid_attach(GTK_GRID(grid), lab, 0, r, 1, 1);
        g_free(m);
        switch (r) {
        case 0: m = g_markup_printf_escaped("%s\n%s", AC_AUTHOR1, AC_AUTHOR2); break;
        case 1: m = g_markup_printf_escaped("<a href=\"mailto:%s\">%s</a>", AC_EMAIL, AC_EMAIL); break;
        case 2: m = g_markup_printf_escaped("<a href=\"%s\">%s</a>", AC_URL, AC_URL); break;
        case 3: m = g_markup_printf_escaped("%s", date); break;
        default: m = g_markup_printf_escaped("%s", AC_LICENSE); break;
        }
        gtk_grid_attach(GTK_GRID(grid), left_label(m), 1, r, 1, 1);
        g_free(m);
    }

    gtk_widget_show_all(dlg);
    gtk_dialog_run(GTK_DIALOG(dlg));
    gtk_widget_destroy(dlg);
}
