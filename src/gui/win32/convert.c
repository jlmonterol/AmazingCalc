/* convert.c — ventana de conversión de unidades. Las unidades salen de la tabla
 * datos/unidades.csv (columnas categoria, unidad, nombre, factor...), que el usuario puede
 * editar. Los nombres de magnitudes y unidades se muestran traducidos si hay traducción. */
#include "gui.h"

#include <shellapi.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

/* identificadores de los controles */
enum { IDV_LCAT = 100, IDV_CAT, IDV_LVALUE, IDV_VALUE, IDV_LFROM, IDV_FROM, IDV_LTO, IDV_TO,
       IDV_SWAP, IDV_RESULT, IDV_INSERT, IDV_EDIT, IDV_NOTE };

/* una unidad de la tabla: magnitud (categoría), símbolo y nombre, tal como están en el .csv */
typedef struct { char cat[64], sym[48], name[128], cat_en[64], name_en[128]; } Unit;   /* _en: columnas gemelas en inglés */

/* texto de la tabla en el idioma de la interfaz: la gemela en inglés si la hay, si no T(es) */
static const char *in_lang(const char *es, const char *en)
{
    return calc_get_language() == CALC_LANG_EN && en[0] ? en : T(es);
}

static Unit *units;    /* unidades cargadas de la tabla */
static int   nunits;   /* cuántas */
static HWND  v_lcat, v_cat, v_lvalue, v_value, v_lfrom, v_from, v_lto, v_to;   /* rótulos y listas */
static HWND  v_swap, v_result, v_insert, v_edit, v_note;                       /* botones, resultado y nota */
static char  last_value[64];   /* último resultado, para insertarlo en la calculadora */

/* ---------- datos ---------- */

/* número de la columna llamada name en la tabla de unidades, o -1 */
static int find_col(int cols, const char *name)
{
    (void)cols;   /* por encabezado o nombre de la 1.1 ("categoria", "nombre_en"...) */
    return calc_table_find_col(g.calc, "units", name);
}

/* muestra un texto UTF-8 en un control */
static void set_result_u8_to(HWND h, const char *s)
{
    wchar_t *w = u8_to_w(s);
    SetWindowTextW(h, w ? w : L"");
    free(w);
}

/* muestra un texto UTF-8 en la línea de resultado */
static void set_result_u8(const char *s)
{
    set_result_u8_to(v_result, s);
}

/* lee la tabla de unidades; 0 si no se puede (el motivo queda en la línea de resultado) */
static int load_units(void)
{
    free(units);
    units = NULL;
    nunits = 0;
    int rows, cols;
    char err[512];
    if (!calc_table_size(g.calc, "units", &rows, &cols, err, sizeof err)) {
        set_result_u8(err);
        return 0;
    }
    int cc = find_col(cols, "categoria"), cs = find_col(cols, "unidad"), cn = find_col(cols, "nombre");
    int cce = find_col(cols, "categoria_en"), cne = find_col(cols, "nombre_en");
    if (cc < 0 || cs < 0) {
        set_result_u8(T("A la tabla 'unidades' le faltan las columnas categoria y unidad."));
        return 0;
    }
    units = calloc((size_t)(rows > 0 ? rows : 1), sizeof *units);
    if (!units) return 0;
    for (int i = 0; i < rows; i++) {
        Unit *u = &units[nunits];
        calc_table_cell(g.calc, "units", i, cc, u->cat, sizeof u->cat);
        calc_table_cell(g.calc, "units", i, cs, u->sym, sizeof u->sym);
        if (cn >= 0) calc_table_cell(g.calc, "units", i, cn, u->name, sizeof u->name);
        if (cce >= 0) calc_table_cell_plain(g.calc, "units", i, cce, u->cat_en, sizeof u->cat_en);
        if (cne >= 0) calc_table_cell_plain(g.calc, "units", i, cne, u->name_en, sizeof u->name_en);
        if (u->cat[0] && u->sym[0]) nunits++;
    }
    return 1;
}

/* agrega un texto UTF-8 a una lista desplegable con un dato asociado */
static void combo_add_u8(HWND combo, const char *s, LPARAM data)
{
    wchar_t *w = u8_to_w(s);
    int idx = (int)SendMessageW(combo, CB_ADDSTRING, 0, (LPARAM)(w ? w : L"?"));
    free(w);
    if (idx >= 0) SendMessageW(combo, CB_SETITEMDATA, (WPARAM)idx, data);
}

/* dato asociado al elemento elegido, o -1 */
static int combo_data(HWND combo)
{
    int sel = (int)SendMessageW(combo, CB_GETCURSEL, 0, 0);
    return sel < 0 ? -1 : (int)SendMessageW(combo, CB_GETITEMDATA, (WPARAM)sel, 0);
}

