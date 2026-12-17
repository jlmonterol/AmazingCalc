/* particulas.c — ventana Herramientas > Partículas elementales (Win32): las partículas del modelo
 * estándar y los hadrones más comunes dibujados como círculos, agrupados por secciones
 * (quarks, leptones, bosones, bariones y mesones) y coloreados por tipo. Un clic abre la ficha
 * con todos sus datos (detalle.c); doble clic (o Enter) inserta su masa en MeV/c². El
 * interruptor Antipartículas (arriba de la leyenda, o la tecla A) muestra las antipartículas en
 * su lugar. Los datos salen de particulas.csv;
 * la disposición es común con GTK: ../common/periodica.c */
#include "gui.h"
#include "periodica.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

enum { IDQ_MASS = 101, IDQ_TABLE };

static PpParticle pts[PP_MAX];
static int npts, rows_used;
static int sel = -1, hover = -1;   /* índices en pts */
static int anti;                   /* se muestran las antipartículas */
static char load_error[300];
static HWND q_mass, q_table;
static HFONT f_sym, f_symsmall, f_title, f_big;
static int f_cell;

typedef struct { int x0, y0, cell, band, info_y; } Geo;

#define INFO_H S(50)   /* fila de abajo: ayuda y botones */

static Geo geometry(HWND hwnd)
{
    RECT rc;
    GetClientRect(hwnd, &rc);
    Geo gm;
    int m = S(12);
    gm.band = S(22);
    int bands = pp_bands_before(rows_used);
    int w = rc.right - 2 * m, h = rc.bottom - 2 * m - INFO_H - bands * gm.band;
    int cw = w / PP_COLS, ch = h / rows_used;
    gm.cell = cw < ch ? cw : ch;
    if (gm.cell < S(34)) gm.cell = S(34);
    gm.x0 = m + (w - gm.cell * PP_COLS) / 2;
    gm.y0 = m;
    gm.info_y = gm.y0 + rows_used * gm.cell + bands * gm.band + S(8);
    return gm;
}

/* parte de arriba de la fila r de la columna col: debajo de las franjas de títulos que hay
 * antes del comienzo de su sección (dentro de una sección las filas van seguidas) */
static int row_top(const Geo *gm, int col, int r)
{
    int c0 = 0, r0 = r, c1, r1, s = pp_section_of(col, r);
    if (s >= 0) pp_section(s, &c0, &r0, &c1, &r1);
    return gm->y0 + r * gm->cell + pp_bands_before(r0 + 1) * gm->band;
}

static RECT circle_rect(const Geo *gm, int col, int row)
{
    int pad = gm->cell / 10, x = gm->x0 + col * gm->cell, y = row_top(gm, col, row);
    RECT r = { x + pad, y + pad, x + gm->cell - pad, y + gm->cell - pad };
    return r;
}

/* fondo de los recuadros de las secciones: casi el de la ventana en el tema claro */
static unsigned section_fill(void)
{
    return g.th->dark ? g.th->panel : 0xF2F2F2;
}

/* recuadro del interruptor Antipartículas: arriba de la leyenda, a la derecha de los mesones */
static RECT anti_box(const Geo *gm)
{
    int x = gm->x0 + 8 * gm->cell + S(10), y = row_top(gm, 0, 4) + S(2);
    int h = gm->cell * 3 / 4;
    if (h > S(46)) h = S(46);
    if (h < S(34)) h = S(34);
    RECT r = { x, y, gm->x0 + PP_COLS * gm->cell - S(4), y + h };
    return r;
}

