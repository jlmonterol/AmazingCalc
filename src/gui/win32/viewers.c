/* viewers.c — visor y editor de tablas de la base de datos (archivos .csv de la carpeta de datos) y
 * visor de memoria: variables y funciones definidas, con opciones para insertarlas u olvidarlas. */
#include "gui.h"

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
 * Se elige una celda con el ratón o con las flechas (← → cambian de columna). F2, doble clic o
 * empezar a escribir la editan en el sitio: Enter guarda, Esc cancela, Tab pasa a la columna
 * siguiente y ↑ ↓ a la fila de arriba o de abajo. Enter fuera del editor (o el botón Insertar)
 * escribe la celda en la calculadora. Cada cambio se guarda en el .csv al momento; si no se
 * puede (el archivo está abierto en Excel), queda pendiente y el botón Guardar lo reintenta.
 * Si el archivo cambió en otro programa, se vuelve a leer antes de editar.
 *
 * Tablas bilingües: con la interfaz en inglés se edita la gemela _en de la columna (la que se
 * ve); con "Mostrar todas las columnas", cada columna tal cual.
 * ====================================================================== */

enum { IDT_LABEL = 100, IDT_COMBO, IDT_RELOAD, IDT_OPENFILE, IDT_INFO, IDT_LIST, IDT_ALL,
       IDT_INSERT, IDT_EDIT, IDT_ADDROW, IDT_DELROW, IDT_ADDCOL, IDT_NEWTABLE, IDT_UNDO, IDT_SAVE,
       IDT_EDITBOX };

#define MAX_TABLE_FILES 256
#define MAX_VIEW_COLS 256
#define MAX_UNDO 100
#define T_NBTN 8
#define WM_APP_COMMIT  (WM_APP + 40)   /* el editor perdió el foco: guardar lo escrito */
#define WM_APP_CHECK   (WM_APP + 41)   /* la ventana se activó: ver si el archivo cambió */

static HWND t_label, t_combo, t_reload, t_open, t_info, t_list, t_all;   /* controles */
static HWND t_btn[T_NBTN];   /* Insertar, Editar, Agregar fila, Borrar fila, Agregar columna, Nueva tabla, Deshacer, Guardar */
static char t_current[128];   /* tabla mostrada (nombre sin .csv) */
static char t_files[MAX_TABLE_FILES][128];   /* archivos de la carpeta de datos (sin .csv) */
static int  t_nfiles;
static int  t_cols[MAX_VIEW_COLS];   /* columna de la tabla que muestra cada columna de la lista */
static int  t_ncols;
static int  t_show_all;              /* 1: todas las columnas del archivo, sin traducir */
static int  t_cur;                   /* columna elegida (de la lista) */
static wchar_t t_note[300];          /* aviso que se agrega a la línea de información */

/* editor en la celda */
static HWND t_edit;
static int  t_edit_row, t_edit_k, t_ending;
static wchar_t t_edit_orig[1100];

/* deshacer */
enum { U_CELL, U_ADDROW, U_DELROW };
typedef struct {
    int    kind, row, col;   /* col: columna de la tabla (U_CELL) */
    char  *old;  int old_text;
    char **vals; int *texts; int n;   /* fila borrada (U_DELROW) */
} Undo;
static Undo t_undo[MAX_UNDO];
static int  t_nundo;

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

static void undo_clear(void)
{
    for (int i = 0; i < t_nundo; i++) undo_free(&t_undo[i]);
    t_nundo = 0;
}

