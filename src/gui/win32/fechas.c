/* fechas.c — calculadora de fechas (Win32).
 *
 * Dos fechas (Desde y Hasta), cada una con día, mes y año, y la diferencia entre ellas en años,
 * meses, semanas y días, más el total de días. Abajo, sumar o restar días, semanas, meses o años
 * a la fecha Desde. El cálculo está en el motor (calc_date_*) y los textos en
 * ../common/calendario.c, compartidos con la versión de Linux. */
#include "gui.h"

#include <stdio.h>
#include <stdlib.h>

#include "calendario.h"

enum {
    IDD_LABEL0 = 100, IDD_DAY0 = 110, IDD_DAYSPIN0 = 120, IDD_MONTH0 = 130, IDD_YEAR0 = 140, IDD_YEARSPIN0 = 150,
    IDD_TODAY0 = 160, IDD_WEEKDAY0 = 170,
    IDD_SWAP = 200, IDD_INCLUDE, IDD_DIFF_LABEL, IDD_DIFF, IDD_TOTAL, IDD_EXTRA, IDD_INSERT,
    IDD_ADD_LABEL, IDD_ADD_N, IDD_ADD_SPIN, IDD_ADD_UNIT, IDD_ADD_RESULT, IDD_ADD_USE
};

typedef struct { int y, m, d; } Date;

static HWND d_label[2], d_day[2], d_dayspin[2], d_month[2], d_year[2], d_yearspin[2], d_today[2], d_weekday[2];
static HWND d_swap, d_include, d_diff_label, d_diff, d_total, d_extra, d_insert;
static HWND d_add_label, d_add_n, d_add_spin, d_add_unit, d_add_result, d_add_use;
static HFONT f_big;
static Date dt[2];                /* lo elegido; se conserva al cerrar la ventana */
static int  include_end, add_n = 30, add_unit, have_dates, building;
static long total_days;          /* total mostrado (para Insertar) */
static Date added;               /* resultado de la suma */
static int  added_ok;

static HWND child(HWND parent, const wchar_t *cls, DWORD style, int id, DWORD ex)
{
    return CreateWindowExW(ex, cls, L"", WS_CHILD | WS_VISIBLE | style, 0, 0, 0, 0, parent,
                           (HMENU)(INT_PTR)id, g.inst, NULL);
}

static void set_text_u8(HWND h, const char *s)
{
    wchar_t *w = u8_to_w(s), old[600];
    GetWindowTextW(h, old, 600);
    if (w && wcscmp(old, w) != 0) SetWindowTextW(h, w);
    free(w);
}

static int field_int(HWND h, int *v)
{
    wchar_t t[16];
    GetWindowTextW(h, t, 16);
    if (!t[0]) return 0;
    wchar_t *end;
    long n = wcstol(t, &end, 10);
    if (*end) return 0;
    *v = (int)n;
    return 1;
}

/* escribe una fecha en sus controles */
static void put_date(int i)
{
    building = 1;
    SetDlgItemInt(g.dates, IDD_DAY0 + i, (UINT)dt[i].d, FALSE);
    SendMessageW(d_month[i], CB_SETCURSEL, (WPARAM)(dt[i].m - 1), 0);
    SetDlgItemInt(g.dates, IDD_YEAR0 + i, (UINT)dt[i].y, FALSE);
    SendMessageW(d_dayspin[i], UDM_SETRANGE32, 1, calc_date_month_days(dt[i].y, dt[i].m));
    SendMessageW(d_dayspin[i], UDM_SETPOS32, 0, dt[i].d);
    SendMessageW(d_yearspin[i], UDM_SETPOS32, 0, dt[i].y);
    building = 0;
}

