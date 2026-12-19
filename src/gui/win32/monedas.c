/* monedas.c — ventana "Conversión de monedas" (Win32) y actualización de las tasas.
 *
 * Arriba se escribe la cantidad y se eligen las monedas de origen y destino (⇄ las cambia); se ve
 * el resultado, la tasa y su fecha. Abajo, una lista con todas las monedas (las favoritas primero)
 * que se puede buscar por código o nombre y que muestra cuánto es la cantidad en cada una.
 * "Actualizar tasas" baja las del día en otro hilo (red.c) y las guarda en la tabla currencies.
 * Lo común (descarga, preferencias, búsqueda) está en ../common/monedas.c. */
#include "gui.h"
#include "monedas.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum {
    IDY_LAMOUNT = 100, IDY_AMOUNT, IDY_LFROM, IDY_FROM, IDY_SWAP, IDY_LTO, IDY_TO, IDY_RESULT, IDY_RATE,
    IDY_LSEARCH, IDY_SEARCH, IDY_FAVONLY, IDY_LIST, IDY_FAV, IDY_SETFROM, IDY_SETTO, IDY_INSRES, IDY_INSFN,
    IDY_UPDATE, IDY_STATUS, IDY_CLOSE
};

static HWND m_lamount, m_amount, m_lfrom, m_from, m_swap, m_lto, m_to, m_result, m_rate;
static HWND m_lsearch, m_search, m_favonly, m_list, m_fav, m_setfrom, m_setto, m_insres, m_insfn;
static HWND m_update, m_status, m_close;
static int  building;
static int  combo_rows[400];           /* fila de la tabla de cada elemento de las listas De y A */
static int  ncombo;
static int  list_rows[400];            /* fila de la tabla de cada fila de la lista */
static int  nlist;
static double cur_result;              /* lo que inserta "Insertar resultado" */
static int  have_result;
static char status_text[600];          /* último informe de actualización */
static volatile LONG busy;             /* 1 mientras se bajan las tasas */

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

static void lv_column(HWND lv, int i, const char *title, int width, int right)
{
    LVCOLUMNW col = { 0 };
    col.mask = LVCF_TEXT | LVCF_FMT | LVCF_WIDTH;
    col.fmt = right ? LVCFMT_RIGHT : LVCFMT_LEFT;
    col.cx = width;
    col.pszText = (wchar_t *)TW(title);
    if (SendMessageW(lv, LVM_SETCOLUMNW, (WPARAM)i, (LPARAM)&col) == FALSE)
        SendMessageW(lv, LVM_INSERTCOLUMNW, (WPARAM)i, (LPARAM)&col);
}

static void lv_cell(HWND lv, int row, int col, const char *text)
{
    wchar_t *w = u8_to_w(text);
    LVITEMW it = { 0 };
    it.iItem = row;
    it.iSubItem = col;
    it.pszText = w ? w : (wchar_t *)L"";
    if (col == 0) {
        it.mask = LVIF_TEXT;
        SendMessageW(lv, LVM_INSERTITEMW, 0, (LPARAM)&it);
    } else {
        SendMessageW(lv, LVM_SETITEMTEXTW, (WPARAM)row, (LPARAM)&it);
    }
    free(w);
}

/* código de la moneda elegida en una lista De/A */
static int combo_code(HWND cb, char *code, size_t sz)
{
    int i = (int)SendMessageW(cb, CB_GETCURSEL, 0, 0);
    CalcCurrency cc;
    if (i < 0 || i >= ncombo || !calc_currency_info(g.calc, combo_rows[i], &cc)) { code[0] = 0; return 0; }
    snprintf(code, sz, "%s", cc.code);
    return 1;
}

static void combo_select(HWND cb, const char *code)
{
    for (int i = 0; i < ncombo; i++) {
        CalcCurrency cc;
        if (calc_currency_info(g.calc, combo_rows[i], &cc) && !strcmp(cc.code, code)) {
            SendMessageW(cb, CB_SETCURSEL, (WPARAM)i, 0);
            return;
        }
    }
    SendMessageW(cb, CB_SETCURSEL, 0, 0);
}

