/* matrices.c — panel de matrices de la ventana principal (modo Matrices).
 *
 * En el modo Matrices la pantalla de la calculadora muestra arriba este panel y debajo el
 * historial. El panel tiene:
 *   - una fila con el nombre de la matriz (A, B... o cualquier variable) y las flechas de
 *     filas y columnas;
 *   - la cuadrícula de valores (hasta 12×12), con barras de desplazamiento si no cabe;
 *   - los botones Guardar, Cargar, Ver ans, Insertar y Limpiar.
 * Los mensajes (matriz guardada, errores) se escriben en el historial con app_note(). */
#include "gui.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include <uxtheme.h>

#define MAXD 12   /* filas y columnas máximas de la cuadrícula */

/* identificadores de los controles; las celdas son IDX_CELL0 + fila * MAXD + columna */
enum {
    IDX_LNAME = 100, IDX_NAME, IDX_LROWS, IDX_ROWS, IDX_UDROWS, IDX_LCOLS, IDX_COLS, IDX_UDCOLS,
    IDX_SAVE, IDX_LOAD, IDX_ANS, IDX_INSERT, IDX_CLEAR, IDX_GRID,
    IDX_CELL0 = 1000, IDX_HEAD0 = 2000
};

static HWND x_lname, x_name;                       /* rótulo y lista del nombre de la matriz */
static HWND x_lrows, x_rows, x_udrows;              /* filas: rótulo, número y flechas */
static HWND x_lcols, x_cols, x_udcols;              /* columnas: rótulo, número y flechas */
static HWND x_save, x_load, x_ans, x_insert, x_clear;   /* botones */
static HWND x_grid;                                 /* zona desplazable con encabezados y celdas */
static HWND x_cell[MAXD][MAXD];                     /* celdas (todas creadas; se muestran n_rows × n_cols) */
static HWND x_rhead[MAXD], x_chead[MAXD];           /* números de fila y de columna */
static int  n_rows = 3, n_cols = 3;                 /* tamaño de la matriz que se edita */
static int  sx, sy;             /* desplazamiento de la cuadrícula (píxeles) */
static int  cell_w;             /* ancho de celda calculado en la última distribución */
static int  updating;           /* 1: el programa mueve las flechas (no reaccionar) */
static int  in_grid_layout;     /* evita volver a entrar en grid_layout desde WM_SIZE */

/* medidas fijas (en píxeles a 96 ppp; S() las escala) */
#define PAD       S(8)    /* margen interior del panel */
#define ROW_H     S(26)   /* alto de la fila de nombre y dimensiones */
#define BTN_H     S(28)   /* alto de los botones */
#define CELL_H    S(26)   /* alto de una celda */
#define HEAD_W    S(28)   /* ancho de la columna con los números de fila */
#define HEAD_H    S(20)   /* alto de la fila con los números de columna */
#define CELL_MIN  S(56)   /* ancho mínimo de una celda */
#define CELL_MAX  S(110)  /* ancho máximo de una celda */

/* ---------- utilidades ---------- */

/* crea un control hijo (oculto si style no trae WS_VISIBLE) */
static HWND child(HWND parent, const wchar_t *cls, const wchar_t *text, DWORD style, int id, DWORD ex)
{
    return CreateWindowExW(ex, cls, text, WS_CHILD | style, 0, 0, 0, 0, parent, (HMENU)(INT_PTR)id, g.inst, NULL);
}

/* ancho en píxeles del texto de un control (con la fuente de la interfaz) */
static int text_w(HWND h)
{
    wchar_t buf[128];
    int n = GetWindowTextW(h, buf, 128);
    HDC dc = GetDC(h);
    HGDIOBJ of = SelectObject(dc, g.font_ui);
    SIZE sz = { 0, 0 };
    GetTextExtentPoint32W(dc, buf, n, &sz);
    SelectObject(dc, of);
    ReleaseDC(h, dc);
    return sz.cx;
}

