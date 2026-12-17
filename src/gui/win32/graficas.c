/* graficas.c — ventana de gráficas de funciones (Win32, dibujo con GDI+).
 *
 * A la izquierda, hasta cuatro funciones de x (y1 a y4) con su color, la vista (x e y desde y
 * hasta), el modelo A·f(B·x + C) + D y el análisis de la función elegida. A la derecha, el plano
 * cartesiano: rueda del ratón para acercar o alejar (Mayús: sólo x; Ctrl: sólo y), arrastrar para
 * mover, doble clic para la vista inicial. Al pasar el ratón se ven x e y de cada curva.
 * Las escalas, el muestreo y el análisis están en ../common/graficas.c, compartidos con Linux. */
#include "gui.h"

#include <objidl.h>   /* PROPID: gui.h usa WIN32_LEAN_AND_MEAN */
#include <gdiplus.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#include "graficas.h"

enum {
    IDG_SWATCH0 = 100, IDG_SHOW0 = 110, IDG_EXPR0 = 120, IDG_ERROR = 130,
    IDG_UNIT_LABEL, IDG_UNIT, IDG_XLABEL, IDG_X0, IDG_X1, IDG_YLABEL, IDG_Y0, IDG_Y1, IDG_AUTOY,
    IDG_RESET, IDG_COPY,
    IDG_MODEL_LABEL, IDG_MODEL_FN, IDG_MA_LABEL, IDG_MA, IDG_MB_LABEL, IDG_MB, IDG_MC_LABEL, IDG_MC, IDG_MD_LABEL, IDG_MD,
    IDG_MODEL_USE,
    IDG_AN_LABEL, IDG_AN_FN, IDG_ANALYSIS, IDG_PLOT, IDG_HINT, IDG_AXNAMES
};
#define TIMER_ANALYSIS 1

/* lo que se conserva al cerrar la ventana */
static char      g_expr[GRAPH_NF][256] = { "sin(x)", "cos(x)", "", "" };
static int       g_show[GRAPH_NF] = { 1, 1, 1, 1 };
static int       g_deg = -1;        /* -1: aún no elegido (se toma el modo de ángulo de la calculadora) */
static int       g_axnames = 1;   /* rótulos x, -x, y, -y en los extremos de los ejes */
static int       g_auto = 1, g_an = 0, g_model_fn = 0;
static GraphView g_view;
static char      g_model[4][48] = { "1", "1", "0", "0" };

static CalcFn   *fn[GRAPH_NF];
static char      fn_err[GRAPH_NF][200];
static HWND w_swatch[GRAPH_NF], w_show[GRAPH_NF], w_expr[GRAPH_NF], w_error;
static HWND w_unit_label, w_unit, w_xlabel, w_x0, w_x1, w_ylabel, w_y0, w_y1, w_autoy, w_axnames, w_reset, w_copy;
static HWND w_model_label, w_model_fn, w_m_label[4], w_m[4], w_model_use;
static HWND w_an_label, w_an_fn, w_analysis, w_plot, w_hint;
static HBRUSH br_color[GRAPH_NF];
static int building;

static ULONG_PTR gdip_token;
static int       gdip_ok;

/* cursor y arrastre sobre la gráfica */
static int  mouse_in, mouse_x, mouse_y, dragging, drag_x, drag_y;

static HWND child(HWND parent, const wchar_t *cls, DWORD style, int id, DWORD ex)
{
    return CreateWindowExW(ex, cls, L"", WS_CHILD | WS_VISIBLE | style, 0, 0, 0, 0, parent,
                           (HMENU)(INT_PTR)id, g.inst, NULL);
}

static void set_text_u8(HWND h, const char *s)
{
    wchar_t *w = u8_to_w(s), old[4000];
    GetWindowTextW(h, old, 4000);
    if (w && wcscmp(old, w) != 0) SetWindowTextW(h, w);
    free(w);
}

static void get_text_u8(HWND h, char *out, size_t sz)
{
    char *s = window_text_u8(h);
    snprintf(out, sz, "%s", s ? s : "");
    free(s);
}

static AngleMode angle(void) { return g_deg ? ANG_DEG : ANG_RAD; }

/* ---------- funciones y vista ---------- */

static void compile_all(void)
{
    for (int i = 0; i < GRAPH_NF; i++) {
        calc_fn_free(fn[i]);
        fn[i] = NULL;
        fn_err[i][0] = '\0';
        const char *s = g_expr[i];
        while (*s == ' ') s++;
        if (!*s) continue;
        fn[i] = calc_fn_compile(g.calc, g_expr[i], angle(), fn_err[i], sizeof fn_err[i]);
    }
    char b[600] = "";
    size_t len = 0;
    for (int i = 0; i < GRAPH_NF; i++)
        if (fn_err[i][0] && len < sizeof b) len += (size_t)snprintf(b + len, sizeof b - len, "%sy%d: %s", len ? "\n" : "", i + 1, fn_err[i]);
    set_text_u8(w_error, b);
}

static void auto_y(void)
{
    CalcFn *list[GRAPH_NF];
    int n = 0;
    for (int i = 0; i < GRAPH_NF; i++) if (fn[i] && g_show[i]) list[n++] = fn[i];
    if (n) graph_auto_y(g.calc, list, n, &g_view);
}

