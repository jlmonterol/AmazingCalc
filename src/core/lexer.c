/* lexer.c — convierte el texto de entrada en tokens. */
#include "internal.h"

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char *const KEYWORDS[] = {
    "if", "then", "elif", "else", "end", "while", "do", "for", "to", "step",
    "func", "return", "break", "continue", "global", "and", "or", "not", NULL
};

/* 1 si name es una palabra reservada del lenguaje (if, while, func...) */
int is_keyword(const char *name)
{
    for (int i = 0; KEYWORDS[i]; i++)
        if (strcmp(KEYWORDS[i], name) == 0) return 1;
    return 0;
}

/* prepara el analizador léxico para leer src; base: base de los números sin prefijo; imag: 1 si "2i" es un número imaginario (modo Complejos) */
void lex_init(Lexer *L, const char *src, int base, int imag)
{
    memset(L, 0, sizeof *L);
    L->src = src;
    L->line = 1;
    L->base = base >= 2 && base <= 36 ? base : 10;
    L->imag = imag;
    lex_next(L);
}

/* libera el búfer de textos del analizador léxico */
void lex_done(Lexer *L)
{
    free(L->sbuf);
    L->sbuf = NULL;
}

/* marca el elemento actual como error y escribe el mensaje con línea y columna */
static void lex_error(Lexer *L, const char *msg)
{
    L->cur.k = T_ERROR;
    snprintf(L->err, sizeof L->err, TR("%s (línea %d, columna %d)"), msg, L->cur.line, L->cur.col);
}

/* valor de un dígito 0-9, a-z o A-Z (10-35); 99 si no es un dígito */
static int digit_value(int ch)
{
    if (ch >= '0' && ch <= '9') return ch - '0';
    if (ch >= 'a' && ch <= 'z') return ch - 'a' + 10;
    if (ch >= 'A' && ch <= 'Z') return ch - 'A' + 10;
    return 99;
}

/* Enteros con prefijo: 0x (16), 0b (2), 0o (8). */
static void lex_prefixed(Lexer *L, int base)
{
    const char *s = L->src;
    size_t p = L->pos + 2;
    cnum v = 0;
    int ndig = 0;
    while (s[p] == '_' || digit_value((unsigned char)s[p]) < base) {
        if (s[p] != '_') { v = v * base + digit_value((unsigned char)s[p]); ndig++; }
        p++;
    }
    if (ndig == 0 || isalnum((unsigned char)s[p])) {
        lex_error(L, TR("número mal escrito"));
        return;
    }
    L->pos = p;
    L->cur.k = T_NUM;
    L->cur.num = v;
}

/* número sin exponente en s+*p (12, 7.5, .5); avanza *p. Devuelve 0 si no hay dígitos. */
static int read_plain(const char *s, size_t *p, cnum *out)
{
    size_t q = *p, start = q;
    char buf[64];
    while (isdigit((unsigned char)s[q])) q++;
    if (s[q] == '.' && isdigit((unsigned char)s[q + 1])) { q++; while (isdigit((unsigned char)s[q])) q++; }
    if (q == start || q - start >= sizeof buf) return 0;
    memcpy(buf, s + start, q - start);
    buf[q - start] = '\0';
    *out = strtod(buf, NULL);
    *p = q;
    return 1;
}

/* avanza p sobre espacios y tabuladores; devuelve la nueva posición */
static size_t skip_spaces(const char *s, size_t p)
{
    while (s[p] == ' ' || s[p] == '\t') p++;
    return p;
}

/* marcas: ' o ′ (minutos, pies), " o ″ (segundos, pulgadas); devuelve los bytes de la marca o 0 */
static int mark_single(const char *s, size_t p)
{
    if (s[p] == '\'') return 1;
    if ((unsigned char)s[p] == 0xE2 && (unsigned char)s[p + 1] == 0x80 && (unsigned char)s[p + 2] == 0xB2) return 3;
    return 0;
}

/* longitud en bytes de una marca de segundos/pulgadas (" o ″) en s[p], o 0 */
static int mark_double(const char *s, size_t p)
{
    if (s[p] == '"') return 1;
    if ((unsigned char)s[p] == 0xE2 && (unsigned char)s[p + 1] == 0x80 && (unsigned char)s[p + 2] == 0xB3) return 3;
    return 0;
}

/* pulgadas a partir de s+p: 7"  7.5"  1/2"  7 1/2" (con espacios delante). Devuelve la nueva
 * posición, o 0 si no hay pulgadas. */
