/* constantes.c — ventana de constantes físicas (Win32), como el botón cnst de las calculadoras.
 *
 * Arriba se busca una constante (por nombre, símbolo o unidad) y se filtra por grupo; la lista
 * muestra nombre, símbolo, valor y unidad (un clic en un encabezado ordena por esa columna).
 * "Insertar valor" pone el número en la línea de entrada; "Insertar constante(...)" pone la
 * llamada, que toma el valor de la tabla al calcular. "Agregar", "Modificar" y "Borrar" editan
 * la tabla datos/constantes.csv dentro del programa.
 *
 * Los datos están en ../common/constantes.c; aquí sólo están las ventanas. */
#include "gui.h"
#include "constantes.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

enum {
    IDK_LSEARCH = 100, IDK_SEARCH, IDK_LGROUP, IDK_GROUP, IDK_LIST, IDK_DETAIL,
    IDK_INSERT, IDK_FORMULA, IDK_ADD, IDK_EDIT, IDK_DELETE
};

static HWND k_lsearch, k_search, k_lgroup, k_group, k_list, k_detail;
static HWND k_insert, k_formula, k_add, k_edit, k_delete;
static int  loaded;                  /* 1 si la tabla se leyó bien */
static int  sort_col = -1, sort_desc;   /* orden de la lista (-1 = el de la tabla) */

/* ---------- utilidades ---------- */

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

static void lv_cell(HWND lv, int row, int col, const char *text, LPARAM data)
{
    wchar_t *w = u8_to_w(text);
    LVITEMW it = { 0 };
    it.iItem = row;
    it.iSubItem = col;
    it.pszText = w ? w : (wchar_t *)L"";
    if (col == 0) {
        it.mask = LVIF_TEXT | LVIF_PARAM;
        it.lParam = data;
        SendMessageW(lv, LVM_INSERTITEMW, 0, (LPARAM)&it);
    } else {
        SendMessageW(lv, LVM_SETITEMTEXTW, (WPARAM)row, (LPARAM)&it);
    }
    free(w);
}

/* constante de la fila elegida (su índice en ../common/constantes.c), o -1 */
static int selected_const(void)
{
    int row = ListView_GetNextItem(k_list, -1, LVNI_SELECTED);
    if (row < 0) return -1;
    LVITEMW it = { 0 };
    it.mask = LVIF_PARAM;
    it.iItem = row;
    SendMessageW(k_list, LVM_GETITEMW, 0, (LPARAM)&it);
    return (int)it.lParam;
}