/* escribe la vista en sus cuadros */
static void show_view(void)
{
    char b[80];
    building = 1;
    double v[4] = { g_view.x0, g_view.x1, g_view.y0, g_view.y1 };
    HWND h[4] = { w_x0, w_x1, w_y0, w_y1 };
    for (int i = 0; i < 4; i++) {
        if (i < 2 && !g_deg) {   /* en radianes, como múltiplo de π si lo es */
            char t[64];
            graph_x_text(v[i], 0, t, sizeof t);
            char *approx = strstr(t, " ≈");
            if (approx) {
                *approx = '\0';
                char *pi = strstr(t, "π");   /* "3π/2" -> "3pi/2", que se puede volver a leer */
                if (pi) {
                    char r[64];
                    snprintf(r, sizeof r, "%.*spi%s", (int)(pi - t), t, pi + strlen("π"));
                    snprintf(b, sizeof b, "%s", r);
                } else snprintf(b, sizeof b, "%s", t);
            } else graph_num(v[i], b, sizeof b);
        } else graph_num(v[i], b, sizeof b);
        set_text_u8(h[i], b);
    }
    SendMessageW(w_autoy, BM_SETCHECK, g_auto ? BST_CHECKED : BST_UNCHECKED, 0);
    EnableWindow(w_y0, !g_auto);
    EnableWindow(w_y1, !g_auto);
    building = 0;
}

static void schedule_analysis(void)
{
    if (g.graphs) SetTimer(g.graphs, TIMER_ANALYSIS, 250, NULL);
}

static void analyze(void)
{
    char out[3000];
    int i = g_an;
    if (fn[i]) {
        graph_analyze(g.calc, fn[i], &g_view, out, sizeof out);
    } else if (fn_err[i][0]) {
        snprintf(out, sizeof out, "%s", fn_err[i]);
    } else {
        snprintf(out, sizeof out, T("Escriba una función en y%d para ver su análisis."), i + 1);
    }
    /* el cuadro de varias líneas necesita \r\n */
    char crlf[6000];
    size_t n = 0;
    for (const char *p = out; *p && n + 3 < sizeof crlf; p++) {
        if (*p == '\n') crlf[n++] = '\r';
        crlf[n++] = *p;
    }
    crlf[n] = '\0';
    set_text_u8(w_analysis, crlf);
}

/* cambió algo: vuelve a dibujar y, poco después, a analizar */
static void changed(int view_from_auto)
{
    if (view_from_auto && g_auto) auto_y();
    show_view();
    if (w_plot) InvalidateRect(w_plot, NULL, FALSE);
    schedule_analysis();
}

static void reset_view(void)
{
    graph_view_default(&g_view, g_deg);
    g_auto = 1;
    changed(1);
}

/* lee un cuadro de la vista; 0 si no es un número */
static int read_num(HWND h, double *v)
{
    char b[128];
    get_text_u8(h, b, sizeof b);
    return graph_parse(g.calc, b, v);
}

static void read_view(void)
{
    double x0, x1, y0, y1;
    if (read_num(w_x0, &x0) && read_num(w_x1, &x1) && x1 > x0 && x1 - x0 < 1e9) {
        g_view.x0 = x0;
        g_view.x1 = x1;
    }
    if (!g_auto && read_num(w_y0, &y0) && read_num(w_y1, &y1) && y1 > y0 && y1 - y0 < 1e9) {
        g_view.y0 = y0;
        g_view.y1 = y1;
    }
    if (g_auto) auto_y();
    if (w_plot) InvalidateRect(w_plot, NULL, FALSE);
    schedule_analysis();
}

/* ---------- dibujo ---------- */

static ARGB argb(unsigned rgb, int alpha) { return ((ARGB)alpha << 24) | (rgb & 0xffffff); }

static void line(GpGraphics *gr, GpPen *p, double x0, double y0, double x1, double y1)
{
    GdipDrawLine(gr, p, (REAL)x0, (REAL)y0, (REAL)x1, (REAL)y1);
}

static void text_at(HDC dc, int x, int y, const char *s, UINT align)
{
    wchar_t *w = u8_to_w(s);
    if (!w) return;
    SetTextAlign(dc, align);
    TextOutW(dc, x, y, w, (int)wcslen(w));
    free(w);
}

