/* tema.c — aplica el tema de colores (Claro, Oscuro, Ámbar) a las ventanas de Windows.
 *
 * Qué pinta cada parte:
 *  - La ventana principal y sus teclas se dibujan en app.c con los colores de g.th.
 *  - Las otras ventanas llaman a theme_apply() al crearse: fondo, barra de título, controles.
 *  - Los cuadros de texto, etiquetas y listas toman sus colores de theme_ctlcolor(), que cada
 *    ventana llama al recibir los mensajes WM_CTLCOLOR*.
 *  - Los botones se pintan aquí (subclase button_proc) en los temas oscuros; en el Claro quedan
 *    los botones normales de Windows.
 *  - Los menús desplegables, barras de desplazamiento y listas usan el modo oscuro de Windows
 *    10/11 (funciones de uxtheme.dll sin nombre público, que se buscan por número y se omiten si
 *    no existen). La barra de menús de la ventana principal se dibuja en app.c.
 */
#include "gui.h"

#include <dwmapi.h>
#include <uxtheme.h>
#include <stdlib.h>
#include <wchar.h>

/* atributos de DwmSetWindowAttribute que pueden faltar en cabeceras antiguas */
#define ATTR_DARK_TITLE   20   /* DWMWA_USE_IMMERSIVE_DARK_MODE: barra de título oscura */
#define ATTR_BORDER_COLOR 34   /* DWMWA_BORDER_COLOR (Windows 11) */
#define ATTR_CAPTION      35   /* DWMWA_CAPTION_COLOR (Windows 11) */
#define ATTR_CAPTION_TEXT 36   /* DWMWA_TEXT_COLOR (Windows 11) */
#define COLOR_DEFAULT_DWM 0xFFFFFFFFu   /* DWMWA_COLOR_DEFAULT: color del sistema */

/* funciones de uxtheme.dll que sólo se exportan por número (Windows 10 1903 y posteriores) */
typedef BOOL (WINAPI *AllowDarkFn)(HWND, BOOL);   /* n.º 133: AllowDarkModeForWindow */
typedef int  (WINAPI *AppModeFn)(int);            /* n.º 135: SetPreferredAppMode */
typedef void (WINAPI *FlushFn)(void);             /* n.º 136: FlushMenuThemes */
static AllowDarkFn allow_dark;
static AppModeFn   set_app_mode;
static FlushFn     flush_menus;

static HBRUSH br_back, br_panel, br_border;   /* pinceles del tema actual */

COLORREF TC(unsigned rgb)
{
    return RGB((rgb >> 16) & 0xFF, (rgb >> 8) & 0xFF, rgb & 0xFF);
}

HBRUSH theme_brush_back(void)  { return br_back; }
HBRUSH theme_brush_panel(void) { return br_panel; }