/* llena las listas De y A (las favoritas primero) */
static void fill_combos(void)
{
    building = 1;
    ncombo = cur_list(g.calc, "", 0, combo_rows, 400);
    HWND cbs[2] = { m_from, m_to };
    for (int k = 0; k < 2; k++) {
        SendMessageW(cbs[k], CB_RESETCONTENT, 0, 0);
        for (int i = 0; i < ncombo; i++) {
            CalcCurrency cc;
            char line[160];
            if (!calc_currency_info(g.calc, combo_rows[i], &cc)) continue;
            snprintf(line, sizeof line, "%s%s — %s", cur_is_fav(cc.code) ? "★ " : "", cc.code, cc.name);
            wchar_t *w = u8_to_w(line);
            SendMessageW(cbs[k], CB_ADDSTRING, 0, (LPARAM)(w ? w : L""));
            free(w);
        }
    }
    combo_select(m_from, cur_prefs.from);
    combo_select(m_to, cur_prefs.to);
    building = 0;
}

/* cantidad escrita; 0 si no es un número */
static int amount(double *v)
{
    char *s = window_text_u8(m_amount);
    int ok = s && cur_parse_amount(s, v);
    if (s) snprintf(cur_prefs.amount, sizeof cur_prefs.amount, "%.39s", s);
    free(s);
    return ok;
}

/* llena la lista de abajo con la búsqueda y lo que vale la cantidad en cada moneda */
static void fill_list(void)
{
    if (!m_list) return;
    char *filter = window_text_u8(m_search);
    int favs = SendMessageW(m_favonly, BM_GETCHECK, 0, 0) == BST_CHECKED;
    nlist = cur_list(g.calc, filter ? filter : "", favs, list_rows, 400);
    free(filter);
    double x;
    int have = amount(&x);
    SendMessageW(m_list, WM_SETREDRAW, FALSE, 0);
    SendMessageW(m_list, LVM_DELETEALLITEMS, 0, 0);
    for (int i = 0; i < nlist; i++) {
        CalcCurrency cc;
        if (!calc_currency_info(g.calc, list_rows[i], &cc)) continue;
        char code[24], val[64] = "", err[200];
        snprintf(code, sizeof code, "%s%s", cur_is_fav(cc.code) ? "★ " : "", cc.code);
        double r;
        if (have && calc_currency_convert(g.calc, x, cur_prefs.from, cc.code, &r, err, sizeof err)) cur_format(r, val, sizeof val);
        lv_cell(m_list, i, 0, code);
        lv_cell(m_list, i, 1, cc.name);
        lv_cell(m_list, i, 2, val);
        lv_cell(m_list, i, 3, cc.kind);
        lv_cell(m_list, i, 4, cc.date);
        lv_cell(m_list, i, 5, cc.source);
    }
    SendMessageW(m_list, WM_SETREDRAW, TRUE, 0);
    InvalidateRect(m_list, NULL, TRUE);
}

/* resultado y tasa de las monedas elegidas */
static void recompute(void)
{
    if (building || !m_result) return;
    combo_code(m_from, cur_prefs.from, sizeof cur_prefs.from);
    combo_code(m_to, cur_prefs.to, sizeof cur_prefs.to);
    double x, r;
    char text[300], err[300], a[64], b[64];
    have_result = 0;
    if (!amount(&x)) {
        snprintf(text, sizeof text, "%s", T("Escriba una cantidad."));
        set_text_u8(m_rate, "");
    } else if (!calc_currency_convert(g.calc, x, cur_prefs.from, cur_prefs.to, &r, err, sizeof err)) {
        snprintf(text, sizeof text, "%s", err);
        set_text_u8(m_rate, "");
    } else {
        cur_format(x, a, sizeof a);
        cur_format(r, b, sizeof b);
        snprintf(text, sizeof text, "%s %s = %s %s", a, cur_prefs.from, b, cur_prefs.to);
        cur_result = r;
        have_result = 1;
        char rate[300];
        cur_rate_text(g.calc, cur_prefs.from, cur_prefs.to, rate, sizeof rate);
        set_text_u8(m_rate, rate);
    }
    set_text_u8(m_result, text);
    EnableWindow(m_insres, have_result);
    EnableWindow(m_insfn, have_result);
    fill_list();
}

/* fila de la tabla elegida en la lista; -1 si ninguna */
static int selected_row(void)
{
    int i = (int)SendMessageW(m_list, LVM_GETNEXTITEM, (WPARAM)-1, LVNI_SELECTED);
    return i >= 0 && i < nlist ? list_rows[i] : -1;
}