/* lee una fecha de sus controles; 0 si no es válida */
static int read_date(int i, Date *out)
{
    Date r;
    if (!field_int(d_day[i], &r.d) || !field_int(d_year[i], &r.y)) return 0;
    r.m = (int)SendMessageW(d_month[i], CB_GETCURSEL, 0, 0) + 1;
    if (!calc_date_valid(r.y, r.m, r.d)) return 0;
    *out = r;
    return 1;
}

static void recalc(void)
{
    if (!g.dates || building) return;
    char a[300], b[200], e[200];
    int ok[2];
    for (int i = 0; i < 2; i++) {
        ok[i] = read_date(i, &dt[i]);
        if (ok[i]) {
            cal_long_date(dt[i].y, dt[i].m, dt[i].d, 1, a, sizeof a);
            set_text_u8(d_weekday[i], a);
        } else {
            set_text_u8(d_weekday[i], T("Fecha no válida"));
        }
        /* el día máximo depende del mes y del año */
        int y, m = (int)SendMessageW(d_month[i], CB_GETCURSEL, 0, 0) + 1;
        if (field_int(d_year[i], &y) && y >= CALC_DATE_MIN_YEAR && y <= CALC_DATE_MAX_YEAR && m >= 1)
            SendMessageW(d_dayspin[i], UDM_SETRANGE32, 1, calc_date_month_days(y, m));
    }
    if (ok[0] && ok[1]) {
        CalcDateDiff r;
        cal_diff(dt[0].y, dt[0].m, dt[0].d, dt[1].y, dt[1].m, dt[1].d, include_end, &r);
        cal_diff_text(&r, a, sizeof a);
        if (r.sign < 0 && r.total) {
            size_t n = strlen(a);
            snprintf(a + n, sizeof a - n, " %s", T("(atrás)"));
        }
        set_text_u8(d_diff, a);
        cal_total_text(&r, b, sizeof b, e, sizeof e);
        snprintf(a, sizeof a, T("Total: %s"), b);
        set_text_u8(d_total, a);
        set_text_u8(d_extra, e);
        total_days = r.sign * r.total;
        EnableWindow(d_insert, TRUE);
    } else {
        set_text_u8(d_diff, T("Revise las fechas: el día debe existir en ese mes y el año ir de 1 a 9999."));
        set_text_u8(d_total, "");
        set_text_u8(d_extra, "");
        EnableWindow(d_insert, FALSE);
    }

    /* sumar o restar a la fecha Desde */
    added_ok = 0;
    int n;
    add_unit = (int)SendMessageW(d_add_unit, CB_GETCURSEL, 0, 0);
    if (add_unit < 0) add_unit = 0;
    if (ok[0] && field_int(d_add_n, &n)) {
        add_n = n;
        added_ok = calc_date_add(dt[0].y, dt[0].m, dt[0].d, n, (CalcDateUnit)add_unit, &added.y, &added.m, &added.d);
    }
    if (added_ok) {
        cal_long_date(added.y, added.m, added.d, 1, b, sizeof b);
        snprintf(a, sizeof a, "= %s", b);
        set_text_u8(d_add_result, a);
    } else {
        set_text_u8(d_add_result, ok[0] ? T("= fuera del calendario (años 1 a 9999)") : "");
    }
    EnableWindow(d_add_use, added_ok);
    have_dates = 1;
}

static void fill_combos(void)
{
    building = 1;
    for (int i = 0; i < 2; i++) {
        int sel = (int)SendMessageW(d_month[i], CB_GETCURSEL, 0, 0);
        SendMessageW(d_month[i], CB_RESETCONTENT, 0, 0);
        for (int m = 1; m <= 12; m++) {
            wchar_t *w = u8_to_w(cal_month_name(m));
            SendMessageW(d_month[i], CB_ADDSTRING, 0, (LPARAM)(w ? w : L""));
            free(w);
        }
        SendMessageW(d_month[i], CB_SETCURSEL, (WPARAM)(sel >= 0 ? sel : dt[i].m - 1), 0);
    }
    static const char *const UNITS[] = { "días", "semanas", "meses", "años" };
    int sel = (int)SendMessageW(d_add_unit, CB_GETCURSEL, 0, 0);
    SendMessageW(d_add_unit, CB_RESETCONTENT, 0, 0);
    for (int u = 0; u < 4; u++) SendMessageW(d_add_unit, CB_ADDSTRING, 0, (LPARAM)TW(UNITS[u]));
    SendMessageW(d_add_unit, CB_SETCURSEL, (WPARAM)(sel >= 0 ? sel : add_unit), 0);
    building = 0;
}