/* busca las funciones de modo oscuro de uxtheme.dll (una sola vez) */
static void load_dark_api(void)
{
    static int loaded;
    if (loaded) return;
    loaded = 1;
    HMODULE ux = LoadLibraryExW(L"uxtheme.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (!ux) return;
    allow_dark   = (AllowDarkFn)(void (*)(void))GetProcAddress(ux, MAKEINTRESOURCEA(133));
    set_app_mode = (AppModeFn)(void (*)(void))GetProcAddress(ux, MAKEINTRESOURCEA(135));
    flush_menus  = (FlushFn)(void (*)(void))GetProcAddress(ux, MAKEINTRESOURCEA(136));
}

/* elige el tema actual: colores, pinceles y modo oscuro de los menús */
void theme_set(ThemeId id)
{
    if ((int)id < 0 || id >= THEME_COUNT) id = THEME_LIGHT;
    g.theme = id;
    g.th = &THEMES[id];
    load_dark_api();
    /* menús desplegables oscuros o claros: 2 = siempre oscuro, 3 = siempre claro */
    if (set_app_mode) set_app_mode(g.th->dark ? 2 : 3);
    if (flush_menus) flush_menus();
    HBRUSH old[] = { br_back, br_panel, br_border };
    br_back   = CreateSolidBrush(TC(g.th->back));
    br_panel  = CreateSolidBrush(TC(g.th->panel));
    br_border = CreateSolidBrush(TC(g.th->border));
    for (int i = 0; i < 3; i++) if (old[i]) DeleteObject(old[i]);
}

/* ---------- botones pintados con los colores del tema ---------- */

#define PROP_HOT L"AmazingCalcHot"   /* propiedad del botón: 1 si el ratón está encima */

static void paint_button(HWND h, HDC dc)
{
    RECT r;
    GetClientRect(h, &r);
    const Theme *t = g.th;
    LONG style = GetWindowLongW(h, GWL_STYLE);
    int def = (style & BS_TYPEMASK) == BS_DEFPUSHBUTTON;
    int pressed = (SendMessageW(h, BM_GETSTATE, 0, 0) & BST_PUSHED) != 0;
    int hot = GetPropW(h, PROP_HOT) != NULL;
    int enabled = IsWindowEnabled(h);
    COLORREF bg = TC(def ? t->accent : hot ? t->button_hot : t->button);
    COLORREF fg = TC(def ? t->on_accent : t->text);
    if (!enabled) { bg = TC(t->key_off_back); fg = TC(t->key_off_text); }
    if (pressed) bg = RGB(GetRValue(bg) * 80 / 100, GetGValue(bg) * 80 / 100, GetBValue(bg) * 80 / 100);

    /* fondo de la ventana alrededor de las esquinas redondeadas */
    HWND parent = GetParent(h);
    HBRUSH around = (HBRUSH)SendMessageW(parent, WM_CTLCOLORBTN, (WPARAM)dc, (LPARAM)h);
    FillRect(dc, &r, around ? around : br_back);
    HBRUSH b = CreateSolidBrush(bg);
    HPEN p = CreatePen(PS_SOLID, 1, def ? bg : TC(t->key_border));
    HGDIOBJ ob = SelectObject(dc, b), op = SelectObject(dc, p);
    RoundRect(dc, r.left, r.top, r.right, r.bottom, S(6), S(6));
    SelectObject(dc, ob);
    SelectObject(dc, op);
    DeleteObject(b);
    DeleteObject(p);

    wchar_t text[256];
    GetWindowTextW(h, text, 256);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, fg);
    HGDIOBJ of = SelectObject(dc, (HFONT)SendMessageW(h, WM_GETFONT, 0, 0));
    UINT ui = (UINT)SendMessageW(h, WM_QUERYUISTATE, 0, 0);
    DrawTextW(dc, text, -1, &r, DT_CENTER | DT_VCENTER | DT_SINGLELINE | ((ui & UISF_HIDEACCEL) ? DT_HIDEPREFIX : 0));
    SelectObject(dc, of);
    if (GetFocus() == h && !(ui & UISF_HIDEFOCUS)) {
        RECT f = r;
        InflateRect(&f, -S(3), -S(3));
        SetTextColor(dc, fg);
        DrawFocusRect(dc, &f);
    }
}

/* subclase de los botones: en los temas oscuros los dibuja con los colores del tema */
static LRESULT CALLBACK button_proc(HWND h, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR id, DWORD_PTR ref)
{
    (void)id; (void)ref;
    if (!g.th->dark) return DefSubclassProc(h, msg, wp, lp);   /* tema Claro: botón normal */
    switch (msg) {
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(h, &ps);
        paint_button(h, dc);
        EndPaint(h, &ps);
        return 0;
    }
    case WM_ERASEBKGND:
        return 1;
    case WM_MOUSEMOVE:
        if (!GetPropW(h, PROP_HOT)) {
            SetPropW(h, PROP_HOT, (HANDLE)1);
            TRACKMOUSEEVENT tme = { sizeof tme, TME_LEAVE, h, 0 };
            TrackMouseEvent(&tme);
            InvalidateRect(h, NULL, FALSE);
        }
        break;
    case WM_MOUSELEAVE:
        RemovePropW(h, PROP_HOT);
        InvalidateRect(h, NULL, FALSE);
        break;
    case WM_NCDESTROY:
        RemovePropW(h, PROP_HOT);
        break;
    case BM_SETSTATE: case BM_SETSTYLE: case WM_SETFOCUS: case WM_KILLFOCUS: case WM_ENABLE:
    case WM_SETTEXT: case WM_LBUTTONDOWN: case WM_LBUTTONUP: case WM_KEYDOWN: case WM_KEYUP:
    case WM_UPDATEUISTATE: {
        /* el control a veces se pinta solo al cambiar de estado: se vuelve a pintar encima */
        LRESULT res = DefSubclassProc(h, msg, wp, lp);
        InvalidateRect(h, NULL, FALSE);
        return res;
    }
    }
    return DefSubclassProc(h, msg, wp, lp);
}

