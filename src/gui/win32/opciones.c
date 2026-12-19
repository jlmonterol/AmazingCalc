/* opciones.c — ventana Herramientas > Opciones: idioma de la interfaz, tema de colores y pantalla
 * (símbolo decimal, separador de miles, alineación, fuente y colores del resultado; ver
 * ../common/pantalla.h), lógica, teclado horizontal, atajos de teclado y valores de fábrica.
 * Los cambios se aplican al momento y se guardan al salir (ventana.ini). */
#include "gui.h"
#include "monedas.h"
#include "ayuda.h"
#include "modos.h"
#include "pantalla.h"

#include <commdlg.h>
#include <stdio.h>
#include <stdlib.h>
#include <wchar.h>

enum {
    IDO_LLANG = 100, IDO_LANG, IDO_LTHEME, IDO_THEME, IDO_NOTE, IDO_CLOSE,
    IDO_FRAME, IDO_LDEC, IDO_DEC, IDO_LGROUP, IDO_GROUP, IDO_LALIGN, IDO_ALIGN,
    IDO_LFONT, IDO_FONTNAME, IDO_FONT, IDO_FONTRESET, IDO_LCOLOR, IDO_RCOLOR, IDO_PCOLOR, IDO_COLORRESET,
    IDO_SAMPLE, IDO_INPUTNOTE, IDO_LLOGIC, IDO_LOGIC, IDO_PAREN, IDO_HORIZ, IDO_SHORTCUTS, IDO_FACTORY,
    IDO_LHELP, IDO_HELP, IDO_CURAUTO
};

static HWND o_llang, o_lang, o_ltheme, o_theme, o_note, o_close;   /* idioma y tema */
static HWND o_frame, o_ldec, o_dec, o_lgroup, o_group, o_lalign, o_align;   /* pantalla */
static HWND o_lfont, o_fontname, o_font, o_fontreset, o_lcolor, o_rcolor, o_pcolor, o_colorreset;
static HWND o_sample, o_inputnote;
static HWND o_llogic, o_logic, o_paren;   /* lógica de cálculo y paréntesis */
static HWND o_horiz, o_shortcuts, o_factory;   /* teclado horizontal, atajos y valores de fábrica */
static HWND o_lhelp, o_help;                   /* ayuda: globos y barra de estado */
static HWND o_curauto;                         /* tasas de las monedas al abrir */
static int  o_filling;   /* se están llenando las listas: no son cambios del usuario */

static HWND child(HWND parent, const wchar_t *cls, DWORD style, int id)
{
    return CreateWindowExW(0, cls, NULL, WS_CHILD | WS_VISIBLE | style, 0, 0, 0, 0, parent,
                           (HMENU)(INT_PTR)id, g.inst, NULL);
}

static void set_text_u8(HWND h, const char *s)
{
    wchar_t *w = u8_to_w(s);
    SetWindowTextW(h, w ? w : L"");
    free(w);
}

