/* app.c — ventana principal de AmazingCalc para Windows (API Win32).
 *
 * La ventana tiene, de arriba abajo: la pantalla (historial de cálculos, línea de entrada y
 * resultado grande), el teclado del modo actual y una barra de estado. También contiene:
 *  - las utilidades compartidas por las otras ventanas (texto UTF-8 <-> UTF-16, fuentes, TW),
 *  - la configuración guardada en datos/ventana.ini,
 *  - el menú, los modos (teclados) y el cambio de idioma y de tema,
 *  - el punto de entrada wWinMain y el bucle de mensajes.
 * Los teclados están en ../common/modos.c y los colores de los temas en ../common/temas.c.
 */
#include "gui.h"

#include <commdlg.h>
#include <shellapi.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#include "ascii.h"
#include "monedas.h"
#include "ayuda.h"
#include "atajos.h"
#include "cronometro.h"
#include "pomodoro.h"
#include "modos.h"
#include "pantalla.h"

App g;   /* estado compartido por todas las ventanas (ver gui.h) */

/* ---------- identificadores ---------- */

enum {
    IDC_HISTORY = 100,   /* lista del historial */
    IDC_INPUT,           /* línea de entrada */
    IDC_RESULT,          /* resultado grande */
    IDC_STACK,           /* pila RPN (en lugar del historial) */
    IDC_KEY0 = 200,      /* + índice de la tecla en el teclado del modo */

    /* comandos del menú */
    IDM_EDITOR = 1000, IDM_RUNFILE, IDM_SAVESESSION, IDM_EXIT,
    IDM_DEG, IDM_RAD, IDM_GRAD,
    IDM_MODE_DEC, IDM_MODE_HEX, IDM_MODE_BIN, IDM_MODE_OCT,   /* en el orden de ModeId */
    IDM_WORD8, IDM_WORD16, IDM_WORD32, IDM_WORD64, IDM_SIGNED,
    IDM_FMT_NORMAL, IDM_FMT_FIX, IDM_FMT_SCI, IDM_FMT_ENG,
    IDM_DIG_4, IDM_DIG_6, IDM_DIG_8, IDM_DIG_10, IDM_DIG_12, IDM_DIG_15,
    IDM_TABLES, IDM_MEMORY, IDM_CONVERT, IDM_TOPMOST, IDM_CLEARHIST,
    IDM_HELP, IDM_ABOUT, IDM_OPENDATA, IDM_RESTOREDB, IDM_BACKUPDB,
    IDM_BASEN0 = 2000,   /* + base (2..36) */
    IDM_MODEX0 = 2100,   /* + ModeId, para los modos desde MODE_ANGLE */
    IDM_FRACDEN0 = 2200, /* + índice en FRAC_DENS */
    IDM_FRAC_IMPROPER = 2250,
    IDM_MATRIX = 2260,
    IDM_OPTIONS = 2270,
    IDM_NUTRITION = 2280,
    IDM_CONSTANTS = 2290,
    IDM_MEMSEL0 = 2300,  /* + memoria (0-9), en el menú de la tecla de memoria */
    IDM_MEMCLEAR = 2310, IDM_MEMCLEARALL,
    IDM_LOGIC0 = 2320,   /* + Logic */
    IDM_LOGIC_RPN_TOGGLE = 2329,   /* Ctrl+R: entra o sale de RPN */
    IDM_RPN0 = 2330,     /* + RpnCmd (órdenes de la pila en el menú) */
    IDM_PERIODIC = 2340, IDM_PARTICLES, IDM_ENERGY, IDM_POMODORO, IDM_GRAPHS, IDM_DATES, IDM_RATE, IDM_CURRENCY,
    IDM_SAVEDATA = 2350, IDM_LOADDATA, IDM_ASCII, IDM_LANDSCAPE, IDM_SHORTCUTS, IDM_SHIFT,
    IDM_WATCH0 = 2360    /* + orden del cronómetro (WATCH_CMDS) */
};

/* órdenes del cronómetro, en el orden de IDM_WATCH0 y de CMD_WATCH_START... */
static const char *const WATCH_CMDS[] = { "start", "stop", "lap", "reset", "count", "now" };

static const int DIGIT_CHOICES[] = { 4, 6, 8, 10, 12, 15 };   /* dígitos que ofrece el menú Formato */
static const int WORD_CHOICES[] = { 8, 16, 32, 64 };          /* tamaños de palabra de los modos enteros */

/* ---------- modo y teclado (los teclados están en ../common/modos.c) ---------- */

static ModeId mode = MODE_DEC;              /* modo actual */
static const Mode *cur = &MODES[MODE_DEC];  /* su descripción: teclas, base, presentación */
static int basen = 12;                      /* base elegida para el modo Base N */
static int word_bits = 32, word_signed = 1; /* tamaño de palabra de los modos enteros */
static int frac_den = 10000, frac_mixed = 1;   /* modo Fracciones: denominador máximo, mixtas */

/* base de entrada y salida del modo actual */
static int mode_base(void) { return cur->base ? cur->base : basen; }

/* ---------- estado de la ventana principal ---------- */

static HWND h_history, h_input, h_result;   /* controles de la pantalla */
static HWND h_stack;                        /* pila RPN: se muestra en lugar del historial */
static HWND h_keys[MAX_KEYS];               /* botones del teclado (dibujados en draw_key) */
static const wchar_t *key_labels[MAX_KEYS];   /* rótulo de cada tecla, ya traducido */
static int nkeys;                           /* teclas del modo actual */
static RECT r_display;                      /* panel de la pantalla (historial, entrada, resultado) */
static RECT r_status;                       /* barra de estado, dibujada en WM_PAINT */
static wchar_t status_text[3][128];         /* sus tres partes: modo, ángulo/palabra, formato */
static wchar_t status_help[400];            /* ayuda de la tecla o del menú bajo el puntero (vacía: las tres partes) */
static int  result_error;                   /* el resultado grande es un error (en rojo) */
static char result_text[1100];              /* el resultado grande tal como lo da el motor */
static int  result_local;                   /* 1: se muestra con el símbolo decimal y los separadores elegidos */
static HBRUSH display_brush;                /* fondo propio de la pantalla (NULL = el del tema) */
static wchar_t mem_label[8] = L"M0";        /* rótulo de la tecla de la memoria elegida */
static int  topmost;                        /* "Siempre visible" */
static int  shifted;                        /* tecla Shift pulsada: las teclas muestran su segunda función */
static Watch watch;                         /* cronómetro del modo Tiempo */
static HACCEL haccel;                       /* atajos de teclado (atajos.c), rehechos al cambiarlos */
static int  no_config_save;                 /* valores de fábrica: no volver a guardar la configuración */

/* historial de entradas (flechas arriba/abajo) */
static wchar_t **inputs;     /* entradas anteriores, la más reciente al final */
static int ninputs;          /* cuántas hay */
static int input_pos;        /* la que se muestra al moverse con las flechas (ninputs = ninguna) */

/* clase de cada línea del historial (se guarda como dato de la línea de la lista). Los resultados
 * se guardan como los da el motor; H_NUMBER se dibuja con el símbolo decimal y los separadores
 * elegidos (pantalla.h), H_RESULT tal cual (modos enteros, IP, textos, matrices). */
typedef enum { H_EXPR, H_RESULT, H_PRINT, H_ERROR, H_NUMBER } HistKind;

/* ---------- utilidades ---------- */

int S(int px)
{
    return MulDiv(px, (int)g.dpi, 96);
}

/* copia de s convertida de UTF-8 a UTF-16, el texto de Windows (liberar con free) */
wchar_t *u8_to_w(const char *s)
{
    int n = MultiByteToWideChar(CP_UTF8, 0, s, -1, NULL, 0);
    wchar_t *w = malloc((size_t)(n > 0 ? n : 1) * sizeof *w);
    if (!w) return NULL;
    if (n <= 0) { w[0] = 0; return w; }
    MultiByteToWideChar(CP_UTF8, 0, s, -1, w, n);
    return w;
}

/* copia de w convertida de UTF-16 a UTF-8 (liberar con free) */
char *w_to_u8(const wchar_t *w)
{
    int n = WideCharToMultiByte(CP_UTF8, 0, w, -1, NULL, 0, NULL, NULL);
    char *s = malloc((size_t)(n > 0 ? n : 1));
    if (!s) return NULL;
    if (n <= 0) { s[0] = 0; return s; }
    WideCharToMultiByte(CP_UTF8, 0, w, -1, s, n, NULL, NULL);
    return s;
}

/* texto de un control en UTF-16 (liberar con free) */
static wchar_t *window_text_w(HWND h)
{
    int n = GetWindowTextLengthW(h);
    wchar_t *w = malloc((size_t)(n + 1) * sizeof *w);
    if (!w) return NULL;
    GetWindowTextW(h, w, n + 1);
    return w;
}

/* texto de un control en UTF-8 (liberar con free) */
char *window_text_u8(HWND h)
{
    wchar_t *w = window_text_w(h);
    if (!w) return NULL;
    char *s = w_to_u8(w);
    free(w);
    return s;
}

/* TW: traducción en UTF-16. Las conversiones se guardan en una tabla (por la dirección del
 * texto traducido), así cada texto se convierte una sola vez y el resultado no hay que
 * liberarlo. Como un búfer puede reutilizarse con otro texto (p. ej. una lista que se vuelve
 * a llenar), también se guarda una copia del texto y se compara: si cambió, se convierte otra vez. */
#define TW_SLOTS 2048
static const char *tw_key[TW_SLOTS];    /* dirección del texto UTF-8 ya traducido */
static char       *tw_copy[TW_SLOTS];   /* copia de su contenido */
static wchar_t    *tw_val[TW_SLOTS];    /* el mismo en UTF-16 */

const wchar_t *TW(const char *es)
{
    const char *s = calc_tr(es);
    size_t h = ((size_t)s >> 3) % TW_SLOTS;
    for (size_t i = 0; i < TW_SLOTS; i++, h = (h + 1) % TW_SLOTS) {
        if (tw_key[h] == s) {
            if (strcmp(tw_copy[h], s) == 0) return tw_val[h];
            wchar_t *w = u8_to_w(s);   /* el búfer ahora tiene otro texto */
            char *c = _strdup(s);
            if (!w || !c) { free(w); free(c); return L""; }
            free(tw_val[h]);
            free(tw_copy[h]);
            tw_val[h] = w;
            tw_copy[h] = c;
            return w;
        }
        if (!tw_key[h]) {
            wchar_t *w = u8_to_w(s);
            char *c = _strdup(s);
            if (!w || !c) { free(w); free(c); return L""; }
            tw_key[h] = s;
            tw_copy[h] = c;
            tw_val[h] = w;
            return w;
        }
    }
    /* tabla llena (no debería pasar): se usa un búfer rotativo */
    static wchar_t spare[4][512];
    static int next;
    wchar_t *b = spare[next++ % 4];
    MultiByteToWideChar(CP_UTF8, 0, s, -1, b, 512);
    b[511] = 0;
    return b;
}

/* filtro de los diálogos de archivo: "Programas de AmazingCalc (*.ncp)" y "Todos los archivos" */
void ncp_filter(wchar_t *buf, size_t n)
{
    /* "Programas (*.ncp)\0*.ncp\0Todos\0*.*\0\0": dos pares nombre/patrón separados por ceros */
    _snwprintf(buf, n, L"%ls (*.ncp)%lc*.ncp%lc%ls%lc*.*%lc%lc",
               TW("Programas de AmazingCalc"), 0, 0, TW("Todos los archivos"), 0, 0, 0);
    buf[n - 1] = 0;
}

/* crea una fuente con el tamaño en puntos escalado a la resolución actual */
static HFONT make_font(const wchar_t *face, int pt, int weight)
{
    return CreateFontW(-MulDiv(pt, (int)g.dpi, 72), 0, 0, 0, weight, FALSE, FALSE, FALSE,
                       DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                       CLEARTYPE_QUALITY, DEFAULT_PITCH, face);
}

/* crea las fuentes de la interfaz para el DPI actual */
void fonts_create(void)
{
    HFONT old[] = { g.font_ui, g.font_button, g.font_input, g.font_result, g.font_mono };
    g.font_ui     = make_font(L"Segoe UI", 9, FW_NORMAL);
    g.font_button = make_font(L"Segoe UI", 11, FW_NORMAL);
    g.font_input  = make_font(L"Consolas", 14, FW_NORMAL);
    {   /* fuente del resultado: la elegida en Opciones o la normal */
        wchar_t *face = disp.font[0] ? u8_to_w(disp.font) : NULL;
        g.font_result = make_font(face ? face : L"Segoe UI Semibold", disp.font_size ? disp.font_size : 22,
                                  face ? FW_NORMAL : FW_SEMIBOLD);
        free(face);
    }
    g.font_mono   = make_font(L"Consolas", 11, FW_NORMAL);
    for (size_t i = 0; i < sizeof old / sizeof old[0]; i++) if (old[i]) DeleteObject(old[i]);
}

/* EnumChildWindows: pone la fuente lp en un control */
static BOOL CALLBACK set_font_proc(HWND h, LPARAM lp)
{
    SendMessageW(h, WM_SETFONT, (WPARAM)lp, TRUE);
    return TRUE;
}

/* aplica la fuente font a una ventana y a todos sus controles */
void set_font_tree(HWND parent, HFONT font)
{
    EnumChildWindows(parent, set_font_proc, (LPARAM)font);
}

/* ---------- carpeta de datos y configuración ---------- */

/* datos/ (o data/) junto al ejecutable (o un nivel arriba si el ejecutable está en build/) */
static void find_data_dir(void)
{
    wchar_t exe[2048];
    DWORD n = GetModuleFileNameW(NULL, exe, 2048);
    if (n == 0 || n >= 2048) { strcpy(g.data_dir, "datos"); return; }
    wchar_t *slash = wcsrchr(exe, L'\\');
    if (!slash) { strcpy(g.data_dir, "datos"); return; }
    *slash = 0;
    const wchar_t *base = L"\\datos";
    char *here = w_to_u8(exe);
    if (here && !strcmp(calc_data_folder(here), "data")) base = L"\\data";
    free(here);
    if (slash - exe >= 6 && _wcsicmp(slash - 6, L"\\build") == 0) base = L"\\..\\datos";
    wchar_t full[2100];
    _snwprintf(full, 2100, L"%ls%ls", exe, base);
    full[2099] = 0;
    wchar_t canon[2100];
    if (!GetFullPathNameW(full, 2100, canon, NULL)) wcscpy(canon, full);
    WideCharToMultiByte(CP_UTF8, 0, canon, -1, g.data_dir, sizeof g.data_dir, NULL, NULL);
}

/* lo que se guarda en ventana.ini (cada campo con su clave entre paréntesis) */
typedef struct {
    int x, y, w, h;      /* posición y tamaño de la ventana (x, y, ancho, alto) */
    int angle;           /* unidad de ángulo, AngleMode (angulo) */
    int base;            /* base de salida (base); sólo para configuraciones antiguas */
    int fmt, digits;     /* formato y dígitos (formato, digitos) */
    int top;             /* siempre visible (encima) */
    int mode, basen;     /* modo y base del modo Base N (modo, basen) */
    int word, sign;      /* tamaño de palabra y con signo (palabra, signo) */
    int fden, fmixed;    /* fracciones: denominador máximo y mixtas (fracden, fracmixta) */
    int lang;            /* idioma, CalcLang; -1 = según Windows (idioma) */
    int theme;           /* tema, ThemeId (tema) */
    int mem;             /* memoria elegida (memoria) */
    /* la pantalla (pantalla.h) se lee directamente en disp; la conversión de cnv>, en g */
} Config;

/* ruta de datos/ventana.ini */
static void config_path(wchar_t *buf, int n)
{
    wchar_t *d = u8_to_w(g.data_dir);
    _snwprintf(buf, (size_t)n, L"%ls\\ventana.ini", d ? d : L"datos");
    buf[n - 1] = 0;
    free(d);
}