/* ---------- listas (ListView): color del texto de los encabezados ---------- */

static LRESULT CALLBACK listview_proc(HWND h, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR id, DWORD_PTR ref)
{
    (void)id; (void)ref;
    if (msg == WM_NOTIFY && g.th->dark) {
        NMHDR *nh = (NMHDR *)lp;
        if (nh->hwndFrom == ListView_GetHeader(h) && nh->code == NM_CUSTOMDRAW) {
            NMCUSTOMDRAW *cd = (NMCUSTOMDRAW *)lp;
            if (cd->dwDrawStage == CDDS_PREPAINT) return CDRF_NOTIFYITEMDRAW;
            if (cd->dwDrawStage == CDDS_ITEMPREPAINT) {
                SetTextColor(cd->hdc, TC(g.th->text));
                return CDRF_DODEFAULT;
            }
        }
    }
    return DefSubclassProc(h, msg, wp, lp);
}

/* ---------- borde de cuadros de texto y listas ---------- */

/* El borde hundido (WS_EX_CLIENTEDGE) se dibuja siempre en colores claros: en los temas
 * oscuros se pinta encima un marco con el color de borde del tema. */
static LRESULT CALLBACK edge_proc(HWND h, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR id, DWORD_PTR ref)
{
    (void)id; (void)ref;
    LRESULT res = DefSubclassProc(h, msg, wp, lp);
    if ((msg == WM_NCPAINT || msg == WM_SETFOCUS || msg == WM_KILLFOCUS) && g.th->dark &&
        (GetWindowLongW(h, GWL_EXSTYLE) & WS_EX_CLIENTEDGE)) {
        RECT r;
        GetWindowRect(h, &r);
        OffsetRect(&r, -r.left, -r.top);
        HDC dc = GetWindowDC(h);
        HBRUSH b = CreateSolidBrush(TC(GetFocus() == h ? g.th->accent : g.th->border));
        FrameRect(dc, &r, b);          /* línea exterior: borde (o acento si tiene el foco) */
        InflateRect(&r, -1, -1);
        FrameRect(dc, &r, br_panel);   /* línea interior: color del panel */
        DeleteObject(b);
        ReleaseDC(h, dc);
    }
    return res;
}

/* ---------- aplicar el tema a una ventana ---------- */

/* aplica el tema a un control según su clase */
static BOOL CALLBACK apply_child(HWND h, LPARAM lp)
{
    (void)lp;
    wchar_t cls[64];
    GetClassNameW(h, cls, 64);
    int dark = g.th->dark;
    if (allow_dark) allow_dark(h, dark);
    if (!_wcsicmp(cls, L"Button")) {
        LONG type = GetWindowLongW(h, GWL_STYLE) & BS_TYPEMASK;
        if (type == BS_PUSHBUTTON || type == BS_DEFPUSHBUTTON) {
            SetWindowSubclass(h, button_proc, 7, 0);   /* sin efecto si ya estaba */
        } else {
            SetWindowTheme(h, dark ? L"DarkMode_Explorer" : NULL, NULL);
        }
    } else if (!_wcsicmp(cls, L"ComboBox")) {
        SetWindowTheme(h, dark ? L"DarkMode_CFD" : NULL, NULL);
    } else if (!_wcsicmp(cls, L"Edit") || !_wcsicmp(cls, L"ListBox") || !_wcsicmp(cls, L"msctls_updown32")) {
        SetWindowTheme(h, dark ? L"DarkMode_Explorer" : NULL, NULL);   /* barras de desplazamiento */
        SetWindowSubclass(h, edge_proc, 9, 0);
    } else if (!_wcsicmp(cls, WC_LISTVIEWW)) {
        SetWindowTheme(h, dark ? L"DarkMode_Explorer" : L"Explorer", NULL);
        HWND hd = ListView_GetHeader(h);
        if (hd) {
            if (allow_dark) allow_dark(hd, dark);
            SetWindowTheme(hd, dark ? L"DarkMode_ItemsView" : NULL, NULL);
        }
        SetWindowSubclass(h, edge_proc, 9, 0);
        /* las líneas de la cuadrícula son siempre claras: sólo en el tema Claro */
        ListView_SetExtendedListViewStyleEx(h, LVS_EX_GRIDLINES, dark ? 0 : LVS_EX_GRIDLINES);
        ListView_SetBkColor(h, TC(g.th->panel));
        ListView_SetTextBkColor(h, TC(g.th->panel));
        ListView_SetTextColor(h, TC(g.th->text));
        SetWindowSubclass(h, listview_proc, 8, 0);
    }
    SendMessageW(h, WM_THEMECHANGED, 0, 0);
    return TRUE;
}

