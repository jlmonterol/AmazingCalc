/* tasa.c — cuadro "Tasa de interés y porcentajes" (Win32): la tecla Tasa… del modo Finanzas y
 * Herramientas > Tasa de interés y porcentajes.
 *
 * Lo que se escribe aquí son los valores por omisión de los cálculos financieros: la tasa
 * (tasa_periodo() en las teclas pago, VA, VF...), el tipo de pago de pmt, pv, fv... cuando no se
 * escribe, y los porcentajes de +Imp, M/U y D/C. Los cambios se aplican al momento si son
 * válidos y se guardan con la configuración. Las listas y el resumen están en
 * ../common/tasacuadro.c; las conversiones, en el motor (src/core/tasas.c). */
#include "gui.h"
#include "tasacuadro.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum {
    IDR_LRATE = 100, IDR_RATE, IDR_URATE, IDR_LKIND, IDR_KIND, IDR_LCOMP, IDR_COMP, IDR_LPPY, IDR_PPY,
    IDR_LADV, IDR_ADV, IDR_LTIMING, IDR_TIMING, IDR_SPCT, IDR_LTAX, IDR_TAX, IDR_UTAX,
    IDR_LMU, IDR_MU, IDR_UMU, IDR_MUBASE, IDR_LDC, IDR_DC, IDR_UDC, IDR_SUMMARY, IDR_INSERT,
    IDR_DEFAULTS, IDR_CLOSE, IDR_SRATE
};

static HWND r_lrate, r_rate, r_urate, r_lkind, r_kind, r_lcomp, r_comp, r_lppy, r_ppy, r_ladv, r_adv;
static HWND r_ltiming, r_timing, r_spct, r_ltax, r_tax, r_utax, r_lmu, r_mu, r_umu, r_mubase;
static HWND r_ldc, r_dc, r_udc, r_summary, r_insert, r_defaults, r_close, r_srate;
static int  building;   /* 1 mientras se crean o llenan los controles */
static int  r_valid;    /* 1 si lo escrito es válido (y ya está en el motor) */

static HWND child(HWND parent, const wchar_t *cls, const wchar_t *text, DWORD style, int id, DWORD ex)
{
    return CreateWindowExW(ex, cls, text, WS_CHILD | WS_VISIBLE | style, 0, 0, 0, 0, parent,
                           (HMENU)(INT_PTR)id, g.inst, NULL);
}

static void set_text_u8(HWND h, const char *s)
{
    wchar_t *w = u8_to_w(s);
    SetWindowTextW(h, w ? w : L"");
    free(w);
}

static void combo_fill(HWND cb, const char *(*name)(int), int n, int sel)
{
    SendMessageW(cb, CB_RESETCONTENT, 0, 0);
    for (int i = 0; i < n; i++) SendMessageW(cb, CB_ADDSTRING, 0, (LPARAM)TW(name(i)));
    SendMessageW(cb, CB_SETCURSEL, (WPARAM)sel, 0);
}

/* la lista de pagos por año no tiene "Continua" (la última de FIN_FREQ) */
static const char *ppy_name(int i) { return fin_freq_name(i); }

static int combo_sel(HWND cb)
{
    int i = (int)SendMessageW(cb, CB_GETCURSEL, 0, 0);
    return i < 0 ? 0 : i;
}

static void set_pct(HWND h, double v)
{
    char buf[48];
    fin_format_pct(v, buf, sizeof buf);
    set_text_u8(h, buf);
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
    SendMessageW(r_kind, CB_SETCURSEL, (WPARAM)f.kind, 0);
    int ci = fin_freq_index(f.comp), pi = fin_freq_index(f.ppy);
    SendMessageW(r_comp, CB_SETCURSEL, (WPARAM)(ci < 0 ? 5 : ci), 0);
    SendMessageW(r_ppy, CB_SETCURSEL, (WPARAM)(pi < 0 || pi >= FIN_NFREQ - 1 ? 5 : pi), 0);
    SendMessageW(r_adv, CB_SETCURSEL, (WPARAM)f.advance, 0);
    SendMessageW(r_timing, CB_SETCURSEL, (WPARAM)f.pay_begin, 0);
    SendMessageW(r_mubase, CB_SETCURSEL, (WPARAM)f.markup_on_price, 0);
    building = 0;
}

