/* pomodoro.c — ventana del Pomodoro y aviso modal de cada período (Win32).
 *
 * La lógica, los textos y los sonidos están en ../common/pomodoro.c. El Pomodoro sigue aunque se
 * cierre esta ventana: el tiempo se ve en el título de la calculadora (y en la barra de tareas).
 * Al terminar un período suena el aviso y aparece una ventana modal; el siguiente empieza cuando
 * se acepta. */
#include "gui.h"
#include "pomodoro.h"

#include <mmsystem.h>
#include <stdio.h>
#include <stdlib.h>

enum {
    IDP_LABEL0 = 100, IDP_FIELD0 = 110, IDP_SPIN0 = 120, IDP_UNIT0 = 130,
    IDP_SUMMARY = 140, IDP_STATE, IDP_CLOCK, IDP_START, IDP_SKIP, IDP_STOP, IDP_NOTE
};
enum { F_STUDY, F_REST, F_CYCLES, F_FINAL, F_N };

static const char *const LABELS[F_N] = { "&Estudio:", "&Descanso:", "&Ciclos:", "Descanso &final:" };
static const char *const UNITS[F_N] = { "minutos", "minutos", "períodos de estudio", "minutos (0 = sin él)" };

static Pomo pomo;
static HWND p_label[F_N], p_field[F_N], p_spin[F_N], p_unit[F_N];
static HWND p_summary, p_state, p_clock, p_start, p_skip, p_stop, p_note;
static RECT r_bar;             /* barra de avance, pintada por la ventana */
static int  building;          /* 1 mientras el programa escribe en los cuadros */
static char shown_title[256];  /* último texto puesto en el título de la calculadora */

static double now_ms(void) { return (double)GetTickCount64(); }

static HWND child(HWND parent, const wchar_t *cls, DWORD style, int id, DWORD ex)
{
    return CreateWindowExW(ex, cls, L"", WS_CHILD | WS_VISIBLE | style, 0, 0, 0, 0, parent,
                           (HMENU)(INT_PTR)id, g.inst, NULL);
}

/* pone el texto sólo si cambió (evita parpadeos) */
static void set_text_u8(HWND h, const char *s)
{
    wchar_t *w = u8_to_w(s), old[700];
    GetWindowTextW(h, old, 700);
    if (w && wcscmp(old, w) != 0) SetWindowTextW(h, w);
    free(w);
}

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
    if (strcmp(b, shown_title) != 0) {
        snprintf(shown_title, sizeof shown_title, "%s", b);
        wchar_t t[300], *w = u8_to_w(b);
        _snwprintf(t, 300, L"%ls%ls", w ? w : L"", APP_NAME);
        t[299] = 0;
        free(w);
        SetWindowTextW(g.main, t);
    }
    if (!g.pomodoro) return;
    int on = pomodoro_active();
    pomo_state(&pomo, b, sizeof b);
    set_text_u8(p_state, b);
    pomo_clock(on ? pomo_left(&pomo, now_ms()) : pomo_cfg.study * 60000.0, b, sizeof b);
    set_text_u8(p_clock, b);
    set_text_u8(p_start, T(!on ? "Co&menzar" : pomo.waiting ? pomo_next_button(&pomo) : pomo.running ? "&Pausar" : "&Continuar"));
    EnableWindow(p_skip, on && !pomo.waiting);
    EnableWindow(p_stop, on);
    for (int f = 0; f < F_N; f++) {   /* los tiempos no se cambian con el Pomodoro en marcha */
        EnableWindow(p_field[f], !on);
        EnableWindow(p_spin[f], !on);
    }
    InvalidateRect(g.pomodoro, &r_bar, FALSE);
}

static void timer_update(void)
{
    if (pomo.running) SetTimer(g.main, TIMER_POMODORO, 200, NULL);
    else KillTimer(g.main, TIMER_POMODORO);
}

/* empieza, pausa, continúa o pasa a lo que sigue, según el estado */
static void main_button(void)
{
    double t = now_ms();
    if (!pomodoro_active()) pomo_start(&pomo, &pomo_cfg, t);
    else if (pomo.waiting) pomo_next(&pomo, t);
    else if (pomo.running) pomo_pause(&pomo, t);
    else pomo_resume(&pomo, t);
    timer_update();
    refresh();
}

/* ---------- sonido ---------- */

