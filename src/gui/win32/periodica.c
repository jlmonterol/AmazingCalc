/* periodica.c — ventana Herramientas > Tabla periódica (Win32): los 118 elementos dibujados en su lugar,
 * con el color de su categoría (y el símbolo de radiactividad en los que no tienen isótopos
 * estables). Un clic abre la ficha con todos los datos del elemento (detalle.c); doble clic (o Enter, o el botón) inserta su masa en la
 * calculadora. Las flechas recorren los elementos (y la ficha, si está abierta, los sigue).
 * Los datos y la disposición son comunes con GTK: ../common/periodica.c */
#include "gui.h"
#include "periodica.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

enum { IDP_MASS = 100, IDP_FORMULA };

static PtElement els[PT_MAX];
static int nels;
static int sel = -1, hover = -1;   /* índices en els */
static char load_error[300];
static HWND p_mass, p_formula;
static HFONT f_sym, f_small, f_big;   /* fuentes propias, según el tamaño de las celdas */
static int f_cell;                    /* tamaño de celda para el que se crearon */

/* geometría: celdas, márgenes para los números de grupo y período y la fila de botones abajo */
typedef struct { int x0, y0, cell, gap, info_y; } Geo;

static Geo geometry(HWND hwnd)
{
    RECT rc;
    GetClientRect(hwnd, &rc);
    Geo g2;
    int m = S(10), lab = S(18), info = S(50);
    int w = rc.right - 2 * m - lab, h = rc.bottom - 2 * m - lab - info;
    g2.gap = S(2);
    int cw = w / PT_COLS, ch = (int)(h / (PT_ROWS - 0.5));   /* la fila de separación es media */
    g2.cell = cw < ch ? cw : ch;
    if (g2.cell < S(18)) g2.cell = S(18);
    g2.x0 = m + lab + (w - g2.cell * PT_COLS) / 2;
    g2.y0 = m + lab;
    g2.info_y = g2.y0 + (int)(g2.cell * (PT_ROWS - 0.5)) + S(8);
    return g2;
}

static RECT cell_rect(const Geo *gm, int row, int col)
{
    int y = gm->y0 + row * gm->cell - (row >= 8 ? gm->cell / 2 : 0);   /* la fila 7 vacía, a medias */
    RECT r = { gm->x0 + col * gm->cell, y, gm->x0 + (col + 1) * gm->cell - gm->gap, y + gm->cell - gm->gap };
    return r;
}

