/* nutricion.c — ventana de la calculadora nutricional (Win32).
 *
 * Arriba se busca un alimento (por nombre o por grupo) en la lista; abajo se escribe la
 * cantidad en gramos, onzas, libras o en una medida casera (1 taza, 1 huevo grande...) y se
 * ven sus calorías, proteína, grasa, carbohidratos y fibra. "Agregar al plato" suma la
 * porción a la lista inferior, que muestra el total de la comida. A su derecha, el gráfico del
 * "plato saludable" compara el plato con el modelo elegido (Minsa o Harvard y Canadá): la mitad
 * de verduras, un cuarto de proteínas y un cuarto de carbohidratos, con consejos.
 *
 * Los datos y los cálculos están en ../common/nutricion.c; aquí sólo está la ventana. */
#include "gui.h"
#include "nutricion.h"
#include "energia.h"

#include <shellapi.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include <math.h>

/* identificadores de los controles */
enum {
    IDN_LSEARCH = 100, IDN_SEARCH, IDN_LGROUP, IDN_GROUP, IDN_LIST,
    IDN_LQTY, IDN_QTY, IDN_UNIT, IDN_GRAMS, IDN_RESULT, IDN_ADD,
    IDN_LPLATE, IDN_PLATE, IDN_TOTAL, IDN_REMOVE, IDN_CLEAR, IDN_INSERT, IDN_EDIT,
    IDN_LMODEL, IDN_MODEL, IDN_CHART, IDN_ENERGY, IDN_MICRO
};

#define MAX_MEASURES 24   /* medidas de un alimento: 4 de peso y sus porciones */

static HWND n_lsearch, n_search, n_lgroup, n_group, n_list;   /* búsqueda y lista de alimentos */
static HWND n_lqty, n_qty, n_unit, n_grams, n_result, n_add;  /* cantidad y resultado */
static HWND n_lplate, n_plate, n_total;                       /* el plato */
static HWND n_remove, n_clear, n_insert, n_edit;              /* botones */
static HWND n_lmodel, n_model, n_chart;                       /* plato saludable */
static HWND n_micro;                                          /* abre Vitaminas y minerales */
static HWND n_energy;                                         /* abre Calorías y proteína */
static int  plate_model = PLATE_MINSA;                        /* modelo elegido */
static int  loaded;          /* 1 si las tablas se leyeron bien */
static int  cur_food = -1;   /* alimento elegido en la lista */
static NutMeasure measures[MAX_MEASURES];   /* medidas del alimento elegido */
static int  nmeasures;
static double cur_grams;     /* gramos de la cantidad escrita (-1 si no es válida) */
/* orden de cada lista: columna (-1 = el de la tabla) y sentido; se cambia con clic en el encabezado */
static int  sort_col[2] = { -1, -1 }, sort_desc[2];
static void apply_sort(int which);

/* dato de las tablas en el idioma de la interfaz, en UTF-16 */
#define nut_trw(es) TW(nut_tr(es))

/* ---------- utilidades ---------- */

/* crea un control hijo visible */
static HWND child(HWND parent, const wchar_t *cls, const wchar_t *text, DWORD style, int id, DWORD ex)
{
    return CreateWindowExW(ex, cls, text, WS_CHILD | WS_VISIBLE | style, 0, 0, 0, 0, parent,
                           (HMENU)(INT_PTR)id, g.inst, NULL);
}

/* pone un texto UTF-8 en un control */
static void set_text_u8(HWND h, const char *s)
{
    wchar_t *w = u8_to_w(s);
    SetWindowTextW(h, w ? w : L"");
    free(w);
}

/* agrega una columna a una lista (right: números alineados a la derecha) */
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

/* escribe una celda UTF-8; la columna 0 crea la fila con el dato data */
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

/* fila elegida en una lista, o -1 */
static int lv_selected(HWND lv)
{
    return ListView_GetNextItem(lv, -1, LVNI_SELECTED);
}

/* lista en modo de detalle con selección de fila completa */
static HWND make_list(HWND parent, int id)
{
    HWND lv = CreateWindowExW(WS_EX_CLIENTEDGE, WC_LISTVIEWW, NULL,
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | LVS_REPORT | LVS_SHOWSELALWAYS | LVS_SINGLESEL,
        0, 0, 0, 0, parent, (HMENU)(INT_PTR)id, g.inst, NULL);
    ListView_SetExtendedListViewStyle(lv, LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES | LVS_EX_DOUBLEBUFFER | LVS_EX_LABELTIP);
    return lv;
}

/* número con d decimales (sin "-0") */
static void fmt_num(char *buf, size_t n, double v, int d)
{
    snprintf(buf, n, "%.*f", d, v);
    if (strcmp(buf, "-0") == 0 || strcmp(buf, "-0.0") == 0) memmove(buf, buf + 1, strlen(buf));
}

/* ---------- plato saludable ---------- */

/* colores de las tres partes del plato */
static const unsigned PART_COLOR[3] = { 0x5DAE4B, 0xD9704F, 0xEBB943 };

/* mezcla de dos colores 0xRRGGBB (k = 0: a, 1: b) */
static unsigned mix(unsigned a, unsigned b, double k)
{
    unsigned r = 0;
    for (int s = 0; s <= 16; s += 8) {
        double ca = (a >> s) & 0xFF, cb = (b >> s) & 0xFF;
        r |= (unsigned)(ca + (cb - ca) * k + 0.5) << s;
    }
    return r;
}

static void draw_u8(HDC dc, const char *s, RECT *r, UINT flags)
{
    wchar_t *w = u8_to_w(s);
    if (w) { DrawTextW(dc, w, -1, r, flags | DT_NOPREFIX); free(w); }
}