/* lee los controles; 0 si un número no se entiende (bad: el control) */
static int read_fields(CalcFin *f, HWND *bad)
{
    calc_get_fin(g.calc, f);
    struct { HWND h; double *v; } nums[] = { { r_rate, &f->rate }, { r_tax, &f->tax }, { r_mu, &f->markup }, { r_dc, &f->discount } };
    for (size_t i = 0; i < sizeof nums / sizeof nums[0]; i++) {
        char *s = window_text_u8(nums[i].h);
        int ok = s && fin_parse_pct(s, nums[i].v);
        free(s);
        if (!ok) { *bad = nums[i].h; return 0; }
    }
    f->kind = combo_sel(r_kind);
    f->comp = FIN_FREQ[combo_sel(r_comp)];
    f->ppy = FIN_FREQ[combo_sel(r_ppy)];
    f->advance = combo_sel(r_adv);
    f->pay_begin = combo_sel(r_timing);
    f->markup_on_price = combo_sel(r_mubase);
    return 1;
}

/* aplica lo escrito si es válido y muestra el resumen (o el motivo por el que no vale) */
static void apply(void)
{
    if (building || !r_summary) return;
    CalcFin f;
    HWND bad = NULL;
    char text[600];
    if (!read_fields(&f, &bad)) {
        snprintf(text, sizeof text, "%s", T("Escriba un número (con punto o coma decimal)."));
        r_valid = 0;
    } else {
        char err[200];
        if (!fin_summary(&f, text, sizeof text)) r_valid = 0;                          /* el motivo, en text */
        else if (!calc_set_fin(g.calc, &f, err, sizeof err)) { r_valid = 0; snprintf(text, sizeof text, "%s", err); }
        else r_valid = 1;
    }
    /* la capitalización sólo cuenta para la tasa nominal */
    EnableWindow(r_comp, combo_sel(r_kind) == FIN_RATE_NOMINAL);
    set_text_u8(r_summary, text);
    InvalidateRect(r_summary, NULL, TRUE);
}

static void layout(HWND hwnd)
{
    RECT rc;
    GetClientRect(hwnd, &rc);
    int W = rc.right, m = S(14), h = S(26), gap = S(8), lw = S(190), fw = W - 2 * m - lw;
    int x = m, y = m;
    MoveWindow(r_srate, x, y, W - 2 * m, h, TRUE);
    y += h + S(2);
    MoveWindow(r_lrate, x, y, lw, h, TRUE);
    MoveWindow(r_rate, x + lw, y, S(110), h, TRUE);
    MoveWindow(r_urate, x + lw + S(116), y, S(30), h, TRUE);
    y += h + gap;
    struct { HWND l, f; } rows[] = { { r_lkind, r_kind }, { r_lcomp, r_comp }, { r_lppy, r_ppy }, { r_ladv, r_adv }, { r_ltiming, r_timing } };
    for (size_t i = 0; i < sizeof rows / sizeof rows[0]; i++) {
        MoveWindow(rows[i].l, x, y, lw, h, TRUE);
        MoveWindow(rows[i].f, x + lw, y, fw, S(320), TRUE);
        y += h + gap;
    }
    y += S(6);
    MoveWindow(r_spct, x, y, W - 2 * m, h, TRUE);
    y += h + S(2);
    HWND pr[][3] = { { r_ltax, r_tax, r_utax }, { r_lmu, r_mu, r_umu }, { r_ldc, r_dc, r_udc } };
    for (int i = 0; i < 3; i++) {
        MoveWindow(pr[i][0], x, y, lw, h, TRUE);
        MoveWindow(pr[i][1], x + lw, y, S(110), h, TRUE);
        MoveWindow(pr[i][2], x + lw + S(116), y, S(30), h, TRUE);
        if (i == 1) MoveWindow(r_mubase, x + lw + S(150), y, fw - S(150), S(200), TRUE);
        y += h + gap;
    }
    y += S(6);
    int bh = S(30), sh = rc.bottom - y - m - bh - gap;
    MoveWindow(r_summary, x, y, W - 2 * m, sh > S(60) ? sh : S(60), TRUE);
    int by = rc.bottom - m - bh;
    MoveWindow(r_insert, x, by, S(220), bh, TRUE);
    MoveWindow(r_defaults, x + S(226), by, S(170), bh, TRUE);
    MoveWindow(r_close, W - m - S(110), by, S(110), bh, TRUE);
}

void rate_fonts_changed(void)
{
    if (!g.rate) return;
    set_font_tree(g.rate, g.font_ui);
    SendMessageW(r_srate, WM_SETFONT, (WPARAM)g.font_button, TRUE);
    SendMessageW(r_spct, WM_SETFONT, (WPARAM)g.font_button, TRUE);
    layout(g.rate);
}