/* PlaySound lee los datos mientras suena, así que se conservan */
static void play(PomoSound s)
{
    static unsigned char *wav[2];
    size_t len;
    if (!wav[s]) wav[s] = pomo_wav(s, &len);
    if (!wav[s] || !PlaySoundW((LPCWSTR)wav[s], NULL, SND_MEMORY | SND_ASYNC | SND_NODEFAULT))
        MessageBeep(s == POMO_SND_STUDY_END ? MB_ICONASTERISK : MB_ICONEXCLAMATION);
}

/* ---------- aviso modal ---------- */

enum { IDA_TITLE = 100, IDA_TEXT, IDA_NEXT, IDA_STOP };
enum { NOTICE_OPEN, NOTICE_NEXT, NOTICE_STOP, NOTICE_LATER };
static HWND a_title, a_text, a_next, a_stop;
static int  a_result;
static ULONGLONG a_since;     /* cuándo apareció */

static LRESULT CALLBACK notice_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_COMMAND:
        /* quien estaba escribiendo en la calculadora no debe aceptarlo sin querer con Enter o Esc */
        if (GetTickCount64() - a_since < 700) return 0;
        switch (LOWORD(wp)) {
        case IDA_NEXT: case IDOK: a_result = NOTICE_NEXT; break;
        case IDA_STOP: a_result = NOTICE_STOP; break;
        case IDCANCEL: a_result = NOTICE_LATER; break;
        }
        return 0;
    case WM_CLOSE:
        a_result = NOTICE_LATER;
        return 0;
    case WM_CTLCOLORSTATIC: case WM_CTLCOLORBTN: {
        LRESULT br = theme_ctlcolor(msg, wp, lp);
        if ((HWND)lp == a_title) SetTextColor((HDC)wp, TC(g.th->accent));
        return br;
    }
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

/* ventanas de la calculadora que el aviso deja inactivas mientras está abierto */
typedef struct { HWND h[40]; int n; } WinList;

static BOOL CALLBACK disable_window(HWND h, LPARAM lp)
{
    WinList *l = (WinList *)lp;
    if (l->n < 40 && IsWindowVisible(h) && IsWindowEnabled(h)) {
        l->h[l->n++] = h;
        EnableWindow(h, FALSE);
    }
    return TRUE;
}