static void set_status(void)
{
    if (!m_status) return;
    if (busy) set_text_u8(m_status, T("Bajando las tasas del día..."));
    else set_text_u8(m_status, status_text);
    EnableWindow(m_update, !busy);
}

/* ---------- actualización en otro hilo ---------- */

static DWORD WINAPI download_thread(LPVOID p)
{
    CurDownload *d = p;
    cur_download(net_get, d);
    if (!g.main || !PostMessageW(g.main, WM_CURRENCY_DONE, 0, (LPARAM)d)) {
        cur_download_free(d);
        free(d);
    }
    return 0;
}

void currency_update_start(int automatic)
{
    if (InterlockedCompareExchange(&busy, 1, 0) != 0) return;   /* ya hay una en curso */
    CurDownload *d = calloc(1, sizeof *d);
    HANDLE th = d ? CreateThread(NULL, 0, download_thread, d, 0, NULL) : NULL;
    if (!th) {
        free(d);
        busy = 0;
        return;
    }
    d->automatic = automatic;
    CloseHandle(th);
    set_status();
}

void currency_download_done(void *p)
{
    CurDownload *d = p;
    int ok = cur_apply(g.calc, d, status_text, sizeof status_text);
    int automatic = d->automatic;
    cur_download_free(d);
    free(d);
    busy = 0;
    if (ok && g.tables) tables_refresh();
    if (g.currency) {
        fill_combos();
        recompute();
        set_status();
    }
    (void)automatic;   /* la diaria no avisa: el informe queda para cuando se abra la ventana */
}

/* ---------- ventana ---------- */

static void layout(HWND hwnd)
{
    RECT rc;
    GetClientRect(hwnd, &rc);
    int W = rc.right, H = rc.bottom, m = S(12), h = S(26), gap = S(8);
    int x = m, y = m;
    MoveWindow(m_lamount, x, y, S(80), h, TRUE);
    MoveWindow(m_amount, x + S(84), y, S(160), h, TRUE);
    y += h + gap;
    int cw = (W - 2 * m - S(84) - S(50) - S(40)) / 2;
    MoveWindow(m_lfrom, x, y, S(80), h, TRUE);
    MoveWindow(m_from, x + S(84), y, cw, S(400), TRUE);
    MoveWindow(m_swap, x + S(84) + cw + S(4), y, S(40), h, TRUE);
    MoveWindow(m_lto, x + S(84) + cw + S(48), y, S(36), h, TRUE);
    MoveWindow(m_to, x + S(84) + cw + S(88), y, W - m - (x + S(84) + cw + S(88)), S(400), TRUE);
    y += h + gap;
    MoveWindow(m_result, x, y, W - 2 * m, S(34), TRUE);
    y += S(34);
    MoveWindow(m_rate, x, y, W - 2 * m, S(40), TRUE);
    y += S(40) + gap;
    MoveWindow(m_lsearch, x, y, S(80), h, TRUE);
    MoveWindow(m_search, x + S(84), y, S(240), h, TRUE);
    MoveWindow(m_favonly, x + S(336), y, S(200), h, TRUE);
    y += h + gap;
    int bh = S(30), sh = S(22);
    int ly = H - m - bh - gap - sh - gap - bh - gap;
    MoveWindow(m_list, x, y, W - 2 * m, ly - y, TRUE);
    y = ly + gap;
    MoveWindow(m_fav, x, y, S(140), bh, TRUE);
    MoveWindow(m_setfrom, x + S(146), y, S(150), bh, TRUE);
    MoveWindow(m_setto, x + S(302), y, S(150), bh, TRUE);
    y += bh + gap;
    MoveWindow(m_status, x, y, W - 2 * m, sh, TRUE);
    y += sh + gap;
    MoveWindow(m_insres, x, y, S(170), bh, TRUE);
    MoveWindow(m_insfn, x + S(176), y, S(170), bh, TRUE);
    MoveWindow(m_update, x + S(352), y, S(170), bh, TRUE);
    MoveWindow(m_close, W - m - S(100), y, S(100), bh, TRUE);
    /* la columna Moneda ocupa lo que dejan las demás */
    RECT lc;
    GetClientRect(m_list, &lc);
    int rest = 0;
    for (int j = 0; j < 6; j++) if (j != 1) rest += (int)SendMessageW(m_list, LVM_GETCOLUMNWIDTH, (WPARAM)j, 0);
    int nw = lc.right - rest;
    SendMessageW(m_list, LVM_SETCOLUMNWIDTH, 1, nw > S(160) ? nw : S(160));
}

