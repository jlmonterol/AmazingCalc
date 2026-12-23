/* ayuda.c — textos de ayuda de las teclas y de los menús (ver ayuda.h), en español e inglés.
 *
 * Cada tecla se reconoce por su clase (KeyKind), su texto y, si hace falta, su rótulo y el modo:
 * gana la primera entrada que coincide, así que las particulares van antes que las generales.
 * Las pruebas (tests/test_comunes.c) comprueban que todas las teclas de todos los modos, también
 * con Shift y en RPN, tengan su ayuda en los dos idiomas; herramientas/revisar_textos.ps1, que
 * todas las opciones de los menús tengan su descripción. */
#include "ayuda.h"
#include "calc.h"
#include "textos.h"

#include <stdio.h>
#include <string.h>

int help_mode = HELP_BOTH;

int help_tips_on(void)   { return help_mode == HELP_BOTH || help_mode == HELP_TIPS; }
int help_status_on(void) { return help_mode == HELP_BOTH || help_mode == HELP_STATUS; }

const char *help_mode_name(HelpMode m)
{
    static const char *const names[] = { "Globos y barra de estado", "Sólo barra de estado", "Sólo globos", "Desactivada" };
    return m >= 0 && m < HELP_COUNT ? names[m] : names[0];
}

static int english(void) { return calc_get_language() == CALC_LANG_EN; }

/* ---------- teclas ---------- */

#define M(x)  (1u << (x))
#define ALL   0u
#define INTM  (M(MODE_HEX) | M(MODE_BIN) | M(MODE_OCT) | M(MODE_BASEN))

enum { ANY = 0, RPN_ONLY = 1, NO_RPN = 2 };

typedef struct {
    int         kind;     /* KeyKind */
    int         rpn;      /* ANY, RPN_ONLY o NO_RPN */
    unsigned    modes;    /* modos en que vale (ALL = todos) */
    const char *label;    /* NULL = cualquier rótulo */
    const char *text;     /* NULL = cualquier texto */
    const char *t_es, *t_en;   /* título */
    const char *d_es, *d_en;   /* qué hace */
    const char *s_es, *s_en;   /* sintaxis o ejemplo (puede faltar) */
} KeyHelp;