/* aplica una línea clave=valor de la configuración */
static void config_line(Config *cf, char *line)
{
    int v;
    char key[32];
    /* claves de texto: la conversión de cnv> y la fuente del resultado */
    if (!strncmp(line, "cnv_de=", 7)) { snprintf(g.cnv_from, sizeof g.cnv_from, "%.47s", line + 7); return; }
    if (!strncmp(line, "cnv_a=", 6)) { snprintf(g.cnv_to, sizeof g.cnv_to, "%.47s", line + 6); return; }
    if (!strncmp(line, "fuente=", 7)) { snprintf(disp.font, sizeof disp.font, "%.63s", line + 7); return; }
    if (pomo_config_line(line)) return;
    if (calc_fin_config_line(g.calc, line)) return;   /* cuadro Tasa: fin_...= */
    if (cur_config_line(line)) return;                 /* monedas_...= */
    if (sc_config_line(line)) return;   /* atajo.nombre=Ctrl+T */
    unsigned col;
    if (sscanf(line, "colorresultado=%x", &col) == 1) { disp.result_color = col; return; }
    if (sscanf(line, "colorpantalla=%x", &col) == 1) { disp.panel_color = col; return; }
    if (sscanf(line, "%31[^=]=%d", key, &v) != 2) return;
    if (!strcmp(key, "x")) cf->x = v;
    else if (!strcmp(key, "y")) cf->y = v;
    else if (!strcmp(key, "ancho")) cf->w = v;
    else if (!strcmp(key, "alto")) cf->h = v;
    else if (!strcmp(key, "angulo") && v >= 0 && v <= 2) cf->angle = v;
    else if (!strcmp(key, "base") && v >= 2 && v <= 36) cf->base = v;
    else if (!strcmp(key, "formato") && v >= 0 && v <= 3) cf->fmt = v;
    else if (!strcmp(key, "digitos") && v >= 0 && v <= 17) cf->digits = v;
    else if (!strcmp(key, "encima")) cf->top = v != 0;
    else if (!strcmp(key, "modo") && v >= 0 && v < MODE_COUNT) cf->mode = v;
    else if (!strcmp(key, "basen") && v >= 2 && v <= 36) cf->basen = v;
    else if (!strcmp(key, "palabra") && (v == 8 || v == 16 || v == 32 || v == 64)) cf->word = v;
    else if (!strcmp(key, "signo")) cf->sign = v != 0;
    else if (!strcmp(key, "fracden") && v >= 2 && v <= 1000000) cf->fden = v;
    else if (!strcmp(key, "fracmixta")) cf->fmixed = v != 0;
    else if (!strcmp(key, "idioma") && (v == CALC_LANG_ES || v == CALC_LANG_EN)) cf->lang = v;
    else if (!strcmp(key, "tema") && v >= 0 && v < THEME_COUNT) cf->theme = v;
    else if (!strcmp(key, "memoria") && v >= 0 && v < N_MEMORIES) cf->mem = v;
    else if (!strcmp(key, "comadecimal")) disp.dec_comma = v != 0;
    else if (!strcmp(key, "miles")) disp.group = (DispGroup)v;
    else if (!strcmp(key, "alineacion")) disp.align = (DispAlign)v;
    else if (!strcmp(key, "tamfuente")) disp.font_size = v;
    else if (!strcmp(key, "logica") && v >= 0 && v < LOGIC_COUNT) g.logic = v;
    else if (!strcmp(key, "parentesis")) g.autoparen = v != 0;
    else if (!strcmp(key, "horizontal")) g.landscape = v != 0;
    else if (!strcmp(key, "ayuda") && v >= 0 && v < HELP_COUNT) help_mode = v;
}

/* lee la configuración (de la base; si aún no está ahí, de ventana.ini); las claves que faltan
 * quedan con su valor por omisión */
static void config_load(Config *cf)
{
    cf->x = cf->y = CW_USEDEFAULT;
    cf->w = cf->h = 0;
    cf->angle = ANG_DEG; cf->base = 10; cf->fmt = FMT_NORMAL; cf->digits = 12; cf->top = 0;
    cf->mode = -1; cf->basen = 12; cf->word = 32; cf->sign = 1; cf->fden = 10000; cf->fmixed = 1;
    cf->lang = -1; cf->theme = THEME_LIGHT; cf->mem = 0;
    g.logic = LOGIC_ALGEBRAIC;
    g.autoparen = 1;
    char *text = calc_settings_get(g.calc);
    if (!text) {   /* sin configuración en la base: ventana.ini, si quedó (no se pudo pasar a la base) */
        wchar_t path[2200];
        config_path(path, 2200);
        FILE *f = _wfopen(path, L"rb");
        if (f) {
            text = calloc(65537, 1);
            if (text) text[fread(text, 1, 65536, f)] = 0;
            fclose(f);
        }
    }
    for (char *line = text; line && *line;) {
        char *e = line + strcspn(line, "\r\n"), end = *e;
        *e = 0;
        config_line(cf, line);
        line = end ? e + 1 : e;
    }
    free(text);
    disp_fix();
    /* configuración anterior a los modos: se deduce de la base */
    if (cf->mode < 0) {
        cf->mode = cf->base == 16 ? MODE_HEX : cf->base == 2 ? MODE_BIN : cf->base == 8 ? MODE_OCT :
                   cf->base == 10 ? MODE_DEC : MODE_BASEN;
        if (cf->mode == MODE_BASEN) cf->basen = cf->base;
    }
    /* sin idioma guardado: español si Windows está en español, si no inglés */
    if (cf->lang < 0) cf->lang = CALC_LANG_EN;   /* la primera vez, en inglés; se cambia en Opciones */
}

/* agrega texto a la configuración que se va a guardar */
static void cfg_add(char *buf, size_t sz, const char *fmt, ...)
{
    size_t n = strlen(buf);
    if (n + 1 >= sz) return;
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf + n, sz - n, fmt, ap);
    va_end(ap);
}

/* guarda en la base la posición de la ventana y las opciones (antes ventana.ini) */
static void config_save(void)
{
    if (no_config_save) return;   /* se pidieron los valores de fábrica */
    WINDOWPLACEMENT wp = { sizeof wp };
    GetWindowPlacement(g.main, &wp);
    RECT r = wp.rcNormalPosition;
    int digits;
    NumFormat fmt = calc_get_format(g.calc, &digits);
    static char text[32768];
    text[0] = 0;
    cfg_add(text, sizeof text, "x=%ld\ny=%ld\nancho=%ld\nalto=%ld\nangulo=%d\nbase=%d\nformato=%d\ndigitos=%d\nencima=%d\n"
               "modo=%d\nbasen=%d\npalabra=%d\nsigno=%d\nfracden=%d\nfracmixta=%d\nidioma=%d\ntema=%d\n",
            r.left, r.top, r.right - r.left, r.bottom - r.top, (int)calc_get_angle(g.calc),
            calc_get_base(g.calc), (int)fmt, digits, topmost, (int)mode, basen, word_bits, word_signed,
            frac_den, frac_mixed, (int)calc_get_language(), (int)g.theme);
    cfg_add(text, sizeof text, "memoria=%d\ncomadecimal=%d\nmiles=%d\nalineacion=%d\ntamfuente=%d\ncolorresultado=%x\ncolorpantalla=%x\n",
            g.mem_slot, disp.dec_comma, (int)disp.group, (int)disp.align, disp.font_size, disp.result_color, disp.panel_color);
    cfg_add(text, sizeof text, "logica=%d\nparentesis=%d\nhorizontal=%d\nayuda=%d\n", g.logic, g.autoparen, g.landscape, help_mode);
    pomo_config_write(text, sizeof text);
    calc_fin_config_write(g.calc, text, sizeof text);
    cur_config_write(text, sizeof text);
    sc_config_write(text, sizeof text);
    if (disp.font[0]) cfg_add(text, sizeof text, "fuente=%s\n", disp.font);
    if (g.cnv_from[0] && g.cnv_to[0]) cfg_add(text, sizeof text, "cnv_de=%s\ncnv_a=%s\n", g.cnv_from, g.cnv_to);
    char err[300];
    if (calc_settings_put(g.calc, text, err, sizeof err)) {   /* ya está en la base: ventana.ini sobra */
        wchar_t ini[2200];
        config_path(ini, 2200);
        DeleteFileW(ini);
    }
}

/* ---------- historial ---------- */

/* agrega una línea al historial (se conservan las últimas 1000) y la deja a la vista */
static void history_add(const wchar_t *text, HistKind kind)
{
    int count = (int)SendMessageW(h_history, LB_GETCOUNT, 0, 0);
    if (count > 1000) SendMessageW(h_history, LB_DELETESTRING, 0, 0);
    int idx = (int)SendMessageW(h_history, LB_ADDSTRING, 0, (LPARAM)text);
    if (idx >= 0) {
        SendMessageW(h_history, LB_SETITEMDATA, (WPARAM)idx, (LPARAM)kind);
        SendMessageW(h_history, LB_SETTOPINDEX, (WPARAM)idx, 0);
    }
}

/* history_add con texto UTF-8 */
static void history_add_u8(const char *text, HistKind kind)
{
    wchar_t *w = u8_to_w(text);
    if (w) { history_add(w, kind); free(w); }
}

/* agrega al historial el texto de print(), una línea del historial por cada línea */
/* aviso del panel de matrices en el historial: en el color de print() o de error */
void app_note(const char *text, int is_error)
{
    history_add_u8(text, is_error ? H_ERROR : H_PRINT);
}

static void layout(HWND hwnd);

void app_relayout(void)
{
    if (g.main) layout(g.main);
}

/* agrega al historial el texto de print(), una línea del historial por cada línea */
void app_print_line(const char *text)
{
    /* una línea del historial por cada línea del texto */
    const char *p = text;
    for (;;) {
        const char *nl = strchr(p, '\n');
        size_t len = nl ? (size_t)(nl - p) : strlen(p);
        char *line = malloc(len + 1);
        if (!line) return;
        memcpy(line, p, len);
        line[len] = 0;
        history_add_u8(line, H_PRINT);
        free(line);
        if (!nl) break;
        p = nl + 1;
    }
}

/* destino de print() de los programas: el editor (si el programa se ejecutó desde él) o el historial */
static void on_print(const char *text, void *ud)
{
    (void)ud;
    if (g.print_target == PRINT_EDITOR) editor_append_output(text);
    else app_print_line(text);
}

/* muestra el resultado grande (en rojo si es un error) */
static void set_result(const wchar_t *text, int is_error)
{
    result_error = is_error;
    result_text[0] = 0;
    SetWindowTextW(h_result, text);
    InvalidateRect(h_result, NULL, TRUE);
}

/* 1 si en el modo actual los números se muestran con el símbolo decimal y separadores elegidos
 * (no en los modos enteros, ni en IP, donde 192.168.1.10 no es un número decimal) */
static int mode_localizes(void)
{
    return mode_base() == 10 && !cur->integer && mode != MODE_IP && mode != MODE_ROMAN;
}

/* muestra un resultado numérico (texto del motor); local: con el formato de pantalla elegido */
static void set_result_value(const char *u8, int local)
{
    char shown[1400];
    if (local) disp_localize(u8, shown, sizeof shown);
    else snprintf(shown, sizeof shown, "%s", u8);
    wchar_t *w = u8_to_w(shown);
    set_result(w ? w : L"", 0);
    free(w);
    snprintf(result_text, sizeof result_text, "%s", u8);
    result_local = local;
}

/* fondo de la pantalla: el elegido en Opciones o el panel del tema */
static COLORREF display_color(void)
{
    return disp.panel_color != DISP_COLOR_THEME ? TC(disp.panel_color) : TC(g.th->panel);
}

static HBRUSH display_brush_get(void)
{
    return display_brush ? display_brush : theme_brush_panel();
}

/* ---------- barra de estado y menús ---------- */

/* cambia una parte de la barra de estado */
static void status_set(int part, const wchar_t *text)
{
    wcsncpy(status_text[part], text, 127);
    status_text[part][127] = 0;
    InvalidateRect(g.main, &r_status, FALSE);
}

/* barra de estado y marcas de los menús según el modo y las opciones actuales */
static void update_status(void)
{
    static const wchar_t *ang[] = { L"DEG", L"RAD", L"GRAD" };
    static const char *fmt[] = { "Normal", "Fijo", "Científico", "Ingeniería" };
    wchar_t buf[128];
    int digits;
    NumFormat f = calc_get_format(g.calc, &digits);

    /* modo; en los modos enteros, el tamaño de palabra en lugar de la unidad de ángulo y el formato */
    if (mode == MODE_BASEN) _snwprintf(buf, 128, TW("Base %d"), basen);
    else wcsncpy(buf, TW(cur->tag), 127);
    buf[127] = 0;
    if (g.logic != LOGIC_ALGEBRAIC) {   /* la lógica va junto al modo: "DEC · RPN" */
        size_t bl = wcslen(buf);
        _snwprintf(buf + bl, 128 - bl, L" · %ls", TW(logic_tag((Logic)g.logic)));
        buf[127] = 0;
    }
    if (shifted) {   /* Shift pulsado: "DEC · ⇧" */
        size_t bl = wcslen(buf);
        _snwprintf(buf + bl, 128 - bl, L" · ⇧");
        buf[127] = 0;
    }
    status_set(0, buf);
    if (mode == MODE_TIME && watch_state_text(&watch)[0]) {   /* el cronómetro, en el lugar del formato */
        status_set(1, L"⏱");
        status_set(2, TW(watch_state_text(&watch)));
        goto menus;
    }
    if (cur->integer) {
        _snwprintf(buf, 128, L"%d bits %ls", word_bits, TW(word_signed ? "con signo" : "sin signo"));
        status_set(1, buf);
        status_set(2, TW("Enteros"));
    } else if (mode == MODE_CPLX) {
        status_set(1, ang[calc_get_angle(g.calc)]);
        status_set(2, calc_has_var(g.calc, "i") ? TW("¡i es una variable! use 1i") : L"i = √-1");
    } else if (mode == MODE_STAT) {
        status_set(1, ang[calc_get_angle(g.calc)]);
        _snwprintf(buf, 128, TW("datos: %d"), calc_stat_count(g.calc));
        status_set(2, buf);
    } else if (mode == MODE_FRAC) {
        status_set(1, TW(frac_mixed ? "mixtas" : "impropias"));
        _snwprintf(buf, 128, TW("denominador ≤ %d"), frac_den);
        status_set(2, buf);
    } else {
        status_set(1, ang[calc_get_angle(g.calc)]);
        _snwprintf(buf, 128, TW("%ls · %d dígitos"), TW(fmt[f]), digits);
        status_set(2, buf);
    }
    buf[127] = 0;

menus:;
    HMENU m = GetMenu(g.main);
    CheckMenuRadioItem(m, IDM_DEG, IDM_GRAD, IDM_DEG + (int)calc_get_angle(g.calc), MF_BYCOMMAND);
    for (int i = 0; i < MODE_BASEN; i++)
        CheckMenuItem(m, IDM_MODE_DEC + i, MF_BYCOMMAND | (mode == (ModeId)i ? MF_CHECKED : MF_UNCHECKED));
    for (int i = MODE_ANGLE; i < MODE_COUNT; i++)
        CheckMenuItem(m, IDM_MODEX0 + i, MF_BYCOMMAND | (mode == (ModeId)i ? MF_CHECKED : MF_UNCHECKED));
    for (int b = 2; b <= 36; b++)
        CheckMenuItem(m, IDM_BASEN0 + b, MF_BYCOMMAND | (mode == MODE_BASEN && b == basen ? MF_CHECKED : MF_UNCHECKED));
    for (int i = 0; i < 4; i++)
        CheckMenuItem(m, IDM_WORD8 + i, MF_BYCOMMAND | (WORD_CHOICES[i] == word_bits ? MF_CHECKED : MF_UNCHECKED));
    CheckMenuItem(m, IDM_SIGNED, MF_BYCOMMAND | (word_signed ? MF_CHECKED : MF_UNCHECKED));
    for (int i = 0; i < N_FRAC_DEN; i++)
        CheckMenuItem(m, IDM_FRACDEN0 + i, MF_BYCOMMAND | (FRAC_DENS[i] == frac_den ? MF_CHECKED : MF_UNCHECKED));
    CheckMenuItem(m, IDM_FRAC_IMPROPER, MF_BYCOMMAND | (frac_mixed ? MF_UNCHECKED : MF_CHECKED));
    CheckMenuRadioItem(m, IDM_FMT_NORMAL, IDM_FMT_ENG, IDM_FMT_NORMAL + (int)f, MF_BYCOMMAND);
    int did = -1;
    for (int i = 0; i < 6; i++) if (DIGIT_CHOICES[i] == digits) did = IDM_DIG_4 + i;
    for (int i = 0; i < 6; i++) CheckMenuItem(m, IDM_DIG_4 + i, MF_BYCOMMAND | (IDM_DIG_4 + i == did ? MF_CHECKED : MF_UNCHECKED));
    CheckMenuItem(m, IDM_TOPMOST, MF_BYCOMMAND | (topmost ? MF_CHECKED : MF_UNCHECKED));
    CheckMenuItem(m, IDM_LANDSCAPE, MF_BYCOMMAND | (g.landscape ? MF_CHECKED : MF_UNCHECKED));
    CheckMenuRadioItem(m, IDM_LOGIC0, IDM_LOGIC0 + LOGIC_COUNT - 1, IDM_LOGIC0 + g.logic, MF_BYCOMMAND);
    for (int i = RPN_DUP; i <= RPN_LASTX; i++)
        EnableMenuItem(m, IDM_RPN0 + i, MF_BYCOMMAND | (g.logic == LOGIC_RPN ? MF_ENABLED : MF_GRAYED));
}

/* texto en español de cada opción y submenú de la barra de menús, para su ayuda en la barra de
 * estado (WM_MENUSELECT); se vuelve a llenar cada vez que se arma el menú */
#define MAX_MENU_HELP 160
static struct { UINT id; HMENU sub; const char *es; } menu_help[MAX_MENU_HELP];
static int n_menu_help;

static void menu_note(UINT id, HMENU sub, const char *es)
{
    if (n_menu_help < MAX_MENU_HELP) {
        menu_help[n_menu_help].id = id;
        menu_help[n_menu_help].sub = sub;
        menu_help[n_menu_help].es = es;
        n_menu_help++;
    }
}

