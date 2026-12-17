/* pomodoro.c — ventana del Pomodoro y aviso modal de cada período (GTK 3).
 *
 * La lógica, los textos y los sonidos están en ../common/pomodoro.c. El Pomodoro sigue aunque se
 * cierre esta ventana: el tiempo se ve en el título de la calculadora. Al terminar un período
 * suena el aviso y aparece un diálogo modal; el siguiente empieza cuando se acepta. */
#include "gui.h"
#include "pomodoro.h"

#include <glib/gstdio.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { F_STUDY, F_REST, F_CYCLES, F_FINAL, F_N };

static const char *const LABELS[F_N] = { "&Estudio:", "&Descanso:", "&Ciclos:", "Descanso &final:" };
static const char *const UNITS[F_N] = { "minutos", "minutos", "períodos de estudio", "minutos (0 = sin él)" };

static Pomo pomo;
static GtkWidget *p_field[F_N], *p_summary, *p_state, *p_clock, *p_bar, *p_start, *p_skip, *p_stop;
static guint timer;            /* temporizador en marcha, o 0 */
static char shown_title[256];  /* último texto puesto en el título de la calculadora */

static double now_ms(void) { return (double)(g_get_monotonic_time() / 1000); }

static int *field_value(int f)
{
    return f == F_STUDY ? &pomo_cfg.study : f == F_REST ? &pomo_cfg.rest :
           f == F_CYCLES ? &pomo_cfg.cycles : &pomo_cfg.final_rest;
}

int pomodoro_active(void) { return pomo.phase != POMO_IDLE; }

/* muestra el estado en la ventana (si está abierta) y en el título de la calculadora */
static void refresh(void)
{
    char b[256];
    pomo_title(&pomo, now_ms(), b, sizeof b);
    if (g.main && strcmp(b, shown_title) != 0) {
        g_strlcpy(shown_title, b, sizeof shown_title);
        char *t = g_strconcat(b, APP_NAME, NULL);
        gtk_window_set_title(GTK_WINDOW(g.main), t);
        g_free(t);
    }
    if (!g.pomodoro) return;
    int on = pomodoro_active();
    pomo_state(&pomo, b, sizeof b);
    gtk_label_set_text(GTK_LABEL(p_state), b);
    pomo_clock(on ? pomo_left(&pomo, now_ms()) : pomo_cfg.study * 60000.0, b, sizeof b);
    char *mk = g_strdup_printf("<span size=\"36000\">%s</span>", b);
    gtk_label_set_markup(GTK_LABEL(p_clock), mk);
    g_free(mk);
    gtk_progress_bar_set_fraction(GTK_PROGRESS_BAR(p_bar), pomo_done_part(&pomo, now_ms()));
    /* sólo si cambia: GTK rehace el rótulo cada vez, y esto se llama cinco veces por segundo */
    const char *start = !on ? "Co&menzar" : pomo.waiting ? pomo_next_button(&pomo) : pomo.running ? "&Pausar" : "&Continuar";
    if (g_object_get_data(G_OBJECT(p_start), "tr-es") != start) tr_widget(p_start, start);
    gtk_widget_set_sensitive(p_skip, on && !pomo.waiting);
    gtk_widget_set_sensitive(p_stop, on);
    for (int f = 0; f < F_N; f++) gtk_widget_set_sensitive(p_field[f], !on);   /* no se cambian en marcha */
    pomo_summary(&pomo_cfg, b, sizeof b);
    gtk_label_set_text(GTK_LABEL(p_summary), b);
}

/* ---------- sonido ---------- */

/* GTK no reproduce sonidos: se escribe el .wav en la carpeta temporal del usuario y lo toca el
 * reproductor del sistema (PipeWire, PulseAudio o ALSA); si no hay ninguno, el timbre */
static void play(PomoSound s)
{
    static const char *const PLAYERS[] = { "pw-play", "paplay", "aplay" };
    char *name = g_strdup_printf("amazingcalc-%s.wav", s == POMO_SND_STUDY_END ? "estudio" : "descanso");
    char *path = g_build_filename(g_get_user_runtime_dir(), name, NULL);
    size_t len = 0;
    unsigned char *wav = pomo_wav(s, &len);
    int done = 0;
    if (wav && g_file_set_contents(path, (const char *)wav, (gssize)len, NULL)) {
        for (size_t i = 0; i < G_N_ELEMENTS(PLAYERS) && !done; i++) {
            char *prog = g_find_program_in_path(PLAYERS[i]);
            if (!prog) continue;
            char *argv[] = { prog, path, NULL };
            done = g_spawn_async(NULL, argv, NULL, G_SPAWN_STDOUT_TO_DEV_NULL | G_SPAWN_STDERR_TO_DEV_NULL,
                                 NULL, NULL, NULL, NULL);
            g_free(prog);
        }
    }
    if (!done) gdk_display_beep(gdk_display_get_default());
    free(wav);
    g_free(path);
    g_free(name);
}

/* ---------- avance y aviso ---------- */

static gboolean on_timer(gpointer ud);

