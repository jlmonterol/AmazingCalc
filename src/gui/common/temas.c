/* temas.c — paletas de los temas (ver temas.h para el significado de cada color). */
#include "temas.h"

const Theme THEMES[THEME_COUNT] = {
    /* Claro: el aspecto de siempre, como las aplicaciones de Windows 11 */
    [THEME_LIGHT] = {
        .name = "Claro", .dark = 0,
        .back = 0xF3F3F3, .panel = 0xFFFFFF, .border = 0xD6D6D6,
        .text = 0x141414, .dim = 0x6E6E6E, .error = 0xC42B1C, .print = 0x1E643C,
        .accent = 0x005FB8, .on_accent = 0xFFFFFF, .select = 0xE5EFFA,
        .key_digit = 0xFFFFFF, .key_op = 0xDEE9F7, .key_func = 0xE9E9E9, .key_clear = 0xF6DEDC,
        .key_text = 0x1C1C1C, .key_border = 0xD0D0D0, .key_off_back = 0xF0F0F0, .key_off_text = 0xB9B9B9,
        .button = 0xFDFDFD, .button_hot = 0xE8EEF6,
    },
    /* Oscuro: grises neutros, texto claro y acento azul claro */
    [THEME_DARK] = {
        .name = "Oscuro", .dark = 1,
        .back = 0x202020, .panel = 0x2B2B2B, .border = 0x404040,
        .text = 0xF0F0F0, .dim = 0xA0A0A0, .error = 0xFF7B6B, .print = 0x7AD69A,
        .accent = 0x4CC2FF, .on_accent = 0x0F1F2A, .select = 0x3A4A5C,
        .key_digit = 0x3B3B3B, .key_op = 0x2F3B4C, .key_func = 0x323232, .key_clear = 0x4D2F2F,
        .key_text = 0xF0F0F0, .key_border = 0x484848, .key_off_back = 0x272727, .key_off_text = 0x5C5C5C,
        .button = 0x373737, .button_hot = 0x454545,
    },
    /* Ámbar: como las pantallas monocromas de fósforo ámbar, sobre fondo casi negro */
    [THEME_AMBER] = {
        .name = "Ámbar", .dark = 1,
        .back = 0x161004, .panel = 0x0C0802, .border = 0x4A3510,
        .text = 0xFFB000, .dim = 0xB07A10, .error = 0xFF6A3D, .print = 0xFFD36B,
        .accent = 0xFFB000, .on_accent = 0x161004, .select = 0x3A2A08,
        .key_digit = 0x2A1D06, .key_op = 0x3A2808, .key_func = 0x221805, .key_clear = 0x4A2308,
        .key_text = 0xFFB000, .key_border = 0x5A4012, .key_off_back = 0x140E03, .key_off_text = 0x5A4012,
        .button = 0x2A1D06, .button_hot = 0x3A2808,
    },
};
