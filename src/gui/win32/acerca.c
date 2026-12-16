/* acerca.c — ventana Acerca de AmazingCalc (Win32).
 *
 * Ventana modal: el ícono del programa, el nombre, la versión, una descripción y los datos del
 * autor (correo y GitHub como enlaces), la fecha de la versión y la licencia. Los datos están en
 * ../../core/version.h, compartidos con la versión de Linux y con el recurso de versión. */
#include "gui.h"

#include <shellapi.h>
#include <stdio.h>
#include <stdlib.h>

#include "calendario.h"
#include "version.h"

enum { IDB_TITLE = 100, IDB_VERSION, IDB_DESC, IDB_LABEL0 = 110, IDB_VALUE0 = 120 };
enum { ROW_AUTHOR, ROW_EMAIL, ROW_URL, ROW_DATE, ROW_LICENSE, ROW_N };

static const char *const LABELS[ROW_N] = { "Autores", "Correo electrónico", "GitHub", "Fecha", "Licencia" };

static HWND  b_title, b_version, b_desc, b_label[ROW_N], b_value[ROW_N], b_close;
static HFONT f_title, f_bold, f_link;
static HICON b_icon;
static int   b_open;
static RECT  r_icon;

static HWND child(HWND parent, const wchar_t *cls, DWORD style, int id)
{
    return CreateWindowExW(0, cls, L"", WS_CHILD | WS_VISIBLE | style, 0, 0, 0, 0, parent,
                           (HMENU)(INT_PTR)id, g.inst, NULL);
}

static void set_text_u8(HWND h, const char *s)
{
    wchar_t *w = u8_to_w(s);
    SetWindowTextW(h, w ? w : L"");
    free(w);
}

static int is_link(HWND h) { return h == b_value[ROW_EMAIL] || h == b_value[ROW_URL]; }

static void open_link(HWND owner, int row)
{
    wchar_t *w = u8_to_w(row == ROW_EMAIL ? "mailto:" AC_EMAIL : AC_URL);
    if (w) ShellExecuteW(owner, L"open", w, NULL, NULL, SW_SHOWNORMAL);
    free(w);
}

/* alto del texto de un control con su fuente, en el ancho dado */
static int text_height(HWND h, HFONT f, int width)
{
    wchar_t t[600];
    GetWindowTextW(h, t, 600);
    HDC dc = GetDC(h);
    HGDIOBJ old = SelectObject(dc, f);
    RECT r = { 0, 0, width, 0 };
    DrawTextW(dc, t, -1, &r, DT_CALCRECT | DT_WORDBREAK | DT_NOPREFIX);
    SelectObject(dc, old);
    ReleaseDC(h, dc);
    return r.bottom;
}

/* coloca los controles; devuelve el alto que necesita la ventana (área cliente) */
static int layout(HWND hwnd)
{
    RECT rc;
    GetClientRect(hwnd, &rc);
    int m = S(24), icon = S(64), tx = m + icon + S(18), W = rc.right - tx - m;
    r_icon = (RECT){ m, m, m + icon, m + icon };
    int y = m - S(4);
    MoveWindow(b_title, tx, y, W, S(40), TRUE);
    y += S(40);
    MoveWindow(b_version, tx, y, W, S(22), TRUE);
    y += S(34);
    int dh = text_height(b_desc, g.font_ui, W);
    MoveWindow(b_desc, tx, y, W, dh, TRUE);
    y += dh + S(18);
    int lw = S(150), rh = S(26);
    for (int r = 0; r < ROW_N; r++) {
        if (r == ROW_AUTHOR) {   /* dos autores, uno por línea, con el rótulo arriba */
            int two = 2 * S(20);
            MoveWindow(b_label[r], tx, y + S(4), lw, S(20), TRUE);
            MoveWindow(b_value[r], tx + lw, y + S(4), W - lw, two, TRUE);
            y += two + S(10);
            continue;
        }
        MoveWindow(b_label[r], tx, y, lw, rh, TRUE);
        MoveWindow(b_value[r], tx + lw, y, W - lw, rh, TRUE);
        y += rh;
    }
    y += S(20);
    MoveWindow(b_close, rc.right - m - S(110), y, S(110), S(32), TRUE);
    return y + S(32) + m;
}