/* llena la lista de magnitudes (una por categoría distinta) */
static void fill_categories(void)
{
    SendMessageW(v_cat, CB_RESETCONTENT, 0, 0);
    for (int i = 0; i < nunits; i++) {
        int seen = 0;
        for (int j = 0; j < i && !seen; j++) seen = strcmp(units[j].cat, units[i].cat) == 0;
        if (!seen) combo_add_u8(v_cat, in_lang(units[i].cat, units[i].cat_en), i);   /* dato: primera unidad de la categoría */
    }
    SendMessageW(v_cat, CB_SETCURSEL, 0, 0);
}

/* llena las listas De y A con las unidades de la magnitud elegida */
static void fill_units(void)
{
    SendMessageW(v_from, CB_RESETCONTENT, 0, 0);
    SendMessageW(v_to, CB_RESETCONTENT, 0, 0);
    int first = combo_data(v_cat);
    if (first < 0) return;
    for (int i = 0; i < nunits; i++) {
        if (strcmp(units[i].cat, units[first].cat) != 0) continue;
        char label[200];
        snprintf(label, sizeof label, units[i].name[0] ? "%s  \xE2\x80\x94  %s" : "%s", units[i].sym, in_lang(units[i].name, units[i].name_en));
        combo_add_u8(v_from, label, i);
        combo_add_u8(v_to, label, i);
    }
    SendMessageW(v_from, CB_SETCURSEL, 0, 0);
    SendMessageW(v_to, CB_SETCURSEL, SendMessageW(v_to, CB_GETCOUNT, 0, 0) > 1 ? 1 : 0, 0);
}

/* convierte el valor escrito y muestra el resultado */
static void recompute(void)
{
    last_value[0] = 0;
    EnableWindow(v_insert, FALSE);
    int a = combo_data(v_from), b = combo_data(v_to);
    if (a < 0 || b < 0) return;
    char *txt = window_text_u8(v_value);
    if (!txt) return;
    for (char *p = txt; *p; p++) if (*p == ',') *p = '.';   /* acepta coma decimal */
    char *end;
    double v = strtod(txt, &end);
    while (*end == ' ') end++;
    int valid = end != txt && *end == 0;
    free(txt);
    if (!valid) { set_result_u8(T("Escriba un número.")); return; }

    double out;
    char err[512];
    if (!calc_convert(g.calc, v, units[a].sym, units[b].sym, &out, err, sizeof err)) { set_result_u8(err); return; }
    snprintf(last_value, sizeof last_value, "%.12g", out);
    char line[200];
    snprintf(line, sizeof line, "= %s %s", last_value, units[b].sym);
    set_result_u8(line);
    EnableWindow(v_insert, TRUE);
}

/* ---------- ventana ---------- */

/* coloca los controles */
static void layout(HWND hwnd)
{
    RECT rc;
    GetClientRect(hwnd, &rc);
    int m = S(12), lw = S(80), h = S(26), gap = S(10), x2 = m + lw;
    int fw = rc.right - x2 - m;
    int y = m;
    MoveWindow(v_lcat, m, y, lw, h, TRUE);   MoveWindow(v_cat, x2, y, fw, S(320), TRUE);   y += h + gap;
    MoveWindow(v_lvalue, m, y, lw, h, TRUE); MoveWindow(v_value, x2, y, fw, h, TRUE);      y += h + gap;
    MoveWindow(v_lfrom, m, y, lw, h, TRUE);  MoveWindow(v_from, x2, y, fw - S(46), S(320), TRUE);
    MoveWindow(v_swap, x2 + fw - S(40), y, S(40), h * 2 + gap, TRUE);                     y += h + gap;
    MoveWindow(v_lto, m, y, lw, h, TRUE);    MoveWindow(v_to, x2, y, fw - S(46), S(320), TRUE); y += h + gap;
    MoveWindow(v_result, m, y, rc.right - 2 * m, S(40), TRUE);                             y += S(40) + gap;
    MoveWindow(v_insert, m, y, S(200), S(30), TRUE);
    MoveWindow(v_edit, rc.right - m - S(150), y, S(150), S(30), TRUE);
    y += S(30) + gap;
    MoveWindow(v_note, m, y, rc.right - 2 * m, S(36), TRUE);
}

/* nota con la conversión que repiten las teclas cnv> y <cnv */
static void update_note(void)
{
    char buf[300];
    if (g.cnv_from[0] && g.cnv_to[0])
        snprintf(buf, sizeof buf, T("Las teclas cnv> y <cnv repiten la conversión %s → %s (y la inversa)."), g.cnv_from, g.cnv_to);
    else
        snprintf(buf, sizeof buf, "%s", T("Al insertar, las teclas cnv> y <cnv de la calculadora repetirán esta conversión."));
    set_result_u8_to(v_note, buf);
}

