/* ascii.c — tabla ASCII (códigos 0 a 127) de los modos enteros. Cada código se muestra en la base
 * del modo actual (y en decimal); Aceptar, Enter o doble clic escriben el código elegido en la
 * línea de entrada de la calculadora, en esa base. Los datos están en ../common/ascii.c. */
#include "gui.h"
#include "ascii.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { IDA_LIST = 100, IDA_NOTE };

static HWND a_list, a_note, a_ok, a_close;
static int  a_base = 16;   /* base en que están escritos los códigos de la lista */

/* nombre de la base para el encabezado de la columna */
static void base_name(int base, wchar_t *out, int n)
{
    switch (base) {
    case 2:  _snwprintf(out, n, L"%ls", TW("Binario")); break;
    case 8:  _snwprintf(out, n, L"%ls", TW("Octal")); break;
    case 10: _snwprintf(out, n, L"%ls", TW("Decimal")); break;
    case 16: _snwprintf(out, n, L"%ls", TW("Hexadecimal")); break;
    default: _snwprintf(out, n, TW("Base %d"), base); break;
    }
    out[n - 1] = 0;
}

/* pone un texto UTF-8 en una celda de la lista */
static void set_cell(int row, int col, const char *u8)
{
    wchar_t *w = u8_to_w(u8);
    LVITEMW it = { 0 };
    it.iItem = row;
    it.iSubItem = col;
    it.mask = LVIF_TEXT;
    it.pszText = w ? w : L"";
    if (col == 0) {
        it.mask |= LVIF_PARAM;
        it.lParam = row;
        SendMessageW(a_list, LVM_INSERTITEMW, 0, (LPARAM)&it);
    } else {
        SendMessageW(a_list, LVM_SETITEMTEXTW, (WPARAM)row, (LPARAM)&it);
    }
    free(w);
}

/* encabezados de las columnas en el idioma y la base actuales */
static void set_headers(void)
{
    wchar_t base[48];
    base_name(a_base, base, 48);
    const wchar_t *heads[] = { base, TW("Decimal"), TW("Carácter"), TW("Descripción") };
    for (int j = 0; j < 4; j++) {
        LVCOLUMNW c = { LVCF_TEXT };
        c.pszText = (wchar_t *)heads[j];
        SendMessageW(a_list, LVM_SETCOLUMNW, (WPARAM)j, (LPARAM)&c);
    }
}