/* la opción (o el submenú) que se marcó en el menú: su ayuda va a la barra de estado */
static void menu_selected(UINT item, UINT flags, HMENU menu)
{
    const char *es = NULL;
    if (flags == 0xFFFF && !menu) { app_status_help(NULL); return; }
    HMENU sub = (flags & MF_POPUP) ? GetSubMenu(menu, (int)item) : NULL;
    for (int i = 0; i < n_menu_help && !es; i++)
        if (sub ? menu_help[i].sub == sub : (!menu_help[i].sub && menu_help[i].id == item)) es = menu_help[i].es;
    const char *h = es ? help_menu(es) : NULL;
    app_status_help(h);
}

/* agrega una opción de menú con su texto traducido */
static void add_item(HMENU m, UINT id, const char *es)
{
    AppendMenuW(m, MF_STRING, id, TW(es));
    menu_note(id, NULL, es);
}

/* agrega una opción de menú con el atajo de teclado que tenga ahora la orden cmd */
static void add_cmd(HMENU m, UINT id, const char *es, CmdId cmd)
{
    char *tr = w_to_u8(TW(es)), buf[300];
    menu_note(id, NULL, es);
    sc_menu_text(tr ? tr : es, cmd, buf, sizeof buf);
    free(tr);
    wchar_t *w = u8_to_w(buf);
    AppendMenuW(m, MF_STRING, id, w ? w : L"?");
    free(w);
}

/* agrega un submenú con su texto traducido */
static void add_popup(HMENU m, HMENU sub, const char *es)
{
    AppendMenuW(m, MF_POPUP, (UINT_PTR)sub, TW(es));
    menu_note(0, sub, es);
}

/* crea la barra de menús en el idioma actual. En los temas oscuros los títulos de la barra se
 * dibujan con los colores del tema (WM_MEASUREITEM / WM_DRAWITEM con ODT_MENU). */
static HMENU build_menu(void)
{
    HMENU bar = CreateMenu();
    n_menu_help = 0;

    HMENU file = CreatePopupMenu();
    add_cmd(file, IDM_EDITOR, "&Editor de programas\tCtrl+E", CMD_EDITOR);
    add_cmd(file, IDM_RUNFILE, "E&jecutar archivo de programa...", CMD_RUNFILE);
    AppendMenuW(file, MF_SEPARATOR, 0, NULL);
    add_cmd(file, IDM_SAVESESSION, "&Guardar sesión ahora\tCtrl+S", CMD_SAVESESSION);
    add_cmd(file, IDM_SAVEDATA, "Guardar datos &como...", CMD_SAVEDATA);
    add_cmd(file, IDM_LOADDATA, "C&argar datos...", CMD_LOADDATA);
    add_cmd(file, IDM_OPENDATA, "Abrir carpeta de &datos", CMD_OPENDATA);
    add_item(file, IDM_BACKUPDB, "&Hacer copia de la base de datos");
    add_item(file, IDM_RESTOREDB, "&Restaurar base de datos de fábrica...");
    AppendMenuW(file, MF_SEPARATOR, 0, NULL);
    add_cmd(file, IDM_EXIT, "&Salir", CMD_QUIT);
    add_popup(bar, file, "&Archivo");

    HMENU md = CreatePopupMenu();
    add_cmd(md, IDM_MODE_DEC, "&Decimal\tCtrl+1", CMD_MODE_DEC);
    add_cmd(md, IDM_MODE_HEX, "&Hexadecimal\tCtrl+2", CMD_MODE_HEX);
    add_cmd(md, IDM_MODE_BIN, "&Binario\tCtrl+3", CMD_MODE_BIN);
    add_cmd(md, IDM_MODE_OCT, "&Octal\tCtrl+4", CMD_MODE_OCT);
    HMENU bn = CreatePopupMenu();
    for (int b = 2; b <= 36; b++) {
        wchar_t lbl[32];
        _snwprintf(lbl, 32, TW("Base %d"), b);
        lbl[31] = 0;
        /* en columnas de 12 para que el menú no ocupe toda la pantalla */
        AppendMenuW(bn, MF_STRING | (b > 2 && (b - 2) % 12 == 0 ? MF_MENUBARBREAK : 0), (UINT_PTR)(IDM_BASEN0 + b), lbl);
        menu_note(IDM_BASEN0 + b, NULL, "Base %d");
    }
    add_popup(md, bn, "Base &N");
    AppendMenuW(md, MF_SEPARATOR, 0, NULL);
    add_cmd(md, IDM_MODEX0 + MODE_ANGLE, "Á&ngulo (° ′ ″)\tCtrl+5", CMD_MODE_ANGLE);
    add_cmd(md, IDM_MODEX0 + MODE_TIME,  "&Tiempo (h:m:s)\tCtrl+6", CMD_MODE_TIME);
    add_cmd(md, IDM_MODEX0 + MODE_FTIN,  "&Pies y pulgadas\tCtrl+7", CMD_MODE_FTIN);
    add_cmd(md, IDM_MODEX0 + MODE_ROMAN, "Números &romanos\tCtrl+8", CMD_MODE_ROMAN);
    add_cmd(md, IDM_MODEX0 + MODE_IP,    "Dirección &IP\tCtrl+9", CMD_MODE_IP);
    add_cmd(md, IDM_MODEX0 + MODE_FRAC,  "&Fracciones", CMD_MODE_FRAC);
    add_cmd(md, IDM_MODEX0 + MODE_STAT,  "&Estadística", CMD_MODE_STAT);
    add_cmd(md, IDM_MODEX0 + MODE_FIN,   "F&inanzas", CMD_MODE_FIN);
    add_cmd(md, IDM_MODEX0 + MODE_CPLX,  "&Complejos", CMD_MODE_CPLX);
    add_cmd(md, IDM_MODEX0 + MODE_MAT,   "&Matrices", CMD_MODE_MAT);
    HMENU fr = CreatePopupMenu();
    for (int i = 0; i < N_FRAC_DEN; i++) {
        wchar_t lbl[64];
        _snwprintf(lbl, 64, TW("Denominador hasta %d"), FRAC_DENS[i]);
        lbl[63] = 0;
        AppendMenuW(fr, MF_STRING, (UINT_PTR)(IDM_FRACDEN0 + i), lbl);
        menu_note(IDM_FRACDEN0 + i, NULL, "Denominador hasta %d");
    }
    AppendMenuW(fr, MF_SEPARATOR, 0, NULL);
    add_item(fr, IDM_FRAC_IMPROPER, "Fracciones &impropias (3/2 en vez de 1 1/2)");
    add_popup(md, fr, "&Opciones de fracciones");
    AppendMenuW(md, MF_SEPARATOR, 0, NULL);
    HMENU wd = CreatePopupMenu();
    for (int i = 0; i < 4; i++) {
        wchar_t lbl[16];
        _snwprintf(lbl, 16, L"%d bits", WORD_CHOICES[i]);
        AppendMenuW(wd, MF_STRING, (UINT_PTR)(IDM_WORD8 + i), lbl);
        menu_note(IDM_WORD8 + i, NULL, "%d bits");
    }
    AppendMenuW(wd, MF_SEPARATOR, 0, NULL);
    add_item(wd, IDM_SIGNED, "Con &signo (complemento a dos)");
    add_popup(md, wd, "&Tamaño de palabra (modos enteros)");
    AppendMenuW(md, MF_SEPARATOR, 0, NULL);
    add_item(md, IDM_LOGIC0 + LOGIC_ALGEBRAIC, "Lógica &algebraica (1 + 2 × 3 = 7)");
    add_item(md, IDM_LOGIC0 + LOGIC_AS_ENTERED, "Lógica co&mo se introduce (1 + 2 × 3 = 9)");
    add_cmd(md, IDM_LOGIC0 + LOGIC_RPN, "Lógica R&PN (pila)\tCtrl+R", CMD_RPN_TOGGLE);
    HMENU st = CreatePopupMenu();
    add_item(st, IDM_RPN0 + RPN_SWAP, "&Intercambiar x e y (x↔y)");
    add_item(st, IDM_RPN0 + RPN_ROLL_DOWN, "Rotar hacia &abajo (R↓)");
    add_item(st, IDM_RPN0 + RPN_ROLL_UP, "Rotar hacia a&rriba (R↑)");
    add_item(st, IDM_RPN0 + RPN_LASTX, "&Último x (LASTx)");
    add_item(st, IDM_RPN0 + RPN_DUP, "&Duplicar x (Enter)");
    add_item(st, IDM_RPN0 + RPN_DROP, "&Quitar x (⌫)");
    add_item(st, IDM_RPN0 + RPN_CLEAR, "&Borrar la pila");
    add_popup(md, st, "Pila RP&N");
    AppendMenuW(md, MF_SEPARATOR, 0, NULL);
    add_item(md, IDM_DEG, "&Grados (DEG)");
    add_item(md, IDM_RAD, "&Radianes (RAD)");
    add_item(md, IDM_GRAD, "Gr&adianes (GRAD)");
    add_popup(bar, md, "&Modo");

    HMENU fmt = CreatePopupMenu();
    add_item(fmt, IDM_FMT_NORMAL, "&Normal");
    add_item(fmt, IDM_FMT_FIX, "&Fijo");
    add_item(fmt, IDM_FMT_SCI, "&Científico");
    add_item(fmt, IDM_FMT_ENG, "&Ingeniería");
    AppendMenuW(fmt, MF_SEPARATOR, 0, NULL);
    for (int i = 0; i < 6; i++) {
        wchar_t lbl[32];
        _snwprintf(lbl, 32, TW("%d dígitos"), DIGIT_CHOICES[i]);
        lbl[31] = 0;
        AppendMenuW(fmt, MF_STRING, (UINT_PTR)(IDM_DIG_4 + i), lbl);
        menu_note(IDM_DIG_4 + i, NULL, "%d dígitos");
    }
    add_popup(bar, fmt, "&Formato");

    /* Ver: lo que cambia la ventana de la calculadora */
    HMENU view = CreatePopupMenu();
    add_cmd(view, IDM_MEMORY, "&Memoria y funciones...\tCtrl+M", CMD_MEMORY);
    add_cmd(view, IDM_MATRIX, "Cuadrícula de matri&ces\tCtrl+K", CMD_MATRIX);
    AppendMenuW(view, MF_SEPARATOR, 0, NULL);
    add_cmd(view, IDM_CLEARHIST, "&Limpiar historial", CMD_CLEARHIST);
    add_cmd(view, IDM_TOPMOST, "Siempre &visible", CMD_TOPMOST);
    add_cmd(view, IDM_LANDSCAPE, "Teclado &horizontal", CMD_LANDSCAPE);
    add_popup(bar, view, "&Ver");

    /* Herramientas: datos y ciencia, gráficas y fechas, nutrición, Pomodoro, configuración */
    HMENU tools = CreatePopupMenu();
    add_cmd(tools, IDM_TABLES, "&Tablas...\tCtrl+T", CMD_TABLES);
    add_cmd(tools, IDM_CONVERT, "&Conversión de unidades...\tCtrl+U", CMD_CONVERT);
    add_cmd(tools, IDM_CURRENCY, "Conversión de &monedas...", CMD_CURRENCY);
    add_cmd(tools, IDM_CONSTANTS, "Constantes &físicas...\tCtrl+F", CMD_CONSTANTS);
    add_cmd(tools, IDM_PERIODIC, "Tabla &periódica...\tCtrl+P", CMD_PERIODIC);
    add_cmd(tools, IDM_PARTICLES, "P&artículas elementales...", CMD_PARTICLES);
    add_cmd(tools, IDM_ASCII, "Tabla A&SCII...", CMD_ASCII);
    AppendMenuW(tools, MF_SEPARATOR, 0, NULL);
    add_cmd(tools, IDM_GRAPHS, "&Gráficas de funciones...", CMD_GRAPHS);
    add_cmd(tools, IDM_DATES, "Calculadora de f&echas...", CMD_DATES);
    AppendMenuW(tools, MF_SEPARATOR, 0, NULL);
    add_cmd(tools, IDM_NUTRITION, "Calculadora &nutricional...\tCtrl+N", CMD_NUTRITION);
    add_cmd(tools, IDM_ENERGY, "Calculadora de calorías y p&roteína...\tCtrl+G", CMD_ENERGY);
    AppendMenuW(tools, MF_SEPARATOR, 0, NULL);
    add_cmd(tools, IDM_RATE, "Tasa de &interés y porcentajes...", CMD_RATE);
    AppendMenuW(tools, MF_SEPARATOR, 0, NULL);
    add_cmd(tools, IDM_POMODORO, "Pomo&doro...", CMD_POMODORO);
    AppendMenuW(tools, MF_SEPARATOR, 0, NULL);
    add_cmd(tools, IDM_OPTIONS, "&Opciones (idioma, tema y pantalla)...", CMD_OPTIONS);
    add_cmd(tools, IDM_SHORTCUTS, "Atajos de tec&lado...", CMD_SHORTCUTS);
    add_popup(bar, tools, "&Herramientas");

    HMENU help = CreatePopupMenu();
    add_cmd(help, IDM_HELP, "&Referencia rápida\tF1", CMD_HELP);
    add_item(help, IDM_ABOUT, "&Acerca de AmazingCalc");
    add_popup(bar, help, "A&yuda");

    if (g.th->dark) {
        /* títulos de la barra dibujados por la ventana; el dato de cada uno es su texto
         * traducido (TW da un puntero permanente) */
        static const char *const TOP[] = { "&Archivo", "&Modo", "&Formato", "&Ver", "&Herramientas", "A&yuda" };
        for (int i = 0; i < 6; i++)
            ModifyMenuW(bar, (UINT)i, MF_BYPOSITION | MF_OWNERDRAW | MF_POPUP,
                        (UINT_PTR)GetSubMenu(bar, i), (LPCWSTR)TW(TOP[i]));
        MENUINFO mi = { sizeof mi };
        mi.fMask = MIM_BACKGROUND;
        mi.hbrBack = theme_brush_back();
        SetMenuInfo(bar, &mi);
    }
    return bar;
}

/* reemplaza la barra de menús (al cambiar de idioma o de tema) */
static void rebuild_menu(void)
{
    HMENU old = GetMenu(g.main);
    SetMenu(g.main, build_menu());
    if (old) DestroyMenu(old);
    update_status();
    DrawMenuBar(g.main);
}

/* fuente de los menús de Windows (para medir los títulos dibujados a mano) */
static HFONT menu_font(void)
{
    NONCLIENTMETRICSW ncm = { sizeof ncm };
    SystemParametersInfoForDpi(SPI_GETNONCLIENTMETRICS, sizeof ncm, &ncm, 0, g.dpi);
    return CreateFontIndirectW(&ncm.lfMenuFont);
}

/* tamaño de un título de la barra de menús (temas oscuros) */
static void measure_menu_item(MEASUREITEMSTRUCT *mi)
{
    const wchar_t *text = (const wchar_t *)mi->itemData;
    HDC dc = GetDC(g.main);
    HFONT f = menu_font();
    HGDIOBJ of = SelectObject(dc, f);
    RECT r = { 0, 0, 0, 0 };
    DrawTextW(dc, text, -1, &r, DT_SINGLELINE | DT_CALCRECT);
    SelectObject(dc, of);
    DeleteObject(f);
    ReleaseDC(g.main, dc);
    mi->itemWidth = (UINT)(r.right - r.left + S(8));
    mi->itemHeight = (UINT)GetSystemMetricsForDpi(SM_CYMENU, g.dpi);
}

/* dibuja un título de la barra de menús con los colores del tema (temas oscuros) */
static void draw_menu_item(const DRAWITEMSTRUCT *d)
{
    const wchar_t *text = (const wchar_t *)d->itemData;
    int hot = (d->itemState & (ODS_HOTLIGHT | ODS_SELECTED)) != 0;
    HBRUSH b = CreateSolidBrush(TC(hot ? g.th->select : g.th->back));
    FillRect(d->hDC, &d->rcItem, b);
    DeleteObject(b);
    HFONT f = menu_font();
    HGDIOBJ of = SelectObject(d->hDC, f);
    SetBkMode(d->hDC, TRANSPARENT);
    SetTextColor(d->hDC, TC((d->itemState & ODS_INACTIVE) ? g.th->dim : g.th->text));
    RECT r = d->rcItem;
    DrawTextW(d->hDC, text, -1, &r, DT_CENTER | DT_VCENTER | DT_SINGLELINE |
              ((d->itemState & ODS_NOACCEL) ? DT_HIDEPREFIX : 0));
    SelectObject(d->hDC, of);
    DeleteObject(f);
}

/* ---------- evaluación ---------- */

void app_after_run(void)
{
    update_status();
    memory_refresh();
    tables_refresh();
    matrix_refresh();
}

/* guarda una entrada para las flechas arriba/abajo (sin repetir la última) */
static void remember_input(const wchar_t *w)
{
    if (ninputs > 0 && wcscmp(inputs[ninputs - 1], w) == 0) { input_pos = ninputs; return; }
    wchar_t **ni = realloc(inputs, (size_t)(ninputs + 1) * sizeof *ni);
    if (!ni) return;
    inputs = ni;
    inputs[ninputs] = _wcsdup(w);
    if (inputs[ninputs]) ninputs++;
    input_pos = ninputs;
}