/* cambió el DPI: aplica las fuentes nuevas */
void convert_fonts_changed(void)
{
    if (!g.convert) return;
    set_font_tree(g.convert, g.font_ui);
    SendMessageW(v_result, WM_SETFONT, (WPARAM)g.font_input, TRUE);
    SendMessageW(v_value, WM_SETFONT, (WPARAM)g.font_input, TRUE);
    layout(g.convert);
}

/* crea un control hijo visible */
static HWND child(HWND parent, const wchar_t *cls, const wchar_t *text, DWORD style, int id, DWORD ex)
{
    return CreateWindowExW(ex, cls, text, WS_CHILD | WS_VISIBLE | style, 0, 0, 0, 0, parent,
                           (HMENU)(INT_PTR)id, g.inst, NULL);
}

/* Editar unidades: abre la tabla units en la ventana Tablas */
static void open_table(void)
{
    tables_show_named("units");
}

/* cambio de idioma: textos y listas con los nombres traducidos, conservando lo elegido */
void convert_relabel(void)
{
    if (!g.convert) return;
    SetWindowTextW(g.convert, TW("Conversión de unidades — AmazingCalc"));
    SetWindowTextW(v_lcat, TW("Magnitud:"));
    SetWindowTextW(v_lvalue, TW("&Valor:"));
    SetWindowTextW(v_lfrom, TW("&De:"));
    SetWindowTextW(v_lto, TW("&A:"));
    SetWindowTextW(v_insert, TW("&Insertar en la calculadora"));
    SetWindowTextW(v_edit, TW("&Editar unidades..."));
    update_note();
    /* vuelve a llenar las listas con los nombres traducidos, conservando lo elegido */
    if (nunits > 0) {
        int c = (int)SendMessageW(v_cat, CB_GETCURSEL, 0, 0);
        int a = (int)SendMessageW(v_from, CB_GETCURSEL, 0, 0), b = (int)SendMessageW(v_to, CB_GETCURSEL, 0, 0);
        fill_categories();
        SendMessageW(v_cat, CB_SETCURSEL, (WPARAM)c, 0);
        fill_units();
        SendMessageW(v_from, CB_SETCURSEL, (WPARAM)a, 0);
        SendMessageW(v_to, CB_SETCURSEL, (WPARAM)b, 0);
    }
    recompute();
}

