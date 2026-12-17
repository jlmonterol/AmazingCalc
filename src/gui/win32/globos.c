/* globos.c — ayuda de la interfaz de Windows: globos sobre el puntero (tooltips) y la línea de
 * ayuda de la barra de estado de la calculadora (ver ../common/ayuda.h).
 *
 * Cada ventana tiene su control de globos (se crea con el primer control que lo pide y se guarda
 * en una propiedad de la ventana). Los textos se piden al mostrarse (TTN_GETDISPINFO, que recibe
 * una ventana de mensajes propia), así que siempre salen en el idioma actual y, en las teclas,
 * con la segunda función de Shift, el modo y la lógica del momento. Cada control con ayuda se
 * subclasifica también para poner su texto en la barra de estado al pasar el ratón. */
#include "gui.h"
#include "ayuda.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <uxtheme.h>

#define TIP_PROP L"AmazingCalcTip"
#define MAX_TIPS 64

static HWND notify_wnd;            /* recibe TTN_GETDISPINFO de todos los globos */
static HWND tips[MAX_TIPS];        /* controles de globos creados (uno por ventana) */
static int  ntips;

/* El dato de cada control: el texto en español (un literal del programa) o, en las teclas de la
 * calculadora, -(índice + 1). Los punteros del programa nunca son negativos. */
static LPARAM src_text(const char *es) { return (LPARAM)es; }
static LPARAM src_key(int index) { return -(LPARAM)(index + 1); }

static void apply_one(HWND tip)
{
    SendMessageW(tip, TTM_ACTIVATE, help_tips_on(), 0);
    SetWindowTheme(tip, g.th && g.th->dark ? L"DarkMode_Explorer" : NULL, NULL);
}

void help_apply(void)
{
    int j = 0;
    for (int i = 0; i < ntips; i++) if (IsWindow(tips[i])) tips[j++] = tips[i];   /* quita los cerrados */
    ntips = j;
    for (int i = 0; i < ntips; i++) apply_one(tips[i]);
    if (!help_status_on()) app_status_help(NULL);
}

/* control de globos de la ventana principal de ctrl (lo crea la primera vez) */
static HWND tip_for(HWND ctrl)
{
    HWND top = GetAncestor(ctrl, GA_ROOT);
    if (!top) return NULL;
    HWND tip = (HWND)GetPropW(top, TIP_PROP);
    if (tip && IsWindow(tip)) return tip;
    tip = CreateWindowExW(WS_EX_TOPMOST, TOOLTIPS_CLASSW, NULL, WS_POPUP | TTS_NOPREFIX | TTS_ALWAYSTIP,
                          CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT, top, NULL, g.inst, NULL);
    if (!tip) return NULL;
    SendMessageW(tip, TTM_SETMAXTIPWIDTH, 0, S(380));
    SendMessageW(tip, TTM_SETDELAYTIME, TTDT_INITIAL, 600);
    SendMessageW(tip, TTM_SETDELAYTIME, TTDT_AUTOPOP, 20000);
    SetPropW(top, TIP_PROP, tip);
    if (ntips == MAX_TIPS) help_apply();
    if (ntips < MAX_TIPS) tips[ntips++] = tip;
    apply_one(tip);
    return tip;
}

/* texto del globo de un control: título (puede quedar vacío) y cuerpo, en UTF-8 */
static int tip_text(LPARAM src, char *title, size_t tsz, char *body, size_t bsz)
{
    title[0] = body[0] = '\0';
    if (src < 0) return app_key_help((int)(-src - 1), title, tsz, body, bsz);
    const char *es = (const char *)src;
    if (!es) return 0;
    snprintf(body, bsz, "%s", T(es));
    return 1;
}

/* línea de la barra de estado de un control */
static void status_for(LPARAM src)
{
    if (!help_status_on()) return;
    char line[700];
    if (src < 0) {
        if (!app_key_status((int)(-src - 1), line, sizeof line)) return;
    } else {
        char title[8];
        if (!tip_text(src, title, sizeof title, line, sizeof line)) return;
        for (char *p = line; *p; p++) if (*p == '\n') *p = ' ';
    }
    app_status_help(line);
}