static void make_fonts(int cell)
{
    if (f_sym && cell == f_cell) return;
    if (f_sym) { DeleteObject(f_sym); DeleteObject(f_small); DeleteObject(f_big); }
    f_cell = cell;
    f_sym = CreateFontW(-(cell * 38 / 100), 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    f_small = CreateFontW(-(cell * 21 / 100 > S(8) ? cell * 21 / 100 : S(8)), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    f_big = CreateFontW(-S(22), 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
}

static void draw_u8(HDC dc, const char *s, RECT *r, UINT flags)
{
    wchar_t *w = u8_to_w(s);
    if (w) { DrawTextW(dc, w, -1, r, flags | DT_NOPREFIX); free(w); }
}

/* elemento bajo el punto (x, y), o -1 */
static int hit(HWND hwnd, int x, int y)
{
    Geo gm = geometry(hwnd);
    POINT pt = { x, y };
    for (int i = 0; i < nels; i++) {
        int r, c;
        if (!pt_place(&els[i], &r, &c)) continue;
        RECT rc = cell_rect(&gm, r, c);
        if (PtInRect(&rc, pt)) return i;
    }
    return -1;
}

static void paint(HWND hwnd, HDC dc)
{
    const Theme *t = g.th;
    RECT rc;
    GetClientRect(hwnd, &rc);
    FillRect(dc, &rc, theme_brush_back());
    SetBkMode(dc, TRANSPARENT);
    if (!nels) {
        SetTextColor(dc, TC(t->error));
        SelectObject(dc, g.font_ui);
        RECT r = { S(20), S(20), rc.right - S(20), rc.bottom - S(20) };
        draw_u8(dc, load_error, &r, DT_WORDBREAK);
        return;
    }
    Geo gm = geometry(hwnd);
    make_fonts(gm.cell);

    /* números de grupo (arriba) y de período (izquierda) */
    SelectObject(dc, f_small);
    SetTextColor(dc, TC(t->dim));
    for (int c = 0; c < PT_COLS; c++) {
        wchar_t n[4];
        _snwprintf(n, 4, L"%d", c + 1);
        RECT r = { gm.x0 + c * gm.cell, gm.y0 - S(18), gm.x0 + (c + 1) * gm.cell - gm.gap, gm.y0 - S(2) };
        DrawTextW(dc, n, -1, &r, DT_CENTER | DT_BOTTOM | DT_SINGLELINE);
    }
    for (int p = 0; p < 7; p++) {
        wchar_t n[4];
        _snwprintf(n, 4, L"%d", p + 1);
        RECT r = { gm.x0 - S(20), gm.y0 + p * gm.cell, gm.x0 - S(4), gm.y0 + (p + 1) * gm.cell - gm.gap };
        DrawTextW(dc, n, -1, &r, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
    }

    /* leyenda de colores, centrada en el hueco de arriba (grupos 3 a 12, períodos 1 a 3): dos
     * columnas de seis categorías y, debajo de la segunda, el símbolo de radiactividad */
    {
        int ax = gm.x0 + 2 * gm.cell, aw = 10 * gm.cell - gm.gap, ay = gm.y0, ah = 3 * gm.cell - gm.gap;
        int lh = ah / 6, sqs = lh * 2 / 3;
        if (sqs > S(16)) sqs = S(16);
        int colw[2] = { 0, 0 };
        for (int i = 0; i <= PT_NCATS; i++) {
            wchar_t *w = u8_to_w(T(i < PT_NCATS ? pt_category(i) : "radiactivo"));
            SIZE sz = { 0, 0 };
            if (w) { GetTextExtentPoint32W(dc, w, (int)wcslen(w), &sz); free(w); }
            int need = sqs + S(6) + sz.cx;
            if (need > colw[i / 6]) colw[i / 6] = need;
        }
        int sep = S(40), total = colw[0] + sep + colw[1];
        if (total > aw - S(8)) { sep = S(12); total = colw[0] + sep + colw[1]; }
        int lx = ax + (aw - total) / 2;
        for (int i = 0; i <= PT_NCATS; i++) {
            int col = i / 6, row = i % 6;
            int x = lx + (col ? colw[0] + sep : 0), y = ay + row * lh;
            RECT sq = { x, y + (lh - sqs) / 2, x + sqs, y + (lh - sqs) / 2 + sqs };
            if (i < PT_NCATS) {
                HBRUSH b = CreateSolidBrush(TC(pt_color(pt_category(i), t->dark)));
                FillRect(dc, &sq, b);
                DeleteObject(b);
            } else draw_trefoil(dc, sq, 1);
            RECT tr = { sq.right + S(6), y, x + colw[col] + S(4), y + lh };
            SetTextColor(dc, TC(t->text));
            draw_u8(dc, T(i < PT_NCATS ? pt_category(i) : "radiactivo"), &tr, DT_VCENTER | DT_SINGLELINE);
        }
    }

    /* celdas */
    unsigned txt = t->dark ? 0xF0F0F0 : 0x1E1E1E;
    for (int i = 0; i < nels; i++) {
        int r, c;
        if (!pt_place(&els[i], &r, &c)) continue;
        RECT cr = cell_rect(&gm, r, c);
        HBRUSH b = CreateSolidBrush(TC(pt_color(els[i].cat, t->dark)));
        int thick = i == sel ? S(3) : i == hover ? S(2) : 1;
        HPEN pen = CreatePen(PS_INSIDEFRAME, thick, TC(i == sel || i == hover ? t->accent : t->border));
        HGDIOBJ ob = SelectObject(dc, b), op = SelectObject(dc, pen);
        RoundRect(dc, cr.left, cr.top, cr.right, cr.bottom, S(5), S(5));
        SelectObject(dc, ob);
        SelectObject(dc, op);
        DeleteObject(b);
        DeleteObject(pen);
        SetTextColor(dc, TC(txt));
        wchar_t num[8];
        _snwprintf(num, 8, L"%d", els[i].z);
        RECT nr = { cr.left + S(3), cr.top + S(1), cr.right - S(2), cr.bottom };
        SelectObject(dc, f_small);
        DrawTextW(dc, num, -1, &nr, DT_LEFT | DT_TOP | DT_SINGLELINE);
        RECT sr = cr;
        sr.top += gm.cell / 8;
        SelectObject(dc, f_sym);
        draw_u8(dc, els[i].sym, &sr, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        if (els[i].radioactive) {   /* trébol pequeño arriba a la derecha */
            int ts = gm.cell * 22 / 100;
            RECT tr2 = { cr.right - S(3) - ts, cr.top + S(3), cr.right - S(3), cr.top + S(3) + ts };
            draw_trefoil(dc, tr2, 0);
        }
    }
    /* marcas de dónde van los lantánidos y actínidos */
    SelectObject(dc, f_small);
    SetTextColor(dc, TC(t->dim));
    for (int k = 0; k < 2; k++) {
        RECT fr = cell_rect(&gm, 8 + k, 1);
        DrawTextW(dc, k ? L"89–102" : L"57–70", -1, &fr, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
    }

    /* ayuda, a la izquierda de los botones */
    RECT ir = { gm.x0, gm.info_y, rc.right - S(10) - 2 * S(170) - S(20), rc.bottom - S(6) };
    SelectObject(dc, g.font_ui);
    SetTextColor(dc, TC(t->dim));
    draw_u8(dc, T("Clic en un elemento: ficha con todos sus datos; doble clic: inserta su masa en la calculadora."), &ir, DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS);
}

static void layout(HWND hwnd)
{
    RECT rc;
    GetClientRect(hwnd, &rc);
    Geo gm = geometry(hwnd);
    int bw = S(170), bh = S(30), y = gm.info_y + (rc.bottom - gm.info_y - bh) / 2, x = rc.right - S(10) - bw;
    MoveWindow(p_formula, x, y, bw, bh, TRUE);
    MoveWindow(p_mass, x - S(10) - bw, y, bw, bh, TRUE);
    InvalidateRect(hwnd, NULL, TRUE);
}

static void update_buttons(void)
{
    EnableWindow(p_mass, sel >= 0);
    EnableWindow(p_formula, sel >= 0);
}

/* inserta la masa (o la búsqueda en la tabla) del elemento elegido en la calculadora */
static void insert(int formula)
{
    if (sel < 0) return;
    char text[200];
    pt_insert_text(&els[sel], formula, text, sizeof text);
    wchar_t *w = u8_to_w(text);
    if (!w) return;
    SetForegroundWindow(g.main);
    app_insert(w);
    free(w);
}

/* abre la ficha del elemento elegido (open = 1) o la actualiza si ya muestra un elemento */
static void show_detail(HWND hwnd, int open)
{
    if (sel < 0 || (!open && detail_owner() != DETAIL_ELEMENT)) return;
    Detail d;
    pt_detail(&els[sel], g.th->dark, &d);
    detail_show(&d, DETAIL_ELEMENT, hwnd, 0);
}

static void select_index(HWND hwnd, int i, int open)
{
    if (i < 0 || i >= nels) return;
    sel = i;
    update_buttons();
    InvalidateRect(hwnd, NULL, FALSE);
    show_detail(hwnd, open);
}

/* índice del elemento de número atómico z */
static int index_of(int z)
{
    for (int i = 0; i < nels; i++) if (els[i].z == z) return i;
    return -1;
}

void periodic_relabel(void)
{
    if (!g.periodic) return;
    SetWindowTextW(g.periodic, TW("Tabla periódica — AmazingCalc"));
    SetWindowTextW(p_mass, TW("Insertar &masa"));
    SetWindowTextW(p_formula, TW("Insertar &búsqueda"));
    show_detail(g.periodic, 0);
    InvalidateRect(g.periodic, NULL, TRUE);
}

void periodic_fonts_changed(void)
{
    if (!g.periodic) return;
    set_font_tree(g.periodic, g.font_ui);
    f_cell = 0;   /* las fuentes propias se vuelven a crear al pintar */
    if (f_sym) { DeleteObject(f_sym); DeleteObject(f_small); DeleteObject(f_big); f_sym = NULL; }
    layout(g.periodic);
}

void periodic_theme(void)
{
    if (!g.periodic) return;
    show_detail(g.periodic, 0);
    InvalidateRect(g.periodic, NULL, TRUE);
}

static LRESULT CALLBACK periodic_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_CREATE:
        g.periodic = hwnd;
        nels = pt_load(g.calc, els, PT_MAX, load_error, sizeof load_error);
        if (sel >= nels) sel = -1;
        p_mass = CreateWindowExW(0, L"BUTTON", L"", WS_CHILD | WS_VISIBLE | WS_TABSTOP, 0, 0, 0, 0, hwnd, (HMENU)IDP_MASS, g.inst, NULL);
        p_formula = CreateWindowExW(0, L"BUTTON", L"", WS_CHILD | WS_VISIBLE | WS_TABSTOP, 0, 0, 0, 0, hwnd, (HMENU)IDP_FORMULA, g.inst, NULL);
        tr_tooltip(hwnd, "Clic en un elemento: abre su ficha. Doble clic o Enter: inserta su masa. Las flechas recorren la tabla y Espacio abre la ficha.");
        tr_tooltip(p_mass, "Escribe la masa atómica del elemento elegido en la calculadora.");
        tr_tooltip(p_formula, "Escribe buscar(\"elementos\", ...) con el símbolo del elemento, para usarlo en un cálculo.");
        periodic_relabel();
        periodic_fonts_changed();
        update_buttons();
        return 0;
    case WM_SIZE:
        layout(hwnd);
        return 0;
    case WM_ERASEBKGND:
        return 1;   /* se pinta todo en WM_PAINT, con doble búfer */
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(hwnd, &ps);
        RECT rc;
        GetClientRect(hwnd, &rc);
        HDC mem = CreateCompatibleDC(dc);
        HBITMAP bmp = CreateCompatibleBitmap(dc, rc.right, rc.bottom);
        HGDIOBJ old = SelectObject(mem, bmp);
        HGDIOBJ of = SelectObject(mem, g.font_ui);
        paint(hwnd, mem);
        BitBlt(dc, 0, 0, rc.right, rc.bottom, mem, 0, 0, SRCCOPY);
        SelectObject(mem, of);
        SelectObject(mem, old);
        DeleteObject(bmp);
        DeleteDC(mem);
        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_MOUSEMOVE: {
        int h = hit(hwnd, (short)LOWORD(lp), (short)HIWORD(lp));
        if (h != hover) {
            hover = h;
            InvalidateRect(hwnd, NULL, FALSE);
            TRACKMOUSEEVENT tme = { sizeof tme, TME_LEAVE, hwnd, 0 };
            TrackMouseEvent(&tme);
        }
        return 0;
    }
    case WM_MOUSELEAVE:
        if (hover >= 0) { hover = -1; InvalidateRect(hwnd, NULL, FALSE); }
        return 0;
    case WM_LBUTTONDOWN: {
        SetFocus(hwnd);
        int h = hit(hwnd, (short)LOWORD(lp), (short)HIWORD(lp));
        if (h >= 0) select_index(hwnd, h, 1);
        return 0;
    }
    case WM_LBUTTONDBLCLK: {
        int h = hit(hwnd, (short)LOWORD(lp), (short)HIWORD(lp));
        if (h >= 0) { select_index(hwnd, h, 0); insert(0); }
        return 0;
    }
    case WM_KEYDOWN: {   /* flechas: elemento anterior o siguiente; arriba/abajo: mismo grupo */
        int z = sel >= 0 ? els[sel].z : 0;
        if (wp == VK_RIGHT) select_index(hwnd, index_of(z + 1), 0);
        else if (wp == VK_LEFT) select_index(hwnd, index_of(z > 1 ? z - 1 : 1), 0);
        else if ((wp == VK_UP || wp == VK_DOWN) && sel >= 0) {
            int r, c;
            if (pt_place(&els[sel], &r, &c)) {
                for (int step = 1; step < PT_ROWS; step++) {
                    int want = wp == VK_UP ? r - step : r + step, found = -1;
                    for (int i = 0; i < nels; i++) {
                        int r2, c2;
                        if (pt_place(&els[i], &r2, &c2) && r2 == want && c2 == c) { found = i; break; }
                    }
                    if (found >= 0) { select_index(hwnd, found, 0); break; }
                }
            }
        } else if (wp == VK_SPACE) show_detail(hwnd, 1);
        else if (wp == VK_RETURN) insert(0);
        else if (wp == VK_ESCAPE) DestroyWindow(hwnd);
        return 0;
    }
    case WM_GETDLGCODE:
        return DLGC_WANTARROWS;
    case WM_COMMAND:
        if (LOWORD(wp) == IDP_MASS) insert(0);
        if (LOWORD(wp) == IDP_FORMULA) insert(1);
        return 0;
    case WM_CTLCOLORSTATIC: case WM_CTLCOLORBTN:
        return theme_ctlcolor(msg, wp, lp);
    case WM_GETMINMAXINFO: {
        MINMAXINFO *mm = (MINMAXINFO *)lp;
        mm->ptMinTrackSize.x = S(700);
        mm->ptMinTrackSize.y = S(460);
        return 0;
    }
    case WM_DPICHANGED: {
        RECT *r = (RECT *)lp;
        SetWindowPos(hwnd, NULL, r->left, r->top, r->right - r->left, r->bottom - r->top, SWP_NOZORDER | SWP_NOACTIVATE);
        periodic_fonts_changed();
        return 0;
    }
    case WM_CLOSE:
        if (g.main) SetForegroundWindow(g.main);
        DestroyWindow(hwnd);
        return 0;
    case WM_DESTROY:
        g.periodic = NULL;
        hover = -1;
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

/* abre la tabla periódica (o la trae al frente) */
void periodic_show(void)
{
    if (g.periodic) {
        if (IsIconic(g.periodic)) ShowWindow(g.periodic, SW_RESTORE);
        SetForegroundWindow(g.periodic);
        return;
    }
    static int registered;
    if (!registered) {
        WNDCLASSEXW wc = { sizeof wc };
        wc.style = CS_DBLCLKS | CS_HREDRAW | CS_VREDRAW;
        wc.lpfnWndProc = periodic_proc;
        wc.hInstance = g.inst;
        wc.hCursor = LoadCursorW(NULL, (LPCWSTR)IDC_ARROW);
        wc.lpszClassName = L"AmazingCalcPeriodic";
        wc.hIcon = LoadIconW(g.inst, MAKEINTRESOURCEW(1));
        RegisterClassExW(&wc);
        registered = 1;
    }
    HWND h = CreateWindowExW(0, L"AmazingCalcPeriodic", L"", WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT,
                             S(960), S(640), g.main, NULL, g.inst, NULL);
    if (!h) return;
    theme_apply(h);
    ShowWindow(h, SW_SHOWNORMAL);
    SetFocus(h);
}

/* la tabla de elementos cambió (se editó en el visor de tablas): se vuelve a leer */
void periodic_data_changed(void)
{
    if (!g.periodic) return;
    nels = pt_load(g.calc, els, PT_MAX, load_error, sizeof load_error);
    if (sel >= nels) sel = -1;
    periodic_relabel();
    update_buttons();
    InvalidateRect(g.periodic, NULL, TRUE);
}