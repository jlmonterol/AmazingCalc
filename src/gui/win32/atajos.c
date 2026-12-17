/* atajos.c — ventana de atajos de teclado: lista las órdenes (agrupadas) con su atajo; Cambiar
 * espera la combinación nueva (Ctrl, Alt o Mayús con una letra o un número, o F1-F12), Quitar la
 * deja sin atajo y Valores de fábrica vuelve a los de siempre. Los atajos (../common/atajos.c) se
 * guardan en ventana.ini al cerrar AmazingCalc. */
#include "gui.h"
#include "atajos.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { IDS_LIST = 100, IDS_NOTE, IDS_CHANGE, IDS_REMOVE, IDS_DEFAULTS };

static HWND s_list, s_note, s_change, s_remove, s_defaults, s_close;
static int  capturing = -1;   /* orden que espera su atajo nuevo (-1 = ninguna) */
static int  eat_char;         /* se come el carácter que sigue a la tecla capturada */
static WNDPROC list_old_proc;

/* muestra un texto UTF-8 en la nota de abajo */
static void note_u8(const char *s)
{
    wchar_t *w = u8_to_w(s);
    SetWindowTextW(s_note, w ? w : L"");
    free(w);
}

static void note_default(void)
{
    note_u8(T("Elija una orden y pulse Cambiar (o doble clic); luego pulse la combinación nueva. "
              "Use Ctrl o Alt con una letra o un número, o una tecla F1-F12."));
}

/* pone un texto UTF-8 en una celda (col 0 crea la fila, con la orden como dato) */
static void set_cell(int row, int col, const char *u8, int cmd)
{
    wchar_t *w = u8_to_w(u8);
    LVITEMW it = { 0 };
    it.iItem = row;
    it.iSubItem = col;
    it.mask = LVIF_TEXT;
    it.pszText = w ? w : L"";
    if (col == 0) {
        it.mask |= LVIF_PARAM;
        it.lParam = cmd;
        SendMessageW(s_list, LVM_INSERTITEMW, 0, (LPARAM)&it);
    } else {
        SendMessageW(s_list, LVM_SETITEMTEXTW, (WPARAM)row, (LPARAM)&it);
    }
    free(w);
}

/* orden de la fila elegida, o -1 */
static int selected_cmd(void)
{
    int row = ListView_GetNextItem(s_list, -1, LVNI_SELECTED);
    if (row < 0) return -1;
    LVITEMW it = { LVIF_PARAM };
    it.iItem = row;
    SendMessageW(s_list, LVM_GETITEMW, 0, (LPARAM)&it);
    return (int)it.lParam;
}

