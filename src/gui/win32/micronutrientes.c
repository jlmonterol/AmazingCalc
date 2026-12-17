/* micronutrientes.c — ventana "Vitaminas y minerales" de la calculadora nutricional (Win32).
 *
 * Muestra los minerales y vitaminas de la porción elegida y los del plato, con el porcentaje del
 * valor diario. Sigue a la calculadora nutricional: al elegir otro alimento o cambiar la cantidad
 * o el plato, se actualiza sola. Los datos están en ../common/nutricion.c. */
#include "gui.h"
#include "nutricion.h"

#include <math.h>
#include <shellapi.h>
#include <stdio.h>
#include <stdlib.h>

enum { IDU_HEAD = 100, IDU_LIST, IDU_NOTE, IDU_SOURCE, IDU_CLOSE };

static HWND u_head, u_list, u_note, u_source, u_close;
static int    u_food = -1;   /* alimento elegido en la calculadora nutricional */
static double u_grams = -1;

static HWND child(HWND parent, const wchar_t *cls, DWORD style, int id, DWORD ex)
{
    return CreateWindowExW(ex, cls, L"", WS_CHILD | WS_VISIBLE | style, 0, 0, 0, 0, parent,
                           (HMENU)(INT_PTR)id, g.inst, NULL);
}

static void set_text_u8(HWND h, const char *s)
{
    wchar_t *w = u8_to_w(s);
    SetWindowTextW(h, w ? w : L"");
    free(w);
}

static void column(int i, const char *title, int width, int right)
{
    LVCOLUMNW c = { 0 };
    c.mask = LVCF_TEXT | LVCF_FMT | LVCF_WIDTH;
    c.fmt = right ? LVCFMT_RIGHT : LVCFMT_LEFT;
    c.cx = width;
    c.pszText = (wchar_t *)TW(title);
    if (!SendMessageW(u_list, LVM_SETCOLUMNW, (WPARAM)i, (LPARAM)&c))
        SendMessageW(u_list, LVM_INSERTCOLUMNW, (WPARAM)i, (LPARAM)&c);
}

static void cell(int row, int col, const char *text)
{
    wchar_t *w = u8_to_w(text);
    LVITEMW it = { 0 };
    it.mask = LVIF_TEXT;
    it.iItem = row;
    it.iSubItem = col;
    it.pszText = w ? w : (wchar_t *)L"";
    SendMessageW(u_list, row >= ListView_GetItemCount(u_list) ? LVM_INSERTITEMW : LVM_SETITEMW, 0, (LPARAM)&it);
    free(w);
}

static void fill(void)
{
    if (!g.micro) return;
    const NutFood *f = nut_food(u_food);
    char b[400];
    if (f && u_grams >= 0) {
        snprintf(b, sizeof b, T("%s: %.6g g\nPorciones en el plato: %d"), nut_tr(f->name), u_grams, nut_plate_count());
        set_text_u8(u_head, b);
    } else {
        set_text_u8(u_head, T("Elija un alimento y una cantidad en la calculadora nutricional."));
    }
    double v[NUT_NV], t[NUT_NV];
    nut_compute(u_food, u_grams, v);
    nut_plate_total(t);
    SendMessageW(u_list, WM_SETREDRAW, FALSE, 0);
    for (int k = NUT_MICRO0; k < NUT_NV; k++) {
        int row = k - NUT_MICRO0, some = nut_plate_missing(k) > 0;
        double p = f && u_grams >= 0 ? v[k] : NAN;
        cell(row, 0, T(nut_micro(k)->label));
        nut_micro_amount(k, p, 0, b, sizeof b);         cell(row, 1, b);
        nut_micro_percent(k, p, 0, b, sizeof b);        cell(row, 2, b);
        nut_micro_amount(k, t[k], some, b, sizeof b);   cell(row, 3, b);
        nut_micro_percent(k, t[k], some, b, sizeof b);  cell(row, 4, b);
    }
    SendMessageW(u_list, WM_SETREDRAW, TRUE, 0);
    InvalidateRect(u_list, NULL, TRUE);
    EnableWindow(u_source, f && f->fdc > 0);
}

void micro_update(int food, double grams)
{
    u_food = food;
    u_grams = grams;
    fill();
}

static void layout(HWND hwnd)
{
    RECT rc;
    GetClientRect(hwnd, &rc);
    int m = S(12), W = rc.right - 2 * m, bh = S(30), hh = S(42), nh = S(98);
    MoveWindow(u_head, m, m, W, hh, TRUE);
    int ly = m + hh + S(6), by = rc.bottom - m - bh, ny = by - S(8) - nh;
    MoveWindow(u_list, m, ly, W, ny - S(8) - ly, TRUE);
    MoveWindow(u_note, m, ny, W, nh, TRUE);
    MoveWindow(u_source, m, by, S(250), bh, TRUE);
    MoveWindow(u_close, rc.right - m - S(100), by, S(100), bh, TRUE);
    /* el nombre ocupa el ancho que dejan las demás columnas */
    int rest = 0;
    for (int j = 1; j < 5; j++) rest += ListView_GetColumnWidth(u_list, j);
    RECT lc;
    GetClientRect(u_list, &lc);
    int first = lc.right - rest;
    ListView_SetColumnWidth(u_list, 0, first > S(170) ? first : S(170));
}