static void layout(HWND hwnd)
{
    RECT rc;
    GetClientRect(hwnd, &rc);
    int m = S(16), h = S(26), W = rc.right - 2 * m, y = m;
    for (int i = 0; i < 2; i++) {
        int x = m;
        MoveWindow(d_label[i], x, y, S(64), h, TRUE);
        x += S(64);
        MoveWindow(d_day[i], x, y, S(44), h, TRUE);
        MoveWindow(d_dayspin[i], x + S(44), y, S(18), h, TRUE);
        x += S(68);
        MoveWindow(d_month[i], x, y, S(130), S(300), TRUE);
        x += S(136);
        MoveWindow(d_year[i], x, y, S(58), h, TRUE);
        MoveWindow(d_yearspin[i], x + S(58), y, S(18), h, TRUE);
        x += S(84);
        MoveWindow(d_today[i], x, y, m + W - x, h, TRUE);
        y += h + S(2);
        MoveWindow(d_weekday[i], m + S(64), y, W - S(64), S(22), TRUE);
        y += S(30);
    }
    MoveWindow(d_swap, m + S(64), y, S(150), h, TRUE);
    MoveWindow(d_include, m + S(226), y, W - S(226), h, TRUE);
    y += h + S(18);
    MoveWindow(d_diff_label, m, y, W, S(20), TRUE);
    y += S(22);
    MoveWindow(d_diff, m, y, W, S(50), TRUE);
    y += S(52);
    MoveWindow(d_total, m, y, W, S(30), TRUE);
    y += S(30);
    MoveWindow(d_extra, m, y, W, S(22), TRUE);
    y += S(28);
    MoveWindow(d_insert, m, y, S(250), S(30), TRUE);
    y += S(46);
    MoveWindow(d_add_label, m, y, W, S(22), TRUE);
    y += S(26);
    MoveWindow(d_add_n, m, y, S(70), h, TRUE);
    MoveWindow(d_add_spin, m + S(70), y, S(18), h, TRUE);
    MoveWindow(d_add_unit, m + S(96), y, S(110), S(200), TRUE);
    MoveWindow(d_add_use, m + W - S(140), y, S(140), h, TRUE);
    y += h + S(4);
    MoveWindow(d_add_result, m, y, W, S(22), TRUE);
}