static void make_fonts(int cell)
{
    if (f_sym && cell == f_cell) return;
    if (f_sym) { DeleteObject(f_sym); DeleteObject(f_symsmall); DeleteObject(f_title); DeleteObject(f_big); }
    f_cell = cell;
    f_sym = CreateFontW(-(cell * 30 / 100), 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    f_symsmall = CreateFontW(-(cell * 22 / 100), 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    f_title = CreateFontW(-S(13), 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    f_big = CreateFontW(-S(20), 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
}

static void draw_u8(HDC dc, const char *s, RECT *r, UINT flags)
{
    wchar_t *w = u8_to_w(s);
    if (w) { DrawTextW(dc, w, -1, r, flags | DT_NOPREFIX); free(w); }
}

static int hit(HWND hwnd, int x, int y)
{
    Geo gm = geometry(hwnd);
    for (int i = 0; i < npts; i++) {
        RECT r = circle_rect(&gm, pts[i].col, pts[i].row);
        int cx = (r.left + r.right) / 2, cy = (r.top + r.bottom) / 2, rad = (r.right - r.left) / 2;
        if ((x - cx) * (x - cx) + (y - cy) * (y - cy) <= rad * rad) return i;
    }
    return -1;
}

/* círculo relleno de fill con un borde de grosor thick */
static void draw_circle(HDC dc, const RECT *r, unsigned fill, unsigned edge, int thick)
{
    HBRUSH b = CreateSolidBrush(TC(fill));
    HPEN pen = CreatePen(PS_INSIDEFRAME, thick, TC(edge));
    HGDIOBJ ob = SelectObject(dc, b), op = SelectObject(dc, pen);
    Ellipse(dc, r->left, r->top, r->right, r->bottom);
    SelectObject(dc, ob); SelectObject(dc, op);
    DeleteObject(b); DeleteObject(pen);
}

static void paint(HWND hwnd, HDC dc)
{
    const Theme *t = g.th;
    RECT rc;
    GetClientRect(hwnd, &rc);
    FillRect(dc, &rc, theme_brush_back());
    SetBkMode(dc, TRANSPARENT);
    if (!npts) {
        SetTextColor(dc, TC(t->error));
        SelectObject(dc, g.font_ui);
        RECT r = { S(20), S(20), rc.right - S(20), rc.bottom - S(20) };
        draw_u8(dc, load_error, &r, DT_WORDBREAK);
        return;
    }
    Geo gm = geometry(hwnd);
    make_fonts(gm.cell);

    /* secciones: un recuadro con su título encima */
    for (int s = 0; s < PP_NSECTIONS; s++) {
        int c0, r0, c1, r1;
        const char *name = pp_section(s, &c0, &r0, &c1, &r1);
        if (r1 >= rows_used) continue;
        int any = 0;
        for (int i = 0; i < npts && !any; i++) any = pp_section_of(pts[i].col, pts[i].row) == s;
        if (!any) continue;
        RECT fr = { gm.x0 + c0 * gm.cell + S(2), row_top(&gm, c0, r0) + S(1), gm.x0 + (c1 + 1) * gm.cell - S(2), row_top(&gm, c0, r1) + gm.cell - S(1) };
        HBRUSH b = CreateSolidBrush(TC(section_fill()));
        HPEN pen = CreatePen(PS_SOLID, 1, TC(t->border));
        HGDIOBJ ob = SelectObject(dc, b), op = SelectObject(dc, pen);
        RoundRect(dc, fr.left, fr.top, fr.right, fr.bottom, S(12), S(12));
        SelectObject(dc, ob); SelectObject(dc, op);
        DeleteObject(b); DeleteObject(pen);
        RECT tr = { fr.left + S(4), fr.top - gm.band, fr.right + S(40), fr.top - S(2) };
        SelectObject(dc, f_title);
        SetTextColor(dc, TC(t->dim));
        draw_u8(dc, T(name), &tr, DT_LEFT | DT_BOTTOM | DT_SINGLELINE);
    }

    /* interruptor Antipartículas: recuadro con borde de acento, un círculo de muestra, el
     * texto y un interruptor (encendido: relleno del color de acento) */
    RECT ab = anti_box(&gm);
    {
        HBRUSH b = CreateSolidBrush(TC(anti ? t->select : t->panel));
        HPEN pen = CreatePen(PS_INSIDEFRAME, S(2), TC(t->accent));
        HGDIOBJ ob = SelectObject(dc, b), op = SelectObject(dc, pen);
        RoundRect(dc, ab.left, ab.top, ab.right, ab.bottom, S(10), S(10));
        SelectObject(dc, ob); SelectObject(dc, op);
        DeleteObject(b); DeleteObject(pen);
        int h = ab.bottom - ab.top, d = h * 55 / 100;
        RECT sample = { ab.left + S(10), ab.top + (h - d) / 2, ab.left + S(10) + d, ab.top + (h - d) / 2 + d };
        draw_circle(dc, &sample, t->panel, t->dim, S(2));
        int sw = S(40), sh = S(20);
        RECT sw_r = { ab.right - S(10) - sw, ab.top + (h - sh) / 2, ab.right - S(10), ab.top + (h - sh) / 2 + sh };
        HBRUSH tb = CreateSolidBrush(TC(anti ? t->accent : t->panel));
        HPEN tp = CreatePen(PS_INSIDEFRAME, 1, TC(anti ? t->accent : t->dim));
        ob = SelectObject(dc, tb); op = SelectObject(dc, tp);
        RoundRect(dc, sw_r.left, sw_r.top, sw_r.right, sw_r.bottom, sh, sh);
        SelectObject(dc, ob); SelectObject(dc, op);
        DeleteObject(tb); DeleteObject(tp);
        int k = sh - S(8), kx = anti ? sw_r.right - S(4) - k : sw_r.left + S(4);
        RECT knob = { kx, sw_r.top + S(4), kx + k, sw_r.top + S(4) + k };
        draw_circle(dc, &knob, anti ? t->on_accent : t->dim, anti ? t->on_accent : t->dim, 1);
        RECT tr = { sample.right + S(8), ab.top, sw_r.left - S(6), ab.bottom };
        SelectObject(dc, f_title);
        SetTextColor(dc, TC(t->text));
        draw_u8(dc, T("Antipartículas"), &tr, DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    }

    /* leyenda de tipos: debajo del interruptor, en dos columnas */
    {
        int lx = ab.left, ly = ab.bottom + S(8), lw = (ab.right - ab.left) / 2;
        int lh = (row_top(&gm, 0, 6) + gm.cell - ly) / 3;
        SelectObject(dc, g.font_ui);
        for (int i = 0; i < PP_NTYPES; i++) {
            int col = i / 3, row = i % 3, d = lh * 6 / 10;
            if (d > S(26)) d = S(26);
            RECT sq = { lx + col * lw, ly + row * lh + (lh - d) / 2, lx + col * lw + d, ly + row * lh + (lh - d) / 2 + d };
            draw_circle(dc, &sq, pp_color(pp_type(i), t->dark), t->border, 1);
            RECT tr = { sq.right + S(6), ly + row * lh, lx + (col + 1) * lw - S(2), ly + (row + 1) * lh };
            SetTextColor(dc, TC(t->text));
            draw_u8(dc, T(pp_type(i)), &tr, DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        }
    }

    /* partículas */
    unsigned ink = t->dark ? 0xF0F0F0 : 0x1E1E1E;
    for (int i = 0; i < npts; i++) {
        const PpParticle *p = &pts[i];
        RECT r = circle_rect(&gm, p->col, p->row);
        int outline = anti && p->anti[0] && strcmp(p->anti, p->sign);
        unsigned color = pp_color(p->type, t->dark);
        /* las antipartículas (distintas de su partícula) van sin relleno, con el borde del color */
        int marked = i == sel || i == hover, thick = i == sel ? S(3) : i == hover ? S(2) : 1;
        if (outline) draw_circle(dc, &r, section_fill(), marked ? t->accent : color, thick > S(3) ? thick : S(3));
        else draw_circle(dc, &r, color, marked ? t->accent : t->border, thick);
        SetTextColor(dc, TC(outline ? t->text : ink));
        const char *s = pp_sign(p, anti);
        wchar_t *w = u8_to_w(s);
        if (!w) continue;
        SelectObject(dc, f_sym);
        SIZE sz;
        GetTextExtentPoint32W(dc, w, (int)wcslen(w), &sz);
        if (sz.cx > (r.right - r.left) * 85 / 100) SelectObject(dc, f_symsmall);
        DrawTextW(dc, w, -1, &r, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
        free(w);
    }

    /* ayuda, a la izquierda de los botones */
    RECT ir = { gm.x0, gm.info_y, rc.right - S(12) - 2 * S(170) - S(20), rc.bottom - S(6) };
    SelectObject(dc, g.font_ui);
    SetTextColor(dc, TC(t->dim));
    draw_u8(dc, T("Clic en una partícula: ficha con todos sus datos; doble clic: inserta su masa (MeV/c²) en la calculadora."), &ir, DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS);
}

static void layout(HWND hwnd)
{
    RECT rc;
    GetClientRect(hwnd, &rc);
    Geo gm = geometry(hwnd);
    int bw = S(170), bh = S(30), y = gm.info_y + (rc.bottom - gm.info_y - bh) / 2, x = rc.right - S(12) - bw;
    MoveWindow(q_table, x, y, bw, bh, TRUE);
    MoveWindow(q_mass, x - S(10) - bw, y, bw, bh, TRUE);
    InvalidateRect(hwnd, NULL, TRUE);
}

/* abre o actualiza la ficha de la partícula elegida */
static void show_detail(HWND hwnd, int force)
{
    if (sel < 0) return;
    if (!force && detail_owner() != DETAIL_PARTICLE) return;
    Detail d;
    pp_detail(&pts[sel], anti, g.th->dark, &d);
    detail_show(&d, DETAIL_PARTICLE, hwnd, 0);
}

static void select_index(HWND hwnd, int i, int open)
{
    if (i < 0 || i >= npts) return;
    sel = i;
    EnableWindow(q_mass, TRUE);
    InvalidateRect(hwnd, NULL, FALSE);
    show_detail(hwnd, open);
}

static void insert_mass(void)
{
    if (sel < 0 || !pts[sel].mass[0]) return;
    wchar_t *w = u8_to_w(pts[sel].mass);
    if (!w) return;
    SetForegroundWindow(g.main);
    app_insert(w);
    free(w);
}

/* enciende o apaga la vista de antipartículas */
static void toggle_anti(HWND hwnd)
{
    anti = !anti;
    show_detail(hwnd, 0);
    InvalidateRect(hwnd, NULL, FALSE);
}

/* la partícula más cercana en la dirección (dx, dy) de la cuadrícula */
static int neighbour(int dx, int dy)
{
    if (sel < 0) return npts ? 0 : -1;
    int best = -1, bestd = 1 << 30;
    for (int i = 0; i < npts; i++) {
        int ddx = pts[i].col - pts[sel].col, ddy = pts[i].row - pts[sel].row;
        if (i == sel) continue;
        if (dx && (ddx * dx <= 0 || abs(ddy) > abs(ddx))) continue;
        if (dy && (ddy * dy <= 0 || abs(ddx) > abs(ddy))) continue;
        int d = ddx * ddx * 4 + ddy * ddy * 4 + (dx ? ddy * ddy : ddx * ddx) * 8;
        if (d < bestd) { bestd = d; best = i; }
    }
    return best;
}

void particles_relabel(void)
{
    if (!g.particles) return;
    SetWindowTextW(g.particles, TW("Partículas elementales — AmazingCalc"));
    SetWindowTextW(q_mass, TW("Insertar &masa"));
    SetWindowTextW(q_table, TW("Ver como &tabla"));
    show_detail(g.particles, 0);
    InvalidateRect(g.particles, NULL, TRUE);
}

void particles_fonts_changed(void)
{
    if (!g.particles) return;
    set_font_tree(g.particles, g.font_ui);
    if (f_sym) { DeleteObject(f_sym); DeleteObject(f_symsmall); DeleteObject(f_title); DeleteObject(f_big); f_sym = NULL; }
    f_cell = 0;
    layout(g.particles);
}

void particles_theme(void)
{
    if (!g.particles) return;
    show_detail(g.particles, 0);
    InvalidateRect(g.particles, NULL, TRUE);
}

static LRESULT CALLBACK particles_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_CREATE:
        g.particles = hwnd;
        npts = pp_load(g.calc, pts, PP_MAX, load_error, sizeof load_error);
        rows_used = PP_ROWS - 1;   /* sin la fila de "otras", salvo que haga falta */
        for (int i = 0; i < npts; i++) if (pts[i].row + 1 > rows_used) rows_used = pts[i].row + 1;
        if (sel >= npts) sel = -1;
        q_mass = CreateWindowExW(0, L"BUTTON", L"", WS_CHILD | WS_VISIBLE | WS_TABSTOP, 0, 0, 0, 0, hwnd, (HMENU)IDQ_MASS, g.inst, NULL);
        q_table = CreateWindowExW(0, L"BUTTON", L"", WS_CHILD | WS_VISIBLE | WS_TABSTOP, 0, 0, 0, 0, hwnd, (HMENU)IDQ_TABLE, g.inst, NULL);
        tr_tooltip(hwnd, "Clic en una partícula: abre su ficha. La tecla A muestra las antipartículas.");
        tr_tooltip(q_mass, "Escribe la masa de la partícula elegida (en MeV/c²) en la calculadora.");
        tr_tooltip(q_table, "Abre la tabla de partículas en la ventana Tablas.");
        EnableWindow(q_mass, sel >= 0);
        particles_relabel();
        particles_fonts_changed();
        return 0;
    case WM_SIZE:
        layout(hwnd);
        return 0;
    case WM_ERASEBKGND:
        return 1;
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
        Geo gm = geometry(hwnd);
        RECT ab = anti_box(&gm);
        POINT pt = { (short)LOWORD(lp), (short)HIWORD(lp) };
        if (PtInRect(&ab, pt)) { toggle_anti(hwnd); return 0; }
        int h = hit(hwnd, (short)LOWORD(lp), (short)HIWORD(lp));
        if (h >= 0) select_index(hwnd, h, 1);
        return 0;
    }
    case WM_LBUTTONDBLCLK: {
        int h = hit(hwnd, (short)LOWORD(lp), (short)HIWORD(lp));
        if (h >= 0) { select_index(hwnd, h, 0); insert_mass(); }
        return 0;
    }
    case WM_KEYDOWN:
        if (wp == VK_RIGHT) select_index(hwnd, neighbour(1, 0), 0);
        else if (wp == VK_LEFT) select_index(hwnd, neighbour(-1, 0), 0);
        else if (wp == VK_DOWN) select_index(hwnd, neighbour(0, 1), 0);
        else if (wp == VK_UP) select_index(hwnd, neighbour(0, -1), 0);
        else if (wp == VK_SPACE) show_detail(hwnd, 1);
        else if (wp == 'A') toggle_anti(hwnd);
        else if (wp == VK_RETURN) insert_mass();
        else if (wp == VK_ESCAPE) DestroyWindow(hwnd);
        return 0;
    case WM_GETDLGCODE:
        return DLGC_WANTARROWS;
    case WM_COMMAND:
        switch (LOWORD(wp)) {
        case IDQ_MASS: insert_mass(); break;
        case IDQ_TABLE: tables_show_named("particles"); break;
        }
        if (HIWORD(wp) == BN_CLICKED && LOWORD(wp) != IDQ_TABLE) SetFocus(hwnd);
        return 0;
    case WM_CTLCOLORSTATIC: case WM_CTLCOLORBTN:
        return theme_ctlcolor(msg, wp, lp);
    case WM_GETMINMAXINFO: {
        MINMAXINFO *mm = (MINMAXINFO *)lp;
        mm->ptMinTrackSize.x = S(720);
        mm->ptMinTrackSize.y = S(520);
        return 0;
    }
    case WM_DPICHANGED: {
        RECT *r = (RECT *)lp;
        SetWindowPos(hwnd, NULL, r->left, r->top, r->right - r->left, r->bottom - r->top, SWP_NOZORDER | SWP_NOACTIVATE);
        particles_fonts_changed();
        return 0;
    }
    case WM_CLOSE:
        if (g.main) SetForegroundWindow(g.main);
        DestroyWindow(hwnd);
        return 0;
    case WM_DESTROY:
        g.particles = NULL;
        hover = -1;
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

/* abre la ventana de partículas (o la trae al frente) */
void particles_show(void)
{
    if (g.particles) {
        if (IsIconic(g.particles)) ShowWindow(g.particles, SW_RESTORE);
        SetForegroundWindow(g.particles);
        return;
    }
    static int registered;
    if (!registered) {
        WNDCLASSEXW wc = { sizeof wc };
        wc.style = CS_DBLCLKS | CS_HREDRAW | CS_VREDRAW;
        wc.lpfnWndProc = particles_proc;
        wc.hInstance = g.inst;
        wc.hCursor = LoadCursorW(NULL, (LPCWSTR)IDC_ARROW);
        wc.lpszClassName = L"AmazingCalcParticles";
        wc.hIcon = LoadIconW(g.inst, MAKEINTRESOURCEW(1));
        RegisterClassExW(&wc);
        registered = 1;
    }
    HWND h = CreateWindowExW(0, L"AmazingCalcParticles", L"", WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT,
                             S(940), S(680), g.main, NULL, g.inst, NULL);
    if (!h) return;
    theme_apply(h);
    ShowWindow(h, SW_SHOWNORMAL);
    SetFocus(h);
}

/* la tabla de partículas cambió (se editó en el visor de tablas): se vuelve a leer */
void particles_data_changed(void)
{
    if (!g.particles) return;
    npts = pp_load(g.calc, pts, PP_MAX, load_error, sizeof load_error);
    rows_used = PP_ROWS - 1;
    for (int i = 0; i < npts; i++) if (pts[i].row + 1 > rows_used) rows_used = pts[i].row + 1;
    if (sel >= npts) sel = -1;
    layout(g.particles);
    particles_relabel();
    InvalidateRect(g.particles, NULL, TRUE);
}