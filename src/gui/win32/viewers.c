/* viewers.c — visor y editor de tablas de la base de datos (datos/amazingcalc.db, SQLite) y
 * visor de memoria: variables y funciones definidas, con opciones para insertarlas u olvidarlas. */
#include "gui.h"
#include "tablavista.h"

#include <commdlg.h>
#include <shellapi.h>
#include <windowsx.h>
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

/* ---------- utilidades de ListView ---------- */

/* vacía una lista: filas y columnas */
static void lv_clear(HWND lv)
{
    ListView_DeleteAllItems(lv);
    while (ListView_DeleteColumn(lv, 0)) {}
}

/* agrega la columna i con su título (right: alineada a la derecha) */
static void lv_add_column(HWND lv, int i, const wchar_t *title, int right)
{
    LVCOLUMNW col = { 0 };
    col.mask = LVCF_TEXT | LVCF_FMT | LVCF_WIDTH;
    col.fmt = right ? LVCFMT_RIGHT : LVCFMT_LEFT;
    col.cx = S(80);
    col.pszText = (wchar_t *)title;
    SendMessageW(lv, LVM_INSERTCOLUMNW, (WPARAM)i, (LPARAM)&col);
}

/* escribe una celda; la columna 0 crea la fila */
static void lv_set(HWND lv, int row, int col, const wchar_t *text)
{
    if (col == 0) {
        LVITEMW it = { 0 };
        it.mask = LVIF_TEXT;
        it.iItem = row;
        it.pszText = (wchar_t *)text;
        SendMessageW(lv, LVM_INSERTITEMW, 0, (LPARAM)&it);
    } else {
        LVITEMW it = { 0 };
        it.iSubItem = col;
        it.pszText = (wchar_t *)text;
        SendMessageW(lv, LVM_SETITEMTEXTW, (WPARAM)row, (LPARAM)&it);
    }
}

/* lv_set con texto UTF-8 */
static void lv_set_u8(HWND lv, int row, int col, const char *text)
{
    wchar_t *w = u8_to_w(text);
    lv_set(lv, row, col, w ? w : L"");
    free(w);
}

/* texto de una celda (liberar con free) */
static wchar_t *lv_get(HWND lv, int row, int col)
{
    wchar_t *buf = malloc(1024 * sizeof *buf);
    if (!buf) return NULL;
    LVITEMW it = { 0 };
    it.iSubItem = col;
    it.pszText = buf;
    it.cchTextMax = 1024;
    SendMessageW(lv, LVM_GETITEMTEXTW, (WPARAM)row, (LPARAM)&it);
    return buf;
}

/* lista en modo de detalle con selección de fila completa y líneas de cuadrícula */
static HWND make_listview(HWND parent, int id)
{
    HWND lv = CreateWindowExW(WS_EX_CLIENTEDGE, WC_LISTVIEWW, NULL,
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | LVS_REPORT | LVS_SHOWSELALWAYS | LVS_SINGLESEL,
        0, 0, 0, 0, parent, (HMENU)(INT_PTR)id, g.inst, NULL);
    ListView_SetExtendedListViewStyle(lv, LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES | LVS_EX_DOUBLEBUFFER | LVS_EX_LABELTIP);
    return lv;
}

/* registra la clase (la primera vez), crea y muestra una ventana con el tema aplicado */
static HWND make_window(const wchar_t *cls, WNDPROC proc, const wchar_t *title, int w, int h)
{
    WNDCLASSEXW wc = { sizeof wc };
    if (!GetClassInfoExW(g.inst, cls, &wc)) {
        wc.cbSize = sizeof wc;
        wc.lpfnWndProc = proc;
        wc.hInstance = g.inst;
        wc.hCursor = LoadCursorW(NULL, (LPCWSTR)IDC_ARROW);
        wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
        wc.lpszClassName = cls;
        wc.hIcon = LoadIconW(g.inst, MAKEINTRESOURCEW(1));
        RegisterClassExW(&wc);
    }
    HWND hwnd = CreateWindowExW(0, cls, title, WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT,
                                S(w), S(h), g.main, NULL, g.inst, NULL);
    if (hwnd) { theme_apply(hwnd); ShowWindow(hwnd, SW_SHOWNORMAL); }
    return hwnd;
}

/* crea un control hijo visible */
static HWND make_child(const wchar_t *cls, const wchar_t *text, DWORD style, HWND parent, int id)
{
    return CreateWindowExW(0, cls, text, WS_CHILD | WS_VISIBLE | style, 0, 0, 0, 0,
                           parent, (HMENU)(INT_PTR)id, g.inst, NULL);
}

/* ======================================================================
 * Visor y editor de tablas
 *
 * Arriba se busca en toda la tabla (o en una columna) mientras se escribe; un clic en el título de
 * una columna ordena por ella (otro clic, al revés; el tercero vuelve al orden guardado). La lista
 * es virtual: muestra las filas de la vista (tablavista.c), y la fila n de la lista es la fila
 * t_view.map[n] de la tabla. Se pueden elegir varias filas (Mayús o Ctrl) para borrarlas,
 * copiarlas (Ctrl+C, con tabuladores, como Excel) o restaurarlas; Ctrl+V pega desde la celda
 * elegida. El botón Más (o el clic derecho) tiene las demás órdenes de filas, columnas y tablas.
 *
 * Se elige una celda con el ratón o con las flechas (← → cambian de columna). F2, doble clic o
 * empezar a escribir la editan en el sitio: Enter guarda, Esc cancela, Tab pasa a la columna
 * siguiente y ↑ ↓ a la fila de arriba o de abajo. Enter fuera del editor (o el botón Insertar)
 * escribe la celda en la calculadora. Cada cambio se guarda en la base al momento; si no se
 * puede (otro programa la tiene ocupada), queda pendiente y el botón Guardar lo reintenta. Si la
 * tabla cambió fuera de esta ventana (otro AmazingCalc abierto), se vuelve a leer antes de editar.
 *
 * Tablas bilingües: con la interfaz en inglés se edita la gemela _en de la columna (la que se
 * ve); con "Mostrar todas las columnas", cada columna tal cual.
 * ====================================================================== */

enum { IDT_LABEL = 100, IDT_COMBO, IDT_RELOAD, IDT_IMPORT, IDT_EXPORT, IDT_INFO, IDT_LIST, IDT_ALL,
       IDT_INSERT, IDT_EDIT, IDT_ADDROW, IDT_DELROW, IDT_ADDCOL, IDT_NEWTABLE, IDT_UNDO, IDT_REDO, IDT_SAVE,
       IDT_MORE, IDT_EDITBOX, IDT_SLABEL, IDT_SEARCH, IDT_INLABEL, IDT_FCOL };
/* órdenes del menú Más (y del clic derecho) */
enum { IDTM_INSROW = 300, IDTM_DUPROW, IDTM_COPY, IDTM_COPYHDR, IDTM_PASTE, IDTM_SELALL, IDTM_RESTROW,
       IDTM_RESTTABLE, IDTM_COLTITLES, IDTM_DELCOL, IDTM_RENAME, IDTM_DUPTABLE, IDTM_DROP, IDTM_BACKUP };

#define MAX_TABLE_FILES 256
#define MAX_VIEW_COLS 256
#define MAX_UNDO 2000
#define T_NBTN 10
#define WM_APP_COMMIT  (WM_APP + 40)   /* el editor perdió el foco: guardar lo escrito */
#define WM_APP_CHECK   (WM_APP + 41)   /* la ventana se activó: ver si la tabla cambió */

static HWND t_label, t_combo, t_reload, t_import, t_export, t_info, t_list, t_all;   /* controles */
static HWND t_slabel, t_search, t_inlabel, t_fcol;   /* Buscar: [...] en: [columna] */
/* Insertar, Editar, Agregar fila, Borrar filas, Agregar columna, Nueva tabla, Deshacer, Rehacer, Guardar, Más */
static HWND t_btn[T_NBTN];
static TView t_view;                 /* filas que se ven y en qué orden */
static int  t_factory;               /* 1 si la tabla mostrada es de fábrica */
static int  t_filling;               /* llenando los controles: sin reaccionar a sus cambios */
static char t_current[128];   /* tabla mostrada */
static char t_shown[128];     /* tabla que muestra la lista (t_current puede tener ya la siguiente) */
static char t_files[MAX_TABLE_FILES][128];   /* tablas de la base de datos */
static int  t_nfiles;
static int  t_cols[MAX_VIEW_COLS];   /* columna de la tabla que muestra cada columna de la lista */
static int  t_ncols;
static int  t_show_all;              /* 1: todas las columnas de la tabla, sin traducir */
static int  t_cur;                   /* columna elegida (de la lista) */
static wchar_t t_note[300];          /* aviso que se agrega a la línea de información */

/* editor en la celda */
static HWND t_edit;
static int  t_edit_row, t_edit_k, t_ending;
static wchar_t t_edit_orig[1100];

/* deshacer y rehacer: cada paso guarda lo que lo vuelve atrás. Los pasos de una misma orden
 * (borrar varias filas, pegar) van juntos: chain = 1 en todos menos el primero */
enum { U_CELL, U_ADDROW, U_DELROW };
typedef struct {
    int    kind, row, col;   /* row, col: fila y columna de la tabla */
    int    chain;            /* 1: se deshace junto con el paso anterior */
    char  *old;  int old_text;
    char **vals; int *texts; int n;   /* fila borrada (U_DELROW) */
} Undo;
static Undo t_undo[MAX_UNDO], t_redo[MAX_UNDO];
static int  t_nundo, t_nredo;

static void tables_load(void);
static void begin_edit(int row, int k, const wchar_t *initial);

/* ---------- deshacer ---------- */

static void undo_free(Undo *u)
{
    free(u->old);
    for (int i = 0; i < u->n; i++) free(u->vals[i]);
    free(u->vals);
    free(u->texts);
    memset(u, 0, sizeof *u);
}

static void redo_clear(void)
{
    for (int i = 0; i < t_nredo; i++) undo_free(&t_redo[i]);
    t_nredo = 0;
}

static void undo_clear(void)
{
    for (int i = 0; i < t_nundo; i++) undo_free(&t_undo[i]);
    t_nundo = 0;
    redo_clear();
}

static void stack_push(Undo *st, int *n, const Undo *u)
{
    if (*n == MAX_UNDO) {
        undo_free(&st[0]);
        memmove(&st[0], &st[1], (MAX_UNDO - 1) * sizeof st[0]);
        (*n)--;
    }
    st[(*n)++] = *u;
}

/* un cambio nuevo: se puede deshacer y ya no hay nada que rehacer */
static void undo_push(const Undo *u)
{
    stack_push(t_undo, &t_nundo, u);
    redo_clear();
}

/* copia del contenido de una celda (texto exacto y si es texto) */
static char *cell_snapshot(int row, int col, int *is_text)
{
    char buf[1024] = "";
    calc_table_cell_exact(g.calc, t_current, row, col, buf, sizeof buf);
    *is_text = calc_table_cell_is_text(g.calc, t_current, row, col);
    size_t n = strlen(buf) + 1;
    char *s = malloc(n);
    if (s) memcpy(s, buf, n);
    return s;
}

/* vuelve a poner en una celda lo copiado con cell_snapshot */
static void cell_restore(int row, int col, const char *txt, int is_text)
{
    if (!txt) txt = "";
    if (*txt && is_text) calc_table_set_text(g.calc, t_current, row, col, txt);
    else calc_table_set_cell(g.calc, t_current, row, col, txt);
}

/* ---------- utilidades ---------- */

/* fila de la tabla que muestra la fila v de la lista (-1 si no hay) */
static int R(int v)
{
    return v >= 0 && v < t_view.n ? t_view.map[v] : -1;
}

/* 1 si el texto es un número (con punto o coma decimal) */
static int looks_number(const char *s)
{
    char tmp[128];
    size_t n = strlen(s);
    if (n == 0 || n >= sizeof tmp) return 0;
    memcpy(tmp, s, n + 1);
    char *comma = strchr(tmp, ',');
    if (comma && !strchr(tmp, '.') && !strchr(comma + 1, ',')) *comma = '.';
    for (const char *p = tmp; *p; p++)
        if (!(isdigit((unsigned char)*p) || *p == '.' || *p == '-' || *p == '+' || *p == 'e' || *p == 'E')) return 0;
    char *end;
    strtod(tmp, &end);
    return end != tmp && *end == 0;
}

/* 1 si la columna de la tabla guarda sobre todo números */
static int column_is_numeric(int col)
{
    int rows = 0, nums = 0, texts = 0;
    char buf[64];
    calc_table_size(g.calc, t_current, &rows, NULL, NULL, 0);
    for (int i = 0; i < rows && nums + texts < 200; i++) {
        if (!calc_table_cell_plain(g.calc, t_current, i, col, buf, sizeof buf) || !buf[0]) continue;
        if (calc_table_cell_is_text(g.calc, t_current, i, col)) texts++;
        else nums++;
    }
    return nums > texts;
}

/* columna de la tabla que se edita desde la columna k de la lista: la que tiene el texto en el
 * idioma de la interfaz (en español la gemela X_es); con todas las columnas a la vista, la misma */
static int edit_col(int k)
{
    int j = t_cols[k];
    return t_show_all ? j : calc_table_lang_col(g.calc, t_current, j);
}

/* fila elegida de la lista (la del foco, si está elegida; si no, la primera elegida), o -1 */
static int t_selected(void)
{
    if (!t_list) return -1;
    int f = ListView_GetNextItem(t_list, -1, LVNI_FOCUSED);
    if (f >= 0 && ListView_GetItemState(t_list, f, LVIS_SELECTED)) return f;
    return ListView_GetNextItem(t_list, -1, LVNI_SELECTED);
}