/* coloca los controles */
static void layout(HWND hwnd)
{
    RECT rc;
    GetClientRect(hwnd, &rc);
    int m = S(14), lw = S(130), h = S(26), gap = S(9), x2 = m + lw, fw = rc.right - x2 - m;
    int y = m;
    MoveWindow(o_llang, m, y, lw, h, TRUE);
    MoveWindow(o_lang, x2, y, fw, S(200), TRUE);
    y += h + gap;
    MoveWindow(o_ltheme, m, y, lw, h, TRUE);
    MoveWindow(o_theme, x2, y, fw, S(200), TRUE);
    y += h + gap;
    MoveWindow(o_llogic, m, y, lw, h, TRUE);
    MoveWindow(o_logic, x2, y, fw, S(200), TRUE);
    y += h + S(4);
    MoveWindow(o_paren, x2, y, fw, h, TRUE);
    y += h;
    MoveWindow(o_horiz, x2, y, fw, h, TRUE);
    y += h;
    MoveWindow(o_curauto, x2, y, fw, h, TRUE);
    y += h + gap;
    MoveWindow(o_lhelp, m, y, lw, h, TRUE);
    MoveWindow(o_help, x2, y, fw, S(200), TRUE);
    y += h + gap + S(4);

    /* recuadro de la pantalla */
    int fy = y;
    y += S(22);
    int im = m + S(10), ilw = lw - S(10), ix2 = im + ilw, ifw = rc.right - m - S(10) - ix2;
    MoveWindow(o_ldec, im, y, ilw, h, TRUE);   MoveWindow(o_dec, ix2, y, ifw, S(200), TRUE);   y += h + gap;
    MoveWindow(o_lgroup, im, y, ilw, h, TRUE); MoveWindow(o_group, ix2, y, ifw, S(200), TRUE); y += h + gap;
    MoveWindow(o_lalign, im, y, ilw, h, TRUE); MoveWindow(o_align, ix2, y, ifw, S(200), TRUE); y += h + gap;
    MoveWindow(o_lfont, im, y, ilw, h, TRUE);
    MoveWindow(o_fontname, ix2, y, ifw, h, TRUE);                                              y += h + S(4);
    int bw = (ifw - gap) / 2;
    MoveWindow(o_font, ix2, y, bw, S(28), TRUE);
    MoveWindow(o_fontreset, ix2 + bw + gap, y, ifw - bw - gap, S(28), TRUE);                   y += S(28) + gap;
    MoveWindow(o_lcolor, im, y, ilw, h, TRUE);
    MoveWindow(o_rcolor, ix2, y, bw, S(28), TRUE);
    MoveWindow(o_pcolor, ix2 + bw + gap, y, ifw - bw - gap, S(28), TRUE);                      y += S(28) + S(4);
    MoveWindow(o_colorreset, ix2, y, ifw, S(28), TRUE);                                        y += S(28) + gap;
    MoveWindow(o_sample, im, y, rc.right - 2 * im, S(24), TRUE);                               y += S(24) + S(4);
    MoveWindow(o_inputnote, im, y, rc.right - 2 * im, S(36), TRUE);                            y += S(36) + gap;
    MoveWindow(o_frame, m, fy, rc.right - 2 * m, y - fy, TRUE);
    y += gap;
    int hw = (rc.right - 2 * m - gap) / 2;
    MoveWindow(o_shortcuts, m, y, hw, S(30), TRUE);
    MoveWindow(o_factory, m + hw + gap, y, rc.right - 2 * m - hw - gap, S(30), TRUE);
    y += S(30) + gap;
    MoveWindow(o_note, m, y, rc.right - 2 * m - S(110), S(36), TRUE);
    MoveWindow(o_close, rc.right - m - S(100), rc.bottom - m - S(30), S(100), S(30), TRUE);
}

/* nombre de la fuente del resultado y ejemplo de número con las opciones actuales */
static void show_display(void)
{
    char buf[200];
    if (disp.font[0]) snprintf(buf, sizeof buf, "%s, %d pt", disp.font, disp.font_size ? disp.font_size : 22);
    else snprintf(buf, sizeof buf, "%s (Segoe UI Semibold, %d pt)", T("Normal"), disp.font_size ? disp.font_size : 22);
    set_text_u8(o_fontname, buf);
    char shown[120];
    disp_localize("-1234567.891", shown, sizeof shown);
    snprintf(buf, sizeof buf, "%s  %s", T("Ejemplo:"), shown);
    set_text_u8(o_sample, buf);
}

/* elecciones de la pantalla en las listas */
static void select_display(void)
{
    o_filling = 1;
    SendMessageW(o_dec, CB_SETCURSEL, (WPARAM)disp.dec_comma, 0);
    SendMessageW(o_group, CB_SETCURSEL, (WPARAM)disp.group, 0);
    SendMessageW(o_align, CB_SETCURSEL, (WPARAM)disp.align, 0);
    o_filling = 0;
    show_display();
}