/* procedimiento de la ventana de conversión (mensajes de Windows) */
static LRESULT CALLBACK convert_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_CREATE:
        g.convert = hwnd;
        v_lcat   = child(hwnd, L"STATIC", L"", SS_CENTERIMAGE, IDV_LCAT, 0);
        v_cat    = child(hwnd, L"COMBOBOX", NULL, WS_TABSTOP | WS_VSCROLL | CBS_DROPDOWNLIST, IDV_CAT, 0);
        v_lvalue = child(hwnd, L"STATIC", L"", SS_CENTERIMAGE, IDV_LVALUE, 0);
        v_value  = child(hwnd, L"EDIT", L"1", WS_TABSTOP | ES_AUTOHSCROLL, IDV_VALUE, WS_EX_CLIENTEDGE);
        v_lfrom  = child(hwnd, L"STATIC", L"", SS_CENTERIMAGE, IDV_LFROM, 0);
        v_from   = child(hwnd, L"COMBOBOX", NULL, WS_TABSTOP | WS_VSCROLL | CBS_DROPDOWNLIST, IDV_FROM, 0);
        v_lto    = child(hwnd, L"STATIC", L"", SS_CENTERIMAGE, IDV_LTO, 0);
        v_to     = child(hwnd, L"COMBOBOX", NULL, WS_TABSTOP | WS_VSCROLL | CBS_DROPDOWNLIST, IDV_TO, 0);
        v_swap   = child(hwnd, L"BUTTON", L"⇅", WS_TABSTOP, IDV_SWAP, 0);
        v_result = child(hwnd, L"STATIC", L"", SS_CENTERIMAGE | SS_ENDELLIPSIS | SS_NOPREFIX, IDV_RESULT, 0);
        v_insert = child(hwnd, L"BUTTON", L"", WS_TABSTOP | BS_DEFPUSHBUTTON, IDV_INSERT, 0);
        v_edit   = child(hwnd, L"BUTTON", L"", WS_TABSTOP, IDV_EDIT, 0);
        v_note   = child(hwnd, L"STATIC", L"", SS_NOPREFIX, IDV_NOTE, 0);
        tr_tooltip(v_cat, "Magnitud: longitud, masa, temperatura, monedas del euro...");
        tr_tooltip(v_value, "Valor que se convierte. Acepta expresiones: 3*12, pi, ans.");
        tr_tooltip(v_from, "Unidad de origen.");
        tr_tooltip(v_to, "Unidad de destino.");
        tr_tooltip(v_swap, "Intercambiar unidades");
        tr_tooltip(v_insert, "Escribe el resultado en la calculadora; después cnv> y <cnv repiten esta conversión.");
        tr_tooltip(v_edit, "Abre la tabla de unidades para agregar o cambiar unidades.");
        convert_fonts_changed();
        if (load_units()) {
            fill_categories();
            fill_units();
        }
        convert_relabel();
        return 0;
    case WM_SIZE:
        layout(hwnd);
        return 0;
    case WM_COMMAND:
        switch (LOWORD(wp)) {
        case IDV_CAT:
            if (HIWORD(wp) == CBN_SELCHANGE) { fill_units(); recompute(); }
            break;
        case IDV_FROM:
        case IDV_TO:
            if (HIWORD(wp) == CBN_SELCHANGE) recompute();
            break;
        case IDV_VALUE:
            if (HIWORD(wp) == EN_CHANGE) recompute();
            break;
        case IDV_SWAP: {
            int a = (int)SendMessageW(v_from, CB_GETCURSEL, 0, 0), b = (int)SendMessageW(v_to, CB_GETCURSEL, 0, 0);
            SendMessageW(v_from, CB_SETCURSEL, (WPARAM)b, 0);
            SendMessageW(v_to, CB_SETCURSEL, (WPARAM)a, 0);
            recompute();
            break;
        }
        case IDV_INSERT:
        case IDOK:   /* Enter */
            if (last_value[0]) {
                int a = combo_data(v_from), b = combo_data(v_to);
                if (a >= 0 && b >= 0) app_conversion_set(units[a].sym, units[b].sym);   /* para cnv> y <cnv */
                update_note();
                wchar_t *w = u8_to_w(last_value);
                if (w) { SetForegroundWindow(g.main); app_insert(w); free(w); }
            }
            break;
        case IDCANCEL:   /* Esc */
            DestroyWindow(hwnd);
            break;
        case IDV_EDIT:
            open_table();
            break;
        }
        return 0;
    case WM_CTLCOLORSTATIC: case WM_CTLCOLOREDIT: case WM_CTLCOLORLISTBOX: case WM_CTLCOLORBTN: {
        LRESULT br = theme_ctlcolor(msg, wp, lp);
        if ((HWND)lp == v_result) SetTextColor((HDC)wp, TC(g.th->accent));   /* resultado en color de acento */
        return br;
    }
    case WM_ACTIVATE:
        /* la tabla pudo editarse en otro programa */
        if (LOWORD(wp) != WA_INACTIVE && v_cat && nunits == 0 && load_units()) { fill_categories(); fill_units(); recompute(); }
        return 0;
    case WM_DPICHANGED: {
        RECT *r = (RECT *)lp;
        SetWindowPos(hwnd, NULL, r->left, r->top, r->right - r->left, r->bottom - r->top, SWP_NOZORDER | SWP_NOACTIVATE);
        return 0;
    }
    case WM_DESTROY:
        g.convert = NULL;
        v_cat = NULL;
        free(units);
        units = NULL;
        nunits = 0;
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

/* abre la ventana de conversión (o la trae al frente) */
void convert_show(void)
{
    if (g.convert) {
        if (IsIconic(g.convert)) ShowWindow(g.convert, SW_RESTORE);
        SetForegroundWindow(g.convert);
        return;
    }
    static int registered;
    if (!registered) {
        WNDCLASSEXW wc = { sizeof wc };
        wc.lpfnWndProc = convert_proc;
        wc.hInstance = g.inst;
        wc.hCursor = LoadCursorW(NULL, (LPCWSTR)IDC_ARROW);
        wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
        wc.lpszClassName = L"AmazingCalcConvert";
        wc.hIcon = LoadIconW(g.inst, MAKEINTRESOURCEW(1));
        RegisterClassExW(&wc);
        registered = 1;
    }
    HWND h = CreateWindowExW(0, L"AmazingCalcConvert", TW("Conversión de unidades — AmazingCalc"),
                             WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_THICKFRAME,
                             CW_USEDEFAULT, CW_USEDEFAULT, S(460), S(385), g.main, NULL, g.inst, NULL);
    if (!h) return;
    theme_apply(h);
    ShowWindow(h, SW_SHOWNORMAL);
    SetFocus(v_value);
    SendMessageW(v_value, EM_SETSEL, 0, -1);
}

/* la tabla de unidades cambió (se editó en el visor de tablas): se vuelve a leer */
void convert_data_changed(void)
{
    if (!g.convert) return;
    if (load_units()) convert_relabel();
}