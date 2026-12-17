/* energia.c — ventana "Calorías y proteína" (Win32).
 *
 * A la izquierda se escriben los datos (sexo, edad, estatura, peso, % de grasa opcional,
 * actividad y fórmula) y el tipo de actividad para la proteína; a la derecha se ven la tasa
 * metabólica basal, el gasto diario, una lista de objetivos (mantener, bajar o subir de peso)
 * y, para el objetivo elegido en la lista, la proteína y el reparto de las calorías.
 *
 * Las fórmulas están en ../common/energia.c; aquí sólo está la ventana. */
#include "gui.h"
#include "energia.h"
#include "nutricion.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

enum {
    IDE_LSEX = 100, IDE_SEX, IDE_LAGE, IDE_AGE, IDE_UAGE, IDE_LHEIGHT, IDE_HEIGHT, IDE_UHEIGHT,
    IDE_LWEIGHT, IDE_WEIGHT, IDE_UWEIGHT, IDE_LFAT, IDE_FAT, IDE_UFAT, IDE_LACT, IDE_ACT, IDE_ACTDESC,
    IDE_LFORMULA, IDE_FORMULA, IDE_LPROT, IDE_PROT, IDE_VEG, IDE_LMEALS, IDE_MEALS,
    IDE_HEAD, IDE_LIST, IDE_SUMMARY, IDE_NOTES, IDE_INSKCAL, IDE_INSPROT, IDE_NUTRI,
    IDE_SDATA, IDE_SPROT
};

/* controles: etiquetas (l...), campos y unidades (u...) */
static HWND e_lsex, e_sex, e_lage, e_age, e_uage, e_lheight, e_height, e_uheight;
static HWND e_lweight, e_weight, e_uweight, e_lfat, e_fat, e_ufat, e_lact, e_act, e_actdesc;
static HWND e_lformula, e_formula, e_lprot, e_prot, e_veg, e_lmeals, e_meals;
static HWND e_head, e_list, e_summary, e_notes, e_inskcal, e_insprot, e_nutri, e_sdata, e_sprot;

/* valores que se conservan al cerrar y volver a abrir la ventana */
static int  s_male = 0, s_act = 1, s_formula = EN_MIFFLIN, s_prot = 0, s_veg = 0, s_goal = 0;
static wchar_t s_age[16] = L"30", s_height[16] = L"165", s_weight[16] = L"65", s_fat[16] = L"", s_meals[16] = L"4";
static int  building;        /* 1 mientras se crean o llenan los controles */
static int  valid;           /* 1 si los datos actuales son válidos */
static double cur_kcal, cur_prot;   /* lo que insertan los botones */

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

/* número de un cuadro de texto; -1 si está vacío o no es válido */
static double num_of(HWND h)
{
    char *s = window_text_u8(h);
    double v;
    int ok = s && nut_parse_qty(s, &v);
    free(s);
    return ok ? v : -1;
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
        it.mask = LVIF_TEXT | LVIF_PARAM;
        it.lParam = row;
        SendMessageW(lv, LVM_INSERTITEMW, 0, (LPARAM)&it);
    } else {
        SendMessageW(lv, LVM_SETITEMTEXTW, (WPARAM)row, (LPARAM)&it);
    }
    free(w);
}

static void combo_fill(HWND cb, const char *(*name)(int), int n, int sel)
{
    SendMessageW(cb, CB_RESETCONTENT, 0, 0);
    for (int i = 0; i < n; i++) SendMessageW(cb, CB_ADDSTRING, 0, (LPARAM)TW(name(i)));
    SendMessageW(cb, CB_SETCURSEL, (WPARAM)sel, 0);
}

static const char *sex_name(int i) { return i ? "Hombre" : "Mujer"; }

/* ---------- cálculo ---------- */

/* lee los datos de los controles */
static void read_person(EnPerson *p)
{
    p->male = s_male;
    p->age = num_of(e_age);
    p->height = num_of(e_height);
    p->weight = num_of(e_weight);
    p->fat_pct = num_of(e_fat);
    p->activity = s_act;
    p->formula = s_formula;
}