static const KeyHelp KEYS[] = {
    /* ---- RPN: las teclas que cambian de papel ---- */
    { K_EVAL, RPN_ONLY, ALL, NULL, NULL, "Enter", "Enter",
      "Pone en la pila (x) el número escrito; con la entrada vacía, duplica x.",
      "Puts the typed number on the stack (x); with an empty entry, duplicates x.",
      "3 Enter 2 + → 5", "3 Enter 2 + → 5" },
    { K_CLEAR, RPN_ONLY, ALL, NULL, NULL, "CLx — borrar x", "CLx — clear x",
      "Borra lo escrito; si no hay nada escrito, pone x a 0.",
      "Clears the entry; if nothing is typed, sets x to 0.", NULL, NULL },
    { K_BACK, RPN_ONLY, ALL, NULL, NULL, "Borrar / quitar x", "Backspace / drop x",
      "Borra el último carácter escrito; con la entrada vacía, quita x de la pila.",
      "Deletes the last typed character; with an empty entry, drops x from the stack.", NULL, NULL },
    { K_NEG, RPN_ONLY, ALL, NULL, NULL, "Cambiar de signo", "Change sign",
      "Cambia el signo de lo escrito o, con la entrada vacía, el de x.",
      "Changes the sign of the entry or, with an empty entry, of x.", NULL, NULL },
    { K_MEM, RPN_ONLY, ALL, NULL, "in", "STO — guardar x", "STO — store x",
      "Guarda x en la memoria elegida (M0 a M9).", "Stores x in the chosen memory (M0 to M9).", NULL, NULL },
    { K_MEM, RPN_ONLY, ALL, NULL, "rcl", "RCL — recuperar memoria", "RCL — recall memory",
      "Pone en la pila el valor de la memoria elegida.", "Puts the value of the chosen memory on the stack.", NULL, NULL },
    { K_MEM, RPN_ONLY, ALL, NULL, "plus", "M+ — sumar x a la memoria", "M+ — add x to memory",
      "Suma x a la memoria elegida.", "Adds x to the chosen memory.", NULL, NULL },
    { K_MEM, RPN_ONLY, ALL, NULL, "minus", "M− — restar x de la memoria", "M− — subtract x from memory",
      "Resta x de la memoria elegida.", "Subtracts x from the chosen memory.", NULL, NULL },
    { K_FUNC, RPN_ONLY, ALL, NULL, "(", "x↔y — intercambiar", "x↔y — swap",
      "Intercambia los dos niveles más bajos de la pila (x e y).", "Swaps the two lowest stack levels (x and y).", NULL, NULL },
    { K_FUNC, RPN_ONLY, ALL, NULL, ")", "R↓ — rotar hacia abajo", "R↓ — roll down",
      "Rota la pila hacia abajo: x pasa al nivel más alto.", "Rolls the stack down: x moves to the top level.", NULL, NULL },
    { K_FUNC, RPN_ONLY, ALL, NULL, ", ", "R↑ — rotar hacia arriba", "R↑ — roll up",
      "Rota la pila hacia arriba: el nivel más alto pasa a x.", "Rolls the stack up: the top level moves to x.", NULL, NULL },
    { K_FUNC, RPN_ONLY, ALL, NULL, "ans", "LASTx — último x", "LASTx — last x",
      "Vuelve a poner en la pila el x que usó la última operación.", "Puts back on the stack the x used by the last operation.", NULL, NULL },

    /* ---- teclas comunes ---- */
    { K_EVAL, NO_RPN, ALL, NULL, NULL, "Calcular", "Calculate",
      "Calcula lo escrito y deja el resultado en ans. También con Enter.",
      "Calculates the entry and leaves the result in ans. Also with Enter.", NULL, NULL },
    { K_CLEAR, NO_RPN, ALL, NULL, NULL, "Borrar todo", "All clear",
      "Borra la entrada y pone la pantalla a 0. Esc hace lo mismo.",
      "Clears the entry and sets the display to 0. Esc does the same.", NULL, NULL },
    { K_BACK, NO_RPN, ALL, NULL, NULL, "Borrar", "Backspace",
      "Borra el carácter anterior al cursor (o lo seleccionado).",
      "Deletes the character before the cursor (or the selection).", NULL, NULL },
    { K_NEG, NO_RPN, ALL, NULL, NULL, "Cambiar de signo", "Change sign",
      "Cambia el signo de lo escrito: x pasa a -(x) y al revés.",
      "Changes the sign of the entry: x becomes -(x) and back.", NULL, NULL },
    { K_SHIFT, ANY, ALL, NULL, NULL, "Shift — segunda función", "Shift — second function",
      "Las teclas muestran su segunda función (el rótulo pequeño) hasta que se usa una. Otra vez Shift la quita.",
      "Keys show their second function (the small label) until one is used. Shift again turns it off.", NULL, NULL },
    { K_CONV, ANY, ALL, NULL, NULL, "Conversión de unidades", "Unit conversion",
      "Abre la conversión de unidades (Ctrl+U) con el número de la entrada o el último resultado.",
      "Opens the unit conversion (Ctrl+U) with the number in the entry or the last result.", NULL, NULL },
    { K_ASCII, ANY, ALL, NULL, NULL, "Tabla ASCII", "ASCII table",
      "Abre la tabla ASCII: los códigos 0-127 en la base del modo. Doble clic escribe el código.",
      "Opens the ASCII table: codes 0-127 in the mode's base. Double-click types the code.", NULL, NULL },
    { K_MATRIX, ANY, ALL, NULL, NULL, "Cuadrícula de matrices", "Matrix grid",
      "Lleva el cursor a la cuadrícula para escribir los valores de la matriz (Ctrl+K).",
      "Moves the cursor to the grid to type the matrix values (Ctrl+K).", NULL, NULL },

    /* memorias */
    { K_MEM, NO_RPN, ALL, NULL, "in", "Min — guardar en memoria", "Min — memory in",
      "Guarda en la memoria elegida lo escrito (o el último resultado).",
      "Stores the entry (or the last result) in the chosen memory.", "mem0 = 25", "mem0 = 25" },
    { K_MEM, ANY, ALL, NULL, "clr", "MC — borrar memoria", "MC — memory clear",
      "Borra la memoria elegida.", "Clears the chosen memory.", NULL, NULL },
    { K_MEM, NO_RPN, ALL, NULL, "rcl", "MR — recuperar memoria", "MR — memory recall",
      "Escribe el valor de la memoria elegida en la entrada.", "Types the value of the chosen memory into the entry.", NULL, NULL },
    { K_MEM, NO_RPN, ALL, NULL, "plus", "M+ — sumar a la memoria", "M+ — memory add",
      "Suma a la memoria elegida lo escrito (o el último resultado).",
      "Adds the entry (or the last result) to the chosen memory.", "mem0 = mem0 + (entrada)", "mem0 = mem0 + (entry)" },
    { K_MEM, NO_RPN, ALL, NULL, "minus", "M− — restar de la memoria", "M− — memory subtract",
      "Resta de la memoria elegida lo escrito (o el último resultado).",
      "Subtracts the entry (or the last result) from the chosen memory.", "mem0 = mem0 - (entrada)", "mem0 = mem0 - (entry)" },
    { K_MEM, ANY, ALL, NULL, "sel", "Elegir memoria", "Choose memory",
      "Elige cuál de las 10 memorias (M0 a M9) usan Min, MR y M+. Son las variables mem0 a mem9 y se guardan con la sesión.",
      "Chooses which of the 10 memories (M0 to M9) Min, MR and M+ use. They are the variables mem0 to mem9 and are saved with the session.", NULL, NULL },
    { K_CNV, ANY, ALL, NULL, "fwd", "cnv> — repetir conversión", "cnv> — repeat conversion",
      "Repite con lo escrito (o el último resultado) la última conversión de unidades insertada.",
      "Repeats the last inserted unit conversion with the entry (or the last result).",
      "convertir(10, \"km\", \"mi\")", "convert(10, \"km\", \"mi\")" },
    { K_CNV, ANY, ALL, NULL, "back", "<cnv — conversión inversa", "<cnv — reverse conversion",
      "Hace la última conversión de unidades al revés.", "Does the last unit conversion the other way round.",
      "convertir(10, \"mi\", \"km\")", "convert(10, \"mi\", \"km\")" },

    /* dígitos */
    { K_DIGIT, ANY, ALL, NULL, ".", "Punto decimal", "Decimal point",
      "Separa los decimales. La entrada siempre usa punto; la coma separa argumentos.",
      "Separates the decimals. The entry always uses a point; the comma separates arguments.", "3.14", "3.14" },
    { K_DIGIT, ANY, ALL, NULL, "A", "Dígito A (= 10)", "Digit A (= 10)",
      "Dígito de las bases mayores que 10.", "Digit of bases greater than 10.", "0xA = 10", "0xA = 10" },
    { K_DIGIT, ANY, ALL, NULL, "B", "Dígito B (= 11)", "Digit B (= 11)",
      "Dígito de las bases mayores que 11.", "Digit of bases greater than 11.", NULL, NULL },
    { K_DIGIT, ANY, ALL, NULL, "C", "Dígito C (= 12)", "Digit C (= 12)",
      "Dígito de las bases mayores que 12.", "Digit of bases greater than 12.", NULL, NULL },
    { K_DIGIT, ANY, ALL, NULL, "D", "Dígito D (= 13)", "Digit D (= 13)",
      "Dígito de las bases mayores que 13.", "Digit of bases greater than 13.", NULL, NULL },
    { K_DIGIT, ANY, ALL, NULL, "E", "Dígito E (= 14)", "Digit E (= 14)",
      "Dígito de las bases mayores que 14.", "Digit of bases greater than 14.", NULL, NULL },
    { K_DIGIT, ANY, ALL, NULL, "F", "Dígito F (= 15)", "Digit F (= 15)",
      "Dígito hexadecimal (y de las bases mayores que 15).", "Hexadecimal digit (and of bases greater than 15).", "0xFF = 255", "0xFF = 255" },
    { K_DIGIT, ANY, ALL, NULL, NULL, "Dígito", "Digit",
      "Escribe el dígito. Se desactiva si no existe en la base del modo.",
      "Types the digit. It is disabled if it does not exist in the mode's base.", NULL, NULL },

    /* operaciones básicas */
    { K_OP, ANY, INTM, NULL, "/", "División entera", "Integer division",
      "Divide y descarta los decimales. Con la entrada vacía sigue desde el último resultado.",
      "Divides and drops the decimals. With an empty entry it continues from the last result.", "17 / 5 = 3", "17 / 5 = 3" },
    { K_OP, ANY, ALL, NULL, "/", "Dividir", "Divide",
      "Divide. Con la entrada vacía sigue desde el último resultado.",
      "Divides. With an empty entry it continues from the last result.", "7 / 2 = 3.5", "7 / 2 = 3.5" },
    { K_OP, ANY, ALL, NULL, "*", "Multiplicar", "Multiply",
      "Multiplica. Con la entrada vacía sigue desde el último resultado.",
      "Multiplies. With an empty entry it continues from the last result.", "6 * 7 = 42", "6 * 7 = 42" },
    { K_OP, ANY, ALL, NULL, "+", "Sumar", "Add",
      "Suma. Con la entrada vacía sigue desde el último resultado.",
      "Adds. With an empty entry it continues from the last result.", "250 + 12% = 280", "250 + 12% = 280" },
    { K_INS, ANY, ALL, NULL, "-", "Restar", "Subtract",
      "Resta, o escribe el signo menos de un número negativo.",
      "Subtracts, or types the minus sign of a negative number.", "125 - 5% = 118.75", "125 - 5% = 118.75" },
    { K_OP, ANY, ALL, "mod", "%", "Módulo", "Modulo",
      "Resto de la división.", "Remainder of the division.", "7 mod 3 → 7 % 3 = 1", "7 mod 3 → 7 % 3 = 1" },
    { K_OP, ANY, ALL, "%", "%", "Porcentaje", "Percent",
      "Como en las calculadoras de bolsillo: a + x% suma el x % de a, a - x% lo resta y con × o ÷ vale x/100.",
      "As on pocket calculators: a + x% adds x % of a, a - x% subtracts it and with × or ÷ it is x/100.",
      "250 + 12% = 280   ·   250 * 17.5% = 43.75", "250 + 12% = 280   ·   250 * 17.5% = 43.75" },
    { K_FUNC, ANY, ALL, NULL, "(", "Abrir paréntesis", "Open parenthesis",
      "Agrupa una parte de la expresión. Los que falten se cierran al calcular.",
      "Groups part of the expression. Missing ones are closed when calculating.", "2 * (3 + 4) = 14", "2 * (3 + 4) = 14" },
    { K_FUNC, ANY, ALL, NULL, ")", "Cerrar paréntesis", "Close parenthesis",
      "Cierra el paréntesis o la función abierta.", "Closes the open parenthesis or function.", NULL, NULL },
    { K_FUNC, ANY, ALL, NULL, ", ", "Coma (separa argumentos)", "Comma (separates arguments)",
      "Separa los argumentos de una función.", "Separates the arguments of a function.", "max(1.5, 2) = 2", "max(1.5, 2) = 2" },
    { K_FUNC, ANY, ALL, NULL, "ans", "Último resultado", "Last answer",
      "Escribe ans, el último resultado calculado.", "Types ans, the last calculated result.", "ans * 2", "ans * 2" },

    /* funciones científicas */
    { K_FUNC, ANY, ALL, NULL, "sin(", "Seno", "Sine",
      "Seno del ángulo, en la unidad elegida (DEG, RAD o GRAD).", "Sine of the angle, in the chosen unit (DEG, RAD or GRAD).",
      "sin(30) = 0.5 (en grados)", "sin(30) = 0.5 (in degrees)" },
    { K_FUNC, ANY, ALL, NULL, "cos(", "Coseno", "Cosine",
      "Coseno del ángulo, en la unidad elegida.", "Cosine of the angle, in the chosen unit.", "cos(60) = 0.5 (en grados)", "cos(60) = 0.5 (in degrees)" },
    { K_FUNC, ANY, ALL, NULL, "tan(", "Tangente", "Tangent",
      "Tangente del ángulo, en la unidad elegida.", "Tangent of the angle, in the chosen unit.", "tan(45) = 1 (en grados)", "tan(45) = 1 (in degrees)" },
    { K_FUNC, ANY, ALL, NULL, "asin(", "Arco seno", "Arc sine",
      "Ángulo cuyo seno es x, en la unidad elegida.", "Angle whose sine is x, in the chosen unit.", "asin(0.5) = 30 (en grados)", "asin(0.5) = 30 (in degrees)" },
    { K_FUNC, ANY, ALL, NULL, "acos(", "Arco coseno", "Arc cosine",
      "Ángulo cuyo coseno es x, en la unidad elegida.", "Angle whose cosine is x, in the chosen unit.", "acos(0.5) = 60 (en grados)", "acos(0.5) = 60 (in degrees)" },
    { K_FUNC, ANY, ALL, NULL, "atan(", "Arco tangente", "Arc tangent",
      "Ángulo cuya tangente es x, en la unidad elegida.", "Angle whose tangent is x, in the chosen unit.", "atan(1) = 45 (en grados)", "atan(1) = 45 (in degrees)" },
    { K_FUNC, ANY, ALL, NULL, "sinh(", "Seno hiperbólico", "Hyperbolic sine",
      "Seno hiperbólico: (eˣ − e⁻ˣ)/2.", "Hyperbolic sine: (eˣ − e⁻ˣ)/2.", "sinh(1) = 1.1752", "sinh(1) = 1.1752" },
    { K_FUNC, ANY, ALL, NULL, "cosh(", "Coseno hiperbólico", "Hyperbolic cosine",
      "Coseno hiperbólico: (eˣ + e⁻ˣ)/2.", "Hyperbolic cosine: (eˣ + e⁻ˣ)/2.", "cosh(0) = 1", "cosh(0) = 1" },
    { K_FUNC, ANY, ALL, NULL, "tanh(", "Tangente hiperbólica", "Hyperbolic tangent",
      "Tangente hiperbólica: sinh(x)/cosh(x).", "Hyperbolic tangent: sinh(x)/cosh(x).", "tanh(1) = 0.761594", "tanh(1) = 0.761594" },
    { K_FUNC, ANY, ALL, NULL, "asinh(", "Arco seno hiperbólico", "Inverse hyperbolic sine",
      "Inversa del seno hiperbólico.", "Inverse of the hyperbolic sine.", "asinh(1) = 0.881374", "asinh(1) = 0.881374" },
    { K_FUNC, ANY, ALL, NULL, "acosh(", "Arco coseno hiperbólico", "Inverse hyperbolic cosine",
      "Inversa del coseno hiperbólico (x ≥ 1).", "Inverse of the hyperbolic cosine (x ≥ 1).", "acosh(2) = 1.31696", "acosh(2) = 1.31696" },
    { K_FUNC, ANY, ALL, NULL, "atanh(", "Arco tangente hiperbólica", "Inverse hyperbolic tangent",
      "Inversa de la tangente hiperbólica (−1 < x < 1).", "Inverse of the hyperbolic tangent (−1 < x < 1).", "atanh(0.5) = 0.549306", "atanh(0.5) = 0.549306" },
    { K_FUNC, ANY, ALL, NULL, "ln(", "Logaritmo natural", "Natural logarithm",
      "Logaritmo en base e.", "Logarithm to base e.", "ln(e) = 1", "ln(e) = 1" },
    { K_FUNC, ANY, ALL, "logₓy", "log(", "Logaritmo en otra base", "Logarithm to any base",
      "Logaritmo de x en la base que se indica después de la coma.", "Logarithm of x to the base given after the comma.",
      "log(x, base): log(8, 2) = 3", "log(x, base): log(8, 2) = 3" },
    { K_FUNC, ANY, ALL, NULL, "log(", "Logaritmo decimal", "Common logarithm",
      "Logaritmo en base 10. Con un segundo argumento, en esa base.", "Logarithm to base 10. With a second argument, to that base.",
      "log(1000) = 3   ·   log(8, 2) = 3", "log(1000) = 3   ·   log(8, 2) = 3" },
    { K_FUNC, ANY, ALL, NULL, "log2(", "Logaritmo en base 2", "Base-2 logarithm",
      "Logaritmo en base 2.", "Logarithm to base 2.", "log2(1024) = 10", "log2(1024) = 10" },
    { K_FUNC, ANY, ALL, NULL, "sqrt(", "Raíz cuadrada", "Square root",
      "Raíz cuadrada. En el modo Complejos también de los negativos.", "Square root. In Complex mode also of negative numbers.",
      "sqrt(2) = 1.41421   ·   sqrt(-4) = 2i", "sqrt(2) = 1.41421   ·   sqrt(-4) = 2i" },
    { K_FUNC, ANY, ALL, NULL, "cbrt(", "Raíz cúbica", "Cube root",
      "Raíz cúbica (también de los negativos).", "Cube root (also of negative numbers).", "cbrt(27) = 3", "cbrt(27) = 3" },
    { K_FUNC, ANY, ALL, NULL, "root(", "Raíz n-ésima", "n-th root",
      "Raíz de índice n.", "Root of index n.", "root(x, n): root(32, 5) = 2", "root(x, n): root(32, 5) = 2" },
    { K_FUNC, ANY, ALL, NULL, "exp(", "Exponencial", "Exponential",
      "e elevado a x.", "e raised to x.", "exp(1) = 2.71828", "exp(1) = 2.71828" },
    { K_FUNC, ANY, ALL, NULL, "10^", "Potencia de 10", "Power of 10",
      "10 elevado a lo que se escriba después.", "10 raised to what is typed next.", "10^3 = 1000", "10^3 = 1000" },
    { K_FUNC, ANY, ALL, NULL, "2^", "Potencia de 2", "Power of 2",
      "2 elevado a lo que se escriba después.", "2 raised to what is typed next.", "2^10 = 1024", "2^10 = 1024" },
    { K_OP, ANY, ALL, NULL, "^2", "Cuadrado", "Square",
      "Eleva al cuadrado lo escrito (o el último resultado).", "Squares the entry (or the last result).", "5^2 = 25", "5^2 = 25" },
    { K_OP, ANY, ALL, NULL, "^3", "Cubo", "Cube",
      "Eleva al cubo.", "Raises to the third power.", "2^3 = 8", "2^3 = 8" },
    { K_OP, ANY, ALL, NULL, "^", "Potencia", "Power",
      "Eleva a la potencia que se escriba después.", "Raises to the power typed next.", "2^0.5 = 1.41421", "2^0.5 = 1.41421" },
    { K_OP, ANY, ALL, NULL, "^-1", "Inverso", "Reciprocal",
      "1 dividido por el número; en Matrices, la matriz inversa.", "1 divided by the number; in Matrices, the inverse matrix.",
      "4^-1 = 0.25", "4^-1 = 0.25" },
    { K_FUNC, ANY, ALL, NULL, "1/(", "Inverso (1/x)", "Reciprocal (1/x)",
      "1 dividido por lo que se escriba después.", "1 divided by what is typed next.", "1/(4) = 0.25", "1/(4) = 0.25" },
    { K_OP, ANY, ALL, NULL, "!", "Factorial", "Factorial",
      "Producto 1 × 2 × … × n.", "Product 1 × 2 × … × n.", "5! = 120", "5! = 120" },
    { K_FUNC, ANY, ALL, NULL, "nCr(", "Combinaciones", "Combinations",
      "Formas de elegir r de n sin importar el orden.", "Ways to choose r out of n regardless of order.",
      "nCr(n, r): nCr(5, 2) = 10", "nCr(n, r): nCr(5, 2) = 10" },
    { K_FUNC, ANY, ALL, NULL, "nPr(", "Permutaciones", "Permutations",
      "Formas de ordenar r de n.", "Ways to arrange r out of n.", "nPr(n, r): nPr(5, 2) = 20", "nPr(n, r): nPr(5, 2) = 20" },
    { K_FUNC, ANY, ALL, NULL, "pi", "π", "π",
      "El número pi, 3.14159265…", "The number pi, 3.14159265…", "2 * pi", "2 * pi" },
    { K_FUNC, ANY, ALL, NULL, "e", "e", "e",
      "La base de los logaritmos naturales, 2.71828…", "The base of natural logarithms, 2.71828…", "e^2 = 7.38906", "e^2 = 7.38906" },
    { K_FUNC, ANY, ALL, NULL, "rand()", "Número aleatorio", "Random number",
      "Número al azar entre 0 y 1. rand(a, b) da un entero entre a y b.", "Random number between 0 and 1. rand(a, b) gives an integer between a and b.",
      "rand(1, 6)", "rand(1, 6)" },
    { K_FUNC, ANY, ALL, "|z|", "abs(", "Módulo de un complejo", "Modulus of a complex number",
      "Distancia al origen: |3+4i| = 5.", "Distance to the origin: |3+4i| = 5.", "abs(3+4i) = 5", "abs(3+4i) = 5" },
    { K_FUNC, ANY, ALL, NULL, "abs(", "Valor absoluto", "Absolute value",
      "El número sin signo.", "The number without its sign.", "abs(-2.5) = 2.5", "abs(-2.5) = 2.5" },
    { K_FUNC, ANY, ALL, NULL, "round(", "Redondear", "Round",
      "Redondea al entero más cercano o a los decimales indicados.", "Rounds to the nearest integer or to the given decimals.",
      "round(x [, decimales]): round(2.345, 2) = 2.35", "round(x [, decimals]): round(2.345, 2) = 2.35" },

    /* enteros y bits */
    { K_OP, ANY, ALL, NULL, "&", "Y bit a bit (AND)", "Bitwise AND",
      "1 sólo donde los dos números tienen 1. Sirve para aplicar máscaras.", "1 only where both numbers have 1. Useful for masks.",
      "0b1100 & 0b1010 = 0b1000", "0b1100 & 0b1010 = 0b1000" },
    { K_OP, ANY, ALL, NULL, "|", "O bit a bit (OR)", "Bitwise OR",
      "1 donde alguno de los dos números tiene 1.", "1 where either number has 1.", "0b1100 | 0b1010 = 0b1110", "0b1100 | 0b1010 = 0b1110" },
    { K_FUNC, ANY, ALL, NULL, "xor(", "O exclusivo (XOR)", "Exclusive OR (XOR)",
      "1 donde los bits son distintos.", "1 where the bits differ.", "xor(a, b): xor(0b1100, 0b1010) = 0b110", "xor(a, b): xor(0b1100, 0b1010) = 0b110" },
    { K_FUNC, ANY, ALL, NULL, "~", "Negación bit a bit (NOT)", "Bitwise NOT",
      "Cambia cada bit (complemento a uno), según el tamaño de palabra.", "Flips every bit (ones' complement), according to the word size.",
      "~0 = FF (8 bits sin signo)", "~0 = FF (8 bits, unsigned)" },
    { K_OP, ANY, ALL, NULL, "<<", "Desplazar a la izquierda", "Shift left",
      "Mueve los bits n lugares a la izquierda (multiplica por 2ⁿ).", "Moves the bits n places left (multiplies by 2ⁿ).", "1 << 4 = 16", "1 << 4 = 16" },
    { K_OP, ANY, ALL, NULL, ">>", "Desplazar a la derecha", "Shift right",
      "Mueve los bits n lugares a la derecha (divide por 2ⁿ).", "Moves the bits n places right (divides by 2ⁿ).", "256 >> 4 = 16", "256 >> 4 = 16" },
    { K_OP, ANY, ALL, NULL, "<<1", "Desplazar un bit a la izquierda", "Shift left one bit",
      "Mueve los bits un lugar a la izquierda (×2).", "Moves the bits one place left (×2).", "5 <<1 = 10", "5 <<1 = 10" },
    { K_OP, ANY, ALL, NULL, ">>1", "Desplazar un bit a la derecha", "Shift right one bit",
      "Mueve los bits un lugar a la derecha (÷2).", "Moves the bits one place right (÷2).", "10 >>1 = 5", "10 >>1 = 5" },

    /* Ángulo */
    { K_INS, ANY, ALL, NULL, "°", "Grados", "Degrees",
      "Marca los grados de un ángulo sexagesimal.", "Marks the degrees of a sexagesimal angle.", "12°30'15\"", "12°30'15\"" },
    { K_INS, ANY, M(MODE_ANGLE), NULL, "'", "Minutos de arco", "Arc minutes",
      "Marca los minutos de un ángulo (1° = 60′).", "Marks the minutes of an angle (1° = 60′).", "12°30'", "12°30'" },
    { K_INS, ANY, M(MODE_ANGLE), NULL, "\"", "Segundos de arco", "Arc seconds",
      "Marca los segundos de un ángulo (1′ = 60″).", "Marks the seconds of an angle (1′ = 60″).", "12°30'15\"", "12°30'15\"" },

    /* Tiempo */
    { K_INS, ANY, ALL, NULL, ":", "Separador de horas", "Time separator",
      "Escribe un tiempo en horas, minutos y segundos.", "Types a time in hours, minutes and seconds.", "1:30 = 1.5 horas", "1:30 = 1.5 hours" },
    { K_FUNC, ANY, ALL, NULL, "hms(", "Horas, minutos y segundos", "Hours, minutes and seconds",
      "Arma un tiempo a partir de sus partes.", "Builds a time from its parts.", "hms(h, m, s): hms(1, 30, 0) = 1.5 (1:30:00)", "hms(h, m, s): hms(1, 30, 0) = 1.5 (1:30:00)" },
    { K_WATCH, ANY, ALL, NULL, "start", "Iniciar cronómetro", "Start stopwatch",
      "Pone en marcha el cronómetro (o sigue la cuenta regresiva). También F5 o → con la entrada vacía.",
      "Starts the stopwatch (or resumes the countdown). Also F5 or → with an empty entry.", NULL, NULL },
    { K_WATCH, ANY, ALL, NULL, "stop", "Parar cronómetro", "Stop stopwatch",
      "Detiene el cronómetro; el tiempo queda en ans (en horas). También F6 o ←.",
      "Stops the stopwatch; the time is left in ans (in hours). Also F6 or ←.", NULL, NULL },
    { K_WATCH, ANY, ALL, NULL, "lap", "Vuelta", "Lap",
      "Congela la pantalla con el tiempo de la vuelta y el cronómetro sigue contando. También F7 o ↑.",
      "Freezes the display with the lap time while the stopwatch keeps running. Also F7 or ↑.", NULL, NULL },
    { K_WATCH, ANY, ALL, NULL, "reset", "Poner a cero", "Reset",
      "Pone el cronómetro a cero. También F8 o ↓.", "Resets the stopwatch to zero. Also F8 or ↓.", NULL, NULL },
    { K_WATCH, ANY, ALL, NULL, "count", "Cuenta regresiva", "Countdown",
      "Cuenta hacia atrás desde lo escrito (o desde el tiempo mostrado) y avisa con un sonido al llegar a cero. También F9.",
      "Counts down from the entry (or from the time shown) and beeps at zero. Also F9.", "0:05:00 cuenta", "0:05:00 count" },
    { K_WATCH, ANY, ALL, NULL, "now", "Hora actual", "Current time",
      "Muestra la hora actual; luego inicio la convierte en reloj. También F4.",
      "Shows the current time; then start turns it into a clock. Also F4.", NULL, NULL },

    /* Pies y pulgadas */
    { K_INS, ANY, ALL, NULL, "'", "Pies", "Feet",
      "Marca los pies; el resultado se da en pulgadas (1′ = 12″).", "Marks the feet; the result is in inches (1′ = 12″).",
      "5' 7\" = 67", "5' 7\" = 67" },
    { K_INS, ANY, ALL, NULL, "\"", "Pulgadas", "Inches",
      "Marca las pulgadas.", "Marks the inches.", "5' 7 1/2\" = 67.5", "5' 7 1/2\" = 67.5" },
    { K_INS, ANY, M(MODE_FTIN), NULL, "/", "Fracción de pulgada", "Fraction of an inch",
      "Escribe una fracción de pulgada.", "Types a fraction of an inch.", "7 1/2\"   ·   3/8\"", "7 1/2\"   ·   3/8\"" },

    /* Romanos */
    { K_INS, ANY, ALL, "I", "I", "Uno (I)", "One (I)", "Cifra romana I = 1.", "Roman numeral I = 1.", "IV = 4", "IV = 4" },
    { K_INS, ANY, ALL, "V", "V", "Cinco (V)", "Five (V)", "Cifra romana V = 5.", "Roman numeral V = 5.", "VII = 7", "VII = 7" },
    { K_INS, ANY, ALL, "X", "X", "Diez (X)", "Ten (X)", "Cifra romana X = 10.", "Roman numeral X = 10.", "XL = 40", "XL = 40" },
    { K_INS, ANY, ALL, "L", "L", "Cincuenta (L)", "Fifty (L)", "Cifra romana L = 50.", "Roman numeral L = 50.", "LX = 60", "LX = 60" },
    { K_INS, ANY, ALL, "C", "C", "Cien (C)", "One hundred (C)", "Cifra romana C = 100.", "Roman numeral C = 100.", "XC = 90", "XC = 90" },
    { K_INS, ANY, ALL, "D", "D", "Quinientos (D)", "Five hundred (D)", "Cifra romana D = 500.", "Roman numeral D = 500.", "CD = 400", "CD = 400" },
    { K_INS, ANY, ALL, "M", "M", "Mil (M)", "One thousand (M)", "Cifra romana M = 1000.", "Roman numeral M = 1000.", "MCMXCIV = 1994", "MCMXCIV = 1994" },

    /* Dirección IP */
    { K_FUNC, ANY, ALL, NULL, "ip(", "Dirección IP", "IP address",
      "Arma una dirección IPv4 a partir de sus cuatro números (también se puede escribir 192.168.1.10).",
      "Builds an IPv4 address from its four numbers (it can also be typed as 192.168.1.10).",
      "ip(a, b, c, d): ip(192, 168, 1, 10)", "ip(a, b, c, d): ip(192, 168, 1, 10)" },
    { K_INS, ANY, ALL, NULL, "255", "255", "255",
      "Escribe 255, el valor de un octeto lleno.", "Types 255, the value of a full octet.", "192.168.1.255", "192.168.1.255" },
    { K_FUNC, ANY, ALL, "/24", NULL, "Máscara /24", "/24 mask",
      "Máscara de red 255.255.255.0. Con AND da la red de una dirección.", "Network mask 255.255.255.0. With AND it gives the network of an address.",
      "192.168.1.10 & /24 = 192.168.1.0", "192.168.1.10 & /24 = 192.168.1.0" },
    { K_FUNC, ANY, ALL, "/16", NULL, "Máscara /16", "/16 mask",
      "Máscara de red 255.255.0.0.", "Network mask 255.255.0.0.", "10.20.30.40 & /16 = 10.20.0.0", "10.20.30.40 & /16 = 10.20.0.0" },
    { K_FUNC, ANY, ALL, "/8", NULL, "Máscara /8", "/8 mask",
      "Máscara de red 255.0.0.0.", "Network mask 255.0.0.0.", "10.20.30.40 & /8 = 10.0.0.0", "10.20.30.40 & /8 = 10.0.0.0" },

    /* Fracciones */
    { K_INS, ANY, ALL, NULL, " ", "Número mixto", "Mixed number",
      "Espacio entre el entero y la fracción.", "Space between the whole number and the fraction.", "1 1/2 + 2/3 = 2 1/6", "1 1/2 + 2/3 = 2 1/6" },
    { K_INS, ANY, ALL, NULL, "/", "Fracción", "Fraction",
      "Raya de fracción.", "Fraction bar.", "3/4 + 1/8 = 7/8", "3/4 + 1/8 = 7/8" },

    /* Estadística y flujos de caja */
    { K_RUN, ANY, M(MODE_FIN), NULL, "dat(%s)", "Dat — agregar flujo de caja", "Dat — add cash flow",
      "Agrega lo escrito (o el último resultado) a la lista de flujos; luego VPN, TIR o recup sin flujos los usan. El primero suele ser la inversión, negativa.",
      "Adds the entry (or the last result) to the list of flows; then NPV, IRR or payb without flows use them. The first is usually the investment, negative.",
      "-1000 Dat, 300 Dat, 400 Dat, 500 Dat, TIR", "-1000 Dat, 300 Dat, 400 Dat, 500 Dat, IRR" },
    { K_RUN, ANY, ALL, NULL, "dat(%s)", "Dat — agregar dato", "Dat — add data",
      "Agrega lo escrito (o el último resultado) al registro de datos. Varios a la vez separados por comas.",
      "Adds the entry (or the last result) to the data register. Several at once separated by commas.",
      "dat(2, 4, 4, 5)", "dat(2, 4, 4, 5)" },
    { K_RUN, ANY, ALL, NULL, "clrdat()", "CD — borrar datos", "CD — clear data",
      "Vacía el registro de datos (o de flujos de caja).", "Empties the data (or cash flow) register.", NULL, NULL },
    { K_RUN, ANY, ALL, NULL, "count()", "n — cantidad de datos", "n — number of data",
      "Cuántos datos hay en el registro.", "How many data are in the register.", NULL, NULL },
    { K_RUN, ANY, ALL, NULL, "sum()", "Σx — suma", "Σx — sum",
      "Suma de los datos.", "Sum of the data.", "sum(1, 2, 3) = 6", "sum(1, 2, 3) = 6" },
    { K_RUN, ANY, ALL, NULL, "sumsq()", "Σx² — suma de cuadrados", "Σx² — sum of squares",
      "Suma de los cuadrados de los datos.", "Sum of the squares of the data.", "sumsq(1, 2, 3) = 14", "sumsq(1, 2, 3) = 14" },
    { K_RUN, ANY, ALL, NULL, "avg()", "x̄ — media", "x̄ — mean",
      "Media aritmética de los datos.", "Arithmetic mean of the data.", "avg(1, 2, 3) = 2", "avg(1, 2, 3) = 2" },
    { K_RUN, ANY, ALL, NULL, "stdevp()", "σn — desviación poblacional", "σn — population std. deviation",
      "Desviación estándar con n (todos los datos de la población).", "Standard deviation with n (the whole population).", "stdevp(2, 4, 4, 4, 5, 5, 7, 9) = 2", "stdevp(2, 4, 4, 4, 5, 5, 7, 9) = 2" },
    { K_RUN, ANY, ALL, NULL, "stdev()", "σn−1 — desviación muestral", "σn−1 — sample std. deviation",
      "Desviación estándar con n − 1 (los datos son una muestra).", "Standard deviation with n − 1 (the data are a sample).", "stdev(1, 2, 3, 4) = 1.29099", "stdev(1, 2, 3, 4) = 1.29099" },
    { K_RUN, ANY, ALL, NULL, "median()", "Mediana", "Median",
      "Valor central de los datos ordenados.", "Middle value of the sorted data.", "median(3, 1, 2) = 2", "median(3, 1, 2) = 2" },
    { K_RUN, ANY, ALL, NULL, "min()", "Mínimo", "Minimum",
      "El menor de los datos.", "The smallest of the data.", "min(3, 1, 2) = 1", "min(3, 1, 2) = 1" },
    { K_RUN, ANY, ALL, NULL, "max()", "Máximo", "Maximum",
      "El mayor de los datos.", "The largest of the data.", "max(3, 1, 2) = 3", "max(3, 1, 2) = 3" },
    { K_RUN, ANY, ALL, NULL, "geomean()", "x̄g — media geométrica", "x̄g — geometric mean",
      "Raíz n-ésima del producto de los datos (positivos).", "n-th root of the product of the (positive) data.", "geomean(2, 8) = 4", "geomean(2, 8) = 4" },

    /* Finanzas: cuadro Tasa y porcentajes */
    { K_RATE, ANY, ALL, NULL, NULL, "Tasa… — tasa de interés y porcentajes", "Rate… — interest rate and percentages",
      "Abre el cuadro Tasa: tasa nominal, efectiva o por período, vencida o anticipada, capitalización, pagos por año, pagos al inicio o al final, impuesto, margen y descuento. Son los valores por omisión de los cálculos financieros.",
      "Opens the Rate box: nominal, effective or periodic rate, in arrears or in advance, compounding, payments per year, payments at the beginning or the end, tax, markup and discount. They are the default values of the financial calculations.",
      "12 % nominal mes vencido → tasa_periodo() = 0.01", "12 % nominal, monthly in arrears → period_rate() = 0.01" },
    { K_FUNC, ANY, ALL, NULL, "tasa_periodo()", "Tasa por período de pago", "Rate per payment period",
      "Tasa efectiva por período de pago del cuadro Tasa, en tanto por uno: la que usan pmt, pv, fv, nper y npv.",
      "Effective rate per payment period from the Rate box, as a fraction: the one used by pmt, pv, fv, nper and npv.",
      "tasa_periodo() = 0.01 (12 % nominal mes vencido)", "period_rate() = 0.01 (12 % nominal, monthly)" },
    { K_FUNC, ANY, ALL, NULL, "tasa_efectiva()", "Tasa efectiva anual del cuadro Tasa", "Effective annual rate from the Rate box",
      "La tasa del cuadro Tasa convertida en efectiva anual, en tanto por uno.", "The Rate box rate as an effective annual rate, as a fraction.",
      "tasa_efectiva() = 0.126825 (12 % nominal mes vencido)", "effective_rate() = 0.126825 (12 % nominal, monthly)" },
    { K_FUNC, ANY, ALL, NULL, "con_impuesto(", "+Imp — agregar el impuesto", "+Tax — add the tax",
      "Precio con el impuesto del cuadro Tasa (p. ej. IVA).", "Price with the tax from the Rate box (e.g. VAT).",
      "con_impuesto(100) = 119 (impuesto 19 %)", "add_tax(100) = 119 (tax 19 %)" },
    { K_FUNC, ANY, ALL, NULL, "sin_impuesto(", "−Imp — quitar el impuesto", "−Tax — remove the tax",
      "Precio sin el impuesto, a partir del precio que ya lo incluye.", "Price without the tax, from a price that includes it.",
      "sin_impuesto(119) = 100 (impuesto 19 %)", "remove_tax(119) = 100 (tax 19 %)" },
    { K_FUNC, ANY, ALL, NULL, "con_margen(", "M/U — precio con margen", "M/U — price with markup",
      "Precio de venta a partir del costo, con el margen del cuadro Tasa: sobre el costo o sobre el precio de venta.",
      "Selling price from the cost, with the markup from the Rate box: on cost or on the selling price.",
      "con_margen(100) = 125 (25 % sobre el costo) o 133.33 (25 % sobre el precio)", "add_markup(100) = 125 (25 % on cost) or 133.33 (25 % on price)" },
    { K_FUNC, ANY, ALL, NULL, "sin_margen(", "−M/U — costo a partir del precio", "−M/U — cost from the price",
      "Costo a partir del precio de venta, quitando el margen del cuadro Tasa.", "Cost from the selling price, removing the markup from the Rate box.",
      "sin_margen(125) = 100 (25 % sobre el costo)", "remove_markup(125) = 100 (25 % on cost)" },
    { K_FUNC, ANY, ALL, NULL, "con_descuento(", "D/C — aplicar el descuento", "D/C — apply the discount",
      "Precio con el descuento del cuadro Tasa.", "Price with the discount from the Rate box.",
      "con_descuento(200) = 180 (descuento 10 %)", "add_discount(200) = 180 (discount 10 %)" },
    { K_FUNC, ANY, ALL, NULL, "sin_descuento(", "−D/C — precio antes del descuento", "−D/C — price before the discount",
      "Precio original a partir del precio con descuento.", "Original price from the discounted price.",
      "sin_descuento(180) = 200 (descuento 10 %)", "remove_discount(180) = 200 (discount 10 %)" },

    /* Finanzas */
    { K_FUNC, ANY, ALL, NULL, "pmt(", "Pago periódico", "Periodic payment",
      "Cuota fija de un préstamo o ahorro. La tasa es por período; lo que se paga sale negativo.",
      "Fixed payment of a loan or savings. The rate is per period; what is paid comes out negative.",
      "pmt(tasa, n, va [, vf, tipo]): pmt(0.05/12, 360, 200000) = -1073.64", "pmt(rate, n, pv [, fv, type]): pmt(0.05/12, 360, 200000) = -1073.64" },
    { K_FUNC, ANY, ALL, NULL, "pv(", "Valor presente (VA)", "Present value (PV)",
      "Cuánto vale hoy una serie de pagos iguales.", "What a series of equal payments is worth today.",
      "pv(tasa, n, pago [, vf, tipo]): pv(0.08/12, 240, -500) = 59777.15", "pv(rate, n, pmt [, fv, type]): pv(0.08/12, 240, -500) = 59777.15" },
    { K_FUNC, ANY, ALL, NULL, "fv(", "Valor futuro (VF)", "Future value (FV)",
      "Cuánto se tendrá al final con pagos iguales y una tasa fija.", "How much there will be at the end with equal payments and a fixed rate.",
      "fv(tasa, n, pago [, va, tipo]): fv(0.06/12, 10, -200, -500) = 2571.18", "fv(rate, n, pmt [, pv, type]): fv(0.06/12, 10, -200, -500) = 2571.18" },
    { K_FUNC, ANY, ALL, NULL, "nper(", "Número de períodos", "Number of periods",
      "Cuántos pagos hacen falta para saldar o reunir un valor.", "How many payments are needed to pay off or reach a value.",
      "nper(tasa, pago, va [, vf, tipo]): nper(0.01, -100, 1000) = 10.59", "nper(rate, pmt, pv [, fv, type]): nper(0.01, -100, 1000) = 10.59" },
    { K_FUNC, ANY, ALL, NULL, "rate(", "Tasa por período", "Rate per period",
      "Tasa de interés por período de un préstamo o inversión.", "Interest rate per period of a loan or investment.",
      "rate(n, pago, va [, vf, tipo]): rate(48, -200, 8000) = 0.0077", "rate(n, pmt, pv [, fv, type]): rate(48, -200, 8000) = 0.0077" },
    { K_FUNC, ANY, ALL, NULL, "ipmt(", "Interés de una cuota", "Interest of a payment",
      "Parte de la cuota del período p que es interés.", "Part of the payment of period p that is interest.",
      "ipmt(tasa, p, n, va): ipmt(0.1/12, 1, 36, 8000) = -66.67", "ipmt(rate, p, n, pv): ipmt(0.1/12, 1, 36, 8000) = -66.67" },
    { K_FUNC, ANY, ALL, NULL, "ppmt(", "Amortización de una cuota", "Principal of a payment",
      "Parte de la cuota del período p que es capital.", "Part of the payment of period p that is principal.",
      "ppmt(tasa, p, n, va): ppmt(0.1/12, 1, 24, 2000) = -75.62", "ppmt(rate, p, n, pv): ppmt(0.1/12, 1, 24, 2000) = -75.62" },
    { K_FUNC, ANY, ALL, NULL, "cumipmt(", "Interés acumulado", "Cumulative interest",
      "Interés pagado entre dos períodos.", "Interest paid between two periods.",
      "cumipmt(tasa, n, va, inicio, fin [, tipo]): cumipmt(0.09/12, 360, 125000, 13, 24) = -11135.23",
      "cumipmt(rate, n, pv, start, end [, type]): cumipmt(0.09/12, 360, 125000, 13, 24) = -11135.23" },
    { K_FUNC, ANY, ALL, NULL, "cumprinc(", "Capital acumulado", "Cumulative principal",
      "Capital pagado entre dos períodos.", "Principal paid between two periods.",
      "cumprinc(tasa, n, va, inicio, fin [, tipo]): cumprinc(0.09/12, 360, 125000, 13, 24) = -934.11",
      "cumprinc(rate, n, pv, start, end [, type]): cumprinc(0.09/12, 360, 125000, 13, 24) = -934.11" },
    { K_FUNC, ANY, ALL, NULL, "pvcf(", "Valor presente de flujos de caja", "Present value of cash flows",
      "Descuenta cada flujo desde el final del período 1 (como VNA / NPV de las hojas de cálculo).",
      "Discounts each flow from the end of period 1 (like NPV in spreadsheets).",
      "pvcf(tasa, f1, f2, …): pvcf(0.1, -10000, 3000, 4200, 6800) = 1188.44", "pvcf(rate, f1, f2, …): pvcf(0.1, -10000, 3000, 4200, 6800) = 1188.44" },
    { K_FUNC, ANY, ALL, NULL, "npv(", "Valor presente neto (VPN)", "Net present value (NPV)",
      "Suma los flujos descontados a la tasa; el primero (la inversión, en el período 0) no se descuenta.",
      "Adds up the flows discounted at the rate; the first (the investment, at period 0) is not discounted.",
      "npv(tasa, f0, f1, …): npv(0.1, -10000, 3000, 4200, 6800) = 1307.29", "npv(rate, f0, f1, …): npv(0.1, -10000, 3000, 4200, 6800) = 1307.29" },
    { K_RUN, ANY, ALL, NULL, "irr()", "Tasa interna de retorno (TIR)", "Internal rate of return (IRR)",
      "Tasa con la que el VPN de los flujos agregados con Dat es 0. También se pueden escribir los flujos.",
      "Rate at which the NPV of the flows added with Dat is 0. The flows can also be typed.",
      "irr(f0, f1, …): irr(-70000, 12000, 15000, 18000, 21000, 26000) = 0.0866", "irr(f0, f1, …): irr(-70000, 12000, 15000, 18000, 21000, 26000) = 0.0866" },
    { K_FUNC, ANY, ALL, NULL, "mirr(", "TIR modificada", "Modified IRR",
      "TIR con una tasa para financiar los flujos negativos y otra para reinvertir los positivos.",
      "IRR with one rate to finance the negative flows and another to reinvest the positive ones.",
      "mirr(tasa_fin, tasa_reinv, f0, f1, …): mirr(0.1, 0.12, -120000, 39000, 30000, 21000, 37000, 46000) = 0.1261",
      "mirr(finance_rate, reinvest_rate, f0, f1, …): mirr(0.1, 0.12, -120000, 39000, 30000, 21000, 37000, 46000) = 0.1261" },
    { K_RUN, ANY, ALL, NULL, "payback()", "Período de recuperación", "Payback period",
      "En cuántos períodos los flujos agregados con Dat recuperan la inversión (con fracción).",
      "In how many periods the flows added with Dat recover the investment (with a fraction).",
      "payback(f0, f1, …): payback(-1000, 300, 400, 500) = 2.6", "payback(f0, f1, …): payback(-1000, 300, 400, 500) = 2.6" },
    { K_FUNC, ANY, ALL, NULL, "dpayback(", "Recuperación descontada", "Discounted payback",
      "Período de recuperación con los flujos descontados a la tasa.", "Payback period with the flows discounted at the rate.",
      "dpayback(tasa, f0, f1, …): dpayback(0.1, -1000, 500, 500, 500) = 2.35", "dpayback(rate, f0, f1, …): dpayback(0.1, -1000, 500, 500, 500) = 2.35" },
    { K_FUNC, ANY, ALL, NULL, "pduration(", "Duración", "Duration",
      "Períodos que tarda un valor en llegar a otro con una tasa fija.", "Periods for a value to grow into another at a fixed rate.",
      "pduration(tasa, va, vf): pduration(0.025, 2000, 2200) = 3.86", "pduration(rate, pv, fv): pduration(0.025, 2000, 2200) = 3.86" },
    { K_FUNC, ANY, ALL, NULL, "rri(", "Tasa de crecimiento equivalente", "Equivalent growth rate",
      "Tasa por período con la que va llega a vf en n períodos.", "Rate per period at which pv grows to fv in n periods.",
      "rri(n, va, vf): rri(96, 10000, 11000) = 0.000993", "rri(n, pv, fv): rri(96, 10000, 11000) = 0.000993" },
    { K_FUNC, ANY, ALL, NULL, "effect(", "Tasa efectiva anual (TEA)", "Effective annual rate",
      "Tasa efectiva de una tasa nominal anual capitalizada varias veces al año.", "Effective rate of a nominal annual rate compounded several times a year.",
      "effect(tasa_nominal, períodos): effect(0.12, 12) = 0.1268", "effect(nominal_rate, periods): effect(0.12, 12) = 0.1268" },
    { K_FUNC, ANY, ALL, NULL, "nominal(", "Tasa nominal anual (TNA)", "Nominal annual rate",
      "Tasa nominal anual que corresponde a una tasa efectiva.", "Nominal annual rate that corresponds to an effective rate.",
      "nominal(tasa_efectiva, períodos): nominal(0.126825, 12) = 0.12", "nominal(effective_rate, periods): nominal(0.126825, 12) = 0.12" },
    { K_FUNC, ANY, ALL, NULL, "sln(", "Depreciación en línea recta (SLN)", "Straight-line depreciation (SLN)",
      "Lo mismo cada período: (costo − residual) / vida.", "The same every period: (cost − salvage) / life.",
      "sln(costo, residual, vida): sln(30000, 7500, 10) = 2250", "sln(cost, salvage, life): sln(30000, 7500, 10) = 2250" },
    { K_FUNC, ANY, ALL, NULL, "ddb(", "Doble saldo decreciente (DDB)", "Double-declining balance (DDB)",
      "Depreciación acelerada del período p (factor 2 si se omite); no baja del valor residual.",
      "Accelerated depreciation of period p (factor 2 if omitted); never below the salvage value.",
      "ddb(costo, residual, vida, p [, factor]): ddb(2400, 300, 10, 1) = 480", "ddb(cost, salvage, life, p [, factor]): ddb(2400, 300, 10, 1) = 480" },
    { K_FUNC, ANY, ALL, NULL, "syd(", "Suma de los dígitos de los años (SYD)", "Sum-of-years' digits (SYD)",
      "Depreciación del período p, mayor al principio.", "Depreciation of period p, larger at the start.",
      "syd(costo, residual, vida, p): syd(30000, 7500, 10, 1) = 4090.91", "syd(cost, salvage, life, p): syd(30000, 7500, 10, 1) = 4090.91" },
    { K_FUNC, ANY, ALL, NULL, "db(", "Saldo fijo decreciente (DB)", "Fixed-declining balance (DB)",
      "Depreciación del período p con una tasa fija (meses del primer año, 12 si se omite).",
      "Depreciation of period p at a fixed rate (months in the first year, 12 if omitted).",
      "db(costo, residual, vida, p [, meses]): db(1000000, 100000, 6, 1, 7) = 186083.33", "db(cost, salvage, life, p [, months]): db(1000000, 100000, 6, 1, 7) = 186083.33" },
    { K_OP, ANY, ALL, NULL, "/12", "Dividir entre 12", "Divide by 12",
      "Pasa una tasa o un valor anual a mensual.", "Turns an annual rate or value into a monthly one.", "0.06 /12 = 0.005", "0.06 /12 = 0.005" },
    { K_OP, ANY, ALL, NULL, "*12", "Multiplicar por 12", "Multiply by 12",
      "Pasa años a meses, o un valor mensual a anual.", "Turns years into months, or a monthly value into an annual one.", "30 *12 = 360", "30 *12 = 360" },

    /* Complejos */
    { K_INS, ANY, ALL, NULL, "i", "Unidad imaginaria", "Imaginary unit",
      "i = √−1. Si existe una variable i, use 1i.", "i = √−1. If there is a variable i, use 1i.", "(3+4i) * (1-2i) = 11-2i", "(3+4i) * (1-2i) = 11-2i" },
    { K_FUNC, ANY, ALL, NULL, "cplx(", "Número complejo", "Complex number",
      "Arma el complejo a + bi.", "Builds the complex number a + bi.", "cplx(a, b): cplx(3, 4) = 3+4i", "cplx(a, b): cplx(3, 4) = 3+4i" },
    { K_FUNC, ANY, ALL, NULL, "arg(", "Argumento", "Argument",
      "Ángulo del complejo, en la unidad elegida.", "Angle of the complex number, in the chosen unit.", "arg(1+i) = 45 (en grados)", "arg(1+i) = 45 (in degrees)" },
    { K_FUNC, ANY, ALL, NULL, "conj(", "Conjugado", "Conjugate",
      "Cambia el signo de la parte imaginaria.", "Changes the sign of the imaginary part.", "conj(3+4i) = 3-4i", "conj(3+4i) = 3-4i" },
    { K_FUNC, ANY, ALL, NULL, "real(", "Parte real", "Real part",
      "Parte real del complejo.", "Real part of the complex number.", "real(3+4i) = 3", "real(3+4i) = 3" },
    { K_FUNC, ANY, ALL, NULL, "imag(", "Parte imaginaria", "Imaginary part",
      "Parte imaginaria del complejo.", "Imaginary part of the complex number.", "imag(3+4i) = 4", "imag(3+4i) = 4" },
    { K_FUNC, ANY, ALL, NULL, "polar(", "Forma polar", "Polar form",
      "Complejo de módulo r y ángulo dado: r·(cos + i·sen).", "Complex number of modulus r and given angle: r·(cos + i·sin).",
      "polar(r, ángulo): polar(2, 90) = 2i (en grados)", "polar(r, angle): polar(2, 90) = 2i (in degrees)" },

    /* Matrices */
    { K_INS, ANY, ALL, NULL, "[", "Abrir matriz", "Open matrix",
      "Empieza una matriz: comas entre columnas y punto y coma entre filas.", "Starts a matrix: commas between columns and semicolons between rows.",
      "[1, 2; 3, 4]", "[1, 2; 3, 4]" },
    { K_INS, ANY, ALL, NULL, "]", "Cerrar matriz", "Close matrix",
      "Termina la matriz.", "Ends the matrix.", "[1, 2; 3, 4]", "[1, 2; 3, 4]" },
    { K_INS, ANY, ALL, NULL, "; ", "Nueva fila", "New row",
      "Separa las filas de una matriz.", "Separates the rows of a matrix.", "[1, 2; 3, 4]", "[1, 2; 3, 4]" },
    { K_FUNC, ANY, ALL, NULL, "A", "Matriz A", "Matrix A",
      "Escribe el nombre de la matriz A (se edita en la cuadrícula).", "Types the name of matrix A (edited in the grid).", "det(A)", "det(A)" },
    { K_FUNC, ANY, ALL, NULL, "B", "Matriz B", "Matrix B",
      "Escribe el nombre de la matriz B.", "Types the name of matrix B.", "A * B", "A * B" },
    { K_FUNC, ANY, ALL, NULL, "C", "Matriz C", "Matrix C",
      "Escribe el nombre de la matriz C.", "Types the name of matrix C.", "C = A + B", "C = A + B" },
    { K_FUNC, ANY, ALL, NULL, "det(", "Determinante", "Determinant",
      "Determinante de una matriz cuadrada.", "Determinant of a square matrix.", "det([1, 2; 3, 4]) = -2", "det([1, 2; 3, 4]) = -2" },
    { K_FUNC, ANY, ALL, NULL, "inv(", "Matriz inversa", "Inverse matrix",
      "Inversa de una matriz cuadrada.", "Inverse of a square matrix.", "inv([2, 0; 0, 4]) = [0.5, 0; 0, 0.25]", "inv([2, 0; 0, 4]) = [0.5, 0; 0, 0.25]" },
    { K_FUNC, ANY, ALL, NULL, "trans(", "Transpuesta", "Transpose",
      "Cambia filas por columnas.", "Swaps rows and columns.", "trans([1, 2; 3, 4]) = [1, 3; 2, 4]", "trans([1, 2; 3, 4]) = [1, 3; 2, 4]" },
    { K_FUNC, ANY, ALL, NULL, "solve(", "Resolver sistema", "Solve system",
      "Resuelve el sistema lineal A·x = b.", "Solves the linear system A·x = b.", "solve(A, b): solve([2, 1; 1, 3], [3; 5])", "solve(A, b): solve([2, 1; 1, 3], [3; 5])" },
    { K_FUNC, ANY, ALL, NULL, "ident(", "Matriz identidad", "Identity matrix",
      "Matriz identidad de n × n.", "n × n identity matrix.", "ident(3)", "ident(3)" },
    { K_FUNC, ANY, ALL, NULL, "zeros(", "Matriz de ceros", "Zero matrix",
      "Matriz llena de ceros de f filas y c columnas.", "Matrix of zeros with r rows and c columns.", "zeros(f [, c]): zeros(2, 3)", "zeros(r [, c]): zeros(2, 3)" },
    { K_FUNC, ANY, ALL, NULL, "dot(", "Producto escalar", "Dot product",
      "Producto escalar de dos vectores.", "Dot product of two vectors.", "dot([1, 2, 3], [4, 5, 6]) = 32", "dot([1, 2, 3], [4, 5, 6]) = 32" },
    { K_FUNC, ANY, ALL, NULL, "norm(", "Norma", "Norm",
      "Norma (longitud) de un vector o norma de Frobenius de una matriz.", "Norm (length) of a vector or Frobenius norm of a matrix.",
      "norm([3, 4]) = 5", "norm([3, 4]) = 5" },
};