static void undo_push(const Undo *u)
{
    if (t_nundo == MAX_UNDO) {
        undo_free(&t_undo[0]);
        memmove(&t_undo[0], &t_undo[1], (MAX_UNDO - 1) * sizeof t_undo[0]);
        t_nundo--;
    }
    t_undo[t_nundo++] = *u;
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

/* columna de la tabla que se edita desde la columna k de la lista: en inglés, la gemela _en */
static int edit_col(int k)
{
    int j = t_cols[k];
    if (!t_show_all && calc_get_language() == CALC_LANG_EN) {
        int tw = calc_table_twin(g.calc, t_current, j);
        if (tw >= 0) return tw;
    }
    return j;
}

/* fila elegida, o -1 */
static int t_selected(void)
{
    return t_list ? ListView_GetNextItem(t_list, -1, LVNI_SELECTED) : -1;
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
    EnableWindow(t_btn[7], has && calc_table_dirty(g.calc, t_current));   /* Guardar */
}

/* línea de información: filas, columnas, ayuda y avisos */
static void update_info(void)
{
    if (!t_current[0]) return;
    int rows = 0;
    calc_table_size(g.calc, t_current, &rows, NULL, NULL, 0);
    wchar_t info[700];
    _snwprintf(info, 700, TW("%d filas · %d columnas · F2 o doble clic: editar · Enter: insertar en la calculadora"), rows, t_ncols);
    info[699] = 0;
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

/* texto que se ve en la celda (fila, columna k de la lista) */
static void shown_text(int row, int k, char *buf, size_t sz)
{
    if (t_show_all) calc_table_cell_plain(g.calc, t_current, row, t_cols[k], buf, sz);
    else calc_table_cell_lang(g.calc, t_current, row, t_cols[k], buf, sz);
}

/* vuelve a escribir una fila de la lista desde la tabla */
static void update_row(int row)
{
    char buf[512];
    for (int k = 0; k < t_ncols; k++) {
        shown_text(row, k, buf, sizeof buf);
        wchar_t *w = u8_to_w(buf);
        LVITEMW it = { 0 };
        it.iSubItem = k;
        it.pszText = w ? w : (wchar_t *)L"";
        SendMessageW(t_list, LVM_SETITEMTEXTW, (WPARAM)row, (LPARAM)&it);
        free(w);
    }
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
        _snwprintf(msg, 1400, TW("%ls\n\nSi el archivo está abierto en Excel u otro programa, ciérrelo y pulse Guardar. Los cambios se conservan mientras AmazingCalc siga abierto."),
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
        int r = MessageBoxW(g.tables, TW("El archivo de la tabla cambió fuera de AmazingCalc (por ejemplo, en Excel) y aquí hay cambios sin guardar.\n\n¿Volver a leer el archivo? Se pierden los cambios hechos aquí."),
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
    wcsncpy(t_note, TW("se volvió a leer porque el archivo cambió fuera de AmazingCalc"), 299);
    t_note[299] = 0;
    update_info();
    tables_data_changed();
    return 0;
}

/* ---------- llenar la lista ---------- */

/* llena la lista de tablas con los .csv de la carpeta de datos; se ve el título de cada tabla
 * en el idioma de la interfaz (el dato de cada elemento es su índice en t_files) */
static void tables_fill_combo(void)
{
    SendMessageW(t_combo, CB_RESETCONTENT, 0, 0);
    t_nfiles = 0;
    wchar_t *dir = u8_to_w(g.data_dir);
    if (!dir) return;
    wchar_t pattern[2200];
    _snwprintf(pattern, 2200, L"%ls\\*.csv", dir);
    pattern[2199] = 0;
    free(dir);
    WIN32_FIND_DATAW fd;
    HANDLE hf = FindFirstFileW(pattern, &fd);
    if (hf != INVALID_HANDLE_VALUE) {
        do {
            wchar_t *dot = wcsrchr(fd.cFileName, L'.');
            if (dot) *dot = 0;
            char *u = w_to_u8(fd.cFileName);
            if (u && t_nfiles < MAX_TABLE_FILES && strlen(u) < sizeof t_files[0]) strcpy(t_files[t_nfiles++], u);
            free(u);
        } while (FindNextFileW(hf, &fd));
        FindClose(hf);
    }
    const char *want = t_current[0] ? t_current : "elementos";
    int sel = -1;
    for (int i = 0; i < t_nfiles; i++) {
        char title[256];
        if (!calc_table_title(g.calc, t_files[i], -1, title, sizeof title)) strcpy(title, t_files[i]);   /* t_files[i] cabe: 128 < 256 */
        wchar_t *w = u8_to_w(title);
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
    SendMessageW(t_list, WM_SETREDRAW, FALSE, 0);
    lv_clear(t_list);
    t_ncols = 0;
    if (sel < 0) {
        SetWindowTextW(t_info, TW("No hay tablas en la carpeta de datos."));
        t_current[0] = 0;
        SendMessageW(t_list, WM_SETREDRAW, TRUE, 0);
        update_buttons();
        return;
    }
    int fi = (int)SendMessageW(t_combo, CB_GETITEMDATA, (WPARAM)sel, 0);
    if (fi < 0 || fi >= t_nfiles) { SendMessageW(t_list, WM_SETREDRAW, TRUE, 0); return; }
    if (strcmp(t_current, t_files[fi]) != 0) { undo_clear(); t_cur = 0; t_note[0] = 0; }
    snprintf(t_current, sizeof t_current, "%s", t_files[fi]);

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
    for (int i = 0; i < rows; i++)
        for (int k = 0; k < t_ncols; k++) {
            shown_text(i, k, buf, sizeof buf);
            lv_set_u8(t_list, i, k, buf);
        }
    for (int k = 0; k < t_ncols; k++) {
        ListView_SetColumnWidth(t_list, k, LVSCW_AUTOSIZE_USEHEADER);
        if (ListView_GetColumnWidth(t_list, k) < S(60)) ListView_SetColumnWidth(t_list, k, S(60));
    }
    SendMessageW(t_list, WM_SETREDRAW, TRUE, 0);
    InvalidateRect(t_list, NULL, TRUE);
    update_info();
}

/* recarga la tabla mostrada (un programa pudo cambiarla) conservando la posición */
void tables_refresh(void)
{
    if (!g.tables) return;
    int top = ListView_GetTopIndex(t_list);
    int sel = t_selected();
    tables_load();
    int n = ListView_GetItemCount(t_list);
    if (n > 0) {
        int per = ListView_GetCountPerPage(t_list);
        int last = top + per - 1;
        ListView_EnsureVisible(t_list, last < n ? last : n - 1, FALSE);
        ListView_EnsureVisible(t_list, top < n ? top : n - 1, FALSE);
        if (sel >= 0) t_select(sel);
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
    int j = edit_col(k), force_text = 0;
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
    un.row = row;
    un.col = j;
    un.old = cell_snapshot(row, j, &un.old_text);
    int ok = force_text && *s ? calc_table_set_text(g.calc, t_current, row, j, s)
                              : calc_table_set_cell(g.calc, t_current, row, j, s);
    free(u);
    if (!ok) { undo_free(&un); return 0; }
    undo_push(&un);
    t_note[0] = 0;
    update_row(row);
    int wid = ListView_GetColumnWidth(t_list, k);   /* que el texto nuevo quepa (sin achicar la columna) */
    ListView_SetColumnWidth(t_list, k, LVSCW_AUTOSIZE_USEHEADER);
    if (ListView_GetColumnWidth(t_list, k) < wid) ListView_SetColumnWidth(t_list, k, wid);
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
        int j = edit_col(k), src = j;
        char buf[1024] = "";
        calc_table_cell_exact(g.calc, t_current, row, j, buf, sizeof buf);
        if (!buf[0] && j != t_cols[k]) {   /* gemela en inglés vacía: se ve (y se edita) el español */
            src = t_cols[k];
            calc_table_cell_exact(g.calc, t_current, row, src, buf, sizeof buf);
        }
        char tmp[1100];
        if (buf[0] && calc_table_cell_is_text(g.calc, t_current, row, src) && looks_number(buf)) {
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
static void insert_cell(int row, int col)
{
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
    int row = t_selected();
    if (row < 0 || t_cur >= t_ncols || !check_external()) return;
    int j = edit_col(t_cur);
    Undo un = { 0 };
    un.kind = U_CELL;
    un.row = row;
    un.col = j;
    un.old = cell_snapshot(row, j, &un.old_text);
    if (!un.old || !un.old[0] || !calc_table_set_cell(g.calc, t_current, row, j, "")) { undo_free(&un); return; }
    undo_push(&un);
    update_row(row);
    save_now();
}

/* agrega una fila vacía debajo de la elegida (o al final) y empieza a editarla */
static void add_row(void)
{
    if (!t_current[0] || !check_external()) return;
    int sel = t_selected();
    int r = calc_table_insert_row(g.calc, t_current, sel >= 0 ? sel + 1 : -1);
    if (r < 0) return;
    Undo un = { 0 };
    un.kind = U_ADDROW;
    un.row = r;
    undo_push(&un);
    t_note[0] = 0;
    tables_refresh();
    save_now();
    t_select(r);
    begin_edit(r, 0, NULL);
}

/* borra la fila elegida, previa confirmación */
static void delete_row(void)
{
    int row = t_selected();
    if (row < 0 || !check_external()) return;
    char first[200] = "";
    if (t_ncols > 0) shown_text(row, 0, first, sizeof first);
    wchar_t *wf = u8_to_w(first);
    wchar_t q[400];
    _snwprintf(q, 400, TW("¿Borrar la fila %d (%ls)?"), row + 1, wf ? wf : L"");
    q[399] = 0;
    free(wf);
    if (MessageBoxW(g.tables, q, TW("Tablas"), MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) != IDYES) return;
    int cols = 0;
    calc_table_size(g.calc, t_current, NULL, &cols, NULL, 0);
    Undo un = { 0 };
    un.kind = U_DELROW;
    un.row = row;
    un.vals = calloc((size_t)(cols > 0 ? cols : 1), sizeof *un.vals);
    un.texts = calloc((size_t)(cols > 0 ? cols : 1), sizeof *un.texts);
    if (un.vals && un.texts) {
        un.n = cols;
        for (int j = 0; j < cols; j++) un.vals[j] = cell_snapshot(row, j, &un.texts[j]);
    }
    if (!calc_table_delete_row(g.calc, t_current, row)) { undo_free(&un); return; }
    if (un.n) undo_push(&un);
    else undo_free(&un);
    t_note[0] = 0;
    tables_refresh();
    save_now();
}

/* deshace el último cambio */
static void undo_last(void)
{
    if (t_nundo == 0 || !t_current[0]) return;
    if (t_edit) end_edit(0);
    Undo u = t_undo[--t_nundo];
    int sel = u.row;
    if (u.kind == U_CELL) {
        cell_restore(u.row, u.col, u.old, u.old_text);
        update_row(u.row);
    } else if (u.kind == U_ADDROW) {
        calc_table_delete_row(g.calc, t_current, u.row);
        tables_refresh();
        sel = u.row > 0 ? u.row - 1 : 0;
    } else {
        int r = calc_table_insert_row(g.calc, t_current, u.row);
        if (r >= 0)
            for (int j = 0; j < u.n; j++) cell_restore(r, j, u.vals[j], u.texts[j]);
        tables_refresh();
    }
    undo_free(&u);
    t_note[0] = 0;
    t_select(sel);
    save_now();
}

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

/* Nueva tabla: archivo, columnas y títulos */
static void new_table(void)
{
    if (t_edit) end_edit(1);
    Form f = { 0 };
    f.title = TW("Nueva tabla");
    f.intro = TW("Se crea el archivo nombre.csv en la carpeta de datos. Escriba las columnas separadas por comas (p. ej. nombre, precio, cantidad).");
    f.label[0] = TW("Nombre del archivo:");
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
    MoveWindow(t_open, x, m, S(120), h, TRUE);          x += S(120) + S(12);
    MoveWindow(t_all, x, m, S(260), h, TRUE);
    int top = m + h + S(6);
    static const int widths[T_NBTN] = { 80, 70, 100, 90, 130, 110, 80, 80 };
    x = m;
    for (int i = 0; i < T_NBTN; i++) {
        MoveWindow(t_btn[i], x, top, S(widths[i]), h, TRUE);
        x += S(widths[i]) + S(4);
        if (i == 0 || i == 5) x += S(8);   /* grupos: insertar | editar... | deshacer, guardar */
    }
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
    static const char *const btn[T_NBTN] = { "&Insertar", "&Editar", "Agregar &fila", "&Borrar fila",
                                             "Agregar &columna...", "&Nueva tabla...", "&Deshacer", "&Guardar" };
    SetWindowTextW(g.tables, TW("Tablas — AmazingCalc"));
    SetWindowTextW(t_label, TW("Tabla:"));
    SetWindowTextW(t_reload, TW("Actualizar"));
    SetWindowTextW(t_open, TW("Abrir archivo..."));
    SetWindowTextW(t_all, TW("&Mostrar todas las columnas"));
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
        case 'S':       if (ctrl) { save_now(); return 0; } break;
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
        if (wp == L'\r' || wp == 26 || wp == 19) return 0;   /* sin pitido (Enter, Ctrl+Z, Ctrl+S) */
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
        wchar_t *txt = lv_get(t_list, row, sub);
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
        t_open   = make_child(L"BUTTON", L"", WS_TABSTOP, hwnd, IDT_OPENFILE);
        t_all    = make_child(L"BUTTON", L"", WS_TABSTOP | BS_AUTOCHECKBOX, hwnd, IDT_ALL);
        for (int i = 0; i < T_NBTN; i++) t_btn[i] = make_child(L"BUTTON", L"", WS_TABSTOP, hwnd, IDT_INSERT + i);
        t_info   = make_child(L"STATIC", L"", SS_CENTERIMAGE | SS_ENDELLIPSIS | SS_NOPREFIX, hwnd, IDT_INFO);
        t_list   = make_listview(hwnd, IDT_LIST);
        SetWindowSubclass(t_list, list_proc, 9, 0);
        SendMessageW(t_all, BM_SETCHECK, t_show_all ? BST_CHECKED : BST_UNCHECKED, 0);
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
                MessageBoxW(hwnd, TW("Hay cambios sin guardar en esta tabla. ¿Descartarlos y volver a leer los archivos?"),
                            TW("Tablas"), MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) != IDYES) break;
            if (t_current[0]) calc_table_forget(g.calc, t_current);
            calc_reload_tables(g.calc);
            undo_clear();
            t_note[0] = 0;
            tables_fill_combo();
            tables_load();
            tables_data_changed();
            break;
        case IDT_OPENFILE:
            if (t_current[0]) {
                char path[2300];
                snprintf(path, sizeof path, "%s\\%s.csv", g.data_dir, t_current);
                wchar_t *w = u8_to_w(path);
                if (w) { ShellExecuteW(hwnd, L"open", w, NULL, NULL, SW_SHOWNORMAL); free(w); }
            }
            break;
        case IDT_INSERT:   insert_cell(t_selected(), t_cur); break;
        case IDT_EDIT:     begin_edit(t_selected() >= 0 ? t_selected() : 0, t_cur, NULL); break;
        case IDT_ADDROW:   add_row(); break;
        case IDT_DELROW:   delete_row(); break;
        case IDT_ADDCOL:   add_column(); break;
        case IDT_NEWTABLE: new_table(); break;
        case IDT_UNDO:     undo_last(); break;
        case IDT_SAVE:     save_now(); break;
        }
        return 0;
    case WM_NOTIFY: {
        NMHDR *nh = (NMHDR *)lp;
        if (nh->idFrom != IDT_LIST) return 0;
        if (nh->code == NM_CUSTOMDRAW) return list_customdraw((NMLVCUSTOMDRAW *)lp);
        if (nh->code == NM_DBLCLK) {
            NMITEMACTIVATE *ia = (NMITEMACTIVATE *)lp;
            if (ia->iItem >= 0) begin_edit(ia->iItem, ia->iSubItem >= 0 ? ia->iSubItem : t_cur, NULL);
        }
        if (nh->code == LVN_ITEMCHANGED) update_buttons();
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
                MessageBoxW(hwnd, TW("La tabla tiene cambios que no se pudieron guardar (¿está abierta en Excel?). Se volverá a intentar al salir de AmazingCalc.\n\n¿Cerrar la ventana de todos modos?"),
                            TW("Tablas"), MB_YESNO | MB_ICONWARNING) != IDYES) return 0;
        }
        DestroyWindow(hwnd);
        return 0;
    case WM_DESTROY:
        g.tables = NULL;
        t_list = NULL;
        t_edit = NULL;
        undo_clear();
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
    make_window(L"AmazingCalcTables", tables_proc, TW("Tablas — AmazingCalc"), 900, 560);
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
