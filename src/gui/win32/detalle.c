/* detalle.c — ficha de datos (Win32): la ventana que se abre al hacer clic en un elemento de la
 * tabla periódica o en una partícula. Muestra el símbolo grande, el nombre, la categoría y todos
 * los datos en filas; un clic en un valor numérico (o Enter) lo inserta en la calculadora.
 * Hay una sola ficha: al elegir otro elemento o partícula se actualiza la misma ventana.
 * El contenido (Detail) lo arma ../common/periodica.c. */
#include "gui.h"
#include "periodica.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

enum { IDD_COPY = 100, IDD_CLOSE };

/* símbolo de radiactividad (trébol negro sobre amarillo) en el cuadrado r; frame = 1 dibuja
 * además el fondo amarillo con borde; si no, sólo el trébol */
void draw_trefoil(HDC dc, RECT r, int frame)
{
    int w = r.right - r.left, cx = r.left + w / 2, cy = r.top + (r.bottom - r.top) / 2;
    HBRUSH yellow = CreateSolidBrush(RGB(0xFF, 0xD6, 0x00)), black = CreateSolidBrush(RGB(0x10, 0x10, 0x10));
    HPEN none = (HPEN)GetStockObject(NULL_PEN), edge = CreatePen(PS_INSIDEFRAME, w > 24 ? 2 : 1, RGB(0x10, 0x10, 0x10));
    HGDIOBJ ob = SelectObject(dc, yellow), op = SelectObject(dc, frame ? edge : none);
    if (frame) RoundRect(dc, r.left, r.top, r.right, r.bottom, w / 6, w / 6);
    SelectObject(dc, none);
    SelectObject(dc, black);
    double R = w * (frame ? 0.42 : 0.5), pi = 3.14159265358979;
    /* tres aspas de 60°, centradas a 30°, 150° y 270° (dos arriba y una abajo) */
    for (int k = 0; k < 3; k++) {
        double a = (30 + 120 * k) * pi / 180, a1 = a - pi / 6, a2 = a + pi / 6;
        Pie(dc, (int)(cx - R), (int)(cy - R), (int)(cx + R + 1), (int)(cy + R + 1),
            (int)(cx + R * cos(a1)), (int)(cy - R * sin(a1)), (int)(cx + R * cos(a2)), (int)(cy - R * sin(a2)));
    }
    /* hueco entre las aspas y el círculo del centro */
    int gap = (int)(R * 0.34), dot = (int)(R * 0.2);
    SelectObject(dc, frame ? yellow : (HBRUSH)GetStockObject(NULL_BRUSH));
    if (frame) Ellipse(dc, cx - gap, cy - gap, cx + gap + 1, cy + gap + 1);
    SelectObject(dc, black);
    Ellipse(dc, cx - dot, cy - dot, cx + dot + 1, cy + dot + 1);
    SelectObject(dc, ob);
    SelectObject(dc, op);
    DeleteObject(yellow); DeleteObject(black); DeleteObject(edge);
}

static Detail det;
static int owner;               /* quién la llenó: DETAIL_ELEMENT o DETAIL_PARTICLE (0 = nadie) */
static int hot = -1, cur = -1;  /* fila con el ratón encima y fila elegida con el teclado */
static int row_y[DET_ROWS + 1]; /* posición de cada fila (row_y[nrows] = fin de la última) */
static HWND b_copy, b_close;
static HFONT f_big, f_title, f_corner;
static UINT f_dpi;

#define HEAD   S(118)   /* alto de la cabecera */
#define WIDTH  S(430)