#define NKEYS ((int)(sizeof KEYS / sizeof KEYS[0]))

static int same(const char *a, const char *b)
{
    return a == b || (a && b && !strcmp(a, b));
}

/* la entrada que describe la tecla k (ya con Shift aplicado) */
/* "pmt(tasa_periodo(), " y "npv(tasa_periodo()" usan la ayuda de "pmt(" y "npv(" */
static const char *const DEFAULT_RATE = "(tasa_periodo()";

static int uses_default_rate(const Key *k)
{
    return k->text && strstr(k->text, DEFAULT_RATE) && k->text[0] != '(';
}

static const KeyHelp *find_key(const Key *k, int mode, int rpn)
{
    char base[48];
    Key kb;
    if (uses_default_rate(k)) {
        size_t len = (size_t)(strstr(k->text, DEFAULT_RATE) - k->text) + 1;   /* con el ( */
        snprintf(base, sizeof base, "%.*s", (int)len, k->text);
        kb = *k;
        kb.text = base;
        k = &kb;
    }
    for (int i = 0; i < NKEYS; i++) {
        const KeyHelp *h = &KEYS[i];
        if (h->kind != (int)k->kind) continue;
        if ((h->rpn == RPN_ONLY && !rpn) || (h->rpn == NO_RPN && rpn)) continue;
        if (h->modes && !(mode >= 0 && mode < 32 && (h->modes & M(mode)))) continue;
        if (h->text && !same(h->text, k->text)) continue;
        if (h->label && !same(h->label, k->label)) continue;
        return h;
    }
    return NULL;
}