/* llena la lista con los 128 códigos en la base del modo actual, conservando el elegido */
static void fill(void)
{
    int keep = ListView_GetNextItem(a_list, -1, LVNI_SELECTED);
    a_base = app_input_base();
    SendMessageW(a_list, WM_SETREDRAW, FALSE, 0);
    ListView_DeleteAllItems(a_list);
    for (int code = 0; code < ASCII_COUNT; code++) {
        char b[64];
        ascii_code_text(code, a_base, b, sizeof b);
        set_cell(code, 0, b);
        snprintf(b, sizeof b, "%d", code);
        set_cell(code, 1, b);
        ascii_char_text(code, b, sizeof b);
        set_cell(code, 2, T(b));   /* "espacio" se traduce */
        set_cell(code, 3, T(ascii_description(code)));
    }
    if (keep < 0) keep = 'A';
    ListView_SetItemState(a_list, keep, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
    ListView_EnsureVisible(a_list, keep, FALSE);
    SendMessageW(a_list, WM_SETREDRAW, TRUE, 0);
    set_headers();
}

/* coloca los controles */
static void layout(HWND hwnd)
{
    RECT rc;
    GetClientRect(hwnd, &rc);
    int m = S(10), bh = S(30), bw = S(130), nh = S(36);
    int lh = rc.bottom - 3 * m - bh - nh;
    MoveWindow(a_list, m, m, rc.right - 2 * m, lh, TRUE);
    MoveWindow(a_note, m, m + lh + S(4), rc.right - 2 * m, nh, TRUE);
    int y = rc.bottom - m - bh;
    MoveWindow(a_close, rc.right - m - bw, y, bw, bh, TRUE);
    int ow = S(220);
    MoveWindow(a_ok, rc.right - m - bw - S(8) - ow, y, ow, bh, TRUE);
    /* la descripción ocupa lo que queda */
    int w = rc.right - 2 * m - GetSystemMetrics(SM_CXVSCROLL) - S(4);
    int c0 = S(110), c1 = S(70), c2 = S(80);
    ListView_SetColumnWidth(a_list, 0, c0);
    ListView_SetColumnWidth(a_list, 1, c1);
    ListView_SetColumnWidth(a_list, 2, c2);
    ListView_SetColumnWidth(a_list, 3, w - c0 - c1 - c2 > S(120) ? w - c0 - c1 - c2 : S(120));
}

/* escribe el código elegido en la calculadora (en la base de la lista) */
static void insert_selected(void)
{
    int row = ListView_GetNextItem(a_list, -1, LVNI_SELECTED);
    if (row < 0) return;
    if (a_base != app_input_base()) fill();   /* el modo cambió: la lista está en otra base */
    char b[64];
    ascii_code_text(row, a_base, b, sizeof b);
    wchar_t *w = u8_to_w(b);
    if (w) { SetForegroundWindow(g.main); app_insert(w); free(w); }
}

void ascii_fonts_changed(void)
{
    if (!g.ascii) return;
    set_font_tree(g.ascii, g.font_ui);
    SendMessageW(a_list, WM_SETFONT, (WPARAM)g.font_mono, TRUE);
    layout(g.ascii);
}

void ascii_relabel(void)
{
    if (!g.ascii) return;
    SetWindowTextW(g.ascii, TW("Tabla ASCII — AmazingCalc"));
    SetWindowTextW(a_ok, TW("&Insertar en la calculadora"));
    SetWindowTextW(a_close, TW("Cerrar"));
    SetWindowTextW(a_note, TW("Doble clic o Enter: escribe el código en la calculadora, en la base del modo actual. "
                              "Los caracteres 0-31 y 127 son de control (^C = Ctrl+C)."));
    fill();
}

void ascii_mode_changed(void)
{
    if (g.ascii && a_base != app_input_base()) fill();
}

/* procedimiento de la ventana de la tabla ASCII */
static LRESULT CALLBACK ascii_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_CREATE: {
        g.ascii = hwnd;
        a_list = CreateWindowExW(WS_EX_CLIENTEDGE, WC_LISTVIEWW, NULL,
                                 WS_CHILD | WS_VISIBLE | WS_TABSTOP | LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS,
                                 0, 0, 0, 0, hwnd, (HMENU)(INT_PTR)IDA_LIST, g.inst, NULL);
        ListView_SetExtendedListViewStyle(a_list, LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES | LVS_EX_DOUBLEBUFFER | LVS_EX_LABELTIP);
        for (int j = 0; j < 4; j++) {
            LVCOLUMNW c = { LVCF_TEXT | LVCF_WIDTH | LVCF_FMT };
            c.fmt = j < 3 ? LVCFMT_RIGHT : LVCFMT_LEFT;
            if (j == 0) c.fmt = LVCFMT_LEFT;   /* la primera columna siempre va a la izquierda */
            c.cx = S(80);
            c.pszText = L"";
            SendMessageW(a_list, LVM_INSERTCOLUMNW, (WPARAM)j, (LPARAM)&c);
        }
        a_note  = CreateWindowExW(0, L"STATIC", L"", WS_CHILD | WS_VISIBLE | SS_NOPREFIX, 0, 0, 0, 0, hwnd,
                                  (HMENU)(INT_PTR)IDA_NOTE, g.inst, NULL);
        a_ok    = CreateWindowExW(0, L"BUTTON", L"", WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_DEFPUSHBUTTON, 0, 0, 0, 0,
                                  hwnd, (HMENU)(INT_PTR)IDOK, g.inst, NULL);
        a_close = CreateWindowExW(0, L"BUTTON", L"", WS_CHILD | WS_VISIBLE | WS_TABSTOP, 0, 0, 0, 0, hwnd,
                                  (HMENU)(INT_PTR)IDCANCEL, g.inst, NULL);
        tr_tooltip(a_list, "Códigos 0-127 en la base del modo. Doble clic o Enter escribe el código en la calculadora.");
        tr_tooltip(a_ok, "Escribe el código elegido en la calculadora.");
        ascii_fonts_changed();
        ascii_relabel();
        return 0;
    }
    case WM_SIZE:
        layout(hwnd);
        return 0;
    case WM_GETMINMAXINFO: {
        MINMAXINFO *mm = (MINMAXINFO *)lp;
        mm->ptMinTrackSize.x = S(420);
        mm->ptMinTrackSize.y = S(300);
        return 0;
    }
    case WM_NOTIFY: {
        NMHDR *n = (NMHDR *)lp;
        if (n->hwndFrom == a_list && (n->code == NM_DBLCLK || n->code == NM_RETURN)) insert_selected();
        return 0;
    }
    case WM_COMMAND:
        if (LOWORD(wp) == IDOK) insert_selected();
        else if (LOWORD(wp) == IDCANCEL) DestroyWindow(hwnd);
        return 0;
    case WM_CTLCOLORSTATIC: case WM_CTLCOLORBTN:
        return theme_ctlcolor(msg, wp, lp);
    case WM_DPICHANGED: {
        RECT *r = (RECT *)lp;
        SetWindowPos(hwnd, NULL, r->left, r->top, r->right - r->left, r->bottom - r->top, SWP_NOZORDER | SWP_NOACTIVATE);
        return 0;
    }
    case WM_DESTROY:
        g.ascii = NULL;
        a_list = NULL;
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

/* abre la tabla ASCII (o la trae al frente) */
void ascii_show(void)
{
    if (g.ascii) {
        if (IsIconic(g.ascii)) ShowWindow(g.ascii, SW_RESTORE);
        ascii_mode_changed();
        SetForegroundWindow(g.ascii);
        return;
    }
    static int registered;
    if (!registered) {
        WNDCLASSEXW wc = { sizeof wc };
        wc.lpfnWndProc = ascii_proc;
        wc.hInstance = g.inst;
        wc.hCursor = LoadCursorW(NULL, (LPCWSTR)IDC_ARROW);
        wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
        wc.lpszClassName = L"AmazingCalcAscii";
        wc.hIcon = LoadIconW(g.inst, MAKEINTRESOURCEW(1));
        RegisterClassExW(&wc);
        registered = 1;
    }
    HWND h = CreateWindowExW(0, L"AmazingCalcAscii", TW("Tabla ASCII — AmazingCalc"),
                             WS_OVERLAPPEDWINDOW & ~WS_MAXIMIZEBOX,
                             CW_USEDEFAULT, CW_USEDEFAULT, S(560), S(560), g.main, NULL, g.inst, NULL);
    if (!h) return;
    theme_apply(h);
    ShowWindow(h, SW_SHOWNORMAL);
    SetFocus(a_list);
}