static LRESULT CALLBACK about_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_COMMAND: {
        int id = LOWORD(wp);
        if (id == IDOK || id == IDCANCEL) b_open = 0;
        else if (HIWORD(wp) == STN_CLICKED && id == IDB_VALUE0 + ROW_EMAIL) open_link(hwnd, ROW_EMAIL);
        else if (HIWORD(wp) == STN_CLICKED && id == IDB_VALUE0 + ROW_URL) open_link(hwnd, ROW_URL);
        return 0;
    }
    case WM_SETCURSOR:
        if (is_link((HWND)wp)) { SetCursor(LoadCursorW(NULL, (LPCWSTR)IDC_HAND)); return TRUE; }
        break;
    case WM_CLOSE:
        b_open = 0;
        return 0;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(hwnd, &ps);
        if (b_icon) DrawIconEx(dc, r_icon.left, r_icon.top, b_icon, r_icon.right - r_icon.left,
                               r_icon.bottom - r_icon.top, 0, NULL, DI_NORMAL);
        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_CTLCOLORSTATIC: case WM_CTLCOLORBTN: {
        LRESULT br = theme_ctlcolor(msg, wp, lp);
        HWND h = (HWND)lp;
        if (h == b_version) SetTextColor((HDC)wp, TC(g.th->dim));
        else if (is_link(h)) SetTextColor((HDC)wp, TC(g.th->accent));
        return br;
    }
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

/* ventanas de la calculadora que quedan inactivas mientras está abierta */
typedef struct { HWND h[40]; int n; } WinList;

static BOOL CALLBACK disable_window(HWND h, LPARAM lp)
{
    WinList *l = (WinList *)lp;
    if (l->n < 40 && IsWindowVisible(h) && IsWindowEnabled(h)) {
        l->h[l->n++] = h;
        EnableWindow(h, FALSE);
    }
    return TRUE;
}