/* avisa que terminó el período (modal para toda la calculadora) */
static int notice_show(void)
{
    static int registered;
    if (!registered) {
        WNDCLASSEXW wc = { sizeof wc };
        wc.lpfnWndProc = notice_proc;
        wc.hInstance = g.inst;
        wc.hCursor = LoadCursorW(NULL, (LPCWSTR)IDC_ARROW);
        wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
        wc.lpszClassName = L"AmazingCalcPomodoroNotice";
        wc.hIcon = LoadIconW(g.inst, MAKEINTRESOURCEW(1));
        RegisterClassExW(&wc);
        registered = 1;
    }
    int last = pomo_upcoming(&pomo) == POMO_IDLE, W = S(440), H = S(225);
    RECT r;
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &r, 0);   /* al centro de la pantalla: la calculadora puede estar minimizada */
    WinList wins = { .n = 0 };
    EnumThreadWindows(GetCurrentThreadId(), disable_window, (LPARAM)&wins);
    HWND h = CreateWindowExW(WS_EX_DLGMODALFRAME | WS_EX_TOPMOST | WS_EX_APPWINDOW, L"AmazingCalcPomodoroNotice",
                             TW("Pomodoro — AmazingCalc"), WS_POPUP | WS_CAPTION | WS_SYSMENU,
                             (r.left + r.right - W) / 2, (r.top + r.bottom - H) / 2, W, H, NULL, NULL, g.inst, NULL);
    if (!h) {
        for (int i = 0; i < wins.n; i++) EnableWindow(wins.h[i], TRUE);
        return NOTICE_LATER;
    }
    a_title = child(h, L"STATIC", SS_NOPREFIX, IDA_TITLE, 0);
    a_text = child(h, L"STATIC", SS_NOPREFIX, IDA_TEXT, 0);
    a_next = child(h, L"BUTTON", WS_TABSTOP | BS_DEFPUSHBUTTON, IDA_NEXT, 0);
    a_stop = child(h, L"BUTTON", WS_TABSTOP, IDA_STOP, 0);
    set_font_tree(h, g.font_ui);
    SendMessageW(a_title, WM_SETFONT, (WPARAM)g.font_input, TRUE);
    char b[500];
    pomo_finished_title(&pomo, b, sizeof b);
    set_text_u8(a_title, b);
    pomo_finished_text(&pomo, b, sizeof b);
    set_text_u8(a_text, b);
    SetWindowTextW(a_next, TW(pomo_next_button(&pomo)));
    SetWindowTextW(a_stop, TW("Detener &Pomodoro"));
    RECT c;
    GetClientRect(h, &c);
    int m = S(18), bh = S(32), by = c.bottom - m - bh;
    MoveWindow(a_title, m, m, c.right - 2 * m, S(32), FALSE);
    MoveWindow(a_text, m, m + S(42), c.right - 2 * m, by - m - S(46), FALSE);
    MoveWindow(a_next, c.right - m - S(180), by, S(180), bh, FALSE);
    MoveWindow(a_stop, m, by, S(170), bh, FALSE);
    if (last) ShowWindow(a_stop, SW_HIDE);   /* ya terminó: no hay nada que detener */
    theme_apply(h);
    a_result = NOTICE_OPEN;
    a_since = GetTickCount64();
    ShowWindow(h, SW_SHOWNORMAL);
    SetForegroundWindow(h);
    SetFocus(a_next);
    FLASHWINFO fl = { sizeof fl, h, FLASHW_ALL | FLASHW_TIMERNOFG, 0, 0 };   /* llama la atención si no tiene el foco */
    FlashWindowEx(&fl);

    MSG msg;
    while (a_result == NOTICE_OPEN) {
        if (GetMessageW(&msg, NULL, 0, 0) <= 0) {   /* se cierra el programa: se avisa también al bucle principal */
            PostQuitMessage((int)msg.wParam);
            a_result = NOTICE_LATER;
            break;
        }
        if (IsDialogMessageW(h, &msg)) continue;
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    for (int i = 0; i < wins.n; i++) if (IsWindow(wins.h[i])) EnableWindow(wins.h[i], TRUE);
    DestroyWindow(h);
    PlaySoundW(NULL, NULL, 0);   /* calla el sonido si aún no terminó */
    return a_result;
}

/* temporizador de la ventana principal: refresca el tiempo y, al terminar un período, avisa */
void pomodoro_tick(void)
{
    if (!pomo_tick(&pomo, now_ms())) { refresh(); return; }
    timer_update();
    refresh();
    play(pomo.phase == POMO_STUDY ? POMO_SND_STUDY_END : POMO_SND_REST_END);
    int last = pomo_upcoming(&pomo) == POMO_IDLE;
    int r = notice_show();
    if (r == NOTICE_STOP || last) pomo_stop(&pomo);
    else if (r == NOTICE_NEXT) pomo_next(&pomo, now_ms());
    timer_update();
    if (!IsWindow(g.main)) return;
    refresh();
    /* cerrado sin elegir (Esc o la X): queda esperando y el botón de la ventana empieza lo que sigue */
    if (r == NOTICE_LATER && !last) pomodoro_show();
}

/* ---------- ventana ---------- */

static void summary(void)
{
    char b[200];
    pomo_summary(&pomo_cfg, b, sizeof b);
    set_text_u8(p_summary, b);
}

/* lee un cuadro; con fix escribe en él el valor llevado a sus límites */
static void read_field(int f, int fix)
{
    wchar_t t[16];
    GetWindowTextW(p_field[f], t, 16);
    if (!t[0] && !fix) return;
    *field_value(f) = (int)wcstol(t, NULL, 10);
    pomo_config_fix(&pomo_cfg);
    if (fix) {
        building = 1;
        SetDlgItemInt(g.pomodoro, IDP_FIELD0 + f, (UINT)*field_value(f), FALSE);
        building = 0;
    }
    summary();
    refresh();
}