static void paint_plot(HDC dc, int W, int H)
{
    RECT all = { 0, 0, W, H };
    HBRUSH bg = CreateSolidBrush(TC(g.th->panel));
    FillRect(dc, &all, bg);
    DeleteObject(bg);
    if (W < 20 || H < 20) return;

    GraphTick xt[80], yt[80];
    int nx = graph_ticks(g_view.x0, g_view.x1, W, g_deg ? GAX_DEG : GAX_PI, xt, 80);
    int ny = graph_ticks(g_view.y0, g_view.y1, H, GAX_NUM, yt, 80);
    double ax = graph_py(&g_view, H, 0), ay = graph_px(&g_view, W, 0);   /* dónde quedan los ejes */
    GraphCurve cv[GRAPH_NF];
    memset(cv, 0, sizeof cv);

    GpGraphics *gr = NULL;
    if (gdip_ok && GdipCreateFromHDC(dc, &gr) == Ok) {
        GdipSetSmoothingMode(gr, SmoothingModeAntiAlias);
        GpPen *grid = NULL, *axis = NULL;
        GdipCreatePen1(argb(g.th->border, 255), 1.0f, UnitPixel, &grid);
        GdipCreatePen1(argb(g.th->text, 200), 1.4f * (REAL)g.dpi / 96, UnitPixel, &axis);
        for (int i = 0; i < nx; i++) { double x = floor(graph_px(&g_view, W, xt[i].v)) + 0.5; line(gr, grid, x, 0, x, H); }
        for (int i = 0; i < ny; i++) { double y = floor(graph_py(&g_view, H, yt[i].v)) + 0.5; line(gr, grid, 0, y, W, y); }
        if (ax >= 0 && ax <= H) line(gr, axis, 0, ax, W, ax);
        if (ay >= 0 && ay <= W) line(gr, axis, ay, 0, ay, H);

        for (int f = 0; f < GRAPH_NF; f++) {
            if (!fn[f] || !g_show[f]) continue;
            if (!graph_sample(g.calc, fn[f], &g_view, W, H, &cv[f])) continue;
            GpPen *dash = NULL, *pen = NULL;
            GdipCreatePen1(argb(GRAPH_COLORS[f], 150), 1.0f * (REAL)g.dpi / 96, UnitPixel, &dash);
            GdipSetPenDashStyle(dash, DashStyleDash);
            for (int a = 0; a < cv[f].nasym; a++) {
                double x = graph_px(&g_view, W, cv[f].asym[a]);
                line(gr, dash, x, 0, x, H);
            }
            GdipDeletePen(dash);
            GdipCreatePen1(argb(GRAPH_COLORS[f], 255), 2.2f * (REAL)g.dpi / 96, UnitPixel, &pen);
            GdipSetPenLineJoin(pen, LineJoinRound);
            for (int s = 0; s < cv[f].nseg; s++) {
                int a = cv[f].seg[s], b = s + 1 < cv[f].nseg ? cv[f].seg[s + 1] : cv[f].n;
                if (b - a >= 2) GdipDrawLines(gr, pen, (GpPointF *)(cv[f].pt + a), b - a);
            }
            GdipDeletePen(pen);
        }
        /* el cursor: línea vertical y un punto sobre cada curva */
        if (mouse_in && !dragging) {
            GpPen *cur = NULL;
            GdipCreatePen1(argb(g.th->dim, 160), 1.0f, UnitPixel, &cur);
            GdipSetPenDashStyle(cur, DashStyleDot);
            line(gr, cur, mouse_x + 0.5, 0, mouse_x + 0.5, H);
            GdipDeletePen(cur);
            double x = graph_ux(&g_view, W, mouse_x);
            for (int f = 0; f < GRAPH_NF; f++) {
                cnum y;
                if (!fn[f] || !g_show[f] || !calc_fn_eval(g.calc, fn[f], x, &y)) continue;
                double py = graph_py(&g_view, H, y), r = 4.0 * g.dpi / 96;
                if (py < -r || py > H + r) continue;
                GpSolidFill *b = NULL;
                GdipCreateSolidFill(argb(GRAPH_COLORS[f], 255), &b);
                GdipFillEllipse(gr, (GpBrush *)b, (REAL)(mouse_x - r), (REAL)(py - r), (REAL)(2 * r), (REAL)(2 * r));
                GdipDeleteBrush((GpBrush *)b);
            }
        }
        GdipDeletePen(grid);
        GdipDeletePen(axis);
        GdipDeleteGraphics(gr);
    }

    /* rótulos de los ejes: junto al eje si se ve, si no en el borde */
    SetBkMode(dc, OPAQUE);   /* con el fondo del panel: se leen sobre la cuadrícula y las curvas */
    SetBkColor(dc, TC(g.th->panel));
    HGDIOBJ oldf = SelectObject(dc, g.font_ui);
    TEXTMETRICW tm;
    GetTextMetricsW(dc, &tm);
    int th = tm.tmHeight, pad = S(4);
    SetTextColor(dc, TC(g.th->dim));
    int ly = ax >= 0 && ax <= H - th - pad ? (int)ax + pad : ax > H - th - pad ? H - th - pad : pad;
    for (int i = 0; i < nx; i++) {
        if (fabs(xt[i].v) < 1e-12 && ay >= 0 && ay <= W) continue;   /* el 0 ya lo marca el otro eje */
        int x = (int)graph_px(&g_view, W, xt[i].v);
        wchar_t *w = u8_to_w(xt[i].label);
        SIZE sz = { 0, 0 };
        if (w) GetTextExtentPoint32W(dc, w, (int)wcslen(w), &sz);
        free(w);
        if (x - sz.cx / 2 < 2 || x + sz.cx / 2 > W - 2) continue;   /* no cabe entero en el borde */
        text_at(dc, x, ly, xt[i].label, TA_CENTER | TA_TOP);
    }
    /* a la izquierda del eje y; si el eje está fuera o muy cerca del borde izquierdo, en el borde */
    int lx = ay < S(40) ? pad : ay > W ? W - pad : (int)ay - pad;
    UINT lalign = ay < S(40) ? TA_LEFT : TA_RIGHT;
    for (int i = 0; i < ny; i++) {
        int y = (int)graph_py(&g_view, H, yt[i].v);
        if (y < th / 2 || y > H - th / 2) continue;
        if (fabs(yt[i].v) < 1e-12) {
            if (ay >= S(40) && ay <= W && ax >= 0 && ax <= H) text_at(dc, (int)ay - pad, (int)ax + pad, "0", TA_RIGHT | TA_TOP);
            continue;
        }
        text_at(dc, lx, y - th / 2, yt[i].label, lalign | TA_TOP);
    }

    /* nombres de los ejes en sus extremos: x y -x sobre el eje x, y y -y a la derecha del eje y
     * (si un eje queda fuera de la vista, en el borde más cercano) */
    if (g_axnames) {
        SelectObject(dc, g.font_button);
        GetTextMetricsW(dc, &tm);
        int nh = tm.tmHeight, m = S(6);
        int yx = ax < nh + 2 * m ? nh + m : ax > H ? H - m : (int)ax - m;   /* línea base de x y -x */
        int xy = ay < 0 ? m : ay > W - S(40) ? W - S(40) : (int)ay + m;    /* borde izquierdo de y y -y */
        SetTextColor(dc, TC(g.th->text));
        text_at(dc, W - m, yx - nh, "x", TA_RIGHT | TA_TOP);
        text_at(dc, m, yx - nh, "-x", TA_LEFT | TA_TOP);
        text_at(dc, xy, m, "y", TA_LEFT | TA_TOP);
        text_at(dc, xy, H - m - nh, "-y", TA_LEFT | TA_TOP);
        SelectObject(dc, g.font_ui);
    }

    /* x e y bajo el cursor */
    SetBkMode(dc, TRANSPARENT);
    if (mouse_in && !dragging) {
        double x = graph_ux(&g_view, W, mouse_x);
        char lines[GRAPH_NF + 1][96], b[64];
        unsigned colors[GRAPH_NF + 1];
        int n = 0, wmax = 0;
        graph_x_text(x, g_deg, b, sizeof b);
        snprintf(lines[n], sizeof lines[n], "x = %s", b);
        colors[n++] = g.th->text;
        for (int f = 0; f < GRAPH_NF; f++) {
            cnum y;
            if (!fn[f] || !g_show[f]) continue;
            if (calc_fn_eval(g.calc, fn[f], x, &y)) graph_num(y, b, sizeof b);
            else snprintf(b, sizeof b, "%s", T("sin valor"));
            snprintf(lines[n], sizeof lines[n], "y%d = %s", f + 1, b);
            colors[n++] = GRAPH_COLORS[f];
        }
        for (int i = 0; i < n; i++) {
            wchar_t *w = u8_to_w(lines[i]);
            SIZE sz = { 0, 0 };
            if (w) GetTextExtentPoint32W(dc, w, (int)wcslen(w), &sz);
            free(w);
            if (sz.cx > wmax) wmax = sz.cx;
        }
        RECT box = { S(8), S(8), S(8) + wmax + 2 * S(8), S(8) + n * th + 2 * S(6) };
        if (mouse_x < box.right + S(20) && mouse_y < box.bottom + S(20)) OffsetRect(&box, W - S(8) - box.right, 0);   /* no tapa el cursor */
        HBRUSH bb = CreateSolidBrush(TC(g.th->back)), fb = CreateSolidBrush(TC(g.th->border));
        FillRect(dc, &box, bb);
        FrameRect(dc, &box, fb);
        DeleteObject(bb);
        DeleteObject(fb);
        for (int i = 0; i < n; i++) {
            SetTextColor(dc, TC(colors[i]));
            text_at(dc, box.left + S(8), box.top + S(6) + i * th, lines[i], TA_LEFT | TA_TOP);
        }
    }
    SelectObject(dc, oldf);
    for (int f = 0; f < GRAPH_NF; f++) graph_curve_free(&cv[f]);
}