#define TR(h, f) (english() ? (h)->f##_en : (h)->f##_es)

/* añade texto con formato a buf (sin desbordar) */
static void addf(char *buf, size_t sz, const char *fmt, const char *a, const char *b)
{
    size_t n = strlen(buf);
    if (n + 1 < sz) snprintf(buf + n, sz - n, fmt, a, b ? b : "");
}

/* lo que hace la tecla en RPN con la pila: "y + x", "pmt(z, y, x)"... ("" si nada especial) */
static void rpn_note(const Key *k, char *out, size_t sz)
{
    char expr[160];
    int need, pop, cmd;
    out[0] = '\0';
    RpnAction a = rpn_key(k, expr, sizeof expr, &need, &pop, &cmd);
    if (a != RA_APPLY) return;
    /* (y) + (x) → y + x */
    size_t j = 0;
    for (size_t i = 0; expr[i] && j + 1 < sz; i++) {
        if (expr[i] == '(' && (expr[i + 1] == 'x' || expr[i + 1] == 'y') && expr[i + 2] == ')' &&
            (i == 0 || expr[i - 1] == ' ' || expr[i - 1] == '*' || expr[i - 1] == '/')) {
            out[j++] = expr[i + 1];
            i += 2;
        } else {
            out[j++] = expr[i];
        }
    }
    out[j] = '\0';
}