/* filas de la tabla elegidas en la lista, en el orden en que se ven (liberar con free) */
static int *t_selected_rows(int *n)
{
    *n = 0;
    int cnt = t_list ? ListView_GetSelectedCount(t_list) : 0;
    int *rows = malloc((size_t)(cnt > 0 ? cnt : 1) * sizeof *rows);
    if (!rows) return NULL;
    for (int v = -1; *n < cnt && (v = ListView_GetNextItem(t_list, v, LVNI_SELECTED)) >= 0;)
        if (R(v) >= 0) rows[(*n)++] = R(v);
    return rows;
}

/* elige la fila row (y la hace visible) */
static void t_select(int row)
{
    int n = ListView_GetItemCount(t_list);
    if (n <= 0) return;
    if (row >= n) row = n - 1;
    if (row < 0) row = 0;
    ListView_SetItemState(t_list, -1, 0, LVIS_SELECTED | LVIS_FOCUSED);
    ListView_SetItemState(t_list, row, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
    ListView_EnsureVisible(t_list, row, FALSE);
}

/* activa o desactiva los botones según la tabla y lo que se puede deshacer o guardar */
static void update_buttons(void)
{
    int has = t_current[0] != 0;
    for (int i = 0; i < T_NBTN; i++) EnableWindow(t_btn[i], has);
    EnableWindow(t_btn[5], 1);                                  /* Nueva tabla, siempre */
    EnableWindow(t_btn[6], has && t_nundo > 0);                 /* Deshacer */
    EnableWindow(t_btn[7], has && t_nredo > 0);                 /* Rehacer */
    EnableWindow(t_btn[8], has && calc_table_dirty(g.calc, t_current));   /* Guardar */
    EnableWindow(t_btn[9], 1);                                  /* Más */
}

/* línea de información: filas, columnas, ayuda y avisos */
static void update_info(void)
{
    if (!t_current[0]) return;
    int rows = 0;
    calc_table_size(g.calc, t_current, &rows, NULL, NULL, 0);
    wchar_t info[700];
    if (t_view.n != rows)
        _snwprintf(info, 700, TW("se ven %d de %d filas · %d columnas"), t_view.n, rows, t_ncols);
    else
        _snwprintf(info, 700, TW("%d filas · %d columnas"), rows, t_ncols);
    info[699] = 0;
    wcsncat(info, L" · ", 699 - wcslen(info));
    wcsncat(info, t_factory ? TW("tabla de fábrica") : TW("tabla propia"), 699 - wcslen(info));
    wcsncat(info, L" · ", 699 - wcslen(info));
    wcsncat(info, TW("F2 o doble clic: editar · Enter: insertar en la calculadora"), 699 - wcslen(info));
    if (calc_table_dirty(g.calc, t_current)) {
        wcsncat(info, L" · ", 699 - wcslen(info));
        wcsncat(info, TW("hay cambios sin guardar"), 699 - wcslen(info));
    }
    if (t_note[0]) {
        wcsncat(info, L" · ", 699 - wcslen(info));
        wcsncat(info, t_note, 699 - wcslen(info));
    }
    SetWindowTextW(t_info, info);
    update_buttons();
}

/* texto que se ve en la celda (fila de la tabla, columna k de la lista) */
static void shown_text(int row, int k, char *buf, size_t sz)
{
    buf[0] = 0;
    if (row < 0 || k < 0 || k >= t_ncols) return;
    if (t_show_all) calc_table_cell_plain(g.calc, t_current, row, t_cols[k], buf, sz);
    else calc_table_cell_lang(g.calc, t_current, row, t_cols[k], buf, sz);
}

/* vuelve a dibujar la fila v de la lista (sus textos se piden al dibujar) */
static void update_row(int v)
{
    if (v >= 0) ListView_RedrawItems(t_list, v, v);
}

/* ancho para que se lea la columna k: su título y las primeras filas */
static void col_autowidth(int k, int at_least)
{
    HDC dc = GetDC(t_list);
    HFONT old = SelectObject(dc, (HFONT)SendMessageW(t_list, WM_GETFONT, 0, 0));
    int w = 0;
    char buf[512];
    for (int i = -1; i < t_view.n && i < 300; i++) {
        if (i < 0) {
            if (t_show_all) calc_table_header(g.calc, t_current, t_cols[k], buf, sizeof buf);
            else calc_table_title(g.calc, t_current, t_cols[k], buf, sizeof buf);
        } else {
            shown_text(R(i), k, buf, sizeof buf);
        }
        wchar_t *s = u8_to_w(buf);
        SIZE sz = { 0, 0 };
        if (s) { GetTextExtentPoint32W(dc, s, (int)wcslen(s), &sz); free(s); }
        int need = sz.cx + (i < 0 ? S(30) : S(16));   /* el título lleva la flecha del orden */
        if (need > w) w = need;
    }
    SelectObject(dc, old);
    ReleaseDC(t_list, dc);
    if (w < S(60)) w = S(60);
    if (w > S(420)) w = S(420);
    if (w < at_least) w = at_least;
    ListView_SetColumnWidth(t_list, k, w);
}

/* flecha del orden en el título de las columnas */
static void sort_arrows(void)
{
    HWND hd = ListView_GetHeader(t_list);
    for (int k = 0; k < t_ncols; k++) {
        HDITEMW hi = { 0 };
        hi.mask = HDI_FORMAT;
        Header_GetItem(hd, k, &hi);
        hi.fmt &= ~(HDF_SORTUP | HDF_SORTDOWN);
        if (t_cols[k] == t_view.sort_col) hi.fmt |= t_view.sort_desc ? HDF_SORTDOWN : HDF_SORTUP;
        Header_SetItem(hd, k, &hi);
    }
}

/* vuelve a armar la vista (búsqueda, filtro y orden) conservando la fila elegida si se ve */
static void view_rebuild(void)
{
    int keep_row = R(t_selected());
    wchar_t ws[300] = L"";
    GetWindowTextW(t_search, ws, 300);
    char *q = w_to_u8(ws);
    int fsel = (int)SendMessageW(t_fcol, CB_GETCURSEL, 0, 0);
    tv_build(&t_view, g.calc, t_current, t_cols, t_ncols, fsel > 0 ? fsel - 1 : -1, q ? q : "");
    free(q);
    ListView_SetItemState(t_list, -1, 0, LVIS_SELECTED | LVIS_FOCUSED);
    ListView_SetItemCountEx(t_list, t_view.n, LVSICF_NOSCROLL);
    int v = keep_row >= 0 ? tv_view_of(&t_view, keep_row) : -1;
    if (v >= 0) {
        ListView_SetItemState(t_list, v, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
        ListView_EnsureVisible(t_list, v, FALSE);
    }
    sort_arrows();
    InvalidateRect(t_list, NULL, FALSE);
    update_info();
}

/* las ventanas que leen tablas (conversión, constantes, tabla periódica...) se actualizan */
static void tables_data_changed(void)
{
    periodic_data_changed();
    particles_data_changed();
    convert_data_changed();
    constants_data_changed();
    nutrition_data_changed();
}

/* guarda ya la tabla mostrada; si no se puede, lo explica (p. ej. está abierta en Excel) */
static int save_now(void)
{
    char err[600];
    int ok = calc_table_save_one(g.calc, t_current, err, sizeof err);
    if (ok) {
        tables_data_changed();
    } else {
        wchar_t *we = u8_to_w(err);
        wchar_t msg[1400];
        _snwprintf(msg, 1400, TW("%ls\n\nSi otro programa está usando la base de datos, ciérrelo y pulse Guardar. Los cambios se conservan mientras AmazingCalc siga abierto."),
                   we ? we : L"");
        msg[1399] = 0;
        free(we);
        MessageBoxW(g.tables, msg, TW("Tablas"), MB_OK | MB_ICONWARNING);
    }
    update_info();
    return ok;
}

/* si el archivo de la tabla cambió en otro programa, lo vuelve a leer (preguntando si aquí hay
 * cambios sin guardar). Devuelve 1 si se puede seguir con la acción pedida */
static int check_external(void)
{
    if (!t_current[0] || !calc_table_changed_on_disk(g.calc, t_current)) return 1;
    if (calc_table_dirty(g.calc, t_current)) {
        int r = MessageBoxW(g.tables, TW("La tabla cambió fuera de esta ventana (por ejemplo, la guardó otro AmazingCalc abierto) y aquí hay cambios sin guardar.\n\n¿Volver a leer la tabla? Se pierden los cambios hechos aquí."),
                            TW("Tablas"), MB_YESNOCANCEL | MB_ICONQUESTION);
        /* No o Cancelar: se queda lo de aquí y el próximo guardado reemplaza el archivo; no se
         * vuelve a preguntar por este cambio (al cerrar la pregunta la ventana se activa otra vez) */
        if (r != IDYES) {
            calc_table_keep_loaded(g.calc, t_current);
            return r == IDNO;
        }
    }
    calc_table_forget(g.calc, t_current);
    undo_clear();
    tables_refresh();
    wcsncpy(t_note, TW("se volvió a leer porque la tabla cambió fuera de esta ventana"), 299);
    t_note[299] = 0;
    update_info();
    tables_data_changed();
    return 0;
}

/* ---------- llenar la lista ---------- */

/* llena la lista de tablas con las de la base de datos; se ve el título de cada tabla en el
 * idioma de la interfaz (el dato de cada elemento es su índice en t_files) */
static void tables_fill_combo(void)
{
    SendMessageW(t_combo, CB_RESETCONTENT, 0, 0);
    t_nfiles = calc_table_list(g.calc, t_files, MAX_TABLE_FILES);
    if (t_nfiles > MAX_TABLE_FILES) t_nfiles = MAX_TABLE_FILES;
    const char *want = t_current[0] ? t_current : "elements";
    int sel = -1;
    for (int i = 0; i < t_nfiles; i++) {
        char title[256], item[300];
        int nrows = 0;
        if (!calc_table_title(g.calc, t_files[i], -1, title, sizeof title)) strcpy(title, t_files[i]);   /* t_files[i] cabe: 128 < 256 */
        calc_table_size(g.calc, t_files[i], &nrows, NULL, NULL, 0);
        snprintf(item, sizeof item, "%s  (%d)", title, nrows);
        wchar_t *w = u8_to_w(item);
        int idx = (int)SendMessageW(t_combo, CB_ADDSTRING, 0, (LPARAM)(w ? w : L""));
        free(w);
        SendMessageW(t_combo, CB_SETITEMDATA, (WPARAM)idx, (LPARAM)i);
    }
    /* vuelve a seleccionar la tabla actual, o "elementos", o la primera */
    int n = (int)SendMessageW(t_combo, CB_GETCOUNT, 0, 0);
    for (int k = 0; k < n && sel < 0; k++) {
        int i = (int)SendMessageW(t_combo, CB_GETITEMDATA, (WPARAM)k, 0);
        if (i >= 0 && i < t_nfiles && strcmp(t_files[i], want) == 0) sel = k;
    }
    if (sel < 0 && n > 0) sel = 0;
    SendMessageW(t_combo, CB_SETCURSEL, (WPARAM)sel, 0);
}

/* muestra la tabla elegida: columnas, filas y resumen */
static void tables_load(void)
{
    int sel = (int)SendMessageW(t_combo, CB_GETCURSEL, 0, 0);
    int fprev = (int)SendMessageW(t_fcol, CB_GETCURSEL, 0, 0);   /* columna de "en:" antes de recargar */
    int old_fcol = fprev > 0 && fprev - 1 < t_ncols ? t_cols[fprev - 1] : -1;
    SendMessageW(t_list, WM_SETREDRAW, FALSE, 0);
    lv_clear(t_list);
    t_ncols = 0;
    t_view.n = 0;
    ListView_SetItemCountEx(t_list, 0, 0);
    if (sel < 0) {
        SetWindowTextW(t_info, TW("No hay tablas en la carpeta de datos."));
        t_current[0] = 0;
        SendMessageW(t_list, WM_SETREDRAW, TRUE, 0);
        update_buttons();
        return;
    }
    int fi = (int)SendMessageW(t_combo, CB_GETITEMDATA, (WPARAM)sel, 0);
    if (fi < 0 || fi >= t_nfiles) { SendMessageW(t_list, WM_SETREDRAW, TRUE, 0); return; }
    int same = strcmp(t_shown, t_files[fi]) == 0;
    snprintf(t_shown, sizeof t_shown, "%s", t_files[fi]);
    if (!same) old_fcol = -1;
    int had_filter = old_fcol >= 0;
    if (!same) {   /* otra tabla: sin búsqueda, orden ni filtro */
        undo_clear();
        t_cur = 0;
        t_note[0] = 0;
        tv_init(&t_view);
        t_filling = 1;
        SetWindowTextW(t_search, L"");
        t_filling = 0;
    }
    t_view.keep = -1;
    snprintf(t_current, sizeof t_current, "%s", t_files[fi]);
    t_factory = calc_table_is_factory(g.calc, t_current);

    int rows, cols;
    char err[512];
    if (!calc_table_size(g.calc, t_current, &rows, &cols, err, sizeof err)) {
        wchar_t *w = u8_to_w(err);
        SetWindowTextW(t_info, w ? w : TW("Error"));
        free(w);
        SendMessageW(t_list, WM_SETREDRAW, TRUE, 0);
        InvalidateRect(t_list, NULL, TRUE);
        update_buttons();
        return;
    }
    /* columnas que se ven: sin las gemelas en inglés (su texto aparece en la columna en
     * español cuando la interfaz está en inglés), salvo con "Mostrar todas las columnas" */
    char buf[512];
    for (int j = 0; j < cols && t_ncols < MAX_VIEW_COLS; j++)
        if (t_show_all || !calc_table_is_twin(g.calc, t_current, j)) t_cols[t_ncols++] = j;
    if (t_cur >= t_ncols) t_cur = t_ncols > 0 ? t_ncols - 1 : 0;
    for (int k = 0; k < t_ncols; k++) {
        int j = t_cols[k];
        /* columna numérica (primera celda con valor es número): alineada a la derecha */
        int right = 0;
        for (int i = 0; i < rows; i++) {
            if (!calc_table_cell_plain(g.calc, t_current, i, j, buf, sizeof buf) || !buf[0]) continue;
            right = !calc_table_cell_is_text(g.calc, t_current, i, j);
            break;
        }
        if (t_show_all) calc_table_header(g.calc, t_current, j, buf, sizeof buf);
        else calc_table_title(g.calc, t_current, j, buf, sizeof buf);
        wchar_t *w = u8_to_w(buf);
        lv_add_column(t_list, k, w ? w : L"", right);
        free(w);
    }
    /* "en:" toda la tabla o una columna (se conserva la elegida si sigue a la vista) */
    t_filling = 1;
    SendMessageW(t_fcol, CB_RESETCONTENT, 0, 0);
    SendMessageW(t_fcol, CB_ADDSTRING, 0, (LPARAM)TW("todas las columnas"));
    int fsel = 0;
    for (int k = 0; k < t_ncols; k++) {
        if (t_show_all) calc_table_header(g.calc, t_current, t_cols[k], buf, sizeof buf);
        else calc_table_title(g.calc, t_current, t_cols[k], buf, sizeof buf);
        wchar_t *w = u8_to_w(buf);
        SendMessageW(t_fcol, CB_ADDSTRING, 0, (LPARAM)(w ? w : L""));
        free(w);
        if (had_filter && t_cols[k] == old_fcol) fsel = k + 1;
    }
    SendMessageW(t_fcol, CB_SETCURSEL, (WPARAM)fsel, 0);
    t_filling = 0;
    if (t_view.sort_col >= cols) t_view.sort_col = -1;
    view_rebuild();
    for (int k = 0; k < t_ncols; k++) col_autowidth(k, 0);
    SendMessageW(t_list, WM_SETREDRAW, TRUE, 0);
    InvalidateRect(t_list, NULL, TRUE);
    update_info();
}

/* recarga la tabla mostrada (un programa pudo cambiarla) conservando la posición */
void tables_refresh(void)
{
    if (!g.tables) return;
    int top = ListView_GetTopIndex(t_list);
    int sel = R(t_selected());
    tables_load();
    int n = ListView_GetItemCount(t_list);
    if (n > 0) {
        int per = ListView_GetCountPerPage(t_list);
        int last = top + per - 1;
        ListView_EnsureVisible(t_list, last < n ? last : n - 1, FALSE);
        ListView_EnsureVisible(t_list, top < n ? top : n - 1, FALSE);
        int v = sel >= 0 ? tv_view_of(&t_view, sel) : -1;
        if (v >= 0) t_select(v);
    }
}

/* ---------- edición en la celda ---------- */

/* guarda lo escrito en la celda; 0 si no se guardó (p. ej. se volvió a abrir el editor) */
static int commit_text(int row, int k, const wchar_t *wtext)
{
    if (wcscmp(wtext, t_edit_orig) == 0) return 1;   /* sin cambios */
    char *u = w_to_u8(wtext);
    if (!u) return 0;
    char *s = u;
    while (*s == ' ') s++;
    size_t n = strlen(s);
    while (n > 0 && s[n - 1] == ' ') s[--n] = 0;
    int j = edit_col(k), force_text = 0, r = R(row);
    if (r < 0) { free(u); return 0; }
    if (n >= 2 && s[0] == '"' && s[n - 1] == '"') {   /* entre comillas: siempre texto */
        s[n - 1] = 0;
        s++;
        force_text = 1;
    } else if (*s && !looks_number(s) && column_is_numeric(t_cols[k])) {
        char title[256] = "";
        calc_table_title(g.calc, t_current, t_cols[k], title, sizeof title);
        wchar_t *wt = u8_to_w(title), *ws = u8_to_w(s);
        wchar_t q[1600];
        _snwprintf(q, 1600, TW("La columna «%ls» tiene números y «%ls» no es un número.\n\n¿Guardarlo como texto?"),
                   wt ? wt : L"", ws ? ws : L"");
        q[1599] = 0;
        free(wt);
        free(ws);
        if (MessageBoxW(g.tables, q, TW("Tablas"), MB_YESNO | MB_ICONQUESTION) != IDYES) {
            free(u);
            begin_edit(row, k, wtext);
            return 0;
        }
        force_text = 1;
    }
    Undo un = { 0 };
    un.kind = U_CELL;
    un.row = r;
    un.col = j;
    un.old = cell_snapshot(r, j, &un.old_text);
    char num[128];
    if (!force_text && tv_number(s, num, sizeof num)) s = num;   /* "2,5" se guarda como 2.5 */
    int ok = force_text && *s ? calc_table_set_text(g.calc, t_current, r, j, s)
                              : calc_table_set_cell(g.calc, t_current, r, j, s);
    free(u);
    if (!ok) { undo_free(&un); return 0; }
    undo_push(&un);
    t_note[0] = 0;
    update_row(row);
    col_autowidth(k, ListView_GetColumnWidth(t_list, k));   /* que el texto nuevo quepa (sin achicar la columna) */
    save_now();
    return 1;
}

/* cierra el editor de la celda guardando (commit = 1) o descartando lo escrito; devuelve 1 si
 * quedó guardado o no había nada que guardar */
static int end_edit(int commit)
{
    if (!t_edit || t_ending) return 1;
    t_ending = 1;
    wchar_t text[1100];
    GetWindowTextW(t_edit, text, 1100);
    HWND e = t_edit;
    t_edit = NULL;
    int has_focus = GetFocus() == e;
    DestroyWindow(e);
    if (has_focus) SetFocus(t_list);
    int ok = 1;
    if (commit) ok = commit_text(t_edit_row, t_edit_k, text);
    t_ending = 0;
    return ok;
}

/* teclado del editor de la celda */
static LRESULT CALLBACK edit_proc(HWND h, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR id, DWORD_PTR ref)
{
    (void)id; (void)ref;
    switch (msg) {
    case WM_GETDLGCODE:
        return DLGC_WANTALLKEYS | DLGC_HASSETSEL | DLGC_WANTCHARS;
    case WM_KEYDOWN: {
        int row = t_edit_row, k = t_edit_k;
        int shift = GetKeyState(VK_SHIFT) < 0;
        switch (wp) {
        case VK_RETURN: end_edit(1); return 0;
        case VK_ESCAPE: end_edit(0); return 0;
        case VK_TAB:
            if (end_edit(1)) {
                k += shift ? -1 : 1;
                if (k >= t_ncols) { k = 0; row++; }
                if (k < 0) { k = t_ncols - 1; row--; }
                if (row >= 0 && row < ListView_GetItemCount(t_list)) { t_cur = k; t_select(row); begin_edit(row, k, NULL); }
            }
            return 0;
        case VK_UP: case VK_DOWN:
            if (end_edit(1)) {
                row += wp == VK_UP ? -1 : 1;
                if (row >= 0 && row < ListView_GetItemCount(t_list)) { t_select(row); begin_edit(row, k, NULL); }
            }
            return 0;
        }
        break;
    }
    case WM_CHAR:
        if (wp == L'\r' || wp == 27 || wp == L'\t') return 0;   /* sin pitido */
        break;
    case WM_KILLFOCUS:
        if (!t_ending && g.tables) PostMessageW(g.tables, WM_APP_COMMIT, 0, 0);
        break;
    case WM_NCDESTROY:
        RemoveWindowSubclass(h, edit_proc, 1);
        break;
    }
    return DefSubclassProc(h, msg, wp, lp);
}

/* abre el editor sobre la celda (fila, columna k de la lista); initial: texto con que empieza
 * (NULL: el de la celda) */
static void begin_edit(int row, int k, const wchar_t *initial)
{
    if (!t_current[0] || row < 0 || k < 0 || k >= t_ncols) return;
    if (t_edit && !end_edit(1)) return;
    if (!check_external()) return;
    if (row >= ListView_GetItemCount(t_list)) return;
    t_cur = k;
    /* texto inicial: el número con todas sus cifras; un texto que parece número, entre comillas */
    wchar_t *w = NULL;
    if (initial) {
        size_t n = wcslen(initial) + 1;
        w = malloc(n * sizeof *w);
        if (w) memcpy(w, initial, n * sizeof *w);
    } else {
        int j = edit_col(k), src = j, r = R(row);
        char buf[1024] = "";
        calc_table_cell_exact(g.calc, t_current, r, j, buf, sizeof buf);
        if (!buf[0] && j != t_cols[k]) {   /* gemela en inglés vacía: se ve (y se edita) el español */
            src = t_cols[k];
            calc_table_cell_exact(g.calc, t_current, r, src, buf, sizeof buf);
        }
        char tmp[1100];
        if (buf[0] && calc_table_cell_is_text(g.calc, t_current, r, src) && looks_number(buf)) {
            snprintf(tmp, sizeof tmp, "\"%s\"", buf);
            w = u8_to_w(tmp);
        } else {
            w = u8_to_w(buf);
        }
    }
    if (!w) return;
    wcsncpy(t_edit_orig, initial ? L"\x01" : w, 1099);   /* lo escrito al empezar siempre cuenta como cambio */
    t_edit_orig[1099] = 0;
    t_select(row);
    RECT r;
    ListView_GetSubItemRect(t_list, row, k, k == 0 ? LVIR_LABEL : LVIR_BOUNDS, &r);
    /* que la celda se vea entera: desplaza la lista a lo ancho si hace falta */
    RECT cr;
    GetClientRect(t_list, &cr);
    int dx = 0;
    if (r.right > cr.right) dx = r.right - cr.right;
    if (r.left - dx < 0) dx = r.left;
    if (dx) { ListView_Scroll(t_list, dx, 0); ListView_GetSubItemRect(t_list, row, k, k == 0 ? LVIR_LABEL : LVIR_BOUNDS, &r); }
    int hgt = r.bottom - r.top;
    if (hgt < S(20)) hgt = S(20);
    t_edit_row = row;
    t_edit_k = k;
    t_edit = CreateWindowExW(0, L"EDIT", w, WS_CHILD | WS_VISIBLE | WS_BORDER | ES_AUTOHSCROLL,
                             r.left, r.top, r.right - r.left, hgt, t_list, (HMENU)(INT_PTR)IDT_EDITBOX, g.inst, NULL);
    free(w);
    if (!t_edit) return;
    SendMessageW(t_edit, WM_SETFONT, SendMessageW(t_list, WM_GETFONT, 0, 0), TRUE);
    SetWindowSubclass(t_edit, edit_proc, 1, 0);
    SetFocus(t_edit);
    if (initial) SendMessageW(t_edit, EM_SETSEL, (WPARAM)wcslen(initial), (LPARAM)wcslen(initial));
    else SendMessageW(t_edit, EM_SETSEL, 0, -1);
}

/* ---------- órdenes ---------- */

/* inserta una celda en la calculadora (los textos entre comillas, como se ven; los números con
 * todas sus cifras); col es la columna de la lista */
static void insert_cell(int v, int col)
{
    int row = R(v);
    if (row < 0 || !t_current[0]) return;
    if (col < 0) col = 0;
    if (col >= t_ncols) return;
    col = t_cols[col];
    char buf[1024];
    int is_text = calc_table_cell_is_text(g.calc, t_current, row, col);
    if (is_text && !t_show_all) calc_table_cell_lang(g.calc, t_current, row, col, buf, sizeof buf);
    else if (!calc_table_cell_exact(g.calc, t_current, row, col, buf, sizeof buf)) return;
    if (!buf[0]) return;
    char text[1100];
    if (is_text) snprintf(text, sizeof text, "\"%s\"", buf);
    else snprintf(text, sizeof text, "%s", buf);
    wchar_t *w = u8_to_w(text);
    if (!w) return;
    SetForegroundWindow(g.main);
    app_insert(w);
    free(w);
}

/* Supr: vacía la celda elegida */
static void clear_cell(void)
{
    int v = t_selected(), row = R(v);
    if (row < 0 || t_cur >= t_ncols || !check_external()) return;
    int j = edit_col(t_cur);
    Undo un = { 0 };
    un.kind = U_CELL;
    un.row = row;
    un.col = j;
    un.old = cell_snapshot(row, j, &un.old_text);
    if (!un.old || !un.old[0] || !calc_table_set_cell(g.calc, t_current, row, j, "")) { undo_free(&un); return; }
    undo_push(&un);
    update_row(v);
    save_now();
}

/* muestra la fila row de la tabla (aunque no coincida con la búsqueda), la elige y la edita */
static void show_new_row(int row, int edit)
{
    t_view.keep = row;
    view_rebuild();
    int v = tv_view_of(&t_view, row);
    if (v < 0) return;
    t_select(v);
    if (edit) begin_edit(v, t_cur < t_ncols ? t_cur : 0, NULL);
}

/* agrega una fila: vacía debajo de la elegida (o al final), vacía arriba de ella (above) o una
 * copia de ella debajo (copy); y empieza a editarla */
static void add_row_ex(int above, int copy)
{
    if (!t_current[0] || !check_external()) return;
    if (t_edit) end_edit(1);
    int sel = R(t_selected());
    if (copy && sel < 0) return;
    int at = sel < 0 ? -1 : above ? sel : sel + 1;
    int r = calc_table_insert_row(g.calc, t_current, at);
    if (r < 0) return;
    if (copy) {
        int cols = 0;
        calc_table_size(g.calc, t_current, NULL, &cols, NULL, 0);
        int src = sel >= r ? sel + 1 : sel;   /* la fila copiada pudo correrse una más abajo */
        for (int j = 0; j < cols; j++) {
            int is_text;
            char *s = cell_snapshot(src, j, &is_text);
            cell_restore(r, j, s, is_text);
            free(s);
        }
    }
    Undo un = { 0 };
    un.kind = U_ADDROW;
    un.row = r;
    undo_push(&un);
    t_note[0] = 0;
    save_now();
    show_new_row(r, !copy);
}

static void add_row(void) { add_row_ex(0, 0); }

/* copia de una fila entera, para deshacer su borrado (U_DELROW) */
static int row_snapshot(Undo *un, int row)
{
    int cols = 0;
    calc_table_size(g.calc, t_current, NULL, &cols, NULL, 0);
    un->kind = U_DELROW;
    un->row = row;
    un->vals = calloc((size_t)(cols > 0 ? cols : 1), sizeof *un->vals);
    un->texts = calloc((size_t)(cols > 0 ? cols : 1), sizeof *un->texts);
    if (!un->vals || !un->texts) return 0;
    un->n = cols;
    for (int j = 0; j < cols; j++) un->vals[j] = cell_snapshot(row, j, &un->texts[j]);
    return 1;
}

static int cmp_desc(const void *a, const void *b) { return *(const int *)b - *(const int *)a; }

/* borra las filas elegidas, previa confirmación */
static void delete_row(void)
{
    if (!check_external()) return;
    if (t_edit) end_edit(1);
    int n = 0, *rows = t_selected_rows(&n);
    if (!rows || n == 0) { free(rows); return; }
    wchar_t q[400];
    if (n == 1) {
        char first[200] = "";
        int v = tv_view_of(&t_view, rows[0]);
        if (t_ncols > 0) shown_text(rows[0], 0, first, sizeof first);
        wchar_t *wf = u8_to_w(first);
        _snwprintf(q, 400, TW("¿Borrar la fila %d (%ls)?"), v + 1, wf ? wf : L"");
        free(wf);
    } else {
        _snwprintf(q, 400, TW("¿Borrar las %d filas elegidas? Se puede deshacer con Ctrl+Z."), n);
    }
    q[399] = 0;
    if (MessageBoxW(g.tables, q, TW("Tablas"), MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) != IDYES) { free(rows); return; }
    int first_v = t_selected();
    qsort(rows, (size_t)n, sizeof *rows, cmp_desc);   /* de abajo hacia arriba: los números no se corren */
    int done = 0;
    for (int i = 0; i < n; i++) {
        Undo un = { 0 };
        if (!row_snapshot(&un, rows[i]) || !calc_table_delete_row(g.calc, t_current, rows[i])) { undo_free(&un); continue; }
        un.chain = done++ > 0;
        undo_push(&un);
    }
    free(rows);
    t_note[0] = 0;
    view_rebuild();
    if (t_view.n > 0) t_select(first_v >= 0 ? first_v : 0);
    save_now();
}

/* hace lo que dice un paso (deshacer o rehacer) y deja en inv el paso que lo vuelve atrás.
 * Devuelve la fila de la tabla afectada */
static int step_apply(const Undo *u, Undo *inv)
{
    memset(inv, 0, sizeof *inv);
    if (u->kind == U_CELL) {
        inv->kind = U_CELL;
        inv->row = u->row;
        inv->col = u->col;
        inv->old = cell_snapshot(u->row, u->col, &inv->old_text);
        cell_restore(u->row, u->col, u->old, u->old_text);
        return u->row;
    }
    if (u->kind == U_ADDROW) {   /* la fila agregada se borra (guardando lo que tenía) */
        row_snapshot(inv, u->row);
        calc_table_delete_row(g.calc, t_current, u->row);
        return u->row > 0 ? u->row - 1 : 0;
    }
    int r = calc_table_insert_row(g.calc, t_current, u->row);   /* la fila borrada vuelve */
    if (r >= 0)
        for (int j = 0; j < u->n; j++) cell_restore(r, j, u->vals[j], u->texts[j]);
    inv->kind = U_ADDROW;
    inv->row = r >= 0 ? r : u->row;
    return inv->row;
}

/* deshace (redo = 0) o rehace (redo = 1) la última orden, con todos sus pasos */
static void undo_redo(int redo)
{
    Undo *from = redo ? t_redo : t_undo, *to = redo ? t_undo : t_redo;
    int *nfrom = redo ? &t_nredo : &t_nundo, *nto = redo ? &t_nundo : &t_nredo;
    if (*nfrom == 0 || !t_current[0]) return;
    if (t_edit) end_edit(0);
    int row = -1, rows_changed = 0, first = 1, more;
    do {
        Undo u = from[--*nfrom], inv;
        more = u.chain;
        rows_changed |= u.kind != U_CELL;
        row = step_apply(&u, &inv);
        inv.chain = !first;
        first = 0;
        undo_free(&u);
        stack_push(to, nto, &inv);
    } while (more && *nfrom > 0);
    t_note[0] = 0;
    if (rows_changed) t_view.keep = row;
    view_rebuild();
    int v = tv_view_of(&t_view, row);
    if (v >= 0) t_select(v);
    save_now();
}

static void undo_last(void) { undo_redo(0); }

/* ---------- ventanita para escribir datos (nueva tabla, nueva columna) ---------- */

#define FORM_MAX 4
typedef struct {
    const wchar_t *title, *intro;
    const wchar_t *label[FORM_MAX];
    wchar_t val[FORM_MAX][256];
    HWND ed[FORM_MAX];
    int n, ok;
} Form;

static void form_close(HWND hwnd)
{
    HWND owner = GetWindow(hwnd, GW_OWNER);
    if (owner) EnableWindow(owner, TRUE);
    DestroyWindow(hwnd);
    if (owner) SetActiveWindow(owner);
}

static LRESULT CALLBACK form_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    Form *f = (Form *)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
    switch (msg) {
    case WM_CREATE: {
        f = (Form *)((CREATESTRUCTW *)lp)->lpCreateParams;
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)f);
        RECT rc;
        GetClientRect(hwnd, &rc);
        int m = S(12), y = m, lw = S(170);
        if (f->intro) {
            HWND st = make_child(L"STATIC", f->intro, SS_NOPREFIX, hwnd, 0);
            MoveWindow(st, m, y, rc.right - 2 * m, S(40), FALSE);
            y += S(46);
        }
        for (int i = 0; i < f->n; i++) {
            HWND st = make_child(L"STATIC", f->label[i], SS_CENTERIMAGE, hwnd, 0);
            MoveWindow(st, m, y, lw, S(24), FALSE);
            f->ed[i] = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", f->val[i], WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL,
                                       m + lw + S(6), y, rc.right - 2 * m - lw - S(6), S(24), hwnd, (HMENU)(INT_PTR)(200 + i), g.inst, NULL);
            y += S(32);
        }
        y += S(6);
        HWND ok = make_child(L"BUTTON", TW("Aceptar"), WS_TABSTOP | BS_DEFPUSHBUTTON, hwnd, IDOK);
        HWND cancel = make_child(L"BUTTON", TW("Cancelar"), WS_TABSTOP, hwnd, IDCANCEL);
        MoveWindow(cancel, rc.right - m - S(100), y, S(100), S(28), FALSE);
        MoveWindow(ok, rc.right - m - S(206), y, S(100), S(28), FALSE);
        set_font_tree(hwnd, g.font_ui);
        return 0;
    }
    case WM_COMMAND:
        if (LOWORD(wp) == IDOK) {
            for (int i = 0; i < f->n; i++) GetWindowTextW(f->ed[i], f->val[i], 256);
            f->ok = 1;
            form_close(hwnd);
        } else if (LOWORD(wp) == IDCANCEL) {
            form_close(hwnd);
        }
        return 0;
    case WM_CLOSE:
        form_close(hwnd);
        return 0;
    case WM_CTLCOLORSTATIC: case WM_CTLCOLOREDIT: case WM_CTLCOLORLISTBOX: case WM_CTLCOLORBTN:
        return theme_ctlcolor(msg, wp, lp);
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