static void make_fonts(void)
{
    if (f_big && f_dpi == g.dpi) return;
    if (f_big) { DeleteObject(f_big); DeleteObject(f_title); DeleteObject(f_corner); }
    f_dpi = g.dpi;
    f_big = CreateFontW(-S(38), 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    f_title = CreateFontW(-S(20), 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    f_corner = CreateFontW(-S(13), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
}

static void draw_u8(HDC dc, const char *s, RECT *r, UINT flags)
{
    wchar_t *w = u8_to_w(s);
    if (w) { DrawTextW(dc, w, -1, r, flags | DT_NOPREFIX); free(w); }
}

/* columnas de las filas: nombre a la izquierda, valor a la derecha */
static int label_w(void) { return S(170); }

/* calcula el alto de cada fila (los valores largos ocupan varias líneas) */
static void measure(HWND hwnd)
{
    HDC dc = GetDC(hwnd);
    HGDIOBJ of = SelectObject(dc, g.font_ui);
    RECT cr;
    GetClientRect(hwnd, &cr);
    int y = HEAD + S(6), vw = cr.right - S(20) - (S(16) + label_w() + S(8));
    for (int i = 0; i < det.nrows; i++) {
        row_y[i] = y;
        /* el alto de la fila es el del más alto de sus dos textos */
        int h = S(16);
        for (int k = 0; k < 2; k++) {
            RECT r = { 0, 0, k ? vw : label_w(), 0 };
            wchar_t *w = u8_to_w(k ? det.rows[i].value : det.rows[i].label);
            if (!w) continue;
            int hk = DrawTextW(dc, w, -1, &r, DT_CALCRECT | DT_WORDBREAK | DT_NOPREFIX);
            free(w);
            if (hk > h) h = hk;
        }
        y += (h > S(16) ? h : S(16)) + S(9);
    }
    row_y[det.nrows] = y;
    SelectObject(dc, of);
    ReleaseDC(hwnd, dc);
}

/* alto de la ventana para que quepa todo */
static int wanted_height(HWND hwnd)
{
    RECT wr, cr;
    GetWindowRect(hwnd, &wr);
    GetClientRect(hwnd, &cr);
    int frame = (wr.bottom - wr.top) - cr.bottom;
    return row_y[det.nrows] + S(76) + frame;
}

static void paint(HWND hwnd, HDC dc)
{
    const Theme *t = g.th;
    RECT rc;
    GetClientRect(hwnd, &rc);
    FillRect(dc, &rc, theme_brush_back());
    SetBkMode(dc, TRANSPARENT);
    make_fonts();

    /* símbolo: cuadrado (elementos) o círculo (partículas) con el color de su categoría */
    RECT sq = { S(16), S(14), S(16) + S(90), S(14) + S(90) };
    HBRUSH b = CreateSolidBrush(TC(det.color));
    HPEN pen = CreatePen(PS_SOLID, 1, TC(t->border));
    HGDIOBJ ob = SelectObject(dc, b), op = SelectObject(dc, pen);
    if (det.circle) Ellipse(dc, sq.left, sq.top, sq.right, sq.bottom);
    else RoundRect(dc, sq.left, sq.top, sq.right, sq.bottom, S(10), S(10));
    SelectObject(dc, ob); SelectObject(dc, op);
    DeleteObject(b); DeleteObject(pen);
    SetTextColor(dc, TC(t->dark ? 0xF0F0F0 : 0x1E1E1E));
    if (det.corner[0]) {
        RECT cr2 = { sq.left + S(7), sq.top + S(4), sq.right, sq.bottom };
        SelectObject(dc, f_corner);
        draw_u8(dc, det.corner, &cr2, DT_LEFT | DT_TOP | DT_SINGLELINE);
    }
    RECT br = sq;
    if (det.corner[0]) br.top += S(8);
    SelectObject(dc, f_big);
    draw_u8(dc, det.big, &br, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

    /* símbolo de radiactividad arriba a la derecha */
    int right = rc.right - S(12);
    if (det.radioactive) {
        RECT rr = { rc.right - S(16) - S(52), S(16), rc.right - S(16), S(16) + S(52) };
        draw_trefoil(dc, rr, 1);
        right = rr.left - S(8);
    }

    /* nombre y categoría */
    RECT tr = { sq.right + S(16), S(18), right, S(48) };
    SelectObject(dc, f_title);
    SetTextColor(dc, TC(t->text));
    draw_u8(dc, det.title, &tr, DT_SINGLELINE | DT_END_ELLIPSIS);
    RECT sr = { tr.left, S(52), right, HEAD - S(4) };
    SelectObject(dc, g.font_ui);
    SetTextColor(dc, TC(t->dim));
    draw_u8(dc, det.subtitle, &sr, DT_WORDBREAK);

    /* línea separadora */
    RECT ln = { S(12), HEAD - S(2), rc.right - S(12), HEAD - S(1) };
    HBRUSH lb = CreateSolidBrush(TC(t->border));
    FillRect(dc, &ln, lb);
    DeleteObject(lb);

    /* filas */
    for (int i = 0; i < det.nrows; i++) {
        const DetRow *r = &det.rows[i];
        RECT rr = { S(8), row_y[i] - S(4), rc.right - S(8), row_y[i + 1] - S(4) };
        if ((i == hot || i == cur) && r->insert[0]) {
            HBRUSH hb = CreateSolidBrush(TC(t->select));
            FillRect(dc, &rr, hb);
            DeleteObject(hb);
        }
        RECT lr = { S(16), row_y[i], S(16) + label_w(), row_y[i + 1] };
        SetTextColor(dc, TC(t->dim));
        draw_u8(dc, r->label, &lr, DT_WORDBREAK);
        RECT vr = { S(16) + label_w() + S(8), row_y[i], rc.right - S(20), row_y[i + 1] };
        SetTextColor(dc, TC(r->insert[0] ? t->accent : t->text));
        draw_u8(dc, r->value, &vr, DT_WORDBREAK);
    }

    /* ayuda */
    RECT hr = { S(16), row_y[det.nrows] + S(4), rc.right - S(16), row_y[det.nrows] + S(26) };
    SetTextColor(dc, TC(t->dim));
    draw_u8(dc, T("Clic en un valor en color para insertarlo en la calculadora."), &hr, DT_SINGLELINE | DT_END_ELLIPSIS);
}

static int hit_row(int y)
{
    for (int i = 0; i < det.nrows; i++)
        if (y >= row_y[i] - S(4) && y < row_y[i + 1] - S(4)) return i;
    return -1;
}

static void insert_row(int i)
{
    if (i < 0 || i >= det.nrows || !det.rows[i].insert[0]) return;
    wchar_t *w = u8_to_w(det.rows[i].insert);
    if (!w) return;
    SetForegroundWindow(g.main);
    app_insert(w);
    free(w);
}

static void copy_all(HWND hwnd)
{
    char *buf = malloc(8192);
    if (!buf) return;
    det_text(&det, buf, 8192);
    wchar_t *w = u8_to_w(buf);
    free(buf);
    if (!w) return;
    /* el portapapeles quiere saltos de línea \r\n */
    size_t n = 0;
    for (const wchar_t *p = w; *p; p++) n += *p == L'\n' ? 2 : 1;
    HGLOBAL mem = GlobalAlloc(GMEM_MOVEABLE, (n + 1) * sizeof(wchar_t));
    if (mem && OpenClipboard(hwnd)) {
        wchar_t *d = GlobalLock(mem);
        for (const wchar_t *p = w; *p; p++) { if (*p == L'\n') *d++ = L'\r'; *d++ = *p; }
        *d = 0;
        GlobalUnlock(mem);
        EmptyClipboard();
        if (!SetClipboardData(CF_UNICODETEXT, mem)) GlobalFree(mem);
        CloseClipboard();
    } else if (mem) GlobalFree(mem);
    free(w);
}

static void layout(HWND hwnd)
{
    RECT rc;
    GetClientRect(hwnd, &rc);
    int bw = S(120), bh = S(30), y = rc.bottom - S(10) - bh;
    MoveWindow(b_close, rc.right - S(14) - bw, y, bw, bh, TRUE);
    MoveWindow(b_copy, rc.right - S(14) - 2 * bw - S(8), y, bw, bh, TRUE);
    InvalidateRect(hwnd, NULL, TRUE);
}

void detail_relabel(void)
{
    if (!g.detail) return;
    SetWindowTextW(b_copy, TW("&Copiar todo"));
    SetWindowTextW(b_close, TW("Cerrar"));
    wchar_t *w = u8_to_w(det.window);
    if (w) { SetWindowTextW(g.detail, w); free(w); }
}

int detail_owner(void)
{
    return g.detail ? owner : 0;
}

static void close_detail(HWND hwnd)
{
    HWND back = GetWindow(hwnd, GW_OWNER);
    if (back && IsWindowVisible(back)) SetForegroundWindow(back);
    else if (g.main) SetForegroundWindow(g.main);
    DestroyWindow(hwnd);
}

static LRESULT CALLBACK detail_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_CREATE:
        g.detail = hwnd;
        b_copy = CreateWindowExW(0, L"BUTTON", L"", WS_CHILD | WS_VISIBLE | WS_TABSTOP, 0, 0, 0, 0, hwnd, (HMENU)IDD_COPY, g.inst, NULL);
        b_close = CreateWindowExW(0, L"BUTTON", L"", WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_DEFPUSHBUTTON, 0, 0, 0, 0, hwnd, (HMENU)IDD_CLOSE, g.inst, NULL);
        tr_tooltip(hwnd, "Clic en un valor en color: lo escribe en la calculadora.");
        tr_tooltip(b_copy, "Copia toda la ficha al portapapeles.");
        set_font_tree(hwnd, g.font_ui);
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
        int h = hit_row((short)HIWORD(lp));
        if (h >= 0 && !det.rows[h].insert[0]) h = -1;
        if (h != hot) {
            hot = h;
            InvalidateRect(hwnd, NULL, FALSE);
            TRACKMOUSEEVENT tme = { sizeof tme, TME_LEAVE, hwnd, 0 };
            TrackMouseEvent(&tme);
        }
        return 0;
    }
    case WM_SETCURSOR:
        if (LOWORD(lp) == HTCLIENT && hot >= 0) { SetCursor(LoadCursorW(NULL, (LPCWSTR)IDC_HAND)); return TRUE; }
        break;
    case WM_MOUSELEAVE:
        if (hot >= 0) { hot = -1; InvalidateRect(hwnd, NULL, FALSE); }
        return 0;
    case WM_LBUTTONDOWN: {
        SetFocus(hwnd);
        int h = hit_row((short)HIWORD(lp));
        if (h >= 0 && det.rows[h].insert[0]) { cur = h; InvalidateRect(hwnd, NULL, FALSE); insert_row(h); }
        return 0;
    }
    case WM_KEYDOWN:
        if (wp == VK_DOWN || wp == VK_UP) {   /* recorre las filas que se pueden insertar */
            int step = wp == VK_DOWN ? 1 : -1, i = cur;
            for (int k = 0; k < det.nrows; k++) {
                i = i < 0 ? (step > 0 ? 0 : det.nrows - 1) : i + step;
                if (i < 0 || i >= det.nrows) { i = cur; break; }
                if (det.rows[i].insert[0]) break;
            }
            cur = i;
            InvalidateRect(hwnd, NULL, FALSE);
        } else if (wp == VK_RETURN) insert_row(cur);
        else if (wp == VK_ESCAPE) close_detail(hwnd);
        else if (wp == 'C' && GetKeyState(VK_CONTROL) < 0) copy_all(hwnd);
        return 0;
    case WM_GETDLGCODE:
        return DLGC_WANTARROWS;
    case WM_COMMAND:
        if (LOWORD(wp) == IDD_COPY) copy_all(hwnd);
        if (LOWORD(wp) == IDD_CLOSE) close_detail(hwnd);
        if (HIWORD(wp) == BN_CLICKED) SetFocus(hwnd);   /* las flechas siguen en las filas */
        return 0;
    case WM_CTLCOLORSTATIC: case WM_CTLCOLORBTN:
        return theme_ctlcolor(msg, wp, lp);
    case WM_DPICHANGED: {
        RECT *r = (RECT *)lp;
        SetWindowPos(hwnd, NULL, r->left, r->top, r->right - r->left, r->bottom - r->top, SWP_NOZORDER | SWP_NOACTIVATE);
        detail_fonts_changed();
        return 0;
    }
    case WM_CLOSE:
        close_detail(hwnd);
        return 0;
    case WM_DESTROY:
        g.detail = NULL;
        owner = 0;
        hot = cur = -1;
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

/* ajusta el alto al contenido sin salirse de la pantalla */
static void fit(HWND hwnd)
{
    measure(hwnd);
    RECT wr;
    GetWindowRect(hwnd, &wr);
    MONITORINFO mi = { sizeof mi };
    GetMonitorInfoW(MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST), &mi);
    int h = wanted_height(hwnd), w = wr.right - wr.left;
    int maxh = mi.rcWork.bottom - mi.rcWork.top;
    if (h > maxh) h = maxh;
    int y = wr.top;
    if (y + h > mi.rcWork.bottom) y = mi.rcWork.bottom - h;
    if (y < mi.rcWork.top) y = mi.rcWork.top;
    SetWindowPos(hwnd, NULL, wr.left, y, w, h, SWP_NOZORDER | SWP_NOACTIVATE);
    layout(hwnd);
}

void detail_fonts_changed(void)
{
    if (!g.detail) return;
    set_font_tree(g.detail, g.font_ui);
    RECT wr;
    GetWindowRect(g.detail, &wr);
    SetWindowPos(g.detail, NULL, 0, 0, WIDTH, wr.bottom - wr.top, SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOMOVE);
    fit(g.detail);
}

void detail_theme(void)
{
    if (g.detail) InvalidateRect(g.detail, NULL, TRUE);
}

/* muestra la ficha d (de owner_id), junto a la ventana beside la primera vez */
void detail_show(const Detail *d, int owner_id, HWND beside, int activate)
{
    /* la ficha pertenece a la ventana de origen: si cambia de dueño, se abre de nuevo junto al otro */
    if (g.detail && owner != owner_id) DestroyWindow(g.detail);
    det = *d;
    owner = owner_id;
    hot = cur = -1;
    if (g.detail) {
        detail_relabel();
        fit(g.detail);
        InvalidateRect(g.detail, NULL, FALSE);
        if (IsIconic(g.detail)) ShowWindow(g.detail, SW_RESTORE);
        if (activate) SetForegroundWindow(g.detail);
        return;
    }
    static int registered;
    if (!registered) {
        WNDCLASSEXW wc = { sizeof wc };
        wc.style = CS_HREDRAW | CS_VREDRAW;
        wc.lpfnWndProc = detail_proc;
        wc.hInstance = g.inst;
        wc.hCursor = LoadCursorW(NULL, (LPCWSTR)IDC_ARROW);
        wc.lpszClassName = L"AmazingCalcDetail";
        wc.hIcon = LoadIconW(g.inst, MAKEINTRESOURCEW(1));
        RegisterClassExW(&wc);
        registered = 1;
    }
    /* al lado derecho de la ventana de origen; a la izquierda si no cabe */
    RECT nr = { 0, 0, 0, 0 };
    if (beside) GetWindowRect(beside, &nr);
    MONITORINFO mi = { sizeof mi };
    GetMonitorInfoW(MonitorFromWindow(beside ? beside : g.main, MONITOR_DEFAULTTONEAREST), &mi);
    int w = WIDTH, x = nr.right + S(6), y = nr.top;
    if (x + w > mi.rcWork.right) x = nr.left - w - S(6);
    if (x < mi.rcWork.left) x = mi.rcWork.right - w;
    if (y < mi.rcWork.top) y = mi.rcWork.top;
    HWND h = CreateWindowExW(WS_EX_DLGMODALFRAME, L"AmazingCalcDetail", L"", WS_POPUP | WS_CAPTION | WS_SYSMENU,
                             x, y, w, S(500), beside ? beside : g.main, NULL, g.inst, NULL);
    if (!h) return;
    theme_apply(h);
    detail_relabel();
    fit(h);
    ShowWindow(h, activate ? SW_SHOW : SW_SHOWNOACTIVATE);
}