void currency_fonts_changed(void)
{
    if (!g.currency) return;
    set_font_tree(g.currency, g.font_ui);
    SendMessageW(m_result, WM_SETFONT, (WPARAM)g.font_button, TRUE);
    layout(g.currency);
}

void currency_relabel(void)
{
    if (!g.currency) return;
    building = 1;
    SetWindowTextW(g.currency, TW("Conversión de monedas — AmazingCalc"));
    SetWindowTextW(m_lamount, TW("&Cantidad:"));
    SetWindowTextW(m_lfrom, TW("&De:"));
    SetWindowTextW(m_lto, TW("&A:"));
    SetWindowTextW(m_lsearch, TW("&Buscar:"));
    SetWindowTextW(m_favonly, TW("Sólo &favoritas"));
    SetWindowTextW(m_fav, TW("★ Fa&vorita"));
    SetWindowTextW(m_setfrom, TW("Usar como &origen"));
    SetWindowTextW(m_setto, TW("Usar como des&tino"));
    SetWindowTextW(m_insres, TW("&Insertar resultado"));
    SetWindowTextW(m_insfn, TW("Insertar di&visa(...)"));
    SetWindowTextW(m_update, TW("Act&ualizar tasas"));
    SetWindowTextW(m_close, TW("Cerrar"));
    lv_column(m_list, 0, "Código", S(80), 0);
    lv_column(m_list, 1, "Moneda", S(240), 0);
    lv_column(m_list, 2, "Equivale", S(140), 1);
    lv_column(m_list, 3, "Clase", S(100), 0);
    lv_column(m_list, 4, "Fecha", S(90), 0);
    lv_column(m_list, 5, "Fuente", S(100), 0);
    building = 0;
    fill_combos();
    recompute();
    set_status();
    layout(g.currency);
}

/* pone la moneda elegida en la lista como origen o destino */
static void use_selected(int as_to)
{
    int row = selected_row();
    CalcCurrency cc;
    if (row < 0 || !calc_currency_info(g.calc, row, &cc)) return;
    combo_select(as_to ? m_to : m_from, cc.code);
    recompute();
}

static void insert_text(const char *s)
{
    wchar_t *w = u8_to_w(s);
    SetForegroundWindow(g.main);
    app_insert(w ? w : L"");
    free(w);
}