/* calcula la línea de entrada: la pasa al historial y muestra el resultado o el error */
static void rpn_enter(void);

static void evaluate(void)
{
    if (g.logic == LOGIC_RPN) { rpn_enter(); return; }
    wchar_t *w = window_text_w(h_input);
    if (!w) return;
    if (!w[0]) { free(w); return; }
    char *src = w_to_u8(w);
    if (!src) { free(w); return; }
    if (g.autoparen) {   /* Completar paréntesis: cos(5 se calcula como cos(5) */
        size_t n = strlen(src) + 64;
        char *fixed = malloc(n);
        wchar_t *wf = NULL;
        if (fixed && close_parens(src, fixed, n) > 0 && (wf = u8_to_w(fixed)) != NULL) {
            free(src); src = fixed; fixed = NULL;
            free(w); w = wf;
            SetWindowTextW(h_input, w);
        }
        free(fixed);
    }

    history_add(w, H_EXPR);
    remember_input(w);

    char out[1024], err[512];
    g.print_target = PRINT_MAIN;
    calc_set_as_entered(g.calc, g.logic == LOGIC_AS_ENTERED);   /* sólo la línea de la calculadora */
    CalcStatus st = calc_eval_text(g.calc, src, out, sizeof out, err, sizeof err);
    calc_set_as_entered(g.calc, 0);
    wchar_t *wo = NULL;

    switch (st) {
    case CALC_VALUE: {   /* número (o complejo, o matriz): con el formato de pantalla si el modo lo usa */
        int local = mode_localizes();
        history_add_u8(out, local ? H_NUMBER : H_RESULT);
        set_result_value(out, local);
        SetWindowTextW(h_input, L"");
        break;
    }
    case CALC_TEXT: {
        char line[1100];
        snprintf(line, sizeof line, "\"%s\"", out);
        wo = u8_to_w(line);
        if (wo) {
            history_add(wo, H_RESULT);
            set_result(wo, 0);
        }
        SetWindowTextW(h_input, L"");
        break;
    }
    case CALC_NOVALUE:
        set_result(L"✓", 0);
        SetWindowTextW(h_input, L"");
        break;
    case CALC_ERROR:
        history_add_u8(err, H_ERROR);
        set_result(TW("Error"), 1);
        SendMessageW(h_input, EM_SETSEL, 0, -1);
        break;
    }
    free(wo);
    free(src);
    free(w);
    app_after_run();   /* en Estadística, la barra de estado muestra la cantidad de datos */
}

/* trae la calculadora al frente e inserta text en la línea de entrada */
void app_insert(const wchar_t *text)
{
    SendMessageW(h_input, EM_REPLACESEL, TRUE, (LPARAM)text);
    SetFocus(h_input);
}

/* inserta texto UTF-8 en la posición del cursor de la línea de entrada */
static void insert_u8(const char *s)
{
    wchar_t *w = u8_to_w(s);
    if (w) { SendMessageW(h_input, EM_REPLACESEL, TRUE, (LPARAM)w); free(w); }
}

/* pone run en la línea de entrada y lo calcula (teclas de cálculo inmediato) */
static void run_text(const char *run)
{
    wchar_t *wr = u8_to_w(run);
    if (wr) { SetWindowTextW(h_input, wr); free(wr); evaluate(); }
}

/* ---------- memorias M0-M9 (variables mem0..mem9) ---------- */

/* rótulo de la tecla de la memoria elegida: M0..M9 */
static void update_mem_label(void)
{
    _snwprintf(mem_label, 8, L"M%d", g.mem_slot);
    mem_label[7] = 0;
    for (int i = 0; i < nkeys; i++)
        if (cur->keys[i].kind == K_MEM && !strcmp(cur->keys[i].text, "sel")) InvalidateRect(h_keys[i], NULL, TRUE);
}

/* busca el valor (ya formateado) de una variable para el menú de memorias */
typedef struct { const char *name; char value[160]; int found; } VarFind;
static void var_find_cb(const char *name, const char *value, void *ud)
{
    VarFind *vf = ud;
    if (strcmp(name, vf->name) == 0) {
        snprintf(vf->value, sizeof vf->value, "%s", value);
        vf->found = 1;
    }
}

/* menú de la tecla de memoria: elegir M0-M9 (con su valor) o borrarlas */
static void memory_menu(HWND key)
{
    HMENU m = CreatePopupMenu();
    for (int s = 0; s < N_MEMORIES; s++) {
        char var[16], shown[260];
        mem_var(s, var, sizeof var);
        VarFind vf = { var, "", 0 };
        calc_each_var(g.calc, var_find_cb, &vf);
        if (vf.found) {
            char loc[200];
            if (mode_localizes()) disp_localize(vf.value, loc, sizeof loc);
            else snprintf(loc, sizeof loc, "%s", vf.value);
            snprintf(shown, sizeof shown, "M%d   =  %s", s, loc);
        } else {
            snprintf(shown, sizeof shown, "M%d   %s", s, T("(vacía)"));
        }
        wchar_t *w = u8_to_w(shown);
        AppendMenuW(m, MF_STRING | (s == g.mem_slot ? MF_CHECKED : 0), (UINT_PTR)(IDM_MEMSEL0 + s), w ? w : L"?");
        free(w);
    }
    AppendMenuW(m, MF_SEPARATOR, 0, NULL);
    wchar_t lbl[80];
    _snwprintf(lbl, 80, TW("Borrar M%d"), g.mem_slot);
    lbl[79] = 0;
    AppendMenuW(m, MF_STRING, IDM_MEMCLEAR, lbl);
    AppendMenuW(m, MF_STRING, IDM_MEMCLEARALL, TW("Borrar todas las memorias"));
    RECT r;
    GetWindowRect(key, &r);
    int cmd = TrackPopupMenu(m, TPM_RETURNCMD | TPM_LEFTALIGN | TPM_TOPALIGN | TPM_RIGHTBUTTON, r.left, r.bottom, 0, g.main, NULL);
    DestroyMenu(m);
    if (cmd >= IDM_MEMSEL0 && cmd < IDM_MEMSEL0 + N_MEMORIES) {
        g.mem_slot = cmd - IDM_MEMSEL0;
        update_mem_label();
    } else if (cmd == IDM_MEMCLEAR || cmd == IDM_MEMCLEARALL) {
        for (int s = 0; s < N_MEMORIES; s++) {
            if (cmd == IDM_MEMCLEAR && s != g.mem_slot) continue;
            char var[16];
            mem_var(s, var, sizeof var);
            calc_delete(g.calc, var);
        }
        app_after_run();
    }
}

/* Min, MR, M+ y la tecla de la memoria elegida */
static void memory_key(const Key *k, HWND key)
{
    char var[16];
    mem_var(g.mem_slot, var, sizeof var);
    if (!strcmp(k->text, "sel")) { memory_menu(key); return; }
    if (!strcmp(k->text, "clr")) {   /* MC (Shift + Min): borra la memoria elegida */
        calc_delete(g.calc, var);
        char msg[120];
        snprintf(msg, sizeof msg, T("Memoria M%d borrada."), g.mem_slot);
        app_note(msg, 0);
        app_after_run();
        return;
    }
    if (!strcmp(k->text, "rcl")) {   /* MR: escribe el nombre de la memoria en la entrada */
        if (!calc_has_var(g.calc, var)) {
            char msg[120];
            snprintf(msg, sizeof msg, T("La memoria M%d está vacía."), g.mem_slot);
            app_note(msg, 1);
            return;
        }
        insert_u8(var);
        return;
    }
    char *in = window_text_u8(h_input), run[1200];
    if (mem_run_text(k->text, g.mem_slot, calc_has_var(g.calc, var), in, run, sizeof run)) run_text(run);
    free(in);
}

/* cnv> y <cnv: repiten la última conversión insertada desde la ventana de conversión */
static void conversion_key(const Key *k)
{
    if (!g.cnv_from[0] || !g.cnv_to[0]) {
        app_note(T("cnv> repite la última conversión: elíjala en la ventana de conversión y pulse Insertar."), 0);
        convert_show();
        return;
    }
    char *in = window_text_u8(h_input), run[1200];
    if (cnv_run_text(!strcmp(k->text, "back"), g.cnv_from, g.cnv_to, in, run, sizeof run)) run_text(run);
    free(in);
}

void app_conversion_set(const char *from, const char *to)
{
    snprintf(g.cnv_from, sizeof g.cnv_from, "%s", from);
    snprintf(g.cnv_to, sizeof g.cnv_to, "%s", to);
}

/* ---------- lógica RPN: pila en lugar del historial (calc_rpn_* del motor) ---------- */

static int logic_before_rpn = LOGIC_ALGEBRAIC;   /* a la que vuelve Ctrl+R */

/* vuelve a llenar la lista de la pila (X abajo, junto a la entrada, como en las calculadoras HP:
 * se rellena con niveles vacíos hasta ocupar la altura visible) y muestra x en el resultado grande */
static void rpn_refresh(void)
{
    if (!h_stack) return;
    int depth = calc_rpn_depth(g.calc);
    RECT rc;
    GetClientRect(h_stack, &rc);
    int fit = (rc.bottom - rc.top) / S(26);
    int rows = depth > 4 ? depth : 4;
    if (rows < fit) rows = fit;
    SendMessageW(h_stack, WM_SETREDRAW, FALSE, 0);
    SendMessageW(h_stack, LB_RESETCONTENT, 0, 0);
    char v[1100];
    for (int lv = rows - 1; lv >= 0; lv--) {
        v[0] = 0;
        if (lv < depth) calc_rpn_get(g.calc, lv, v, sizeof v);
        wchar_t *w = u8_to_w(v);
        int idx = (int)SendMessageW(h_stack, LB_ADDSTRING, 0, (LPARAM)(w ? w : L""));
        if (idx >= 0) SendMessageW(h_stack, LB_SETITEMDATA, (WPARAM)idx, (LPARAM)lv);
        free(w);
    }
    SendMessageW(h_stack, WM_SETREDRAW, TRUE, 0);
    SendMessageW(h_stack, LB_SETTOPINDEX, (WPARAM)(rows - 1), 0);
    InvalidateRect(h_stack, NULL, TRUE);
    if (g.logic != LOGIC_RPN) return;
    if (depth > 0 && calc_rpn_get(g.calc, 0, v, sizeof v)) set_result_value(v, mode_localizes());
    else set_result(L"0", 0);
}

/* muestra el error en el resultado (en rojo); la pila no cambia */
static void rpn_fail(const char *err)
{
    wchar_t *w = u8_to_w(err);
    set_result(w ? w : TW("Error"), 1);
    free(w);
    history_add_u8(err, H_ERROR);
    MessageBeep(MB_ICONWARNING);
}

/* pone en la pila lo escrito en la entrada (número o expresión). 0 si hubo un error. */
static int rpn_take_input(void)
{
    wchar_t *w = window_text_w(h_input);
    if (!w) return 0;
    if (!w[0]) { free(w); return 1; }
    char *src = w_to_u8(w);
    size_t n = src ? strlen(src) + 64 : 0;
    char *fixed = src ? malloc(n) : NULL;
    if (!fixed) { free(src); free(w); return 0; }
    if (!g.autoparen || !close_parens(src, fixed, n)) snprintf(fixed, n, "%s", src);
    char err[512];
    g.print_target = PRINT_MAIN;
    int ok = calc_rpn_push(g.calc, fixed, err, sizeof err) != CALC_ERROR;
    if (ok) {
        history_add_u8(fixed, H_EXPR);   /* el historial (oculto en RPN) guarda lo que se escribió */
        remember_input(w);
        SetWindowTextW(h_input, L"");
    } else {
        rpn_fail(err);
        SendMessageW(h_input, EM_SETSEL, 0, -1);
    }
    free(fixed);
    free(src);
    free(w);
    return ok;
}

/* órdenes de la pila: x↔y, R↓, R↑, último x, duplicar, quitar, CLx, borrar */
static void rpn_run_cmd(RpnCmd cmd)
{
    if (cmd != RPN_DUP && !rpn_take_input()) return;
    if (!calc_rpn_cmd(g.calc, cmd)) {
        rpn_fail(T(cmd == RPN_LASTX ? "No hay último x todavía." : "No hay valores suficientes en la pila."));
        return;
    }
    rpn_refresh();
}

/* aplica expr a la pila (x, y, z, t son sus niveles); si falla, la pila queda como estaba */
static void rpn_apply(const char *expr, int need, int pop)
{
    if (!rpn_take_input()) return;
    char err[512];
    g.print_target = PRINT_MAIN;
    if (calc_rpn_apply(g.calc, expr, need, pop, err, sizeof err) == CALC_ERROR) { rpn_fail(err); return; }
    rpn_refresh();
    app_after_run();
}

/* pone en la pila el valor de expr (π, una memoria, ans...) */
static void rpn_push_expr(const char *expr)
{
    if (!rpn_take_input()) return;
    char err[512];
    g.print_target = PRINT_MAIN;
    if (calc_rpn_push(g.calc, expr, err, sizeof err) == CALC_ERROR) { rpn_fail(err); return; }
    rpn_refresh();
    app_after_run();
}

/* Enter: pone lo escrito en la pila; sin nada escrito, duplica x */
static void rpn_enter(void)
{
    if (GetWindowTextLengthW(h_input) > 0) {
        if (rpn_take_input()) rpn_refresh();
    } else {
        rpn_run_cmd(RPN_DUP);
    }
}

/* una tecla en modo RPN; 0 si la resuelve el teclado normal (dígitos, ⌫ escribiendo...) */
static int rpn_key_pressed(const Key *k, HWND key)
{
    int typing = GetWindowTextLengthW(h_input) > 0;
    switch (k->kind) {
    case K_EVAL:
        rpn_enter();
        return 1;
    case K_CLEAR:   /* CLx: borra lo escrito o, si no hay nada, pone x a 0 */
        if (typing) { SetWindowTextW(h_input, L""); rpn_refresh(); }
        else rpn_run_cmd(RPN_CLEAR_X);
        return 1;
    case K_BACK:
        if (typing) return 0;
        rpn_run_cmd(RPN_DROP);
        return 1;
    case K_NEG:
        if (typing) return 0;
        rpn_apply("-(x)", 1, 1);
        return 1;
    case K_MEM: {   /* STO, RCL y M+ trabajan con x */
        char var[16];
        mem_var(g.mem_slot, var, sizeof var);
        if (!strcmp(k->text, "sel")) { memory_menu(key); return 1; }
        if (!strcmp(k->text, "rcl")) {
            if (!calc_has_var(g.calc, var)) {
                char msg[120];
                snprintf(msg, sizeof msg, T("La memoria M%d está vacía."), g.mem_slot);
                app_note(msg, 1);
            } else {
                rpn_push_expr(var);
            }
            return 1;
        }
        if (!strcmp(k->text, "clr")) { calc_delete(g.calc, var); app_after_run(); return 1; }
        if (!rpn_take_input()) return 1;
        char err[512];
        if (!strcmp(k->text, "minus")) {   /* M−: memoria = memoria − x */
            char x[256], run[600];
            cnum r;
            if (calc_rpn_depth(g.calc) < 1 || !calc_rpn_get(g.calc, 0, x, sizeof x)) { rpn_fail(T("No hay valores suficientes en la pila.")); return 1; }
            if (mem_run_text("minus", g.mem_slot, calc_has_var(g.calc, var), x, run, sizeof run) &&
                calc_eval(g.calc, run, &r, err, sizeof err) == CALC_ERROR) rpn_fail(err);
            else { rpn_refresh(); app_after_run(); }
            return 1;
        }
        if (calc_rpn_store(g.calc, var, !strcmp(k->text, "plus"), err, sizeof err) == CALC_ERROR) rpn_fail(err);
        else { rpn_refresh(); app_after_run(); }
        return 1;
    }
    case K_CNV: {   /* cnv> y <cnv convierten x */
        if (!g.cnv_from[0] || !g.cnv_to[0]) return 0;   /* el teclado normal explica cómo elegirla */
        char run[400];
        if (cnv_run_text(!strcmp(k->text, "back"), g.cnv_from, g.cnv_to, "x", run, sizeof run)) rpn_apply(run, 1, 1);
        return 1;
    }
    case K_CONV:
    case K_MATRIX:
        return 0;
    default:
        break;
    }
    char expr[1200];
    int need, pop, cmd;
    switch (rpn_key(k, expr, sizeof expr, &need, &pop, &cmd)) {
    case RA_PUSH:  rpn_push_expr(expr); return 1;
    case RA_APPLY: rpn_apply(expr, need, pop); return 1;
    case RA_CMD:   rpn_run_cmd((RpnCmd)cmd); return 1;
    default:       return 0;   /* RA_INSERT: se escribe como siempre */
    }
}

/* ---------- cronómetro del modo Tiempo (lógica en ../common/cronometro.c) ---------- */

static void set_mode(ModeId m);

static double now_ms(void) { return (double)GetTickCount64(); }