static size_t read_inches(const char *s, size_t p, cnum *out)
{
    size_t q = skip_spaces(s, p);
    cnum a, b, d;
    int m;
    if (!read_plain(s, &q, &a)) return 0;
    if ((m = mark_double(s, q))) { *out = a; return q + (size_t)m; }
    if (s[q] == '/') {                                  /* 1/2" */
        q++;
        if (!read_plain(s, &q, &b) || b == 0 || !(m = mark_double(s, q))) return 0;
        *out = a / b;
        return q + (size_t)m;
    }
    size_t r = skip_spaces(s, q);                       /* 7 1/2" */
    if (r == q || !read_plain(s, &r, &b) || s[r] != '/') return 0;
    r++;
    if (!read_plain(s, &r, &d) || d == 0 || !(m = mark_double(s, r))) return 0;
    *out = a + b / d;
    return r + (size_t)m;
}

/* Dirección IPv4 escrita tal cual: 192.168.1.10 -> entero de 32 bits */
static int lex_ip(Lexer *L)
{
    const char *s = L->src;
    size_t p = L->pos;
    cnum v = 0;
    for (int i = 0; i < 4; i++) {
        if (i > 0) { if (s[p] != '.') return 0; p++; }
        if (!isdigit((unsigned char)s[p])) return 0;
        int part = 0, nd = 0;
        while (isdigit((unsigned char)s[p])) { part = part * 10 + (s[p] - '0'); p++; if (++nd > 3) return 0; }
        if (part > 255) return 0;
        v = v * 256 + part;
    }
    if (isalnum((unsigned char)s[p]) || s[p] == '.' || s[p] == '_') return 0;
    L->cur.k = T_NUM;
    L->cur.num = v;
    L->pos = p;
    return 1;
}

/* Después de un número decimal pueden venir unidades sexagesimales o de longitud:
 *   12°30'15"   ángulo (grados; el parser lo pasa a la unidad de ángulo actual)
 *   1:30  1:30:15.5   tiempo en horas
 *   5'  5' 7"  5' 7 1/2"   pies y pulgadas, en pulgadas
 *   7"  7 1/2"   pulgadas
 * Un número seguido de ' o " no tiene otro significado, así que no hay ambigüedad. */
static void lex_suffix(Lexer *L, size_t p, cnum v)
{
    const char *s = L->src;
    int m;
    cnum x, y;
    if (L->imag && s[p] == 'i' && !isalnum((unsigned char)s[p + 1]) && s[p + 1] != '_') {   /* 3i */
        L->cur.imag = 1;
        L->cur.num = v;
        L->pos = p + 1;
        return;
    }
    if ((unsigned char)s[p] == 0xC2 && (unsigned char)s[p + 1] == 0xB0) {      /* ° */
        p += 2;
        L->cur.deg = 1;
        size_t q = skip_spaces(s, p);
        if (read_plain(s, &q, &x) && (m = mark_single(s, q))) {
            v += x / 60;
            p = q + (size_t)m;
            q = skip_spaces(s, p);
            if (read_plain(s, &q, &y) && (m = mark_double(s, q))) { v += y / 3600; p = q + (size_t)m; }
        } else {
            q = skip_spaces(s, p);
            if (read_plain(s, &q, &y) && (m = mark_double(s, q))) { v += y / 3600; p = q + (size_t)m; }
        }
    } else if (s[p] == ':' && isdigit((unsigned char)s[p + 1])) {             /* h:m[:s] */
        size_t q = p + 1;
        read_plain(s, &q, &x);
        v += x / 60;
        p = q;
        if (s[p] == ':' && isdigit((unsigned char)s[p + 1])) {
            q = p + 1;
            read_plain(s, &q, &y);
            v += y / 3600;
            p = q;
        }
    } else if ((m = mark_single(s, p))) {                                      /* pies */
        p += (size_t)m;
        v *= 12;
        size_t q = read_inches(s, p, &x);
        if (q) { v += x; p = q; }
    } else if ((m = mark_double(s, p))) {                                      /* pulgadas */
        p += (size_t)m;
    } else {
        size_t q = read_inches(s, p, &x);                                      /* 7 1/2" */
        if (q && s[p] == ' ' && v == floor(v)) {
            /* sólo "entero espacio fracción": 7 1/2"; 7 2" sería un error de todos modos */
            size_t r = skip_spaces(s, p), t = r;
            cnum a;
            if (read_plain(s, &t, &a) && s[t] == '/') { v += x; p = q; }
        } else if (s[p] == ' ' && v == floor(v)) {
            /* número mixto: 1 1/2 (dos números seguidos no tienen otro significado) */
            size_t t = skip_spaces(s, p);
            cnum a, b;
            if (isdigit((unsigned char)s[t]) && read_plain(s, &t, &a) && a == floor(a) && s[t] == '/' &&
                isdigit((unsigned char)s[t + 1])) {
                t++;
                if (read_plain(s, &t, &b) && b == floor(b) && b > a && !isalnum((unsigned char)s[t]) &&
                    s[t] != '.' && s[t] != '^' && s[t] != '(' && s[t] != '_') {
                    v += a / b;
                    p = t;
                }
            }
        }
    }
    L->cur.num = v;
    L->pos = p;
}