static void timer_update(void)
{
    if (pomo.running && !timer) timer = g_timeout_add(200, on_timer, NULL);
}

enum { NOTICE_NEXT = 1, NOTICE_STOP = 2 };

/* diálogo modal de fin de período (fuera del temporizador, porque espera la respuesta) */
static gboolean show_notice(gpointer ud)
{
    (void)ud;
    if (!pomo.waiting || !g.main) return G_SOURCE_REMOVE;
    int last = pomo_upcoming(&pomo) == POMO_IDLE;
    char title[200], text[500];
    pomo_finished_title(&pomo, title, sizeof title);
    pomo_finished_text(&pomo, text, sizeof text);
    GtkWidget *d = gtk_message_dialog_new(GTK_WINDOW(g.main), GTK_DIALOG_MODAL | GTK_DIALOG_DESTROY_WITH_PARENT,
                                          GTK_MESSAGE_INFO, GTK_BUTTONS_NONE, "%s", title);
    gtk_message_dialog_format_secondary_text(GTK_MESSAGE_DIALOG(d), "%s", text);
    gtk_window_set_title(GTK_WINDOW(d), T("Pomodoro — AmazingCalc"));
    if (!last) gtk_dialog_add_button(GTK_DIALOG(d), TG("Detener &Pomodoro"), NOTICE_STOP);
    gtk_dialog_add_button(GTK_DIALOG(d), TG(pomo_next_button(&pomo)), NOTICE_NEXT);
    gtk_dialog_set_default_response(GTK_DIALOG(d), NOTICE_NEXT);
    gtk_window_set_keep_above(GTK_WINDOW(d), TRUE);
    gtk_window_set_urgency_hint(GTK_WINDOW(d), TRUE);
    gtk_window_present(GTK_WINDOW(g.main));   /* si la calculadora está minimizada, el aviso no se vería */
    int r = gtk_dialog_run(GTK_DIALOG(d));
    if (!g.main) return G_SOURCE_REMOVE;
    gtk_widget_destroy(d);
    if (r == NOTICE_STOP || last) pomo_stop(&pomo);
    else if (r == NOTICE_NEXT) pomo_next(&pomo, now_ms());
    timer_update();
    refresh();
    /* cerrado sin elegir (Esc o la X): queda esperando y el botón de la ventana empieza lo que sigue */
    if (pomo.waiting) pomodoro_show();
    return G_SOURCE_REMOVE;
}

static gboolean on_timer(gpointer ud)
{
    (void)ud;
    if (pomo_tick(&pomo, now_ms())) {
        play(pomo.phase == POMO_STUDY ? POMO_SND_STUDY_END : POMO_SND_REST_END);
        g_idle_add(show_notice, NULL);
    }
    refresh();
    if (pomo.running) return G_SOURCE_CONTINUE;
    timer = 0;
    return G_SOURCE_REMOVE;
}

/* ---------- señales ---------- */

/* empieza, pausa, continúa o pasa a lo que sigue, según el estado */
static void on_start(GtkWidget *w, gpointer ud)
{
    (void)w; (void)ud;
    double t = now_ms();
    if (!pomodoro_active()) {
        for (int f = 0; f < F_N; f++) gtk_spin_button_update(GTK_SPIN_BUTTON(p_field[f]));   /* lo escrito sin Enter */
        pomo_start(&pomo, &pomo_cfg, t);
    }
    else if (pomo.waiting) pomo_next(&pomo, t);
    else if (pomo.running) pomo_pause(&pomo, t);
    else pomo_resume(&pomo, t);
    timer_update();
    refresh();
}

static void on_skip(GtkWidget *w, gpointer ud)
{
    (void)w; (void)ud;
    pomo_next(&pomo, now_ms());
    timer_update();
    refresh();
}

static void on_stop(GtkWidget *w, gpointer ud)
{
    (void)w; (void)ud;
    pomo_stop(&pomo);
    refresh();
}

static void on_field(GtkSpinButton *sb, gpointer ud)
{
    if (pomodoro_active()) return;
    *field_value(GPOINTER_TO_INT(ud)) = gtk_spin_button_get_value_as_int(sb);
    pomo_config_fix(&pomo_cfg);
    refresh();
}

static gboolean on_key(GtkWidget *w, GdkEventKey *ev, gpointer ud)
{
    (void)ud;
    if (ev->keyval == GDK_KEY_Escape) { gtk_widget_destroy(w); return TRUE; }
    return FALSE;
}

static void on_destroy(GtkWidget *w, gpointer ud) { (void)w; (void)ud; g.pomodoro = NULL; }

/* ---------- ventana ---------- */

void pomodoro_relabel(void) { refresh(); }

static GtkWidget *label(const char *text, GtkWidget *target)
{
    GtkWidget *l = gtk_label_new(NULL);
    tr_widget(l, text);
    gtk_label_set_xalign(GTK_LABEL(l), 0.0f);
    if (target) gtk_label_set_mnemonic_widget(GTK_LABEL(l), target);
    return l;
}