/* sectores de un círculo (fracciones que suman 1), desde arriba en el sentido del reloj */
static void draw_pie(HDC dc, int cx, int cy, int r, const double frac[3], const unsigned col[3])
{
    SetArcDirection(dc, AD_CLOCKWISE);
    double a = 90, pi = 3.14159265358979;
    HGDIOBJ op = SelectObject(dc, GetStockObject(NULL_PEN));
    for (int k = 0; k < 3; k++) {
        if (frac[k] <= 0) continue;
        double b = a - 360 * frac[k];
        HBRUSH br = CreateSolidBrush(TC(col[k]));
        HGDIOBJ ob = SelectObject(dc, br);
        if (frac[k] >= 0.9999) Ellipse(dc, cx - r, cy - r, cx + r + 1, cy + r + 1);
        else Pie(dc, cx - r, cy - r, cx + r + 1, cy + r + 1,
                 cx + (int)(r * cos(a * pi / 180)), cy - (int)(r * sin(a * pi / 180)),
                 cx + (int)(r * cos(b * pi / 180)), cy - (int)(r * sin(b * pi / 180)));
        SelectObject(dc, ob);
        DeleteObject(br);
        a = b;
    }
    SelectObject(dc, op);
    SetArcDirection(dc, AD_COUNTERCLOCKWISE);
}

/* dibuja el gráfico: anillo de afuera = meta del modelo; círculo de adentro = el plato */
static void paint_chart(HWND hwnd, HDC dc)
{
    const Theme *t = g.th;
    RECT rc;
    GetClientRect(hwnd, &rc);
    HBRUSH bb = CreateSolidBrush(TC(t->panel));
    FillRect(dc, &rc, bb);
    DeleteObject(bb);
    HPEN pen = CreatePen(PS_SOLID, 1, TC(t->border));
    HGDIOBJ op = SelectObject(dc, pen), ob = SelectObject(dc, GetStockObject(NULL_BRUSH));
    Rectangle(dc, 0, 0, rc.right, rc.bottom);
    SelectObject(dc, op); SelectObject(dc, ob);
    DeleteObject(pen);
    SetBkMode(dc, TRANSPARENT);
    SelectObject(dc, g.font_ui);

    int pad = S(10), R = (rc.bottom - 2 * pad) / 2 > S(62) ? S(62) : (rc.bottom - 2 * pad) / 2;
    if (R < S(30)) R = S(30);
    int cx = pad + R, cy = pad + R;
    NutPlateCheck ck;
    int any = nut_plate_check(plate_model, &ck);
    double target[3] = { 0.5, 0.25, 0.25 }, frac[3];
    unsigned tint[3];
    for (int k = 0; k < 3; k++) tint[k] = mix(PART_COLOR[k], t->panel, 0.55);
    draw_pie(dc, cx, cy, R, target, tint);
    HBRUSH hole = CreateSolidBrush(TC(t->panel));
    HGDIOBJ oh = SelectObject(dc, hole), on = SelectObject(dc, GetStockObject(NULL_PEN));
    int ri = R - S(7);
    Ellipse(dc, cx - ri, cy - ri, cx + ri + 1, cy + ri + 1);
    SelectObject(dc, oh); SelectObject(dc, on);
    DeleteObject(hole);
    if (any) {
        for (int k = 0; k < 3; k++) frac[k] = ck.pct[k] / 100.0;
        draw_pie(dc, cx, cy, ri - S(2), frac, PART_COLOR);
    }

    /* textos: las tres partes a la derecha del círculo, lo demás debajo */
    int tx = cx + R + S(12), y = pad;
    if (!any) {
        RECT r = { tx, pad, rc.right - pad, rc.bottom - pad };
        SetTextColor(dc, TC(t->dim));
        draw_u8(dc, T("Agregue alimentos al plato para compararlo con el plato saludable: la mitad de verduras, un cuarto de proteínas y un cuarto de carbohidratos."), &r, DT_WORDBREAK);
        return;
    }
    char advice[1600];
    nut_plate_advice(plate_model, &ck, advice, sizeof advice);
    char *line = advice;
    for (int k = 0; line && *line; k++) {
        char *nl = strchr(line, '\n');
        if (nl) *nl = 0;
        RECT r;
        if (k < 3) {   /* parte del plato: cuadrito de color y su línea */
            RECT sq = { tx, y + S(3), tx + S(12), y + S(15) };
            HBRUSH b = CreateSolidBrush(TC(PART_COLOR[k]));
            FillRect(dc, &sq, b);
            DeleteObject(b);
            r = (RECT){ tx + S(18), y, rc.right - pad, y + S(60) };
            SetTextColor(dc, TC(ck.status[k] == 0 ? t->text : t->accent));
        } else {
            if (y < cy + R + S(8)) y = cy + R + S(8);
            r = (RECT){ pad, y, rc.right - pad, rc.bottom - S(4) };
            SetTextColor(dc, TC(t->dim));
        }
        RECT m = r;
        draw_u8(dc, line, &m, DT_WORDBREAK | DT_CALCRECT);
        draw_u8(dc, line, &r, DT_WORDBREAK | DT_END_ELLIPSIS);
        y += (m.bottom - m.top) + S(6);
        line = nl ? nl + 1 : NULL;
    }
}