/* sigue el ratón sobre el control para la barra de estado; al destruirse, quita su globo */
static LRESULT CALLBACK hover_proc(HWND h, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR id, DWORD_PTR ref)
{
    static HWND tracking;
    switch (msg) {
    case WM_MOUSEMOVE:
        if (tracking != h) {
            TRACKMOUSEEVENT tme = { sizeof tme, TME_LEAVE, h, 0 };
            TrackMouseEvent(&tme);
            tracking = h;
            status_for((LPARAM)ref);
        }
        break;
    case WM_MOUSELEAVE:
        if (tracking == h) tracking = NULL;
        app_status_help(NULL);
        break;
    case WM_DESTROY: {
        if (tracking == h) { tracking = NULL; app_status_help(NULL); }
        HWND top = GetAncestor(h, GA_ROOT);
        HWND tip = top ? (HWND)GetPropW(top, TIP_PROP) : NULL;
        if (tip && IsWindow(tip)) {
            TTTOOLINFOW ti = { sizeof ti };
            ti.hwnd = notify_wnd;
            ti.uId = (UINT_PTR)h;
            SendMessageW(tip, TTM_DELTOOLW, 0, (LPARAM)&ti);
        }
        RemoveWindowSubclass(h, hover_proc, id);
        break;
    }
    }
    return DefSubclassProc(h, msg, wp, lp);
}

/* ventana de mensajes que da el texto de los globos al mostrarse */
static LRESULT CALLBACK notify_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    if (msg == WM_NOTIFY) {
        NMHDR *nh = (NMHDR *)lp;
        if (nh->code == TTN_GETDISPINFOW) {
            NMTTDISPINFOW *di = (NMTTDISPINFOW *)lp;
            static wchar_t wbody[1400];
            char title[200], body[1400];
            wbody[0] = 0;
            if (help_tips_on() && tip_text(di->lParam, title, sizeof title, body, sizeof body)) {
                wchar_t *wt = u8_to_w(title), *wb = u8_to_w(body);
                SendMessageW(nh->hwndFrom, TTM_SETTITLEW, TTI_NONE, (LPARAM)(wt ? wt : L""));
                if (wb) { wcsncpy(wbody, wb, 1399); wbody[1399] = 0; }
                free(wt);
                free(wb);
            }
            di->lpszText = wbody;   /* vacío: no se muestra */
            di->hinst = NULL;
            return 0;
        }
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

void help_init(void)
{
    if (notify_wnd) return;
    WNDCLASSEXW wc = { sizeof wc };
    wc.lpfnWndProc = notify_proc;
    wc.hInstance = g.inst;
    wc.lpszClassName = L"AmazingCalcHelp";
    RegisterClassExW(&wc);
    notify_wnd = CreateWindowExW(0, L"AmazingCalcHelp", L"", 0, 0, 0, 0, 0, HWND_MESSAGE, NULL, g.inst, NULL);
}

static void add_tool(HWND ctrl, LPARAM src)
{
    if (!ctrl) return;
    help_init();
    HWND tip = tip_for(ctrl);
    if (!tip) return;
    TTTOOLINFOW ti = { sizeof ti };
    ti.uFlags = TTF_IDISHWND | TTF_SUBCLASS;
    ti.hwnd = notify_wnd;
    ti.uId = (UINT_PTR)ctrl;
    SendMessageW(tip, TTM_DELTOOLW, 0, (LPARAM)&ti);   /* si ya tenía uno, se reemplaza */
    ti.lpszText = LPSTR_TEXTCALLBACKW;
    ti.lParam = src;
    SendMessageW(tip, TTM_ADDTOOLW, 0, (LPARAM)&ti);
    SetWindowSubclass(ctrl, hover_proc, 0x41C, (DWORD_PTR)src);
}

void tr_tooltip(HWND ctrl, const char *es)
{
    add_tool(ctrl, src_text(es));
}

void help_key_tooltip(HWND key, int index)
{
    add_tool(key, src_key(index));
}