void pomodoro_show(void)
{
    if (g.pomodoro) {
        gtk_window_present(GTK_WINDOW(g.pomodoro));
        return;
    }
    static const int MAXV[F_N] = { POMO_MAX_STUDY, POMO_MAX_REST, POMO_MAX_CYCLES, POMO_MAX_FINAL };
    GtkWidget *win = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    tr_widget(win, "Pomodoro — AmazingCalc");
    gtk_window_set_default_size(GTK_WINDOW(win), 440, -1);
    gtk_window_set_transient_for(GTK_WINDOW(win), GTK_WINDOW(g.main));
    gtk_window_set_destroy_with_parent(GTK_WINDOW(win), TRUE);
    g_signal_connect(win, "destroy", G_CALLBACK(on_destroy), NULL);
    g_signal_connect(win, "key-press-event", G_CALLBACK(on_key), NULL);

    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    gtk_container_set_border_width(GTK_CONTAINER(box), 16);
    gtk_container_add(GTK_CONTAINER(win), box);

    GtkWidget *grid = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(grid), 8);
    gtk_grid_set_column_spacing(GTK_GRID(grid), 8);
    for (int f = 0; f < F_N; f++) {
        p_field[f] = gtk_spin_button_new_with_range(f == F_FINAL ? 0 : 1, MAXV[f], 1);
        static const char *const FTIP[F_N] = {
            [F_STUDY] = "Minutos de cada período de estudio.", [F_REST] = "Minutos de cada descanso.",
            [F_CYCLES] = "Cuántos períodos de estudio hay.", [F_FINAL] = "Minutos del descanso largo al terminar (0: sin descanso final)." };
        tr_tooltip(p_field[f], FTIP[f]);
        gtk_spin_button_set_value(GTK_SPIN_BUTTON(p_field[f]), *field_value(f));
        g_signal_connect(p_field[f], "value-changed", G_CALLBACK(on_field), GINT_TO_POINTER(f));
        gtk_grid_attach(GTK_GRID(grid), label(LABELS[f], p_field[f]), 0, f, 1, 1);
        gtk_grid_attach(GTK_GRID(grid), p_field[f], 1, f, 1, 1);
        gtk_grid_attach(GTK_GRID(grid), label(UNITS[f], NULL), 2, f, 1, 1);
    }
    gtk_box_pack_start(GTK_BOX(box), grid, FALSE, FALSE, 0);
    p_summary = gtk_label_new("");
    gtk_label_set_xalign(GTK_LABEL(p_summary), 0.0f);
    gtk_style_context_add_class(gtk_widget_get_style_context(p_summary), "dim-label");
    gtk_box_pack_start(GTK_BOX(box), p_summary, FALSE, FALSE, 0);

    p_state = gtk_label_new("");
    gtk_style_context_add_class(gtk_widget_get_style_context(p_state), "accent-text");
    gtk_box_pack_start(GTK_BOX(box), p_state, FALSE, FALSE, 0);
    p_clock = gtk_label_new("");
    gtk_box_pack_start(GTK_BOX(box), p_clock, FALSE, FALSE, 0);
    p_bar = gtk_progress_bar_new();
    gtk_box_pack_start(GTK_BOX(box), p_bar, FALSE, FALSE, 0);

    GtkWidget *bar = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_box_set_homogeneous(GTK_BOX(bar), TRUE);
    p_start = gtk_button_new();
    tr_tooltip(p_start, "Comienza el Pomodoro, o lo pausa y lo continúa.");
    gtk_style_context_add_class(gtk_widget_get_style_context(p_start), "suggested-action");
    p_skip = gtk_button_new();
    tr_tooltip(p_skip, "Termina ya el período actual y pasa al siguiente.");
    tr_widget(p_skip, "&Saltar período");
    p_stop = gtk_button_new();
    tr_tooltip(p_stop, "Detiene el Pomodoro por completo.");
    tr_widget(p_stop, "De&tener");
    gtk_box_pack_start(GTK_BOX(bar), p_start, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(bar), p_skip, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(bar), p_stop, TRUE, TRUE, 0);
    g_signal_connect(p_start, "clicked", G_CALLBACK(on_start), NULL);
    g_signal_connect(p_skip, "clicked", G_CALLBACK(on_skip), NULL);
    g_signal_connect(p_stop, "clicked", G_CALLBACK(on_stop), NULL);
    gtk_box_pack_start(GTK_BOX(box), bar, FALSE, FALSE, 4);

    GtkWidget *note = label("Al terminar cada período suena un aviso (uno para el estudio y otro para el descanso) y el siguiente empieza cuando usted lo acepta. Puede cerrar esta ventana: el tiempo sigue y se ve en el título de la calculadora.", NULL);
    gtk_label_set_line_wrap(GTK_LABEL(note), TRUE);
    gtk_label_set_max_width_chars(GTK_LABEL(note), 50);
    gtk_style_context_add_class(gtk_widget_get_style_context(note), "dim-label");
    gtk_box_pack_start(GTK_BOX(box), note, FALSE, FALSE, 0);

    g.pomodoro = win;   /* al final: refresh usa todos los controles */
    refresh();
    gtk_widget_show_all(win);
    gtk_widget_grab_focus(p_start);
}
