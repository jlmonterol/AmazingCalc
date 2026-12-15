/* temas.h — colores de los temas Claro, Oscuro y Ámbar (comunes a Windows y Linux).
 *
 * Cada interfaz toma de aquí los colores y los aplica a su manera: la de Windows pinta
 * con ellos sus controles; la de GTK genera una hoja de estilos CSS. Los colores se guardan
 * como 0xRRGGBB. */
#ifndef AMAZINGCALC_TEMAS_H
#define AMAZINGCALC_TEMAS_H

/* El número se guarda en la configuración: los temas nuevos van al final. */
typedef enum { THEME_LIGHT, THEME_DARK, THEME_AMBER, THEME_COUNT } ThemeId;

typedef struct {
    const char *name;        /* nombre en español (se traduce con calc_tr) */
    int      dark;           /* 1: fondo oscuro (menús, barras de desplazamiento y título oscuros) */
    unsigned back;           /* fondo de las ventanas */
    unsigned panel;          /* fondo de la pantalla, cuadros de texto y listas */
    unsigned border;         /* bordes y líneas separadoras */
    unsigned text;           /* texto normal */
    unsigned dim;            /* texto secundario: expresiones del historial, encabezados */
    unsigned error;          /* mensajes de error */
    unsigned print;          /* salida de print() */
    unsigned accent;         /* tecla =, botón principal, mensajes informativos */
    unsigned on_accent;      /* texto sobre el color de acento */
    unsigned select;         /* fondo de la fila elegida */
    unsigned key_digit;      /* fondo de las teclas de dígitos */
    unsigned key_op;         /* fondo de las teclas de operadores */
    unsigned key_func;       /* fondo de las teclas de funciones */
    unsigned key_clear;      /* fondo de AC y borrar */
    unsigned key_text;       /* texto de las teclas */
    unsigned key_border;     /* borde de las teclas */
    unsigned key_off_back;   /* tecla desactivada (dígito que no existe en la base): fondo */
    unsigned key_off_text;   /* tecla desactivada: texto */
    unsigned button;         /* fondo de los botones de las otras ventanas */
    unsigned button_hot;     /* botón con el ratón encima */
} Theme;

extern const Theme THEMES[THEME_COUNT];

#endif