/* cambio de idioma: textos y nombres de los temas */
void options_relabel(void)
{
    if (!g.options) return;
    o_filling = 1;
    SetWindowTextW(g.options, TW("Opciones — AmazingCalc"));
    SetWindowTextW(o_llang, TW("&Idioma:"));
    SetWindowTextW(o_ltheme, TW("&Tema:"));
    SetWindowTextW(o_note, TW("Los cambios se aplican al momento en todas las ventanas y se guardan al salir."));
    SetWindowTextW(o_close, TW("Cerrar"));
    SetWindowTextW(o_frame, TW("Pantalla"));
    SetWindowTextW(o_ldec, TW("Símbolo &decimal:"));
    SetWindowTextW(o_lgroup, TW("Separador de &miles:"));
    SetWindowTextW(o_lalign, TW("&Alineación:"));
    SetWindowTextW(o_lfont, TW("Fuente del resultado:"));
    SetWindowTextW(o_font, TW("&Fuente..."));
    SetWindowTextW(o_fontreset, TW("Fuente normal"));
    SetWindowTextW(o_lcolor, TW("Colores:"));
    SetWindowTextW(o_rcolor, TW("&Resultado..."));
    SetWindowTextW(o_pcolor, TW("Fondo de la &pantalla..."));
    SetWindowTextW(o_colorreset, TW("Restablecer colores del tema"));
    SetWindowTextW(o_llogic, TW("&Lógica:"));
    SetWindowTextW(o_paren, TW("&Completar paréntesis al calcular"));
    SetWindowTextW(o_horiz, TW("Teclado &horizontal (funciones a la izquierda)"));
    SetWindowTextW(o_curauto, TW("Actualizar las tasas de las &monedas una vez al día al abrir"));
    SendMessageW(o_curauto, BM_SETCHECK, cur_prefs.auto_daily ? BST_CHECKED : BST_UNCHECKED, 0);
    SetWindowTextW(o_shortcuts, TW("Atajos de &teclado..."));
    SetWindowTextW(o_factory, TW("&Valores de fábrica..."));
    SetWindowTextW(o_lhelp, TW("A&yuda:"));
    SendMessageW(o_help, CB_RESETCONTENT, 0, 0);
    for (int i = 0; i < HELP_COUNT; i++) SendMessageW(o_help, CB_ADDSTRING, 0, (LPARAM)TW(help_mode_name((HelpMode)i)));
    SendMessageW(o_help, CB_SETCURSEL, (WPARAM)help_mode, 0);
    SendMessageW(o_horiz, BM_SETCHECK, g.landscape ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(o_logic, CB_RESETCONTENT, 0, 0);
    for (int i = 0; i < LOGIC_COUNT; i++) SendMessageW(o_logic, CB_ADDSTRING, 0, (LPARAM)TW(logic_name((Logic)i)));
    SendMessageW(o_logic, CB_SETCURSEL, (WPARAM)g.logic, 0);
    SendMessageW(o_paren, BM_SETCHECK, g.autoparen ? BST_CHECKED : BST_UNCHECKED, 0);
    SetWindowTextW(o_inputnote, TW("Sólo cambia cómo se muestran los resultados: la entrada se escribe con punto decimal y la coma separa los argumentos, p. ej. max(1.5, 2)."));
    /* los idiomas se nombran en su propio idioma */
    SendMessageW(o_lang, CB_RESETCONTENT, 0, 0);
    SendMessageW(o_lang, CB_ADDSTRING, 0, (LPARAM)L"Español");
    SendMessageW(o_lang, CB_ADDSTRING, 0, (LPARAM)L"English");
    SendMessageW(o_lang, CB_SETCURSEL, (WPARAM)calc_get_language(), 0);
    SendMessageW(o_theme, CB_RESETCONTENT, 0, 0);
    for (int i = 0; i < THEME_COUNT; i++) SendMessageW(o_theme, CB_ADDSTRING, 0, (LPARAM)TW(THEMES[i].name));
    SendMessageW(o_theme, CB_SETCURSEL, (WPARAM)g.theme, 0);
    SendMessageW(o_dec, CB_RESETCONTENT, 0, 0);
    SendMessageW(o_dec, CB_ADDSTRING, 0, (LPARAM)TW("Punto (1.5)"));
    SendMessageW(o_dec, CB_ADDSTRING, 0, (LPARAM)TW("Coma (1,5)"));
    SendMessageW(o_group, CB_RESETCONTENT, 0, 0);
    for (int i = 0; i < GROUP_COUNT; i++) SendMessageW(o_group, CB_ADDSTRING, 0, (LPARAM)TW(disp_group_name((DispGroup)i)));
    SendMessageW(o_align, CB_RESETCONTENT, 0, 0);
    SendMessageW(o_align, CB_ADDSTRING, 0, (LPARAM)TW("Izquierda"));
    SendMessageW(o_align, CB_ADDSTRING, 0, (LPARAM)TW("Centro"));
    SendMessageW(o_align, CB_ADDSTRING, 0, (LPARAM)TW("Derecha"));
    o_filling = 0;
    select_display();
}

void options_sync(void)
{
    if (!g.options) return;
    o_filling = 1;
    SendMessageW(o_logic, CB_SETCURSEL, (WPARAM)g.logic, 0);
    SendMessageW(o_paren, BM_SETCHECK, g.autoparen ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(o_horiz, BM_SETCHECK, g.landscape ? BST_CHECKED : BST_UNCHECKED, 0);
    o_filling = 0;
}

void options_fonts_changed(void)
{
    if (!g.options) return;
    set_font_tree(g.options, g.font_ui);
    layout(g.options);
}

/* aplica un cambio de la pantalla */
static void display_changed(void)
{
    app_display_changed();
    select_display();
}

/* cuadro de fuentes de Windows para el resultado */
static void choose_font(HWND owner)
{
    LOGFONTW lf = { 0 };
    HDC dc = GetDC(owner);
    lf.lfHeight = -MulDiv(disp.font_size ? disp.font_size : 22, GetDeviceCaps(dc, LOGPIXELSY), 72);
    ReleaseDC(owner, dc);
    wchar_t *face = u8_to_w(disp.font[0] ? disp.font : "Segoe UI Semibold");
    if (face) { wcsncpy(lf.lfFaceName, face, LF_FACESIZE - 1); free(face); }
    lf.lfWeight = disp.font[0] ? FW_NORMAL : FW_SEMIBOLD;
    CHOOSEFONTW cf = { sizeof cf };
    cf.hwndOwner = owner;
    cf.lpLogFont = &lf;
    cf.Flags = CF_SCREENFONTS | CF_INITTOLOGFONTSTRUCT | CF_NOSCRIPTSEL | CF_LIMITSIZE;
    cf.nSizeMin = 8;
    cf.nSizeMax = 72;
    if (!ChooseFontW(&cf)) return;
    char *u = w_to_u8(lf.lfFaceName);
    if (u) { snprintf(disp.font, sizeof disp.font, "%s", u); free(u); }
    disp.font_size = cf.iPointSize / 10;
    display_changed();
}

/* cuadro de colores de Windows; *color en 0xRRGGBB (DISP_COLOR_THEME: el del tema, rgb_default) */
static void choose_color(HWND owner, unsigned *color, unsigned rgb_default)
{
    static COLORREF custom[16];
    unsigned c = *color != DISP_COLOR_THEME ? *color : rgb_default;
    CHOOSECOLORW cc = { sizeof cc };
    cc.hwndOwner = owner;
    cc.rgbResult = TC(c);
    cc.lpCustColors = custom;
    cc.Flags = CC_FULLOPEN | CC_RGBINIT;
    if (!ChooseColorW(&cc)) return;
    *color = ((unsigned)GetRValue(cc.rgbResult) << 16) | ((unsigned)GetGValue(cc.rgbResult) << 8) | GetBValue(cc.rgbResult);
    display_changed();
}

/* Cierra la ventana devolviendo antes la activación a la calculadora: si no, después de usar el
 * cuadro de colores Windows activaba otra aplicación y AmazingCalc quedaba detrás (parecía minimizarse). */
static void close_options(HWND hwnd)
{
    if (g.main) {
        if (IsIconic(g.main)) ShowWindow(g.main, SW_RESTORE);
        SetForegroundWindow(g.main);
    }
    DestroyWindow(hwnd);
}

static LRESULT CALLBACK options_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_CREATE:
        g.options = hwnd;
        o_llang  = child(hwnd, L"STATIC", SS_CENTERIMAGE, IDO_LLANG);
        o_lang   = child(hwnd, L"COMBOBOX", WS_TABSTOP | CBS_DROPDOWNLIST, IDO_LANG);
        o_ltheme = child(hwnd, L"STATIC", SS_CENTERIMAGE, IDO_LTHEME);
        o_theme  = child(hwnd, L"COMBOBOX", WS_TABSTOP | CBS_DROPDOWNLIST, IDO_THEME);
        o_llogic = child(hwnd, L"STATIC", SS_CENTERIMAGE, IDO_LLOGIC);
        o_logic  = child(hwnd, L"COMBOBOX", WS_TABSTOP | CBS_DROPDOWNLIST, IDO_LOGIC);
        o_paren  = child(hwnd, L"BUTTON", WS_TABSTOP | BS_AUTOCHECKBOX, IDO_PAREN);
        o_horiz  = child(hwnd, L"BUTTON", WS_TABSTOP | BS_AUTOCHECKBOX, IDO_HORIZ);
        o_curauto = child(hwnd, L"BUTTON", WS_TABSTOP | BS_AUTOCHECKBOX, IDO_CURAUTO);
        o_frame  = child(hwnd, L"BUTTON", BS_GROUPBOX, IDO_FRAME);
        o_ldec   = child(hwnd, L"STATIC", SS_CENTERIMAGE, IDO_LDEC);
        o_dec    = child(hwnd, L"COMBOBOX", WS_TABSTOP | CBS_DROPDOWNLIST, IDO_DEC);
        o_lgroup = child(hwnd, L"STATIC", SS_CENTERIMAGE, IDO_LGROUP);
        o_group  = child(hwnd, L"COMBOBOX", WS_TABSTOP | CBS_DROPDOWNLIST, IDO_GROUP);
        o_lalign = child(hwnd, L"STATIC", SS_CENTERIMAGE, IDO_LALIGN);
        o_align  = child(hwnd, L"COMBOBOX", WS_TABSTOP | CBS_DROPDOWNLIST, IDO_ALIGN);
        o_lfont  = child(hwnd, L"STATIC", SS_CENTERIMAGE, IDO_LFONT);
        o_fontname = child(hwnd, L"STATIC", SS_CENTERIMAGE | SS_NOPREFIX | SS_ENDELLIPSIS, IDO_FONTNAME);
        o_font   = child(hwnd, L"BUTTON", WS_TABSTOP, IDO_FONT);
        o_fontreset = child(hwnd, L"BUTTON", WS_TABSTOP, IDO_FONTRESET);
        o_lcolor = child(hwnd, L"STATIC", SS_CENTERIMAGE, IDO_LCOLOR);
        o_rcolor = child(hwnd, L"BUTTON", WS_TABSTOP, IDO_RCOLOR);
        o_pcolor = child(hwnd, L"BUTTON", WS_TABSTOP, IDO_PCOLOR);
        o_colorreset = child(hwnd, L"BUTTON", WS_TABSTOP, IDO_COLORRESET);
        o_sample = child(hwnd, L"STATIC", SS_CENTERIMAGE | SS_NOPREFIX, IDO_SAMPLE);
        o_inputnote = child(hwnd, L"STATIC", SS_NOPREFIX, IDO_INPUTNOTE);
        o_shortcuts = child(hwnd, L"BUTTON", WS_TABSTOP, IDO_SHORTCUTS);
        o_factory = child(hwnd, L"BUTTON", WS_TABSTOP, IDO_FACTORY);
        o_lhelp  = child(hwnd, L"STATIC", SS_CENTERIMAGE, IDO_LHELP);
        o_help   = child(hwnd, L"COMBOBOX", WS_TABSTOP | CBS_DROPDOWNLIST, IDO_HELP);
        tr_tooltip(o_lang, "Idioma de los menús, las ventanas, los mensajes y las tablas.");
        tr_tooltip(o_theme, "Colores de todas las ventanas: Claro, Oscuro o Ámbar.");
        tr_tooltip(o_logic, "Algebraica respeta la prioridad (1 + 2 × 3 = 7); como se introduce calcula de izquierda a derecha (= 9); RPN usa una pila (3 Enter 2 +).");
        tr_tooltip(o_paren, "Al calcular, cierra los paréntesis que falten: sin(30 se calcula como sin(30).");
        tr_tooltip(o_horiz, "Pone las funciones a la izquierda y los números a la derecha, en una ventana más ancha.");
        tr_tooltip(o_curauto, "Al abrir AmazingCalc, si hay internet y no se hizo hoy, baja las tasas del día de las monedas (en segundo plano).");
        tr_tooltip(o_help, "Qué ayuda se muestra al pasar el ratón por las teclas, los botones y los menús.");
        tr_tooltip(o_dec, "Símbolo con que se muestran los decimales del resultado. Al escribir se usa siempre el punto.");
        tr_tooltip(o_group, "Separador de los miles en el resultado.");
        tr_tooltip(o_align, "Posición del resultado en la pantalla.");
        tr_tooltip(o_font, "Elegir la fuente y el tamaño del resultado.");
        tr_tooltip(o_fontreset, "Volver a la fuente normal del resultado.");
        tr_tooltip(o_rcolor, "Elegir el color del resultado.");
        tr_tooltip(o_pcolor, "Elegir el color de fondo de la pantalla.");
        tr_tooltip(o_colorreset, "Volver a los colores del tema.");
        tr_tooltip(o_shortcuts, "Cambiar las teclas que abren cada orden.");
        tr_tooltip(o_factory, "Borra la configuración (idioma, tema, pantalla, modo, teclado y atajos) y vuelve a abrir AmazingCalc. No toca la memoria, las funciones ni las tablas.");
        o_note   = child(hwnd, L"STATIC", 0, IDO_NOTE);
        o_close  = child(hwnd, L"BUTTON", WS_TABSTOP | BS_DEFPUSHBUTTON, IDO_CLOSE);
        options_relabel();
        options_fonts_changed();
        return 0;
    case WM_SIZE:
        layout(hwnd);
        return 0;
    case WM_COMMAND:
        switch (LOWORD(wp)) {
        case IDO_LANG:
            if (HIWORD(wp) == CBN_SELCHANGE && !o_filling)
                app_set_language((CalcLang)SendMessageW(o_lang, CB_GETCURSEL, 0, 0));
            break;
        case IDO_THEME:
            if (HIWORD(wp) == CBN_SELCHANGE && !o_filling)
                app_set_theme((ThemeId)SendMessageW(o_theme, CB_GETCURSEL, 0, 0));
            break;
        case IDO_LOGIC:
            if (HIWORD(wp) == CBN_SELCHANGE && !o_filling)
                app_set_logic((int)SendMessageW(o_logic, CB_GETCURSEL, 0, 0));
            break;
        case IDO_PAREN:
            if (HIWORD(wp) == BN_CLICKED)
                app_set_autoparen(SendMessageW(o_paren, BM_GETCHECK, 0, 0) == BST_CHECKED);
            break;
        case IDO_HORIZ:
            if (HIWORD(wp) == BN_CLICKED && !o_filling)
                app_set_landscape(SendMessageW(o_horiz, BM_GETCHECK, 0, 0) == BST_CHECKED);
            break;
        case IDO_HELP:
            if (HIWORD(wp) == CBN_SELCHANGE && !o_filling) {
                help_mode = (int)SendMessageW(o_help, CB_GETCURSEL, 0, 0);
                app_help_mode_changed();
            }
            break;
        case IDO_SHORTCUTS:
            shortcuts_show();
            break;
        case IDO_CURAUTO:
            if (HIWORD(wp) == BN_CLICKED) {
                cur_prefs.auto_daily = SendMessageW(o_curauto, BM_GETCHECK, 0, 0) == BST_CHECKED;
                if (cur_due_today()) currency_update_start(1);   /* recién activada: la de hoy */
            }
            break;
        case IDO_FACTORY:
            app_factory_reset(hwnd);
            break;
        case IDO_DEC:
            if (HIWORD(wp) == CBN_SELCHANGE && !o_filling) {
                disp.dec_comma = (int)SendMessageW(o_dec, CB_GETCURSEL, 0, 0) == 1;
                display_changed();   /* el separador de miles cambia si era el mismo símbolo */
            }
            break;
        case IDO_GROUP:
            if (HIWORD(wp) == CBN_SELCHANGE && !o_filling) {
                disp.group = (DispGroup)SendMessageW(o_group, CB_GETCURSEL, 0, 0);
                /* el separador elegido manda: si es el símbolo decimal, éste pasa al otro */
                if (disp.group == GROUP_COMMA) disp.dec_comma = 0;
                if (disp.group == GROUP_DOT) disp.dec_comma = 1;
                display_changed();
            }
            break;
        case IDO_ALIGN:
            if (HIWORD(wp) == CBN_SELCHANGE && !o_filling) {
                disp.align = (DispAlign)SendMessageW(o_align, CB_GETCURSEL, 0, 0);
                display_changed();
            }
            break;
        case IDO_FONT:
            choose_font(hwnd);
            break;
        case IDO_FONTRESET:
            disp.font[0] = 0;
            disp.font_size = 0;
            display_changed();
            break;
        case IDO_RCOLOR:
            choose_color(hwnd, &disp.result_color, g.th->text);
            break;
        case IDO_PCOLOR:
            choose_color(hwnd, &disp.panel_color, g.th->panel);
            break;
        case IDO_COLORRESET:
            disp.result_color = disp.panel_color = DISP_COLOR_THEME;
            display_changed();
            break;
        case IDO_CLOSE:
        case IDOK:       /* Enter */
        case IDCANCEL:   /* Esc */
            close_options(hwnd);
            break;
        }
        return 0;
    case WM_CLOSE:
        close_options(hwnd);
        return 0;
    case WM_CTLCOLORSTATIC: case WM_CTLCOLOREDIT: case WM_CTLCOLORLISTBOX: case WM_CTLCOLORBTN: {
        LRESULT br = theme_ctlcolor(msg, wp, lp);
        if ((HWND)lp == o_sample) SetTextColor((HDC)wp, TC(g.th->accent));
        if ((HWND)lp == o_inputnote) SetTextColor((HDC)wp, TC(g.th->dim));
        return br;
    }
    case WM_DPICHANGED: {
        RECT *r = (RECT *)lp;
        SetWindowPos(hwnd, NULL, r->left, r->top, r->right - r->left, r->bottom - r->top, SWP_NOZORDER | SWP_NOACTIVATE);
        return 0;
    }
    case WM_DESTROY:
        g.options = NULL;
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

/* abre la ventana Opciones (o la trae al frente) */
void options_show(void)
{
    if (g.options) {
        SetForegroundWindow(g.options);
        return;
    }
    static int registered;
    if (!registered) {
        WNDCLASSEXW wc = { sizeof wc };
        wc.lpfnWndProc = options_proc;
        wc.hInstance = g.inst;
        wc.hCursor = LoadCursorW(NULL, (LPCWSTR)IDC_ARROW);
        wc.hbrBackground = theme_brush_back();
        wc.lpszClassName = L"AmazingCalcOptions";
        wc.hIcon = LoadIconW(g.inst, MAKEINTRESOURCEW(1));
        RegisterClassExW(&wc);
        registered = 1;
    }
    /* cerca de la esquina superior izquierda de la calculadora */
    RECT r;
    GetWindowRect(g.main, &r);
    HWND h = CreateWindowExW(0, L"AmazingCalcOptions", L"", WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU,
                             r.left + S(30), r.top + S(40), S(480), S(766), g.main, NULL, g.inst, NULL);
    if (!h) return;
    theme_apply(h);
    ShowWindow(h, SW_SHOWNORMAL);
    SetFocus(o_lang);
}