/* muestra la ventanita (modal sobre owner); 1 si se pulsó Aceptar */
static int form_run(HWND owner, Form *f)
{
    const wchar_t *cls = L"AmazingCalcForm";
    WNDCLASSEXW wc = { sizeof wc };
    if (!GetClassInfoExW(g.inst, cls, &wc)) {
        wc.cbSize = sizeof wc;
        wc.lpfnWndProc = form_proc;
        wc.hInstance = g.inst;
        wc.hCursor = LoadCursorW(NULL, (LPCWSTR)IDC_ARROW);
        wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
        wc.lpszClassName = cls;
        RegisterClassExW(&wc);
    }
    f->ok = 0;
    RECT r = { 0, 0, S(480), S(12) + (f->intro ? S(46) : 0) + f->n * S(32) + S(6) + S(28) + S(12) };
    DWORD style = WS_POPUP | WS_CAPTION | WS_SYSMENU, ex = WS_EX_DLGMODALFRAME;
    AdjustWindowRectEx(&r, style, FALSE, ex);
    int w = r.right - r.left, h = r.bottom - r.top;
    RECT o;
    GetWindowRect(owner, &o);
    int x = o.left + ((o.right - o.left) - w) / 2, y = o.top + ((o.bottom - o.top) - h) / 3;
    HWND hwnd = CreateWindowExW(ex, cls, f->title, style, x, y, w, h, owner, NULL, g.inst, f);
    if (!hwnd) return 0;
    theme_apply(hwnd);
    EnableWindow(owner, FALSE);
    ShowWindow(hwnd, SW_SHOWNORMAL);
    if (f->n > 0) SetFocus(f->ed[0]);
    MSG m;
    int quit = 0;
    while (IsWindow(hwnd)) {
        int got = GetMessageW(&m, NULL, 0, 0);
        if (got <= 0) { quit = 1; break; }
        if (IsDialogMessageW(hwnd, &m)) continue;
        TranslateMessage(&m);
        DispatchMessageW(&m);
    }
    if (quit) { EnableWindow(owner, TRUE); PostQuitMessage((int)m.wParam); }
    return f->ok;
}