/* lee un número decimal: con punto y exponente, en grados/horas (° ' ") o una dirección IP (192.168.0.1) */
static void lex_decimal(Lexer *L)
{
    const char *s = L->src;
    size_t start = L->pos, p = start;
    char buf[128];

    if (lex_ip(L)) return;
    while (isdigit((unsigned char)s[p])) p++;
    if (s[p] == '.') { p++; while (isdigit((unsigned char)s[p])) p++; }
    if (s[p] == 'e' || s[p] == 'E') {
        size_t q = p + 1;
        if (s[q] == '+' || s[q] == '-') q++;
        if (isdigit((unsigned char)s[q])) {   /* sin dígitos, la 'e' es la constante: 2e = 2*e */
            while (isdigit((unsigned char)s[q])) q++;
            p = q;
        }
    }
    size_t n = p - start;
    if (n >= sizeof buf) { lex_error(L, TR("número demasiado largo")); return; }
    memcpy(buf, s + start, n);
    buf[n] = '\0';
    L->cur.k = T_NUM;
    lex_suffix(L, p, strtod(buf, NULL));
}
/* Número escrito en la base de entrada de un modo entero (Hex, Bin, Oct, Base N): 1F, 777, 1010. */
static void lex_based(Lexer *L)
{
    const char *s = L->src;
    size_t p = L->pos;
    cnum v = 0;
    while (digit_value((unsigned char)s[p]) < L->base) {
        v = v * L->base + digit_value((unsigned char)s[p]);
        p++;
    }
    if (isdigit((unsigned char)s[p])) {
        char msg[64];
        snprintf(msg, sizeof msg, TR("el dígito %c no es válido en base %d"), s[p], L->base);
        lex_error(L, msg);
        return;
    }
    if (s[p] == '.') { lex_error(L, TR("en los modos enteros no hay números con decimales")); return; }
    L->cur.k = T_NUM;
    L->cur.num = v;
    L->pos = p;
}

/* En base mayor que 10, una palabra formada sólo por cifras y letras mayúsculas que son
 * dígitos válidos (FF, A1, DEAD) es un número, salvo que sea una llamada: F(x). */
static int ident_is_number(Lexer *L, const char *name, cnum *out)
{
    if (L->base <= 10) return 0;
    cnum v = 0;
    for (const char *p = name; *p; p++) {
        if (islower((unsigned char)*p) || digit_value((unsigned char)*p) >= L->base) return 0;
        v = v * L->base + digit_value((unsigned char)*p);
    }
    size_t q = L->pos;
    while (L->src[q] == ' ' || L->src[q] == '\t') q++;
    if (L->src[q] == '(') return 0;
    *out = v;
    return 1;
}

/* agrega un carácter al búfer del texto entre comillas que se está leyendo; 0 si falta memoria */
static int sbuf_put(Lexer *L, char ch)
{
    if (L->slen + 1 >= L->scap) {
        size_t cap = L->scap ? L->scap * 2 : 64;
        char *nb = realloc(L->sbuf, cap);
        if (!nb) return 0;
        L->sbuf = nb;
        L->scap = cap;
    }
    L->sbuf[L->slen++] = ch;
    L->sbuf[L->slen] = '\0';
    return 1;
}

/* "texto" con escapes \" \\ \n \t */
static void lex_string(Lexer *L)
{
    const char *s = L->src;
    size_t p = L->pos + 1;
    L->slen = 0;
    if (!sbuf_put(L, '\0')) { lex_error(L, TR("memoria insuficiente")); return; }
    L->slen = 0;
    for (;;) {
        char ch = s[p];
        if (ch == '\0' || ch == '\n') { lex_error(L, TR("texto sin cerrar: falta '\"'")); return; }
        if (ch == '"') { p++; break; }
        if (ch == '\\') {
            char e = s[p + 1];
            ch = e == 'n' ? '\n' : e == 't' ? '\t' : e == '"' ? '"' : e == '\\' ? '\\' : 0;
            if (!ch) { lex_error(L, TR("secuencia de escape desconocida")); return; }
            p += 2;
        } else {
            p++;
        }
        if (!sbuf_put(L, ch)) { lex_error(L, TR("memoria insuficiente")); return; }
    }
    L->pos = p;
    L->cur.k = T_STR;
}

