/* atajos.h — atajos de teclado configurables (comunes a Windows y Linux).
 *
 * Cada orden de la calculadora (abrir una ventana, cambiar de modo, el cronómetro...) puede tener
 * un atajo: Ctrl, Alt y Mayús con una letra, un número o F1-F12. Los atajos se cambian en
 * Herramientas > Atajos de teclado y se guardan en ventana.ini (atajo.nombre=Ctrl+T); sólo se escriben los
 * que difieren de los de fábrica. Las interfaces traducen el atajo a sus códigos de tecla. */
#ifndef AMAZINGCALC_ATAJOS_H
#define AMAZINGCALC_ATAJOS_H

#include <stddef.h>
#include <stdio.h>

typedef enum {
    CMD_EDITOR, CMD_RUNFILE, CMD_SAVESESSION, CMD_SAVEDATA, CMD_LOADDATA, CMD_OPENDATA, CMD_QUIT,
    CMD_MODE_DEC, CMD_MODE_HEX, CMD_MODE_BIN, CMD_MODE_OCT, CMD_MODE_ANGLE, CMD_MODE_TIME,
    CMD_MODE_FTIN, CMD_MODE_ROMAN, CMD_MODE_IP, CMD_MODE_FRAC, CMD_MODE_STAT, CMD_MODE_FIN,
    CMD_MODE_CPLX, CMD_MODE_MAT, CMD_RPN_TOGGLE,
    CMD_MEMORY, CMD_MATRIX, CMD_CLEARHIST, CMD_TOPMOST, CMD_LANDSCAPE,     /* menú Ver */
    CMD_TABLES, CMD_CONVERT, CMD_CURRENCY, CMD_CONSTANTS, CMD_PERIODIC, CMD_PARTICLES, CMD_ASCII,   /* menú Herramientas */
    CMD_GRAPHS, CMD_DATES, CMD_NUTRITION, CMD_ENERGY, CMD_RATE, CMD_POMODORO, CMD_OPTIONS, CMD_SHORTCUTS,
    CMD_SHIFT, CMD_WATCH_START, CMD_WATCH_STOP, CMD_WATCH_LAP, CMD_WATCH_RESET, CMD_WATCH_COUNT,
    CMD_WATCH_NOW,
    CMD_HELP,
    CMD_COUNT
} CmdId;

/* modificadores */
#define SC_CTRL  1
#define SC_SHIFT 2
#define SC_ALT   4
/* teclas: 'A'-'Z', '0'-'9' o SC_F(1)..SC_F(12); 0 = sin atajo */
#define SC_F(n) (0x100 + (n))

typedef struct { int mods, key; } Shortcut;

typedef struct {
    const char *name;    /* clave en ventana.ini (atajo.<name>) */
    const char *group;   /* grupo en la ventana de atajos (español, para T()) */
    const char *label;   /* descripción (español, para T()) */
    Shortcut    def;     /* atajo de fábrica */
} CmdInfo;

extern const CmdInfo CMDS[CMD_COUNT];

Shortcut sc_get(CmdId c);
void     sc_set(CmdId c, Shortcut s);   /* quita el mismo atajo de otra orden (no puede haber dos) */
void     sc_reset_all(void);            /* atajos de fábrica */
int      sc_find(Shortcut s);           /* orden con ese atajo, o -1 */
int      sc_equal(Shortcut a, Shortcut b);

/* 1 si se puede usar como atajo: con Ctrl o Alt, o una tecla F (una letra sola o con Mayús
 * escribiría en la línea de entrada) */
int      sc_allowed(Shortcut s);

/* "Ctrl+Mayús+P" en el idioma de la interfaz ("Ctrl+Shift+P" en inglés); "" sin atajo */
void     sc_text(Shortcut s, char *out, size_t sz);
/* lee "Ctrl+Shift+P" (o con Mayús) */
int      sc_parse(const char *s, Shortcut *out);

/* configuración: sc_config_line reconoce "atajo.<name>=..." (1 si la línea era un atajo) y
 * sc_config_write agrega al texto buf los atajos cambiados */
int      sc_config_line(const char *line);
void     sc_config_write(char *buf, size_t sz);

/* el texto del menú sin el atajo escrito en la traducción ("&Tablas...\tCtrl+T" -> "&Tablas...")
 * más el atajo actual de cmd: "&Tablas...\tCtrl+T". tr: el texto ya traducido */
void     sc_menu_text(const char *tr, CmdId cmd, char *out, size_t sz);

#endif