void rate_relabel(void)
{
    if (!g.rate) return;
    building = 1;
    SetWindowTextW(g.rate, TW("Tasa de interés y porcentajes — AmazingCalc"));
    SetWindowTextW(r_srate, TW("Tasa de interés"));
    SetWindowTextW(r_lrate, TW("&Tasa:"));
    SetWindowTextW(r_lkind, TW("&Clase de tasa:"));
    SetWindowTextW(r_lcomp, TW("Ca&pitalización:"));
    SetWindowTextW(r_lppy, TW("Pa&gos por año:"));
    SetWindowTextW(r_ladv, TW("&Modalidad:"));
    SetWindowTextW(r_ltiming, TW("&Los pagos son:"));
    SetWindowTextW(r_spct, TW("Porcentajes"));
    SetWindowTextW(r_ltax, TW("&Impuesto (TAX):"));
    SetWindowTextW(r_lmu, TW("Ma&rgen (M/U):"));
    SetWindowTextW(r_ldc, TW("&Descuento (D/C):"));
    SetWindowTextW(r_insert, TW("I&nsertar tasa_periodo()"));
    SetWindowTextW(r_defaults, TW("&Valores por omisión"));
    SetWindowTextW(r_close, TW("Cerrar"));
    combo_fill(r_kind, fin_kind_name, 3, 0);
    combo_fill(r_comp, fin_freq_name, FIN_NFREQ, 0);
    combo_fill(r_ppy, ppy_name, FIN_NFREQ - 1, 0);
    combo_fill(r_adv, fin_advance_name, 2, 0);
    combo_fill(r_timing, fin_timing_name, 2, 0);
    combo_fill(r_mubase, fin_markup_base_name, 2, 0);
    fill_from_engine();
    building = 0;
    apply();
}