/* dibuja en un mapa de bits (sin parpadeo) */
static HBITMAP render(HDC ref, int W, int H)
{
    HDC mem = CreateCompatibleDC(ref);
    HBITMAP bmp = CreateCompatibleBitmap(ref, W > 0 ? W : 1, H > 0 ? H : 1);
    HGDIOBJ old = SelectObject(mem, bmp);
    paint_plot(mem, W, H);
    SelectObject(mem, old);
    DeleteDC(mem);
    return bmp;
}

static void copy_image(void)
{
    RECT r;
    GetClientRect(w_plot, &r);
    HDC dc = GetDC(w_plot);
    int keep = mouse_in;
    mouse_in = 0;   /* sin el cursor */
    HBITMAP bmp = render(dc, r.right, r.bottom);
    mouse_in = keep;
    ReleaseDC(w_plot, dc);
    if (OpenClipboard(g.graphs)) {
        EmptyClipboard();
        if (SetClipboardData(CF_BITMAP, bmp)) bmp = NULL;   /* ahora es del portapapeles */
        CloseClipboard();
        app_note(T("Gráfica copiada al portapapeles como imagen."), 0);
    }
    if (bmp) DeleteObject(bmp);
}

static LRESULT CALLBACK plot_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    RECT rc;
    GetClientRect(hwnd, &rc);
    int W = rc.right, H = rc.bottom;
    switch (msg) {
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(hwnd, &ps);
        HBITMAP bmp = render(dc, W, H);
        HDC mem = CreateCompatibleDC(dc);
        HGDIOBJ old = SelectObject(mem, bmp);
        BitBlt(dc, 0, 0, W, H, mem, 0, 0, SRCCOPY);
        SelectObject(mem, old);
        DeleteDC(mem);
        DeleteObject(bmp);
        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_MOUSEMOVE: {
        int x = (short)LOWORD(lp), y = (short)HIWORD(lp);
        if (!mouse_in) {
            TRACKMOUSEEVENT t = { sizeof t, TME_LEAVE, hwnd, 0 };
            TrackMouseEvent(&t);
            mouse_in = 1;
        }
        if (dragging) {
            graph_pan(&g_view, x - drag_x, y - drag_y, W, H);
            if (y != drag_y) g_auto = 0;
            drag_x = x;
            drag_y = y;
            changed(0);
        }
        mouse_x = x;
        mouse_y = y;
        InvalidateRect(hwnd, NULL, FALSE);
        return 0;
    }
    case WM_MOUSELEAVE:
        mouse_in = 0;
        InvalidateRect(hwnd, NULL, FALSE);
        return 0;
    case WM_LBUTTONDOWN:
        SetFocus(hwnd);
        SetCapture(hwnd);
        dragging = 1;
        drag_x = (short)LOWORD(lp);
        drag_y = (short)HIWORD(lp);
        SetCursor(LoadCursorW(NULL, (LPCWSTR)IDC_SIZEALL));
        return 0;
    case WM_LBUTTONUP:
        if (dragging) { dragging = 0; ReleaseCapture(); InvalidateRect(hwnd, NULL, FALSE); }
        return 0;
    case WM_CAPTURECHANGED:
        dragging = 0;
        return 0;
    case WM_LBUTTONDBLCLK:
        reset_view();
        return 0;
    case WM_SETCURSOR:
        if (LOWORD(lp) == HTCLIENT) {
            SetCursor(LoadCursorW(NULL, (LPCWSTR)(dragging ? IDC_SIZEALL : IDC_CROSS)));
            return TRUE;
        }
        break;
    case WM_MOUSEWHEEL: {
        POINT p = { (short)LOWORD(lp), (short)HIWORD(lp) };
        ScreenToClient(hwnd, &p);
        double factor = GET_WHEEL_DELTA_WPARAM(wp) > 0 ? 0.8 : 1.25, fx = (double)p.x / W, fy = (double)p.y / H;
        WORD keys = GET_KEYSTATE_WPARAM(wp);
        if (keys & MK_SHIFT) graph_zoom_axis(&g_view, 1, fx, factor);
        else if (keys & MK_CONTROL) { graph_zoom_axis(&g_view, 0, fy, factor); g_auto = 0; }
        else { graph_zoom(&g_view, fx, fy, factor); g_auto = 0; }
        changed(1);
        return 0;
    }
    case WM_KEYDOWN: {   /* flechas: mover; + y -: acercar y alejar */
        int dx = wp == VK_LEFT ? W / 10 : wp == VK_RIGHT ? -W / 10 : 0, dy = wp == VK_UP ? H / 10 : wp == VK_DOWN ? -H / 10 : 0;
        if (dx || dy) { graph_pan(&g_view, dx, dy, W, H); if (dy) g_auto = 0; changed(1); return 0; }
        if (wp == VK_ADD || wp == VK_OEM_PLUS) { graph_zoom(&g_view, 0.5, 0.5, 0.8); g_auto = 0; changed(1); return 0; }
        if (wp == VK_SUBTRACT || wp == VK_OEM_MINUS) { graph_zoom(&g_view, 0.5, 0.5, 1.25); g_auto = 0; changed(1); return 0; }
        break;
    }
    case WM_GETDLGCODE:
        return DLGC_WANTARROWS | DLGC_WANTCHARS;
    case WM_SETFOCUS: case WM_KILLFOCUS:
        InvalidateRect(GetParent(hwnd), NULL, FALSE);   /* el borde de foco */
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

/* ---------- ventana ---------- */

static void layout(HWND hwnd)
{
    RECT rc;
    GetClientRect(hwnd, &rc);
    int m = S(12), h = S(25), PW = S(340), x = m, y = m, gap = S(6);
    for (int i = 0; i < GRAPH_NF; i++) {
        MoveWindow(w_swatch[i], x, y + S(5), S(14), h - S(10), TRUE);
        MoveWindow(w_show[i], x + S(20), y, S(48), h, TRUE);
        MoveWindow(w_expr[i], x + S(70), y, PW - S(70), h, TRUE);
        y += h + gap;
    }
    int eh = fn_err[0][0] || fn_err[1][0] || fn_err[2][0] || fn_err[3][0] ? S(34) : 0;
    MoveWindow(w_error, x, y, PW, eh, TRUE);
    y += eh + S(6);
    MoveWindow(w_unit_label, x, y, S(90), h, TRUE);
    MoveWindow(w_unit, x + S(90), y, S(140), S(200), TRUE);
    y += h + gap;
    int fw = (PW - S(90) - S(8)) / 2;
    MoveWindow(w_xlabel, x, y, S(90), h, TRUE);
    MoveWindow(w_x0, x + S(90), y, fw, h, TRUE);
    MoveWindow(w_x1, x + S(98) + fw, y, fw, h, TRUE);
    y += h + gap;
    MoveWindow(w_ylabel, x, y, S(90), h, TRUE);
    MoveWindow(w_y0, x + S(90), y, fw, h, TRUE);
    MoveWindow(w_y1, x + S(98) + fw, y, fw, h, TRUE);
    y += h + gap;
    MoveWindow(w_autoy, x + S(90), y, PW - S(90), h, TRUE);
    y += h + gap;
    MoveWindow(w_axnames, x + S(90), y, PW - S(90), h, TRUE);
    y += h + gap;
    int bw = (PW - S(8)) / 2;
    MoveWindow(w_reset, x, y, bw, S(30), TRUE);
    MoveWindow(w_copy, x + bw + S(8), y, bw, S(30), TRUE);
    y += S(30) + S(14);
    MoveWindow(w_model_label, x, y, PW, S(20), TRUE);
    y += S(22);
    int cw = S(62), lw = S(18), mx = x + cw + S(6), mw = (PW - cw - S(6) - 4 * lw) / 4;
    MoveWindow(w_model_fn, x, y, cw, S(200), TRUE);
    for (int i = 0; i < 4; i++) {
        MoveWindow(w_m_label[i], mx, y, lw, h, TRUE);
        MoveWindow(w_m[i], mx + lw, y, mw - S(3), h, TRUE);
        mx += lw + mw;
    }
    y += h + gap;
    MoveWindow(w_model_use, x, y, PW, S(28), TRUE);
    y += S(28) + S(14);
    MoveWindow(w_an_label, x, y, S(90), h, TRUE);
    MoveWindow(w_an_fn, x + S(90), y, S(80), S(200), TRUE);
    y += h + gap;
    int hint = S(36);
    MoveWindow(w_analysis, x, y, PW, rc.bottom - m - y > S(60) ? rc.bottom - m - y : S(60), TRUE);
    int px = x + PW + m;
    MoveWindow(w_plot, px, m, rc.right - px - m, rc.bottom - 2 * m - hint, TRUE);
    MoveWindow(w_hint, px, rc.bottom - m - hint + S(4), rc.right - px - m, hint - S(4), TRUE);
}

void graphs_fonts_changed(void)
{
    if (!g.graphs) return;
    set_font_tree(g.graphs, g.font_ui);
    SendMessageW(w_analysis, WM_SETFONT, (WPARAM)g.font_ui, TRUE);
    layout(g.graphs);
    InvalidateRect(w_plot, NULL, FALSE);
}

void graphs_theme(void)
{
    if (g.graphs) InvalidateRect(g.graphs, NULL, TRUE);
}

void graphs_relabel(void)
{
    if (!g.graphs) return;
    SetWindowTextW(g.graphs, TW("Gráficas de funciones — AmazingCalc"));
    for (int i = 0; i < GRAPH_NF; i++) {
        wchar_t t[16];
        _snwprintf(t, 16, L"y&%d =", i + 1);
        t[15] = 0;
        SetWindowTextW(w_show[i], t);
    }
    SetWindowTextW(w_unit_label, TW("Unidad de x:"));
    building = 1;
    SendMessageW(w_unit, CB_RESETCONTENT, 0, 0);
    SendMessageW(w_unit, CB_ADDSTRING, 0, (LPARAM)TW("Radianes"));
    SendMessageW(w_unit, CB_ADDSTRING, 0, (LPARAM)TW("Grados"));
    SendMessageW(w_unit, CB_SETCURSEL, (WPARAM)g_deg, 0);
    building = 0;
    SetWindowTextW(w_xlabel, TW("x desde, hasta:"));
    SetWindowTextW(w_ylabel, TW("y desde, hasta:"));
    SetWindowTextW(w_autoy, TW("y &automática (según las funciones)"));
    SetWindowTextW(w_axnames, TW("Nom&bres de los ejes (x, -x, y, -y)"));
    SetWindowTextW(w_reset, TW("&Vista inicial"));
    SetWindowTextW(w_copy, TW("&Copiar imagen"));
    SetWindowTextW(w_model_label, TW("Modelo:  y = A·f(B·x + C) + D"));
    SetWindowTextW(w_model_use, TW("&Poner el modelo en y1"));
    SetWindowTextW(w_an_label, TW("A&nalizar:"));
    SetWindowTextW(w_hint, TW("Rueda: acercar o alejar (Mayús: sólo x; Ctrl: sólo y) · Arrastrar: mover · "
                              "Doble clic: vista inicial · Las funciones usan x y lo definido en la calculadora."));
    compile_all();   /* los errores, en el idioma nuevo */
    analyze();
}

static void read_expr(int i)
{
    get_text_u8(w_expr[i], g_expr[i], sizeof g_expr[i]);
    compile_all();
    layout(g.graphs);
    changed(1);
}

static LRESULT CALLBACK graphs_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_CREATE: {
        g.graphs = hwnd;
        building = 1;
        for (int i = 0; i < GRAPH_NF; i++) {
            if (!br_color[i]) br_color[i] = CreateSolidBrush(TC(GRAPH_COLORS[i]));
            w_swatch[i] = child(hwnd, L"STATIC", 0, IDG_SWATCH0 + i, 0);
            w_show[i] = child(hwnd, L"BUTTON", WS_TABSTOP | BS_AUTOCHECKBOX, IDG_SHOW0 + i, 0);
            SendMessageW(w_show[i], BM_SETCHECK, g_show[i] ? BST_CHECKED : BST_UNCHECKED, 0);
            w_expr[i] = child(hwnd, L"EDIT", WS_TABSTOP | ES_AUTOHSCROLL, IDG_EXPR0 + i, WS_EX_CLIENTEDGE);
            set_text_u8(w_expr[i], g_expr[i]);
        }
        w_error = child(hwnd, L"STATIC", SS_NOPREFIX, IDG_ERROR, 0);
        w_unit_label = child(hwnd, L"STATIC", SS_CENTERIMAGE, IDG_UNIT_LABEL, 0);
        w_unit = child(hwnd, L"COMBOBOX", WS_TABSTOP | CBS_DROPDOWNLIST, IDG_UNIT, 0);
        w_xlabel = child(hwnd, L"STATIC", SS_CENTERIMAGE, IDG_XLABEL, 0);
        w_x0 = child(hwnd, L"EDIT", WS_TABSTOP | ES_AUTOHSCROLL, IDG_X0, WS_EX_CLIENTEDGE);
        w_x1 = child(hwnd, L"EDIT", WS_TABSTOP | ES_AUTOHSCROLL, IDG_X1, WS_EX_CLIENTEDGE);
        w_ylabel = child(hwnd, L"STATIC", SS_CENTERIMAGE, IDG_YLABEL, 0);
        w_y0 = child(hwnd, L"EDIT", WS_TABSTOP | ES_AUTOHSCROLL, IDG_Y0, WS_EX_CLIENTEDGE);
        w_y1 = child(hwnd, L"EDIT", WS_TABSTOP | ES_AUTOHSCROLL, IDG_Y1, WS_EX_CLIENTEDGE);
        w_autoy = child(hwnd, L"BUTTON", WS_TABSTOP | BS_AUTOCHECKBOX, IDG_AUTOY, 0);
        w_axnames = child(hwnd, L"BUTTON", WS_TABSTOP | BS_AUTOCHECKBOX, IDG_AXNAMES, 0);
        SendMessageW(w_axnames, BM_SETCHECK, g_axnames ? BST_CHECKED : BST_UNCHECKED, 0);
        w_reset = child(hwnd, L"BUTTON", WS_TABSTOP, IDG_RESET, 0);
        w_copy = child(hwnd, L"BUTTON", WS_TABSTOP, IDG_COPY, 0);
        w_model_label = child(hwnd, L"STATIC", SS_NOPREFIX, IDG_MODEL_LABEL, 0);
        w_model_fn = child(hwnd, L"COMBOBOX", WS_TABSTOP | CBS_DROPDOWNLIST, IDG_MODEL_FN, 0);
        static const wchar_t *const FNS[] = { L"sin", L"cos", L"tan" };
        for (int i = 0; i < 3; i++) SendMessageW(w_model_fn, CB_ADDSTRING, 0, (LPARAM)FNS[i]);
        SendMessageW(w_model_fn, CB_SETCURSEL, (WPARAM)g_model_fn, 0);
        static const wchar_t *const ML[] = { L"A", L"B", L"C", L"D" };
        for (int i = 0; i < 4; i++) {
            w_m_label[i] = child(hwnd, L"STATIC", SS_CENTERIMAGE | SS_CENTER, IDG_MA_LABEL + 2 * i, 0);
            SetWindowTextW(w_m_label[i], ML[i]);
            w_m[i] = child(hwnd, L"EDIT", WS_TABSTOP | ES_AUTOHSCROLL, IDG_MA + 2 * i, WS_EX_CLIENTEDGE);
            set_text_u8(w_m[i], g_model[i]);
        }
        w_model_use = child(hwnd, L"BUTTON", WS_TABSTOP, IDG_MODEL_USE, 0);
        w_an_label = child(hwnd, L"STATIC", SS_CENTERIMAGE, IDG_AN_LABEL, 0);
        w_an_fn = child(hwnd, L"COMBOBOX", WS_TABSTOP | CBS_DROPDOWNLIST, IDG_AN_FN, 0);
        for (int i = 0; i < GRAPH_NF; i++) {
            wchar_t t[8];
            _snwprintf(t, 8, L"y%d", i + 1);
            t[7] = 0;
            SendMessageW(w_an_fn, CB_ADDSTRING, 0, (LPARAM)t);
        }
        SendMessageW(w_an_fn, CB_SETCURSEL, (WPARAM)g_an, 0);
        w_analysis = child(hwnd, L"EDIT", WS_TABSTOP | ES_MULTILINE | ES_READONLY | WS_VSCROLL | ES_AUTOVSCROLL, IDG_ANALYSIS, WS_EX_CLIENTEDGE);
        w_plot = child(hwnd, L"AmazingCalcPlot", WS_TABSTOP, IDG_PLOT, WS_EX_CLIENTEDGE);
        w_hint = child(hwnd, L"STATIC", SS_NOPREFIX, IDG_HINT, 0);
        for (int i = 0; i < GRAPH_NF; i++) {
            tr_tooltip(w_show[i], "Muestra u oculta esta curva.");
            tr_tooltip(w_expr[i], "Función de x, con todo lo de la calculadora: 2*sin(x - pi/4) + 1, x^2, f(x)...");
        }
        tr_tooltip(w_unit, "Unidad de x: radianes (marcas en múltiplos de π) o grados.");
        tr_tooltip(w_x0, "Primer valor de x que se ve.");
        tr_tooltip(w_x1, "Último valor de x que se ve.");
        tr_tooltip(w_y0, "Valor de y más bajo que se ve.");
        tr_tooltip(w_y1, "Valor de y más alto que se ve.");
        tr_tooltip(w_autoy, "Ajusta y a los valores de las funciones.");
        tr_tooltip(w_axnames, "Rotula los extremos de los ejes con x, -x, y y -y.");
        tr_tooltip(w_reset, "Vuelve a la vista inicial (también doble clic en la gráfica).");
        tr_tooltip(w_copy, "Copia la gráfica al portapapeles como imagen.");
        tr_tooltip(w_model_fn, "Función del modelo: seno, coseno o tangente.");
        tr_tooltip(w_m[0], "A: amplitud (estira en vertical).");
        tr_tooltip(w_m[1], "B: frecuencia angular (el período es 2π/B).");
        tr_tooltip(w_m[2], "C: desfase (el corrimiento horizontal es −C/B).");
        tr_tooltip(w_m[3], "D: línea media (sube o baja la curva).");
        tr_tooltip(w_model_use, "Escribe el modelo en y1 para graficarlo.");
        tr_tooltip(w_an_fn, "Curva que se analiza.");
        tr_tooltip(w_analysis, "Corte con el eje y, período, amplitud, línea media, desfase, máximos, mínimos, ceros y asíntotas.");
        tr_tooltip(w_plot, "Rueda: acercar o alejar (Mayús: sólo x; Ctrl: sólo y). Arrastrar: mover. Doble clic: vista inicial.");
        building = 0;
        compile_all();
        if (g_view.x1 <= g_view.x0 || g_view.deg != g_deg) graph_view_default(&g_view, g_deg);
        graphs_fonts_changed();
        graphs_relabel();
        changed(1);
        return 0;
    }
    case WM_SIZE:
        layout(hwnd);
        InvalidateRect(w_plot, NULL, FALSE);
        return 0;
    case WM_GETMINMAXINFO: {
        MINMAXINFO *mm = (MINMAXINFO *)lp;
        mm->ptMinTrackSize.x = S(760);
        mm->ptMinTrackSize.y = S(650);
        return 0;
    }
    case WM_TIMER:
        if (wp == TIMER_ANALYSIS) {
            KillTimer(hwnd, TIMER_ANALYSIS);
            analyze();
        }
        return 0;
    case WM_COMMAND: {
        int id = LOWORD(wp), code = HIWORD(wp);
        if (building) return 0;
        if (id >= IDG_EXPR0 && id < IDG_EXPR0 + GRAPH_NF) {
            if (code == EN_CHANGE) read_expr(id - IDG_EXPR0);
            return 0;
        }
        if (id >= IDG_SHOW0 && id < IDG_SHOW0 + GRAPH_NF) {
            int i = id - IDG_SHOW0;
            g_show[i] = SendMessageW(w_show[i], BM_GETCHECK, 0, 0) == BST_CHECKED;
            changed(1);
            return 0;
        }
        if (id == IDG_X0 || id == IDG_X1 || id == IDG_Y0 || id == IDG_Y1) {
            if (code == EN_CHANGE) read_view();
            else if (code == EN_KILLFOCUS) show_view();   /* lo que no se pudo leer vuelve a lo que se ve */
            return 0;
        }
        if (id >= IDG_MA && id <= IDG_MD && code == EN_CHANGE) {
            int i = (id - IDG_MA) / 2;
            get_text_u8(w_m[i], g_model[i], sizeof g_model[i]);
            return 0;
        }
        switch (id) {
        case IDG_UNIT:
            if (code == CBN_SELCHANGE) {
                int deg = (int)SendMessageW(w_unit, CB_GETCURSEL, 0, 0) == 1;
                if (deg != g_deg) {
                    /* la misma parte del plano en la otra unidad */
                    double k = deg ? 180 / 3.14159265358979323846 : 3.14159265358979323846 / 180;
                    g_view.x0 *= k;
                    g_view.x1 *= k;
                    g_view.deg = g_deg = deg;
                    compile_all();
                    changed(1);
                }
            }
            break;
        case IDG_AXNAMES:
            g_axnames = SendMessageW(w_axnames, BM_GETCHECK, 0, 0) == BST_CHECKED;
            InvalidateRect(w_plot, NULL, FALSE);
            break;
        case IDG_AUTOY:
            g_auto = SendMessageW(w_autoy, BM_GETCHECK, 0, 0) == BST_CHECKED;
            if (!g_auto) read_view();
            changed(1);
            break;
        case IDG_AN_FN:
            if (code == CBN_SELCHANGE) {
                g_an = (int)SendMessageW(w_an_fn, CB_GETCURSEL, 0, 0);
                if (g_an < 0) g_an = 0;
                analyze();
            }
            break;
        case IDG_MODEL_FN:
            if (code == CBN_SELCHANGE) g_model_fn = (int)SendMessageW(w_model_fn, CB_GETCURSEL, 0, 0);
            break;
        case IDG_MODEL_USE: {
            char e[256];
            graph_model_expr(g_model_fn, g_model[0], g_model[1], g_model[2], g_model[3], e, sizeof e);
            set_text_u8(w_expr[0], e);   /* EN_CHANGE la compila y la dibuja */
            g_show[0] = 1;
            SendMessageW(w_show[0], BM_SETCHECK, BST_CHECKED, 0);
            g_an = 0;
            SendMessageW(w_an_fn, CB_SETCURSEL, 0, 0);
            changed(1);
            break;
        }
        case IDG_RESET: reset_view(); break;
        case IDG_COPY: copy_image(); break;
        case IDCANCEL: DestroyWindow(hwnd); break;
        }
        return 0;
    }
    case WM_CTLCOLORSTATIC: case WM_CTLCOLOREDIT: case WM_CTLCOLORBTN: {
        HWND h = (HWND)lp;
        for (int i = 0; i < GRAPH_NF; i++) if (h == w_swatch[i]) return (LRESULT)br_color[i];
        LRESULT br = theme_ctlcolor(msg, wp, lp);
        if (h == w_error) SetTextColor((HDC)wp, TC(g.th->error));
        else if (h == w_hint || h == w_model_label) SetTextColor((HDC)wp, TC(g.th->dim));
        return br;
    }
    case WM_DPICHANGED: {
        RECT *r = (RECT *)lp;
        SetWindowPos(hwnd, NULL, r->left, r->top, r->right - r->left, r->bottom - r->top, SWP_NOZORDER | SWP_NOACTIVATE);
        return 0;
    }
    case WM_DESTROY:
        KillTimer(hwnd, TIMER_ANALYSIS);
        for (int i = 0; i < GRAPH_NF; i++) { calc_fn_free(fn[i]); fn[i] = NULL; }
        g.graphs = NULL;
        w_plot = NULL;
        mouse_in = dragging = 0;
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

void graphs_show(void)
{
    if (g.graphs) {
        if (IsIconic(g.graphs)) ShowWindow(g.graphs, SW_RESTORE);
        SetForegroundWindow(g.graphs);
        return;
    }
    if (!gdip_ok) {
        GdiplusStartupInput in = { 1, NULL, FALSE, FALSE };
        gdip_ok = GdiplusStartup(&gdip_token, &in, NULL) == Ok;
    }
    static int registered;
    if (!registered) {
        WNDCLASSEXW wc = { sizeof wc };
        wc.lpfnWndProc = graphs_proc;
        wc.hInstance = g.inst;
        wc.hCursor = LoadCursorW(NULL, (LPCWSTR)IDC_ARROW);
        wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
        wc.lpszClassName = L"AmazingCalcGraphs";
        wc.hIcon = LoadIconW(g.inst, MAKEINTRESOURCEW(1));
        RegisterClassExW(&wc);
        WNDCLASSEXW pc = { sizeof pc };
        pc.style = CS_DBLCLKS | CS_HREDRAW | CS_VREDRAW;
        pc.lpfnWndProc = plot_proc;
        pc.hInstance = g.inst;
        pc.hCursor = LoadCursorW(NULL, (LPCWSTR)IDC_CROSS);
        pc.lpszClassName = L"AmazingCalcPlot";
        RegisterClassExW(&pc);
        registered = 1;
    }
    if (g_deg < 0) g_deg = calc_get_angle(g.calc) == ANG_DEG;   /* la primera vez, como la calculadora */
    HWND h = CreateWindowExW(0, L"AmazingCalcGraphs", TW("Gráficas de funciones — AmazingCalc"), WS_OVERLAPPEDWINDOW,
                             CW_USEDEFAULT, CW_USEDEFAULT, S(1040), S(730), g.main, NULL, g.inst, NULL);
    if (!h) return;
    theme_apply(h);
    ShowWindow(h, SW_SHOWNORMAL);
    SetFocus(w_expr[0]);
}

void graphs_shutdown(void)
{
    for (int i = 0; i < GRAPH_NF; i++) {
        if (br_color[i]) DeleteObject(br_color[i]);
        br_color[i] = NULL;
    }
    if (gdip_ok) GdiplusShutdown(gdip_token);
    gdip_ok = 0;
}
