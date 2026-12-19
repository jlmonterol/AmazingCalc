/* atajos.c — atajos de teclado configurables (ver atajos.h). */
#include "atajos.h"
#include "calc.h"

#include <ctype.h>
#include <stdlib.h>
#include <string.h>

#define C SC_CTRL
#define S SC_SHIFT

const CmdInfo CMDS[CMD_COUNT] = {
    [CMD_EDITOR]      = { "editor",       "Archivo", "Editor de programas",             { C, 'E' } },
    [CMD_RUNFILE]     = { "ejecutar",     "Archivo", "Ejecutar archivo de programa",    { 0, 0 } },
    [CMD_SAVESESSION] = { "guardar",      "Archivo", "Guardar sesión ahora",            { C, 'S' } },
    [CMD_SAVEDATA]    = { "guardardatos", "Archivo", "Guardar datos como",              { C | S, 'S' } },
    [CMD_LOADDATA]    = { "cargardatos",  "Archivo", "Cargar datos",                    { C, 'O' } },
    [CMD_OPENDATA]    = { "carpeta",      "Archivo", "Abrir carpeta de datos",          { 0, 0 } },
    [CMD_QUIT]        = { "salir",        "Archivo", "Salir",                           { C, 'Q' } },
    [CMD_MODE_DEC]    = { "decimal",      "Modo", "Decimal",                            { C, '1' } },
    [CMD_MODE_HEX]    = { "hexadecimal",  "Modo", "Hexadecimal",                        { C, '2' } },
    [CMD_MODE_BIN]    = { "binario",      "Modo", "Binario",                            { C, '3' } },
    [CMD_MODE_OCT]    = { "octal",        "Modo", "Octal",                              { C, '4' } },
    [CMD_MODE_ANGLE]  = { "angulo",       "Modo", "Ángulo (° ′ ″)",                     { C, '5' } },
    [CMD_MODE_TIME]   = { "tiempo",       "Modo", "Tiempo (h:m:s)",                     { C, '6' } },
    [CMD_MODE_FTIN]   = { "pies",         "Modo", "Pies y pulgadas",                    { C, '7' } },
    [CMD_MODE_ROMAN]  = { "romanos",      "Modo", "Números romanos",                    { C, '8' } },
    [CMD_MODE_IP]     = { "ip",           "Modo", "Dirección IP",                       { C, '9' } },
    [CMD_MODE_FRAC]   = { "fracciones",   "Modo", "Fracciones",                         { C, '0' } },
    [CMD_MODE_STAT]   = { "estadistica",  "Modo", "Estadística",                        { C | S, 'E' } },
    [CMD_MODE_FIN]    = { "finanzas",     "Modo", "Finanzas",                           { C | S, 'I' } },
    [CMD_MODE_CPLX]   = { "complejos",    "Modo", "Complejos",                          { C | S, 'C' } },
    [CMD_MODE_MAT]    = { "matrices",     "Modo", "Matrices",                           { C | S, 'M' } },
    [CMD_RPN_TOGGLE]  = { "rpn",          "Modo", "Entrar o salir de la lógica RPN",    { C, 'R' } },
    [CMD_MEMORY]      = { "memoria",      "Ver", "Memoria y funciones",                 { C, 'M' } },
    [CMD_MATRIX]      = { "cuadricula",   "Ver", "Cuadrícula de matrices",              { C, 'K' } },
    [CMD_CLEARHIST]   = { "limpiar",      "Ver", "Limpiar historial",                   { C, 'L' } },
    [CMD_TOPMOST]     = { "encima",       "Ver", "Siempre visible",                     { 0, 0 } },
    [CMD_LANDSCAPE]   = { "horizontal",   "Ver", "Teclado horizontal",                  { C | S, 'H' } },
    [CMD_TABLES]      = { "tablas",       "Herramientas", "Tablas",                     { C, 'T' } },
    [CMD_CONVERT]     = { "unidades",     "Herramientas", "Conversión de unidades",     { C, 'U' } },
    [CMD_CURRENCY]    = { "monedas",      "Herramientas", "Conversión de monedas",      { C | S, 'O' } },
    [CMD_CONSTANTS]   = { "constantes",   "Herramientas", "Constantes físicas",         { C, 'F' } },
    [CMD_PERIODIC]    = { "periodica",    "Herramientas", "Tabla periódica",            { C, 'P' } },
    [CMD_PARTICLES]   = { "particulas",   "Herramientas", "Partículas elementales",     { C | S, 'P' } },
    [CMD_ASCII]       = { "ascii",        "Herramientas", "Tabla ASCII",                { C | S, 'A' } },
    [CMD_GRAPHS]      = { "graficas",     "Herramientas", "Gráficas de funciones",      { C | S, 'G' } },
    [CMD_DATES]       = { "fechas",       "Herramientas", "Calculadora de fechas",      { C | S, 'D' } },
    [CMD_NUTRITION]   = { "nutricion",    "Herramientas", "Calculadora nutricional",    { C, 'N' } },
    [CMD_ENERGY]      = { "calorias",     "Herramientas", "Calorías y proteína",        { C, 'G' } },
    [CMD_RATE]        = { "tasa",         "Herramientas", "Tasa de interés y porcentajes", { C | S, 'T' } },
    [CMD_POMODORO]    = { "pomodoro",     "Herramientas", "Pomodoro",                   { C, 'D' } },
    [CMD_OPTIONS]     = { "opciones",     "Herramientas", "Opciones",                   { 0, 0 } },
    [CMD_SHORTCUTS]   = { "atajos",       "Herramientas", "Atajos de teclado",          { C | S, 'K' } },
    [CMD_SHIFT]       = { "shift",        "Teclado", "Tecla Shift (segunda función)",   { 0, SC_F(2) } },
    [CMD_WATCH_START] = { "inicio",       "Cronómetro (modo Tiempo)", "Inicio",         { 0, SC_F(5) } },
    [CMD_WATCH_STOP]  = { "parar",        "Cronómetro (modo Tiempo)", "Parar",          { 0, SC_F(6) } },
    [CMD_WATCH_LAP]   = { "vuelta",       "Cronómetro (modo Tiempo)", "Vuelta",         { 0, SC_F(7) } },
    [CMD_WATCH_RESET] = { "cero",         "Cronómetro (modo Tiempo)", "Poner a cero",   { 0, SC_F(8) } },
    [CMD_WATCH_COUNT] = { "cuenta",       "Cronómetro (modo Tiempo)", "Cuenta regresiva", { 0, SC_F(9) } },
    [CMD_WATCH_NOW]   = { "ahora",        "Cronómetro (modo Tiempo)", "Hora actual",    { 0, SC_F(4) } },
    [CMD_HELP]        = { "ayuda",        "Ayuda", "Referencia rápida",                 { 0, SC_F(1) } },
};