/* llena la lista (el grupo sólo en la primera orden de cada grupo), conservando la elegida */
static void fill(void)
{
    int keep = selected_cmd();
    SendMessageW(s_list, WM_SETREDRAW, FALSE, 0);
    ListView_DeleteAllItems(s_list);
    const char *last_group = "";
    for (int c = 0; c < CMD_COUNT; c++) {
        char sc[64];
        sc_text(sc_get((CmdId)c), sc, sizeof sc);
        set_cell(c, 0, strcmp(CMDS[c].group, last_group) ? T(CMDS[c].group) : "", c);
        set_cell(c, 1, T(CMDS[c].label), c);
        set_cell(c, 2, c == capturing ? T("(pulse la combinación...)") : sc, c);
        last_group = CMDS[c].group;
    }
    if (keep < 0) keep = 0;
    ListView_SetItemState(s_list, keep, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
    ListView_EnsureVisible(s_list, keep, FALSE);
    SendMessageW(s_list, WM_SETREDRAW, TRUE, 0);
    InvalidateRect(s_list, NULL, TRUE);
}

static void stop_capture(void)
{
    capturing = -1;
    fill();
    note_default();
}

/* espera la combinación nueva para la orden elegida */
static void start_capture(void)
{
    int c = selected_cmd();
    if (c < 0) return;
    capturing = c;
    fill();
    char msg[300];
    snprintf(msg, sizeof msg, T("Pulse la combinación nueva para «%s» (Esc cancela)."), T(CMDS[c].label));
    note_u8(msg);
    SetFocus(s_list);
}

/* cambia el atajo de cmd, avisando si ya era el de otra orden (que se queda sin atajo) */
static void assign(int cmd, Shortcut s)
{
    int other = s.key ? sc_find(s) : -1;
    if (other >= 0 && other != cmd) {
        char sc[64], msg[600];
        sc_text(s, sc, sizeof sc);
        snprintf(msg, sizeof msg, T("%s ya es el atajo de «%s». ¿Pasarlo a «%s»?"), sc, T(CMDS[other].label), T(CMDS[cmd].label));
        wchar_t *w = u8_to_w(msg);
        int yes = MessageBoxW(g.shortcuts, w ? w : L"?", TW("Atajos de teclado"), MB_YESNO | MB_ICONQUESTION) == IDYES;
        free(w);
        if (!yes) return;
    }
    sc_set((CmdId)cmd, s);
    app_shortcuts_changed();
}

/* una tecla mientras se espera la combinación; 1 si la usó */
static int capture_key(UINT vk)
{
    if (vk == VK_CONTROL || vk == VK_SHIFT || vk == VK_MENU || vk == VK_LWIN || vk == VK_RWIN ||
        vk == VK_LCONTROL || vk == VK_RCONTROL || vk == VK_LSHIFT || vk == VK_RSHIFT || vk == VK_LMENU || vk == VK_RMENU)
        return 1;   /* sólo un modificador: se sigue esperando */
    Shortcut s = { 0, 0 };
    if (GetKeyState(VK_CONTROL) < 0) s.mods |= SC_CTRL;
    if (GetKeyState(VK_SHIFT) < 0) s.mods |= SC_SHIFT;
    if (GetKeyState(VK_MENU) < 0) s.mods |= SC_ALT;
    if (vk == VK_ESCAPE && !s.mods) { stop_capture(); return 1; }
    if ((vk >= 'A' && vk <= 'Z') || (vk >= '0' && vk <= '9')) s.key = (int)vk;
    else if (vk >= VK_F1 && vk <= VK_F12) s.key = SC_F(1 + (int)(vk - VK_F1));
    if (!s.key) {
        note_u8(T("Esa tecla no se puede usar: elija una letra, un número o F1-F12 (Esc cancela)."));
        return 1;
    }
    if (!sc_allowed(s)) {
        note_u8(T("Use Ctrl o Alt con la letra o el número (si no, se escribiría en la calculadora), o una tecla F1-F12."));
        return 1;
    }
    int cmd = capturing;
    capturing = -1;
    assign(cmd, s);
    fill();
    note_default();
    return 1;
}

/* la lista recibe todas las teclas mientras espera una combinación */
static LRESULT CALLBACK list_proc(HWND h, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_GETDLGCODE:
        if (capturing >= 0) return DLGC_WANTALLKEYS;
        break;
    case WM_KEYDOWN: case WM_SYSKEYDOWN:
        if (capturing >= 0) { eat_char = 1; capture_key((UINT)wp); return 0; }
        if (wp == VK_F2) { start_capture(); return 0; }
        if (wp == VK_DELETE) { SendMessageW(GetParent(h), WM_COMMAND, IDS_REMOVE, 0); return 0; }
        break;
    case WM_CHAR: case WM_SYSCHAR:
        if (eat_char || capturing >= 0) { eat_char = 0; return 0; }
        break;
    case WM_KILLFOCUS:
        if (capturing >= 0) stop_capture();
        break;
    }
    return CallWindowProcW(list_old_proc, h, msg, wp, lp);
}