/* 1 si s es un nombre de variable válido: letra o _ y luego letras, dígitos o _ */
static int valid_name(const char *s)
{
    if (!s[0] || !(s[0] == '_' || (s[0] >= 'a' && s[0] <= 'z') || (s[0] >= 'A' && s[0] <= 'Z'))) return 0;
    for (const char *p = s; *p; p++)
        if (!(*p == '_' || (*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z') || (*p >= '0' && *p <= '9'))) return 0;
    return 1;
}

/* nombre escrito o elegido, sin espacios a los lados (liberar con free) */
static char *current_name(void)
{
    char *s = window_text_u8(x_name);
    if (!s) return NULL;
    char *a = s, *b = s + strlen(s);
    while (*a == ' ') a++;
    while (b > a && b[-1] == ' ') *--b = 0;
    memmove(s, a, strlen(a) + 1);
    return s;
}

/* escribe un nombre en la lista de matrices */
static void set_name(const char *s)
{
    wchar_t *w = u8_to_w(s);
    SetWindowTextW(x_name, w ? w : L"A");
    free(w);
}

/* ---------- distribución ---------- */

/* Fila superior: tres grupos "rótulo + control" (nombre, filas, columnas) que pasan a la
 * línea siguiente si no caben en el ancho W. place = 0 sólo mide. Devuelve el alto usado. */
static int top_block(int W, int place)
{
    struct { HWND l, c, ud; int cw; } U[3] = {
        { x_lname, x_name, NULL, S(70) }, { x_lrows, x_rows, x_udrows, S(50) }, { x_lcols, x_cols, x_udcols, S(50) },
    };
    int x = PAD, y = PAD;
    for (int k = 0; k < 3; k++) {
        int lw = text_w(U[k].l) + S(5), uw = lw + U[k].cw;
        if (x > PAD && x + uw > W - PAD) { x = PAD; y += ROW_H + S(6); }
        if (place) {
            MoveWindow(U[k].l, x, y, lw, ROW_H, TRUE);
            MoveWindow(U[k].c, x + lw, y, U[k].cw, k == 0 ? S(240) : ROW_H, TRUE);   /* la lista se despliega hacia abajo */
            if (U[k].ud) SendMessageW(U[k].ud, UDM_SETBUDDY, (WPARAM)U[k].c, 0);    /* las flechas se pegan al número */
        }
        x += uw + S(10);
    }
    return y + ROW_H - PAD;
}

/* Botones en una o más líneas desde y0; place = 0 sólo mide. Devuelve el alto usado. */
static int button_block(int W, int y0, int place)
{
    HWND b[5] = { x_save, x_load, x_ans, x_insert, x_clear };
    int x = PAD, y = y0;
    for (int k = 0; k < 5; k++) {
        int bw = text_w(b[k]) + S(16);
        if (x > PAD && x + bw > W - PAD) { x = PAD; y += BTN_H + S(6); }
        if (place) MoveWindow(b[k], x, y, bw, BTN_H, TRUE);
        x += bw + S(5);
    }
    return y + BTN_H - y0;
}

/* alto completo de la cuadrícula (encabezado y filas) */
static int grid_content_h(void) { return HEAD_H + n_rows * CELL_H; }

int matrix_height(int width)
{
    if (!g.matrix) return 0;
    int hs = HEAD_W + n_cols * CELL_MIN > width - 2 * PAD ? GetSystemMetricsForDpi(SM_CYHSCROLL, g.dpi) : 0;
    return PAD + top_block(width, 0) + S(6) + grid_content_h() + hs + S(6) + button_block(width, 0, 0) + PAD;
}

/* Coloca encabezados y celdas en la zona desplazable y ajusta sus barras de desplazamiento.
 * Las celdas se ensanchan para llenar el ancho disponible (entre CELL_MIN y CELL_MAX). */
static void grid_layout(void)
{
    if (!x_grid || in_grid_layout) return;
    in_grid_layout = 1;
    RECT wr;
    GetWindowRect(x_grid, &wr);
    int W = wr.right - wr.left, H = wr.bottom - wr.top;
    int vsw = GetSystemMetricsForDpi(SM_CXVSCROLL, g.dpi), hsh = GetSystemMetricsForDpi(SM_CYHSCROLL, g.dpi);
    int contH = grid_content_h();
    int needV = contH > H;
    int availW = W - (needV ? vsw : 0);
    int cw = (availW - HEAD_W) / n_cols;
    if (cw < CELL_MIN) cw = CELL_MIN;
    if (cw > CELL_MAX) cw = CELL_MAX;
    int contW = HEAD_W + n_cols * cw;
    int needH = contW > availW;
    if (needH && !needV && contH > H - hsh) { needV = 1; availW -= vsw; }
    int cliW = availW, cliH = H - (needH ? hsh : 0);
    cell_w = cw;

    /* el desplazamiento no puede pasar del final del contenido */
    if (sx > contW - cliW) sx = contW - cliW;
    if (sy > contH - cliH) sy = contH - cliH;
    if (sx < 0) sx = 0;
    if (sy < 0) sy = 0;
    SCROLLINFO si = { sizeof si, SIF_RANGE | SIF_PAGE | SIF_POS, 0, 0, 0, 0, 0 };
    si.nMax = contW - 1; si.nPage = (UINT)(cliW > 0 ? cliW : 0); si.nPos = sx;
    SetScrollInfo(x_grid, SB_HORZ, &si, TRUE);   /* la barra se oculta sola si todo cabe */
    si.nMax = contH - 1; si.nPage = (UINT)(cliH > 0 ? cliH : 0); si.nPos = sy;
    SetScrollInfo(x_grid, SB_VERT, &si, TRUE);

    for (int j = 0; j < MAXD; j++) {
        if (j < n_cols) {
            MoveWindow(x_chead[j], HEAD_W + j * cw - sx, -sy, cw, HEAD_H, TRUE);
            ShowWindow(x_chead[j], SW_SHOWNA);
        } else {
            ShowWindow(x_chead[j], SW_HIDE);
        }
    }
    for (int i = 0; i < MAXD; i++) {
        int y = HEAD_H + i * CELL_H - sy;
        if (i < n_rows) {
            MoveWindow(x_rhead[i], -sx, y, HEAD_W - S(4), CELL_H, TRUE);
            ShowWindow(x_rhead[i], SW_SHOWNA);
        } else {
            ShowWindow(x_rhead[i], SW_HIDE);
        }
        for (int j = 0; j < MAXD; j++) {
            if (i < n_rows && j < n_cols) {
                MoveWindow(x_cell[i][j], HEAD_W + j * cw - sx, y, cw - S(2), CELL_H - S(2), TRUE);
                ShowWindow(x_cell[i][j], SW_SHOWNA);
            } else {
                ShowWindow(x_cell[i][j], SW_HIDE);
            }
        }
    }
    /* los controles movidos conservan sus píxeles viejos: se repinta todo */
    RedrawWindow(x_grid, NULL, NULL, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN);
    in_grid_layout = 0;
}

/* coloca los controles del panel en su tamaño actual */
static void panel_layout(void)
{
    RECT rc;
    GetClientRect(g.matrix, &rc);
    int W = rc.right, H = rc.bottom;
    int top = top_block(W, 1);
    int bh = button_block(W, 0, 0);
    int by = H - PAD - bh;
    button_block(W, by, 1);
    int gy = PAD + top + S(6), gh = by - S(6) - gy;
    MoveWindow(x_grid, PAD, gy, W - 2 * PAD, gh > 0 ? gh : 0, TRUE);
    grid_layout();
}

void matrix_place(int x, int y, int w, int h, int visible)
{
    if (!g.matrix) return;
    if (!visible || h <= 0) {
        if (GetFocus() && IsChild(g.matrix, GetFocus())) SetFocus(g.main);
        ShowWindow(g.matrix, SW_HIDE);
        return;
    }
    MoveWindow(g.matrix, x, y, w, h, TRUE);
    ShowWindow(g.matrix, SW_SHOWNA);
    panel_layout();
}

/* desplaza la cuadrícula para que se vea la celda (i, j) */
static void ensure_visible(int i, int j)
{
    RECT rc;
    GetClientRect(x_grid, &rc);
    int x = HEAD_W + j * cell_w, y = HEAD_H + i * CELL_H;
    if (x - HEAD_W < sx) sx = x - HEAD_W;
    if (x + cell_w > sx + rc.right) sx = x + cell_w - rc.right;
    if (y - HEAD_H < sy) sy = y - HEAD_H;
    if (y + CELL_H > sy + rc.bottom) sy = y + CELL_H - rc.bottom;
    grid_layout();
}

/* cambia el tamaño de la matriz (1 a MAXD) y redistribuye la ventana principal */
static void set_dims(int rows, int cols)
{
    n_rows = rows < 1 ? 1 : rows > MAXD ? MAXD : rows;
    n_cols = cols < 1 ? 1 : cols > MAXD ? MAXD : cols;
    updating = 1;
    SendMessageW(x_udrows, UDM_SETPOS32, 0, n_rows);
    SendMessageW(x_udcols, UDM_SETPOS32, 0, n_cols);
    updating = 0;
    app_relayout();   /* el panel cambia de alto: la ventana principal reparte el espacio */
}

/* ---------- datos ---------- */

/* calc_each_matrix: agrega el nombre a la lista si no está */
static void add_name_cb(const char *name, void *ud)
{
    HWND combo = (HWND)ud;
    wchar_t *w = u8_to_w(name);
    if (w && SendMessageW(combo, CB_FINDSTRINGEXACT, (WPARAM)-1, (LPARAM)w) == CB_ERR)
        SendMessageW(combo, CB_ADDSTRING, 0, (LPARAM)w);
    free(w);
}

void matrix_refresh(void)
{
    if (!g.matrix) return;
    char *keep = current_name();
    SendMessageW(x_name, CB_RESETCONTENT, 0, 0);
    static const wchar_t *const base[] = { L"A", L"B", L"C", L"D" };
    for (int i = 0; i < 4; i++) SendMessageW(x_name, CB_ADDSTRING, 0, (LPARAM)base[i]);
    calc_each_matrix(g.calc, add_name_cb, x_name);
    set_name(keep && keep[0] ? keep : "A");
    free(keep);
}

/* pone todas las celdas en 0 */
static void clear_cells(void)
{
    for (int i = 0; i < MAXD; i++)
        for (int j = 0; j < MAXD; j++) SetWindowTextW(x_cell[i][j], L"0");
}

/* muestra en la cuadrícula la variable name; 0 si no es una matriz (quiet: sin mensaje) */
static int load_matrix(const char *name, int quiet)
{
    int rows, cols;
    char msg[200];
    if (!calc_get_matrix(g.calc, name, &rows, &cols, NULL, 0)) {
        if (!quiet) {
            snprintf(msg, sizeof msg, T("'%s' no es una matriz todavía: escriba los valores y pulse Guardar."), name);
            app_note(msg, 0);
        }
        return 0;
    }
    if (rows > MAXD || cols > MAXD) {
        snprintf(msg, sizeof msg, T("'%s' es de %d×%d; la cuadrícula muestra hasta %d×%d."), name, rows, cols, MAXD, MAXD);
        app_note(msg, 1);
        return 0;
    }
    cnum d[MAXD * MAXD];
    calc_get_matrix(g.calc, name, &rows, &cols, d, MAXD * MAXD);
    clear_cells();
    for (int i = 0; i < rows; i++)
        for (int j = 0; j < cols; j++) {
            wchar_t buf[64];
            _snwprintf(buf, 64, L"%.12g", d[i * cols + j]);
            buf[63] = 0;
            SetWindowTextW(x_cell[i][j], buf);
        }
    sx = sy = 0;
    set_dims(rows, cols);
    if (!quiet) {
        snprintf(msg, sizeof msg, T("%s: matriz de %d×%d."), name, rows, cols);
        app_note(msg, 0);
    }
    return 1;
}

/* guarda la cuadrícula en la variable: NOMBRE = [a, b; c, d]. Las celdas pueden tener
 * expresiones (pi/2, sqrt(2)); una celda vacía vale 0. */
static void save_matrix(void)
{
    char *name = current_name();
    if (!name) return;
    if (!valid_name(name)) {
        app_note(T("Escriba un nombre de variable válido (por ejemplo A o M1)."), 1);
        free(name);
        return;
    }
    size_t cap = 256, len = 0;
    char *src = malloc(cap);
    if (!src) { free(name); return; }
    len = (size_t)snprintf(src, cap, "%s = [", name);
    for (int i = 0; i < n_rows; i++)
        for (int j = 0; j < n_cols; j++) {
            char *cell = window_text_u8(x_cell[i][j]);
            for (char *p = cell; p && *p; p++) if (*p == ';') *p = ' ';   /* un ';' rompería la fila */
            const char *v = cell && cell[strspn(cell, " ")] ? cell : "0";
            size_t need = strlen(v) + 8;
            if (len + need + 16 > cap) {
                cap = (len + need + 16) * 2;
                char *ns = realloc(src, cap);
                if (!ns) { free(cell); free(src); free(name); return; }
                src = ns;
            }
            len += (size_t)snprintf(src + len, cap - len, "%s(%s)", j ? ", " : i ? "; " : "", v);
            free(cell);
        }
    /* "; ans" deja el último resultado como estaba */
    snprintf(src + len, cap - len, "]; ans");
    char out[64], err[512];
    g.print_target = PRINT_MAIN;
    CalcStatus st = calc_eval_text(g.calc, src, out, sizeof out, err, sizeof err);
    free(src);
    if (st == CALC_ERROR) {
        app_note(err, 1);
    } else {
        char msg[200];
        snprintf(msg, sizeof msg, T("Guardada en %s (%d×%d). Úsela en la calculadora: det(%s), inv(%s)..."),
                 name, n_rows, n_cols, name, name);
        app_note(msg, 0);
        app_after_run();   /* también actualiza la lista de nombres */
    }
    free(name);
}

/* ---------- zona desplazable de la cuadrícula ---------- */

/* nueva posición de una barra de desplazamiento según la acción del usuario */
static int scroll_pos(int bar, int code, int line)
{
    SCROLLINFO si = { sizeof si, SIF_ALL, 0, 0, 0, 0, 0 };
    GetScrollInfo(x_grid, bar, &si);
    int p = si.nPos;
    switch (code) {
    case SB_LINEUP:        p -= line; break;
    case SB_LINEDOWN:      p += line; break;
    case SB_PAGEUP:        p -= (int)si.nPage; break;
    case SB_PAGEDOWN:      p += (int)si.nPage; break;
    case SB_THUMBTRACK:
    case SB_THUMBPOSITION: p = si.nTrackPos; break;
    case SB_TOP:           p = 0; break;
    case SB_BOTTOM:        p = si.nMax; break;
    }
    return p;
}

/* procedimiento de la zona desplazable: barras, rueda del ratón y colores */
static LRESULT CALLBACK grid_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_SIZE:
        grid_layout();
        return 0;
    case WM_HSCROLL:
        sx = scroll_pos(SB_HORZ, LOWORD(wp), cell_w);
        grid_layout();
        return 0;
    case WM_VSCROLL:
        sy = scroll_pos(SB_VERT, LOWORD(wp), CELL_H);
        grid_layout();
        return 0;
    case WM_MOUSEWHEEL:   /* las celdas pasan la rueda a esta ventana */
        sy -= GET_WHEEL_DELTA_WPARAM(wp) / WHEEL_DELTA * CELL_H * 2;
        grid_layout();
        return 0;
    case WM_COMMAND: {    /* una celda recibió el foco: que se vea entera */
        int id = LOWORD(wp) - IDX_CELL0;
        if (HIWORD(wp) == EN_SETFOCUS && id >= 0 && id < MAXD * MAXD) ensure_visible(id / MAXD, id % MAXD);
        return 0;
    }
    case WM_ERASEBKGND: {
        RECT rc;
        GetClientRect(hwnd, &rc);
        FillRect((HDC)wp, &rc, theme_brush_panel());
        return 1;
    }
    case WM_CTLCOLORSTATIC: {   /* números de fila y columna, en gris sobre el panel */
        HDC dc = (HDC)wp;
        SetTextColor(dc, TC(g.th->dim));
        SetBkColor(dc, TC(g.th->panel));
        return (LRESULT)theme_brush_panel();
    }
    case WM_CTLCOLOREDIT:
        return theme_ctlcolor(msg, wp, lp);
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

/* ---------- panel ---------- */

void matrix_fonts_changed(void)
{
    if (!g.matrix) return;
    set_font_tree(g.matrix, g.font_ui);
    for (int i = 0; i < MAXD; i++)
        for (int j = 0; j < MAXD; j++) SendMessageW(x_cell[i][j], WM_SETFONT, (WPARAM)g.font_mono, TRUE);
}

/* cambio de idioma: rótulos y botones (el panel cambia de alto si los textos cambian de largo) */
void matrix_relabel(void)
{
    if (!g.matrix) return;
    SetWindowTextW(x_lname, TW("&Matriz:"));
    SetWindowTextW(x_lrows, TW("&Filas:"));
    SetWindowTextW(x_lcols, TW("&Columnas:"));
    SetWindowTextW(x_save, TW("&Guardar"));
    SetWindowTextW(x_load, TW("C&argar"));
    SetWindowTextW(x_ans, TW("&Ver ans"));
    SetWindowTextW(x_insert, TW("&Insertar"));
    SetWindowTextW(x_clear, TW("&Limpiar"));
}

void matrix_theme(void)
{
    if (x_grid) SetWindowTheme(x_grid, g.th->dark ? L"DarkMode_Explorer" : NULL, NULL);   /* barras oscuras */
}

void matrix_focus(void)
{
    if (!g.matrix || !IsWindowVisible(g.matrix)) return;
    SetFocus(x_cell[0][0]);
    SendMessageW(x_cell[0][0], EM_SETSEL, 0, -1);
}

/* procedimiento del panel (mensajes de Windows) */
static LRESULT CALLBACK panel_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_SIZE:
        if (x_grid) panel_layout();
        return 0;
    case WM_ERASEBKGND: {
        RECT rc;
        GetClientRect(hwnd, &rc);
        FillRect((HDC)wp, &rc, theme_brush_panel());
        return 1;
    }
    case WM_NOTIFY: {
        NMHDR *nh = (NMHDR *)lp;
        if (nh->code == UDN_DELTAPOS && !updating) {   /* flechas de filas o columnas */
            NMUPDOWN *ud = (NMUPDOWN *)lp;
            int v = ud->iPos + ud->iDelta;
            if (v < 1 || v > MAXD) return 1;
            if (nh->idFrom == IDX_UDROWS) set_dims(v, n_cols);
            else set_dims(n_rows, v);
            return 1;   /* set_dims ya movió la posición */
        }
        break;
    }
    case WM_COMMAND:
        switch (LOWORD(wp)) {
        case IDX_ROWS:
        case IDX_COLS:   /* número escrito a mano: se aplica al salir del cuadro */
            if (HIWORD(wp) == EN_KILLFOCUS && !updating) {
                BOOL ok;
                int r = (int)GetDlgItemInt(hwnd, IDX_ROWS, &ok, FALSE);
                int k = (int)GetDlgItemInt(hwnd, IDX_COLS, &ok, FALSE);
                if (r != n_rows || k != n_cols) set_dims(r, k);
            }
            break;
        case IDX_NAME:   /* se eligió un nombre de la lista: se carga esa matriz */
            if (HIWORD(wp) == CBN_SELCHANGE) {
                int sel = (int)SendMessageW(x_name, CB_GETCURSEL, 0, 0);
                wchar_t w[128];
                if (sel >= 0 && SendMessageW(x_name, CB_GETLBTEXTLEN, (WPARAM)sel, 0) < 127) {
                    SendMessageW(x_name, CB_GETLBTEXT, (WPARAM)sel, (LPARAM)w);
                    char *n = w_to_u8(w);
                    if (n) { load_matrix(n, 0); free(n); }
                }
            }
            break;
        case IDX_SAVE:
        case IDOK:   /* Enter en el panel */
            save_matrix();
            break;
        case IDX_LOAD: {
            char *n = current_name();
            if (n) { load_matrix(n, 0); free(n); }
            break;
        }
        case IDX_ANS:
            if (!load_matrix("ans", 1)) app_note(T("El último resultado no es una matriz."), 1);
            else set_name("ans");
            break;
        case IDX_INSERT: {
            char *n = current_name();
            if (n && valid_name(n)) {
                wchar_t *w = u8_to_w(n);
                if (w) { app_insert(w); free(w); }
            }
            free(n);
            break;
        }
        case IDX_CLEAR:
            clear_cells();
            app_note(T("Cuadrícula en ceros (la variable no cambia hasta que pulse Guardar)."), 0);
            break;
        case IDCANCEL:   /* Esc: vuelve a la línea de entrada */
            app_insert(L"");
            break;
        }
        return 0;
    case WM_CTLCOLORSTATIC: {   /* rótulos sobre el color del panel */
        HDC dc = (HDC)wp;
        SetTextColor(dc, TC(g.th->text));
        SetBkColor(dc, TC(g.th->panel));
        return (LRESULT)theme_brush_panel();
    }
    case WM_CTLCOLORBTN:
        return (LRESULT)theme_brush_panel();
    case WM_CTLCOLOREDIT:
    case WM_CTLCOLORLISTBOX:
        return theme_ctlcolor(msg, wp, lp);
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

void matrix_create(HWND parent)
{
    INITCOMMONCONTROLSEX icc = { sizeof icc, ICC_UPDOWN_CLASS };
    InitCommonControlsEx(&icc);
    WNDCLASSEXW wc = { sizeof wc };
    wc.hInstance = g.inst;
    wc.hCursor = LoadCursorW(NULL, (LPCWSTR)IDC_ARROW);
    wc.lpfnWndProc = panel_proc;
    wc.lpszClassName = L"AmazingCalcMatrixPanel";
    RegisterClassExW(&wc);
    wc.lpfnWndProc = grid_proc;
    wc.lpszClassName = L"AmazingCalcMatrixGrid";
    RegisterClassExW(&wc);

    /* WS_EX_CONTROLPARENT: Tab recorre también los controles de las ventanas internas */
    HWND p = CreateWindowExW(WS_EX_CONTROLPARENT, L"AmazingCalcMatrixPanel", NULL, WS_CHILD | WS_CLIPCHILDREN,
                             0, 0, 0, 0, parent, NULL, g.inst, NULL);
    if (!p) return;
    x_lname  = child(p, L"STATIC", L"", WS_VISIBLE | SS_CENTERIMAGE, IDX_LNAME, 0);
    x_name   = child(p, L"COMBOBOX", NULL, WS_VISIBLE | WS_TABSTOP | WS_VSCROLL | CBS_DROPDOWN, IDX_NAME, 0);
    x_lrows  = child(p, L"STATIC", L"", WS_VISIBLE | SS_CENTERIMAGE, IDX_LROWS, 0);
    x_rows   = child(p, L"EDIT", L"3", WS_VISIBLE | WS_TABSTOP | ES_NUMBER, IDX_ROWS, WS_EX_CLIENTEDGE);
    x_udrows = child(p, UPDOWN_CLASSW, NULL, WS_VISIBLE | UDS_SETBUDDYINT | UDS_ALIGNRIGHT | UDS_ARROWKEYS, IDX_UDROWS, 0);
    x_lcols  = child(p, L"STATIC", L"", WS_VISIBLE | SS_CENTERIMAGE, IDX_LCOLS, 0);
    x_cols   = child(p, L"EDIT", L"3", WS_VISIBLE | WS_TABSTOP | ES_NUMBER, IDX_COLS, WS_EX_CLIENTEDGE);
    x_udcols = child(p, UPDOWN_CLASSW, NULL, WS_VISIBLE | UDS_SETBUDDYINT | UDS_ALIGNRIGHT | UDS_ARROWKEYS, IDX_UDCOLS, 0);
    SendMessageW(x_udrows, UDM_SETRANGE32, 1, MAXD);
    SendMessageW(x_udcols, UDM_SETRANGE32, 1, MAXD);

    x_grid = CreateWindowExW(WS_EX_CONTROLPARENT, L"AmazingCalcMatrixGrid", NULL,
                             WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN | WS_HSCROLL | WS_VSCROLL,
                             0, 0, 0, 0, p, (HMENU)(INT_PTR)IDX_GRID, g.inst, NULL);
    for (int j = 0; j < MAXD; j++) {
        wchar_t lbl[8];
        _snwprintf(lbl, 8, L"%d", j + 1);
        x_chead[j] = child(x_grid, L"STATIC", lbl, SS_CENTER | SS_CENTERIMAGE, IDX_HEAD0 + j, 0);
        x_rhead[j] = child(x_grid, L"STATIC", lbl, SS_RIGHT | SS_CENTERIMAGE, IDX_HEAD0 + MAXD + j, 0);
    }
    for (int i = 0; i < MAXD; i++)
        for (int j = 0; j < MAXD; j++)
            x_cell[i][j] = child(x_grid, L"EDIT", L"0", WS_TABSTOP | ES_RIGHT | ES_AUTOHSCROLL,
                                 IDX_CELL0 + i * MAXD + j, WS_EX_CLIENTEDGE);
    x_save   = child(p, L"BUTTON", L"", WS_VISIBLE | WS_TABSTOP | BS_DEFPUSHBUTTON, IDX_SAVE, 0);
    x_load   = child(p, L"BUTTON", L"", WS_VISIBLE | WS_TABSTOP, IDX_LOAD, 0);
    x_ans    = child(p, L"BUTTON", L"", WS_VISIBLE | WS_TABSTOP, IDX_ANS, 0);
    x_insert = child(p, L"BUTTON", L"", WS_VISIBLE | WS_TABSTOP, IDX_INSERT, 0);
    x_clear  = child(p, L"BUTTON", L"", WS_VISIBLE | WS_TABSTOP, IDX_CLEAR, 0);
    tr_tooltip(x_name, "Nombre de la matriz que se edita (A, B, C, D o cualquier variable).");
    tr_tooltip(x_rows, "Filas de la matriz (hasta 12).");
    tr_tooltip(x_cols, "Columnas de la matriz (hasta 12).");
    tr_tooltip(x_save, "Guarda la cuadrícula en la variable (también Enter).");
    tr_tooltip(x_load, "Pone en la cuadrícula los valores de la variable.");
    tr_tooltip(x_ans, "Pone en la cuadrícula el último resultado, si es una matriz.");
    tr_tooltip(x_insert, "Escribe el nombre de la matriz en la entrada.");
    tr_tooltip(x_clear, "Pone la cuadrícula en ceros (la variable no cambia hasta Guardar).");

    g.matrix = p;
    matrix_relabel();
    matrix_fonts_changed();
    matrix_theme();
    matrix_refresh();
    set_name("A");
    updating = 1;
    SendMessageW(x_udrows, UDM_SETPOS32, 0, n_rows);
    SendMessageW(x_udcols, UDM_SETPOS32, 0, n_cols);
    updating = 0;
    load_matrix("A", 1);   /* si la sesión ya tiene una matriz A, se muestra */
}