/* texto UTF-8 de un campo de la ventanita, sin espacios a los lados (liberar con free) */
static char *form_value(const Form *f, int i)
{
    char *u = w_to_u8(f->val[i]);
    if (!u) return NULL;
    char *s = u;
    while (*s == ' ') s++;
    size_t n = strlen(s);
    while (n > 0 && s[n - 1] == ' ') s[--n] = 0;
    memmove(u, s, n + 1);
    return u;
}

/* muestra un error UTF-8 del motor */
static void show_error_u8(const char *err)
{
    wchar_t *w = u8_to_w(err);
    MessageBoxW(g.tables, w ? w : L"", TW("Tablas"), MB_OK | MB_ICONWARNING);
    free(w);
}

/* Agregar columna: nombre (encabezado) y títulos en los dos idiomas */
static void add_column(void)
{
    if (!t_current[0] || !check_external()) return;
    Form f = { 0 };
    f.title = TW("Agregar columna");
    f.intro = TW("La columna se agrega al final de la tabla, vacía. Los títulos son opcionales: se ven en lugar del nombre según el idioma.");
    f.label[0] = TW("Nombre (encabezado):");
    f.label[1] = TW("Título en español:");
    f.label[2] = TW("Título en inglés:");
    f.n = 3;
    for (;;) {
        if (!form_run(g.tables, &f)) return;
        char *name = form_value(&f, 0), *es = form_value(&f, 1), *en = form_value(&f, 2);
        char err[512] = "";
        int j = name ? calc_table_add_column(g.calc, t_current, name, err, sizeof err) : -1;
        int ok = j >= 0;
        if (ok) {
            save_now();
            if ((es && es[0]) || (en && en[0])) {
                if (!calc_table_set_title(g.calc, t_current, name, es, en, err, sizeof err)) show_error_u8(err);
            }
            undo_clear();   /* las columnas no se deshacen: lo anterior ya no aplica igual */
            tables_load();
            for (int k = 0; k < t_ncols; k++) if (t_cols[k] == j) t_cur = k;
            InvalidateRect(t_list, NULL, TRUE);
        } else {
            show_error_u8(err[0] ? err : "?");
        }
        free(name);
        free(es);
        free(en);
        if (ok) return;
    }
}

/* Nueva tabla: nombre, columnas y títulos */
static void new_table(void)
{
    if (t_edit) end_edit(1);
    Form f = { 0 };
    f.title = TW("Nueva tabla");
    f.intro = TW("Se crea la tabla en la base de datos. Escriba las columnas separadas por comas (p. ej. nombre, precio, cantidad).");
    f.label[0] = TW("Nombre de la tabla:");
    f.label[1] = TW("Columnas:");
    f.label[2] = TW("Título en español:");
    f.label[3] = TW("Título en inglés:");
    f.n = 4;
    for (;;) {
        if (!form_run(g.tables, &f)) return;
        char *name = form_value(&f, 0), *cols = form_value(&f, 1), *es = form_value(&f, 2), *en = form_value(&f, 3);
        char err[512] = "";
        int ok = name && cols && calc_table_create(g.calc, name, cols, err, sizeof err);
        if (ok) {
            if ((es && es[0]) || (en && en[0])) {
                if (!calc_table_set_title(g.calc, name, NULL, es, en, err, sizeof err)) show_error_u8(err);
            }
            snprintf(t_current, sizeof t_current, "%s", name);
            undo_clear();
            t_note[0] = 0;
            tables_fill_combo();
            tables_load();
            add_row();
        } else {
            show_error_u8(err[0] ? err : "?");
        }
        free(name);
        free(cols);
        free(es);
        free(en);
        if (ok) return;
    }
}

/* filtro de archivos CSV para los diálogos: "Archivos CSV\0*.csv\0Todos\0*.*\0\0" */
static void csv_filter(wchar_t *buf, size_t n, int two)
{
    if (two)   /* exportar: el filtro elegido da el separador */
        _snwprintf(buf, n, L"%ls (*.csv)%lc*.csv%lc%ls (*.csv)%lc*.csv%lc%lc",
                   TW("CSV con punto y coma y coma decimal (Excel en español)"), 0, 0,
                   TW("CSV con comas y punto decimal"), 0, 0, 0);
    else
        _snwprintf(buf, n, L"%ls (*.csv)%lc*.csv%lc%ls%lc*.*%lc%lc", TW("Archivos CSV"), 0, 0,
                   TW("Todos los archivos"), 0, 0, 0);
    buf[n - 1] = 0;
}