static HFONT ui_font(int pt, int weight, int underline)
{
    return CreateFontW(-MulDiv(pt, (int)g.dpi, 72), 0, 0, 0, weight, FALSE, underline, FALSE, DEFAULT_CHARSET,
                       OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
}

void about_show(void)
{
    if (b_open) return;
    static int registered;
    if (!registered) {
        WNDCLASSEXW wc = { sizeof wc };
        wc.lpfnWndProc = about_proc;
        wc.hInstance = g.inst;
        wc.hCursor = LoadCursorW(NULL, (LPCWSTR)IDC_ARROW);
        wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
        wc.lpszClassName = L"AmazingCalcAbout";
        wc.hIcon = LoadIconW(g.inst, MAKEINTRESOURCEW(1));
        RegisterClassExW(&wc);
        registered = 1;
    }
    WinList wins = { .n = 0 };
    EnumThreadWindows(GetCurrentThreadId(), disable_window, (LPARAM)&wins);
    HWND h = CreateWindowExW(WS_EX_DLGMODALFRAME, L"AmazingCalcAbout", TW("Acerca de"),
                             WS_POPUP | WS_CAPTION | WS_SYSMENU, 0, 0, S(560), S(400), g.main, NULL, g.inst, NULL);
    if (!h) {
        for (int i = 0; i < wins.n; i++) EnableWindow(wins.h[i], TRUE);
        return;
    }
    f_title = ui_font(20, FW_BOLD, FALSE);
    f_bold = ui_font(9, FW_BOLD, FALSE);
    f_link = ui_font(9, FW_NORMAL, TRUE);
    b_icon = (HICON)LoadImageW(g.inst, MAKEINTRESOURCEW(1), IMAGE_ICON, S(64), S(64), LR_DEFAULTCOLOR);

    b_title = child(h, L"STATIC", SS_NOPREFIX, IDB_TITLE);
    b_version = child(h, L"STATIC", SS_NOPREFIX, IDB_VERSION);
    b_desc = child(h, L"STATIC", SS_NOPREFIX, IDB_DESC);
    for (int r = 0; r < ROW_N; r++) {
        b_label[r] = child(h, L"STATIC", SS_NOPREFIX | SS_CENTERIMAGE, IDB_LABEL0 + r);
        b_value[r] = child(h, L"STATIC", SS_NOPREFIX | (r == ROW_AUTHOR ? 0 : SS_CENTERIMAGE) | (r == ROW_EMAIL || r == ROW_URL ? SS_NOTIFY : 0),
                           IDB_VALUE0 + r);
    }
    b_close = child(h, L"BUTTON", WS_TABSTOP | BS_DEFPUSHBUTTON, IDOK);
    set_font_tree(h, g.font_ui);
    SendMessageW(b_title, WM_SETFONT, (WPARAM)f_title, FALSE);
    for (int r = 0; r < ROW_N; r++) SendMessageW(b_label[r], WM_SETFONT, (WPARAM)f_bold, FALSE);
    SendMessageW(b_value[ROW_EMAIL], WM_SETFONT, (WPARAM)f_link, FALSE);
    SendMessageW(b_value[ROW_URL], WM_SETFONT, (WPARAM)f_link, FALSE);

    char b[300];
    set_text_u8(b_title, AC_NAME);
    snprintf(b, sizeof b, T("Versión %s"), AC_VERSION);
    set_text_u8(b_version, b);
    set_text_u8(b_desc, T("Calculadora científica programable, escrita desde cero en C. Motor portable (Windows y Linux) "
                          "con lenguaje de programación, gráficas de funciones, cálculo de fechas y base de datos de tablas."));
    for (int r = 0; r < ROW_N; r++) set_text_u8(b_label[r], T(LABELS[r]));
    set_text_u8(b_value[ROW_AUTHOR], AC_AUTHOR1 "\r\n" AC_AUTHOR2);
    set_text_u8(b_value[ROW_EMAIL], AC_EMAIL);
    set_text_u8(b_value[ROW_URL], AC_URL);
    cal_long_date(AC_YEAR, AC_MONTH, AC_DAY, 0, b, sizeof b);
    set_text_u8(b_value[ROW_DATE], b);
    set_text_u8(b_value[ROW_LICENSE], AC_LICENSE);
    SetWindowTextW(b_close, TW("Cerrar"));

    /* tamaño según el contenido, centrada sobre la calculadora */
    RECT wr, cr, pr;
    int need = layout(h);
    GetWindowRect(h, &wr);
    GetClientRect(h, &cr);
    int W = wr.right - wr.left, H = need + (wr.bottom - wr.top) - cr.bottom;
    if (g.main && IsWindowVisible(g.main) && !IsIconic(g.main)) GetWindowRect(g.main, &pr);
    else SystemParametersInfoW(SPI_GETWORKAREA, 0, &pr, 0);
    HMONITOR mon = MonitorFromRect(&pr, MONITOR_DEFAULTTONEAREST);
    MONITORINFO mi = { sizeof mi };
    GetMonitorInfoW(mon, &mi);
    int x = (pr.left + pr.right - W) / 2, y = (pr.top + pr.bottom - H) / 2;
    if (x + W > mi.rcWork.right) x = mi.rcWork.right - W;
    if (y + H > mi.rcWork.bottom) y = mi.rcWork.bottom - H;
    if (x < mi.rcWork.left) x = mi.rcWork.left;
    if (y < mi.rcWork.top) y = mi.rcWork.top;
    SetWindowPos(h, NULL, x, y, W, H, SWP_NOZORDER);
    layout(h);
    theme_apply(h);

    b_open = 1;
    ShowWindow(h, SW_SHOWNORMAL);
    SetFocus(b_close);
    MSG msg;
    while (b_open) {
        if (GetMessageW(&msg, NULL, 0, 0) <= 0) {   /* se cierra el programa: se avisa al bucle principal */
            PostQuitMessage((int)msg.wParam);
            break;
        }
        if (IsDialogMessageW(h, &msg)) continue;
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    b_open = 0;
    for (int i = 0; i < wins.n; i++) if (IsWindow(wins.h[i])) EnableWindow(wins.h[i], TRUE);
    if (g.main) SetForegroundWindow(g.main);
    DestroyWindow(h);
    DeleteObject(f_title);
    DeleteObject(f_bold);
    DeleteObject(f_link);
    if (b_icon) DestroyIcon(b_icon);
    b_icon = NULL;
}