#undef C
#undef S

static Shortcut cur[CMD_COUNT];
static int inited;

static void ensure(void)
{
    if (inited) return;
    for (int i = 0; i < CMD_COUNT; i++) cur[i] = CMDS[i].def;
    inited = 1;
}

int sc_equal(Shortcut a, Shortcut b) { return a.key == b.key && (a.key == 0 || a.mods == b.mods); }

Shortcut sc_get(CmdId c)
{
    ensure();
    Shortcut none = { 0, 0 };
    return c >= 0 && c < CMD_COUNT ? cur[c] : none;
}

void sc_set(CmdId c, Shortcut s)
{
    ensure();
    if (c < 0 || c >= CMD_COUNT) return;
    if (s.key)
        for (int i = 0; i < CMD_COUNT; i++)
            if (i != (int)c && sc_equal(cur[i], s)) cur[i].key = cur[i].mods = 0;
    cur[c] = s;
}

void sc_reset_all(void)
{
    inited = 0;
    ensure();
}

int sc_find(Shortcut s)
{
    ensure();
    if (!s.key) return -1;
    for (int i = 0; i < CMD_COUNT; i++)
        if (sc_equal(cur[i], s)) return i;
    return -1;
}

int sc_allowed(Shortcut s)
{
    if (s.key >= SC_F(1) && s.key <= SC_F(12)) return 1;
    if (!((s.key >= 'A' && s.key <= 'Z') || (s.key >= '0' && s.key <= '9'))) return 0;
    return (s.mods & (SC_CTRL | SC_ALT)) != 0;
}