/* muestra el tiempo del cronómetro en el resultado grande */
static void watch_show(void)
{
    char b[64];
    watch_format(watch_shown(&watch, now_ms()), b, sizeof b);
    wchar_t *w = u8_to_w(b);
    set_result(w ? w : L"", 0);
    free(w);
}

/* deja el tiempo mostrado en ans (en horas), para usarlo en un cálculo o guardarlo en una memoria */
static void watch_to_ans(void)
{
    char num[64], err[256];
    cnum r;
    snprintf(num, sizeof num, "%.17g", watch_shown(&watch, now_ms()) / 3600000.0);
    calc_eval(g.calc, num, &r, err, sizeof err);
}

/* el temporizador que refresca la pantalla corre sólo mientras el cronómetro avanza */
static void watch_timer(void)
{
    if (watch_ticking(&watch)) SetTimer(g.main, TIMER_WATCH, 40, NULL);
    else KillTimer(g.main, TIMER_WATCH);
}

/* tiempo de partida de la cuenta regresiva, en horas: lo escrito (1:30:00), si no el tiempo del
 * cronómetro, si no ans. 0 si no hay ninguno (o hay un error, que queda en el historial) */
static double count_from_hours(void)
{
    char *in = window_text_u8(h_input), err[512];
    cnum r = 0;
    double h = 0;
    if (in && in[0]) {
        if (calc_eval(g.calc, in, &r, err, sizeof err) == CALC_ERROR) {
            history_add_u8(err, H_ERROR);
            set_result(TW("Error"), 1);
        } else {
            h = r;
            SetWindowTextW(h_input, L"");
        }
    } else if (watch.base_ms > 0) {
        h = watch.base_ms / 3600000.0;
    } else if (calc_eval(g.calc, "ans", &r, err, sizeof err) != CALC_ERROR) {
        h = r;
    }
    free(in);
    return h > 0 ? h : 0;
}

/* orden del cronómetro: start, stop, lap, reset, count o now (cambia al modo Tiempo si hace falta) */
static void watch_command(const char *c)
{
    if (mode != MODE_TIME) set_mode(MODE_TIME);
    double t = now_ms();
    if (!strcmp(c, "start")) watch_start(&watch, t);
    else if (!strcmp(c, "stop")) { watch_stop(&watch, t); watch_to_ans(); }
    else if (!strcmp(c, "lap")) { watch_lap(&watch, t); watch_to_ans(); }
    else if (!strcmp(c, "reset")) watch_reset(&watch);
    else if (!strcmp(c, "count")) {
        double h = count_from_hours();
        if (h <= 0) {
            if (!result_error) app_note(T("Escriba el tiempo de la cuenta regresiva (por ejemplo 0:05:00) y pulse cuenta."), 0);
            return;
        }
        watch_count(&watch, h * 3600000.0, t);
    } else if (!strcmp(c, "now")) {   /* hora local; con inicio a continuación queda un reloj */
        SYSTEMTIME st;
        GetLocalTime(&st);
        watch_set(&watch, watch_clock_ms(st.wHour, st.wMinute, st.wSecond, st.wMilliseconds));
        watch_to_ans();
    }
    watch_show();
    watch_timer();
    update_status();
}

/* temporizador: refresca el tiempo y avisa cuando la cuenta regresiva llega a cero */
static void watch_tick(void)
{
    int was = watch.finished;
    watch_elapsed(&watch, now_ms());   /* detiene la cuenta regresiva en cero */
    if (mode == MODE_TIME) watch_show();
    if (watch.finished && !was) {
        MessageBeep(MB_ICONASTERISK);
        watch_to_ans();
        app_note(T("La cuenta regresiva llegó a cero."), 0);
    }
    if (!watch_ticking(&watch)) { watch_timer(); update_status(); }
}

/* ---------- tecla Shift ---------- */

/* rótulo de la tecla i: el de RPN (= es Enter...), el de Shift o el normal, ya traducido */
static const wchar_t *key_label(int i)
{
    const Key *k = &cur->keys[i];
    if (k->kind == K_MEM && !strcmp(k->text, "sel")) return mem_label;
    if (shifted && k->slabel) return TW(k->slabel);
    const char *rl = g.logic == LOGIC_RPN ? rpn_key_label(k) : NULL;   /* = es Enter, ( es x↔y... */
    return TW(rl ? rl : k->label);
}

void app_set_shift(int on)
{
    if (on && !mode_has_shift(cur)) on = 0;
    if (shifted == on) return;
    shifted = on;
    for (int i = 0; i < nkeys; i++) {
        key_labels[i] = key_label(i);
        InvalidateRect(h_keys[i], NULL, TRUE);
    }
    update_status();
}

int app_input_base(void) { return mode_base(); }

/* acción de la tecla i del teclado del modo actual */
static int rpn_key_pressed(const Key *k, HWND key);

static void key_pressed(int i)
{
    if (i < 0 || i >= nkeys) return;
    if (cur->keys[i].kind == K_SHIFT) { app_set_shift(!shifted); SetFocus(h_input); return; }
    Key tmp;
    const Key *k = key_effective(&cur->keys[i], shifted, &tmp);   /* con Shift, su segunda función */
    if (shifted) app_set_shift(0);   /* Shift vale para una sola tecla */
    if (k->kind == K_WATCH) { watch_command(k->text); SetFocus(h_input); return; }
    if (k->kind == K_ASCII) { ascii_show(); return; }
    if (k->kind == K_RATE) { rate_show(); return; }
    if (g.logic == LOGIC_RPN && rpn_key_pressed(k, h_keys[i])) { SetFocus(h_input); return; }
    switch (k->kind) {
    case K_MEM:
        memory_key(k, h_keys[i]);
        break;
    case K_CNV:
        conversion_key(k);
        break;
    case K_CONV:
        convert_show();
        return;
    case K_MATRIX:   /* Cuadrícula: lleva el foco a la primera celda */
        matrix_focus();
        return;
    case K_EVAL:
        evaluate();
        break;
    case K_RUN: {   /* Dat, x̄, σ...: calcula al momento con la entrada (o ans) */
        char *in = window_text_u8(h_input);
        char run[1200];
        if (key_run_text(k, in, run, sizeof run)) run_text(run);
        free(in);
        break;
    }
    case K_CLEAR:
        SetWindowTextW(h_input, L"");
        set_result(L"0", 0);
        break;
    case K_BACK: {
        DWORD s, e;
        SendMessageW(h_input, EM_GETSEL, (WPARAM)&s, (LPARAM)&e);
        if (s == e && s > 0) SendMessageW(h_input, EM_SETSEL, s - 1, e);
        SendMessageW(h_input, EM_REPLACESEL, TRUE, (LPARAM)L"");
        break;
    }
    case K_NEG: {   /* x → -(x) → x */
        wchar_t *w = window_text_w(h_input);
        if (!w) break;
        size_t n = wcslen(w);
        if (n == 0) {
            SetWindowTextW(h_input, L"-");
        } else if (n >= 3 && wcsncmp(w, L"-(", 2) == 0 && w[n - 1] == L')') {
            w[n - 1] = 0;
            SetWindowTextW(h_input, w + 2);
        } else {
            wchar_t *nw = malloc((n + 4) * sizeof *nw);
            if (nw) {
                _snwprintf(nw, n + 4, L"-(%ls)", w);
                nw[n + 3] = 0;
                SetWindowTextW(h_input, nw);
                free(nw);
            }
        }
        free(w);
        int len = GetWindowTextLengthW(h_input);
        SendMessageW(h_input, EM_SETSEL, (WPARAM)len, len);
        break;
    }
    case K_OP:
        /* un operador al empezar continúa desde el último resultado */
        if (GetWindowTextLengthW(h_input) == 0) SendMessageW(h_input, EM_REPLACESEL, TRUE, (LPARAM)L"ans");
        insert_u8(key_expr(k->text));
        break;
    default:
        if (k->text) insert_u8(key_expr(k->text));
        break;
    }
    SetFocus(h_input);
}

/* ---------- dibujo propio: teclas, historial, pantalla y barra de estado ---------- */

/* color c oscurecido (tema claro) o aclarado (temas oscuros) para una tecla pulsada */
static COLORREF pressed_color(COLORREF c)
{
    if (g.th->dark)
        return RGB(GetRValue(c) + (255 - GetRValue(c)) / 6, GetGValue(c) + (255 - GetGValue(c)) / 6,
                   GetBValue(c) + (255 - GetBValue(c)) / 6);
    return RGB(GetRValue(c) * 85 / 100, GetGValue(c) * 85 / 100, GetBValue(c) * 85 / 100);
}

/* dibuja una tecla: rectángulo redondeado con el color de su clase */
static void draw_key(const DRAWITEMSTRUCT *d)
{
    int i = (int)d->CtlID - IDC_KEY0;
    if (i < 0 || i >= nkeys) return;
    const Key *k = &cur->keys[i];
    const Theme *t = g.th;
    COLORREF bg, fg = TC(t->key_text), border = TC(t->key_border);
    switch (k->kind) {
    case K_DIGIT: bg = TC(t->key_digit); break;
    case K_INS:
    case K_OP:    bg = TC(t->key_op); break;
    case K_EVAL:  bg = TC(t->accent); fg = TC(t->on_accent); border = bg; break;
    case K_CLEAR:
    case K_BACK:  bg = TC(t->key_clear); break;
    default:      bg = TC(t->key_func); break;
    }
    if (k->kind == K_SHIFT && shifted) { bg = TC(t->accent); fg = TC(t->on_accent); border = bg; }
    else if (shifted && k->slabel) fg = TC(t->accent);   /* las teclas que cambian con Shift */
    if (d->itemState & ODS_DISABLED) {   /* dígito que no existe en la base actual */
        bg = TC(t->key_off_back);
        fg = TC(t->key_off_text);
        border = TC(t->key_off_back);
    } else if (d->itemState & ODS_SELECTED) {
        bg = pressed_color(bg);
    }
    FillRect(d->hDC, &d->rcItem, theme_brush_back());
    HBRUSH b = CreateSolidBrush(bg);
    HPEN p = CreatePen(PS_SOLID, 1, border);
    HGDIOBJ ob = SelectObject(d->hDC, b), op = SelectObject(d->hDC, p);
    int rad = S(8);
    RoundRect(d->hDC, d->rcItem.left, d->rcItem.top, d->rcItem.right, d->rcItem.bottom, rad, rad);
    SelectObject(d->hDC, ob);
    SelectObject(d->hDC, op);
    DeleteObject(b);
    DeleteObject(p);

    SetBkMode(d->hDC, TRANSPARENT);
    SetTextColor(d->hDC, fg);
    HGDIOBJ of = SelectObject(d->hDC, g.font_button);
    RECT r = d->rcItem;
    DrawTextW(d->hDC, key_labels[i] ? key_labels[i] : L"", -1, &r, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    SelectObject(d->hDC, of);
}

/* dibuja una línea del historial: expresión (gris), resultado (derecha), print() o error */
static void draw_history_item(const DRAWITEMSTRUCT *d)
{
    if (d->itemID == (UINT)-1) return;
    int len = (int)SendMessageW(h_history, LB_GETTEXTLEN, d->itemID, 0);
    wchar_t *text = malloc((size_t)(len + 1) * sizeof *text);
    if (!text) return;
    SendMessageW(h_history, LB_GETTEXT, d->itemID, (LPARAM)text);
    HistKind kind = (HistKind)d->itemData;
    const Theme *t = g.th;

    int sel = (d->itemState & ODS_SELECTED) != 0;
    HBRUSH bg = sel ? CreateSolidBrush(TC(t->select)) : NULL;
    FillRect(d->hDC, &d->rcItem, bg ? bg : display_brush_get());
    if (bg) DeleteObject(bg);

    RECT r = d->rcItem;
    r.left += S(10);
    r.right -= S(10);
    SetBkMode(d->hDC, TRANSPARENT);
    UINT flags = DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | DT_END_ELLIPSIS;
    HGDIOBJ of;
    switch (kind) {
    case H_RESULT:
        of = SelectObject(d->hDC, g.font_input);
        SetTextColor(d->hDC, TC(t->text));
        DrawTextW(d->hDC, text, -1, &r, flags | DT_RIGHT);
        break;
    case H_NUMBER: {   /* se guarda como lo da el motor y se dibuja con el formato elegido */
        char *u = w_to_u8(text), shown[1400];
        disp_localize(u ? u : "", shown, sizeof shown);
        free(u);
        wchar_t *ws = u8_to_w(shown);
        of = SelectObject(d->hDC, g.font_input);
        SetTextColor(d->hDC, TC(t->text));
        DrawTextW(d->hDC, ws ? ws : text, -1, &r, flags | DT_RIGHT);
        free(ws);
        break;
    }
    case H_ERROR:
        of = SelectObject(d->hDC, g.font_ui);
        SetTextColor(d->hDC, TC(t->error));
        DrawTextW(d->hDC, text, -1, &r, flags | DT_RIGHT);
        break;
    case H_PRINT:
        of = SelectObject(d->hDC, g.font_mono);
        SetTextColor(d->hDC, TC(t->print));
        DrawTextW(d->hDC, text, -1, &r, flags);
        break;
    default:
        of = SelectObject(d->hDC, g.font_mono);
        SetTextColor(d->hDC, TC(t->dim));
        DrawTextW(d->hDC, text, -1, &r, flags);
        break;
    }
    SelectObject(d->hDC, of);
    free(text);
}

/* dibuja un nivel de la pila: su nombre (X, Y, Z, T, 5...) a la izquierda y el valor a la derecha */
static void draw_stack_item(const DRAWITEMSTRUCT *d)
{
    if (d->itemID == (UINT)-1) return;
    int len = (int)SendMessageW(h_stack, LB_GETTEXTLEN, d->itemID, 0);
    wchar_t *text = malloc((size_t)(len + 1) * sizeof *text);
    if (!text) return;
    SendMessageW(h_stack, LB_GETTEXT, d->itemID, (LPARAM)text);
    int lv = (int)d->itemData;
    const Theme *t = g.th;
    int sel = (d->itemState & ODS_SELECTED) != 0 && len > 0;
    HBRUSH bg = sel ? CreateSolidBrush(TC(t->select)) : NULL;
    FillRect(d->hDC, &d->rcItem, bg ? bg : display_brush_get());
    if (bg) DeleteObject(bg);

    RECT r = d->rcItem;
    r.left += S(10);
    r.right -= S(10);
    SetBkMode(d->hDC, TRANSPARENT);
    UINT flags = DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX;
    static const wchar_t *const NAMES[] = { L"X", L"Y", L"Z", L"T" };
    wchar_t name[8];
    if (lv < 4) wcscpy(name, NAMES[lv]);
    else if (len > 0) _snwprintf(name, 8, L"%d", lv + 1);
    else name[0] = 0;   /* relleno de arriba */
    name[7] = 0;
    HGDIOBJ of = SelectObject(d->hDC, g.font_ui);
    SetTextColor(d->hDC, TC(lv == 0 ? t->accent : t->dim));
    DrawTextW(d->hDC, name, -1, &r, flags);
    r.left += S(34);
    SelectObject(d->hDC, g.font_input);
    SetTextColor(d->hDC, TC(t->text));
    wchar_t *ws = NULL;
    if (len > 0 && mode_localizes()) {
        char *u = w_to_u8(text), shown[1400];
        disp_localize(u ? u : "", shown, sizeof shown);
        free(u);
        ws = u8_to_w(shown);
    }
    DrawTextW(d->hDC, ws ? ws : text, -1, &r, flags | DT_RIGHT | DT_END_ELLIPSIS);
    free(ws);
    SelectObject(d->hDC, of);
    free(text);
}

/* pinta el fondo de la pantalla (panel con borde redondeado) y la barra de estado */
static void paint_main(HWND hwnd, HDC dc)
{
    const Theme *t = g.th;
    FillRect(dc, &r_display, display_brush_get());
    HPEN pen = CreatePen(PS_SOLID, 1, TC(t->border));
    HGDIOBJ op = SelectObject(dc, pen);
    HGDIOBJ ob = SelectObject(dc, GetStockObject(NULL_BRUSH));
    RoundRect(dc, r_display.left, r_display.top, r_display.right, r_display.bottom, S(8), S(8));
    RECT rh;
    GetWindowRect(h_history, &rh);
    MapWindowPoints(NULL, hwnd, (POINT *)&rh, 2);
    MoveToEx(dc, r_display.left + S(10), rh.bottom, NULL);   /* separa el historial de la entrada */
    LineTo(dc, r_display.right - S(10), rh.bottom);
    if (IsWindowVisible(g.matrix)) {   /* y el panel de matrices del historial */
        MoveToEx(dc, r_display.left + S(10), rh.top - 1, NULL);
        LineTo(dc, r_display.right - S(10), rh.top - 1);
    }

    /* barra de estado: línea superior y tres partes de texto */
    FillRect(dc, &r_status, theme_brush_back());
    MoveToEx(dc, r_status.left, r_status.top, NULL);
    LineTo(dc, r_status.right, r_status.top);
    SelectObject(dc, ob);
    SelectObject(dc, op);
    DeleteObject(pen);
    HGDIOBJ of = SelectObject(dc, g.font_ui);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, TC(t->dim));
    int x[4] = { r_status.left + S(10), r_status.left + S(120), r_status.left + S(240), r_status.right - S(8) };
    if (status_help[0]) {   /* ayuda de la tecla o del menú: ocupa toda la barra */
        RECT r = { x[0], r_status.top + 1, x[3], r_status.bottom };
        SetTextColor(dc, TC(t->text));
        DrawTextW(dc, status_help, -1, &r, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | DT_END_ELLIPSIS);
    } else for (int i = 0; i < 3; i++) {
        RECT r = { x[i], r_status.top + 1, x[i + 1] - S(8), r_status.bottom };
        DrawTextW(dc, status_text[i], -1, &r, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | DT_END_ELLIPSIS);
    }
    SelectObject(dc, of);
}