/* 1 si la base ya tiene una tabla con ese nombre (sin distinguir mayúsculas) */
static int table_listed(const char *name)
{
    static char names[MAX_TABLE_FILES][128];
    int n = calc_table_list(g.calc, names, MAX_TABLE_FILES);
    for (int i = 0; i < n && i < MAX_TABLE_FILES; i++)
        if (!_stricmp(names[i], name)) return 1;
    return 0;
}

/* Importar CSV: lee un archivo CSV como una tabla nueva de la base (o reemplaza la que tenga
 * ese nombre, si el usuario lo confirma) y la muestra */
static void import_csv(void)
{
    if (t_edit) end_edit(1);
    wchar_t path[MAX_PATH] = L"", filter[300];
    csv_filter(filter, 300, 0);
    OPENFILENAMEW of = { sizeof of };
    of.hwndOwner = g.tables;
    of.lpstrFilter = filter;
    of.lpstrFile = path;
    of.nMaxFile = MAX_PATH;
    of.lpstrTitle = TW("Importar CSV");
    of.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;
    if (!GetOpenFileNameW(&of)) return;
    Form f = { 0 };
    f.title = TW("Importar CSV");
    f.intro = TW("La primera fila del archivo da los nombres de las columnas. Se aceptan comas o punto y coma como separador.");
    f.label[0] = TW("Nombre de la tabla:");
    f.label[1] = TW("Título en español:");
    f.label[2] = TW("Título en inglés:");
    f.n = 3;
    /* nombre propuesto: el del archivo sin .csv, con '_' en lugar de lo que no vale en un nombre */
    const wchar_t *base = path;
    for (const wchar_t *p = path; *p; p++) if (*p == L'\\' || *p == L'/') base = p + 1;
    int k = 0;
    for (const wchar_t *p = base; *p && *p != L'.' && k < 60; p++)
        f.val[0][k++] = (iswalnum(*p) && *p < 128) || *p == L'-' ? *p : L'_';
    f.val[0][k] = 0;
    char *file = w_to_u8(path);
    if (!file) return;
    for (;;) {
        if (!form_run(g.tables, &f)) break;
        char *name = form_value(&f, 0), *es = form_value(&f, 1), *en = form_value(&f, 2);
        char err[512] = "";
        int replace = 0, rows = -1, asked_no = 0;
        if (name && table_listed(name)) {
            wchar_t msg[400];
            wchar_t *wn = u8_to_w(name);
            _snwprintf(msg, 400, TW("Ya existe la tabla «%ls». ¿Reemplazarla con el contenido del archivo?"), wn ? wn : L"");
            msg[399] = 0;
            free(wn);
            replace = MessageBoxW(g.tables, msg, TW("Importar CSV"), MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) == IDYES;
            asked_no = !replace;
        }
        err[0] = 0;
        if (name && !asked_no) {
            if (replace) calc_table_forget(g.calc, name);
            rows = calc_table_import_csv(g.calc, file, name, replace, err, sizeof err);
        }
        if (rows >= 0) {
            if ((es && es[0]) || (en && en[0])) {
                if (!calc_table_set_title(g.calc, name, NULL, es, en, err, sizeof err)) show_error_u8(err);
            }
            snprintf(t_current, sizeof t_current, "%s", name);
            undo_clear();
            _snwprintf(t_note, 300, TW("Importadas %d filas."), rows);
            t_note[299] = 0;
            tables_fill_combo();
            tables_load();
            tables_data_changed();
        } else if (!asked_no) {
            show_error_u8(err[0] ? err : "?");
        }
        free(name);
        free(es);
        free(en);
        if (rows >= 0) break;
    }
    free(file);
}

/* Exportar CSV: guarda la tabla mostrada en un archivo CSV, con punto y coma y coma decimal
 * (Excel en español) o con comas y punto decimal */
static void export_csv(void)
{
    if (t_edit) end_edit(1);
    if (!t_current[0]) return;
    wchar_t path[MAX_PATH], filter[400];
    wchar_t *wn = u8_to_w(t_current);
    _snwprintf(path, MAX_PATH, L"%ls.csv", wn ? wn : L"tabla");
    path[MAX_PATH - 1] = 0;
    free(wn);
    csv_filter(filter, 400, 1);
    OPENFILENAMEW of = { sizeof of };
    of.hwndOwner = g.tables;
    of.lpstrFilter = filter;
    of.nFilterIndex = calc_get_language() == CALC_LANG_EN ? 2 : 1;
    of.lpstrFile = path;
    of.nMaxFile = MAX_PATH;
    of.lpstrDefExt = L"csv";
    of.lpstrTitle = TW("Exportar CSV");
    of.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST;
    if (!GetSaveFileNameW(&of)) return;
    char *file = w_to_u8(path), err[512] = "";
    if (!file) return;
    if (!calc_table_export_csv(g.calc, t_current, file, of.nFilterIndex == 1 ? ';' : ',', err, sizeof err)) show_error_u8(err);
    else {
        _snwprintf(t_note, 300, TW("Exportada a %ls"), path);
        t_note[299] = 0;
        update_info();
    }
    free(file);
}

/* ---------- copiar, pegar y restaurar ---------- */

/* pone un texto UTF-8 en el portapapeles */
static void clipboard_set(const char *u8)
{
    wchar_t *w = u8_to_w(u8);
    if (!w || !OpenClipboard(g.tables)) { free(w); return; }
    EmptyClipboard();
    size_t n = (wcslen(w) + 1) * sizeof *w;
    HGLOBAL h = GlobalAlloc(GMEM_MOVEABLE, n);
    void *p = h ? GlobalLock(h) : NULL;
    if (p) {
        memcpy(p, w, n);
        GlobalUnlock(h);
        if (!SetClipboardData(CF_UNICODETEXT, h)) GlobalFree(h);
    } else if (h) {
        GlobalFree(h);
    }
    CloseClipboard();
    free(w);
}

/* texto del portapapeles en UTF-8 (liberar con free), o NULL */
static char *clipboard_get(void)
{
    char *u = NULL;
    if (!OpenClipboard(g.tables)) return NULL;
    HANDLE h = GetClipboardData(CF_UNICODETEXT);
    const wchar_t *w = h ? GlobalLock(h) : NULL;
    if (w) { u = w_to_u8(w); GlobalUnlock(h); }
    CloseClipboard();
    return u;
}

/* Ctrl+C: con una fila elegida, la celda; con varias, las filas enteras (header: con títulos) */
static void copy_cells(int header)
{
    if (!t_current[0]) return;
    int n = 0, *rows = t_selected_rows(&n);
    if (!rows || n == 0) { free(rows); return; }
    int one_cell = n == 1 && !header && t_cur < t_ncols;
    int comma = calc_get_language() == CALC_LANG_ES;   /* Excel en español usa coma decimal */
    char *txt = tv_copy_text(g.calc, t_current, rows, n, one_cell ? &t_cols[t_cur] : t_cols, one_cell ? 1 : t_ncols,
                             !t_show_all, comma, header);
    if (txt) {
        if (one_cell) { size_t k = strlen(txt); while (k > 0 && (txt[k - 1] == '\n' || txt[k - 1] == '\r')) txt[--k] = 0; }
        clipboard_set(txt);
        _snwprintf(t_note, 300, one_cell ? TW("celda copiada") : TW("%d filas copiadas"), n);
        t_note[299] = 0;
        update_info();
    }
    free(txt);
    free(rows);
}

typedef struct { int v0, k0, cells, added, rows; } Paste;

/* una celda pegada: en la fila v0 + r de la lista y la columna k0 + col (agrega filas al final) */
static void paste_one(int r, int col, const char *val, void *ud)
{
    Paste *p = ud;
    int k = p->k0 + col;
    if (k >= t_ncols) return;
    int v = p->v0 + r, row;
    if (v < t_view.n) {
        row = R(v);
    } else {   /* más filas que las que se ven: se agregan al final de la tabla */
        int total = 0;
        calc_table_size(g.calc, t_current, &total, NULL, NULL, 0);
        int need = v - t_view.n;   /* filas que ya se agregaron por esta pegada antes de esta */
        if (need < p->added) row = total - p->added + need;
        else {
            row = calc_table_add_row(g.calc, t_current);
            if (row < 0) return;
            Undo un = { 0 };
            un.kind = U_ADDROW;
            un.row = row;
            un.chain = p->cells++ > 0;
            stack_push(t_undo, &t_nundo, &un);
            p->added++;
        }
    }
    int j = edit_col(k);
    Undo un = { 0 };
    un.kind = U_CELL;
    un.row = row;
    un.col = j;
    un.old = cell_snapshot(row, j, &un.old_text);
    char num[128];
    int ok = tv_number(val, num, sizeof num) ? calc_table_set_cell(g.calc, t_current, row, j, num)
             : *val ? calc_table_set_text(g.calc, t_current, row, j, val)
                    : calc_table_set_cell(g.calc, t_current, row, j, "");
    if (!ok) { undo_free(&un); return; }
    un.chain = p->cells++ > 0;
    stack_push(t_undo, &t_nundo, &un);
}

/* Ctrl+V: pega celdas copiadas (de Excel o de otra tabla) desde la celda elegida */
static void paste_cells(void)
{
    if (!t_current[0] || !check_external()) return;
    if (t_edit) end_edit(1);
    char *txt = clipboard_get();
    if (!txt || !*txt) { free(txt); return; }
    Paste p = { t_selected() >= 0 ? t_selected() : 0, t_cur, 0, 0, 0 };
    if (t_view.n == 0) p.v0 = 0;
    p.rows = tv_paste_each(txt, paste_one, &p);
    free(txt);
    if (p.cells > 0) redo_clear();
    int first = R(p.v0);
    if (p.added) t_view.keep = first;
    view_rebuild();
    if (p.added) {   /* que se vean las filas agregadas aunque haya una búsqueda */
        t_filling = 1;
        SetWindowTextW(t_search, L"");
        t_filling = 0;
        view_rebuild();
    }
    int v = tv_view_of(&t_view, first);
    if (v >= 0) t_select(v);
    _snwprintf(t_note, 300, TW("%d celdas pegadas"), p.cells - p.added);
    t_note[299] = 0;
    save_now();
}

/* vuelve a poner como vienen las filas elegidas de una tabla de fábrica */
static void restore_rows(void)
{
    if (!t_current[0] || !check_external()) return;
    if (t_edit) end_edit(1);
    int n = 0, *rows = t_selected_rows(&n), cols = 0, steps = 0, failed = 0;
    if (!rows || n == 0) { free(rows); return; }
    calc_table_size(g.calc, t_current, NULL, &cols, NULL, 0);
    char err[400] = "";
    char **before = calloc((size_t)(cols > 0 ? cols : 1), sizeof *before);
    int *btext = calloc((size_t)(cols > 0 ? cols : 1), sizeof *btext);
    for (int i = 0; before && btext && i < n; i++) {
        for (int j = 0; j < cols; j++) before[j] = cell_snapshot(rows[i], j, &btext[j]);
        if (calc_table_restore_row(g.calc, t_current, rows[i], err, sizeof err)) {
            for (int j = 0; j < cols; j++) {   /* un paso por cada celda que cambió */
                int now_text;
                char *now = cell_snapshot(rows[i], j, &now_text);
                if (now && before[j] && (strcmp(now, before[j]) || now_text != btext[j])) {
                    Undo un = { 0 };
                    un.kind = U_CELL;
                    un.row = rows[i];
                    un.col = j;
                    un.old = before[j];
                    un.old_text = btext[j];
                    before[j] = NULL;
                    un.chain = steps++ > 0;
                    stack_push(t_undo, &t_nundo, &un);
                }
                free(now);
            }
        } else {
            failed++;
        }
        for (int j = 0; j < cols; j++) { free(before[j]); before[j] = NULL; }
    }
    free(before);
    free(btext);
    free(rows);
    if (steps) redo_clear();
    if (failed) show_error_u8(err);
    InvalidateRect(t_list, NULL, FALSE);
    _snwprintf(t_note, 300, TW("%d valores de fábrica restaurados"), steps);
    t_note[299] = 0;
    save_now();
    tables_data_changed();
}

/* vuelve a poner toda la tabla de fábrica como viene (con una copia de la base antes) */
static void restore_table(void)
{
    if (!t_current[0]) return;
    if (t_edit) end_edit(1);
    char title[256] = "";
    calc_table_title(g.calc, t_current, -1, title, sizeof title);
    wchar_t *wt = u8_to_w(title), q[700];
    _snwprintf(q, 700, TW("La tabla «%ls» volverá a quedar como viene con AmazingCalc: se pierden sus cambios, filas y columnas agregadas.\n\nAntes se guarda una copia de la base en la carpeta datos\\respaldos.\n\n¿Continuar?"),
               wt ? wt : L"");
    q[699] = 0;
    free(wt);
    if (MessageBoxW(g.tables, q, TW("Restaurar tabla de fábrica"), MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) != IDYES) return;
    static char report[4096];
    int ok = calc_db_restore(g.calc, t_current, report, sizeof report);
    undo_clear();
    tables_fill_combo();
    tables_load();
    tables_data_changed();
    wchar_t *w = u8_to_w(report);
    MessageBoxW(g.tables, w ? w : L"", TW("Restaurar tabla de fábrica"), MB_OK | (ok ? MB_ICONINFORMATION : MB_ICONWARNING));
    free(w);
}

/* ---------- columnas y tablas ---------- */