/* coloca los controles */
static void layout(HWND hwnd)
{
    RECT rc;
    GetClientRect(hwnd, &rc);
    int m = S(10), bh = S(30), nh = S(40), gap = S(8);
    int lh = rc.bottom - 3 * m - bh - nh;
    MoveWindow(s_list, m, m, rc.right - 2 * m, lh, TRUE);
    MoveWindow(s_note, m, m + lh + S(4), rc.right - 2 * m, nh, TRUE);
    int y = rc.bottom - m - bh, x = m;
    int w1 = S(100), w3 = S(150), wc = S(100);
    MoveWindow(s_change, x, y, w1, bh, TRUE);   x += w1 + gap;
    MoveWindow(s_remove, x, y, w1, bh, TRUE);   x += w1 + gap;
    MoveWindow(s_defaults, x, y, w3, bh, TRUE);
    MoveWindow(s_close, rc.right - m - wc, y, wc, bh, TRUE);
    int w = rc.right - 2 * m - GetSystemMetrics(SM_CXVSCROLL) - S(4);
    int c0 = S(120), c2 = S(130);
    ListView_SetColumnWidth(s_list, 0, c0);
    ListView_SetColumnWidth(s_list, 1, w - c0 - c2 > S(150) ? w - c0 - c2 : S(150));
    ListView_SetColumnWidth(s_list, 2, c2);
}

void shortcuts_fonts_changed(void)
{
    if (!g.shortcuts) return;
    set_font_tree(g.shortcuts, g.font_ui);
    layout(g.shortcuts);
}

void shortcuts_relabel(void)
{
    if (!g.shortcuts) return;
    SetWindowTextW(g.shortcuts, TW("Atajos de teclado — AmazingCalc"));
    SetWindowTextW(s_change, TW("&Cambiar..."));
    SetWindowTextW(s_remove, TW("&Quitar"));
    SetWindowTextW(s_defaults, TW("&Valores de fábrica"));
    SetWindowTextW(s_close, TW("Cerrar"));
    const wchar_t *heads[] = { TW("Grupo"), TW("Orden"), TW("Atajo") };
    for (int j = 0; j < 3; j++) {
        LVCOLUMNW c = { LVCF_TEXT };
        c.pszText = (wchar_t *)heads[j];
        SendMessageW(s_list, LVM_SETCOLUMNW, (WPARAM)j, (LPARAM)&c);
    }
    fill();
    if (capturing < 0) note_default();
}

static HWND button(HWND parent, int id, DWORD style)
{
    return CreateWindowExW(0, L"BUTTON", L"", WS_CHILD | WS_VISIBLE | WS_TABSTOP | style, 0, 0, 0, 0, parent,
                           (HMENU)(INT_PTR)id, g.inst, NULL);
}