void dates_fonts_changed(void)
{
    if (!g.dates) return;
    set_font_tree(g.dates, g.font_ui);
    if (f_big) DeleteObject(f_big);
    f_big = CreateFontW(-MulDiv(13, (int)g.dpi, 72), 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                        OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    SendMessageW(d_diff, WM_SETFONT, (WPARAM)f_big, TRUE);
    SendMessageW(d_total, WM_SETFONT, (WPARAM)f_big, TRUE);
    layout(g.dates);
}

void dates_relabel(void)
{
    if (!g.dates) return;
    SetWindowTextW(g.dates, TW("Calculadora de fechas — AmazingCalc"));
    SetWindowTextW(d_label[0], TW("&Desde:"));
    SetWindowTextW(d_label[1], TW("&Hasta:"));
    SetWindowTextW(d_today[0], TW("H&oy"));
    SetWindowTextW(d_today[1], TW("Ho&y"));
    SetWindowTextW(d_swap, TW("⇅ &Intercambiar"));
    SetWindowTextW(d_include, TW("Contar también el ú&ltimo día"));
    SetWindowTextW(d_diff_label, TW("Diferencia:"));
    SetWindowTextW(d_insert, TW("I&nsertar el total en la calculadora"));
    SetWindowTextW(d_add_label, TW("Sumar a la fecha Desde (con signo menos, restar):"));
    SetWindowTextW(d_add_use, TW("&Poner en Hasta"));
    fill_combos();
    recalc();
}

static LRESULT CALLBACK dates_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_CREATE: {
        g.dates = hwnd;
        building = 1;
        if (!have_dates) {   /* la primera vez: de hoy al 1 de enero del año que viene */
            calc_date_today(&dt[0].y, &dt[0].m, &dt[0].d);
            dt[1] = (Date){ dt[0].y < CALC_DATE_MAX_YEAR ? dt[0].y + 1 : dt[0].y, 1, 1 };
        }
        for (int i = 0; i < 2; i++) {
            d_label[i] = child(hwnd, L"STATIC", SS_CENTERIMAGE, IDD_LABEL0 + i, 0);
            d_day[i] = child(hwnd, L"EDIT", WS_TABSTOP | ES_NUMBER | ES_RIGHT, IDD_DAY0 + i, WS_EX_CLIENTEDGE);
            SendMessageW(d_day[i], EM_SETLIMITTEXT, 2, 0);
            d_dayspin[i] = child(hwnd, UPDOWN_CLASSW, UDS_SETBUDDYINT | UDS_ARROWKEYS | UDS_NOTHOUSANDS | UDS_WRAP, IDD_DAYSPIN0 + i, 0);
            SendMessageW(d_dayspin[i], UDM_SETBUDDY, (WPARAM)d_day[i], 0);
            d_month[i] = child(hwnd, L"COMBOBOX", WS_TABSTOP | WS_VSCROLL | CBS_DROPDOWNLIST, IDD_MONTH0 + i, 0);
            d_year[i] = child(hwnd, L"EDIT", WS_TABSTOP | ES_NUMBER | ES_RIGHT, IDD_YEAR0 + i, WS_EX_CLIENTEDGE);
            SendMessageW(d_year[i], EM_SETLIMITTEXT, 4, 0);
            d_yearspin[i] = child(hwnd, UPDOWN_CLASSW, UDS_SETBUDDYINT | UDS_ARROWKEYS | UDS_NOTHOUSANDS, IDD_YEARSPIN0 + i, 0);
            SendMessageW(d_yearspin[i], UDM_SETBUDDY, (WPARAM)d_year[i], 0);
            SendMessageW(d_yearspin[i], UDM_SETRANGE32, CALC_DATE_MIN_YEAR, CALC_DATE_MAX_YEAR);
            d_today[i] = child(hwnd, L"BUTTON", WS_TABSTOP, IDD_TODAY0 + i, 0);
            d_weekday[i] = child(hwnd, L"STATIC", SS_NOPREFIX, IDD_WEEKDAY0 + i, 0);
        }
        d_swap = child(hwnd, L"BUTTON", WS_TABSTOP, IDD_SWAP, 0);
        d_include = child(hwnd, L"BUTTON", WS_TABSTOP | BS_AUTOCHECKBOX, IDD_INCLUDE, 0);
        SendMessageW(d_include, BM_SETCHECK, include_end ? BST_CHECKED : BST_UNCHECKED, 0);
        d_diff_label = child(hwnd, L"STATIC", SS_NOPREFIX, IDD_DIFF_LABEL, 0);
        d_diff = child(hwnd, L"STATIC", SS_NOPREFIX, IDD_DIFF, 0);
        d_total = child(hwnd, L"STATIC", SS_NOPREFIX, IDD_TOTAL, 0);
        d_extra = child(hwnd, L"STATIC", SS_NOPREFIX, IDD_EXTRA, 0);
        d_insert = child(hwnd, L"BUTTON", WS_TABSTOP, IDD_INSERT, 0);
        d_add_label = child(hwnd, L"STATIC", SS_NOPREFIX, IDD_ADD_LABEL, 0);
        d_add_n = child(hwnd, L"EDIT", WS_TABSTOP | ES_RIGHT, IDD_ADD_N, WS_EX_CLIENTEDGE);
        SendMessageW(d_add_n, EM_SETLIMITTEXT, 8, 0);
        d_add_spin = child(hwnd, UPDOWN_CLASSW, UDS_SETBUDDYINT | UDS_ARROWKEYS | UDS_NOTHOUSANDS, IDD_ADD_SPIN, 0);
        SendMessageW(d_add_spin, UDM_SETBUDDY, (WPARAM)d_add_n, 0);
        SendMessageW(d_add_spin, UDM_SETRANGE32, -3650000, 3650000);
        SendMessageW(d_add_spin, UDM_SETPOS32, 0, add_n);
        d_add_unit = child(hwnd, L"COMBOBOX", WS_TABSTOP | CBS_DROPDOWNLIST, IDD_ADD_UNIT, 0);
        d_add_result = child(hwnd, L"STATIC", SS_NOPREFIX, IDD_ADD_RESULT, 0);
        d_add_use = child(hwnd, L"BUTTON", WS_TABSTOP, IDD_ADD_USE, 0);
        for (int i = 0; i < 2; i++) {
            tr_tooltip(d_day[i], "Día del mes.");
            tr_tooltip(d_month[i], "Mes.");
            tr_tooltip(d_year[i], "Año.");
            tr_tooltip(d_today[i], "Pone la fecha de hoy.");
        }
        tr_tooltip(d_swap, "Intercambia las fechas Desde y Hasta.");
        tr_tooltip(d_include, "Cuenta el día final como un día más (por ejemplo, para días de vacaciones).");
        tr_tooltip(d_insert, "Escribe el total de días en la calculadora.");
        tr_tooltip(d_add_n, "Cantidad que se suma a la fecha Desde; con signo menos, se resta.");
        tr_tooltip(d_add_unit, "Días, semanas, meses o años.");
        tr_tooltip(d_add_use, "Pone la fecha calculada en Hasta.");
        fill_combos();
        put_date(0);
        put_date(1);
        SetDlgItemInt(hwnd, IDD_ADD_N, (UINT)add_n, TRUE);
        building = 0;
        dates_fonts_changed();
        dates_relabel();
        return 0;
    }
    case WM_SIZE:
        layout(hwnd);
        return 0;
    case WM_COMMAND: {
        int id = LOWORD(wp), code = HIWORD(wp);
        if (building) return 0;
        if ((id >= IDD_DAY0 && id < IDD_DAY0 + 2) || (id >= IDD_YEAR0 && id < IDD_YEAR0 + 2) || id == IDD_ADD_N) {
            if (code == EN_CHANGE) recalc();
            else if (code == EN_KILLFOCUS && id != IDD_ADD_N) {   /* un día que no existe pasa al último del mes */
                int i = id >= IDD_YEAR0 ? id - IDD_YEAR0 : id - IDD_DAY0, d, y;
                int m = (int)SendMessageW(d_month[i], CB_GETCURSEL, 0, 0) + 1;
                if (field_int(d_year[i], &y) && y >= CALC_DATE_MIN_YEAR && y <= CALC_DATE_MAX_YEAR && field_int(d_day[i], &d)) {
                    int last = calc_date_month_days(y, m);
                    dt[i] = (Date){ y, m, d < 1 ? 1 : d > last ? last : d };
                    put_date(i);
                    recalc();
                }
            }
            return 0;
        }
        if ((id >= IDD_MONTH0 && id < IDD_MONTH0 + 2) || id == IDD_ADD_UNIT) {
            if (code == CBN_SELCHANGE) {
                if (id != IDD_ADD_UNIT) {   /* 31 de enero -> febrero: el último día de febrero */
                    int i = id - IDD_MONTH0, d, y;
                    int m = (int)SendMessageW(d_month[i], CB_GETCURSEL, 0, 0) + 1;
                    if (field_int(d_year[i], &y) && y >= CALC_DATE_MIN_YEAR && y <= CALC_DATE_MAX_YEAR && field_int(d_day[i], &d)
                        && d > calc_date_month_days(y, m)) {
                        dt[i] = (Date){ y, m, calc_date_month_days(y, m) };
                        put_date(i);
                    }
                }
                recalc();
            }
            return 0;
        }
        switch (id) {
        case IDD_TODAY0: case IDD_TODAY0 + 1: {
            int i = id - IDD_TODAY0;
            calc_date_today(&dt[i].y, &dt[i].m, &dt[i].d);
            put_date(i);
            recalc();
            break;
        }
        case IDD_SWAP: {
            Date a, b;
            if (read_date(0, &a) && read_date(1, &b)) {
                dt[0] = b;
                dt[1] = a;
                put_date(0);
                put_date(1);
                recalc();
            }
            break;
        }
        case IDD_INCLUDE:
            include_end = SendMessageW(d_include, BM_GETCHECK, 0, 0) == BST_CHECKED;
            recalc();
            break;
        case IDD_INSERT: {
            wchar_t t[32];
            _snwprintf(t, 32, L"%ld", total_days);
            t[31] = 0;
            app_insert(t);
            break;
        }
        case IDD_ADD_USE: case IDOK:
            if (added_ok) {
                dt[1] = added;
                put_date(1);
                recalc();
            }
            break;
        case IDCANCEL: DestroyWindow(hwnd); break;
        }
        return 0;
    }
    case WM_CTLCOLORSTATIC: case WM_CTLCOLOREDIT: case WM_CTLCOLORBTN: {
        LRESULT br = theme_ctlcolor(msg, wp, lp);
        HWND h = (HWND)lp;
        if (h == d_diff || h == d_total) SetTextColor((HDC)wp, TC(g.th->accent));
        else if (h == d_weekday[0] || h == d_weekday[1] || h == d_extra || h == d_diff_label || h == d_add_result)
            SetTextColor((HDC)wp, TC(g.th->dim));
        return br;
    }
    case WM_DPICHANGED: {
        RECT *r = (RECT *)lp;
        SetWindowPos(hwnd, NULL, r->left, r->top, r->right - r->left, r->bottom - r->top, SWP_NOZORDER | SWP_NOACTIVATE);
        return 0;
    }
    case WM_DESTROY:
        g.dates = NULL;
        if (f_big) DeleteObject(f_big);
        f_big = NULL;
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

void dates_show(void)
{
    if (g.dates) {
        if (IsIconic(g.dates)) ShowWindow(g.dates, SW_RESTORE);
        SetForegroundWindow(g.dates);
        return;
    }
    static int registered;
    if (!registered) {
        WNDCLASSEXW wc = { sizeof wc };
        wc.lpfnWndProc = dates_proc;
        wc.hInstance = g.inst;
        wc.hCursor = LoadCursorW(NULL, (LPCWSTR)IDC_ARROW);
        wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
        wc.lpszClassName = L"AmazingCalcDates";
        wc.hIcon = LoadIconW(g.inst, MAKEINTRESOURCEW(1));
        RegisterClassExW(&wc);
        registered = 1;
    }
    HWND h = CreateWindowExW(0, L"AmazingCalcDates", TW("Calculadora de fechas — AmazingCalc"),
                             WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
                             CW_USEDEFAULT, CW_USEDEFAULT, S(500), S(490), g.main, NULL, g.inst, NULL);
    if (!h) return;
    theme_apply(h);
    ShowWindow(h, SW_SHOWNORMAL);
    SetFocus(d_day[0]);
}