/* ---------- línea de entrada: Enter, flechas, Escape ---------- */

static LRESULT CALLBACK input_proc(HWND h, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR id, DWORD_PTR ref)
{
    (void)id; (void)ref;
    if (msg == WM_KEYDOWN) {
        if (wp == VK_RETURN) { evaluate(); return 0; }
        if (wp == VK_BACK && g.logic == LOGIC_RPN && GetWindowTextLengthW(h) == 0) { rpn_run_cmd(RPN_DROP); return 0; }
        if (wp == VK_ESCAPE) { SetWindowTextW(h, L""); return 0; }
        /* modo Tiempo sin nada escrito: las flechas manejan el cronómetro (→ inicio, ← parar,
         * ↑ vuelta, ↓ a cero) */
        if (mode == MODE_TIME && GetWindowTextLengthW(h) == 0 &&
            (wp == VK_RIGHT || wp == VK_LEFT || wp == VK_UP || wp == VK_DOWN)) {
            watch_command(wp == VK_RIGHT ? "start" : wp == VK_LEFT ? "stop" : wp == VK_UP ? "lap" : "reset");
            return 0;
        }
        if ((wp == VK_UP || wp == VK_DOWN) && ninputs > 0) {
            if (wp == VK_UP && input_pos > 0) input_pos--;
            if (wp == VK_DOWN && input_pos < ninputs) input_pos++;
            SetWindowTextW(h, input_pos < ninputs ? inputs[input_pos] : L"");
            int len = GetWindowTextLengthW(h);
            SendMessageW(h, EM_SETSEL, (WPARAM)len, len);
            return 0;
        }
    }
    if (msg == WM_CHAR && (wp == L'\r' || wp == 27)) return 0;   /* sin pitido */
    if (msg == WM_CHAR && g.logic == LOGIC_RPN) {
        if (wp == 8 && GetWindowTextLengthW(h) == 0) return 0;   /* ⌫ con la entrada vacía ya quitó x */
        /* + - * / ^ escritos después de un número (o sin nada escrito) operan sobre la pila */
        static const wchar_t OPS[] = L"+-*/^";
        if (wp && wcschr(OPS, (wchar_t)wp)) {
            char *in = window_text_u8(h);
            int plain = rpn_plain_number(in, mode_base());
            free(in);
            if (plain) {
                char t[2] = { (char)wp, 0 };
                Key k = { t, t, K_OP, 1 };
                rpn_key_pressed(&k, NULL);
                return 0;
            }
        }
    }
    return DefSubclassProc(h, msg, wp, lp);
}

/* ---------- distribución ---------- */

/* coloca la pantalla, las teclas y la barra de estado según el tamaño de la ventana */
static void layout(HWND hwnd)
{
    RECT rc;
    GetClientRect(hwnd, &rc);
    int sb = S(24);   /* alto de la barra de estado */
    r_status.left = 0;
    r_status.right = rc.right;
    r_status.top = rc.bottom - sb;
    r_status.bottom = rc.bottom;

    int m = S(10), gap = S(5);
    int w = rc.right - m * 2;
    int h = rc.bottom - sb - m * 2;
    int is_mat = mode == MODE_MAT;   /* modo Matrices: panel de la cuadrícula sobre el historial */
    /* teclado horizontal: funciones a la izquierda y teclas principales a la derecha */
    int split = g.landscape ? mode_split(cur) : 0;
    int rows_l = g.landscape ? mode_rows_part(cur, 0) : 0, rows_r = g.landscape ? mode_rows_part(cur, 1) : 0;
    int krows_max = g.landscape ? (rows_l > rows_r ? rows_l : rows_r) : mode_rows(cur);
    int keys_h = h * (is_mat ? 38 : g.landscape ? 48 : 52) / 100;
    if (keys_h < S(krows_max * 30)) keys_h = S(krows_max * 30);
    int rpt = disp.font_size ? disp.font_size : 22;   /* el resultado crece con su fuente */
    int result_h = S(rpt * 4 / 3 + 18), input_h = S(34);
    if (result_h < S(48)) result_h = S(48);
    int disp_h = h - keys_h - m;
    if (disp_h < result_h + input_h + S(40)) disp_h = result_h + input_h + S(40);

    r_display.left = m;
    r_display.top = m;
    r_display.right = m + w;
    r_display.bottom = m + disp_h;

    int pad = S(1);
    int inner_w = w - pad * 2;
    int hist_h = disp_h - result_h - input_h - pad * 2 - S(1);
    int ph = 0;   /* alto del panel de matrices: lo que necesita, dejando al historial unas líneas */
    if (is_mat) {
        ph = matrix_height(inner_w);
        if (ph > hist_h - S(52)) ph = hist_h - S(52);
        if (ph < S(110)) ph = hist_h - S(24) < S(110) ? hist_h - S(24) : S(110);
    }
    matrix_place(m + pad, m + pad, inner_w, ph, is_mat);
    int hist_y = m + pad + (is_mat ? ph + S(1) : 0);
    MoveWindow(h_history, m + pad, hist_y, inner_w, hist_h - (hist_y - m - pad), TRUE);
    MoveWindow(h_stack, m + pad, hist_y, inner_w, hist_h - (hist_y - m - pad), TRUE);
    ShowWindow(h_history, g.logic == LOGIC_RPN ? SW_HIDE : SW_SHOW);
    ShowWindow(h_stack, g.logic == LOGIC_RPN ? SW_SHOW : SW_HIDE);
    if (g.logic == LOGIC_RPN) rpn_refresh();   /* cabe otra cantidad de niveles */
    MoveWindow(h_input, m + S(10), m + pad + hist_h + S(1) + S(6), inner_w - S(20), input_h - S(8), TRUE);
    MoveWindow(h_result, m + S(10), m + pad + hist_h + S(1) + input_h, inner_w - S(20), result_h - pad, TRUE);

    int ky = m + disp_h + m;
    int kh = rc.bottom - sb - m - ky;
    int kcols = cur->cols;
    int mid = S(16);   /* separación entre las dos partes del teclado horizontal */
    int part_w = g.landscape ? (w - mid) / 2 : w;
    int bw = (part_w - gap * (kcols - 1)) / kcols;
    int col = 0, row = 0;
    for (int i = 0; i < nkeys; i++) {
        int right = g.landscape && i >= split;
        if (g.landscape && i == split) { col = 0; row = 0; }
        int krows = g.landscape ? (right ? rows_r : rows_l) : mode_rows(cur);
        if (krows < 1) krows = 1;
        int bh = (kh - gap * (krows - 1)) / krows;   /* cada parte ocupa todo el alto */
        int x0 = m + (right ? w - part_w : 0);
        int span = cur->keys[i].span;
        int x = x0 + col * (bw + gap);
        int y = ky + row * (bh + gap);
        int bwi = bw * span + gap * (span - 1);
        if (col + span == kcols) bwi = x0 + part_w - x;   /* ajusta el redondeo en la última columna */
        MoveWindow(h_keys[i], x, y, bwi, bh, TRUE);
        col += span;
        if (col >= kcols) { col = 0; row++; }
    }
    InvalidateRect(hwnd, NULL, TRUE);
}

/* pone las fuentes en los controles de la ventana principal */
static void apply_fonts(void)
{
    SendMessageW(h_input, WM_SETFONT, (WPARAM)g.font_input, TRUE);
    SendMessageW(h_result, WM_SETFONT, (WPARAM)g.font_result, TRUE);
    SendMessageW(h_history, LB_SETITEMHEIGHT, 0, S(24));
    SendMessageW(h_stack, LB_SETITEMHEIGHT, 0, S(26));
    /* alineación del resultado (Opciones) */
    LONG st = GetWindowLongW(h_result, GWL_STYLE) & ~(LONG)SS_TYPEMASK;
    st |= disp.align == ALIGN_LEFT ? SS_LEFT : disp.align == ALIGN_CENTER ? SS_CENTER : SS_RIGHT;
    SetWindowLongW(h_result, GWL_STYLE, st);
    InvalidateRect(h_result, NULL, TRUE);
    for (int i = 0; i < nkeys; i++) InvalidateRect(h_keys[i], NULL, TRUE);
}

/* ---------- ayuda ---------- */

/* Referencia rápida (F1). El texto es uno solo para poder traducirlo entero. */
static void show_help(void)
{
    MessageBoxW(g.main, TW(
        "Escriba una expresión y pulse Enter.\n\n"
        "Operadores:  + - * / % ^ !   == != < <= > >=   and or not\n"
        "Funciones:  sin cos tan asin acos atan ln log exp sqrt root abs round\n"
        "                    nCr nPr gamma min max sum avg gcd lcm rand ...\n"
        "Constantes:  pi  e  ans (último resultado)\n"
        "Números:  1.5e3   0xFF   0b1010   0o17\n\n"
        "Variables:  r = 2\n"
        "Funciones propias:  f(x) = x^2 + 1\n"
        "Programas (if, while, for, func...):  Archivo > Editor de programas\n\n"
        "Tablas:  buscar(\"elementos\", \"simbolo\", \"Fe\", \"masa\")\n"
        "              dato(\"elementos\", 79, \"nombre\")      Herramientas > Tablas\n\n"
        "Lógica:  Modo > algebraica, como se introduce (1 + 2 × 3 = 9) o RPN con pila (Ctrl+R)\n"
        "Herramientas > Tabla periódica (Ctrl+P) · Partículas (Ctrl+Mayús+P) · Tabla ASCII (Ctrl+Mayús+A)\n"
        "Shift (⇧ o F2): segunda función de las teclas · Herramientas > Atajos de teclado (Ctrl+Mayús+K)\n"
        "Modo Tiempo: cronómetro (→ inicio, ← parar, ↑ vuelta, ↓ a cero), cuenta y ahora (F4)\n"
        "Herramientas > Pomodoro (Ctrl+D): períodos de estudio y descanso con aviso y sonido\n"
        "Herramientas > Gráficas (Ctrl+Mayús+G): funciones y su análisis · Fechas (Ctrl+Mayús+D): diferencia entre fechas\n\n"
        "Teclas:  Enter = calcular · Esc = borrar · ↑ ↓ = entradas anteriores\n"
        "Las funciones y variables se guardan al salir.\n\n"
        "Documentación completa en la carpeta docs/."),
        TW("Referencia rápida"), MB_OK | MB_ICONINFORMATION);
}

/* ---------- comandos ---------- */

/* Archivo > Ejecutar archivo de programa */
static void run_file(void)
{
    wchar_t path[MAX_PATH] = L"", filter[256];
    ncp_filter(filter, 256);
    OPENFILENAMEW of = { sizeof of };
    of.hwndOwner = g.main;
    of.lpstrFilter = filter;
    of.lpstrFile = path;
    of.nMaxFile = MAX_PATH;
    of.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;
    if (!GetOpenFileNameW(&of)) return;
    char *p = w_to_u8(path);
    if (!p) return;
    char err[512];
    const wchar_t *name = wcsrchr(path, L'\\');
    history_add(name ? name + 1 : path, H_EXPR);
    g.print_target = PRINT_MAIN;
    if (calc_run_file(g.calc, p, err, sizeof err) == CALC_ERROR) {
        history_add_u8(err, H_ERROR);
        set_result(TW("Error"), 1);
    } else {
        set_result(L"✓", 0);
    }
    free(p);
    app_after_run();
}

/* guarda funciones y variables en datos/sesion.ncp; quiet: sin aviso si sale bien */
static void save_session(int quiet)
{
    char err[512];
    if (!calc_save_session(g.calc, err, sizeof err)) {
        wchar_t *w = u8_to_w(err);
        MessageBoxW(g.main, w ? w : L"error", TW("No se pudo guardar la sesión"), MB_OK | MB_ICONWARNING);
        free(w);
    } else if (!quiet) {
        status_set(2, TW("Sesión guardada"));
    }
}

/* ---------- modos ---------- */

/* ---------- ayuda: globos de las teclas y barra de estado ---------- */

int app_key_help(int index, char *title, size_t tsz, char *body, size_t bsz)
{
    if (index < 0 || index >= nkeys) return 0;
    return help_key(&cur->keys[index], (int)mode, shifted, g.logic == LOGIC_RPN, title, tsz, body, bsz);
}

int app_key_status(int index, char *out, size_t sz)
{
    if (index < 0 || index >= nkeys) return 0;
    return help_key_status(&cur->keys[index], (int)mode, shifted, g.logic == LOGIC_RPN, out, sz);
}

void app_status_help(const char *text)
{
    wchar_t *w = text && help_status_on() ? u8_to_w(text) : NULL;
    if (wcscmp(status_help, w ? w : L"")) {
        wcsncpy(status_help, w ? w : L"", 399);
        status_help[399] = 0;
        if (g.main) InvalidateRect(g.main, &r_status, FALSE);
    }
    free(w);
}

void app_help_mode_changed(void)
{
    help_apply();
    app_status_help(NULL);
}

/* crea las teclas del modo actual (los dígitos que no existen en la base quedan desactivados) */
static void create_keys(void)
{
    for (int i = 0; i < nkeys; i++) {
        DestroyWindow(h_keys[i]);
        h_keys[i] = NULL;
    }
    nkeys = cur->nkeys < MAX_KEYS ? cur->nkeys : MAX_KEYS;
    int base = mode_base();
    for (int i = 0; i < nkeys; i++) {
        key_labels[i] = key_label(i);
        DWORD st = WS_CHILD | WS_VISIBLE | BS_OWNERDRAW | (key_enabled(&cur->keys[i], base) ? 0 : WS_DISABLED);
        h_keys[i] = CreateWindowExW(0, L"BUTTON", key_labels[i], st, 0, 0, 0, 0, g.main,
                                    (HMENU)(INT_PTR)(IDC_KEY0 + i), g.inst, NULL);
        help_key_tooltip(h_keys[i], i);
    }
}

/* pasa al motor la base, el tamaño de palabra y la forma de mostrar resultados del modo */
static void apply_mode(void)
{
    int b = mode_base();
    calc_set_base(g.calc, b);
    calc_set_input_base(g.calc, b);
    calc_set_word(g.calc, cur->integer ? word_bits : 0, word_signed);
    calc_set_display(g.calc, (DisplayMode)cur->disp);
    calc_set_fraction(g.calc, frac_den, frac_mixed);
    calc_set_complex(g.calc, cur->cplx);
}

/* muestra el último resultado en la base y el tamaño de palabra nuevos */
static void show_ans(void)
{
    char out[256], err[256];
    if (calc_eval_text(g.calc, "ans", out, sizeof out, err, sizeof err) != CALC_VALUE) return;
    set_result_value(out, mode_localizes());
}

/* cambia de modo: motor, teclado, distribución y barra de estado */
static void set_mode(ModeId m)
{
    mode = m;
    cur = &MODES[m];
    shifted = 0;
    apply_mode();
    create_keys();
    ascii_mode_changed();   /* la tabla ASCII muestra los códigos en la base nueva */
    layout(g.main);
    update_status();
    show_ans();
    if (g.logic == LOGIC_RPN) rpn_refresh();   /* la pila se muestra en la base del modo nuevo */
}

/* ---------- idioma y tema (los cambia la ventana de opciones) ---------- */

void app_set_language(CalcLang l)
{
    calc_set_language(l);
    rebuild_menu();
    create_keys();
    layout(g.main);
    SendMessageW(h_input, EM_SETCUEBANNER, TRUE, (LPARAM)TW("Escriba una expresión y pulse Enter"));
    if (result_error) set_result(TW("Error"), 1);
    update_status();
    editor_relabel();
    tables_relabel();
    memory_relabel();
    convert_relabel();
    matrix_relabel();
    layout(g.main);   /* el panel de matrices pudo cambiar de alto con los textos nuevos */
    nutrition_relabel();
    micro_relabel();
    energy_relabel();
    rate_relabel();
    currency_relabel();
    pomodoro_relabel();
    graphs_relabel();
    dates_relabel();
    constants_relabel();
    periodic_relabel();
    particles_relabel();
    detail_relabel();
    options_relabel();
    ascii_relabel();
    shortcuts_relabel();
}

/* cambia la lógica de cálculo: algebraica, como se introduce o RPN (Opciones, menú Modo, Ctrl+R) */
void app_set_logic(int logic)
{
    if (logic < 0 || logic >= LOGIC_COUNT) return;
    if (logic == LOGIC_RPN && g.logic != LOGIC_RPN) logic_before_rpn = g.logic;
    int was_rpn = g.logic == LOGIC_RPN;
    g.logic = logic;
    create_keys();   /* en RPN, = es Enter, ( es x↔y... */
    layout(g.main);   /* la pila ocupa el lugar del historial */
    update_status();
    if (logic == LOGIC_RPN) rpn_refresh();
    else if (was_rpn) show_ans();
    options_sync();
}