static LRESULT CALLBACK rate_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_CREATE: {
        g.rate = hwnd;
        building = 1;
        const DWORD ST = SS_CENTERIMAGE, ED = WS_TABSTOP | ES_AUTOHSCROLL | ES_RIGHT, CB = WS_TABSTOP | WS_VSCROLL | CBS_DROPDOWNLIST;
        r_srate   = child(hwnd, L"STATIC", L"", ST, IDR_SRATE, 0);
        r_lrate   = child(hwnd, L"STATIC", L"", ST, IDR_LRATE, 0);
        r_rate    = child(hwnd, L"EDIT", L"", ED, IDR_RATE, WS_EX_CLIENTEDGE);
        r_urate   = child(hwnd, L"STATIC", L"%", ST, IDR_URATE, 0);
        r_lkind   = child(hwnd, L"STATIC", L"", ST, IDR_LKIND, 0);
        r_kind    = child(hwnd, L"COMBOBOX", NULL, CB, IDR_KIND, 0);
        r_lcomp   = child(hwnd, L"STATIC", L"", ST, IDR_LCOMP, 0);
        r_comp    = child(hwnd, L"COMBOBOX", NULL, CB, IDR_COMP, 0);
        r_lppy    = child(hwnd, L"STATIC", L"", ST, IDR_LPPY, 0);
        r_ppy     = child(hwnd, L"COMBOBOX", NULL, CB, IDR_PPY, 0);
        r_ladv    = child(hwnd, L"STATIC", L"", ST, IDR_LADV, 0);
        r_adv     = child(hwnd, L"COMBOBOX", NULL, CB, IDR_ADV, 0);
        r_ltiming = child(hwnd, L"STATIC", L"", ST, IDR_LTIMING, 0);
        r_timing  = child(hwnd, L"COMBOBOX", NULL, CB, IDR_TIMING, 0);
        r_spct    = child(hwnd, L"STATIC", L"", ST, IDR_SPCT, 0);
        r_ltax    = child(hwnd, L"STATIC", L"", ST, IDR_LTAX, 0);
        r_tax     = child(hwnd, L"EDIT", L"", ED, IDR_TAX, WS_EX_CLIENTEDGE);
        r_utax    = child(hwnd, L"STATIC", L"%", ST, IDR_UTAX, 0);
        r_lmu     = child(hwnd, L"STATIC", L"", ST, IDR_LMU, 0);
        r_mu      = child(hwnd, L"EDIT", L"", ED, IDR_MU, WS_EX_CLIENTEDGE);
        r_umu     = child(hwnd, L"STATIC", L"%", ST, IDR_UMU, 0);
        r_mubase  = child(hwnd, L"COMBOBOX", NULL, CB, IDR_MUBASE, 0);
        r_ldc     = child(hwnd, L"STATIC", L"", ST, IDR_LDC, 0);
        r_dc      = child(hwnd, L"EDIT", L"", ED, IDR_DC, WS_EX_CLIENTEDGE);
        r_udc     = child(hwnd, L"STATIC", L"%", ST, IDR_UDC, 0);
        r_summary = child(hwnd, L"STATIC", L"", SS_NOPREFIX, IDR_SUMMARY, 0);
        r_insert  = child(hwnd, L"BUTTON", L"", WS_TABSTOP, IDR_INSERT, 0);
        r_defaults= child(hwnd, L"BUTTON", L"", WS_TABSTOP, IDR_DEFAULTS, 0);
        r_close   = child(hwnd, L"BUTTON", L"", WS_TABSTOP | BS_DEFPUSHBUTTON, IDR_CLOSE, 0);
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
        tr_tooltip(r_insert, "Escribe tasa_periodo() en la calculadora: la tasa por período de pago del cuadro.");
        tr_tooltip(r_defaults, "Vuelve a 12 % nominal mes vencido, pagos al final, sin impuesto, margen ni descuento.");
        building = 0;
        rate_fonts_changed();
        rate_relabel();
        return 0;
    }
    case WM_SIZE:
        layout(hwnd);
        return 0;
    case WM_GETMINMAXINFO: {
        MINMAXINFO *mm = (MINMAXINFO *)lp;
        mm->ptMinTrackSize.x = S(560);
        mm->ptMinTrackSize.y = S(620);
        return 0;
    }
    case WM_COMMAND: {
        int id = LOWORD(wp), code = HIWORD(wp);
        if (building) return 0;
        switch (id) {
        case IDR_RATE: case IDR_TAX: case IDR_MU: case IDR_DC:
            if (code == EN_CHANGE) apply();
            break;
        case IDR_KIND: case IDR_COMP: case IDR_PPY: case IDR_ADV: case IDR_TIMING: case IDR_MUBASE:
            if (code == CBN_SELCHANGE) apply();
            break;
        case IDR_INSERT:
            SetForegroundWindow(g.main);
            app_insert(TW("tasa_periodo()"));   /* period_rate() en inglés */
            break;
        case IDR_DEFAULTS: {
            CalcFin f;
            calc_fin_default(&f);
            calc_set_fin(g.calc, &f, NULL, 0);
            fill_from_engine();
            apply();
            break;
        }
        case IDR_CLOSE: case IDCANCEL: case IDOK:
            DestroyWindow(hwnd);
            break;
        }
        return 0;
    }
    case WM_CTLCOLORSTATIC: case WM_CTLCOLOREDIT: case WM_CTLCOLORLISTBOX: case WM_CTLCOLORBTN: {
        LRESULT br = theme_ctlcolor(msg, wp, lp);
        HWND c = (HWND)lp;
        if (c == r_srate || c == r_spct || (c == r_summary && r_valid)) SetTextColor((HDC)wp, TC(g.th->accent));
        else if (c == r_summary) SetTextColor((HDC)wp, TC(g.th->error));
        return br;
    }
    case WM_DPICHANGED: {
        RECT *r = (RECT *)lp;
        SetWindowPos(hwnd, NULL, r->left, r->top, r->right - r->left, r->bottom - r->top, SWP_NOZORDER | SWP_NOACTIVATE);
        return 0;
    }
    case WM_DESTROY:
        g.rate = NULL;
        r_summary = NULL;
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

void rate_show(void)
{
    if (g.rate) {
        if (IsIconic(g.rate)) ShowWindow(g.rate, SW_RESTORE);
        SetForegroundWindow(g.rate);
        return;
    }
    static int registered;
    if (!registered) {
        WNDCLASSEXW wc = { sizeof wc };
        wc.lpfnWndProc = rate_proc;
        wc.hInstance = g.inst;
        wc.hCursor = LoadCursorW(NULL, (LPCWSTR)IDC_ARROW);
        wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
        wc.lpszClassName = L"AmazingCalcRate";
        wc.hIcon = LoadIconW(g.inst, MAKEINTRESOURCEW(1));
        RegisterClassExW(&wc);
        registered = 1;
    }
    HWND h = CreateWindowExW(0, L"AmazingCalcRate", TW("Tasa de interés y porcentajes — AmazingCalc"),
                             WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT, S(620), S(680),
                             g.main, NULL, g.inst, NULL);
    if (!h) return;
    theme_apply(h);
    ShowWindow(h, SW_SHOWNORMAL);
    SetFocus(r_rate);
}