/* elige la fila de la constante index y la deja a la vista */
static void select_const(int index)
{
    LVFINDINFOW fi = { 0 };
    fi.flags = LVFI_PARAM;
    fi.lParam = index;
    int row = (int)SendMessageW(k_list, LVM_FINDITEMW, (WPARAM)-1, (LPARAM)&fi);
    if (row < 0 && ListView_GetItemCount(k_list) > 0) row = 0;
    if (row < 0) return;
    ListView_SetItemState(k_list, row, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
    ListView_EnsureVisible(k_list, row, FALSE);
}

/* ---------- lista ---------- */

static void set_columns(void)
{
    lv_column(k_list, 0, "Nombre", S(260), 0);
    lv_column(k_list, 1, "Símbolo", S(80), 0);
    lv_column(k_list, 2, "Valor", S(150), 1);
    lv_column(k_list, 3, "Unidad", S(90), 0);
}

/* la columna del nombre ocupa el ancho que dejan las demás */
static void fit_first_column(void)
{
    RECT rc;
    GetClientRect(k_list, &rc);
    int rest = 0;
    for (int j = 1; j < 4; j++) rest += ListView_GetColumnWidth(k_list, j);
    int w = rc.right - rest - GetSystemMetricsForDpi(SM_CXVSCROLL, g.dpi);
    if (w < S(140)) w = S(140);
    ListView_SetColumnWidth(k_list, 0, w);
}

/* comparación para ListView_SortItems (datos: índices de las constantes) */
static int CALLBACK compare_rows(LPARAM a, LPARAM b, LPARAM unused)
{
    (void)unused;
    const Const *x = const_get((int)a), *y = const_get((int)b);
    int r = 0;
    if (x && y) {
        if (sort_col == 2) {
            r = x->v < y->v ? -1 : x->v > y->v;
        } else {
            static const int FIELD[] = { CF_NAME, CF_SYM, CF_VALUE, CF_UNIT };
            int f = FIELD[sort_col];
            wchar_t *wa = u8_to_w(const_text(x, f));
            wchar_t *wb = u8_to_w(const_text(y, f));
            if (wa && wb) r = CompareStringEx(LOCALE_NAME_USER_DEFAULT, LINGUISTIC_IGNORECASE, wa, -1, wb, -1, NULL, NULL, 0) - 2;
            free(wa);
            free(wb);
        }
    }
    if (r == 0) r = a < b ? -1 : a > b;
    return sort_desc ? -r : r;
}

/* ordena la lista y marca la flecha en el encabezado */
static void apply_sort(void)
{
    if (sort_col >= 0) ListView_SortItems(k_list, compare_rows, 0);
    HWND hd = ListView_GetHeader(k_list);
    for (int j = 0; hd && j < Header_GetItemCount(hd); j++) {
        HDITEMW hi = { 0 };
        hi.mask = HDI_FORMAT;
        Header_GetItem(hd, j, &hi);
        hi.fmt &= ~(HDF_SORTUP | HDF_SORTDOWN);
        if (j == sort_col) hi.fmt |= sort_desc ? HDF_SORTDOWN : HDF_SORTUP;
        Header_SetItem(hd, j, &hi);
    }
}

/* grupo elegido en la lista desplegable (NULL = todos) */
static const char *chosen_group(void)
{
    int sel = (int)SendMessageW(k_group, CB_GETCURSEL, 0, 0);
    if (sel <= 0) return NULL;
    int idx = (int)SendMessageW(k_group, CB_GETITEMDATA, (WPARAM)sel, 0);
    const Const *k = const_get(idx);
    return k ? k->f[CF_GROUP] : NULL;
}

/* llena la lista de grupos (dato de cada uno: una constante del grupo), conservando lo elegido */
static void fill_groups(void)
{
    char keep[128] = "";
    const char *cg = chosen_group();
    if (cg) snprintf(keep, sizeof keep, "%s", cg);
    SendMessageW(k_group, CB_RESETCONTENT, 0, 0);
    SendMessageW(k_group, CB_ADDSTRING, 0, (LPARAM)TW("Todos"));
    const char *groups[64];
    int n = const_groups(groups, 64), sel = 0;
    for (int i = 0; i < n; i++) {
        int first = -1;
        for (int k = 0; k < const_count() && first < 0; k++) if (strcmp(const_get(k)->f[CF_GROUP], groups[i]) == 0) first = k;
        int pos = (int)SendMessageW(k_group, CB_ADDSTRING, 0, (LPARAM)TW(const_group_text(groups[i])));
        SendMessageW(k_group, CB_SETITEMDATA, (WPARAM)pos, (LPARAM)first);
        if (keep[0] && strcmp(keep, groups[i]) == 0) sel = pos;
    }
    SendMessageW(k_group, CB_SETCURSEL, (WPARAM)sel, 0);
}

/* muestra el detalle de la constante elegida y activa los botones */
static void show_detail(void)
{
    int i = selected_const();
    const Const *k = const_get(i);
    BOOL on = k != NULL;
    EnableWindow(k_insert, on);
    EnableWindow(k_formula, on);
    EnableWindow(k_edit, on);
    EnableWindow(k_delete, on);
    if (!k) {
        set_text_u8(k_detail, loaded ? T("Elija una constante de la lista.") : "");
        return;
    }
    char buf[900], f[160];
    snprintf(f, sizeof f, T("constante(\"%s\")"), k->f[CF_SYM]);
    snprintf(buf, sizeof buf, "%s = %s %s\r\n%s%s%s  ·  %s %s", k->f[CF_SYM], k->f[CF_VALUE], k->f[CF_UNIT],
             const_text(k, CF_NAME), k->f[CF_GROUP][0] ? "  ·  " : "", k->f[CF_GROUP][0] ? const_text(k, CF_GROUP) : "",
             T("en expresiones:"), f);
    set_text_u8(k_detail, buf);
    wchar_t lbl[96];
    _snwprintf(lbl, 96, TW("Insertar %ls"), TW("constante(…)"));
    lbl[95] = 0;
    SetWindowTextW(k_formula, lbl);
}

/* llena la lista con las constantes que coinciden con la búsqueda y el grupo */
static void fill_list(int keep)
{
    char *filter = window_text_u8(k_search);
    const char *group = chosen_group();
    SendMessageW(k_list, WM_SETREDRAW, FALSE, 0);
    ListView_DeleteAllItems(k_list);
    int row = 0;
    for (int i = 0; i < const_count(); i++) {
        if (!const_match(i, group, filter)) continue;
        const Const *k = const_get(i);
        lv_cell(k_list, row, 0, const_text(k, CF_NAME), i);
        lv_cell(k_list, row, 1, k->f[CF_SYM], 0);
        lv_cell(k_list, row, 2, k->f[CF_VALUE], 0);
        lv_cell(k_list, row, 3, k->f[CF_UNIT], 0);
        row++;
    }
    free(filter);
    apply_sort();
    SendMessageW(k_list, WM_SETREDRAW, TRUE, 0);
    InvalidateRect(k_list, NULL, TRUE);
    select_const(keep);
    show_detail();
}

/* lee la tabla y llena las listas */
static void load_all(void)
{
    char err[512];
    loaded = const_load(g.calc, err, sizeof err);
    fill_groups();
    fill_list(0);
    if (!loaded) set_text_u8(k_detail, err);
}

/* ---------- insertar ---------- */

static void insert_text(const char *s)
{
    wchar_t *w = u8_to_w(s);
    if (!w) return;
    SetForegroundWindow(g.main);
    app_insert(w);
    free(w);
}

static void insert_value(void)
{
    const Const *k = const_get(selected_const());
    if (k) insert_text(k->f[CF_VALUE]);
}

static void insert_formula(void)
{
    const Const *k = const_get(selected_const());
    if (!k) return;
    char buf[200];
    snprintf(buf, sizeof buf, T("constante(\"%s\")"), k->f[CF_SYM]);
    insert_text(buf);
}

/* ---------- editor de una constante (ventana modal) ---------- */

enum { IDE_LABEL0 = 300, IDE_FIELD0 = 320, IDE_ERROR = 340, IDE_OK, IDE_CANCEL };

static HWND e_label[CF_N], e_field[CF_N], e_error, e_ok, e_cancel;
static int  e_index;    /* constante que se modifica, o -1 si es nueva */
static int  e_done;     /* 0 abierto, 1 guardado, 2 cancelado */

static void edit_layout(HWND hwnd)
{
    RECT rc;
    GetClientRect(hwnd, &rc);
    int m = S(14), lw = S(80), h = S(26), gap = S(8), x2 = m + lw, fw = rc.right - x2 - m, y = m;
    for (int f = 0; f < CF_N; f++) {
        MoveWindow(e_label[f], m, y, lw, h, TRUE);
        MoveWindow(e_field[f], x2, y, fw, f == CF_GROUP ? S(220) : h, TRUE);
        y += h + gap;
    }
    MoveWindow(e_error, m, y, rc.right - 2 * m, S(36), TRUE);
    MoveWindow(e_ok, rc.right - m - S(200) - gap, rc.bottom - m - S(30), S(100), S(30), TRUE);
    MoveWindow(e_cancel, rc.right - m - S(100), rc.bottom - m - S(30), S(100), S(30), TRUE);
}

/* lee los campos y guarda; si algo está mal lo dice y la ventana sigue abierta */
static void edit_save(HWND hwnd)
{
    char *v[CF_N];
    for (int f = 0; f < CF_N; f++) v[f] = window_text_u8(e_field[f]);
    const char *fields[CF_N];
    for (int f = 0; f < CF_N; f++) fields[f] = v[f] ? v[f] : "";
    char err[512] = "";
    if (const_save(g.calc, e_index, fields, err, sizeof err)) {
        e_done = 1;
        DestroyWindow(hwnd);
    } else {
        set_text_u8(e_error, err);
        MessageBeep(MB_ICONWARNING);
    }
    for (int f = 0; f < CF_N; f++) free(v[f]);
}

static LRESULT CALLBACK edit_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_CREATE: {
        static const char *const LABELS[CF_N] = { "&Símbolo:", "&Nombre:", "&Valor:", "&Unidad:", "&Grupo:" };
        for (int f = 0; f < CF_N; f++) {
            e_label[f] = child(hwnd, L"STATIC", TW(LABELS[f]), SS_CENTERIMAGE, IDE_LABEL0 + f, 0);
            if (f == CF_GROUP)
                e_field[f] = child(hwnd, L"COMBOBOX", NULL, WS_TABSTOP | WS_VSCROLL | CBS_DROPDOWN | CBS_AUTOHSCROLL, IDE_FIELD0 + f, 0);
            else
                e_field[f] = child(hwnd, L"EDIT", L"", WS_TABSTOP | ES_AUTOHSCROLL, IDE_FIELD0 + f, WS_EX_CLIENTEDGE);
        }
        e_error  = child(hwnd, L"STATIC", L"", SS_NOPREFIX, IDE_ERROR, 0);
        e_ok     = child(hwnd, L"BUTTON", TW("Guardar"), WS_TABSTOP | BS_DEFPUSHBUTTON, IDE_OK, 0);
        e_cancel = child(hwnd, L"BUTTON", TW("Cancelar"), WS_TABSTOP, IDE_CANCEL, 0);
        set_font_tree(hwnd, g.font_ui);
        SendMessageW(e_field[CF_VALUE], WM_SETFONT, (WPARAM)g.font_mono, TRUE);
        /* los grupos que ya existen, para elegir uno (o escribir otro) */
        const char *groups[64];
        int n = const_groups(groups, 64);
        for (int i = 0; i < n; i++) {
            wchar_t *w = u8_to_w(const_group_text(groups[i]));
            if (w) { SendMessageW(e_field[CF_GROUP], CB_ADDSTRING, 0, (LPARAM)w); free(w); }
        }
        const Const *k = const_get(e_index);
        for (int f = 0; f < CF_N; f++) set_text_u8(e_field[f], k ? const_text(k, f) : "");
        return 0;
    }
    case WM_SIZE:
        edit_layout(hwnd);
        return 0;
    case WM_COMMAND:
        switch (LOWORD(wp)) {
        case IDE_OK: case IDOK: edit_save(hwnd); break;
        case IDE_CANCEL: case IDCANCEL: e_done = 2; DestroyWindow(hwnd); break;
        }
        return 0;
    case WM_CLOSE:
        e_done = 2;
        DestroyWindow(hwnd);
        return 0;
    case WM_CTLCOLORSTATIC: case WM_CTLCOLOREDIT: case WM_CTLCOLORLISTBOX: case WM_CTLCOLORBTN: {
        LRESULT br = theme_ctlcolor(msg, wp, lp);
        if ((HWND)lp == e_error) SetTextColor((HDC)wp, TC(g.th->error));
        return br;
    }
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

/* abre el editor (modal) para la constante index (-1 = nueva); 1 si se guardó */
static int edit_const(HWND owner, int index)
{
    static int registered;
    if (!registered) {
        WNDCLASSEXW wc = { sizeof wc };
        wc.lpfnWndProc = edit_proc;
        wc.hInstance = g.inst;
        wc.hCursor = LoadCursorW(NULL, (LPCWSTR)IDC_ARROW);
        wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
        wc.lpszClassName = L"AmazingCalcConstEdit";
        wc.hIcon = LoadIconW(g.inst, MAKEINTRESOURCEW(1));
        RegisterClassExW(&wc);
        registered = 1;
    }
    e_index = index;
    e_done = 0;
    RECT r;
    GetWindowRect(owner, &r);
    HWND h = CreateWindowExW(WS_EX_DLGMODALFRAME, L"AmazingCalcConstEdit",
                             TW(index < 0 ? "Agregar constante" : "Modificar constante"),
                             WS_POPUP | WS_CAPTION | WS_SYSMENU, r.left + S(60), r.top + S(80), S(440), S(330),
                             owner, NULL, g.inst, NULL);
    if (!h) return 0;
    theme_apply(h);
    EnableWindow(owner, FALSE);
    ShowWindow(h, SW_SHOWNORMAL);
    SetFocus(e_field[index < 0 ? CF_SYM : CF_VALUE]);
    SendMessageW(e_field[index < 0 ? CF_SYM : CF_VALUE], EM_SETSEL, 0, -1);
    MSG m;
    while (!e_done && GetMessageW(&m, NULL, 0, 0) > 0) {
        if (IsWindow(h) && IsDialogMessageW(h, &m)) continue;
        TranslateMessage(&m);
        DispatchMessageW(&m);
    }
    EnableWindow(owner, TRUE);
    SetForegroundWindow(owner);
    return e_done == 1;
}

/* después de agregar o modificar: vuelve a llenar las listas y elige la constante sym */
static void reload_and_select(const char *sym)
{
    fill_groups();
    int want = 0;
    for (int i = 0; i < const_count(); i++) if (strcmp(const_get(i)->f[CF_SYM], sym) == 0) want = i;
    fill_list(want);
    app_after_run();   /* el visor de tablas pudo estar mostrando la tabla */
}

static void do_add(HWND hwnd)
{
    if (!loaded) return;
    int before = const_count();
    if (edit_const(hwnd, -1) && const_count() > before) {
        SetWindowTextW(k_search, L"");
        SendMessageW(k_group, CB_SETCURSEL, 0, 0);
        reload_and_select(const_get(const_count() - 1)->f[CF_SYM]);
    }
}

static void do_edit(HWND hwnd)
{
    int i = selected_const();
    if (i < 0) return;
    if (edit_const(hwnd, i)) {
        const Const *k = const_get(i);
        char sym[128];
        snprintf(sym, sizeof sym, "%s", k ? k->f[CF_SYM] : "");
        reload_and_select(sym);
    }
}

static void do_delete(HWND hwnd)
{
    int i = selected_const();
    const Const *k = const_get(i);
    if (!k) return;
    wchar_t q[600];
    wchar_t *name = u8_to_w(const_text(k, CF_NAME));
    _snwprintf(q, 600, TW("¿Borrar la constante «%ls» de la tabla?"), name ? name : L"");
    q[599] = 0;
    free(name);
    if (MessageBoxW(hwnd, q, TW("Borrar constante"), MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) != IDYES) return;
    char err[512] = "";
    if (!const_delete(g.calc, i, err, sizeof err)) {
        set_text_u8(k_detail, err);
        return;
    }
    fill_groups();
    fill_list(i < const_count() ? i : const_count() - 1);
    app_after_run();
}

/* ---------- ventana ---------- */

static void layout(HWND hwnd)
{
    RECT rc;
    GetClientRect(hwnd, &rc);
    int m = S(12), h = S(26), gap = S(8), bh = S(30);
    int w = rc.right - 2 * m, y = m;
    int lw = S(60), gl = S(55), gw = S(190);
    int sw = w - lw - gl - gw - gap * 2;
    MoveWindow(k_lsearch, m, y, lw, h, TRUE);
    MoveWindow(k_search, m + lw, y, sw, h, TRUE);
    MoveWindow(k_lgroup, m + lw + sw + gap * 2, y, gl, h, TRUE);
    MoveWindow(k_group, rc.right - m - gw, y, gw, S(300), TRUE);
    y += h + gap;
    int detail_h = S(44);
    int list_h = rc.bottom - y - gap - detail_h - gap - bh - gap - bh - m;
    if (list_h < S(80)) list_h = S(80);
    MoveWindow(k_list, m, y, w, list_h, TRUE);
    fit_first_column();
    y += list_h + gap;
    MoveWindow(k_detail, m, y, w, detail_h, TRUE);
    y += detail_h + gap;
    int bw = (w - gap) / 2;
    MoveWindow(k_insert, m, y, bw, bh, TRUE);
    MoveWindow(k_formula, m + bw + gap, y, w - bw - gap, bh, TRUE);
    y += bh + gap;
    int ew = (w - 2 * gap) / 3;
    MoveWindow(k_add, m, y, ew, bh, TRUE);
    MoveWindow(k_edit, m + ew + gap, y, ew, bh, TRUE);
    MoveWindow(k_delete, m + 2 * (ew + gap), y, w - 2 * (ew + gap), bh, TRUE);
}

void constants_fonts_changed(void)
{
    if (!g.constants) return;
    set_font_tree(g.constants, g.font_ui);
    set_columns();
    layout(g.constants);
}

void constants_relabel(void)
{
    if (!g.constants) return;
    SetWindowTextW(g.constants, TW("Constantes físicas — AmazingCalc"));
    SetWindowTextW(k_lsearch, TW("&Buscar:"));
    SetWindowTextW(k_lgroup, TW("&Grupo:"));
    SetWindowTextW(k_insert, TW("&Insertar valor"));
    SetWindowTextW(k_add, TW("&Agregar..."));
    SetWindowTextW(k_edit, TW("&Modificar..."));
    SetWindowTextW(k_delete, TW("B&orrar"));
    set_columns();
    fill_groups();
    fill_list(selected_const() >= 0 ? selected_const() : 0);
    layout(g.constants);
}

static LRESULT CALLBACK constants_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_CREATE:
        g.constants = hwnd;
        k_lsearch = child(hwnd, L"STATIC", L"", SS_CENTERIMAGE, IDK_LSEARCH, 0);
        k_search  = child(hwnd, L"EDIT", L"", WS_TABSTOP | ES_AUTOHSCROLL, IDK_SEARCH, WS_EX_CLIENTEDGE);
        k_lgroup  = child(hwnd, L"STATIC", L"", SS_CENTERIMAGE | SS_RIGHT, IDK_LGROUP, 0);
        k_group   = child(hwnd, L"COMBOBOX", NULL, WS_TABSTOP | WS_VSCROLL | CBS_DROPDOWNLIST, IDK_GROUP, 0);
        k_list    = CreateWindowExW(WS_EX_CLIENTEDGE, WC_LISTVIEWW, NULL,
                        WS_CHILD | WS_VISIBLE | WS_TABSTOP | LVS_REPORT | LVS_SHOWSELALWAYS | LVS_SINGLESEL,
                        0, 0, 0, 0, hwnd, (HMENU)(INT_PTR)IDK_LIST, g.inst, NULL);
        ListView_SetExtendedListViewStyle(k_list, LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES | LVS_EX_DOUBLEBUFFER | LVS_EX_LABELTIP);
        k_detail  = child(hwnd, L"STATIC", L"", SS_NOPREFIX, IDK_DETAIL, 0);
        k_insert  = child(hwnd, L"BUTTON", L"", WS_TABSTOP | BS_DEFPUSHBUTTON, IDK_INSERT, 0);
        k_formula = child(hwnd, L"BUTTON", L"", WS_TABSTOP, IDK_FORMULA, 0);
        k_add     = child(hwnd, L"BUTTON", L"", WS_TABSTOP, IDK_ADD, 0);
        k_edit    = child(hwnd, L"BUTTON", L"", WS_TABSTOP, IDK_EDIT, 0);
        k_delete  = child(hwnd, L"BUTTON", L"", WS_TABSTOP, IDK_DELETE, 0);
        tr_tooltip(k_search, "Busca por símbolo, nombre o grupo mientras escribe.");
        tr_tooltip(k_group, "Muestra sólo las constantes de un grupo.");
        tr_tooltip(k_list, "Constantes CODATA 2022. Doble clic o Enter inserta el valor; clic en un título ordena.");
        tr_tooltip(k_insert, "Escribe el valor de la constante en la calculadora.");
        tr_tooltip(k_formula, "Escribe la llamada constante(\"símbolo\"), que siempre usa el valor de la tabla.");
        tr_tooltip(k_add, "Agrega una constante propia.");
        tr_tooltip(k_edit, "Cambia la constante elegida.");
        tr_tooltip(k_delete, "Borra la constante elegida.");
        set_font_tree(hwnd, g.font_ui);
        set_columns();
        load_all();
        constants_relabel();
        return 0;
    case WM_SIZE:
        layout(hwnd);
        return 0;
    case WM_GETMINMAXINFO: {
        MINMAXINFO *mm = (MINMAXINFO *)lp;
        mm->ptMinTrackSize.x = S(520);
        mm->ptMinTrackSize.y = S(400);
        return 0;
    }
    case WM_NOTIFY: {
        NMHDR *nh = (NMHDR *)lp;
        if (nh->idFrom != IDK_LIST) return 0;
        if (nh->code == LVN_ITEMCHANGED) {
            NMLISTVIEW *nl = (NMLISTVIEW *)lp;
            if ((nl->uNewState ^ nl->uOldState) & LVIS_SELECTED) show_detail();
        } else if (nh->code == LVN_COLUMNCLICK) {
            int c = ((NMLISTVIEW *)lp)->iSubItem;
            if (sort_col == c) sort_desc = !sort_desc;
            else { sort_col = c; sort_desc = c == 2; }   /* los valores, de mayor a menor */
            apply_sort();
            int row = ListView_GetNextItem(k_list, -1, LVNI_SELECTED);
            if (row >= 0) ListView_EnsureVisible(k_list, row, FALSE);
        } else if (nh->code == NM_DBLCLK) {
            insert_value();
        } else if (nh->code == LVN_KEYDOWN && ((NMLVKEYDOWN *)lp)->wVKey == VK_DELETE) {
            do_delete(hwnd);
        }
        return 0;
    }
    case WM_COMMAND:
        switch (LOWORD(wp)) {
        case IDK_SEARCH:
            if (HIWORD(wp) == EN_CHANGE) fill_list(selected_const());
            break;
        case IDK_GROUP:
            if (HIWORD(wp) == CBN_SELCHANGE) fill_list(selected_const());
            break;
        case IDOK:   /* Enter: en la búsqueda pasa a la lista; en lo demás inserta el valor */
            if (GetFocus() == k_search) { SetFocus(k_list); break; }
            insert_value();
            break;
        case IDK_INSERT:  insert_value(); break;
        case IDK_FORMULA: insert_formula(); break;
        case IDK_ADD:     do_add(hwnd); break;
        case IDK_EDIT:    do_edit(hwnd); break;
        case IDK_DELETE:  do_delete(hwnd); break;
        case IDCANCEL:    DestroyWindow(hwnd); break;
        }
        return 0;
    case WM_CTLCOLORSTATIC: case WM_CTLCOLOREDIT: case WM_CTLCOLORLISTBOX: case WM_CTLCOLORBTN: {
        LRESULT br = theme_ctlcolor(msg, wp, lp);
        if ((HWND)lp == k_detail) SetTextColor((HDC)wp, TC(loaded ? g.th->accent : g.th->error));
        return br;
    }
    case WM_ACTIVATE:
        if (LOWORD(wp) != WA_INACTIVE && k_list && !loaded) load_all();
        return 0;
    case WM_DPICHANGED: {
        RECT *r = (RECT *)lp;
        SetWindowPos(hwnd, NULL, r->left, r->top, r->right - r->left, r->bottom - r->top, SWP_NOZORDER | SWP_NOACTIVATE);
        return 0;
    }
    case WM_DESTROY:
        g.constants = NULL;
        k_list = NULL;
        const_free();
        loaded = 0;
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

void constants_show(void)
{
    if (g.constants) {
        if (IsIconic(g.constants)) ShowWindow(g.constants, SW_RESTORE);
        SetForegroundWindow(g.constants);
        return;
    }
    static int registered;
    if (!registered) {
        WNDCLASSEXW wc = { sizeof wc };
        wc.lpfnWndProc = constants_proc;
        wc.hInstance = g.inst;
        wc.hCursor = LoadCursorW(NULL, (LPCWSTR)IDC_ARROW);
        wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
        wc.lpszClassName = L"AmazingCalcConstants";
        wc.hIcon = LoadIconW(g.inst, MAKEINTRESOURCEW(1));
        RegisterClassExW(&wc);
        registered = 1;
    }
    HWND h = CreateWindowExW(0, L"AmazingCalcConstants", TW("Constantes físicas — AmazingCalc"),
                             WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT, S(680), S(560),
                             g.main, NULL, g.inst, NULL);
    if (!h) return;
    theme_apply(h);
    ShowWindow(h, SW_SHOWNORMAL);
    SetFocus(k_search);
}

/* la tabla de constantes cambió (se editó en el visor de tablas): se vuelve a leer */
void constants_data_changed(void)
{
    if (g.constants && k_list) load_all();
}