int help_key(const Key *k, int mode, int shifted, int rpn, char *title, size_t tsz, char *body, size_t bsz)
{
    Key tmp;
    const Key *e = key_effective(k, shifted, &tmp);
    const KeyHelp *h = find_key(e, mode, rpn);
    if (!h) return 0;
    snprintf(title, tsz, "%s", TR(h, t));
    body[0] = '\0';
    addf(body, bsz, "%s", TR(h, d), NULL);
    const char *syn = TR(h, s);
    if (syn) addf(body, bsz, "\n%s", syn, NULL);
    if (uses_default_rate(e))
        addf(body, bsz, "%s", english() ? "\nThe key writes the rate from the Rate box, period_rate(); a number can be typed instead."
                                        : "\nLa tecla escribe la tasa del cuadro Tasa, tasa_periodo(); se puede escribir un número en su lugar.", NULL);
    if (rpn) {
        char note[160];
        rpn_note(e, note, sizeof note);
        if (note[0]) addf(body, bsz, "\nRPN: %s", note, NULL);
    }
    /* la otra función de la tecla */
    if (k->slabel) {
        Key t2;
        const Key *other = key_effective(k, !shifted, &t2);
        const KeyHelp *o = find_key(other, mode, rpn);
        if (o) addf(body, bsz, shifted ? (english() ? "\nWithout Shift: %s" : "\nSin Shift: %s") : "\nShift: %s", TR(o, t), NULL);
    }
    return 1;
}