/* teclado horizontal (Ver > Teclado horizontal u Opciones): ensancha o estrecha la ventana */
void app_set_landscape(int on)
{
    g.landscape = on != 0;
    RECT r;
    GetWindowRect(g.main, &r);
    int w = r.right - r.left, h = r.bottom - r.top;
    if (!IsZoomed(g.main)) {
        if (g.landscape && w < S(800)) w = S(860);
        else if (!g.landscape && w > S(600)) w = S(430);
        if (!g.landscape && h < S(620)) h = S(680);
        SetWindowPos(g.main, NULL, 0, 0, w, h, SWP_NOMOVE | SWP_NOZORDER);
    }
    layout(g.main);
    RedrawWindow(g.main, NULL, NULL, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN);   /* sin restos del resultado anterior */
    update_status();
    options_sync();
}

/* orden del menú que corresponde a cada orden con atajo (0 si no tiene) */
static int cmd_idm(int c)
{
    static const int MODE_CMD[] = { IDM_MODE_DEC, IDM_MODE_HEX, IDM_MODE_BIN, IDM_MODE_OCT };
    if (c >= CMD_MODE_DEC && c <= CMD_MODE_OCT) return MODE_CMD[c - CMD_MODE_DEC];
    if (c >= CMD_MODE_ANGLE && c <= CMD_MODE_MAT) return IDM_MODEX0 + MODE_ANGLE + (c - CMD_MODE_ANGLE);
    if (c >= CMD_WATCH_START && c <= CMD_WATCH_NOW) return IDM_WATCH0 + (c - CMD_WATCH_START);
    switch (c) {
    case CMD_EDITOR: return IDM_EDITOR;           case CMD_RUNFILE: return IDM_RUNFILE;
    case CMD_SAVESESSION: return IDM_SAVESESSION; case CMD_SAVEDATA: return IDM_SAVEDATA;
    case CMD_LOADDATA: return IDM_LOADDATA;       case CMD_OPENDATA: return IDM_OPENDATA;
    case CMD_QUIT: return IDM_EXIT;               case CMD_RPN_TOGGLE: return IDM_LOGIC_RPN_TOGGLE;
    case CMD_TABLES: return IDM_TABLES;           case CMD_MEMORY: return IDM_MEMORY;
    case CMD_CONVERT: return IDM_CONVERT;         case CMD_MATRIX: return IDM_MATRIX;
    case CMD_CONSTANTS: return IDM_CONSTANTS;     case CMD_PERIODIC: return IDM_PERIODIC;
    case CMD_PARTICLES: return IDM_PARTICLES;     case CMD_NUTRITION: return IDM_NUTRITION;
    case CMD_ENERGY: return IDM_ENERGY;           case CMD_ASCII: return IDM_ASCII;
    case CMD_POMODORO: return IDM_POMODORO;
    case CMD_CURRENCY: return IDM_CURRENCY;       case CMD_RATE: return IDM_RATE;
    case CMD_GRAPHS: return IDM_GRAPHS;           case CMD_DATES: return IDM_DATES;
    case CMD_CLEARHIST: return IDM_CLEARHIST;     case CMD_TOPMOST: return IDM_TOPMOST;
    case CMD_LANDSCAPE: return IDM_LANDSCAPE;     case CMD_OPTIONS: return IDM_OPTIONS;
    case CMD_SHORTCUTS: return IDM_SHORTCUTS;     case CMD_SHIFT: return IDM_SHIFT;
    case CMD_HELP: return IDM_HELP;
    default: return 0;
    }
}

/* vuelve a hacer la tabla de atajos de Windows con los atajos actuales */
static void accel_rebuild(void)
{
    ACCEL acc[CMD_COUNT];
    int n = 0;
    for (int c = 0; c < CMD_COUNT; c++) {
        Shortcut s = sc_get((CmdId)c);
        int id = cmd_idm(c);
        if (!s.key || !id) continue;
        acc[n].fVirt = (BYTE)(FVIRTKEY | (s.mods & SC_CTRL ? FCONTROL : 0) | (s.mods & SC_SHIFT ? FSHIFT : 0) |
                              (s.mods & SC_ALT ? FALT : 0));
        acc[n].key = (WORD)(s.key >= SC_F(1) ? VK_F1 + (s.key - SC_F(1)) : s.key);
        acc[n].cmd = (WORD)id;
        n++;
    }
    if (haccel) DestroyAcceleratorTable(haccel);
    haccel = n ? CreateAcceleratorTableW(acc, n) : NULL;
}

void app_shortcuts_changed(void)
{
    accel_rebuild();
    rebuild_menu();   /* los menús muestran los atajos nuevos */
}

/* ---------- guardar y cargar datos, valores de fábrica ---------- */

/* Archivo > Guardar datos como: funciones, memorias, variables y datos de estadística */
static void save_data_as(void)
{
    wchar_t path[MAX_PATH], filter[256];
    _snwprintf(path, MAX_PATH, L"%ls", TW("datos.ncp"));
    ncp_filter(filter, 256);
    wchar_t *dir = u8_to_w(g.data_dir);
    OPENFILENAMEW of = { sizeof of };
    of.hwndOwner = g.main;
    of.lpstrFilter = filter;
    of.lpstrFile = path;
    of.nMaxFile = MAX_PATH;
    of.lpstrInitialDir = dir;
    of.lpstrDefExt = L"ncp";
    of.lpstrTitle = TW("Guardar datos como");
    of.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST;
    BOOL ok = GetSaveFileNameW(&of);
    free(dir);
    if (!ok) return;
    char *p = w_to_u8(path), err[512];
    if (!p) return;
    if (!calc_save_session_to(g.calc, p, 1, err, sizeof err)) {
        wchar_t *w = u8_to_w(err);
        MessageBoxW(g.main, w ? w : L"error", TW("No se pudieron guardar los datos"), MB_OK | MB_ICONWARNING);
        free(w);
    } else {
        char msg[1200];
        snprintf(msg, sizeof msg, T("Datos guardados en %s"), p);
        app_note(msg, 0);
    }
    free(p);
}

/* Archivo > Cargar datos: reemplaza funciones, memoria y estadística por las del archivo; antes
 * guarda lo actual en sesion_anterior.ncp por si hiciera falta volver atrás */
static void load_data(void)
{
    wchar_t path[MAX_PATH] = L"", filter[256];
    ncp_filter(filter, 256);
    wchar_t *dir = u8_to_w(g.data_dir);
    OPENFILENAMEW of = { sizeof of };
    of.hwndOwner = g.main;
    of.lpstrFilter = filter;
    of.lpstrFile = path;
    of.nMaxFile = MAX_PATH;
    of.lpstrInitialDir = dir;
    of.lpstrTitle = TW("Cargar datos");
    of.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;
    BOOL ok = GetOpenFileNameW(&of);
    free(dir);
    if (!ok) return;
    if (MessageBoxW(g.main, TW("Los datos del archivo reemplazan las funciones, memorias, variables y datos de "
                               "estadística actuales. Lo actual se guarda antes en sesion_anterior.ncp "
                               "(carpeta de datos). ¿Continuar?"),
                    TW("Cargar datos"), MB_YESNO | MB_ICONQUESTION) != IDYES) return;
    char *p = w_to_u8(path), err[1200], backup[2200];
    if (!p) return;
    snprintf(backup, sizeof backup, "%s\\sesion_anterior.ncp", g.data_dir);
    if (!calc_save_session_to(g.calc, backup, 1, err, sizeof err)) {
        wchar_t *w = u8_to_w(err);
        MessageBoxW(g.main, w ? w : L"error", TW("No se pudieron cargar los datos"), MB_OK | MB_ICONWARNING);
        free(w);
        free(p);
        return;
    }
    calc_clear_user(g.calc);
    g.print_target = PRINT_MAIN;
    const wchar_t *name = wcsrchr(path, L'\\');
    history_add(name ? name + 1 : path, H_EXPR);
    if (calc_run_file(g.calc, p, err, sizeof err) == CALC_ERROR) {
        history_add_u8(err, H_ERROR);
        set_result(TW("Error"), 1);
    } else {
        app_note(T("Datos cargados."), 0);
        set_result(L"✓", 0);
    }
    free(p);
    app_after_run();
}

/* Archivo > Restaurar base de datos de fábrica: vuelve a poner las tablas de fábrica desde
 * amazingcalc_default.db (las tablas propias y la configuración se conservan) */
static void restore_database(HWND parent)
{
    if (MessageBoxW(parent, TW("Las tablas de fábrica (elementos, partículas, unidades, constantes, alimentos y porciones) "
                               "volverán a quedar como vienen con AmazingCalc, desde la copia amazingcalc_default.db.\n\n"
                               "Sus tablas propias, funciones, memorias y configuración se conservan, y antes se guarda "
                               "una copia de la base actual en la carpeta de respaldos.\n\n¿Continuar?"),
                    TW("Restaurar base de datos de fábrica"), MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) != IDYES) return;
    static char report[4096];
    int ok = calc_db_restore(g.calc, NULL, report, sizeof report);
    if (g.tables) tables_refresh();
    periodic_data_changed();
    particles_data_changed();
    convert_data_changed();
    constants_data_changed();
    nutrition_data_changed();
    wchar_t *w = u8_to_w(report);
    MessageBoxW(parent, w ? w : L"", TW("Restaurar base de datos de fábrica"), MB_OK | (ok ? MB_ICONINFORMATION : MB_ICONWARNING));
    free(w);
}

/* Opciones > Valores de fábrica: borra la configuración (idioma, tema, pantalla, modo, atajos...) y
 * vuelve a abrir AmazingCalc. Las funciones, memorias y tablas no se tocan. */
void app_factory_reset(HWND parent)
{
    if (MessageBoxW(parent, TW("Se borrará la configuración (idioma, tema, pantalla, modo, teclado y atajos "
                               "de teclado) y AmazingCalc se abrirá de nuevo con los valores de fábrica.\n\n"
                               "Sus funciones, memorias, variables y tablas no se tocan.\n\n¿Continuar?"),
                    TW("Valores de fábrica"), MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) != IDYES) return;
    if (!editor_confirm_close()) return;
    save_session(1);
    wchar_t ini[2200];
    config_path(ini, 2200);
    DeleteFileW(ini);
    calc_settings_clear(g.calc);
    no_config_save = 1;
    wchar_t exe[2048];
    if (GetModuleFileNameW(NULL, exe, 2048)) ShellExecuteW(NULL, L"open", exe, NULL, NULL, SW_SHOWNORMAL);
    DestroyWindow(g.main);
}

void app_set_autoparen(int on)
{
    g.autoparen = on != 0;
    options_sync();
}

/* cambiaron las opciones de pantalla: fuente, alineación, colores y separadores */
void app_display_changed(void)
{
    disp_fix();
    if (display_brush) DeleteObject(display_brush);
    display_brush = disp.panel_color != DISP_COLOR_THEME ? CreateSolidBrush(TC(disp.panel_color)) : NULL;
    fonts_create();
    apply_fonts();
    editor_fonts_changed();   /* las demás ventanas usan las mismas fuentes (recreadas) */
    tables_fonts_changed();
    memory_fonts_changed();
    convert_fonts_changed();
    matrix_fonts_changed();
    nutrition_fonts_changed();
    micro_fonts_changed();
    energy_fonts_changed();
    rate_fonts_changed();
    currency_fonts_changed();
    pomodoro_fonts_changed();
    graphs_fonts_changed();
    dates_fonts_changed();
    constants_fonts_changed();
    periodic_fonts_changed();
    particles_fonts_changed();
    detail_fonts_changed();
    options_fonts_changed();
    ascii_fonts_changed();
    shortcuts_fonts_changed();
    if (result_text[0] && !result_error) {
        char keep[1100];
        snprintf(keep, sizeof keep, "%s", result_text);
        set_result_value(keep, result_local && mode_localizes());
    }
    layout(g.main);
    InvalidateRect(h_history, NULL, TRUE);
    if (g.logic == LOGIC_RPN) rpn_refresh();
}

/* cambia el tema: colores, menús y todas las ventanas abiertas */
void app_set_theme(ThemeId id)
{
    theme_set(id);
    rebuild_menu();
    HWND wins[] = { g.main, g.editor, g.tables, g.memory, g.convert, g.nutrition, g.options, g.constants, g.periodic, g.particles, g.detail, g.energy, g.rate, g.currency, g.ascii, g.shortcuts, g.micro, g.pomodoro, g.graphs, g.dates };   /* el panel de matrices va con g.main */
    for (size_t i = 0; i < sizeof wins / sizeof wins[0]; i++) theme_apply(wins[i]);
    matrix_theme();
    help_apply();
    periodic_theme();
    particles_theme();
    detail_theme();
    graphs_theme();
}