static LRESULT CALLBACK chart_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    if (msg == WM_ERASEBKGND) return 1;
    if (msg == WM_PAINT) {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(hwnd, &ps);
        RECT rc;
        GetClientRect(hwnd, &rc);
        HDC mem = CreateCompatibleDC(dc);
        HBITMAP bmp = CreateCompatibleBitmap(dc, rc.right, rc.bottom);
        HGDIOBJ old = SelectObject(mem, bmp);
        paint_chart(hwnd, mem);
        BitBlt(dc, 0, 0, rc.right, rc.bottom, mem, 0, 0, SRCCOPY);
        SelectObject(mem, old);
        DeleteObject(bmp);
        DeleteDC(mem);
        EndPaint(hwnd, &ps);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

/* modelos en la lista (también al cambiar de idioma) */
static void fill_models(void)
{
    SendMessageW(n_model, CB_RESETCONTENT, 0, 0);
    for (int k = 0; k < PLATE_NMODELS; k++) SendMessageW(n_model, CB_ADDSTRING, 0, (LPARAM)TW(nut_plate_model(k)));
    SendMessageW(n_model, CB_SETCURSEL, (WPARAM)plate_model, 0);
}

/* ---------- lista de alimentos ---------- */

/* títulos de las columnas (también al cambiar de idioma) */
static void set_columns(void)
{
    lv_column(n_list, 0, "Alimento", S(230), 0);
    lv_column(n_list, 1, "kcal/100 g", S(80), 1);
    lv_column(n_list, 2, "Proteína", S(70), 1);
    lv_column(n_list, 3, "Grasa", S(60), 1);
    lv_column(n_list, 4, "Carbohidratos", S(95), 1);
    lv_column(n_list, 5, "Fibra", S(55), 1);
    lv_column(n_plate, 0, "Alimento", S(200), 0);
    lv_column(n_plate, 1, "Cantidad", S(130), 0);
    lv_column(n_plate, 2, "g", S(45), 1);
    lv_column(n_plate, 3, "kcal", S(50), 1);
    lv_column(n_plate, 4, "Proteína", S(64), 1);
    lv_column(n_plate, 5, "Grasa", S(52), 1);
    lv_column(n_plate, 6, "Carbohidratos", S(92), 1);
    lv_column(n_plate, 7, "Fibra", S(48), 1);
}

/* la primera columna (el nombre) ocupa el ancho que dejan las demás */
static void fit_first_column(HWND lv)
{
    HWND hd = ListView_GetHeader(lv);
    int n = hd ? Header_GetItemCount(hd) : 0;
    RECT rc;
    GetClientRect(lv, &rc);
    int rest = 0;
    for (int j = 1; j < n; j++) rest += ListView_GetColumnWidth(lv, j);
    int w = rc.right - rest - GetSystemMetricsForDpi(SM_CXVSCROLL, g.dpi);   /* deja lugar a la barra */
    ListView_SetColumnWidth(lv, 0, w > S(120) ? w : S(120));
}

/* grupo elegido en la lista de grupos (español), o "" para todos */
static const char *current_group(void)
{
    int sel = (int)SendMessageW(n_group, CB_GETCURSEL, 0, 0);
    int idx = sel < 0 ? -1 : (int)SendMessageW(n_group, CB_GETITEMDATA, (WPARAM)sel, 0);
    const NutFood *f = nut_food(idx);
    return f ? f->group : "";
}

/* llena la lista de grupos: "Todos" y uno por grupo (dato: un alimento del grupo) */
static void fill_groups(void)
{
    int sel = (int)SendMessageW(n_group, CB_GETCURSEL, 0, 0);
    SendMessageW(n_group, CB_RESETCONTENT, 0, 0);
    int idx = (int)SendMessageW(n_group, CB_ADDSTRING, 0, (LPARAM)TW("Todos"));
    SendMessageW(n_group, CB_SETITEMDATA, (WPARAM)idx, (LPARAM)-1);
    const char *groups[32];
    int ng = nut_groups(groups, 32);
    for (int k = 0; k < ng; k++) {
        int food = -1;
        for (int i = 0; i < nut_count() && food < 0; i++)
            if (strcmp(nut_food(i)->group, groups[k]) == 0) food = i;
        idx = (int)SendMessageW(n_group, CB_ADDSTRING, 0, (LPARAM)nut_trw(groups[k]));
        SendMessageW(n_group, CB_SETITEMDATA, (WPARAM)idx, (LPARAM)food);
    }
    SendMessageW(n_group, CB_SETCURSEL, (WPARAM)(sel >= 0 && sel <= ng ? sel : 0), 0);
}

/* llena la lista de alimentos según la búsqueda y el grupo; conserva el elegido si sigue */
static void fill_foods(void)
{
    char *filter = window_text_u8(n_search);
    const char *group = current_group();
    SendMessageW(n_list, WM_SETREDRAW, FALSE, 0);
    ListView_DeleteAllItems(n_list);
    int row = 0, keep = -1;
    for (int i = 0; i < nut_count(); i++) {
        if (!nut_match(i, group, filter)) continue;
        const NutFood *f = nut_food(i);
        char b[32];
        lv_cell(n_list, row, 0, nut_tr(f->name), i);
        fmt_num(b, sizeof b, f->v[NUT_KCAL], 0);  lv_cell(n_list, row, 1, b, 0);
        fmt_num(b, sizeof b, f->v[NUT_PROT], 1);  lv_cell(n_list, row, 2, b, 0);
        fmt_num(b, sizeof b, f->v[NUT_FAT], 1);   lv_cell(n_list, row, 3, b, 0);
        fmt_num(b, sizeof b, f->v[NUT_CARB], 1);  lv_cell(n_list, row, 4, b, 0);
        fmt_num(b, sizeof b, f->v[NUT_FIBER], 1); lv_cell(n_list, row, 5, b, 0);
        if (i == cur_food) keep = row;
        row++;
    }
    free(filter);
    apply_sort(0);
    if (keep >= 0) {   /* el orden movió las filas: se busca otra vez el alimento elegido */
        LVFINDINFOW fi = { 0 };
        fi.flags = LVFI_PARAM;
        fi.lParam = cur_food;
        keep = (int)SendMessageW(n_list, LVM_FINDITEMW, (WPARAM)-1, (LPARAM)&fi);
    }
    if (keep < 0 && row > 0) keep = 0;   /* elige el primero de la búsqueda */
    if (keep >= 0) {
        ListView_SetItemState(n_list, keep, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
        ListView_EnsureVisible(n_list, keep, FALSE);
    }
    SendMessageW(n_list, WM_SETREDRAW, TRUE, 0);
    InvalidateRect(n_list, NULL, TRUE);
    if (row == 0) {   /* nada coincide */
        cur_food = -1;
        nmeasures = 0;
        SendMessageW(n_unit, CB_RESETCONTENT, 0, 0);
    }
}

/* ---------- orden por columnas ---------- */

/* valor numérico de una fila para ordenar: which 0 = lista de alimentos (dato: índice del
 * alimento), 1 = plato (dato: índice de la porción); col es la columna de la lista */
static double sort_value(int which, LPARAM data, int col)
{
    static const int FOOD_COL[] = { -1, NUT_KCAL, NUT_PROT, NUT_FAT, NUT_CARB, NUT_FIBER };
    static const int PLATE_COL[] = { -1, -1, -2, NUT_KCAL, NUT_PROT, NUT_FAT, NUT_CARB, NUT_FIBER };
    if (which == 0) {
        const NutFood *f = nut_food((int)data);
        return f && col > 0 && col < 6 ? f->v[FOOD_COL[col]] : 0;
    }
    const NutItem *it = nut_plate_item((int)data);
    if (!it || col < 2 || col > 7) return 0;
    return PLATE_COL[col] == -2 ? it->grams : it->v[PLATE_COL[col]];
}

/* texto de una fila para ordenar por nombre (columna 0) o por medida (columna 1 del plato) */
static const char *sort_text(int which, LPARAM data, int col)
{
    if (which == 0) { const NutFood *f = nut_food((int)data); return f ? nut_tr(f->name) : ""; }
    const NutItem *it = nut_plate_item((int)data);
    if (!it) return "";
    return col == 1 ? nut_tr(it->measure) : nut_tr(it->food);
}

/* comparación para ListView_SortItems; lp_sort = 0 (alimentos) o 1 (plato) */
static int CALLBACK compare_rows(LPARAM a, LPARAM b, LPARAM lp_sort)
{
    int which = (int)lp_sort, col = sort_col[which];
    int r;
    if (col == 0 || (which == 1 && col == 1)) {
        wchar_t *wa = u8_to_w(sort_text(which, a, col)), *wb = u8_to_w(sort_text(which, b, col));
        r = (wa && wb) ? CompareStringEx(LOCALE_NAME_USER_DEFAULT, LINGUISTIC_IGNORECASE, wa, -1, wb, -1, NULL, NULL, 0) - 2 : 0;
        free(wa);
        free(wb);
    } else {
        double va = sort_value(which, a, col), vb = sort_value(which, b, col);
        r = va < vb ? -1 : va > vb ? 1 : 0;
    }
    if (r == 0) r = a < b ? -1 : a > b;   /* empate: el orden de la tabla */
    return sort_desc[which] ? -r : r;
}

/* ordena una lista según su columna elegida y marca la flecha en el encabezado */
static void apply_sort(int which)
{
    HWND lv = which ? n_plate : n_list;
    if (sort_col[which] >= 0) ListView_SortItems(lv, compare_rows, (LPARAM)which);
    HWND hd = ListView_GetHeader(lv);
    int n = hd ? Header_GetItemCount(hd) : 0;
    for (int j = 0; j < n; j++) {
        HDITEMW hi = { 0 };
        hi.mask = HDI_FORMAT;
        Header_GetItem(hd, j, &hi);
        hi.fmt &= ~(HDF_SORTUP | HDF_SORTDOWN);
        if (j == sort_col[which]) hi.fmt |= sort_desc[which] ? HDF_SORTDOWN : HDF_SORTUP;
        Header_SetItem(hd, j, &hi);
    }
}

/* clic en un encabezado: ordena por esa columna; otro clic invierte el sentido. Los números
 * empiezan de mayor a menor (p. ej. lo que más proteína tiene), los textos de la A a la Z. */
static void on_column_click(int which, int col)
{
    if (sort_col[which] == col) {
        sort_desc[which] = !sort_desc[which];
    } else {
        sort_col[which] = col;
        sort_desc[which] = !(col == 0 || (which == 1 && col == 1));
    }
    apply_sort(which);
    HWND lv = which ? n_plate : n_list;
    int sel = lv_selected(lv);
    if (sel >= 0) ListView_EnsureVisible(lv, sel, FALSE);
}

/* ---------- cantidad y resultado ---------- */

/* llena las medidas del alimento elegido, conservando la medida anterior si existe */
static void fill_measures(void)
{
    char old[96] = "";
    int sel = (int)SendMessageW(n_unit, CB_GETCURSEL, 0, 0);
    if (sel >= 0 && sel < nmeasures) snprintf(old, sizeof old, "%s", measures[sel].label);
    SendMessageW(n_unit, CB_RESETCONTENT, 0, 0);
    nmeasures = cur_food >= 0 ? nut_measures(cur_food, measures, MAX_MEASURES) : 0;
    int pick = 0;
    for (int i = 0; i < nmeasures; i++) {
        SendMessageW(n_unit, CB_ADDSTRING, 0, (LPARAM)nut_trw(measures[i].label));
        if (old[0] && strcmp(old, measures[i].label) == 0) pick = i;
    }
    if (nmeasures > 0) SendMessageW(n_unit, CB_SETCURSEL, (WPARAM)pick, 0);
}

/* calcula los valores de la cantidad escrita y los muestra en esta ventana */
static void compute_portion(void)
{
    cur_grams = -1;
    EnableWindow(n_add, FALSE);
    const NutFood *f = nut_food(cur_food);
    int m = (int)SendMessageW(n_unit, CB_GETCURSEL, 0, 0);
    char *txt = window_text_u8(n_qty);
    double qty;
    int ok = txt && nut_parse_qty(txt, &qty);
    free(txt);
    if (!f || m < 0 || m >= nmeasures) {
        set_text_u8(n_grams, "");
        set_text_u8(n_result, loaded ? T("Elija un alimento de la lista.") : "");
        return;
    }
    if (!ok) {
        set_text_u8(n_grams, "");
        set_text_u8(n_result, T("Escriba un número."));
        return;
    }
    cur_grams = qty * measures[m].grams;
    double v[NUT_NV], pct[3];
    nut_compute(cur_food, cur_grams, v);
    char line[512], g1[32];
    fmt_num(g1, sizeof g1, cur_grams, cur_grams == (long long)cur_grams ? 0 : 1);
    snprintf(line, sizeof line, "= %s g", g1);
    set_text_u8(n_grams, line);

    char k[32], p[32], fa[32], c[32], fi[32];
    fmt_num(k, sizeof k, v[NUT_KCAL], 0);
    fmt_num(p, sizeof p, v[NUT_PROT], 1);
    fmt_num(fa, sizeof fa, v[NUT_FAT], 1);
    fmt_num(c, sizeof c, v[NUT_CARB], 1);
    fmt_num(fi, sizeof fi, v[NUT_FIBER], 1);
    int n = snprintf(line, sizeof line, T("%s kcal · Proteína %s g · Grasa %s g · Carbohidratos %s g · Fibra %s g"),
                     k, p, fa, c, fi);
    if (nut_energy_split(v, pct) && n > 0 && (size_t)n < sizeof line)
        snprintf(line + n, sizeof line - (size_t)n, T("\nCalorías de: proteína %.0f %% · grasa %.0f %% · carbohidratos %.0f %%"),
                 pct[0], pct[1], pct[2]);
    set_text_u8(n_result, line);
    EnableWindow(n_add, cur_grams > 0);
}

/* vuelve a calcular la porción, aquí y en la ventana de vitaminas y minerales */
static void recompute(void)
{
    compute_portion();
    micro_update(cur_food, cur_grams);
}

/* cambió el alimento elegido en la lista */
static void on_food_selected(void)
{
    int row = lv_selected(n_list);
    if (row < 0) return;
    LVITEMW it = { 0 };
    it.mask = LVIF_PARAM;
    it.iItem = row;
    SendMessageW(n_list, LVM_GETITEMW, 0, (LPARAM)&it);
    if ((int)it.lParam == cur_food && nmeasures > 0) return;
    cur_food = (int)it.lParam;
    fill_measures();
    recompute();
}

/* ---------- plato ---------- */

/* muestra las porciones del plato y el total */
static void fill_plate(void)
{
    SendMessageW(n_plate, WM_SETREDRAW, FALSE, 0);
    ListView_DeleteAllItems(n_plate);
    for (int i = 0; i < nut_plate_count(); i++) {
        const NutItem *it = nut_plate_item(i);
        char b[160], q[32];
        fmt_num(q, sizeof q, it->qty, it->qty == (long long)it->qty ? 0 : 2);
        lv_cell(n_plate, i, 0, nut_tr(it->food), i);
        snprintf(b, sizeof b, "%s × %s", q, nut_tr(it->measure));
        lv_cell(n_plate, i, 1, b, 0);
        fmt_num(b, sizeof b, it->grams, 0);          lv_cell(n_plate, i, 2, b, 0);
        fmt_num(b, sizeof b, it->v[NUT_KCAL], 0);    lv_cell(n_plate, i, 3, b, 0);
        fmt_num(b, sizeof b, it->v[NUT_PROT], 1);    lv_cell(n_plate, i, 4, b, 0);
        fmt_num(b, sizeof b, it->v[NUT_FAT], 1);     lv_cell(n_plate, i, 5, b, 0);
        fmt_num(b, sizeof b, it->v[NUT_CARB], 1);    lv_cell(n_plate, i, 6, b, 0);
        fmt_num(b, sizeof b, it->v[NUT_FIBER], 1);   lv_cell(n_plate, i, 7, b, 0);
    }
    apply_sort(1);
    SendMessageW(n_plate, WM_SETREDRAW, TRUE, 0);
    InvalidateRect(n_plate, NULL, TRUE);

    double t[NUT_NV], pct[3];
    nut_plate_total(t);
    char line[512], k[32], p[32], fa[32], c[32], fi[32];
    fmt_num(k, sizeof k, t[NUT_KCAL], 0);
    fmt_num(p, sizeof p, t[NUT_PROT], 1);
    fmt_num(fa, sizeof fa, t[NUT_FAT], 1);
    fmt_num(c, sizeof c, t[NUT_CARB], 1);
    fmt_num(fi, sizeof fi, t[NUT_FIBER], 1);
    int n = snprintf(line, sizeof line, T("Total: %s kcal · Proteína %s g · Grasa %s g · Carbohidratos %s g · Fibra %s g"),
                     k, p, fa, c, fi);
    if (nut_energy_split(t, pct) && n > 0 && (size_t)n < sizeof line)
        n += snprintf(line + n, sizeof line - (size_t)n, T("\nCalorías de: proteína %.0f %% · grasa %.0f %% · carbohidratos %.0f %%"),
                      pct[0], pct[1], pct[2]);
    double goal_kcal, goal_prot;   /* meta diaria de la ventana Calorías y proteína */
    if (en_get_targets(&goal_kcal, &goal_prot) && n > 0 && (size_t)n < sizeof line)
        snprintf(line + n, sizeof line - (size_t)n, T("\nEste plato cubre el %.0f %% de su meta de %.0f kcal y el %.0f %% de sus %.0f g de proteína."),
                 100 * t[NUT_KCAL] / goal_kcal, goal_kcal, goal_prot > 0 ? 100 * t[NUT_PROT] / goal_prot : 0, goal_prot);
    set_text_u8(n_total, nut_plate_count() ? line : T("El plato está vacío: elija un alimento y pulse Agregar al plato."));
    EnableWindow(n_remove, nut_plate_count() > 0);
    EnableWindow(n_clear, nut_plate_count() > 0);
    EnableWindow(n_insert, nut_plate_count() > 0);
    if (n_chart) InvalidateRect(n_chart, NULL, FALSE);
    micro_update(cur_food, cur_grams);
}

/* agrega la porción calculada al plato */
static void add_to_plate(void)
{
    int m = (int)SendMessageW(n_unit, CB_GETCURSEL, 0, 0);
    if (cur_food < 0 || cur_grams <= 0 || m < 0 || m >= nmeasures) return;
    char *txt = window_text_u8(n_qty);
    double qty = 0;
    if (txt) nut_parse_qty(txt, &qty);
    free(txt);
    nut_plate_add(cur_food, qty, measures[m].label, cur_grams);
    fill_plate();
    LVFINDINFOW fi = { 0 };
    fi.flags = LVFI_PARAM;
    fi.lParam = nut_plate_count() - 1;
    int row = (int)SendMessageW(n_plate, LVM_FINDITEMW, (WPARAM)-1, (LPARAM)&fi);
    if (row >= 0) ListView_EnsureVisible(n_plate, row, FALSE);
}

/* inserta en la calculadora el total de calorías del plato */
static void insert_total(void)
{
    double t[NUT_NV];
    nut_plate_total(t);
    wchar_t w[64];
    _snwprintf(w, 64, L"%.10g", t[NUT_KCAL]);
    w[63] = 0;
    SetForegroundWindow(g.main);
    app_insert(w);
}

/* Editar alimentos: abre la tabla foods en la ventana Tablas */
static void open_table(void)
{
    tables_show_named("foods");
}

/* lee las tablas y llena todo; en caso de error lo muestra en el resultado */
static void load_all(void)
{
    char err[512] = "";
    loaded = nut_load(g.calc, err, sizeof err);
    cur_food = -1;
    nmeasures = 0;
    fill_groups();
    fill_foods();
    on_food_selected();
    if (!loaded) set_text_u8(n_result, err);
    else recompute();
}

/* ---------- ventana ---------- */

/* coloca los controles */
static void layout(HWND hwnd)
{
    RECT rc;
    GetClientRect(hwnd, &rc);
    int W = rc.right, H = rc.bottom;
    int m = S(12), h = S(26), gap = S(8), bh = S(30);
    int y = m;

    /* búsqueda y grupo */
    int lw1 = S(60), lw2 = S(52), gw = S(190);
    int sw = W - 2 * m - lw1 - lw2 - gw - S(12);
    MoveWindow(n_lsearch, m, y, lw1, h, TRUE);
    MoveWindow(n_search, m + lw1, y, sw, h, TRUE);
    MoveWindow(n_lgroup, m + lw1 + sw + S(12), y, lw2, h, TRUE);
    MoveWindow(n_group, W - m - gw, y, gw, S(300), TRUE);
    y += h + gap;

    /* alto fijo de lo que va debajo de las listas; el resto se reparte entre las dos */
    int fixed = gap + (h + gap) + (S(44) + gap) + (bh + gap) + h + gap + (S(62) + gap) + bh + m;
    int lists = H - y - fixed;
    if (lists < S(160)) lists = S(160);
    int lh1 = lists * 55 / 100, lh2 = lists - lh1;
    MoveWindow(n_list, m, y, W - 2 * m, lh1, TRUE);
    y += lh1 + gap;

    /* cantidad, medida y equivalente en gramos */
    int qw = S(80), uw = S(240);
    MoveWindow(n_lqty, m, y, S(72), h, TRUE);
    MoveWindow(n_qty, m + S(72), y, qw, h, TRUE);
    MoveWindow(n_unit, m + S(72) + qw + S(6), y, uw, S(400), TRUE);
    MoveWindow(n_grams, m + S(72) + qw + S(6) + uw + S(10), y, W - m - (m + S(72) + qw + uw + S(16)), h, TRUE);
    y += h + gap;
    MoveWindow(n_result, m, y, W - 2 * m, S(44), TRUE);
    y += S(44) + gap;
    MoveWindow(n_add, m, y, S(190), bh, TRUE);
    MoveWindow(n_micro, m + S(196), y, S(200), bh, TRUE);
    y += bh + gap;

    /* plato a la izquierda; a la derecha, el modelo y el gráfico del plato saludable */
    int pw = W * 42 / 100, pl = W - 2 * m - pw - gap;
    if (pw < S(300)) { pw = S(300); pl = W - 2 * m - pw - gap; }
    int px = m + pl + gap;
    MoveWindow(n_lplate, m, y, pl, h, TRUE);
    MoveWindow(n_lmodel, px, y, S(120), h, TRUE);
    MoveWindow(n_model, px + S(120), y, pw - S(120), S(200), TRUE);
    y += h + S(4);
    MoveWindow(n_plate, m, y, pl, lh2, TRUE);
    MoveWindow(n_chart, px, y, pw, lh2 + gap + S(62), TRUE);
    y += lh2 + gap;
    MoveWindow(n_total, m, y, pl, S(62), TRUE);
    y += S(62) + gap;
    int bx = m;
    HWND btns[3] = { n_remove, n_clear, n_insert };
    int bws[3] = { S(90), S(90), S(200) };
    for (int k = 0; k < 3; k++) { MoveWindow(btns[k], bx, y, bws[k], bh, TRUE); bx += bws[k] + S(6); }
    MoveWindow(n_edit, W - m - S(170), y, S(170), bh, TRUE);
    MoveWindow(n_energy, W - m - S(170) - S(6) - S(180), y, S(180), bh, TRUE);
    fit_first_column(n_list);
    fit_first_column(n_plate);
}

void nutrition_fonts_changed(void)
{
    if (!g.nutrition) return;
    set_font_tree(g.nutrition, g.font_ui);
    SendMessageW(n_qty, WM_SETFONT, (WPARAM)g.font_input, TRUE);
    layout(g.nutrition);
}

/* la ventana Calorías y proteína cambió la meta diaria: se actualiza el total */
void nutrition_targets_changed(void)
{
    if (g.nutrition && loaded) fill_plate();
}

void nutrition_relabel(void)
{
    if (!g.nutrition) return;
    SetWindowTextW(g.nutrition, TW("Calculadora nutricional — AmazingCalc"));
    SetWindowTextW(n_lsearch, TW("&Buscar:"));
    SetWindowTextW(n_lgroup, TW("&Grupo:"));
    SetWindowTextW(n_lqty, TW("&Cantidad:"));
    SetWindowTextW(n_add, TW("&Agregar al plato"));
    SetWindowTextW(n_micro, TW("Vitaminas y &minerales..."));
    SetWindowTextW(n_lplate, TW("Plato (suma de las porciones agregadas):"));
    SetWindowTextW(n_remove, TW("&Quitar"));
    SetWindowTextW(n_clear, TW("&Vaciar"));
    SetWindowTextW(n_insert, TW("&Insertar total de kcal"));
    SetWindowTextW(n_edit, TW("&Editar alimentos..."));
    SetWindowTextW(n_lmodel, TW("Plato saludable:"));
    SetWindowTextW(n_energy, TW("Calorías y p&roteína..."));
    fill_models();
    set_columns();
    fit_first_column(n_list);
    fit_first_column(n_plate);
    if (loaded) {
        fill_groups();
        fill_foods();
        fill_measures();
        fill_plate();
        recompute();
    }
}

/* procedimiento de la ventana nutricional (mensajes de Windows) */
static LRESULT CALLBACK nutrition_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_CREATE:
        g.nutrition = hwnd;
        n_lsearch = child(hwnd, L"STATIC", L"", SS_CENTERIMAGE, IDN_LSEARCH, 0);
        n_search  = child(hwnd, L"EDIT", L"", WS_TABSTOP | ES_AUTOHSCROLL, IDN_SEARCH, WS_EX_CLIENTEDGE);
        n_lgroup  = child(hwnd, L"STATIC", L"", SS_CENTERIMAGE, IDN_LGROUP, 0);
        n_group   = child(hwnd, L"COMBOBOX", NULL, WS_TABSTOP | WS_VSCROLL | CBS_DROPDOWNLIST, IDN_GROUP, 0);
        n_list    = make_list(hwnd, IDN_LIST);
        n_lqty    = child(hwnd, L"STATIC", L"", SS_CENTERIMAGE, IDN_LQTY, 0);
        n_qty     = child(hwnd, L"EDIT", L"100", WS_TABSTOP | ES_AUTOHSCROLL | ES_RIGHT, IDN_QTY, WS_EX_CLIENTEDGE);
        n_unit    = child(hwnd, L"COMBOBOX", NULL, WS_TABSTOP | WS_VSCROLL | CBS_DROPDOWNLIST, IDN_UNIT, 0);
        n_grams   = child(hwnd, L"STATIC", L"", SS_CENTERIMAGE | SS_NOPREFIX, IDN_GRAMS, 0);
        n_result  = child(hwnd, L"STATIC", L"", SS_NOPREFIX, IDN_RESULT, 0);
        n_add     = child(hwnd, L"BUTTON", L"", WS_TABSTOP | BS_DEFPUSHBUTTON, IDN_ADD, 0);
        n_micro   = child(hwnd, L"BUTTON", L"", WS_TABSTOP, IDN_MICRO, 0);
        n_lplate  = child(hwnd, L"STATIC", L"", SS_CENTERIMAGE, IDN_LPLATE, 0);
        n_plate   = make_list(hwnd, IDN_PLATE);
        n_total   = child(hwnd, L"STATIC", L"", SS_NOPREFIX, IDN_TOTAL, 0);
        n_remove  = child(hwnd, L"BUTTON", L"", WS_TABSTOP, IDN_REMOVE, 0);
        n_clear   = child(hwnd, L"BUTTON", L"", WS_TABSTOP, IDN_CLEAR, 0);
        n_insert  = child(hwnd, L"BUTTON", L"", WS_TABSTOP, IDN_INSERT, 0);
        n_edit    = child(hwnd, L"BUTTON", L"", WS_TABSTOP, IDN_EDIT, 0);
        n_energy  = child(hwnd, L"BUTTON", L"", WS_TABSTOP, IDN_ENERGY, 0);
        n_lmodel  = child(hwnd, L"STATIC", L"", SS_CENTERIMAGE, IDN_LMODEL, 0);
        n_model   = child(hwnd, L"COMBOBOX", NULL, WS_TABSTOP | WS_VSCROLL | CBS_DROPDOWNLIST, IDN_MODEL, 0);
        {
            static int reg;
            if (!reg) {
                WNDCLASSEXW wc = { sizeof wc };
                wc.lpfnWndProc = chart_proc;
                wc.hInstance = g.inst;
                wc.hCursor = LoadCursorW(NULL, (LPCWSTR)IDC_ARROW);
                wc.lpszClassName = L"AmazingCalcPlateChart";
                RegisterClassExW(&wc);
                reg = 1;
            }
        }
        n_chart   = child(hwnd, L"AmazingCalcPlateChart", L"", 0, IDN_CHART, 0);
        tr_tooltip(n_search, "Busca el alimento mientras escribe, sin tildes ni mayúsculas, en español o en inglés.");
        tr_tooltip(n_group, "Muestra sólo los alimentos de un grupo.");
        tr_tooltip(n_list, "Alimentos con sus valores por 100 g. Clic en un título ordena por esa columna.");
        tr_tooltip(n_qty, "Cantidad del alimento elegido.");
        tr_tooltip(n_unit, "Unidad de la cantidad: g, kg, oz, lb o una medida casera del alimento.");
        tr_tooltip(n_add, "Suma esta porción al plato.");
        tr_tooltip(n_micro, "Minerales y vitaminas de la porción y del plato, con el % del valor diario.");
        tr_tooltip(n_plate, "Porciones del plato.");
        tr_tooltip(n_remove, "Quita del plato la porción elegida.");
        tr_tooltip(n_clear, "Quita todas las porciones del plato.");
        tr_tooltip(n_insert, "Escribe las calorías totales del plato en la calculadora.");
        tr_tooltip(n_edit, "Abre la tabla de alimentos para agregar o corregir alimentos.");
        tr_tooltip(n_energy, "Calcula las calorías y la proteína diarias que necesita.");
        tr_tooltip(n_model, "Modelo del plato saludable con que se compara la comida.");
        tr_tooltip(n_chart, "Plato saludable: compara la comida con el método del plato y dice cuánto agregar o quitar.");
        nutrition_fonts_changed();
        set_columns();
        load_all();
        nutrition_relabel();
        return 0;
    case WM_SIZE:
        layout(hwnd);
        return 0;
    case WM_GETMINMAXINFO: {
        MINMAXINFO *mm = (MINMAXINFO *)lp;
        mm->ptMinTrackSize.x = S(760);
        mm->ptMinTrackSize.y = S(620);
        return 0;
    }
    case WM_NOTIFY: {
        NMHDR *nh = (NMHDR *)lp;
        if (nh->idFrom == IDN_LIST && nh->code == LVN_ITEMCHANGED) {
            NMLISTVIEW *nl = (NMLISTVIEW *)lp;
            if ((nl->uNewState & LVIS_SELECTED) && !(nl->uOldState & LVIS_SELECTED)) on_food_selected();
        } else if ((nh->idFrom == IDN_LIST || nh->idFrom == IDN_PLATE) && nh->code == LVN_COLUMNCLICK) {
            on_column_click(nh->idFrom == IDN_PLATE, ((NMLISTVIEW *)lp)->iSubItem);
        } else if (nh->idFrom == IDN_LIST && nh->code == NM_DBLCLK) {
            add_to_plate();   /* doble clic: agrega la cantidad escrita */
        } else if (nh->idFrom == IDN_PLATE && nh->code == LVN_KEYDOWN && ((NMLVKEYDOWN *)lp)->wVKey == VK_DELETE) {
            SendMessageW(hwnd, WM_COMMAND, IDN_REMOVE, 0);
        }
        return 0;
    }
    case WM_COMMAND:
        switch (LOWORD(wp)) {
        case IDN_SEARCH:
            if (HIWORD(wp) == EN_CHANGE) { fill_foods(); on_food_selected(); recompute(); }
            break;
        case IDN_GROUP:
            if (HIWORD(wp) == CBN_SELCHANGE) { fill_foods(); on_food_selected(); recompute(); }
            break;
        case IDN_QTY:
            if (HIWORD(wp) == EN_CHANGE) recompute();
            break;
        case IDN_UNIT:
            if (HIWORD(wp) == CBN_SELCHANGE) {
                /* al pasar a una medida casera, la cantidad típica es 1 */
                int sel = (int)SendMessageW(n_unit, CB_GETCURSEL, 0, 0);
                if (sel >= 4) SetWindowTextW(n_qty, L"1");
                else if (sel == 0) SetWindowTextW(n_qty, L"100");
                recompute();
            }
            break;
        case IDOK:   /* Enter: en la búsqueda pasa a la cantidad; en lo demás agrega al plato */
            if (GetFocus() == n_search) {
                SetFocus(n_qty);
                SendMessageW(n_qty, EM_SETSEL, 0, -1);
                break;
            }
            add_to_plate();
            break;
        case IDN_ADD:
            add_to_plate();
            break;
        case IDN_REMOVE: {
            /* la fila puede no coincidir con la porción si la lista está ordenada: se usa su dato */
            int row = lv_selected(n_plate), idx = nut_plate_count() - 1;   /* sin selección: la última */
            if (row >= 0) {
                LVITEMW it = { 0 };
                it.mask = LVIF_PARAM;
                it.iItem = row;
                SendMessageW(n_plate, LVM_GETITEMW, 0, (LPARAM)&it);
                idx = (int)it.lParam;
            }
            nut_plate_remove(idx);
            fill_plate();
            int n = ListView_GetItemCount(n_plate);
            if (n > 0) ListView_SetItemState(n_plate, row >= 0 && row < n ? row : n - 1, LVIS_SELECTED, LVIS_SELECTED);
            break;
        }
        case IDN_CLEAR:
            nut_plate_clear();
            fill_plate();
            break;
        case IDN_INSERT:
            insert_total();
            break;
        case IDN_EDIT:
            open_table();
            break;
        case IDN_MICRO:
            micro_show();
            break;
        case IDN_ENERGY:
            energy_show();
            break;
        case IDN_MODEL:
            if (HIWORD(wp) == CBN_SELCHANGE) {
                int sel = (int)SendMessageW(n_model, CB_GETCURSEL, 0, 0);
                if (sel >= 0 && sel < PLATE_NMODELS) plate_model = sel;
                InvalidateRect(n_chart, NULL, FALSE);
            }
            break;
        case IDCANCEL:   /* Esc */
            DestroyWindow(hwnd);
            break;
        }
        return 0;
    case WM_CTLCOLORSTATIC: case WM_CTLCOLOREDIT: case WM_CTLCOLORLISTBOX: case WM_CTLCOLORBTN: {
        LRESULT br = theme_ctlcolor(msg, wp, lp);
        if ((HWND)lp == n_result || (HWND)lp == n_grams) SetTextColor((HDC)wp, TC(g.th->accent));
        return br;
    }
    case WM_ACTIVATE:
        /* la tabla pudo editarse en otro programa: si no se pudo leer, se vuelve a intentar */
        if (LOWORD(wp) != WA_INACTIVE && n_list && !loaded) load_all();
        return 0;
    case WM_DPICHANGED: {
        RECT *r = (RECT *)lp;
        SetWindowPos(hwnd, NULL, r->left, r->top, r->right - r->left, r->bottom - r->top, SWP_NOZORDER | SWP_NOACTIVATE);
        return 0;
    }
    case WM_DESTROY:
        g.nutrition = NULL;
        n_list = NULL;
        n_chart = NULL;
        nut_free();   /* el plato se conserva hasta cerrar la calculadora */
        loaded = 0;
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

void nutrition_show(void)
{
    if (g.nutrition) {
        if (IsIconic(g.nutrition)) ShowWindow(g.nutrition, SW_RESTORE);
        SetForegroundWindow(g.nutrition);
        return;
    }
    static int registered;
    if (!registered) {
        WNDCLASSEXW wc = { sizeof wc };
        wc.lpfnWndProc = nutrition_proc;
        wc.hInstance = g.inst;
        wc.hCursor = LoadCursorW(NULL, (LPCWSTR)IDC_ARROW);
        wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
        wc.lpszClassName = L"AmazingCalcNutrition";
        wc.hIcon = LoadIconW(g.inst, MAKEINTRESOURCEW(1));
        RegisterClassExW(&wc);
        registered = 1;
    }
    HWND h = CreateWindowExW(0, L"AmazingCalcNutrition", TW("Calculadora nutricional — AmazingCalc"),
                             WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT, S(940), S(760),
                             g.main, NULL, g.inst, NULL);
    if (!h) return;
    theme_apply(h);
    ShowWindow(h, SW_SHOWNORMAL);
    SetFocus(n_search);
}

/* las tablas de alimentos cambiaron (se editaron en el visor de tablas): se vuelven a leer */
void nutrition_data_changed(void)
{
    if (g.nutrition && n_list) load_all();
}