void micro_fonts_changed(void)
{
    if (!g.micro) return;
    set_font_tree(g.micro, g.font_ui);
    SendMessageW(u_head, WM_SETFONT, (WPARAM)g.font_button, TRUE);
    layout(g.micro);
}

void micro_relabel(void)
{
    if (!g.micro) return;
    SetWindowTextW(g.micro, TW("Vitaminas y minerales — AmazingCalc"));
    column(0, "Nutriente", S(200), 0);
    column(1, "En la porción", S(100), 1);
    column(2, "% del día", S(75), 1);
    column(3, "En el plato", S(105), 1);
    column(4, "% del día", S(75), 1);
    set_text_u8(u_note, T("«—»: el USDA no tiene el dato (no significa cero). «≥»: a algún alimento del plato le falta el dato, así que la suma es un mínimo.\n% del día: valor diario de las etiquetas de la FDA para adultos; el del sodio es un límite que no conviene pasar. Fuente: USDA FoodData Central, SR Legacy (2018). No sustituye la indicación de un médico o nutricionista."));
    SetWindowTextW(u_source, TW("&Ver la fuente del alimento (USDA)"));
    SetWindowTextW(u_close, TW("Cerrar"));
    fill();
    layout(g.micro);
}

static LRESULT CALLBACK micro_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_CREATE:
        g.micro = hwnd;
        u_head = child(hwnd, L"STATIC", SS_NOPREFIX, IDU_HEAD, 0);
        u_list = child(hwnd, WC_LISTVIEWW, WS_TABSTOP | LVS_REPORT | LVS_SHOWSELALWAYS | LVS_SINGLESEL | LVS_NOSORTHEADER,
                       IDU_LIST, WS_EX_CLIENTEDGE);
        ListView_SetExtendedListViewStyle(u_list, LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES | LVS_EX_DOUBLEBUFFER | LVS_EX_LABELTIP);
        u_note = child(hwnd, L"STATIC", SS_NOPREFIX, IDU_NOTE, 0);
        u_source = child(hwnd, L"BUTTON", WS_TABSTOP, IDU_SOURCE, 0);
        u_close = child(hwnd, L"BUTTON", WS_TABSTOP, IDU_CLOSE, 0);
        tr_tooltip(u_list, "Cada mineral y vitamina de la porción y del plato, con el % del valor diario de la FDA.");
        tr_tooltip(u_source, "Abre en el navegador la ficha oficial del alimento en USDA FoodData Central.");
        micro_fonts_changed();
        micro_relabel();
        return 0;
    case WM_SIZE:
        layout(hwnd);
        return 0;
    case WM_GETMINMAXINFO:
        ((MINMAXINFO *)lp)->ptMinTrackSize.x = S(580);
        ((MINMAXINFO *)lp)->ptMinTrackSize.y = S(400);
        return 0;
    case WM_COMMAND:
        if (LOWORD(wp) == IDU_SOURCE) {
            char url[200];
            wchar_t *w = nut_source_url(u_food, url, sizeof url) ? u8_to_w(url) : NULL;
            if (w) { ShellExecuteW(hwnd, L"open", w, NULL, NULL, SW_SHOWNORMAL); free(w); }
        } else if (LOWORD(wp) == IDU_CLOSE || LOWORD(wp) == IDCANCEL) {
            DestroyWindow(hwnd);
        }
        return 0;
    case WM_CTLCOLORSTATIC: case WM_CTLCOLOREDIT: case WM_CTLCOLORLISTBOX: case WM_CTLCOLORBTN: {
        LRESULT br = theme_ctlcolor(msg, wp, lp);
        if ((HWND)lp == u_head) SetTextColor((HDC)wp, TC(g.th->accent));
        else if ((HWND)lp == u_note) SetTextColor((HDC)wp, TC(g.th->dim));
        return br;
    }
    case WM_DPICHANGED: {
        RECT *r = (RECT *)lp;
        SetWindowPos(hwnd, NULL, r->left, r->top, r->right - r->left, r->bottom - r->top, SWP_NOZORDER | SWP_NOACTIVATE);
        return 0;
    }
    case WM_DESTROY:
        g.micro = NULL;
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

void micro_show(void)
{
    if (g.micro) {
        if (IsIconic(g.micro)) ShowWindow(g.micro, SW_RESTORE);
        SetForegroundWindow(g.micro);
        return;
    }
    static int registered;
    if (!registered) {
        WNDCLASSEXW wc = { sizeof wc };
        wc.lpfnWndProc = micro_proc;
        wc.hInstance = g.inst;
        wc.hCursor = LoadCursorW(NULL, (LPCWSTR)IDC_ARROW);
        wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
        wc.lpszClassName = L"AmazingCalcMicro";
        wc.hIcon = LoadIconW(g.inst, MAKEINTRESOURCEW(1));
        RegisterClassExW(&wc);
        registered = 1;
    }
    HWND h = CreateWindowExW(0, L"AmazingCalcMicro", TW("Vitaminas y minerales — AmazingCalc"), WS_OVERLAPPEDWINDOW,
                             CW_USEDEFAULT, CW_USEDEFAULT, S(640), S(720), g.nutrition, NULL, g.inst, NULL);
    if (!h) return;
    theme_apply(h);
    ShowWindow(h, SW_SHOWNORMAL);
    SetFocus(u_list);
}