/* título de la columna col (-1: de la tabla) en un idioma, sin cambiar el de la interfaz */
static void title_in(int col, CalcLang lang, wchar_t *out, size_t n)
{
    CalcLang ui = calc_get_language();
    char buf[256] = "";
    calc_set_language(lang);
    calc_table_title(g.calc, t_current, col, buf, sizeof buf);
    calc_set_language(ui);
    wchar_t *w = u8_to_w(buf);
    wcsncpy(out, w ? w : L"", n - 1);
    out[n - 1] = 0;
    free(w);
}

/* Títulos de la columna elegida, en español e inglés */
static void column_titles(void)
{
    if (!t_current[0] || t_cur >= t_ncols) return;
    if (t_edit) end_edit(1);
    int j = t_cols[t_cur];
    char head[200] = "";
    calc_table_header(g.calc, t_current, j, head, sizeof head);
    Form f = { 0 };
    f.title = TW("Títulos de la columna");
    f.intro = TW("El título se ve en lugar del nombre de la columna, según el idioma. Los programas pueden usar el nombre o cualquiera de los títulos.");
    f.label[0] = TW("Título en español:");
    f.label[1] = TW("Título en inglés:");
    f.n = 2;
    title_in(j, CALC_LANG_ES, f.val[0], 256);
    title_in(j, CALC_LANG_EN, f.val[1], 256);
    if (!form_run(g.tables, &f)) return;
    char *es = form_value(&f, 0), *en = form_value(&f, 1), err[512] = "";
    if (!calc_table_set_title(g.calc, t_current, head, es, en, err, sizeof err)) show_error_u8(err);
    free(es);
    free(en);
    tables_load();
}

/* Borrar columna: la elegida (y su gemela en el otro idioma, que se ve junto con ella) */
static void delete_column(void)
{
    if (!t_current[0] || t_cur >= t_ncols) return;
    if (t_edit) end_edit(1);
    int j = t_cols[t_cur];
    char title[256] = "", err[512] = "";
    calc_table_title(g.calc, t_current, j, title, sizeof title);
    if (calc_table_col_is_factory(g.calc, t_current, j)) {
        wchar_t *wt = u8_to_w(title), q[500];
        _snwprintf(q, 500, TW("La columna «%ls» viene con AmazingCalc y no se puede borrar (los programas y las ventanas la usan)."), wt ? wt : L"");
        q[499] = 0;
        free(wt);
        MessageBoxW(g.tables, q, TW("Tablas"), MB_OK | MB_ICONINFORMATION);
        return;
    }
    wchar_t *wt = u8_to_w(title), q[500];
    _snwprintf(q, 500, TW("¿Borrar la columna «%ls» con todos sus datos? No se puede deshacer."), wt ? wt : L"");
    q[499] = 0;
    free(wt);
    if (MessageBoxW(g.tables, q, TW("Tablas"), MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) != IDYES) return;
    int twin = t_show_all ? -1 : calc_table_twin(g.calc, t_current, j);
    if (twin > j) { int x = j; j = twin; twin = x; }   /* primero la de la derecha: la otra no se corre */
    if (!calc_table_delete_column(g.calc, t_current, j, err, sizeof err)) { show_error_u8(err); return; }
    if (twin >= 0 && !calc_table_delete_column(g.calc, t_current, twin, err, sizeof err)) show_error_u8(err);
    undo_clear();   /* lo anterior se refiere a columnas que ya no están en el mismo lugar */
    if (t_view.sort_col >= 0) t_view.sort_col = -1;
    tables_fill_combo();
    tables_load();
    tables_data_changed();
}

/* pide un nombre de tabla (con el texto propuesto) en la ventanita; NULL si se canceló */
static char *ask_table_name(const wchar_t *title, const wchar_t *intro, const char *proposed)
{
    Form f = { 0 };
    f.title = title;
    f.intro = intro;
    f.label[0] = TW("Nombre de la tabla:");
    f.n = 1;
    wchar_t *w = u8_to_w(proposed);
    wcsncpy(f.val[0], w ? w : L"", 255);
    free(w);
    if (!form_run(g.tables, &f)) return NULL;
    return form_value(&f, 0);
}

/* Renombrar o duplicar la tabla mostrada */
static void rename_or_copy_table(int copy)
{
    if (!t_current[0]) return;
    if (t_edit) end_edit(1);
    if (!copy && t_factory) {
        MessageBoxW(g.tables, TW("Esta tabla viene con AmazingCalc y no se puede renombrar ni borrar. Puede duplicarla y cambiar la copia."),
                    TW("Tablas"), MB_OK | MB_ICONINFORMATION);
        return;
    }
    char proposed[200];
    snprintf(proposed, sizeof proposed, copy ? "%s_copia" : "%s", t_current);
    for (;;) {
        char *name = ask_table_name(copy ? TW("Duplicar tabla") : TW("Renombrar tabla"),
                                    copy ? TW("Se crea una tabla nueva con las mismas filas, columnas y títulos.")
                                         : TW("Use letras, números, '_' o '-'. Los programas que usan el nombre anterior tendrán que cambiarlo."),
                                    proposed);
        if (!name) return;
        char err[512] = "";
        int ok = copy ? calc_table_copy(g.calc, t_current, name, err, sizeof err)
                      : calc_table_rename(g.calc, t_current, name, err, sizeof err);
        if (ok) {
            snprintf(t_current, sizeof t_current, "%s", name);
            undo_clear();
            tables_fill_combo();
            tables_load();
            tables_data_changed();
            free(name);
            return;
        }
        show_error_u8(err);
        snprintf(proposed, sizeof proposed, "%s", name);
        free(name);
    }
}

/* Borrar la tabla mostrada (sólo las propias), con una copia de la base antes */
static void drop_table(void)
{
    if (!t_current[0]) return;
    if (t_edit) end_edit(1);
    if (t_factory) {
        MessageBoxW(g.tables, TW("Esta tabla viene con AmazingCalc y no se puede renombrar ni borrar. Puede duplicarla y cambiar la copia."),
                    TW("Tablas"), MB_OK | MB_ICONINFORMATION);
        return;
    }
    char title[256] = "";
    calc_table_title(g.calc, t_current, -1, title, sizeof title);
    wchar_t *wt = u8_to_w(title), q[600];
    _snwprintf(q, 600, TW("¿Borrar la tabla «%ls» con todos sus datos?\n\nAntes se guarda una copia de la base en la carpeta datos\\respaldos, por si la necesita."),
               wt ? wt : L"");
    q[599] = 0;
    free(wt);
    if (MessageBoxW(g.tables, q, TW("Borrar tabla"), MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) != IDYES) return;
    char path[1400], err[512] = "";
    if (!calc_db_backup(g.calc, path, sizeof path, err, sizeof err) || !calc_table_drop(g.calc, t_current, err, sizeof err)) {
        show_error_u8(err);
        return;
    }
    t_current[0] = 0;
    undo_clear();
    tables_fill_combo();
    tables_load();
    tables_data_changed();
}

/* Hacer copia de la base de datos (en datos\respaldos) */
static void backup_database(void)
{
    if (t_edit) end_edit(1);
    char path[1400], err[512] = "";
    if (!calc_db_backup(g.calc, path, sizeof path, err, sizeof err)) { show_error_u8(err); return; }
    wchar_t *w = u8_to_w(path), msg[1600];
    _snwprintf(msg, 1600, TW("Copia de la base de datos guardada en:\n%ls"), w ? w : L"");
    msg[1599] = 0;
    free(w);
    MessageBoxW(g.tables, msg, TW("Hacer copia de la base de datos"), MB_OK | MB_ICONINFORMATION);
}

/* menú Más (botón o clic derecho) en el punto pt de la pantalla */
static void more_menu(POINT pt)
{
    if (t_edit) end_edit(1);
    int has = t_current[0] != 0, sel = has && t_selected() >= 0, col = has && t_cur < t_ncols;
    int fcol = col && calc_table_col_is_factory(g.calc, t_current, t_cols[t_cur]);
    HMENU m = CreatePopupMenu();
    struct { int id; const char *text; int on; } it[] = {
        { IDTM_INSROW, "Insertar fila &arriba", sel }, { IDTM_DUPROW, "&Duplicar fila", sel }, { 0, NULL, 0 },
        { IDTM_COPY, "&Copiar\tCtrl+C", sel }, { IDTM_COPYHDR, "Copiar con &títulos", sel },
        { IDTM_PASTE, "&Pegar\tCtrl+V", has }, { IDTM_SELALL, "&Elegir todas las filas\tCtrl+A", has }, { 0, NULL, 0 },
        { IDTM_RESTROW, "Restaurar &fila de fábrica", sel && t_factory },
        { IDTM_RESTTABLE, "Restaurar tabla de &fábrica...", has && t_factory }, { 0, NULL, 0 },
        { IDTM_COLTITLES, "Títulos de la c&olumna...", col }, { IDTM_DELCOL, "Borrar co&lumna...", col && !fcol }, { 0, NULL, 0 },
        { IDTM_RENAME, "&Renombrar tabla...", has && !t_factory }, { IDTM_DUPTABLE, "Duplicar ta&bla...", has },
        { IDTM_DROP, "Borrar ta&bla...", has && !t_factory }, { 0, NULL, 0 },
        { IDTM_BACKUP, "&Hacer copia de la base de datos", 1 },
    };
    for (size_t i = 0; i < sizeof it / sizeof it[0]; i++) {
        if (!it[i].id) { AppendMenuW(m, MF_SEPARATOR, 0, NULL); continue; }
        AppendMenuW(m, MF_STRING | (it[i].on ? 0 : MF_GRAYED), (UINT_PTR)it[i].id, TW(it[i].text));
    }
    SetForegroundWindow(g.tables);   /* si no, el menú se cierra solo (ver la ayuda de TrackPopupMenu) */
    TrackPopupMenu(m, TPM_LEFTALIGN | TPM_TOPALIGN | TPM_RIGHTBUTTON, pt.x, pt.y, 0, g.tables, NULL);
    PostMessageW(g.tables, WM_NULL, 0, 0);
    DestroyMenu(m);
}

/* elige todas las filas que se ven */
static void select_all(void)
{
    if (t_view.n > 0) ListView_SetItemState(t_list, -1, LVIS_SELECTED, LVIS_SELECTED);
}

/* ---------- ventana ---------- */

/* coloca los controles del visor de tablas */
static void tables_layout(HWND hwnd)
{
    RECT rc;
    GetClientRect(hwnd, &rc);
    int m = S(8), h = S(28), x = m;
    MoveWindow(t_label, x, m, S(50), h, TRUE);           x += S(50);
    MoveWindow(t_combo, x, m + S(2), S(200), S(300), TRUE); x += S(200) + S(8);
    MoveWindow(t_reload, x, m, S(90), h, TRUE);          x += S(90) + S(6);
    MoveWindow(t_import, x, m, S(120), h, TRUE);        x += S(120) + S(6);
    MoveWindow(t_export, x, m, S(120), h, TRUE);        x += S(120) + S(12);
    MoveWindow(t_all, x, m, S(260), h, TRUE);
    int top = m + h + S(6);
    static const int widths[T_NBTN] = { 80, 70, 100, 100, 130, 110, 80, 80, 80, 80 };
    x = m;
    for (int i = 0; i < T_NBTN; i++) {
        MoveWindow(t_btn[i], x, top, S(widths[i]), h, TRUE);
        x += S(widths[i]) + S(4);
        if (i == 0 || i == 5 || i == 8) x += S(8);   /* grupos: insertar | editar... | deshacer... | más */
    }
    top += h + S(6);
    x = m;
    MoveWindow(t_slabel, x, top, S(60), h, TRUE);              x += S(60);
    MoveWindow(t_search, x, top + S(2), S(260), S(24), TRUE);   x += S(260) + S(10);
    MoveWindow(t_inlabel, x, top, S(30), h, TRUE);             x += S(30);
    MoveWindow(t_fcol, x, top + S(2), S(220), S(300), TRUE);
    top += h + S(6);
    MoveWindow(t_info, m, top, rc.right - 2 * m, S(20), TRUE);
    top += S(24);
    MoveWindow(t_list, m, top, rc.right - 2 * m, rc.bottom - top - m, TRUE);
}

/* cambió el DPI: aplica las fuentes nuevas */
void tables_fonts_changed(void)
{
    if (!g.tables) return;
    if (t_edit) end_edit(1);
    set_font_tree(g.tables, g.font_ui);
    tables_layout(g.tables);
}

/* cambio de idioma: textos del visor de tablas */
void tables_relabel(void)
{
    if (!g.tables) return;
    if (t_edit) end_edit(1);
    static const char *const btn[T_NBTN] = { "&Insertar", "&Editar", "Agregar &fila", "&Borrar filas",
                                             "Agregar &columna...", "&Nueva tabla...", "&Deshacer", "&Rehacer", "&Guardar", "&Más ▾" };
    SetWindowTextW(g.tables, TW("Tablas — AmazingCalc"));
    SetWindowTextW(t_label, TW("Tabla:"));
    SetWindowTextW(t_reload, TW("Actualizar"));
    SetWindowTextW(t_import, TW("Importar CSV..."));
    SetWindowTextW(t_export, TW("Exportar CSV..."));
    SetWindowTextW(t_all, TW("Mostrar &todas las columnas"));
    SetWindowTextW(t_slabel, TW("Buscar:"));
    SetWindowTextW(t_inlabel, TW("en:"));
    SendMessageW(t_search, EM_SETCUEBANNER, TRUE, (LPARAM)TW("arroz, rice, =Frutas..."));
    for (int i = 0; i < T_NBTN; i++) SetWindowTextW(t_btn[i], TW(btn[i]));
    tables_fill_combo();   /* los títulos de las tablas cambian con el idioma */
    tables_load();
}