/* sc_text con los nombres de las teclas en español (es) o en inglés */
static void text_in(Shortcut s, int es, char *out, size_t sz)
{
    if (!sz) return;
    out[0] = 0;
    if (!s.key) return;
    char key[16];
    if (s.key >= SC_F(1) && s.key <= SC_F(12)) snprintf(key, sizeof key, "F%d", s.key - 0x100);
    else snprintf(key, sizeof key, "%c", (char)s.key);
    snprintf(out, sz, "%s%s%s%s", s.mods & SC_CTRL ? "Ctrl+" : "", s.mods & SC_ALT ? "Alt+" : "",
             s.mods & SC_SHIFT ? (es ? "Mayús+" : "Shift+") : "", key);
}

void sc_text(Shortcut s, char *out, size_t sz)
{
    text_in(s, calc_get_language() != CALC_LANG_EN, out, sz);
}

int sc_parse(const char *s, Shortcut *out)
{
    Shortcut r = { 0, 0 };
    char buf[64];
    snprintf(buf, sizeof buf, "%s", s);
    char *p = buf;
    while (*p) {
        char *plus = strchr(p, '+');
        if (plus && plus[1]) *plus = 0; else plus = NULL;   /* "Ctrl++" no existe: una tecla sola al final */
        if (!strcmp(p, "Ctrl")) r.mods |= SC_CTRL;
        else if (!strcmp(p, "Alt")) r.mods |= SC_ALT;
        else if (!strcmp(p, "Shift") || !strcmp(p, "Mayús")) r.mods |= SC_SHIFT;
        else if ((p[0] == 'F' || p[0] == 'f') && p[1] >= '1' && p[1] <= '9') {
            int n = (int)strtol(p + 1, NULL, 10);
            if (n < 1 || n > 12) return 0;
            r.key = SC_F(n);
        } else if (p[0] && !p[1] && isalnum((unsigned char)p[0])) {
            r.key = toupper((unsigned char)p[0]);
        } else {
            return 0;
        }
        if (!plus) break;
        p = plus + 1;
    }
    *out = r;
    return 1;
}

int sc_config_line(const char *line)
{
    if (strncmp(line, "atajo.", 6) != 0) return 0;
    const char *eq = strchr(line, '=');
    if (!eq) return 1;
    char name[32];
    snprintf(name, sizeof name, "%.*s", (int)(eq - line - 6), line + 6);
    for (int i = 0; i < CMD_COUNT; i++) {
        if (strcmp(CMDS[i].name, name) != 0) continue;
        Shortcut s;
        if (!eq[1]) { Shortcut none = { 0, 0 }; sc_set((CmdId)i, none); }
        else if (sc_parse(eq + 1, &s) && sc_allowed(s)) sc_set((CmdId)i, s);
        break;
    }
    return 1;
}

void sc_config_write(char *buf, size_t sz)
{
    ensure();
    for (int i = 0; i < CMD_COUNT; i++) {
        if (sc_equal(cur[i], CMDS[i].def) && cur[i].mods == CMDS[i].def.mods) continue;
        char t[40];
        text_in(cur[i], 0, t, sizeof t);   /* siempre en inglés: se lee igual en los dos idiomas */
        size_t n = strlen(buf);
        if (n < sz) snprintf(buf + n, sz - n, "atajo.%s=%s\n", CMDS[i].name, t);
    }
}

void sc_menu_text(const char *tr, CmdId cmd, char *out, size_t sz)
{
    const char *tab = strchr(tr, '\t');
    size_t n = tab ? (size_t)(tab - tr) : strlen(tr);
    char sc[40];
    sc_text(sc_get(cmd), sc, sizeof sc);
    if (sc[0]) snprintf(out, sz, "%.*s\t%s", (int)n, tr, sc);
    else snprintf(out, sz, "%.*s", (int)n, tr);
}