/* respuesta a un comando del menú, de una tecla o de la lista del historial */
static void on_command(HWND hwnd, int id, int code)
{
    if (id >= IDM_BASEN0 + 2 && id <= IDM_BASEN0 + 36) {
        basen = id - IDM_BASEN0;
        set_mode(MODE_BASEN);
        SetFocus(h_input);
        return;
    }
    if (id >= IDM_FRACDEN0 && id < IDM_FRACDEN0 + N_FRAC_DEN) {
        frac_den = FRAC_DENS[id - IDM_FRACDEN0];
        apply_mode();
        update_status();
        show_ans();
        return;
    }
    if (id == IDM_FRAC_IMPROPER) {
        frac_mixed = !frac_mixed;
        apply_mode();
        update_status();
        show_ans();
        return;
    }
    if (id >= IDM_MODEX0 + MODE_ANGLE && id < IDM_MODEX0 + MODE_COUNT) {
        set_mode((ModeId)(id - IDM_MODEX0));
        SetFocus(h_input);
        return;
    }
    if (id >= IDC_KEY0 && id < IDC_KEY0 + nkeys) {
        if (code == BN_CLICKED) key_pressed(id - IDC_KEY0);
        return;
    }
    if (id == IDC_HISTORY && code == LBN_DBLCLK) {   /* doble clic: copia la línea a la entrada */
        int sel = (int)SendMessageW(h_history, LB_GETCURSEL, 0, 0);
        if (sel < 0) return;
        int len = (int)SendMessageW(h_history, LB_GETTEXTLEN, (WPARAM)sel, 0);
        wchar_t *t = malloc((size_t)(len + 1) * sizeof *t);
        if (!t) return;
        SendMessageW(h_history, LB_GETTEXT, (WPARAM)sel, (LPARAM)t);
        if ((HistKind)SendMessageW(h_history, LB_GETITEMDATA, (WPARAM)sel, 0) != H_ERROR) app_insert(t);
        free(t);
        return;
    }
    if (id >= IDM_LOGIC0 && id < IDM_LOGIC0 + LOGIC_COUNT) {
        app_set_logic(id - IDM_LOGIC0);
        SetFocus(h_input);
        return;
    }
    if (id == IDM_LOGIC_RPN_TOGGLE) {   /* vuelve a la lógica que había antes de RPN */
        app_set_logic(g.logic == LOGIC_RPN ? logic_before_rpn : LOGIC_RPN);
        SetFocus(h_input);
        return;
    }
    if (id >= IDM_RPN0 + RPN_DUP && id <= IDM_RPN0 + RPN_LASTX) {
        if (g.logic == LOGIC_RPN) rpn_run_cmd((RpnCmd)(id - IDM_RPN0));
        SetFocus(h_input);
        return;
    }
    if (id == IDC_STACK && code == LBN_DBLCLK) {   /* doble clic en la pila: copia el valor a la entrada */
        int sel = (int)SendMessageW(h_stack, LB_GETCURSEL, 0, 0);
        int len = sel >= 0 ? (int)SendMessageW(h_stack, LB_GETTEXTLEN, (WPARAM)sel, 0) : 0;
        if (len <= 0) return;
        wchar_t *t = malloc((size_t)(len + 1) * sizeof *t);
        if (!t) return;
        SendMessageW(h_stack, LB_GETTEXT, (WPARAM)sel, (LPARAM)t);
        app_insert(t);
        free(t);
        return;
    }
    if (id >= IDM_DIG_4 && id <= IDM_DIG_15) {
        int d;
        NumFormat f = calc_get_format(g.calc, &d);
        calc_set_format(g.calc, f, DIGIT_CHOICES[id - IDM_DIG_4]);
        update_status();
        return;
    }
    switch (id) {
    case IDM_EDITOR:      editor_show(); break;
    case IDM_RUNFILE:     run_file(); break;
    case IDM_SAVESESSION: save_session(0); break;
    case IDM_EXIT:        SendMessageW(hwnd, WM_CLOSE, 0, 0); break;
    case IDM_DEG:  calc_set_angle(g.calc, ANG_DEG);  update_status(); break;
    case IDM_RAD:  calc_set_angle(g.calc, ANG_RAD);  update_status(); break;
    case IDM_GRAD: calc_set_angle(g.calc, ANG_GRAD); update_status(); break;
    case IDM_MODE_DEC: case IDM_MODE_HEX: case IDM_MODE_BIN: case IDM_MODE_OCT:
        set_mode((ModeId)(id - IDM_MODE_DEC));
        break;
    case IDM_WORD8: case IDM_WORD16: case IDM_WORD32: case IDM_WORD64:
        word_bits = WORD_CHOICES[id - IDM_WORD8];
        apply_mode();
        update_status();
        show_ans();
        break;
    case IDM_SIGNED:
        word_signed = !word_signed;
        apply_mode();
        update_status();
        show_ans();
        break;
    case IDM_CONVERT: convert_show(); break;
    case IDM_MATRIX:   /* Ver > Matrices: pasa al modo Matrices y lleva el foco a la cuadrícula */
        if (mode != MODE_MAT) set_mode(MODE_MAT);
        matrix_focus();
        return;
    case IDM_OPTIONS: options_show(); break;
    case IDM_SHORTCUTS: shortcuts_show(); break;
    case IDM_ASCII: ascii_show(); break;
    case IDM_LANDSCAPE: app_set_landscape(!g.landscape); break;
    case IDM_SHIFT: app_set_shift(!shifted); break;
    case IDM_SAVEDATA: save_data_as(); break;
    case IDM_LOADDATA: load_data(); break;
    case IDM_WATCH0: case IDM_WATCH0 + 1: case IDM_WATCH0 + 2: case IDM_WATCH0 + 3: case IDM_WATCH0 + 4: case IDM_WATCH0 + 5:
        watch_command(WATCH_CMDS[id - IDM_WATCH0]);
        break;
    case IDM_NUTRITION: nutrition_show(); break;
    case IDM_CONSTANTS: constants_show(); break;
    case IDM_PERIODIC:  periodic_show(); break;
    case IDM_PARTICLES: particles_show(); break;
    case IDM_ENERGY:    energy_show(); break;
    case IDM_POMODORO:  pomodoro_show(); break;
    case IDM_GRAPHS:    graphs_show(); break;
    case IDM_DATES:     dates_show(); break;
    case IDM_RATE:      rate_show(); break;
    case IDM_CURRENCY:  currency_show(); break;
    case IDM_FMT_NORMAL: case IDM_FMT_FIX: case IDM_FMT_SCI: case IDM_FMT_ENG: {
        int d;
        calc_get_format(g.calc, &d);
        calc_set_format(g.calc, (NumFormat)(id - IDM_FMT_NORMAL), d);
        update_status();
        break;
    }
    case IDM_TABLES:    tables_show(); break;
    case IDM_MEMORY:    memory_show(); break;
    case IDM_CLEARHIST: SendMessageW(h_history, LB_RESETCONTENT, 0, 0); break;
    case IDM_TOPMOST:
        topmost = !topmost;
        SetWindowPos(hwnd, topmost ? HWND_TOPMOST : HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
        update_status();
        break;
    case IDM_OPENDATA: {
        wchar_t *d = u8_to_w(g.data_dir);
        if (d) { CreateDirectoryW(d, NULL); ShellExecuteW(hwnd, L"open", d, NULL, NULL, SW_SHOWNORMAL); free(d); }
        break;
    }
    case IDM_RESTOREDB: restore_database(hwnd); break;
    case IDM_BACKUPDB: {
        char path[1400], err[600] = "", msg[2200];
        int ok = calc_db_backup(g.calc, path, sizeof path, err, sizeof err);
        if (ok) snprintf(msg, sizeof msg, T("Copia de la base de datos guardada en:\n%s"), path);
        wchar_t *w = u8_to_w(ok ? msg : err);
        MessageBoxW(hwnd, w ? w : L"", TW("Hacer copia de la base de datos"), MB_OK | (ok ? MB_ICONINFORMATION : MB_ICONWARNING));
        free(w);
        if (g.tables) tables_refresh();
        break;
    }
    case IDM_HELP: show_help(); break;
    case IDM_ABOUT:     about_show(); break;
    }
    if (id >= IDM_EDITOR && id != IDM_OPTIONS && id != IDM_NUTRITION && id != IDM_CONSTANTS &&
        id != IDM_PERIODIC && id != IDM_PARTICLES && id != IDM_ENERGY && id != IDM_ASCII && id != IDM_SHORTCUTS && id != IDM_POMODORO &&
        id != IDM_GRAPHS && id != IDM_DATES && id != IDM_RATE && id != IDM_CURRENCY && id != IDM_ABOUT &&
        g.main) SetFocus(h_input);
}

/* ---------- procedimiento de ventana ---------- */

static LRESULT CALLBACK main_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_CURRENCY_DONE:
        currency_download_done((void *)lp);
        return 0;
    case WM_CREATE: {
        g.main = hwnd;
        h_history = CreateWindowExW(0, L"LISTBOX", NULL,
            WS_CHILD | WS_VISIBLE | WS_VSCROLL | LBS_NOINTEGRALHEIGHT | LBS_NOTIFY |
            LBS_OWNERDRAWFIXED | LBS_HASSTRINGS,
            0, 0, 0, 0, hwnd, (HMENU)(INT_PTR)IDC_HISTORY, g.inst, NULL);
        h_stack = CreateWindowExW(0, L"LISTBOX", NULL,
            WS_CHILD | WS_VSCROLL | LBS_NOINTEGRALHEIGHT | LBS_NOTIFY | LBS_OWNERDRAWFIXED | LBS_HASSTRINGS,
            0, 0, 0, 0, hwnd, (HMENU)(INT_PTR)IDC_STACK, g.inst, NULL);
        h_input = CreateWindowExW(0, L"EDIT", NULL, WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL,
            0, 0, 0, 0, hwnd, (HMENU)(INT_PTR)IDC_INPUT, g.inst, NULL);
        h_result = CreateWindowExW(0, L"STATIC", L"0",
            WS_CHILD | WS_VISIBLE | SS_RIGHT | SS_CENTERIMAGE | SS_ENDELLIPSIS | SS_NOPREFIX,
            0, 0, 0, 0, hwnd, (HMENU)(INT_PTR)IDC_RESULT, g.inst, NULL);
        create_keys();
        matrix_create(hwnd);
        SetWindowSubclass(h_input, input_proc, 1, 0);
        SendMessageW(h_input, EM_SETCUEBANNER, TRUE, (LPARAM)TW("Escriba una expresión y pulse Enter"));
        tr_tooltip(h_input, "Escriba aquí la expresión o el programa de una línea y pulse Enter. ↑ y ↓ recorren lo escrito antes.");
        tr_tooltip(h_history, "Historial: doble clic en una línea la vuelve a escribir en la entrada.");
        tr_tooltip(h_stack, "Pila RPN: x es el nivel de abajo. Doble clic copia un valor a la entrada.");
        apply_fonts();
        return 0;
    }
    case WM_SIZE:
        layout(hwnd);
        return 0;
    case WM_GETMINMAXINFO: {
        MINMAXINFO *mm = (MINMAXINFO *)lp;
        mm->ptMinTrackSize.x = S(g.landscape ? 620 : 340);
        mm->ptMinTrackSize.y = S(g.landscape ? 440 : 520);
        return 0;
    }
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(hwnd, &ps);
        paint_main(hwnd, dc);
        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_CTLCOLOREDIT:
    case WM_CTLCOLORSTATIC:
        if ((HWND)lp == h_input || (HWND)lp == h_result) {   /* sobre el panel de la pantalla */
            HDC dc = (HDC)wp;
            SetBkColor(dc, display_color());
            COLORREF fg = TC(g.th->text);
            if ((HWND)lp == h_result && result_error) fg = TC(g.th->error);
            else if ((HWND)lp == h_result && disp.result_color != DISP_COLOR_THEME) fg = TC(disp.result_color);
            SetTextColor(dc, fg);
            return (LRESULT)display_brush_get();
        }
        return theme_ctlcolor(msg, wp, lp);
    case WM_CTLCOLORLISTBOX:
        return (LRESULT)display_brush_get();
    case WM_MEASUREITEM: {
        MEASUREITEMSTRUCT *mi = (MEASUREITEMSTRUCT *)lp;
        if (mi->CtlType == ODT_MENU) { measure_menu_item(mi); return TRUE; }
        if (mi->CtlID == IDC_HISTORY) { mi->itemHeight = (UINT)S(24); return TRUE; }
        if (mi->CtlID == IDC_STACK) { mi->itemHeight = (UINT)S(26); return TRUE; }
        break;
    }
    case WM_DRAWITEM: {
        DRAWITEMSTRUCT *d = (DRAWITEMSTRUCT *)lp;
        if (d->CtlType == ODT_MENU) draw_menu_item(d);
        else if (d->CtlID == IDC_HISTORY) draw_history_item(d);
        else if (d->CtlID == IDC_STACK) draw_stack_item(d);
        else draw_key(d);
        return TRUE;
    }
    case WM_NCPAINT:
    case WM_NCACTIVATE: {
        LRESULT r = DefWindowProcW(hwnd, msg, wp, lp);
        theme_menubar_line(hwnd);
        return r;
    }
    case WM_MENUSELECT:   /* ayuda de la opción marcada en la barra de estado */
        menu_selected(LOWORD(wp), HIWORD(wp), (HMENU)lp);
        break;
    case WM_EXITMENULOOP:
        app_status_help(NULL);
        break;
    case WM_COMMAND:
        on_command(hwnd, LOWORD(wp), HIWORD(wp));
        return 0;
    case WM_TIMER:
        if (wp == TIMER_WATCH) watch_tick();
        else if (wp == TIMER_POMODORO) pomodoro_tick();
        return 0;
    case WM_ACTIVATE:
        if (LOWORD(wp) != WA_INACTIVE) SetFocus(h_input);
        return 0;
    case WM_SETTINGCHANGE:
        /* Windows pudo cambiar su propio tema: se vuelve a imponer el de la calculadora */
        if (lp && !wcscmp((const wchar_t *)lp, L"ImmersiveColorSet")) app_set_theme(g.theme);
        break;
    case WM_DPICHANGED: {
        g.dpi = HIWORD(wp);
        fonts_create();
        apply_fonts();
        editor_fonts_changed();
        tables_fonts_changed();
        memory_fonts_changed();
        convert_fonts_changed();
        matrix_fonts_changed();
        nutrition_fonts_changed();
        micro_fonts_changed();
        energy_fonts_changed();
        rate_fonts_changed();
        currency_fonts_changed();
        pomodoro_fonts_changed();
        constants_fonts_changed();
        periodic_fonts_changed();
        particles_fonts_changed();
        detail_fonts_changed();
        options_fonts_changed();
        ascii_fonts_changed();
        shortcuts_fonts_changed();
        RECT *r = (RECT *)lp;
        SetWindowPos(hwnd, NULL, r->left, r->top, r->right - r->left, r->bottom - r->top,
                     SWP_NOZORDER | SWP_NOACTIVATE);
        return 0;
    }
    case WM_CLOSE:
        if (pomodoro_active() &&
            MessageBoxW(hwnd, TW("Hay un Pomodoro en marcha. ¿Detenerlo y cerrar la calculadora?"), APP_NAME,
                        MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) != IDYES) return 0;
        if (!editor_confirm_close()) return 0;
        save_session(1);
        config_save();
        DestroyWindow(hwnd);
        return 0;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

/* ---------- punto de entrada ---------- */

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE prev, PWSTR cmd, int show)
{
    (void)prev; (void)cmd;
    g.inst = inst;

    INITCOMMONCONTROLSEX icc = { sizeof icc, ICC_STANDARD_CLASSES | ICC_BAR_CLASSES | ICC_UPDOWN_CLASS | ICC_LISTVIEW_CLASSES };
    InitCommonControlsEx(&icc);

    textos_registrar();   /* traducciones de la interfaz */
    g.calc = calc_new();
    if (!g.calc) return 1;
    calc_set_print(g.calc, on_print, NULL);
    find_data_dir();
    calc_set_data_dir(g.calc, g.data_dir);
    /* la primera vez: base a partir de la de fábrica y datos de la 1.1 (se avisa al abrir) */
    static char mig_report[8192];
    int migrated = calc_migrate(g.calc, mig_report, sizeof mig_report);

    Config cf;
    config_load(&cf);
    calc_set_language((CalcLang)cf.lang);
    theme_set((ThemeId)cf.theme);
    calc_set_angle(g.calc, (AngleMode)cf.angle);
    calc_set_format(g.calc, (NumFormat)cf.fmt, cf.digits);
    topmost = cf.top;
    mode = (ModeId)cf.mode;
    cur = &MODES[mode];
    basen = cf.basen;
    word_bits = cf.word;
    word_signed = cf.sign;
    frac_den = cf.fden;
    frac_mixed = cf.fmixed;
    g.mem_slot = cf.mem;
    _snwprintf(mem_label, 8, L"M%d", g.mem_slot);
    if (disp.panel_color != DISP_COLOR_THEME) display_brush = CreateSolidBrush(TC(disp.panel_color));
    apply_mode();

    char err[1500];
    int session_error = calc_load_session(g.calc, err, sizeof err) == CALC_ERROR;

    WNDCLASSEXW wc = { sizeof wc };
    wc.lpfnWndProc = main_proc;
    wc.hInstance = inst;
    wc.hCursor = LoadCursorW(NULL, (LPCWSTR)IDC_ARROW);
    wc.hbrBackground = theme_brush_back();
    wc.lpszClassName = L"AmazingCalcMain";
    wc.hIcon = LoadIconW(inst, MAKEINTRESOURCEW(1));
    if (!wc.hIcon) wc.hIcon = LoadIconW(NULL, (LPCWSTR)IDI_APPLICATION);
    wc.hIconSm = wc.hIcon;
    RegisterClassExW(&wc);

    /* se ajusta a la resolución real del monitor después de crear la ventana */
    g.dpi = GetDpiForSystem();
    fonts_create();

    int w = cf.w > 0 ? cf.w : S(430);
    int h = cf.h > 0 ? cf.h : S(680);
    HWND hwnd = CreateWindowExW(0, wc.lpszClassName, APP_NAME, WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
                                cf.x, cf.y, w, h, NULL, NULL, inst, NULL);
    if (!hwnd) return 1;
    UINT real = GetDpiForWindow(hwnd);
    if (real && real != g.dpi) {
        g.dpi = real;
        fonts_create();
        apply_fonts();
    }
    SetMenu(hwnd, build_menu());
    layout(hwnd);
    theme_apply(hwnd);
    if (topmost) SetWindowPos(hwnd, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
    update_status();
    ShowWindow(hwnd, show);
    UpdateWindow(hwnd);
    if (session_error) history_add_u8(err, H_ERROR);
    if (g.logic == LOGIC_RPN) rpn_refresh();
    if (migrated) {
        wchar_t *w = u8_to_w(mig_report);
        MessageBoxW(hwnd, w ? w : L"", migrated > 0 ? TW("Datos de la versión 1.1") : TW("Base de datos"),
                    MB_OK | (migrated > 0 ? MB_ICONINFORMATION : MB_ICONWARNING));
        free(w);
    }

    accel_rebuild();   /* atajos de teclado (los de fábrica o los de ventana.ini) */
    if (cur_due_today()) currency_update_start(1);   /* tasas de las monedas, una vez al día */

    /* bucle de mensajes: atajos de la ventana principal y Tab/Enter/Esc en las demás */
    MSG m;
    while (GetMessageW(&m, NULL, 0, 0) > 0) {
        if (haccel && g.main && GetAncestor(m.hwnd, GA_ROOT) == g.main && TranslateAcceleratorW(g.main, haccel, &m)) continue;
        if (g.tables && IsDialogMessageW(g.tables, &m)) continue;
        if (g.memory && IsDialogMessageW(g.memory, &m)) continue;
        if (g.convert && IsDialogMessageW(g.convert, &m)) continue;
        if (g.matrix && IsWindowVisible(g.matrix) && IsDialogMessageW(g.matrix, &m)) continue;
        if (g.nutrition && IsDialogMessageW(g.nutrition, &m)) continue;
        if (g.micro && IsDialogMessageW(g.micro, &m)) continue;
        if (g.pomodoro && IsDialogMessageW(g.pomodoro, &m)) continue;
        if (g.graphs && IsDialogMessageW(g.graphs, &m)) continue;
        if (g.dates && IsDialogMessageW(g.dates, &m)) continue;
        if (g.energy && IsDialogMessageW(g.energy, &m)) continue;
        if (g.rate && IsDialogMessageW(g.rate, &m)) continue;
        if (g.currency && IsDialogMessageW(g.currency, &m)) continue;
        if (g.constants && IsDialogMessageW(g.constants, &m)) continue;
        if (g.options && IsDialogMessageW(g.options, &m)) continue;
        if (g.ascii && IsDialogMessageW(g.ascii, &m)) continue;
        if (g.shortcuts && IsDialogMessageW(g.shortcuts, &m)) continue;
        TranslateMessage(&m);
        DispatchMessageW(&m);
    }
    if (haccel) DestroyAcceleratorTable(haccel);
    graphs_shutdown();
    calc_free(g.calc);
    return 0;
}