/* lista de la tabla: elegir columna con el ratón y las flechas, editar al escribir, atajos */
static LRESULT CALLBACK list_proc(HWND h, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR id, DWORD_PTR ref)
{
    (void)id; (void)ref;
    switch (msg) {
    case WM_GETDLGCODE: {
        LRESULT r = DefSubclassProc(h, msg, wp, lp);
        MSG *m = (MSG *)lp;
        if (m && m->message == WM_KEYDOWN && m->wParam == VK_RETURN) r |= DLGC_WANTMESSAGE;
        return r | DLGC_WANTCHARS | DLGC_WANTARROWS;
    }
    case WM_KEYDOWN: {
        int ctrl = GetKeyState(VK_CONTROL) < 0;
        int row = t_selected();
        switch (wp) {
        case VK_LEFT: case VK_RIGHT:
            if (t_ncols > 0) {
                t_cur += wp == VK_LEFT ? -1 : 1;
                if (t_cur < 0) t_cur = 0;
                if (t_cur >= t_ncols) t_cur = t_ncols - 1;
                if (row >= 0) {   /* que la columna elegida se vea */
                    RECT r, cr;
                    ListView_GetSubItemRect(h, row, t_cur, t_cur == 0 ? LVIR_LABEL : LVIR_BOUNDS, &r);
                    GetClientRect(h, &cr);
                    if (r.right > cr.right) ListView_Scroll(h, r.right - cr.right, 0);
                    else if (r.left < 0) ListView_Scroll(h, r.left, 0);
                }
                InvalidateRect(h, NULL, FALSE);
            }
            return 0;
        case VK_F2:     begin_edit(row, t_cur, NULL); return 0;
        case VK_DELETE: clear_cell(); return 0;
        case VK_RETURN: insert_cell(row, t_cur); return 0;
        case 'Z':       if (ctrl) { undo_last(); return 0; } break;
        case 'Y':       if (ctrl) { undo_redo(1); return 0; } break;
        case 'S':       if (ctrl) { save_now(); return 0; } break;
        case 'C':       if (ctrl) { copy_cells(0); return 0; } break;
        case 'V':       if (ctrl) { paste_cells(); return 0; } break;
        case 'A':       if (ctrl) { select_all(); return 0; } break;
        case 'F':       if (ctrl) { SetFocus(t_search); SendMessageW(t_search, EM_SETSEL, 0, -1); return 0; } break;
        case VK_APPS: { /* tecla de menú: el menú Más junto a la celda */
            RECT r = { 0 };
            if (row >= 0) ListView_GetSubItemRect(h, row, t_cur, t_cur == 0 ? LVIR_LABEL : LVIR_BOUNDS, &r);
            POINT pt = { r.left, r.bottom };
            ClientToScreen(h, &pt);
            more_menu(pt);
            return 0;
        }
        }
        break;
    }
    case WM_CHAR:
        /* empezar a escribir edita la celda (como en una hoja de cálculo) */
        if (wp >= 32 && GetKeyState(VK_CONTROL) >= 0 && t_selected() >= 0) {
            wchar_t s[2] = { (wchar_t)wp, 0 };
            begin_edit(t_selected(), t_cur, s);
            return 0;
        }
        if (wp == L'\r' || wp < 32) return 0;   /* sin pitido (Enter, Ctrl+Z, Ctrl+S, Ctrl+C...) */
        break;
    case WM_LBUTTONDOWN: case WM_RBUTTONDOWN: {
        if (t_edit) end_edit(1);
        LVHITTESTINFO ht = { 0 };
        ht.pt.x = GET_X_LPARAM(lp);
        ht.pt.y = GET_Y_LPARAM(lp);
        if (ListView_SubItemHitTest(h, &ht) >= 0 && ht.iSubItem >= 0 && ht.iSubItem < t_ncols) {
            t_cur = ht.iSubItem;
            InvalidateRect(h, NULL, FALSE);
        }
        break;
    }
    case WM_VSCROLL: case WM_HSCROLL: case WM_MOUSEWHEEL: case WM_MOUSEHWHEEL:
        if (t_edit) end_edit(1);
        break;
    case WM_CTLCOLOREDIT:
        return theme_ctlcolor(msg, wp, lp);
    case WM_NCDESTROY:
        RemoveWindowSubclass(h, list_proc, 9);
        break;
    }
    return DefSubclassProc(h, msg, wp, lp);
}

/* colores de la fila elegida y de la celda elegida */
static LRESULT list_customdraw(NMLVCUSTOMDRAW *cd)
{
    switch (cd->nmcd.dwDrawStage) {
    case CDDS_PREPAINT:
        return CDRF_NOTIFYITEMDRAW;
    case CDDS_ITEMPREPAINT:
        if (ListView_GetItemState(t_list, (int)cd->nmcd.dwItemSpec, LVIS_SELECTED)) {
            cd->nmcd.uItemState &= ~(UINT)(CDIS_SELECTED | CDIS_FOCUS);
            return CDRF_NOTIFYSUBITEMDRAW;
        }
        return CDRF_DODEFAULT;
    case CDDS_ITEMPREPAINT | CDDS_SUBITEM: {
        /* la fila elegida se pinta aquí: la lista no deja cambiar el fondo de una celda elegida */
        int row = (int)cd->nmcd.dwItemSpec, sub = cd->iSubItem, cur = sub == t_cur;
        RECT r, lab;
        ListView_GetSubItemRect(t_list, row, sub, LVIR_BOUNDS, &r);
        int pad = S(6);
        if (sub == 0) {   /* LVIR_BOUNDS de la columna 0 es la fila entera: se corta al ancho de la columna */
            r.right = r.left + ListView_GetColumnWidth(t_list, 0);
            ListView_GetSubItemRect(t_list, row, 0, LVIR_LABEL, &lab);
            pad = lab.left - r.left + S(2);
        }
        HBRUSH br = CreateSolidBrush(TC(cur ? g.th->accent : g.th->select));
        RECT fill = r;
        fill.bottom -= 1;   /* deja ver la línea de la cuadrícula */
        FillRect(cd->nmcd.hdc, &fill, br);
        DeleteObject(br);
        char u8[1024];
        shown_text(R(row), sub, u8, sizeof u8);
        wchar_t *txt = u8_to_w(u8);
        LVCOLUMNW col = { 0 };
        col.mask = LVCF_FMT;
        SendMessageW(t_list, LVM_GETCOLUMNW, (WPARAM)sub, (LPARAM)&col);
        SetBkMode(cd->nmcd.hdc, TRANSPARENT);
        SetTextColor(cd->nmcd.hdc, TC(cur ? g.th->on_accent : g.th->text));
        r.left += pad;
        r.right -= S(6);
        DrawTextW(cd->nmcd.hdc, txt ? txt : L"", -1, &r, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | DT_END_ELLIPSIS |
                  ((col.fmt & LVCFMT_JUSTIFYMASK) == LVCFMT_RIGHT ? DT_RIGHT : DT_LEFT));
        free(txt);
        return CDRF_SKIPDEFAULT;
    }
    }
    return CDRF_DODEFAULT;
}

/* procedimiento del visor de tablas (mensajes de Windows) */
static LRESULT CALLBACK tables_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_CREATE:
        g.tables = hwnd;
        t_label  = make_child(L"STATIC", L"", SS_CENTERIMAGE, hwnd, IDT_LABEL);
        t_combo  = make_child(L"COMBOBOX", NULL, WS_TABSTOP | CBS_DROPDOWNLIST | WS_VSCROLL, hwnd, IDT_COMBO);
        t_reload = make_child(L"BUTTON", L"", WS_TABSTOP, hwnd, IDT_RELOAD);
        t_import = make_child(L"BUTTON", L"", WS_TABSTOP, hwnd, IDT_IMPORT);
        t_export = make_child(L"BUTTON", L"", WS_TABSTOP, hwnd, IDT_EXPORT);
        t_all    = make_child(L"BUTTON", L"", WS_TABSTOP | BS_AUTOCHECKBOX, hwnd, IDT_ALL);
        for (int i = 0; i < T_NBTN; i++) t_btn[i] = make_child(L"BUTTON", L"", WS_TABSTOP, hwnd, IDT_INSERT + i);
        t_slabel = make_child(L"STATIC", L"", SS_CENTERIMAGE, hwnd, IDT_SLABEL);
        t_search = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"", WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL,
                                   0, 0, 0, 0, hwnd, (HMENU)(INT_PTR)IDT_SEARCH, g.inst, NULL);
        t_inlabel = make_child(L"STATIC", L"", SS_CENTERIMAGE, hwnd, IDT_INLABEL);
        t_fcol   = make_child(L"COMBOBOX", NULL, WS_TABSTOP | CBS_DROPDOWNLIST | WS_VSCROLL, hwnd, IDT_FCOL);
        t_info   = make_child(L"STATIC", L"", SS_CENTERIMAGE | SS_ENDELLIPSIS | SS_NOPREFIX, hwnd, IDT_INFO);
        /* lista virtual (las filas se piden al dibujar) en la que se eligen varias filas */
        t_list   = CreateWindowExW(WS_EX_CLIENTEDGE, WC_LISTVIEWW, NULL,
                                   WS_CHILD | WS_VISIBLE | WS_TABSTOP | LVS_REPORT | LVS_SHOWSELALWAYS | LVS_OWNERDATA,
                                   0, 0, 0, 0, hwnd, (HMENU)(INT_PTR)IDT_LIST, g.inst, NULL);
        ListView_SetExtendedListViewStyle(t_list, LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES | LVS_EX_DOUBLEBUFFER | LVS_EX_LABELTIP);
        tv_init(&t_view);
        SetWindowSubclass(t_list, list_proc, 9, 0);
        SendMessageW(t_all, BM_SETCHECK, t_show_all ? BST_CHECKED : BST_UNCHECKED, 0);
        tr_tooltip(t_combo, "Tabla que se muestra: las de AmazingCalc y las propias.");
        tr_tooltip(t_reload, "Vuelve a leer la tabla de la base de datos.");
        tr_tooltip(t_import, "Crea una tabla (o le agrega filas) con un archivo CSV. Reconoce , o ; y la coma decimal.");
        tr_tooltip(t_export, "Guarda la tabla en un archivo CSV para abrirla en Excel u otro programa.");
        tr_tooltip(t_all, "Muestra la tabla tal como es, con las columnas de los dos idiomas.");
        tr_tooltip(t_btn[0], "Escribe el valor de la celda elegida en la calculadora (también Enter).");
        tr_tooltip(t_btn[1], "Edita la celda elegida (también doble clic, F2 o empezar a escribir).");
        tr_tooltip(t_btn[2], "Agrega una fila vacía al final.");
        tr_tooltip(t_btn[3], "Borra las filas elegidas (se puede deshacer).");
        tr_tooltip(t_btn[4], "Agrega una columna con su título en español e inglés.");
        tr_tooltip(t_btn[5], "Crea una tabla propia con las columnas que indique.");
        tr_tooltip(t_btn[6], "Deshace el último cambio (Ctrl+Z).");
        tr_tooltip(t_btn[7], "Vuelve a hacer lo deshecho (Ctrl+Y).");
        tr_tooltip(t_btn[8], "Guarda los cambios pendientes en la base de datos.");
        tr_tooltip(t_btn[9], "Más órdenes: insertar o duplicar filas, restaurar de fábrica, títulos y columnas, renombrar, duplicar o borrar la tabla y copia de la base.");
        tr_tooltip(t_search, "Busca mientras escribe, sin tildes ni mayúsculas y en los dos idiomas. Varias palabras deben estar todas; =texto busca la celda exacta.");
        tr_tooltip(t_fcol, "Columna en la que se busca (o todas).");
        tables_fonts_changed();
        tables_fill_combo();
        tables_relabel();
        return 0;
    case WM_SIZE:
        if (t_edit) end_edit(1);
        tables_layout(hwnd);
        return 0;
    case WM_ACTIVATE:
        if (LOWORD(wp) != WA_INACTIVE && t_list) PostMessageW(hwnd, WM_APP_CHECK, 0, 0);
        return 0;
    case WM_APP_CHECK: {
        static int busy;
        if (!busy && !t_edit) { busy = 1; check_external(); busy = 0; }
        return 0;
    }
    case WM_APP_COMMIT:
        if (t_edit && GetFocus() != t_edit) end_edit(1);
        return 0;
    case WM_COMMAND:
        switch (LOWORD(wp)) {
        case IDT_COMBO:
            if (HIWORD(wp) == CBN_SELCHANGE) { if (t_edit) end_edit(1); tables_load(); }
            break;
        case IDT_ALL:
            if (t_edit) end_edit(1);
            t_show_all = SendMessageW(t_all, BM_GETCHECK, 0, 0) == BST_CHECKED;
            tables_load();
            break;
        case IDT_RELOAD:
            if (t_edit) end_edit(1);
            if (t_current[0] && calc_table_dirty(g.calc, t_current) &&
                MessageBoxW(hwnd, TW("Hay cambios sin guardar en esta tabla. ¿Descartarlos y volver a leer la base de datos?"),
                            TW("Tablas"), MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) != IDYES) break;
            if (t_current[0]) calc_table_forget(g.calc, t_current);
            calc_reload_tables(g.calc);
            undo_clear();
            t_note[0] = 0;
            tables_fill_combo();
            tables_load();
            tables_data_changed();
            break;
        case IDT_IMPORT: import_csv(); break;
        case IDT_EXPORT: export_csv(); break;
        case IDT_INSERT:   insert_cell(t_selected(), t_cur); break;
        case IDT_EDIT:     begin_edit(t_selected() >= 0 ? t_selected() : 0, t_cur, NULL); break;
        case IDT_ADDROW:   add_row(); break;
        case IDT_DELROW:   delete_row(); break;
        case IDT_ADDCOL:   add_column(); break;
        case IDT_NEWTABLE: new_table(); break;
        case IDT_UNDO:     undo_last(); break;
        case IDT_REDO:     undo_redo(1); break;
        case IDT_SAVE:     save_now(); break;
        case IDT_MORE: {
            RECT r;
            GetWindowRect(t_btn[9], &r);
            POINT pt = { r.left, r.bottom };
            more_menu(pt);
            break;
        }
        case IDT_SEARCH:
            if (HIWORD(wp) == EN_CHANGE && !t_filling && t_current[0]) { if (t_edit) end_edit(1); t_view.keep = -1; view_rebuild(); }
            break;
        case IDT_FCOL:
            if (HIWORD(wp) == CBN_SELCHANGE && !t_filling && t_current[0]) { if (t_edit) end_edit(1); t_view.keep = -1; view_rebuild(); }
            break;
        case IDTM_INSROW:    add_row_ex(1, 0); break;
        case IDTM_DUPROW:    add_row_ex(0, 1); break;
        case IDTM_COPY:      copy_cells(0); break;
        case IDTM_COPYHDR:   copy_cells(1); break;
        case IDTM_PASTE:     paste_cells(); break;
        case IDTM_SELALL:    select_all(); break;
        case IDTM_RESTROW:   restore_rows(); break;
        case IDTM_RESTTABLE: restore_table(); break;
        case IDTM_COLTITLES: column_titles(); break;
        case IDTM_DELCOL:    delete_column(); break;
        case IDTM_RENAME:    rename_or_copy_table(0); break;
        case IDTM_DUPTABLE:  rename_or_copy_table(1); break;
        case IDTM_DROP:      drop_table(); break;
        case IDTM_BACKUP:    backup_database(); break;
        }
        return 0;
    case WM_CONTEXTMENU:
        if ((HWND)wp == t_list) {
            POINT pt = { GET_X_LPARAM(lp), GET_Y_LPARAM(lp) };
            if (pt.x == -1 && pt.y == -1) { RECT r; GetWindowRect(t_list, &r); pt.x = r.left + S(20); pt.y = r.top + S(40); }
            more_menu(pt);
            return 0;
        }
        break;
    case WM_NOTIFY: {
        NMHDR *nh = (NMHDR *)lp;
        if (nh->idFrom != IDT_LIST) return 0;
        if (nh->code == NM_CUSTOMDRAW) return list_customdraw((NMLVCUSTOMDRAW *)lp);
        if (nh->code == NM_DBLCLK) {
            NMITEMACTIVATE *ia = (NMITEMACTIVATE *)lp;
            if (ia->iItem >= 0) begin_edit(ia->iItem, ia->iSubItem >= 0 ? ia->iSubItem : t_cur, NULL);
        }
        if (nh->code == LVN_ITEMCHANGED || nh->code == LVN_ODSTATECHANGED) update_buttons();
        if (nh->code == LVN_GETDISPINFOW) {   /* texto de una celda de la lista virtual */
            NMLVDISPINFOW *di = (NMLVDISPINFOW *)lp;
            if (di->item.mask & LVIF_TEXT) {
                static wchar_t wbuf[1024];
                char u8[1024];
                shown_text(R(di->item.iItem), di->item.iSubItem, u8, sizeof u8);
                MultiByteToWideChar(CP_UTF8, 0, u8, -1, wbuf, 1024);
                wbuf[1023] = 0;
                di->item.pszText = wbuf;
            }
        }
        if (nh->code == LVN_COLUMNCLICK) {   /* ordenar: de menor a mayor, de mayor a menor, sin orden */
            NMLISTVIEW *lv = (NMLISTVIEW *)lp;
            if (t_edit) end_edit(1);
            if (lv->iSubItem >= 0 && lv->iSubItem < t_ncols) {
                int col = t_cols[lv->iSubItem];
                if (t_view.sort_col != col) { t_view.sort_col = col; t_view.sort_desc = 0; }
                else if (!t_view.sort_desc) t_view.sort_desc = 1;
                else t_view.sort_col = -1;
                t_cur = lv->iSubItem;
                view_rebuild();
            }
        }
        return 0;
    }
    case WM_CTLCOLORSTATIC: case WM_CTLCOLOREDIT: case WM_CTLCOLORLISTBOX: case WM_CTLCOLORBTN:
        return theme_ctlcolor(msg, wp, lp);
    case WM_DPICHANGED: {
        RECT *r = (RECT *)lp;
        SetWindowPos(hwnd, NULL, r->left, r->top, r->right - r->left, r->bottom - r->top, SWP_NOZORDER | SWP_NOACTIVATE);
        return 0;
    }
    case WM_CLOSE:
        if (t_edit) end_edit(1);
        if (t_current[0] && calc_table_dirty(g.calc, t_current)) {
            char err[600];
            if (!calc_table_save_one(g.calc, t_current, err, sizeof err) &&
                MessageBoxW(hwnd, TW("La tabla tiene cambios que no se pudieron guardar (¿otro programa usa la base de datos?). Se volverá a intentar al salir de AmazingCalc.\n\n¿Cerrar la ventana de todos modos?"),
                            TW("Tablas"), MB_YESNO | MB_ICONWARNING) != IDYES) return 0;
        }
        DestroyWindow(hwnd);
        return 0;
    case WM_DESTROY:
        g.tables = NULL;
        t_list = NULL;
        t_edit = NULL;
        undo_clear();
        tv_free(&t_view);
        t_shown[0] = 0;
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