int help_key_status(const Key *k, int mode, int shifted, int rpn, char *out, size_t sz)
{
    Key tmp;
    const KeyHelp *h = find_key(key_effective(k, shifted, &tmp), mode, rpn);
    if (!h) return 0;
    snprintf(out, sz, "%s — %s", TR(h, t), TR(h, d));
    return 1;
}

/* ---------- menús ---------- */

typedef struct {
    const char *label;    /* texto en español sin &, atajo ni "..." */
    const char *d_es, *d_en;
} MenuHelp;

static const MenuHelp MENUS[] = {
    /* Archivo */
    { "Archivo", "Programas, sesión, datos y base de datos.", "Programs, session, data and database." },
    { "Editor de programas", "Abre el editor para escribir, guardar y ejecutar programas .ncp (F5 ejecuta).",
      "Opens the editor to write, save and run .ncp programs (F5 runs)." },
    { "Ejecutar archivo de programa", "Ejecuta un programa .ncp; lo que define queda disponible en la calculadora.",
      "Runs a .ncp program; what it defines becomes available in the calculator." },
    { "Guardar sesión ahora", "Guarda ya las variables y funciones (también se guardan al salir).",
      "Saves the variables and functions now (they are also saved on exit)." },
    { "Guardar datos como", "Guarda las variables y funciones en un archivo .ncp para llevarlas a otro sitio.",
      "Saves the variables and functions to a .ncp file to take them elsewhere." },
    { "Cargar datos", "Carga las variables y funciones de un archivo .ncp.", "Loads variables and functions from a .ncp file." },
    { "Abrir carpeta de datos", "Abre la carpeta datos: base de datos, sesión y copias de seguridad.",
      "Opens the data folder: database, session and backups." },
    { "Hacer copia de la base de datos", "Guarda una copia de la base de datos en la carpeta de respaldos.",
      "Saves a copy of the database in the backup folder." },
    { "Restaurar base de datos de fábrica", "Vuelve a poner las tablas que vienen con AmazingCalc (antes guarda una copia). Sus tablas propias no se tocan.",
      "Puts back the tables that come with AmazingCalc (after saving a copy). Your own tables are not touched." },
    { "Salir", "Cierra AmazingCalc guardando la sesión y la configuración.", "Closes AmazingCalc, saving the session and settings." },

    /* Modo */
    { "Modo", "Modo de la calculadora, lógica de cálculo y unidad de ángulo.", "Calculator mode, calculation logic and angle unit." },
    { "Decimal", "Calculadora científica en base 10.", "Scientific calculator in base 10." },
    { "Hexadecimal", "Enteros en base 16, con dígitos A-F y operaciones de bits.", "Integers in base 16, with digits A-F and bit operations." },
    { "Binario", "Enteros en base 2 y operaciones de bits.", "Integers in base 2 and bit operations." },
    { "Octal", "Enteros en base 8 y operaciones de bits.", "Integers in base 8 and bit operations." },
    { "Base N", "Enteros en cualquier base de 2 a 36.", "Integers in any base from 2 to 36." },
    { "Base %d", "Enteros en esta base.", "Integers in this base." },
    { "Ángulo (° ′ ″)", "Ángulos en grados, minutos y segundos: 12°30'15\".", "Angles in degrees, minutes and seconds: 12°30'15\"." },
    { "Tiempo (h:m:s)", "Horas, minutos y segundos (1:30:15), con cronómetro y cuenta regresiva.",
      "Hours, minutes and seconds (1:30:15), with stopwatch and countdown." },
    { "Pies y pulgadas", "Longitudes en pies y pulgadas: 5' 7 1/2\".", "Lengths in feet and inches: 5' 7 1/2\"." },
    { "Números romanos", "Escribe y muestra números romanos: MCMXCIV.", "Types and shows Roman numerals: MCMXCIV." },
    { "Dirección IP", "Direcciones IPv4 y máscaras de red: 192.168.1.10.", "IPv4 addresses and network masks: 192.168.1.10." },
    { "Fracciones", "Resultados en fracciones: 1 1/2 + 2/3 = 2 1/6.", "Results as fractions: 1 1/2 + 2/3 = 2 1/6." },
    { "Estadística", "Registro de datos con Dat: media, desviación, mediana...", "Data register with Dat: mean, deviation, median..." },
    { "Finanzas", "Préstamos, flujos de caja (VPN, TIR), tasas y depreciación.", "Loans, cash flows (NPV, IRR), rates and depreciation." },
    { "Complejos", "Números complejos: (3+4i)*(1-2i), sqrt(-4).", "Complex numbers: (3+4i)*(1-2i), sqrt(-4)." },
    { "Matrices", "Matrices con cuadrícula: det, inv, solve...", "Matrices with a grid: det, inv, solve..." },
    { "Opciones de fracciones", "Denominador máximo y fracciones mixtas o impropias.", "Maximum denominator and mixed or improper fractions." },
    { "Denominador hasta %d", "Mayor denominador con que se muestran los resultados.", "Largest denominator used to show results." },
    { "Fracciones impropias (3/2 en vez de 1 1/2)", "Muestra 3/2 en lugar de 1 1/2.", "Shows 3/2 instead of 1 1/2." },
    { "Tamaño de palabra (modos enteros)", "Bits de los enteros en Hexadecimal, Binario, Octal y Base N.",
      "Bits of the integers in Hexadecimal, Binary, Octal and Base N." },
    { "%d bits", "Los enteros tienen este número de bits.", "Integers have this number of bits." },
    { "Con signo (complemento a dos)", "Los enteros pueden ser negativos (complemento a dos).", "Integers can be negative (two's complement)." },
    { "Lógica algebraica (1 + 2 × 3 = 7)", "Respeta la prioridad de las operaciones.", "Follows the order of operations." },
    { "Lógica como se introduce (1 + 2 × 3 = 9)", "Calcula de izquierda a derecha, como las calculadoras sencillas.",
      "Calculates left to right, like simple calculators." },
    { "Lógica RPN (pila)", "Notación polaca inversa: 3 Enter 2 + da 5.", "Reverse Polish notation: 3 Enter 2 + gives 5." },
    { "Pila RPN", "Órdenes de la pila en la lógica RPN.", "Stack commands in RPN logic." },
    { "Intercambiar x e y (x↔y)", "Intercambia los dos niveles más bajos de la pila.", "Swaps the two lowest stack levels." },
    { "Rotar hacia abajo (R↓)", "Rota la pila hacia abajo.", "Rolls the stack down." },
    { "Rotar hacia arriba (R↑)", "Rota la pila hacia arriba.", "Rolls the stack up." },
    { "Último x (LASTx)", "Vuelve a poner el x de la última operación.", "Puts back the x of the last operation." },
    { "Duplicar x (Enter)", "Copia x en la pila.", "Copies x on the stack." },
    { "Quitar x (⌫)", "Quita x de la pila.", "Drops x from the stack." },
    { "Borrar la pila", "Vacía toda la pila.", "Empties the whole stack." },
    { "Grados (DEG)", "Los ángulos van en grados (360 la vuelta).", "Angles are in degrees (360 per turn)." },
    { "Radianes (RAD)", "Los ángulos van en radianes (2π la vuelta).", "Angles are in radians (2π per turn)." },
    { "Gradianes (GRAD)", "Los ángulos van en gradianes (400 la vuelta).", "Angles are in gradians (400 per turn)." },

    /* Formato */
    { "Formato", "Cómo se muestran los resultados.", "How results are shown." },
    { "Normal", "Muestra los resultados con las cifras necesarias.", "Shows results with the digits they need." },
    { "Fijo", "Siempre con el número de decimales elegido.", "Always with the chosen number of decimals." },
    { "Científico", "Notación científica: 1.23e+4.", "Scientific notation: 1.23e+4." },
    { "Ingeniería", "Notación científica con exponentes múltiplos de 3: 12.3e+3.", "Scientific notation with exponents multiple of 3: 12.3e+3." },
    { "%d dígitos", "Cifras (o decimales en Fijo) que se muestran.", "Digits (or decimals in Fixed) shown." },

    /* Ver */
    { "Ver", "Lo que cambia la ventana de la calculadora.", "What changes the calculator window." },
    { "Memoria y funciones", "Variables y funciones guardadas: insertarlas u olvidarlas.", "Saved variables and functions: insert or forget them." },
    { "Cuadrícula de matrices", "Pasa al modo Matrices con la cuadrícula para escribir los valores.", "Switches to Matrices mode with the grid to type values." },
    { "Limpiar historial", "Borra el historial de cálculos de la pantalla.", "Clears the calculation history from the display." },
    { "Siempre visible", "Mantiene la calculadora encima de las demás ventanas.", "Keeps the calculator above other windows." },
    { "Teclado horizontal", "Funciones a la izquierda y números a la derecha, en una ventana más ancha.",
      "Functions on the left and numbers on the right, in a wider window." },

    /* Herramientas */
    { "Herramientas", "Tablas, ciencia, gráficas, fechas, nutrición, Pomodoro y opciones.", "Tables, science, graphs, dates, nutrition, Pomodoro and options." },
    { "Tablas", "Ver, buscar y editar las tablas de la base de datos.", "View, search and edit the database tables." },
    { "Conversión de unidades", "Convierte entre 179 unidades de 20 magnitudes.", "Converts between 179 units of 20 quantities." },
    { "Constantes físicas", "46 constantes CODATA 2022: buscar e insertar.", "46 CODATA 2022 constants: search and insert." },
    { "Tabla periódica", "Los 118 elementos con su ficha completa.", "The 118 elements with their full data sheet." },
    { "Partículas elementales", "51 partículas (PDG 2024) con su ficha.", "51 particles (PDG 2024) with their data sheet." },
    { "Tabla ASCII", "Códigos 0-127 con su carácter y descripción.", "Codes 0-127 with their character and description." },
    { "Gráficas de funciones", "Grafica hasta 4 funciones de x y analiza período, ceros, máximos...",
      "Plots up to 4 functions of x and analyses period, zeros, maxima..." },
    { "Calculadora de fechas", "Diferencia entre fechas y sumar o restar días, meses o años.", "Difference between dates and adding or subtracting days, months or years." },
    { "Calculadora nutricional", "Calorías, macronutrientes, vitaminas y minerales de 523 alimentos.",
      "Calories, macronutrients, vitamins and minerals of 523 foods." },
    { "Calculadora de calorías y proteína", "Calorías y proteína diarias según su cuerpo, actividad y objetivo.",
      "Daily calories and protein for your body, activity and goal." },
    { "Conversión de monedas", "Más de 200 monedas, metales y criptomonedas, con las tasas del día de internet.",
      "Over 200 currencies, metals and cryptocurrencies, with today's rates from the internet." },
    { "Tasa de interés y porcentajes", "Tasa por omisión de las finanzas: nominal o efectiva, capitalización, pagos, impuesto, margen y descuento.",
      "Default rate for finance: nominal or effective, compounding, payments, tax, markup and discount." },
    { "Pomodoro", "Ciclos de estudio y descanso con avisos.", "Study and break cycles with alerts." },
    { "Opciones (idioma, tema y pantalla)", "Idioma, tema, pantalla, lógica, teclado y ayuda.", "Language, theme, display, logic, keypad and help." },
    { "Atajos de teclado", "Cambiar las teclas que abren cada orden.", "Change the keys that run each command." },

    /* Ayuda */
    { "Ayuda", "Referencia rápida y datos del programa.", "Quick reference and program information." },
    { "Referencia rápida", "Resumen de las funciones y de cómo escribir los números.", "Summary of the functions and of how to type numbers." },
    { "Acerca de AmazingCalc", "Versión, autores, licencia y enlace a GitHub.", "Version, authors, licence and GitHub link." },
};