static LRESULT CALLBACK currency_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_CREATE: {
        g.currency = hwnd;
        building = 1;
        const DWORD ST = SS_CENTERIMAGE, ED = WS_TABSTOP | ES_AUTOHSCROLL, CB = WS_TABSTOP | WS_VSCROLL | CBS_DROPDOWNLIST;
        wchar_t *wa = u8_to_w(cur_prefs.amount);
        m_lamount = child(hwnd, L"STATIC", L"", ST, IDY_LAMOUNT, 0);
        m_amount  = child(hwnd, L"EDIT", wa ? wa : L"1", ED | ES_RIGHT, IDY_AMOUNT, WS_EX_CLIENTEDGE);
        free(wa);
        m_lfrom   = child(hwnd, L"STATIC", L"", ST, IDY_LFROM, 0);
        m_from    = child(hwnd, L"COMBOBOX", NULL, CB, IDY_FROM, 0);
        m_swap    = child(hwnd, L"BUTTON", L"⇄", WS_TABSTOP, IDY_SWAP, 0);
        m_lto     = child(hwnd, L"STATIC", L"", ST, IDY_LTO, 0);
        m_to      = child(hwnd, L"COMBOBOX", NULL, CB, IDY_TO, 0);
        m_result  = child(hwnd, L"STATIC", L"", SS_NOPREFIX | SS_CENTERIMAGE, IDY_RESULT, 0);
        m_rate    = child(hwnd, L"STATIC", L"", SS_NOPREFIX, IDY_RATE, 0);
        m_lsearch = child(hwnd, L"STATIC", L"", ST, IDY_LSEARCH, 0);
        m_search  = child(hwnd, L"EDIT", L"", ED, IDY_SEARCH, WS_EX_CLIENTEDGE);
        m_favonly = child(hwnd, L"BUTTON", L"", WS_TABSTOP | BS_AUTOCHECKBOX, IDY_FAVONLY, 0);
        m_list    = CreateWindowExW(WS_EX_CLIENTEDGE, WC_LISTVIEWW, NULL,
                        WS_CHILD | WS_VISIBLE | WS_TABSTOP | LVS_REPORT | LVS_SHOWSELALWAYS | LVS_SINGLESEL | LVS_NOSORTHEADER,
                        0, 0, 0, 0, hwnd, (HMENU)(INT_PTR)IDY_LIST, g.inst, NULL);
        ListView_SetExtendedListViewStyle(m_list, LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES | LVS_EX_DOUBLEBUFFER | LVS_EX_LABELTIP);
        m_fav     = child(hwnd, L"BUTTON", L"", WS_TABSTOP, IDY_FAV, 0);
        m_setfrom = child(hwnd, L"BUTTON", L"", WS_TABSTOP, IDY_SETFROM, 0);
        m_setto   = child(hwnd, L"BUTTON", L"", WS_TABSTOP, IDY_SETTO, 0);
        m_status  = child(hwnd, L"STATIC", L"", SS_NOPREFIX | SS_CENTERIMAGE | SS_ENDELLIPSIS, IDY_STATUS, 0);
        m_insres  = child(hwnd, L"BUTTON", L"", WS_TABSTOP, IDY_INSRES, 0);
        m_insfn   = child(hwnd, L"BUTTON", L"", WS_TABSTOP, IDY_INSFN, 0);
        m_update  = child(hwnd, L"BUTTON", L"", WS_TABSTOP, IDY_UPDATE, 0);
        m_close   = child(hwnd, L"BUTTON", L"", WS_TABSTOP, IDY_CLOSE, 0);
        tr_tooltip(m_amount, "Cantidad en la moneda de origen (con punto o coma decimal).");
        tr_tooltip(m_from, "Moneda de origen. Las favoritas (★) van primero.");
        tr_tooltip(m_to, "Moneda de destino.");
        tr_tooltip(m_swap, "Intercambia las monedas de origen y destino.");
        tr_tooltip(m_search, "Busca por código (COP) o por nombre (peso), en español o en inglés.");
        tr_tooltip(m_favonly, "Muestra sólo las monedas favoritas.");
        tr_tooltip(m_list, "Lo que vale la cantidad en cada moneda. Doble clic: la usa como destino.");
        tr_tooltip(m_fav, "Marca o desmarca como favorita la moneda elegida en la lista.");
        tr_tooltip(m_setfrom, "Usa la moneda elegida en la lista como moneda de origen.");
        tr_tooltip(m_setto, "Usa la moneda elegida en la lista como moneda de destino.");
        tr_tooltip(m_insres, "Escribe el resultado en la calculadora.");
        tr_tooltip(m_insfn, "Escribe la función divisa(cantidad, \"origen\", \"destino\") en la calculadora.");
        tr_tooltip(m_update, "Baja las tasas del día de internet (fawazahmed0 y la TRM oficial de Colombia) y las guarda en la tabla de monedas.");
        tr_tooltip(m_status, "Resultado de la última actualización de las tasas.");
        building = 0;
        if (!status_text[0]) {
            CalcCurrency cc;
            int row = cur_find(g.calc, "EUR");
            if (row >= 0 && calc_currency_info(g.calc, row, &cc))
                snprintf(status_text, sizeof status_text, T("Tasas guardadas del %s. Pulse Actualizar tasas para bajar las de hoy."), cc.date);
        }
        currency_fonts_changed();
        currency_relabel();
        return 0;
    }
    case WM_SIZE:
        layout(hwnd);
        return 0;
    case WM_GETMINMAXINFO: {
        MINMAXINFO *mm = (MINMAXINFO *)lp;
        mm->ptMinTrackSize.x = S(720);
        mm->ptMinTrackSize.y = S(520);
        return 0;
    }
    case WM_NOTIFY: {
        NMHDR *nh = (NMHDR *)lp;
        if (nh->idFrom == IDY_LIST && nh->code == NM_DBLCLK) use_selected(1);
        return 0;
    }
    case WM_COMMAND: {
        int id = LOWORD(wp), code = HIWORD(wp);
        if (building) return 0;
        switch (id) {
        case IDY_AMOUNT:
            if (code == EN_CHANGE) recompute();
            break;
        case IDY_SEARCH:
            if (code == EN_CHANGE) fill_list();
            break;
        case IDY_FAVONLY:
            fill_list();
            break;
        case IDY_FROM: case IDY_TO:
            if (code == CBN_SELCHANGE) recompute();
            break;
        case IDY_SWAP: {
            char a[16], b[16];
            combo_code(m_from, a, sizeof a);
            combo_code(m_to, b, sizeof b);
            combo_select(m_from, b);
            combo_select(m_to, a);
            recompute();
            break;
        }
        case IDY_FAV: {
            int row = selected_row();
            CalcCurrency cc;
            if (row < 0 || !calc_currency_info(g.calc, row, &cc)) break;
            cur_toggle_fav(cc.code);
            fill_combos();
            recompute();
            break;
        }
        case IDY_SETFROM: use_selected(0); break;
        case IDY_SETTO: use_selected(1); break;
        case IDY_INSRES:
            if (have_result) {
                char s[64];
                snprintf(s, sizeof s, "%.10g", cur_result);
                for (char *p = s; *p; p++) if (*p == ',') *p = '.';
                insert_text(s);
            }
            break;
        case IDY_INSFN: {
            double x;
            if (!amount(&x)) break;
            char num[48], s[160];
            snprintf(num, sizeof num, "%.10g", x);
            for (char *p = num; *p; p++) if (*p == ',') *p = '.';
            snprintf(s, sizeof s, "%s(%s, \"%s\", \"%s\")", T("divisa"), num, cur_prefs.from, cur_prefs.to);
            insert_text(s);
            break;
        }
        case IDY_UPDATE: currency_update_start(0); break;
        case IDY_CLOSE: case IDCANCEL: DestroyWindow(hwnd); break;
        }
        return 0;
    }
    case WM_CTLCOLORSTATIC: case WM_CTLCOLOREDIT: case WM_CTLCOLORLISTBOX: case WM_CTLCOLORBTN: {
        LRESULT br = theme_ctlcolor(msg, wp, lp);
        HWND c = (HWND)lp;
        if (c == m_result) SetTextColor((HDC)wp, TC(have_result ? g.th->accent : g.th->error));
        else if (c == m_rate || c == m_status) SetTextColor((HDC)wp, TC(g.th->dim));
        return br;
    }
    case WM_DPICHANGED: {
        RECT *r = (RECT *)lp;
        SetWindowPos(hwnd, NULL, r->left, r->top, r->right - r->left, r->bottom - r->top, SWP_NOZORDER | SWP_NOACTIVATE);
        return 0;
    }
    case WM_DESTROY:
        amount(&cur_result);   /* guarda lo escrito en las preferencias */
        g.currency = NULL;
        m_list = NULL;
        m_result = NULL;
        m_status = NULL;
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

void currency_show(void)
{
    if (g.currency) {
        if (IsIconic(g.currency)) ShowWindow(g.currency, SW_RESTORE);
        SetForegroundWindow(g.currency);
        return;
    }
    static int registered;
    if (!registered) {
        WNDCLASSEXW wc = { sizeof wc };
        wc.lpfnWndProc = currency_proc;
        wc.hInstance = g.inst;
        wc.hCursor = LoadCursorW(NULL, (LPCWSTR)IDC_ARROW);
        wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
        wc.lpszClassName = L"AmazingCalcCurrency";
        wc.hIcon = LoadIconW(g.inst, MAKEINTRESOURCEW(1));
        RegisterClassExW(&wc);
        registered = 1;
    }
    HWND h = CreateWindowExW(0, L"AmazingCalcCurrency", TW("Conversión de monedas — AmazingCalc"),
                             WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT, S(860), S(640),
                             g.main, NULL, g.inst, NULL);
    if (!h) return;
    theme_apply(h);
    ShowWindow(h, SW_SHOWNORMAL);
    SetFocus(m_amount);
    SendMessageW(m_amount, EM_SETSEL, 0, -1);
}