/* recalcula todo y lo muestra */
static void recompute(void)
{
    if (building || !e_list) return;
    EnPerson p;
    read_person(&p);
    set_text_u8(e_actdesc, T(en_activity_desc(s_act)));
    char err[256], line[1024];
    valid = en_valid(&p, err, sizeof err);
    SendMessageW(e_list, WM_SETREDRAW, FALSE, 0);
    ListView_DeleteAllItems(e_list);
    EnableWindow(e_inskcal, valid);
    EnableWindow(e_insprot, valid);
    if (!valid) {
        set_text_u8(e_head, err);
        set_text_u8(e_summary, "");
        en_set_targets(0, 0);
        SendMessageW(e_list, WM_SETREDRAW, TRUE, 0);
        return;
    }
    double bmr = en_bmr(&p), tdee = en_tdee(&p), bmi = en_bmi(&p), minimum = en_min_kcal(&p);
    snprintf(line, sizeof line, T("Metabolismo basal: %.0f kcal/día · Gasto diario: %.0f kcal/día (× %.4g)\nÍndice de masa corporal: %.1f kg/m²"),
             bmr, tdee, en_activity_factor(s_act), bmi);
    set_text_u8(e_head, line);

    for (int k = 0; k < EN_NGOALS; k++) {
        double kc = en_goal_kcal(&p, k), rate = en_goal_rate(&p, k);
        char b[96];
        lv_cell(e_list, k, 0, T(en_goal_name(k)));
        snprintf(b, sizeof b, "%.0f", kc);                    lv_cell(e_list, k, 1, b);
        snprintf(b, sizeof b, "%+.0f", kc - tdee);            lv_cell(e_list, k, 2, k ? b : "0");
        snprintf(b, sizeof b, "%+.2f kg", rate);              lv_cell(e_list, k, 3, k ? b : "0");
        const char *note = "";
        if (kc < minimum) note = T("bajo el mínimo");
        else if (rate < 0 && -rate > p.weight * 0.01) note = T("más del 1 % del peso");
        lv_cell(e_list, k, 4, note);
    }
    ListView_SetItemState(e_list, s_goal, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
    SendMessageW(e_list, WM_SETREDRAW, TRUE, 0);
    InvalidateRect(e_list, NULL, TRUE);

    /* el objetivo elegido: proteína y reparto */
    double meals = num_of(e_meals);
    if (meals < 1 || meals > 10) meals = 4;
    EnProtein pr;
    en_protein(&p, s_prot, s_veg, (int)meals, &pr);
    double kc = en_goal_kcal(&p, s_goal), fat, carb, pct[3];
    if (kc < minimum) kc = minimum;   /* no se recomienda menos */
    en_macros(kc, pr.mid, &fat, &carb, pct);
    int n = snprintf(line, sizeof line, T("Para «%s»: %.0f kcal al día"), T(en_goal_name(s_goal)), kc);
    if (en_goal_kcal(&p, s_goal) < minimum && n > 0 && (size_t)n < sizeof line)
        n += snprintf(line + n, sizeof line - (size_t)n, T(" (se usa el mínimo de %.0f kcal)"), minimum);
    if (n > 0 && (size_t)n < sizeof line)
        n += snprintf(line + n, sizeof line - (size_t)n,
                      T("\nProteína: %.0f a %.0f g al día (%.1f a %.1f g/kg), unos %.0f g en cada una de %.0f comidas"),
                      pr.lo, pr.hi, pr.gkg_lo, pr.gkg_hi, pr.per_meal, meals);
    if (pr.adjusted && n > 0 && (size_t)n < sizeof line)
        n += snprintf(line + n, sizeof line - (size_t)n, T("\n(con IMC de 30 o más se calcula con el peso de referencia: %.0f kg)"), pr.weight_used);
    if (n > 0 && (size_t)n < sizeof line)
        snprintf(line + n, sizeof line - (size_t)n,
                 T("\nReparto: proteína %.0f g (%.0f %%) · grasa %.0f g (%.0f %%) · carbohidratos %.0f g (%.0f %%)"),
                 pr.mid, pct[0], fat, pct[1], carb, pct[2]);
    set_text_u8(e_summary, line);
    cur_kcal = kc;
    cur_prot = pr.mid;
    en_set_targets(kc, pr.mid);
    nutrition_targets_changed();
}

/* guarda los textos para la próxima vez que se abra la ventana */
static void save_fields(void)
{
    GetWindowTextW(e_age, s_age, 16);
    GetWindowTextW(e_height, s_height, 16);
    GetWindowTextW(e_weight, s_weight, 16);
    GetWindowTextW(e_fat, s_fat, 16);
    GetWindowTextW(e_meals, s_meals, 16);
}

static void insert_number(double v)
{
    wchar_t w[64];
    _snwprintf(w, 64, L"%.0f", v);
    w[63] = 0;
    SetForegroundWindow(g.main);
    app_insert(w);
}

/* ---------- ventana ---------- */

static void set_columns(void)
{
    lv_column(e_list, 0, "Objetivo", S(230), 0);
    lv_column(e_list, 1, "kcal/día", S(65), 1);
    lv_column(e_list, 2, "Diferencia", S(75), 1);
    lv_column(e_list, 3, "Cambio por semana", S(120), 1);
    lv_column(e_list, 4, "Nota", S(150), 0);
}

static void layout(HWND hwnd)
{
    RECT rc;
    GetClientRect(hwnd, &rc);
    int W = rc.right, H = rc.bottom;
    int m = S(12), h = S(26), gap = S(8), lw = S(110), fw = S(200), uw = S(80);
    int x = m, y = m;
    MoveWindow(e_sdata, x, y, lw + fw + uw, h, TRUE);
    y += h + S(2);
    struct { HWND l, f, u; } rows[] = {
        { e_lsex, e_sex, NULL }, { e_lage, e_age, e_uage }, { e_lheight, e_height, e_uheight },
        { e_lweight, e_weight, e_uweight }, { e_lfat, e_fat, e_ufat }, { e_lact, e_act, NULL },
    };
    for (size_t i = 0; i < sizeof rows / sizeof rows[0]; i++) {
        MoveWindow(rows[i].l, x, y, lw, h, TRUE);
        int narrow = rows[i].u != NULL;
        MoveWindow(rows[i].f, x + lw, y, narrow ? S(90) : fw, narrow ? h : S(300), TRUE);
        if (rows[i].u) MoveWindow(rows[i].u, x + lw + S(96), y, fw + uw - S(96), h, TRUE);
        y += h + gap;
    }
    MoveWindow(e_actdesc, x + lw, y - gap, fw + uw, S(36), TRUE);
    y += S(36);
    MoveWindow(e_lformula, x, y, lw, h, TRUE);
    MoveWindow(e_formula, x + lw, y, fw, S(300), TRUE);
    y += h + S(18);
    MoveWindow(e_sprot, x, y, lw + fw + uw, h, TRUE);
    y += h + S(2);
    MoveWindow(e_lprot, x, y, lw, h, TRUE);
    MoveWindow(e_prot, x + lw, y, fw, S(300), TRUE);
    y += h + gap;
    MoveWindow(e_lmeals, x, y, lw, h, TRUE);
    MoveWindow(e_meals, x + lw, y, S(90), h, TRUE);
    y += h + gap;
    MoveWindow(e_veg, x + lw, y, fw + uw, h, TRUE);

    /* derecha: resultados */
    int rx = m + lw + fw + uw + S(18), rw = W - rx - m;
    if (rw < S(300)) rw = S(300);
    y = m;
    MoveWindow(e_head, rx, y, rw, S(46), TRUE);
    y += S(46) + gap;
    /* la lista tiene el alto justo de sus filas; abajo, la nota y los botones */
    int bh = S(30), notes_h = S(64);
    RECT ir = { 0 };
    int rowh = ListView_GetItemRect(e_list, 0, &ir, LVIR_BOUNDS) ? ir.bottom - ir.top : S(19);
    HWND hd = ListView_GetHeader(e_list);
    RECT hr = { 0 };
    if (hd) GetWindowRect(hd, &hr);
    int lh = (hr.bottom - hr.top) + rowh * EN_NGOALS + S(8);
    MoveWindow(e_list, rx, y, rw, lh, TRUE);
    y += lh + gap;
    int ny = H - m - bh - gap - notes_h;
    MoveWindow(e_summary, rx, y, rw, ny - gap - y, TRUE);
    MoveWindow(e_notes, rx, ny, rw, notes_h, TRUE);
    y = ny + notes_h + gap;
    MoveWindow(e_inskcal, rx, y, S(150), bh, TRUE);
    MoveWindow(e_insprot, rx + S(156), y, S(170), bh, TRUE);
    MoveWindow(e_nutri, W - m - S(190), y, S(190), bh, TRUE);
    /* la columna Objetivo ocupa lo que dejan las demás */
    RECT lc;
    GetClientRect(e_list, &lc);
    int rest = 0;
    for (int j = 1; j < 5; j++) rest += ListView_GetColumnWidth(e_list, j);
    int ow = lc.right - rest;
    ListView_SetColumnWidth(e_list, 0, ow > S(150) ? ow : S(150));
}

void energy_fonts_changed(void)
{
    if (!g.energy) return;
    set_font_tree(g.energy, g.font_ui);
    SendMessageW(e_head, WM_SETFONT, (WPARAM)g.font_button, TRUE);
    SendMessageW(e_sdata, WM_SETFONT, (WPARAM)g.font_button, TRUE);
    SendMessageW(e_sprot, WM_SETFONT, (WPARAM)g.font_button, TRUE);
    layout(g.energy);
}

void energy_relabel(void)
{
    if (!g.energy) return;
    building = 1;
    SetWindowTextW(g.energy, TW("Calorías y proteína — AmazingCalc"));
    SetWindowTextW(e_sdata, TW("Sus datos"));
    SetWindowTextW(e_sprot, TW("Proteína"));
    SetWindowTextW(e_lsex, TW("&Sexo:"));
    SetWindowTextW(e_lage, TW("&Edad:"));
    SetWindowTextW(e_uage, TW("años"));
    SetWindowTextW(e_lheight, TW("Es&tatura:"));
    SetWindowTextW(e_uheight, L"cm");
    SetWindowTextW(e_lweight, TW("&Peso:"));
    SetWindowTextW(e_uweight, L"kg");
    SetWindowTextW(e_lfat, TW("&Grasa:"));
    SetWindowTextW(e_ufat, TW("% (opcional)"));
    SetWindowTextW(e_lact, TW("&Actividad:"));
    SetWindowTextW(e_lformula, TW("&Fórmula:"));
    SetWindowTextW(e_lprot, TW("&Ejercicio:"));
    SetWindowTextW(e_lmeals, TW("&Comidas al día:"));
    SetWindowTextW(e_veg, TW("Dieta &vegetariana (10 % más)"));
    SetWindowTextW(e_inskcal, TW("Insertar &kcal"));
    SetWindowTextW(e_insprot, TW("Insertar p&roteína (g)"));
    SetWindowTextW(e_nutri, TW("Calculadora &nutricional..."));
    set_text_u8(e_notes, T("Son estimaciones para adultos sanos: el gasto real puede diferir un 10 % o más. Revise su peso de 2 a 4 semanas y ajuste. No sustituye la indicación de un médico o nutricionista (embarazo, lactancia, diabetes, enfermedad renal...)."));
    combo_fill(e_sex, sex_name, 2, s_male);
    combo_fill(e_act, en_activity_name, EN_NACTIVITY, s_act);
    combo_fill(e_formula, en_formula_name, EN_NFORMULAS, s_formula);
    combo_fill(e_prot, en_protein_name, EN_NPROTEIN, s_prot);
    set_columns();
    building = 0;
    recompute();
    layout(g.energy);   /* después de llenar la lista: su alto depende de las filas */
}

static LRESULT CALLBACK energy_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_CREATE: {
        g.energy = hwnd;
        building = 1;
        const DWORD ST = SS_CENTERIMAGE, ED = WS_TABSTOP | ES_AUTOHSCROLL | ES_RIGHT, CB = WS_TABSTOP | WS_VSCROLL | CBS_DROPDOWNLIST;
        e_sdata   = child(hwnd, L"STATIC", L"", ST, IDE_SDATA, 0);
        e_lsex    = child(hwnd, L"STATIC", L"", ST, IDE_LSEX, 0);
        e_sex     = child(hwnd, L"COMBOBOX", NULL, CB, IDE_SEX, 0);
        e_lage    = child(hwnd, L"STATIC", L"", ST, IDE_LAGE, 0);
        e_age     = child(hwnd, L"EDIT", s_age, ED, IDE_AGE, WS_EX_CLIENTEDGE);
        e_uage    = child(hwnd, L"STATIC", L"", ST, IDE_UAGE, 0);
        e_lheight = child(hwnd, L"STATIC", L"", ST, IDE_LHEIGHT, 0);
        e_height  = child(hwnd, L"EDIT", s_height, ED, IDE_HEIGHT, WS_EX_CLIENTEDGE);
        e_uheight = child(hwnd, L"STATIC", L"", ST, IDE_UHEIGHT, 0);
        e_lweight = child(hwnd, L"STATIC", L"", ST, IDE_LWEIGHT, 0);
        e_weight  = child(hwnd, L"EDIT", s_weight, ED, IDE_WEIGHT, WS_EX_CLIENTEDGE);
        e_uweight = child(hwnd, L"STATIC", L"", ST, IDE_UWEIGHT, 0);
        e_lfat    = child(hwnd, L"STATIC", L"", ST, IDE_LFAT, 0);
        e_fat     = child(hwnd, L"EDIT", s_fat, ED, IDE_FAT, WS_EX_CLIENTEDGE);
        e_ufat    = child(hwnd, L"STATIC", L"", ST, IDE_UFAT, 0);
        e_lact    = child(hwnd, L"STATIC", L"", ST, IDE_LACT, 0);
        e_act     = child(hwnd, L"COMBOBOX", NULL, CB, IDE_ACT, 0);
        e_actdesc = child(hwnd, L"STATIC", L"", SS_NOPREFIX, IDE_ACTDESC, 0);
        e_lformula= child(hwnd, L"STATIC", L"", ST, IDE_LFORMULA, 0);
        e_formula = child(hwnd, L"COMBOBOX", NULL, CB, IDE_FORMULA, 0);
        e_sprot   = child(hwnd, L"STATIC", L"", ST, IDE_SPROT, 0);
        e_lprot   = child(hwnd, L"STATIC", L"", ST, IDE_LPROT, 0);
        e_prot    = child(hwnd, L"COMBOBOX", NULL, CB, IDE_PROT, 0);
        e_lmeals  = child(hwnd, L"STATIC", L"", ST, IDE_LMEALS, 0);
        e_meals   = child(hwnd, L"EDIT", s_meals, ED, IDE_MEALS, WS_EX_CLIENTEDGE);
        e_veg     = child(hwnd, L"BUTTON", L"", WS_TABSTOP | BS_AUTOCHECKBOX, IDE_VEG, 0);
        e_head    = child(hwnd, L"STATIC", L"", SS_NOPREFIX, IDE_HEAD, 0);
        e_list    = CreateWindowExW(WS_EX_CLIENTEDGE, WC_LISTVIEWW, NULL,
                        WS_CHILD | WS_VISIBLE | WS_TABSTOP | LVS_REPORT | LVS_SHOWSELALWAYS | LVS_SINGLESEL | LVS_NOSORTHEADER,
                        0, 0, 0, 0, hwnd, (HMENU)(INT_PTR)IDE_LIST, g.inst, NULL);
        ListView_SetExtendedListViewStyle(e_list, LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES | LVS_EX_DOUBLEBUFFER | LVS_EX_LABELTIP);
        e_summary = child(hwnd, L"STATIC", L"", SS_NOPREFIX, IDE_SUMMARY, 0);
        e_notes   = child(hwnd, L"STATIC", L"", SS_NOPREFIX, IDE_NOTES, 0);
        e_inskcal = child(hwnd, L"BUTTON", L"", WS_TABSTOP, IDE_INSKCAL, 0);
        e_insprot = child(hwnd, L"BUTTON", L"", WS_TABSTOP, IDE_INSPROT, 0);
        e_nutri   = child(hwnd, L"BUTTON", L"", WS_TABSTOP, IDE_NUTRI, 0);
        tr_tooltip(e_sex, "Las fórmulas del metabolismo son distintas para hombres y mujeres.");
        tr_tooltip(e_age, "Edad en años.");
        tr_tooltip(e_height, "Estatura en centímetros.");
        tr_tooltip(e_weight, "Peso en kilogramos.");
        tr_tooltip(e_fat, "Porcentaje de grasa corporal (opcional; lo usa la fórmula de Katch-McArdle).");
        tr_tooltip(e_act, "Actividad física habitual: multiplica el metabolismo basal.");
        tr_tooltip(e_formula, "Fórmula del metabolismo basal: Mifflin-St Jeor, Harris-Benedict o Katch-McArdle.");
        tr_tooltip(e_prot, "Ejercicio que hace: define los gramos de proteína por kilo.");
        tr_tooltip(e_meals, "Comidas al día, para repartir la proteína.");
        tr_tooltip(e_veg, "Suma un 10 % de proteína, porque la vegetal se aprovecha algo menos.");
        tr_tooltip(e_list, "Calorías para mantener, bajar o subir de peso. Elija el objetivo.");
        tr_tooltip(e_inskcal, "Escribe en la calculadora las calorías del objetivo elegido en la lista.");
        tr_tooltip(e_insprot, "Escribe en la calculadora los gramos de proteína diarios (el valor medio del rango).");
        tr_tooltip(e_nutri, "Abre la calculadora nutricional, que muestra qué parte de la meta cubre el plato.");
        SendMessageW(e_veg, BM_SETCHECK, s_veg ? BST_CHECKED : BST_UNCHECKED, 0);
        building = 0;
        energy_fonts_changed();
        energy_relabel();
        return 0;
    }
    case WM_SIZE:
        layout(hwnd);
        return 0;
    case WM_GETMINMAXINFO: {
        MINMAXINFO *mm = (MINMAXINFO *)lp;
        mm->ptMinTrackSize.x = S(940);
        mm->ptMinTrackSize.y = S(560);
        return 0;
    }
    case WM_NOTIFY: {
        NMHDR *nh = (NMHDR *)lp;
        if (nh->idFrom == IDE_LIST && nh->code == LVN_ITEMCHANGED && !building) {
            NMLISTVIEW *nl = (NMLISTVIEW *)lp;
            if ((nl->uNewState & LVIS_SELECTED) && !(nl->uOldState & LVIS_SELECTED) && nl->iItem != s_goal) {
                s_goal = nl->iItem;   /* se recalcula después: recompute vuelve a llenar la lista */
                PostMessageW(hwnd, WM_APP, 0, 0);
            }
        }
        return 0;
    }
    case WM_APP:
        recompute();
        return 0;
    case WM_COMMAND: {
        int id = LOWORD(wp), code = HIWORD(wp);
        if (building) return 0;
        switch (id) {
        case IDE_AGE: case IDE_HEIGHT: case IDE_WEIGHT: case IDE_FAT: case IDE_MEALS:
            if (code == EN_CHANGE) recompute();
            break;
        case IDE_SEX: case IDE_ACT: case IDE_FORMULA: case IDE_PROT:
            if (code == CBN_SELCHANGE) {
                int sel = (int)SendMessageW((HWND)lp, CB_GETCURSEL, 0, 0);
                if (sel < 0) break;
                if (id == IDE_SEX) s_male = sel;
                else if (id == IDE_ACT) s_act = sel;
                else if (id == IDE_FORMULA) s_formula = sel;
                else s_prot = sel;
                recompute();
            }
            break;
        case IDE_VEG:
            s_veg = SendMessageW(e_veg, BM_GETCHECK, 0, 0) == BST_CHECKED;
            recompute();
            break;
        case IDE_INSKCAL: if (valid) insert_number(cur_kcal); break;
        case IDE_INSPROT: if (valid) insert_number(cur_prot); break;
        case IDE_NUTRI: nutrition_show(); break;
        case IDCANCEL: DestroyWindow(hwnd); break;
        }
        return 0;
    }
    case WM_CTLCOLORSTATIC: case WM_CTLCOLOREDIT: case WM_CTLCOLORLISTBOX: case WM_CTLCOLORBTN: {
        LRESULT br = theme_ctlcolor(msg, wp, lp);
        HWND c = (HWND)lp;
        if (c == e_head || c == e_summary || c == e_sdata || c == e_sprot) SetTextColor((HDC)wp, TC(g.th->accent));
        else if (c == e_notes || c == e_actdesc) SetTextColor((HDC)wp, TC(g.th->dim));
        return br;
    }
    case WM_DPICHANGED: {
        RECT *r = (RECT *)lp;
        SetWindowPos(hwnd, NULL, r->left, r->top, r->right - r->left, r->bottom - r->top, SWP_NOZORDER | SWP_NOACTIVATE);
        return 0;
    }
    case WM_DESTROY:
        save_fields();
        g.energy = NULL;
        e_list = NULL;
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

void energy_show(void)
{
    if (g.energy) {
        if (IsIconic(g.energy)) ShowWindow(g.energy, SW_RESTORE);
        SetForegroundWindow(g.energy);
        return;
    }
    static int registered;
    if (!registered) {
        WNDCLASSEXW wc = { sizeof wc };
        wc.lpfnWndProc = energy_proc;
        wc.hInstance = g.inst;
        wc.hCursor = LoadCursorW(NULL, (LPCWSTR)IDC_ARROW);
        wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
        wc.lpszClassName = L"AmazingCalcEnergy";
        wc.hIcon = LoadIconW(g.inst, MAKEINTRESOURCEW(1));
        RegisterClassExW(&wc);
        registered = 1;
    }
    HWND h = CreateWindowExW(0, L"AmazingCalcEnergy", TW("Calorías y proteína — AmazingCalc"),
                             WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT, S(1120), S(640),
                             g.main, NULL, g.inst, NULL);
    if (!h) return;
    theme_apply(h);
    ShowWindow(h, SW_SHOWNORMAL);
    SetFocus(e_age);
}