/* procedimiento de la ventana de atajos */
static LRESULT CALLBACK shortcuts_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_CREATE:
        g.shortcuts = hwnd;
        capturing = -1;
        s_list = CreateWindowExW(WS_EX_CLIENTEDGE, WC_LISTVIEWW, NULL,
                                 WS_CHILD | WS_VISIBLE | WS_TABSTOP | LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS,
                                 0, 0, 0, 0, hwnd, (HMENU)(INT_PTR)IDS_LIST, g.inst, NULL);
        ListView_SetExtendedListViewStyle(s_list, LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER | LVS_EX_LABELTIP);
        for (int j = 0; j < 3; j++) {
            LVCOLUMNW c = { LVCF_TEXT | LVCF_WIDTH };
            c.cx = S(100);
            c.pszText = L"";
            SendMessageW(s_list, LVM_INSERTCOLUMNW, (WPARAM)j, (LPARAM)&c);
        }
        list_old_proc = (WNDPROC)SetWindowLongPtrW(s_list, GWLP_WNDPROC, (LONG_PTR)list_proc);
        s_note     = CreateWindowExW(0, L"STATIC", L"", WS_CHILD | WS_VISIBLE | SS_NOPREFIX, 0, 0, 0, 0, hwnd,
                                     (HMENU)(INT_PTR)IDS_NOTE, g.inst, NULL);
        s_change   = button(hwnd, IDS_CHANGE, BS_DEFPUSHBUTTON);
        s_remove   = button(hwnd, IDS_REMOVE, 0);
        s_defaults = button(hwnd, IDS_DEFAULTS, 0);
        tr_tooltip(s_list, "Órdenes y sus atajos. Doble clic cambia el atajo de la orden elegida.");
        tr_tooltip(s_change, "Pulse la combinación de teclas nueva para la orden elegida.");
        tr_tooltip(s_remove, "Deja la orden elegida sin atajo.");
        tr_tooltip(s_defaults, "Vuelve a poner todos los atajos como vienen de fábrica.");
        s_close    = button(hwnd, IDCANCEL, 0);
        shortcuts_fonts_changed();
        shortcuts_relabel();
        return 0;
    case WM_SIZE:
        layout(hwnd);
        return 0;
    case WM_GETMINMAXINFO: {
        MINMAXINFO *mm = (MINMAXINFO *)lp;
        mm->ptMinTrackSize.x = S(520);
        mm->ptMinTrackSize.y = S(360);
        return 0;
    }
    case WM_NOTIFY: {
        NMHDR *n = (NMHDR *)lp;
        if (n->hwndFrom == s_list && n->code == NM_DBLCLK && capturing < 0) start_capture();
        return 0;
    }
    case WM_COMMAND:
        switch (LOWORD(wp)) {
        case IDS_CHANGE:
        case IDOK:   /* Enter */
            start_capture();
            break;
        case IDS_REMOVE: {
            int c = selected_cmd();
            if (c >= 0) {
                Shortcut none = { 0, 0 };
                sc_set((CmdId)c, none);
                app_shortcuts_changed();
                fill();
            }
            break;
        }
        case IDS_DEFAULTS:
            if (MessageBoxW(hwnd, TW("¿Volver a los atajos de teclado de fábrica?"), TW("Atajos de teclado"),
                            MB_YESNO | MB_ICONQUESTION) == IDYES) {
                sc_reset_all();
                app_shortcuts_changed();
                fill();
            }
            break;
        case IDCANCEL:   /* Esc: cancela la espera de una combinación, o cierra */
            if (capturing >= 0) stop_capture();
            else DestroyWindow(hwnd);
            break;
        }
        return 0;
    case WM_CTLCOLORSTATIC: case WM_CTLCOLORBTN:
        return theme_ctlcolor(msg, wp, lp);
    case WM_DPICHANGED: {
        RECT *r = (RECT *)lp;
        SetWindowPos(hwnd, NULL, r->left, r->top, r->right - r->left, r->bottom - r->top, SWP_NOZORDER | SWP_NOACTIVATE);
        return 0;
    }
    case WM_DESTROY:
        g.shortcuts = NULL;
        s_list = NULL;
        capturing = -1;
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

/* abre la ventana de atajos (o la trae al frente) */
void shortcuts_show(void)
{
    if (g.shortcuts) {
        if (IsIconic(g.shortcuts)) ShowWindow(g.shortcuts, SW_RESTORE);
        SetForegroundWindow(g.shortcuts);
        return;
    }
    static int registered;
    if (!registered) {
        WNDCLASSEXW wc = { sizeof wc };
        wc.lpfnWndProc = shortcuts_proc;
        wc.hInstance = g.inst;
        wc.hCursor = LoadCursorW(NULL, (LPCWSTR)IDC_ARROW);
        wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
        wc.lpszClassName = L"AmazingCalcShortcuts";
        wc.hIcon = LoadIconW(g.inst, MAKEINTRESOURCEW(1));
        RegisterClassExW(&wc);
        registered = 1;
    }
    HWND h = CreateWindowExW(0, L"AmazingCalcShortcuts", TW("Atajos de teclado — AmazingCalc"),
                             WS_OVERLAPPEDWINDOW & ~WS_MAXIMIZEBOX,
                             CW_USEDEFAULT, CW_USEDEFAULT, S(600), S(620), g.main, NULL, g.inst, NULL);
    if (!h) return;
    theme_apply(h);
    ShowWindow(h, SW_SHOWNORMAL);
    SetFocus(s_list);
}