static void layout(HWND hwnd)
{
    RECT rc;
    GetClientRect(hwnd, &rc);
    int m = S(16), h = S(26), y = m, W = rc.right - 2 * m;
    for (int f = 0; f < F_N; f++) {
        MoveWindow(p_label[f], m, y, S(120), h, TRUE);
        MoveWindow(p_field[f], m + S(120), y, S(62), h, TRUE);
        MoveWindow(p_spin[f], m + S(183), y, S(20), h, TRUE);
        MoveWindow(p_unit[f], m + S(212), y, W - S(212), h, TRUE);
        y += h + S(8);
    }
    MoveWindow(p_summary, m, y, W, S(22), TRUE);
    y += S(34);
    MoveWindow(p_state, m, y, W, S(24), TRUE);
    y += S(26);
    MoveWindow(p_clock, m, y, W, S(46), TRUE);
    y += S(52);
    r_bar = (RECT){ m, y, m + W, y + S(8) };
    y += S(22);
    int bw = (W - 2 * S(8)) / 3;
    MoveWindow(p_start, m, y, bw, S(34), TRUE);
    MoveWindow(p_skip, m + bw + S(8), y, bw, S(34), TRUE);
    MoveWindow(p_stop, m + 2 * (bw + S(8)), y, bw, S(34), TRUE);
    y += S(46);
    MoveWindow(p_note, m, y, W, rc.bottom - m - y, TRUE);
}

void pomodoro_fonts_changed(void)
{
    if (!g.pomodoro) return;
    set_font_tree(g.pomodoro, g.font_ui);
    SendMessageW(p_state, WM_SETFONT, (WPARAM)g.font_button, TRUE);
    SendMessageW(p_clock, WM_SETFONT, (WPARAM)g.font_result, TRUE);
    layout(g.pomodoro);
}

void pomodoro_relabel(void)
{
    if (g.pomodoro) {
        SetWindowTextW(g.pomodoro, TW("Pomodoro — AmazingCalc"));
        for (int f = 0; f < F_N; f++) {
            SetWindowTextW(p_label[f], TW(LABELS[f]));
            SetWindowTextW(p_unit[f], TW(UNITS[f]));
        }
        SetWindowTextW(p_skip, TW("&Saltar período"));
        SetWindowTextW(p_stop, TW("De&tener"));
        set_text_u8(p_note, T("Al terminar cada período suena un aviso (uno para el estudio y otro para el descanso) y el siguiente empieza cuando usted lo acepta. Puede cerrar esta ventana: el tiempo sigue y se ve en el título de la calculadora."));
        summary();
    }
    refresh();
}