#define NMENUS ((int)(sizeof MENUS / sizeof MENUS[0]))

/* quita & y _ (letra de acceso), el atajo tras \t y los "..." del final */
static void menu_key(const char *in, char *out, size_t sz)
{
    size_t j = 0;
    for (const char *p = in; *p && *p != '\t' && j + 1 < sz; p++) {
        if (*p == '&' || *p == '_') continue;
        out[j++] = *p;
    }
    out[j] = '\0';
    while (j > 0 && (out[j - 1] == '.' || out[j - 1] == ' ')) out[--j] = '\0';
    if (j >= 3 && !strcmp(out + j - 3, "…")) out[j - 3] = '\0';
}

const char *help_menu(const char *es_label)
{
    if (!es_label) return NULL;
    char key[200];
    menu_key(es_label, key, sizeof key);
    for (int i = 0; i < NMENUS; i++)
        if (!strcmp(MENUS[i].label, key)) return english() ? MENUS[i].d_en : MENUS[i].d_es;
    return NULL;
}

const char *help_check_catalog(void)
{
    for (int i = 0; i < NKEYS; i++)
        if (!KEYS[i].t_es || !KEYS[i].t_en || !KEYS[i].d_es || !KEYS[i].d_en || !KEYS[i].s_es != !KEYS[i].s_en)
            return KEYS[i].t_es ? KEYS[i].t_es : "?";
    for (int i = 0; i < NMENUS; i++)
        if (!MENUS[i].d_es || !MENUS[i].d_en || !MENUS[i].d_es[0] || !MENUS[i].d_en[0]) return MENUS[i].label;
    return NULL;
}