/* lee el siguiente elemento (número, nombre, operador, texto, fin de línea...) y lo deja en L->cur */
void lex_next(Lexer *L)
{
    const char *s = L->src;
    Token *t = &L->cur;

    for (;;) {
        char ch = s[L->pos];
        if (ch == ' ' || ch == '\t' || ch == '\r') { L->pos++; continue; }
        if (ch == '#') { while (s[L->pos] && s[L->pos] != '\n') L->pos++; continue; }
        if (ch == '\\' && (s[L->pos + 1] == '\n' || (s[L->pos + 1] == '\r' && s[L->pos + 2] == '\n'))) {
            /* '\' al final de línea: la sentencia continúa en la siguiente */
            L->pos += s[L->pos + 1] == '\n' ? 2 : 3;
            L->line++;
            L->line_start = L->pos;
            continue;
        }
        if (ch == '\n' && L->depth > 0) {
            L->pos++;
            L->line++;
            L->line_start = L->pos;
            continue;
        }
        break;
    }

    t->pos = L->pos;
    t->line = L->line;
    t->col = (int)(L->pos - L->line_start) + 1;
    t->op = OP_NONE;
    t->deg = 0;
    t->imag = 0;
    t->text[0] = '\0';
    int c = (unsigned char)s[L->pos];

    if (c == '\0') { t->k = T_EOF; return; }
    if (c == '\n') {
        L->pos++;
        L->line++;
        L->line_start = L->pos;
        t->k = T_NEWLINE;
        return;
    }
    if (c == '"') { lex_string(L); return; }

    /* los prefijos valen mientras su letra no sea un dígito de la base (la b sí lo es en hexadecimal) */
    int b = L->base, c1 = (unsigned char)s[L->pos + 1];
    if (c == '0' && (c1 == 'x' || c1 == 'X') && b <= 33) { lex_prefixed(L, 16); return; }
    if (c == '0' && (c1 == 'b' || c1 == 'B') && b <= 11) { lex_prefixed(L, 2);  return; }
    if (c == '0' && (c1 == 'o' || c1 == 'O') && b <= 24) { lex_prefixed(L, 8);  return; }
    if (isdigit(c) || (c == '.' && isdigit(c1))) {
        if (b != 10) lex_based(L); else lex_decimal(L);
        return;
    }

    if (isalpha(c) || c == '_') {
        size_t n = 0;
        while (isalnum((unsigned char)s[L->pos]) || s[L->pos] == '_') {
            if (n + 1 >= CALC_NAME_MAX) { lex_error(L, TR("nombre demasiado largo")); return; }
            t->text[n++] = s[L->pos++];
        }
        t->text[n] = '\0';
        /* operadores escritos con palabras */
        if (!strcmp(t->text, "and")) { t->k = T_OP; t->op = OP_AND; return; }
        if (!strcmp(t->text, "or"))  { t->k = T_OP; t->op = OP_OR;  return; }
        if (!strcmp(t->text, "not")) { t->k = T_OP; t->op = OP_NOT; return; }
        if (ident_is_number(L, t->text, &t->num)) { t->k = T_NUM; return; }
        t->k = T_IDENT;
        return;
    }

    int c2 = (unsigned char)s[L->pos + 1];
    t->k = T_OP;
    L->pos++;
    switch (c) {
    case '(': t->k = T_LPAREN; L->depth++; return;
    case ')': t->k = T_RPAREN; if (L->depth > 0) L->depth--; return;
    case '[': t->k = T_LBRACK; L->depth++; return;
    case ']': t->k = T_RBRACK; if (L->depth > 0) L->depth--; return;
    case ',': t->k = T_COMMA;  return;
    case ';': t->k = T_SEMI;   return;
    case '+': t->op = OP_ADD;  return;
    case '-': t->op = OP_SUB;  return;
    case '/': t->op = OP_DIV;  return;
    case '%': t->op = OP_MOD;  return;
    case '^': t->op = OP_POW;  return;
    case '~': t->op = OP_BNOT; return;
    case '*':
        if (c2 == '*') { L->pos++; t->op = OP_POW; } else t->op = OP_MUL;
        return;
    case '&':
        if (c2 == '&') { L->pos++; t->op = OP_AND; } else t->op = OP_BAND;
        return;
    case '|':
        if (c2 == '|') { L->pos++; t->op = OP_OR; } else t->op = OP_BOR;
        return;
    case '=':
        if (c2 == '=') { L->pos++; t->op = OP_EQ; } else t->op = OP_ASSIGN;
        return;
    case '!':
        if (c2 == '=') { L->pos++; t->op = OP_NE; } else t->op = OP_NOT;
        return;
    case '<':
        if (c2 == '=') { L->pos++; t->op = OP_LE; }
        else if (c2 == '<') { L->pos++; t->op = OP_SHL; }
        else if (c2 == '>') { L->pos++; t->op = OP_NE; }
        else t->op = OP_LT;
        return;
    case '>':
        if (c2 == '=') { L->pos++; t->op = OP_GE; }
        else if (c2 == '>') { L->pos++; t->op = OP_SHR; }
        else t->op = OP_GT;
        return;
    default:
        L->pos--;
        lex_error(L, TR("carácter no reconocido"));
        L->pos++;
        return;
    }
}