/* abre el visor de tablas (o lo trae al frente) */
void tables_show(void)
{
    if (g.tables) {
        if (IsIconic(g.tables)) ShowWindow(g.tables, SW_RESTORE);
        SetForegroundWindow(g.tables);
        return;
    }
    make_window(L"AmazingCalcTables", tables_proc, TW("Tablas — AmazingCalc"), 1100, 620);
}

/* abre el visor de tablas mostrando la tabla name (p. ej. "particulas") */
void tables_show_named(const char *name)
{
    snprintf(t_current, sizeof t_current, "%s", name);
    if (!g.tables) { tables_show(); return; }
    tables_fill_combo();
    tables_load();
    tables_show();
}

/* ======================================================================
 * Visor de memoria y funciones
 * ====================================================================== */

enum { IDMEM_LIST = 100, IDMEM_INSERT, IDMEM_DELETE, IDMEM_INFO };

static HWND m_list, m_insert, m_delete, m_info;   /* controles */
static int  m_row;   /* fila que se está llenando en memory_refresh */

/* calc_each_var: una fila por variable */
static void add_var(const char *name, const char *value, void *ud)
{
    (void)ud;
    lv_set_u8(m_list, m_row, 0, name);
    lv_set(m_list, m_row, 1, TW("variable"));
    lv_set_u8(m_list, m_row, 2, value);
    m_row++;
}

/* calc_each_func: una fila por función (nombre, tipo y firma) */
static void add_fn(const char *sig, void *ud)
{
    (void)ud;
    char name[128];
    size_t n = strcspn(sig, "(");
    if (n >= sizeof name) n = sizeof name - 1;
    memcpy(name, sig, n);
    name[n] = 0;
    lv_set_u8(m_list, m_row, 0, name);
    lv_set(m_list, m_row, 1, TW("función"));
    lv_set_u8(m_list, m_row, 2, sig);
    m_row++;
}

/* vuelve a llenar la lista de variables y funciones */
void memory_refresh(void)
{
    if (!g.memory) return;
    SendMessageW(m_list, WM_SETREDRAW, FALSE, 0);
    ListView_DeleteAllItems(m_list);
    m_row = 0;
    calc_each_var(g.calc, add_var, NULL);
    calc_each_func(g.calc, add_fn, NULL);
    ListView_SetColumnWidth(m_list, 0, LVSCW_AUTOSIZE_USEHEADER);
    ListView_SetColumnWidth(m_list, 1, LVSCW_AUTOSIZE_USEHEADER);
    ListView_SetColumnWidth(m_list, 2, LVSCW_AUTOSIZE_USEHEADER);
    SendMessageW(m_list, WM_SETREDRAW, TRUE, 0);
    InvalidateRect(m_list, NULL, TRUE);
}

/* coloca los controles del visor de memoria */
static void memory_layout(HWND hwnd)
{
    RECT rc;
    GetClientRect(hwnd, &rc);
    int m = S(8), h = S(28);
    MoveWindow(m_insert, m, m, S(100), h, TRUE);
    MoveWindow(m_delete, m + S(106), m, S(90), h, TRUE);
    MoveWindow(m_info, m + S(206), m, rc.right - S(214) - m, h, TRUE);
    int top = m + h + S(6);
    MoveWindow(m_list, m, top, rc.right - 2 * m, rc.bottom - top - m, TRUE);
}

/* cambió el DPI: aplica las fuentes nuevas */
void memory_fonts_changed(void)
{
    if (!g.memory) return;
    set_font_tree(g.memory, g.font_ui);
    memory_layout(g.memory);
}

/* fila elegida, o -1 */
static int selected_row(void)
{
    return ListView_GetNextItem(m_list, -1, LVNI_SELECTED);
}

/* inserta el nombre de la fila en la calculadora (con "(" si es una función) */
static void memory_insert(int row)
{
    if (row < 0) return;
    wchar_t *name = lv_get(m_list, row, 0);
    wchar_t *kind = lv_get(m_list, row, 1);
    if (name && kind) {
        if (wcscmp(kind, TW("función")) == 0) wcscat(name, L"(");
        SetForegroundWindow(g.main);
        app_insert(name);
    }
    free(name);
    free(kind);
}

/* olvida (borra) la variable o función elegida, previa confirmación */
static void memory_delete(void)
{
    int row = selected_row();
    if (row < 0) return;
    wchar_t *name = lv_get(m_list, row, 0);
    if (!name) return;
    wchar_t q[1100];
    _snwprintf(q, 1100, TW("¿Olvidar \"%ls\"?"), name);
    q[1099] = 0;
    if (MessageBoxW(g.memory, q, TW("Memoria"), MB_YESNO | MB_ICONQUESTION) == IDYES) {
        char *u = w_to_u8(name);
        if (u) { calc_delete(g.calc, u); free(u); }
        memory_refresh();
    }
    free(name);
}

/* títulos de las columnas de la lista de memoria */
static void memory_columns(void)
{
    static const char *const titles[] = { "Nombre", "Tipo", "Valor / definición" };
    for (int i = 0; i < 3; i++) {
        LVCOLUMNW col = { 0 };
        col.mask = LVCF_TEXT;
        col.pszText = (wchar_t *)TW(titles[i]);
        SendMessageW(m_list, LVM_SETCOLUMNW, (WPARAM)i, (LPARAM)&col);
    }
}

/* cambio de idioma: columnas, botones y tipos */
void memory_relabel(void)
{
    if (!g.memory) return;
    SetWindowTextW(g.memory, TW("Memoria y funciones — AmazingCalc"));
    SetWindowTextW(m_insert, TW("Insertar"));
    SetWindowTextW(m_delete, TW("Olvidar"));
    SetWindowTextW(m_info, TW("Se guardan al salir y se cargan al iniciar."));
    memory_columns();
    memory_refresh();
}

/* procedimiento del visor de memoria (mensajes de Windows) */
static LRESULT CALLBACK memory_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_CREATE:
        g.memory = hwnd;
        m_insert = make_child(L"BUTTON", L"", WS_TABSTOP, hwnd, IDMEM_INSERT);
        m_delete = make_child(L"BUTTON", L"", WS_TABSTOP, hwnd, IDMEM_DELETE);
        m_info   = make_child(L"STATIC", L"", SS_CENTERIMAGE | SS_ENDELLIPSIS, hwnd, IDMEM_INFO);
        m_list   = make_listview(hwnd, IDMEM_LIST);
        tr_tooltip(m_insert, "Escribe en la calculadora el nombre de la variable o función elegida (también doble clic).");
        tr_tooltip(m_delete, "Olvida la variable o función elegida.");
        for (int i = 0; i < 3; i++) lv_add_column(m_list, i, L"", 0);
        memory_fonts_changed();
        memory_relabel();
        return 0;
    case WM_SIZE:
        memory_layout(hwnd);
        return 0;
    case WM_ACTIVATE:
        if (LOWORD(wp) != WA_INACTIVE && m_list) memory_refresh();
        return 0;
    case WM_COMMAND:
        if (LOWORD(wp) == IDMEM_INSERT) memory_insert(selected_row());
        if (LOWORD(wp) == IDMEM_DELETE) memory_delete();
        return 0;
    case WM_NOTIFY: {
        NMHDR *nh = (NMHDR *)lp;
        if (nh->idFrom == IDMEM_LIST && nh->code == NM_DBLCLK) memory_insert(((NMITEMACTIVATE *)lp)->iItem);
        if (nh->idFrom == IDMEM_LIST && nh->code == LVN_KEYDOWN && ((NMLVKEYDOWN *)lp)->wVKey == VK_DELETE) memory_delete();
        return 0;
    }
    case WM_CTLCOLORSTATIC: case WM_CTLCOLOREDIT: case WM_CTLCOLORLISTBOX: case WM_CTLCOLORBTN:
        return theme_ctlcolor(msg, wp, lp);
    case WM_DPICHANGED: {
        RECT *r = (RECT *)lp;
        SetWindowPos(hwnd, NULL, r->left, r->top, r->right - r->left, r->bottom - r->top, SWP_NOZORDER | SWP_NOACTIVATE);
        return 0;
    }
    case WM_DESTROY:
        g.memory = NULL;
        m_list = NULL;
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

/* abre el visor de memoria y funciones (o lo trae al frente) */
void memory_show(void)
{
    if (g.memory) {
        if (IsIconic(g.memory)) ShowWindow(g.memory, SW_RESTORE);
        SetForegroundWindow(g.memory);
        memory_refresh();
        return;
    }
    make_window(L"AmazingCalcMemory", memory_proc, TW("Memoria y funciones — AmazingCalc"), 560, 420);
}