static LRESULT CALLBACK pomodoro_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_CREATE: {
        static const int MAXV[F_N] = { POMO_MAX_STUDY, POMO_MAX_REST, POMO_MAX_CYCLES, POMO_MAX_FINAL };
        g.pomodoro = hwnd;
        building = 1;
        for (int f = 0; f < F_N; f++) {
            p_label[f] = child(hwnd, L"STATIC", SS_CENTERIMAGE, IDP_LABEL0 + f, 0);
            p_field[f] = child(hwnd, L"EDIT", WS_TABSTOP | ES_NUMBER | ES_RIGHT | ES_AUTOHSCROLL, IDP_FIELD0 + f, WS_EX_CLIENTEDGE);
            SendMessageW(p_field[f], EM_SETLIMITTEXT, 3, 0);
            p_spin[f] = child(hwnd, UPDOWN_CLASSW, UDS_SETBUDDYINT | UDS_ARROWKEYS | UDS_NOTHOUSANDS, IDP_SPIN0 + f, 0);
            SendMessageW(p_spin[f], UDM_SETBUDDY, (WPARAM)p_field[f], 0);
            SendMessageW(p_spin[f], UDM_SETRANGE32, f == F_FINAL ? 0 : 1, MAXV[f]);
            SendMessageW(p_spin[f], UDM_SETPOS32, 0, *field_value(f));
            p_unit[f] = child(hwnd, L"STATIC", SS_CENTERIMAGE, IDP_UNIT0 + f, 0);
        }
        p_summary = child(hwnd, L"STATIC", SS_NOPREFIX, IDP_SUMMARY, 0);
        p_state = child(hwnd, L"STATIC", SS_NOPREFIX | SS_CENTER, IDP_STATE, 0);
        p_clock = child(hwnd, L"STATIC", SS_NOPREFIX | SS_CENTER | SS_CENTERIMAGE, IDP_CLOCK, 0);
        p_start = child(hwnd, L"BUTTON", WS_TABSTOP | BS_DEFPUSHBUTTON, IDP_START, 0);
        p_skip = child(hwnd, L"BUTTON", WS_TABSTOP, IDP_SKIP, 0);
        p_stop = child(hwnd, L"BUTTON", WS_TABSTOP, IDP_STOP, 0);
        tr_tooltip(p_field[F_STUDY], "Minutos de cada período de estudio.");
        tr_tooltip(p_field[F_REST], "Minutos de cada descanso.");
        tr_tooltip(p_field[F_CYCLES], "Cuántos períodos de estudio hay.");
        tr_tooltip(p_field[F_FINAL], "Minutos del descanso largo al terminar (0: sin descanso final).");
        tr_tooltip(p_start, "Comienza el Pomodoro, o lo pausa y lo continúa.");
        tr_tooltip(p_skip, "Termina ya el período actual y pasa al siguiente.");
        tr_tooltip(p_stop, "Detiene el Pomodoro por completo.");
        p_note = child(hwnd, L"STATIC", SS_NOPREFIX, IDP_NOTE, 0);
        building = 0;
        pomodoro_fonts_changed();
        pomodoro_relabel();
        return 0;
    }
    case WM_SIZE:
        layout(hwnd);
        return 0;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(hwnd, &ps);
        RECT a = r_bar, b = r_bar;
        a.right = b.left = r_bar.left + (int)((r_bar.right - r_bar.left) * pomo_done_part(&pomo, now_ms()));
        HBRUSH done = CreateSolidBrush(TC(g.th->accent)), left = CreateSolidBrush(TC(g.th->border));
        FillRect(dc, &a, done);
        FillRect(dc, &b, left);
        DeleteObject(done);
        DeleteObject(left);
        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_COMMAND: {
        int id = LOWORD(wp), code = HIWORD(wp);
        if (id >= IDP_FIELD0 && id < IDP_FIELD0 + F_N) {
            if (building || pomodoro_active()) return 0;
            if (code == EN_CHANGE) read_field(id - IDP_FIELD0, 0);
            else if (code == EN_KILLFOCUS) read_field(id - IDP_FIELD0, 1);
            return 0;
        }
        switch (id) {
        case IDP_START: case IDOK:
            if (!pomodoro_active()) for (int f = 0; f < F_N; f++) read_field(f, 1);
            main_button();
            break;
        case IDP_SKIP:
            pomo_next(&pomo, now_ms());
            timer_update();
            refresh();
            break;
        case IDP_STOP:
            pomo_stop(&pomo);
            timer_update();
            refresh();
            SetFocus(p_start);   /* Detener queda inactivo: el foco no se pierde */
            break;
        case IDCANCEL: DestroyWindow(hwnd); break;
        }
        return 0;
    }
    case WM_CTLCOLORSTATIC: case WM_CTLCOLOREDIT: case WM_CTLCOLORBTN: {
        LRESULT br = theme_ctlcolor(msg, wp, lp);
        if ((HWND)lp == p_state) SetTextColor((HDC)wp, TC(g.th->accent));
        else if ((HWND)lp == p_note || (HWND)lp == p_summary) SetTextColor((HDC)wp, TC(g.th->dim));
        return br;
    }
    case WM_DPICHANGED: {
        RECT *r = (RECT *)lp;
        SetWindowPos(hwnd, NULL, r->left, r->top, r->right - r->left, r->bottom - r->top, SWP_NOZORDER | SWP_NOACTIVATE);
        return 0;
    }
    case WM_DESTROY:
        g.pomodoro = NULL;
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

void pomodoro_show(void)
{
    if (g.pomodoro) {
        if (IsIconic(g.pomodoro)) ShowWindow(g.pomodoro, SW_RESTORE);
        SetForegroundWindow(g.pomodoro);
        return;
    }
    static int registered;
    if (!registered) {
        WNDCLASSEXW wc = { sizeof wc };
        wc.lpfnWndProc = pomodoro_proc;
        wc.hInstance = g.inst;
        wc.hCursor = LoadCursorW(NULL, (LPCWSTR)IDC_ARROW);
        wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
        wc.lpszClassName = L"AmazingCalcPomodoro";
        wc.hIcon = LoadIconW(g.inst, MAKEINTRESOURCEW(1));
        RegisterClassExW(&wc);
        registered = 1;
    }
    HWND h = CreateWindowExW(0, L"AmazingCalcPomodoro", TW("Pomodoro — AmazingCalc"),
                             WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
                             CW_USEDEFAULT, CW_USEDEFAULT, S(450), S(460), g.main, NULL, g.inst, NULL);
    if (!h) return;
    theme_apply(h);
    ShowWindow(h, SW_SHOWNORMAL);
    SetFocus(p_start);
}