/* barra de título del color del tema (en Windows 11 también el borde y el título del Ámbar) */
static void apply_title(HWND top)
{
    BOOL dark = g.th->dark;
    DwmSetWindowAttribute(top, ATTR_DARK_TITLE, &dark, sizeof dark);
    COLORREF cap = COLOR_DEFAULT_DWM, txt = COLOR_DEFAULT_DWM, brd = COLOR_DEFAULT_DWM;
    if (g.theme == THEME_AMBER) { cap = TC(g.th->back); txt = TC(g.th->text); brd = TC(g.th->border); }
    DwmSetWindowAttribute(top, ATTR_CAPTION, &cap, sizeof cap);
    DwmSetWindowAttribute(top, ATTR_CAPTION_TEXT, &txt, sizeof txt);
    DwmSetWindowAttribute(top, ATTR_BORDER_COLOR, &brd, sizeof brd);
}

/* aplica el tema a una ventana: barra de título y todos sus controles */
void theme_apply(HWND top)
{
    if (!top) return;
    if (allow_dark) allow_dark(top, g.th->dark);
    apply_title(top);
    SetClassLongPtrW(top, GCLP_HBRBACKGROUND, (LONG_PTR)br_back);
    EnumChildWindows(top, apply_child, 0);
    RedrawWindow(top, NULL, NULL, RDW_INVALIDATE | RDW_ERASE | RDW_FRAME | RDW_ALLCHILDREN);
    /* RDW_FRAME no alcanza a los controles hijos: se repinta el borde de cada uno */
    for (HWND c = GetWindow(top, GW_CHILD); c; c = GetWindow(c, GW_HWNDNEXT))
        SetWindowPos(c, NULL, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
}

/* respuesta a WM_CTLCOLOR*: colores de texto y fondo de los controles estándar */
LRESULT theme_ctlcolor(UINT msg, WPARAM wp, LPARAM lp)
{
    HDC dc = (HDC)wp;
    HWND ctl = (HWND)lp;
    wchar_t cls[32] = L"";
    GetClassNameW(ctl, cls, 32);
    /* los cuadros de texto (también los de sólo lectura, que llegan como STATIC) y las listas
     * van sobre el color de panel; las etiquetas, sobre el fondo de la ventana */
    int panel = msg == WM_CTLCOLOREDIT || msg == WM_CTLCOLORLISTBOX || !_wcsicmp(cls, L"Edit");
    SetTextColor(dc, TC(g.th->text));
    SetBkColor(dc, TC(panel ? g.th->panel : g.th->back));
    return (LRESULT)(panel ? br_panel : br_back);
}

/* Windows dibuja una línea clara bajo la barra de menús aunque el menú sea oscuro: se tapa */
void theme_menubar_line(HWND hwnd)
{
    if (!g.th->dark || !GetMenu(hwnd)) return;
    MENUBARINFO mbi = { sizeof mbi };
    if (!GetMenuBarInfo(hwnd, OBJID_MENU, 0, &mbi)) return;
    RECT rw;
    GetWindowRect(hwnd, &rw);
    RECT line = mbi.rcBar;
    OffsetRect(&line, -rw.left, -rw.top);
    line.top = line.bottom;
    line.bottom = line.top + 1;
    HDC dc = GetWindowDC(hwnd);
    FillRect(dc, &line, br_back);
    ReleaseDC(hwnd, dc);
}
