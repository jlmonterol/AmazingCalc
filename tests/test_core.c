/* test_core.c — pruebas del motor. Ejecutar con: make test */
#include "calc.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int fails = 0, total = 0;

static void ok_val(Calc *c, const char *src, double want)
{
    cnum v = 0;
    char err[256];
    total++;
    CalcStatus st = calc_eval(c, src, &v, err, sizeof err);
    double tol = 1e-9 * (fabs(want) > 1 ? fabs(want) : 1);
    if (st != CALC_VALUE || fabs(v - want) > tol) {
        fails++;
        if (st == CALC_ERROR) printf("FALLA  %-40s error: %s\n", src, err);
        else printf("FALLA  %-40s obtuvo %.15g, esperaba %.15g\n", src, v, want);
    }
}

static void ok_err(Calc *c, const char *src)
{
    cnum v;
    char err[256];
    total++;
    if (calc_eval(c, src, &v, err, sizeof err) != CALC_ERROR) {
        fails++;
        printf("FALLA  %-40s debía dar error\n", src);
    }
}

/* resultado como texto (números formateados o texto) */
static void ok_text(Calc *c, const char *src, const char *want)
{
    char out[512], err[256];
    total++;
    CalcStatus st = calc_eval_text(c, src, out, sizeof out, err, sizeof err);
    if (st == CALC_ERROR || strcmp(out, want) != 0) {
        fails++;
        if (st == CALC_ERROR) printf("FALLA  %-40s error: %s\n", src, err);
        else printf("FALLA  %-40s obtuvo \"%s\", esperaba \"%s\"\n", src, out, want);
    }
}

/* salida de print() acumulada */
static char printed[2048];
static void capture(const char *text, void *ud)
{
    (void)ud;
    size_t n = strlen(printed);
    snprintf(printed + n, sizeof printed - n, "%s|", text);
}

static void ok_print(Calc *c, const char *src, const char *want)
{
    char out[512], err[256];
    printed[0] = '\0';
    total++;
    CalcStatus st = calc_eval_text(c, src, out, sizeof out, err, sizeof err);
    if (st == CALC_ERROR || strcmp(printed, want) != 0) {
        fails++;
        if (st == CALC_ERROR) printf("FALLA  (programa) error: %s\n", err);
        else printf("FALLA  (programa) imprimió \"%s\", esperaba \"%s\"\n", printed, want);
    }
}

static void ok_err_msg(Calc *c, const char *src, const char *fragment)
{
    cnum v;
    char err[256];
    total++;
    if (calc_eval(c, src, &v, err, sizeof err) != CALC_ERROR || !strstr(err, fragment)) {
        fails++;
        printf("FALLA  %-40s error esperado con \"%s\", obtuvo \"%s\"\n", src, fragment, err);
    }
}

static void ok_more(const char *src, int want)
{
    total++;
    if (calc_needs_more(src) != want) {
        fails++;
        printf("FALLA  needs_more(\"%s\") debía ser %d\n", src, want);
    }
}

static void test_language(Calc *c)
{
    calc_set_print(c, capture, NULL);

    /* texto */
    ok_text(c, "\"Hola\" + \" \" + \"mundo\"", "Hola mundo");
    ok_text(c, "s = \"Fe\"; s + str(26)", "Fe26");
    ok_val(c, "len(\"Hélio\")", 5);
    ok_val(c, "num(\" 3.5 \") * 2", 7);
    ok_val(c, "\"abc\" == \"abc\"", 1);
    ok_val(c, "\"abc\" < \"abd\"", 1);
    ok_val(c, "\"1\" == 1", 0);
    ok_text(c, "type(\"x\") + \"/\" + type(1)", calc_get_language() == CALC_LANG_EN ? "text/number" : "texto/número");
    /* los nombres de tipo se comparan igual en los dos idiomas, y siguen al de los mensajes */
    {
        CalcLang antes = calc_get_language();
        for (int en = 0; en < 2; en++) {
            calc_set_language(en ? CALC_LANG_EN : CALC_LANG_ES);
            ok_text(c, "type(1)", en ? "number" : "número");
            ok_text(c, "type(\"x\")", en ? "text" : "texto");
            ok_text(c, "type(cplx(1, 1))", en ? "complex" : "complejo");
            ok_text(c, "type([1, 2])", en ? "matrix" : "matriz");
            ok_val(c, "type(1) == \"número\"", 1);
            ok_val(c, "type(1) == \"number\"", 1);
            ok_val(c, "\"text\" == type(\"x\")", 1);
            ok_val(c, "type(1) != \"texto\"", 1);
            ok_val(c, "type(1) != \"text\"", 1);
            ok_val(c, "type(1) == \"otra cosa\"", 0);
            ok_val(c, "\"number\" == \"número\"", 0);   /* sin type(), son textos distintos */
            ok_text(c, "roman(14)", "XIV");
            ok_val(c, "roman(\"XIV\") + romano(\"I\")", 15);
            ok_err_msg(c, "roman(4000)", en ? "roman: only integers" : "romano: sólo enteros");
        }
        calc_set_language(antes);
    }
    ok_text(c, "\"comillas \\\"dentro\\\"\"", "comillas \"dentro\"");
    ok_err_msg(c, "\"a\" + 1", "texto con un número");
    ok_err_msg(c, "sin(\"x\")", "se esperaba un número");
    ok_err_msg(c, "num(\"abc\")", "no es un número");

    /* if / elif / else */
    ok_print(c,
        "x = -5\n"
        "if x > 0 then\n"
        "    print(\"positivo\")\n"
        "elif x < 0 then\n"
        "    print(\"negativo\")\n"
        "else\n"
        "    print(\"cero\")\n"
        "end\n", "negativo|");
    ok_print(c, "if 1 then print(\"sí\") end", "sí|");
    ok_print(c, "if 0; print(\"no\"); else; print(\"otro\"); end", "otro|");
    ok_val(c, "y = 3\nif y == 3\n  y = 30\nend\ny", 30);

    /* while */
    ok_val(c,
        "n = 0; s = 0\n"
        "while n < 10\n"
        "    n = n + 1\n"
        "    s = s + n\n"
        "end\n"
        "s", 55);

    /* for con paso, decimal y negativo */
    ok_print(c, "for i = 1 to 3\n print(i)\nend", "1|2|3|");
    ok_print(c, "for i = 10 to 0 step -5 do print(i) end", "10|5|0|");
    ok_print(c, "for i = 0 to 1 step 0.25 do print(i) end", "0|0.25|0.5|0.75|1|");
    ok_print(c, "for i = 5 to 1 do print(i) end", "");
    ok_err_msg(c, "for i = 1 to 5 step 0\nend", "no puede ser cero");

    /* break y continue */
    ok_print(c,
        "for i = 1 to 10\n"
        "    if i % 2 == 0 then continue end\n"
        "    if i > 7 then break end\n"
        "    print(i)\n"
        "end\n", "1|3|5|7|");

    /* funciones con bloque, return, recursión */
    ok_val(c,
        "func factorial(n)\n"
        "    r = 1\n"
        "    for k = 2 to n\n"
        "        r = r * k\n"
        "    end\n"
        "    return r\n"
        "end\n"
        "factorial(10)", 3628800);
    ok_val(c,
        "func mcd(a, b)\n"
        "    while b != 0\n"
        "        t = b; b = a % b; a = t\n"
        "    end\n"
        "    return a\n"
        "end\n"
        "mcd(1071, 462)", 21);
    ok_val(c,
        "func ack(m, n)\n"
        "    if m == 0 then return n + 1 end\n"
        "    if n == 0 then return ack(m - 1, 1) end\n"
        "    return ack(m - 1, ack(m, n - 1))\n"
        "end\n"
        "ack(2, 3)", 9);
    ok_val(c, "func primo(n)\n if n < 2 then return 0 end\n for d = 2 to sqrt(n)\n  if n % d == 0 then return 0 end\n end\n return 1\nend\nprimo(97) + primo(91)", 1);

    /* variables locales y globales */
    ok_val(c, "contador = 0\nfunc toca()\n contador = 99\n return contador\nend\ntoca() + contador", 99);
    ok_val(c, "func suma()\n global contador\n contador = contador + 1\nend\nsuma(); suma(); contador", 2);
    ok_val(c, "func usa_global()\n return contador * 10\nend\nusa_global()", 20);
    ok_val(c, "k = 5\nfunc local_k()\n for k = 1 to 3\n end\n return k\nend\nlocal_k() + k", 8);

    /* función que no devuelve nada */
    ok_err_msg(c, "func nada()\n x = 1\nend\nnada() + 1", "valor vacío");
    ok_text(c, "func saluda(n)\n return \"Hola, \" + n\nend\nsaluda(\"Ana\")", "Hola, Ana");

    /* errores de estructura */
    ok_err_msg(c, "end", "sin un bloque abierto");
    ok_err_msg(c, "break", "fuera de un bucle");
    ok_err_msg(c, "return 1", "fuera de una función");
    ok_err_msg(c, "then = 3", "fuera de lugar");
    calc_set_step_limit(c, 100000);
    ok_err_msg(c, "while 1\nend", "límite de");
    calc_set_step_limit(c, 100000000);
    ok_err_msg(c, "x = 1\ny = 2\nz = noexiste", "línea 3");
    ok_err_msg(c, "func f2(a, a)\nend", "repetido");

    /* entrada incompleta (la consola debe pedir más líneas) */
    ok_more("if x > 0 then", 1);
    ok_more("for i = 1 to 3\n  print(i)", 1);
    ok_more("func g(x)\n  if x then\n    return 1\n  end", 1);
    ok_more("print(1,", 1);
    ok_more("for i = 1 to 3\n print(i)\nend", 0);
    ok_more("2 +", 0);
    ok_more("end", 0);

    calc_set_print(c, NULL, NULL);
}

static char *slurp(const char *path)
{
    static char buf[4096];
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    size_t n = fread(buf, 1, sizeof buf - 1, f);
    fclose(f);
    buf[n] = '\0';
    return buf;
}

static void ok_file(const char *path, const char *want)
{
    total++;
    const char *got = slurp(path);
    if (!got || strcmp(got, want) != 0) {
        fails++;
        printf("FALLA  contenido de %s:\n---\n%s---\nesperado:\n---\n%s---\n", path, got ? got : "(no existe)", want);
    }
}

#define TDIR "build/test_datos"
#ifndef FABRICA
#define FABRICA "datos"   /* carpeta con la base de fábrica (el Makefile da build/.../fabrica) */
#endif

static void test_database(void)
{
    remove(TDIR "/amazingcalc.db");   /* empieza con una base vacía */
    remove(TDIR "/amazingcalc.db-journal");
    remove(TDIR "/prueba.csv");
    remove(TDIR "/excel.csv");
    remove(TDIR "/sesion.ncp");

    Calc *c = calc_new();
    calc_set_data_dir(c, TDIR);
    calc_set_print(c, capture, NULL);

    /* crear y llenar una tabla */
    ok_val(c, "crear_tabla(\"prueba\", \"nombre\", \"valor\", \"codigo\")", 3);
    ok_err_msg(c, "crear_tabla(\"prueba\", \"x\")", "ya existe");
    ok_val(c, "agregar(\"prueba\", \"Agua\", 18.015, \"007\")", 1);
    ok_val(c, "agregar(\"prueba\", \"Sal, común\", 58.44)", 2);
    ok_val(c, "agregar(\"prueba\", \"Dice \\\"hola\\\"\", 1e-7, \"x\")", 3);
    ok_val(c, "filas(\"prueba\") * 10 + columnas(\"prueba\")", 33);
    ok_text(c, "columna(\"prueba\", 2)", "valor");
    ok_text(c, "dato(\"prueba\", 2, \"nombre\")", "Sal, común");
    ok_val(c, "buscar(\"prueba\", \"nombre\", \"AGUA\", \"valor\")", 18.015);   /* sin distinguir mayúsculas */
    ok_val(c, "buscar_fila(\"prueba\", \"nombre\", \"Oro\")", 0);
    ok_val(c, "buscar_fila(\"prueba\", 2, 58.44)", 2);
    ok_text(c, "type(dato(\"prueba\", 2, \"codigo\"))", calc_tr("nada"));
    ok_val(c, "poner(\"prueba\", 2, \"codigo\", 99)", 99);
    ok_err_msg(c, "dato(\"prueba\", 4, 1)", "filas de 1 a 3");
    ok_err_msg(c, "dato(\"prueba\", 1, \"color\")", "no tiene la columna");
    ok_err_msg(c, "buscar(\"prueba\", \"nombre\", \"Oro\", \"valor\")", "no se encontró \"Oro\"");
    ok_err_msg(c, "filas(\"no_existe\")", "no existe la tabla");
    ok_err_msg(c, "filas(\"../secreto\")", "nombre de tabla inválido");
    ok_err_msg(c, "agregar(\"prueba\", 1, 2, 3, 4)", "tiene 3 columnas");

    /* se guarda en la base al terminar cada evaluación; al exportar, "007" va entre comillas para
     * seguir siendo texto */
    ok_val(c, "exportar_csv(\"prueba\", \"" TDIR "/prueba.csv\")", 3);
    ok_file(TDIR "/prueba.csv",
        "nombre,valor,codigo\n"
        "Agua,18.015,\"007\"\n"
        "\"Sal, común\",58.44,99\n"
        "\"Dice \"\"hola\"\"\",1e-07,x\n");

    /* bucle sobre una tabla */
    ok_val(c, "s = 0\nfor i = 1 to filas(\"prueba\")\n s = s + dato(\"prueba\", i, \"valor\")\nend\ns", 18.015 + 58.44 + 1e-7);
    ok_val(c, "borrar_fila(\"prueba\", 1)", 2);
    calc_free(c);

    /* otra instancia lee lo guardado */
    c = calc_new();
    calc_set_data_dir(c, TDIR);
    ok_val(c, "filas(\"prueba\")", 2);
    ok_text(c, "dato(\"prueba\", 2, \"nombre\")", "Dice \"hola\"");
    ok_val(c, "existe_tabla(\"prueba\") + existe_tabla(\"nada\")", 1);

    /* importar un CSV al estilo de Excel en español (';' y coma decimal) y exportarlo igual */
    FILE *f = fopen(TDIR "/excel.csv", "wb");
    fputs("\xEF\xBB\xBFProducto;Precio;Nota\r\n\"Pan; integral\";1,25;\r\nLeche;0,99;\"oferta\"\r\n\r\n", f);
    fclose(f);
    ok_val(c, "importar_csv(\"" TDIR "/excel.csv\", \"excel\")", 2);
    ok_err_msg(c, "importar_csv(\"" TDIR "/excel.csv\", \"excel\")", "ya existe");
    ok_err_msg(c, "importar_csv(\"" TDIR "/no_hay.csv\", \"otra\")", "no se pudo leer");
    ok_err_msg(c, "importar_csv(\"" TDIR "/excel.csv\", \"_titles\")", "nombre de tabla inválido");
    ok_val(c, "filas(\"excel\")", 2);
    ok_val(c, "buscar(\"excel\", \"producto\", \"pan; integral\", \"precio\")", 1.25);
    ok_val(c, "dato(\"excel\", 2, 2) * 100", 99);
    ok_val(c, "poner(\"excel\", 1, \"Precio\", 1.5)", 1.5);
    ok_val(c, "exportar_csv(\"excel\", \"" TDIR "/excel.csv\", \";\")", 2);
    ok_file(TDIR "/excel.csv", "\xEF\xBB\xBFProducto;Precio;Nota\n\"Pan; integral\";1,5;\nLeche;0,99;oferta\n");
    ok_val(c, "import_csv(\"" TDIR "/excel.csv\", \"excel\", 1)", 2);   /* reemplazar */
    ok_err_msg(c, "exportar_csv(\"excel\", \"" TDIR "/x.csv\", \"|\")", "separador");

    /* sql(): consultas de sólo lectura sobre la base */
    ok_val(c, "sql(\"SELECT count(*) FROM prueba\")", 2);
    ok_val(c, "sql(\"SELECT sum(valor) FROM prueba WHERE valor > 1\")", 58.44);
    ok_text(c, "sql(\"SELECT nombre FROM prueba ORDER BY valor LIMIT 1\")", "Dice \"hola\"");
    ok_val(c, "sql(\"SELECT nombre, valor FROM prueba\")", 2);   /* varias celdas: muestra la tabla */
    ok_err_msg(c, "sql(\"DELETE FROM prueba\")", "sólo se permiten consultas que leen");
    ok_err_msg(c, "sql(\"DROP TABLE prueba\")", "sólo se permiten consultas que leen");
    ok_err_msg(c, "sql(\"SELECT 1; DELETE FROM prueba\")", "una sola consulta");
    ok_err_msg(c, "sql(\"SELECT * FROM nada\")", "no such table");
    ok_val(c, "filas(\"prueba\")", 2);
    {
        char names[8][128], err[256];
        int n = calc_table_list(c, names, 8);
        total++;
        if (n != 2 || strcmp(names[0], "excel") || strcmp(names[1], "prueba")) { fails++; printf("FALLA  calc_table_list: %d\n", n); }
        total++;
        if (calc_table_import_csv(c, TDIR "/excel.csv", "copia", 0, err, sizeof err) != 2 ||
            !calc_table_export_csv(c, "copia", TDIR "/copia.csv", ',', err, sizeof err)) { fails++; printf("FALLA  importar/exportar API: %s\n", err); }
        ok_file(TDIR "/copia.csv", "Producto,Precio,Nota\nPan; integral,1.5,\nLeche,0.99,oferta\n");
        remove(TDIR "/copia.csv");
    }

    /* sesión: funciones y memoria se guardan y se recuperan en otra instancia */
    calc_free(c);
    c = calc_new();
    calc_set_data_dir(c, TDIR);
    calc_eval(c, "func area(r)\n  return pi * r^2   # círculo\nend\nlado(a) = a^2; memo = 42; nombre = \"Ana \\\"la\\\" grande\"", NULL, NULL, 0);
    char err[300];
    total++;
    if (!calc_save_session(c, err, sizeof err)) { fails++; printf("FALLA  guardar sesión: %s\n", err); }
    calc_free(c);
    c = calc_new();
    calc_set_data_dir(c, TDIR);
    total++;
    if (calc_load_session(c, err, sizeof err) == CALC_ERROR) { fails++; printf("FALLA  cargar sesión: %s\n", err); }
    ok_val(c, "area(1) + lado(3) + memo", 3.14159265358979323846 + 9 + 42);
    ok_text(c, "nombre", "Ana \"la\" grande");
    total++;
    if (!calc_delete(c, "memo") || calc_delete(c, "memo")) { fails++; printf("FALLA  calc_delete\n"); }
    ok_err_msg(c, "memo", "no definida");
    calc_free(c);

    /* tabla periódica incluida con el programa (base de fábrica) */
    c = calc_new();
    calc_set_data_dir(c, FABRICA);
    ok_val(c, "filas(\"elementos\")", 118);
    ok_val(c, "buscar(\"elementos\", \"simbolo\", \"Fe\", \"masa\")", 55.845);
    ok_text(c, "dato(\"elementos\", 79, \"nombre\")", "Oro");
    ok_text(c, "buscar(\"elementos\", \"nombre\", \"mercurio\", \"estado\")", "líquido");
    ok_val(c, "buscar(\"elementos\", \"simbolo\", \"O\", \"masa\") * 2 + buscar(\"elementos\", \"simbolo\", \"H\", \"masa\") * 4", 15.999 * 2 + 1.008 * 4);
    ok_val(c, "n = 0\nfor z = 1 to filas(\"elementos\")\n if dato(\"elementos\", z, \"categoria\") == \"gas noble\" then n = n + 1 end\nend\nn", 6);

    /* tablas bilingües: títulos, gemelas _es, nombres en español de la 1.1, funciones en inglés */
    ok_val(c, "lookup(\"elements\", \"symbol\", \"Fe\", \"atomic mass (u)\")", 55.845);
    ok_text(c, "cell_value(\"elements\", 79, \"name\")", "Gold");          /* columna name (inglés) */
    ok_text(c, "dato(\"elementos\", 79, \"nombre\")", "Oro");                /* nombre de la 1.1 -> name_es */
    ok_text(c, "dato(\"elementos\", 79, \"nombre_en\")", "Gold");            /* nombre_en de la 1.1 -> name */
    ok_text(c, "dato(\"elementos\", 79, \"nombre (español)\")", "Oro");      /* título */
    ok_val(c, "sql(\"SELECT number FROM elements WHERE name_es = 'Oro'\")", 79);
    ok_val(c, "existe_tabla(\"alimentos\") + existe_tabla(\"foods\") + existe_tabla(\"comidas\")", 2);
    ok_val(c, "buscar(\"elementos\", \"nombre\", \"gold\", \"numero\")", 79);   /* busca también en la gemela */
    ok_val(c, "buscar(\"alimentos\", \"nombre\", \"Almonds\", \"kcal\") == buscar(\"foods\", \"food\", \"Almendras\", \"kcal\")", 1);
    ok_text(c, "dato(\"partículas\", 1, \"nombre\")", "electrón");          /* título con tilde */
    ok_val(c, "table_rows(\"foods\") == filas(\"alimentos\")", 1);
    ok_val(c, "convert(1, \"inch\", \"cm\")", 2.54);
    ok_val(c, "constant(\"Planck constant\")", 6.62607015e-34);
    ok_val(c, "rows([1, 2; 3, 4])", 2);                                      /* rows sigue siendo de matrices */
    ok_err_msg(c, "lookup(\"foods\", \"food\", \"piedra\", \"kcal\")", "no se encontró");
    {
        char b[128];
        total++;
        int col = calc_table_find_col(c, "elementos", "melting point (K)");
        calc_table_cell_lang(c, "elementos", 0, 9, b, sizeof b);   /* electronegatividad del H: 2.2, sin ceros */
        if (col < 0 || strcmp(b, "2.2") != 0 || calc_table_twin(c, "elementos", 2) < 0 || !calc_table_is_twin(c, "elementos", calc_table_twin(c, "elementos", 2))) {
            fails++;
            printf("FALLA  API de tablas bilingües (col %d, \"%s\")\n", col, b);
        }
        calc_set_language(CALC_LANG_EN);
        total++;
        calc_table_title(c, "elementos", 3, b, sizeof b);
        char n[64];
        calc_table_cell_lang(c, "elementos", 78, 2, n, sizeof n);
        if (strcmp(b, "atomic mass (u)") != 0 || strcmp(n, "Gold") != 0) { fails++; printf("FALLA  idioma inglés en tablas (\"%s\", \"%s\")\n", b, n); }
        int en_col = calc_table_lang_col(c, "elementos", 2);   /* en inglés se edita name */
        calc_set_language(CALC_LANG_ES);
        total++;
        int es_col = calc_table_lang_col(c, "elementos", 2);   /* en español, name_es */
        char h[64] = "";
        calc_table_header(c, "elementos", es_col, h, sizeof h);
        if (en_col != 2 || strcmp(h, "name_es") != 0) { fails++; printf("FALLA  calc_table_lang_col (%d, \"%s\")\n", en_col, h); }
        total++;
        calc_table_title(c, "alimentos", -1, b, sizeof b);
        calc_table_cell_lang(c, "elementos", 78, 2, n, sizeof n);
        if (strcmp(b, "alimentos") != 0 || strcmp(n, "Oro") != 0) { fails++; printf("FALLA  idioma español en tablas (\"%s\", \"%s\")\n", b, n); }
    }
    calc_free(c);
}

/* Guardar datos como / Cargar datos: memoria, funciones, matrices y estadística */
static void test_save_data(void)
{
    const char *path = TDIR "/datos_guardados.ncp";
    remove(path);
    Calc *c = calc_new();
    calc_set_data_dir(c, TDIR);
    ok_val(c, "v = 2.5\nf(x) = x^2 + v\nm = [1, 2; 3, 4]\nt = \"texto\"\nclrdat()\ndat(1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12)\n1", 1);
    char err[256];
    total++;
    if (!calc_save_session_to(c, path, 1, err, sizeof err)) { fails++; printf("FALLA  calc_save_session_to: %s\n", err); }
    calc_clear_user(c);
    ok_err_msg(c, "v", "no definida");
    ok_val(c, "count()", 0);
    total++;
    if (calc_run_file(c, path, err, sizeof err) == CALC_ERROR) { fails++; printf("FALLA  cargar datos: %s\n", err); }
    ok_val(c, "f(2)", 6.5);
    ok_val(c, "det(m)", -2);
    ok_text(c, "t", "texto");
    ok_val(c, "count()", 12);
    ok_val(c, "sum()", 78);
    calc_free(c);
    remove(path);
}

/* edición de una tabla desde la interfaz: celdas, filas nuevas, borrado y guardado */
static void test_table_edit(void)
{
    Calc *c = calc_new();
    calc_set_data_dir(c, TDIR);
    ok_val(c, "existe_tabla(\"edicion\") or crear_tabla(\"edicion\", \"nombre\", \"valor\")", 1);
    char err[256], buf[64];
    int r = calc_table_add_row(c, "edicion");
    total++;
    if (r < 0 || !calc_table_set_cell(c, "edicion", r, 0, "alfa") || !calc_table_set_cell(c, "edicion", r, 1, "6.62607015e-34") ||
        !calc_table_cell_exact(c, "edicion", r, 1, buf, sizeof buf) || strcmp(buf, "6.62607015e-34") != 0 ||
        !calc_table_save(c, err, sizeof err)) { fails++; printf("FALLA  edición de tabla: %s\n", buf); }
    calc_reload_tables(c);
    ok_val(c, "buscar(\"edicion\", \"nombre\", \"alfa\", \"valor\")", 6.62607015e-34);
    int rows = 0;
    calc_table_size(c, "edicion", &rows, NULL, err, sizeof err);
    total++;
    if (!calc_table_delete_row(c, "edicion", rows - 1) || !calc_table_save(c, err, sizeof err)) { fails++; printf("FALLA  borrar fila\n"); }
    calc_reload_tables(c);
    ok_val(c, "filas(\"edicion\")", rows - 1);
    calc_free(c);
}

/* editor de tablas: tabla nueva, columna nueva, texto forzado, coma decimal, insertar filas,
 * títulos en los dos idiomas, cambios hechos por otro programa y descartar lo cargado */
static void test_table_editor(void)
{
    Calc *c = calc_new();
    calc_set_data_dir(c, TDIR);
    char err[256] = "", buf[64];
    total++;
    if (!calc_table_create(c, "editor", " a , b ", err, sizeof err)) { fails++; printf("FALLA  calc_table_create: %s\n", err); }
    total++;
    if (calc_table_create(c, "editor", "x", err, sizeof err) || !err[0]) { fails++; printf("FALLA  crear tabla repetida\n"); }
    total++;
    if (calc_table_create(c, "mala tabla", "x", err, sizeof err)) { fails++; printf("FALLA  crear tabla con nombre inválido\n"); }
    total++;
    if (calc_table_create(c, "_interna", "x", err, sizeof err)) { fails++; printf("FALLA  crear tabla con nombre reservado\n"); }
    total++;
    if (calc_table_add_column(c, "editor", "A", err, sizeof err) >= 0) { fails++; printf("FALLA  columna repetida aceptada\n"); }
    int j = calc_table_add_column(c, "editor", "nota", err, sizeof err);
    int r0 = calc_table_insert_row(c, "editor", 99);
    int r1 = calc_table_insert_row(c, "editor", 0);   /* antes de la primera: la anterior pasa a ser la fila 1 */
    total++;
    if (j != 2 || r0 != 0 || r1 != 0 ||
        !calc_table_set_cell(c, "editor", 1, 0, "3,5") || !calc_table_set_text(c, "editor", 1, 1, "007") ||
        !calc_table_set_cell(c, "editor", 0, 2, "primera") || !calc_table_dirty(c, "editor") ||
        !calc_table_save_one(c, "editor", err, sizeof err) || calc_table_dirty(c, "editor") ||
        calc_table_changed_on_disk(c, "editor")) { fails++; printf("FALLA  editar tabla nueva: %s\n", err); }
    calc_reload_tables(c);
    ok_val(c, "dato(\"editor\", 2, \"a\")", 3.5);
    ok_text(c, "dato(\"editor\", 2, \"b\")", "007");
    ok_text(c, "dato(\"editor\", 1, \"nota\")", "primera");
    /* títulos: la tabla y una columna en los dos idiomas */
    total++;
    if (!calc_table_set_title(c, "editor", NULL, "editor de prueba", "test editor", err, sizeof err) ||
        !calc_table_set_title(c, "editor", "nota", "nota", "note", err, sizeof err)) { fails++; printf("FALLA  títulos: %s\n", err); }
    calc_reload_tables(c);
    ok_text(c, "dato(\"test editor\", 1, \"note\")", "primera");
    /* otro AmazingCalc abierto cambia la tabla: se nota y, al descartar, se lee de nuevo */
    calc_table_size(c, "editor", NULL, NULL, err, sizeof err);
    {
        Calc *c2 = calc_new();
        calc_set_data_dir(c2, TDIR);
        ok_val(c2, "borrar_fila(\"editor\", 2) + poner(\"editor\", 1, \"a\", 1) + poner(\"editor\", 1, \"b\", 2)", 4);
        ok_text(c2, "poner(\"editor\", 1, \"nota\", \"externa\")", "externa");
        calc_free(c2);
    }
    total++;
    if (!calc_table_changed_on_disk(c, "editor")) { fails++; printf("FALLA  no se notó el cambio de la tabla\n"); }
    /* quedarse con lo cargado: ese cambio deja de avisar */
    calc_table_keep_loaded(c, "editor");
    total++;
    if (calc_table_changed_on_disk(c, "editor")) { fails++; printf("FALLA  sigue avisando tras quedarse con lo cargado\n"); }
    calc_table_forget(c, "editor");
    ok_val(c, "filas(\"editor\")", 1);
    ok_text(c, "dato(\"editor\", 1, \"nota\")", "externa");
    total++;
    if (!calc_table_cell_exact(c, "editor", 0, 0, buf, sizeof buf) || strcmp(buf, "1") != 0) { fails++; printf("FALLA  tabla releída\n"); }
    calc_free(c);
}

/* ---------- migración desde la 1.1 y base de fábrica ---------- */

#define MDIR "build/test_mig"

static void put_file(const char *path, const char *text)
{
    FILE *f = fopen(path, "wb");
    if (f) { fputs(text, f); fclose(f); }
}

static int file_exists(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (f) fclose(f);
    return f != NULL;
}

static void check(int cond, const char *what);

static void copy_text(const char *from, const char *to)
{
    FILE *a = fopen(from, "rb"), *b = a ? fopen(to, "wb") : NULL;
    char buf[8192];
    size_t n;
    while (a && b && (n = fread(buf, 1, sizeof buf, a)) > 0) fwrite(buf, 1, n, b);
    if (b) fclose(b);
    if (a) fclose(a);
}

static void test_migration(void)
{
#ifdef _WIN32
    system("attrib -r /s build\\test_mig\\* >nul 2>&1 & rmdir /s /q build\\test_mig >nul 2>&1 & mkdir build\\test_mig");
#else
    if (system("rm -rf build/test_mig; mkdir -p build/test_mig") != 0) { /* se comprueba después */ }
#endif
    char err[600];
    check(calc_install_default(FABRICA "/amazingcalc.db", MDIR, err, sizeof err), "calc_install_default");
    /* carpeta de la 1.1: unidades sin cambios, constantes con un cambio y una fila nueva, una tabla
     * propia con ';' y coma decimal, sus títulos y la configuración */
    copy_text("tests/datos_1_1/unidades.csv", MDIR "/unidades.csv");
    put_file(MDIR "/constantes.csv",
             "simbolo,nombre,valor,unidad,grupo,nombre_en,grupo_en\r\n"
             "h,constante de Planck,7,J·s,Universales,Planck constant,Universal\r\n"
             "mia,mi constante,42,,Propias,my constant,Own\r\n");
    put_file(MDIR "/gastos.csv", "\xEF\xBB\xBF" "concepto;monto\r\nPan;2,5\r\nLeche;1,25\r\n");
    put_file(MDIR "/columnas.csv", "tabla,columna,titulo,titulo_en\ngastos,,mis gastos,my expenses\ngastos,monto,valor pagado,amount paid\n");
    put_file(MDIR "/ventana.ini", "x=10\nidioma=0\ntema=1\natajo.tablas=Ctrl+T\n");
    put_file(MDIR "/sesion.ncp", "memo = 5\n");

    Calc *c = calc_new();
    calc_set_data_dir(c, MDIR);
    static char rep[8192];
    int m = calc_migrate(c, rep, sizeof rep);
    check(m == 1, "calc_migrate devuelve 1");
    if (m != 1) printf("  informe: %s\n", rep);
    check(strstr(rep, "unidades.csv: sin cambios") != NULL, "informe: unidades sin cambios");
    check(strstr(rep, "constantes.csv: se conservan sus cambios en la tabla constants (1 celdas cambiadas, 1 filas nuevas") != NULL, "informe: constantes combinadas");
    check(strstr(rep, "gastos.csv: tabla propia copiada como gastos (2 filas)") != NULL, "informe: tabla propia");
    check(strstr(rep, "ventana.ini: configuración (4 valores)") != NULL, "informe: configuración");
    ok_val(c, "constante(\"h\")", 7);                       /* el cambio del usuario se conserva */
    ok_val(c, "constante(\"mia\") + constante(\"my constant\")", 84);
    ok_val(c, "constante(\"c\")", 299792458);                /* lo demás, de fábrica */
    ok_val(c, "dato(\"mis gastos\", 1, \"amount paid\") + dato(\"gastos\", 2, \"monto\")", 3.75);
    ok_val(c, "convertir(1, \"km\", \"m\")", 1000);
    char *set = calc_settings_get(c);
    check(set && strstr(set, "idioma=0\n") && strstr(set, "atajo.tablas=Ctrl+T\n") && !strstr(set, "_migracion"), "configuración en la base");
    free(set);
    check(!file_exists(MDIR "/constantes.csv") && !file_exists(MDIR "/ventana.ini") && file_exists(MDIR "/sesion.ncp"), "archivos de la 1.1 movidos (sesion.ncp se queda)");
    check(file_exists(MDIR "/respaldo-1.1/constantes.csv") && file_exists(MDIR "/respaldo-1.1/ventana.ini") &&
          file_exists(MDIR "/respaldo-1.1/LEEME.txt") && file_exists(MDIR "/respaldo-1.1/amazingcalc-antes.db"), "respaldo-1.1 completo");
    check(calc_migrate(c, rep, sizeof rep) == 0, "segunda vez: nada que migrar");
    put_file(MDIR "/nueva.csv", "a\n1\n");
    check(calc_migrate(c, rep, sizeof rep) == 0 && file_exists(MDIR "/nueva.csv"), "un .csv nuevo no se migra después");
    remove(MDIR "/nueva.csv");

    /* la configuración de las interfaces: se reemplaza entera y las claves internas no se tocan */
    check(calc_settings_put(c, "idioma=1\ntema=2\n_x=1\n", err, sizeof err), "calc_settings_put");
    set = calc_settings_get(c);
    check(set && !strcmp(set, "idioma=1\ntema=2\n"), "calc_settings_get");
    free(set);
    calc_settings_clear(c);
    set = calc_settings_get(c);
    check(set == NULL && calc_migrate(c, rep, sizeof rep) == 0, "calc_settings_clear conserva la marca de migración");
    free(set);

    /* restaurar las tablas de fábrica: las propias y la configuración se conservan */
    calc_settings_put(c, "idioma=0\n", err, sizeof err);
    ok_val(c, "poner(\"units\", 1, \"factor\", 99)", 99);
    check(calc_db_restore(c, "constantes", rep, sizeof rep) && strstr(rep, "1 tablas de fábrica: constants"), "restaurar una tabla");
    ok_val(c, "constante(\"h\")", 6.62607015e-34);
    ok_val(c, "dato(\"units\", 1, \"factor\")", 99);         /* las demás no se tocaron */
    check(!calc_db_restore(c, "gastos", rep, sizeof rep) && strstr(rep, "no es una tabla de fábrica"), "gastos no es de fábrica");
    check(calc_db_restore(c, NULL, rep, sizeof rep) && strstr(rep, "7 tablas de fábrica") && strstr(rep, "respaldos"), "restaurar todas");
    /* carpeta de las copias: se sigue usando la que ya hay; en una carpeta nueva, según el idioma */
    {
        char bk[1400];
        CalcLang antes = calc_get_language();
        calc_set_language(CALC_LANG_EN);
        check(calc_db_backup(c, bk, sizeof bk, err, sizeof err) && strstr(bk, "respaldos"), "en inglés se sigue usando respaldos");
        calc_set_language(antes);
    }
    ok_val(c, "dato(\"units\", 1, \"factor\")", 1);       /* units restaurada */
    ok_val(c, "filas(\"gastos\")", 2);
    ok_text(c, "dato(\"mis gastos\", 1, \"concepto\")", "Pan");
    set = calc_settings_get(c);
    check(set && !strcmp(set, "idioma=0\n"), "la configuración se conserva al restaurar");
    free(set);

    /* base dañada: se reemplaza entera por la de fábrica */
    calc_free(c);
    put_file(MDIR "/amazingcalc.db", "esto no es una base de datos SQLite, sólo texto que la daña por completo........................................");
    c = calc_new();
    calc_set_data_dir(c, MDIR);
    check(calc_db_restore(c, NULL, rep, sizeof rep) && strstr(rep, "dañada"), "base dañada reemplazada");
    ok_val(c, "constante(\"h\")", 6.62607015e-34);

    /* sin base: se crea a partir de la de fábrica */
    calc_free(c);
    remove(MDIR "/amazingcalc.db");
    c = calc_new();
    calc_set_data_dir(c, MDIR);
    check(calc_migrate(c, rep, sizeof rep) == 0 && file_exists(MDIR "/amazingcalc.db"), "base creada desde la de fábrica");
    ok_val(c, "filas(\"elements\")", 118);

    /* si un archivo no se puede pasar, no se toca nada */
    calc_free(c);
    remove(MDIR "/amazingcalc.db");
    put_file(MDIR "/malo.csv", "a,b\n1,2,3\n");
    put_file(MDIR "/bueno.csv", "x\n1\n");
    c = calc_new();
    calc_set_data_dir(c, MDIR);
    check(calc_migrate(c, rep, sizeof rep) == -1 && strstr(rep, "no se tocaron"), "migración fallida");
    check(file_exists(MDIR "/malo.csv") && file_exists(MDIR "/bueno.csv"), "los archivos siguen en su lugar");
    check(!file_exists(MDIR "/respaldo-1.1-2/amazingcalc-antes.db"), "sin respaldo a medias");
    ok_val(c, "existe_tabla(\"bueno\")", 0);
    calc_free(c);
}

static void ok_fmt(Calc *c, double v, const char *want)
{
    char buf[128];
    total++;
    calc_format(c, v, buf, sizeof buf);
    if (strcmp(buf, want) != 0) {
        fails++;
        printf("FALLA  formato de %.15g: obtuvo \"%s\", esperaba \"%s\"\n", v, buf, want);
    }
}

/* modos Hex, Bin, Oct y Base N: base de entrada, tamaño de palabra, complemento a dos */
static void set_int_mode(Calc *c, int base, int bits, int is_signed)
{
    calc_set_base(c, base);
    calc_set_input_base(c, base);
    calc_set_word(c, bits, is_signed);
}

static void test_integer_modes(void)
{
    Calc *c = calc_new();
    set_int_mode(c, 16, 32, 1);
    ok_text(c, "FF + 1", "100");
    ok_text(c, "A * B", "6E");
    ok_text(c, "1E3", "1E3");                 /* la E es un dígito, no un exponente */
    ok_text(c, "ff + 0x10", "10F");           /* minúsculas: número si no hay variable */
    ok_text(c, "0b1", "B1");                  /* en hexadecimal la b es un dígito */
    ok_text(c, "-1", "FFFFFFFF");             /* complemento a dos */
    ok_text(c, "~0", "FFFFFFFF");
    ok_text(c, "FFFFFFFF + 1", "0");          /* desbordamiento: vuelve a cero */
    ok_text(c, "7 / 2", "3");                 /* división entera */
    ok_text(c, "F0 & 3C | 1", "31");
    ok_text(c, "1 << 4", "10");
    ok_text(c, "xor(FF, F)", "F0");
    ok_val(c, "FFFFFFFF", -1);                /* con signo: el valor es -1 */
    ok_text(c, "x = 10; x", "10");            /* las variables siguen funcionando */
    ok_text(c, "ans + 1", "11");
    calc_set_word(c, 32, 0);
    ok_val(c, "FFFFFFFF", 4294967295.0);      /* sin signo */
    set_int_mode(c, 16, 8, 1);
    ok_text(c, "7F + 1", "80");
    ok_val(c, "7F + 1", -128);
    set_int_mode(c, 2, 16, 1);
    ok_text(c, "1010 + 1", "1011");
    ok_err_msg(c, "102", "no es válido en base 2");
    ok_err_msg(c, "1.5", "decimales");
    set_int_mode(c, 8, 16, 1);
    ok_text(c, "777 + 1", "1000");
    set_int_mode(c, 36, 64, 1);
    ok_val(c, "CALC98", 743385932);
    set_int_mode(c, 10, 0, 1);                /* de vuelta al modo decimal */
    ok_val(c, "7 / 2", 3.5);
    ok_err(c, "FF");
    /* una función escrita en modo hexadecimal usa esa base: 10 es dieciséis */
    set_int_mode(c, 16, 32, 1);
    ok_text(c, "f(x) = x + 10; f(0)", "10");
    calc_set_base(c, 10);
    ok_text(c, "f(0)", "16");
    calc_free(c);
}

static void test_display_modes(void)
{
    Calc *c = calc_new();
    /* literales: valen en cualquier modo */
    ok_val(c, "12°30'15\"", 12 + 30 / 60.0 + 15 / 3600.0);
    ok_val(c, "12° 30′ 15″", 12 + 30 / 60.0 + 15 / 3600.0);
    ok_val(c, "-0°30'", -0.5);
    ok_val(c, "dms(-12, 30)", -12.5);
    ok_val(c, "1:30", 1.5);
    ok_val(c, "1:30:36", 1.51);
    ok_val(c, "hms(2, 15)", 2.25);
    ok_val(c, "5' 7\"", 67);
    ok_val(c, "5' 7 1/2\"", 67.5);
    ok_val(c, "5'", 60);
    ok_val(c, "7 1/2\" + 1/4\"", 7.75);
    ok_val(c, "192.168.1.10", 3232235786.0);
    ok_val(c, "ip(10, 0, 0, 1)", 167772161.0);
    ok_val(c, "3.25 + 1", 4.25);                      /* los decimales siguen igual */
    ok_err(c, "7 2\"");
    ok_err(c, "ip(256, 0, 0, 1)");
    ok_err(c, "192.168.1.300");
    /* 30° pasa a la unidad de ángulo actual */
    calc_set_angle(c, ANG_RAD);
    ok_val(c, "sin(30°)", 0.5);
    ok_val(c, "180°", 3.14159265358979323846);
    calc_set_angle(c, ANG_DEG);
    ok_val(c, "sin(30°)", 0.5);
    /* romanos */
    ok_text(c, "romano(1994)", "MCMXCIV");
    ok_val(c, "romano(\"MMXXVI\")", 2026);
    ok_err(c, "romano(\"IIII\")");
    ok_err(c, "romano(4000)");
    ok_err(c, "XIV");                                 /* sólo en modo romano */

    calc_set_display(c, DISP_DMS);
    ok_text(c, "12°30'15\" + 0°45'", "13°15'15\"");
    ok_text(c, "-12.5", "-12°30'0\"");
    ok_text(c, "10.123456", "10°7'24.44\"");
    calc_set_angle(c, ANG_RAD);
    ok_text(c, "pi / 4", "45°0'0\"");
    calc_set_angle(c, ANG_DEG);
    calc_set_display(c, DISP_HMS);
    ok_text(c, "1:45 + 2:30:30", "4:15:30");
    ok_text(c, "0:00:01.5", "0:00:01.5");
    ok_text(c, "26:00 - 1:30", "24:30:00");
    calc_set_display(c, DISP_FTIN);
    ok_text(c, "5' 7\" + 3 1/4\"", "5' 10 1/4\"");
    ok_text(c, "6\" / 4", "1 1/2\"");
    ok_text(c, "-10\"", "-10\"");
    ok_text(c, "12\"", "1' 0\"");
    calc_set_display(c, DISP_ROMAN);
    ok_text(c, "XIV + MMX", "MMXXIV");
    ok_text(c, "5000", "5000");                       /* fuera de rango: normal */
    ok_text(c, "X / 4", "2.5");
    ok_text(c, "IV = 3; IV * 2", "VI");               /* una variable gana al número romano */
    calc_set_display(c, DISP_IP);
    ok_text(c, "192.168.1.10 + 5", "192.168.1.15");
    ok_text(c, "192.168.1.77 & ip(255, 255, 255, 0)", "192.168.1.0");
    calc_set_display(c, DISP_NORMAL);
    ok_text(c, "1:30", "1.5");
    calc_free(c);
}

static void test_fractions_stats_finance(void)
{
    Calc *c = calc_new();
    /* fracciones */
    ok_val(c, "1 1/2 + 1/4", 1.75);
    ok_val(c, "-2 3/4", -2.75);
    ok_err(c, "1 3");                                 /* dos números seguidos siguen siendo un error */
    calc_set_display(c, DISP_FRAC);
    ok_text(c, "1/3 + 1/6", "1/2");
    ok_text(c, "1 1/2 + 1/4", "1 3/4");
    ok_text(c, "-7/4", "-1 3/4");
    ok_text(c, "0.1 + 0.2", "3/10");
    ok_text(c, "5", "5");
    ok_text(c, "pi", "3.14159265359");               /* no es una fracción: decimal */
    calc_set_fraction(c, 10000, 0);
    ok_text(c, "1 1/2 + 1/4", "7/4");
    calc_set_fraction(c, 8, 1);
    ok_text(c, "1/9", "0.111111111111");             /* el denominador pasa del máximo */
    calc_set_display(c, DISP_NORMAL);

    /* estadística: registro de datos */
    ok_val(c, "dat(2, 4, 4, 4)", 4);
    ok_val(c, "dat(5, 5, 7, 9)", 8);
    total++;
    if (calc_stat_count(c) != 8) { fails++; printf("FALLO calc_stat_count\n"); }
    ok_val(c, "count()", 8);
    ok_val(c, "sum()", 40);
    ok_val(c, "sumsq()", 232);
    ok_val(c, "avg()", 5);
    ok_val(c, "stdevp()", 2);
    ok_val(c, "varp()", 4);
    ok_val(c, "var()", 32.0 / 7);
    ok_val(c, "median()", 4.5);
    ok_val(c, "min() + max()", 11);
    ok_val(c, "avg(1, 2, 3)", 2);                     /* con argumentos no usa el registro */
    ok_val(c, "geomean(1, 4)", 2);
    ok_val(c, "clrdat()", 0);
    ok_err(c, "avg()");
    ok_err(c, "stdev(5)");

    /* finanzas (valores de referencia de una hoja de cálculo) */
    ok_val(c, "round(pmt(0.05/12, 360, 200000), 2)", -1073.64);
    ok_val(c, "round(fv(0.06/12, 120, -100), 2)", 16387.93);
    ok_val(c, "round(pv(0.08/12, 240, -500), 2)", 59777.15);
    ok_val(c, "round(nper(0.01, -100, 1000), 4)", 10.5886);
    ok_val(c, "round(rate(48, -200, 8000), 6)", 0.007701);
    ok_val(c, "pmt(0, 10, 1000)", -100);
    ok_val(c, "round(pmt(0.01, 12, 1000, 0, 1), 4)", -87.9691);   /* = pago al final / 1.01 */
    ok_err(c, "pmt(0.01, 12, 1000, 0, 2)");
    ok_err(c, "nper(0.1, -50, 1000)");                /* el pago no cubre el interés */

    /* flujos de caja, depreciación y préstamos (ejemplos de la ayuda de las hojas de cálculo) */
    ok_val(c, "round(pvcf(0.1, -10000, 3000, 4200, 6800), 2)", 1188.44);   /* = VNA / NPV de Excel */
    ok_val(c, "round(npv(0.1, -10000, 3000, 4200, 6800), 2)", 1307.29);   /* f0 sin descontar */
    ok_val(c, "npv(0, -100, 60, 60)", 20);
    ok_val(c, "round(irr(-70000, 12000, 15000, 18000, 21000), 6)", -0.021245);
    ok_val(c, "round(irr(-70000, 12000, 15000, 18000, 21000, 26000), 6)", 0.086631);
    ok_val(c, "round(npv(irr(-100, 30, 40, 50, 20), -100, 30, 40, 50, 20), 9)", 0);
    ok_val(c, "round(irr(-1000, 3000, -2100), 6)", 0.112702);           /* dos tasas (11 % y 89 %): la más cercana a 10 % */
    ok_err(c, "irr(100, 200)");                                           /* sin flujos negativos */
    ok_val(c, "round(mirr(0.1, 0.12, -120000, 39000, 30000, 21000, 37000, 46000), 6)", 0.126094);
    ok_val(c, "payback(-1000, 300, 400, 500)", 2.6);
    ok_val(c, "round(dpayback(0.1, -1000, 500, 500, 500), 4)", 2.352);
    ok_err(c, "payback(-1000, 100, 100)");
    ok_val(c, "dat(-10000, 3000, 4200, 6800)", 4);                         /* flujos desde el registro */
    ok_val(c, "round(npv(0.1), 2)", 1307.29);
    ok_val(c, "round(pvcf(0.1), 2)", 1188.44);
    ok_val(c, "round(irr(), 6)", 0.163406);
    ok_val(c, "clrdat()", 0);
    ok_err(c, "irr()");
    ok_val(c, "sln(30000, 7500, 10)", 2250);
    ok_val(c, "sld(30000, 7500, 10)", 2250);
    ok_val(c, "round(syd(30000, 7500, 10, 1), 2)", 4090.91);
    ok_val(c, "round(syd(30000, 7500, 10, 10), 2)", 409.09);
    ok_val(c, "round(ddb(2400, 300, 10*365, 1), 2)", 1.32);
    ok_val(c, "ddb(2400, 300, 120, 1)", 40);
    ok_val(c, "ddb(2400, 300, 10, 1)", 480);
    ok_val(c, "ddb(2400, 300, 10, 2, 1.5)", 306);
    ok_val(c, "round(ddb(2400, 300, 10, 10), 2)", 22.12);
    ok_err(c, "ddb(2400, 300, 10, 11)");
    ok_val(c, "round(db(1000000, 100000, 6, 1, 7), 2)", 186083.33);
    ok_val(c, "round(db(1000000, 100000, 6, 2, 7), 2)", 259639.42);
    ok_val(c, "round(db(1000000, 100000, 6, 7, 7), 2)", 15845.10);
    ok_val(c, "round(ipmt(0.1/12, 1, 36, 8000), 2)", -66.67);
    ok_val(c, "round(ipmt(0.1, 3, 3, 8000), 2)", -292.45);
    ok_val(c, "round(ppmt(0.1/12, 1, 24, 2000), 2)", -75.62);
    ok_val(c, "round(ppmt(0.08, 10, 10, 200000), 2)", -27598.05);
    ok_val(c, "round(ipmt(0.1, 2, 3, 8000) + ppmt(0.1, 2, 3, 8000) - pmt(0.1, 3, 8000), 9)", 0);
    ok_val(c, "ipmt(0.1, 1, 3, 8000, 0, 1)", 0);
    ok_val(c, "round(cumipmt(0.09/12, 360, 125000, 13, 24), 2)", -11135.23);
    ok_val(c, "round(cumipmt(0.09/12, 360, 125000, 1, 1), 2)", -937.5);
    ok_val(c, "round(cumprinc(0.09/12, 360, 125000, 13, 24), 4)", -934.1071);
    ok_val(c, "round(effect(0.0525, 4), 6)", 0.053543);
    ok_val(c, "round(nominal(0.053543, 4), 6)", 0.0525);
    ok_val(c, "round(rri(96, 10000, 11000), 7)", 0.0009933);
    ok_val(c, "round(pduration(0.025, 2000, 2200), 2)", 3.86);
    calc_free(c);
}

static void test_complex_matrix(void)
{
    Calc *c = calc_new();
    calc_set_print(c, capture, NULL);
    /* complejos con cplx(): valen en cualquier modo */
    ok_text(c, "cplx(3, 4) * cplx(1, -2)", "11-2i");
    ok_val(c, "abs(cplx(3, 4))", 5);
    ok_val(c, "cplx(0, 1)^2", -1);                     /* potencia entera exacta */
    ok_val(c, "exp(cplx(0, pi))", -1);                 /* sin el resto 1.2e-16i */
    ok_text(c, "conj(cplx(1, 2))", "1-2i");
    ok_val(c, "real(cplx(3, 4)) + imag(cplx(3, 4))", 7);
    ok_val(c, "arg(cplx(0, 1))", 90);                  /* en la unidad de ángulo actual */
    ok_text(c, "polar(2, 90)", "2i");
    ok_text(c, "type(cplx(1, 1))", calc_tr("complejo"));
    ok_err(c, "sqrt(-4)");                             /* fuera del modo complejo, error */
    ok_err(c, "cplx(1, 1) < 2");
    ok_err(c, "3i");
    total++;
    {   /* calc_eval no da un real para un complejo */
        cnum v; char err[128];
        if (calc_eval(c, "cplx(1, 1)", &v, err, sizeof err) != CALC_TEXT) { fails++; printf("FALLO calc_eval complejo\n"); }
    }
    calc_set_complex(c, 1);
    ok_text(c, "(3+4i) * (1-2i)", "11-2i");
    ok_text(c, "sqrt(-4)", "2i");
    ok_text(c, "i * i", "-1");
    ok_text(c, "ln(-1)", "3.14159265359i");
    ok_text(c, "(1+2i) / (3-4i)", "-0.2+0.4i");
    ok_text(c, "-(2-3i)", "-2+3i");
    ok_text(c, "i = 5; 2i + i", "5+2i");               /* la variable i gana a la unidad imaginaria */
    ok_text(c, "ans", "5+2i");
    calc_set_complex(c, 0);

    /* matrices */
    ok_text(c, "[1, 2; 3, 4] * [5; 6]", "[17; 39]");
    ok_val(c, "det([1, 2; 3, 4])", -2);
    ok_val(c, "det([2, 0, 1; 1, 3, 2; 1, 1, 2])", 6);
    ok_text(c, "inv([4, 7; 2, 6])", "[0.6, -0.7; -0.2, 0.4]");
    ok_text(c, "solve([2, 1; 1, 3], [3; 5])", "[0.8; 1.4]");
    ok_text(c, "[1, 2; 3, 4]^2", "[7, 10; 15, 22]");
    ok_text(c, "[1, 2; 3, 4] ^ -1", "[-2, 1; 1.5, -0.5]");
    ok_text(c, "trans([1, 2, 3])", "[1; 2; 3]");
    ok_text(c, "2 * [1, 2] - [1, 1]", "[1, 3]");
    ok_text(c, "[2, 4] / 2", "[1, 2]");
    ok_text(c, "ident(2)", "[1, 0; 0, 1]");
    ok_text(c, "cross([1, 0, 0], [0, 1, 0])", "[0, 0, 1]");
    ok_val(c, "dot([1, 2, 3], [4, 5, 6])", 32);
    ok_val(c, "trace([1, 2; 3, 4])", 5);
    ok_val(c, "rows(zeros(2, 3)) * 10 + cols(zeros(2, 3))", 23);
    ok_val(c, "[1, 2] == [1, 2]", 1);
    ok_val(c, "A = [1, 2; 3, 4]; A[2, 1]", 3);
    ok_val(c, "v = [5, 6, 7]; v[3]", 7);
    ok_text(c, "B = zeros(2, 2); B[1, 2] = 5; B", "[0, 5; 0, 0]");
    ok_text(c, "x = [1, 2]; y = x; y[1] = 9; x", "[1, 2]");   /* copia al escribir */
    ok_text(c, "y", "[9, 2]");
    ok_print(c, "func llenar(n)\n m = zeros(n, n)\n for k = 1 to n\n  m[k, k] = k\n end\n return m\nend\nprint(llenar(3))",
             "[1, 0, 0; 0, 2, 0; 0, 0, 3]|");   /* capture separa cada print con | */
    ok_err(c, "[1, 2; 3]");
    ok_err(c, "[1, 2] + [1, 2, 3]");
    ok_err(c, "[1, 2] * [3, 4]");
    ok_err(c, "inv([1, 2; 2, 4])");                    /* singular */
    ok_err(c, "A[3, 1]");
    ok_err(c, "A[1]");
    ok_err(c, "sqrt([4])");
    ok_err(c, "[cplx(1, 1)]");
    total++;
    {
        int r, k; cnum d[4];
        if (!calc_get_matrix(c, "A", &r, &k, d, 4) || r != 2 || k != 2 || d[3] != 4) { fails++; printf("FALLO calc_get_matrix\n"); }
    }
    calc_free(c);
}


#define CDIR "build/test_mon"

/* monedas: tabla de fábrica nueva en una base anterior, divisa() y la actualización de tasas */
static void test_currency(void)
{
#ifdef _WIN32
    system("attrib -r /s build\\test_mon\\* >nul 2>&1 & rmdir /s /q build\\test_mon >nul 2>&1 & mkdir build\\test_mon");
#else
    if (system("rm -rf build/test_mon; mkdir -p build/test_mon") != 0) { /* se comprueba después */ }
#endif
    char err[600];
    static char rep[2048];
    check(calc_install_default(FABRICA "/amazingcalc.db", CDIR, err, sizeof err), "monedas: base de fábrica");
    Calc *c = calc_new();
    calc_set_data_dir(c, CDIR);
    const char *src[] = { "datos/fuente/_titles.csv", "datos/fuente/units.csv" };
    check(calc_db_create(c, src, 2, err, sizeof err), "monedas: base de una versión anterior, sin la tabla");
    ok_err(c, "divisa(1, \"USD\", \"EUR\")");
    calc_migrate(c, rep, sizeof rep);
    check(calc_currency_count(c) > 200, "la tabla de monedas de fábrica llega a la base del usuario");
    ok_val(c, "convertir(1, \"km\", \"m\")", 1000);          /* las tablas que había no se tocan */
    ok_val(c, "filas(\"monedas\") > 200", 1);                /* con sus títulos */
    ok_val(c, "divisa(250, \"usd\", \"US Dollar\")", 250);
    ok_val(c, "currency(1, \"EUR\", \"EUR\")", 1);
    ok_err_msg(c, "divisa(1, \"ZZZ\", \"USD\")", "moneda desconocida");
    ok_err_msg(c, "divisa = 3", "");
    /* actualización: fawazahmed0 y la TRM vigente en la fecha de las tasas */
    const char *usd = "{\n\t\"date\": \"2026-12-20\",\n\t\"usd\": {\n\t\t\"eur\": 0.5,\n\t\t\"cop\": 4000,\n"
                      "\t\t\"usd\": 1,\n\t\t\"xyz\": 3,\n\t\t\"jpy\": 1.5e2\n\t}\n}";
    const char *trm = "[{\"valor\":\"3900.5\",\"unidad\":\"COP\",\"vigenciadesde\":\"2026-12-21T00:00:00.000\"},"
                      "{\"valor\":\"3800\",\"unidad\":\"COP\",\"vigenciadesde\":\"2026-12-19T00:00:00.000\"},"
                      "{\"valor\":\"3700\",\"unidad\":\"COP\",\"vigenciadesde\":\"2026-12-18T00:00:00.000\"}]";
    check(calc_currency_update(c, usd, trm, "prueba", rep, sizeof rep) == 3 && strstr(rep, "2026-12-19"), "calc_currency_update");
    ok_val(c, "divisa(10, \"EUR\", \"USD\")", 20);
    ok_val(c, "divisa(1, \"USD\", \"COP\")", 3800);
    ok_val(c, "divisa(3800, \"Peso colombiano\", \"euro\")", 0.5);
    ok_val(c, "divisa(1, \"dólar estadounidense\", \"JPY\")", 150);
    {
        CalcCurrency cc;
        int found = 0;
        for (int i = 0; i < calc_currency_count(c); i++)
            if (calc_currency_info(c, i, &cc) && !strcmp(cc.code, "COP"))
                found = !strcmp(cc.date, "2026-12-19") && !strcmp(cc.source, "TRM") && cc.per_usd == 3800;
        check(found, "COP con la TRM, su fecha y su fuente");
    }
    check(calc_currency_update(c, "{\"date\": \"ayer\"}", NULL, "prueba", rep, sizeof rep) == -1, "respuesta inválida");
    check(calc_currency_update(c, "{\"date\": \"2026-12-20\", \"usd\": {\"xyz\": 1}}", NULL, "prueba", rep, sizeof rep) == -1,
          "respuesta sin monedas de la tabla");
    {
        double r;
        total++;
        if (!calc_currency_convert(c, 1, "EUR", "JPY", &r, err, sizeof err) || fabs(r - 300) > 1e-9) { fails++; printf("FALLA  calc_currency_convert\n"); }
    }
    calc_free(c);
    c = calc_new();                                           /* las tasas quedaron en la base */
    calc_set_data_dir(c, CDIR);
    ok_val(c, "divisa(1, \"USD\", \"EUR\")", 0.5);
    calc_free(c);
}

static void test_units(void)
{
    Calc *c = calc_new();
    calc_set_data_dir(c, FABRICA);
    ok_val(c, "convertir(1, \"km\", \"m\")", 1000);
    {   /* los mensajes nombran la función en el idioma elegido */
        CalcLang antes = calc_get_language();
        for (int en = 0; en < 2; en++) {
            char e[300];
            double r;
            calc_set_language(en ? CALC_LANG_EN : CALC_LANG_ES);
            ok_err_msg(c, "lookup(\"elements\", \"symbol\", \"Zz\", \"mass\")", en ? "lookup: " : "buscar: ");
            ok_err_msg(c, "crear_tabla(\"a/b\", \"x\")", en ? "create_table: " : "crear_tabla: ");
            total++;
            if (calc_convert(c, 1, "km", "xyz", &r, e, sizeof e) || strncmp(e, en ? "convert: " : "convertir: ", en ? 9 : 11)) {
                fails++; printf("FALLA  mensaje de calc_convert: %s\n", e);
            }
        }
        calc_set_language(antes);
    }
    ok_val(c, "convertir(1, \"mi\", \"km\")", 1.609344);
    ok_val(c, "convertir(12, \"in\", \"ft\")", 1);
    ok_val(c, "convertir(100, \"°C\", \"°F\")", 212);
    ok_val(c, "convertir(32, \"F\", \"C\")", 0);            /* nombres alternativos */
    ok_val(c, "convertir(0, \"°C\", \"K\")", 273.15);
    ok_val(c, "convertir(1, \"lb\", \"kg\")", 0.45359237);
    ok_val(c, "convertir(1, \"atm\", \"Pa\")", 101325);
    ok_val(c, "convertir(1, \"kWh\", \"kcal\")", 3600000.0 / 4184.0);
    ok_val(c, "convertir(1, \"m2\", \"cm²\")", 10000);
    ok_val(c, "convertir(180, \"°\", \"rad\")", 3.14159265358979323846);
    ok_val(c, "convertir(1, \"GiB\", \"MiB\")", 1024);
    ok_val(c, "convertir(1, \"galón estadounidense\", \"L\")", 3.785411784);
    /* unidades recíprocas (factor negativo), magnitudes nuevas y monedas con tasa fija */
    ok_val(c, "convertir(8, \"L/100km\", \"km/L\")", 12.5);
    ok_val(c, "convertir(12.5, \"km/L\", \"l/100km\")", 8);
    ok_val(c, "convertir(10, \"L/100km\", \"mpg\")", 100 / (1.609344 / 3.785411784) / 10);
    ok_err_msg(c, "convertir(0, \"L/100km\", \"mpg\")", "recíproca");
    ok_val(c, "convertir(1, \"g/cm3\", \"kg/m³\")", 1000);
    ok_val(c, "convertir(1, \"cP\", \"Pa·s\")", 0.001);
    ok_val(c, "convertir(1, \"m³/h\", \"L/h\")", 1000);
    ok_val(c, "convertir(166.386, \"ESP\", \"EUR\")", 1);
    /* constantes físicas */
    ok_val(c, "constante(\"c\")", 299792458);
    ok_val(c, "constante(\"Constante de Planck\")", 6.62607015e-34);
    ok_err_msg(c, "constante(\"H\")", "constante desconocida");
    {
        cnum k;
        char e2[256];
        total++;
        if (!calc_constant(c, "k", &k, e2, sizeof e2) || k != 1.380649e-23) { fails++; printf("FALLA  calc_constant k\n"); }
    }
    ok_err_msg(c, "convertir(1, \"km\", \"kg\")", "magnitudes distintas");
    ok_err_msg(c, "convertir(1, \"zz\", \"m\")", "unidad desconocida");
    cnum v;
    char err[256];
    total++;
    if (!calc_convert(c, 1, "h", "s", &v, err, sizeof err) || v != 3600) {
        fails++;
        printf("FALLA  calc_convert h->s\n");
    }
    total++;
    if (calc_convert(c, 1, "h", "m", &v, err, sizeof err) || !strstr(err, "distintas")) {
        fails++;
        printf("FALLA  calc_convert debía fallar: %s\n", err);
    }
    calc_free(c);
}

/* x de la pila RPN como texto */
static void ok_rpn(Calc *c, int level, const char *want)
{
    char out[256];
    total++;
    if (!calc_rpn_get(c, level, out, sizeof out) || strcmp(out, want) != 0) {
        fails++;
        printf("FALLA  pila RPN nivel %d: obtuvo \"%s\", esperaba \"%s\"\n", level, out, want);
    }
}

static void check(int cond, const char *what)
{
    total++;
    if (!cond) { fails++; printf("FALLA  %s\n", what); }
}

static void test_dates_graphs(void)
{
    Calc *c = calc_new();
    char err[256];
    CalcDateDiff d;
    /* el ejemplo de la versión 1.1: 3 meses, 3 semanas y 4 días; 117 días */
    calc_date_diff(2026, 8, 20, 2026, 12, 15, &d);
    check(d.sign == 1 && d.years == 0 && d.months == 3 && d.weeks == 3 && d.days == 4 && d.total == 117, "fechas: ejemplo");
    calc_date_diff(2026, 12, 15, 2026, 8, 20, &d);
    check(d.sign == -1 && d.months == 3 && d.weeks == 3 && d.days == 4 && d.total == 117, "fechas: al revés");
    calc_date_diff(2026, 1, 31, 2026, 2, 28, &d);
    check(d.months == 1 && d.weeks == 0 && d.days == 0 && d.total == 28, "fechas: fin de mes");
    calc_date_diff(2024, 2, 29, 2025, 2, 28, &d);
    check(d.years == 1 && d.months == 0 && d.days == 0 && d.total == 365, "fechas: 29 de febrero");
    calc_date_diff(2000, 1, 1, 2026, 12, 15, &d);
    check(d.years == 26 && d.months == 11 && d.weeks == 2 && d.days == 0 && d.total == 9845, "fechas: años");
    calc_date_diff(2026, 5, 5, 2026, 5, 5, &d);
    check(d.total == 0 && d.months == 0 && d.days == 0, "fechas: el mismo día");
    int y, m, dd;
    check(calc_date_weekday(2026, 8, 20) == 3 && calc_date_weekday(2026, 12, 15) == 1, "fechas: día de la semana");
    check(calc_date_to_days(1970, 1, 1) == 0 && calc_date_to_days(2000, 3, 1) == 11017, "fechas: número de día");
    calc_date_from_days(calc_date_to_days(1, 1, 1), &y, &m, &dd);
    check(y == 1 && m == 1 && dd == 1, "fechas: año 1");
    check(calc_date_add(2026, 1, 31, 1, CALC_DATE_MONTHS, &y, &m, &dd) && y == 2026 && m == 2 && dd == 28, "fechas: sumar un mes");
    check(calc_date_add(2026, 12, 15, -117, CALC_DATE_DAYS, &y, &m, &dd) && m == 8 && dd == 20, "fechas: restar días");
    check(!calc_date_add(9999, 12, 31, 1, CALC_DATE_DAYS, &y, &m, &dd), "fechas: después del 9999");
    check(calc_date_parse("20/08/2026", &y, &m, &dd) && y == 2026 && m == 8 && dd == 20, "fechas: dd/mm/aaaa");
    check(calc_date_parse(" 2026-08-20 ", &y, &m, &dd) && dd == 20, "fechas: aaaa-mm-dd");
    check(!calc_date_parse("31/02/2026", &y, &m, &dd) && !calc_date_parse("2026/08-20", &y, &m, &dd) &&
          !calc_date_parse("20/8/26", &y, &m, &dd), "fechas: inválidas");
    ok_val(c, "dias_entre(\"2026-08-20\", \"15/12/2026\")", 117);
    ok_val(c, "days_between(\"2026-12-15\", \"2026-08-20\")", -117);
    ok_text(c, "sumar_dias(\"2026-08-20\", 117)", "2026-12-15");
    ok_text(c, "sumar_meses(\"2026-01-31\", 1)", "2026-02-28");
    ok_val(c, "dia_semana(\"2026-12-15\")", 2);
    ok_err(c, "dias_entre(2026, \"2026-08-20\")");
    ok_err(c, "sumar_dias(\"2026-02-30\", 1)");
    ok_err(c, "hoy = 3");   /* nombre de función */

    /* funciones de una variable para las gráficas */
    cnum yv;
    CalcFn *f = calc_fn_compile(c, "2*sin(x - pi/4) + 1", ANG_RAD, err, sizeof err);
    check(f && calc_fn_eval(c, f, 3 * 3.14159265358979323846 / 4, &yv) && fabs(yv - 3) < 1e-12, "gráfica: radianes");
    calc_fn_free(f);
    f = calc_fn_compile(c, "sin(x)", ANG_DEG, err, sizeof err);
    check(f && calc_fn_eval(c, f, 90, &yv) && fabs(yv - 1) < 1e-12, "gráfica: grados");
    calc_fn_free(f);
    f = calc_fn_compile(c, "ln(x)", ANG_RAD, err, sizeof err);
    check(f && !calc_fn_eval(c, f, -1, &yv) && calc_fn_eval(c, f, 1, &yv) && yv == 0, "gráfica: sin valor");
    calc_fn_free(f);
    f = calc_fn_compile(c, "tan(x)", ANG_DEG, err, sizeof err);
    check(f && !calc_fn_eval(c, f, 90, &yv), "gráfica: tan(90°)");
    calc_fn_free(f);
    ok_val(c, "x = 7", 7);
    calc_eval(c, "g(t) = t^2", NULL, err, sizeof err);
    f = calc_fn_compile(c, "g(x) + 1", ANG_RAD, err, sizeof err);
    check(f && calc_fn_eval(c, f, 3, &yv) && yv == 10, "gráfica: función del usuario");
    calc_fn_free(f);
    ok_val(c, "x", 7);   /* la x de la gráfica no toca la variable x */
    check(!calc_fn_compile(c, "y = sin(x)", ANG_RAD, err, sizeof err) && err[0], "gráfica: asignación");
    check(!calc_fn_compile(c, "sin(x", ANG_RAD, err, sizeof err) && err[0], "gráfica: error de sintaxis");
    check(!calc_fn_compile(c, "", ANG_RAD, err, sizeof err), "gráfica: vacía");
    f = calc_fn_compile(c, "r(x) = 1", ANG_RAD, err, sizeof err);
    check(!f, "gráfica: definición");
    f = calc_fn_compile(c, "loop(x)", ANG_RAD, err, sizeof err);
    calc_eval(c, "loop(n) = loop(n)", NULL, err, sizeof err);
    check(f && !calc_fn_eval(c, f, 1, &yv), "gráfica: recursión infinita");
    calc_fn_free(f);
    calc_set_word(c, 32, 1);   /* modo entero de la calculadora: la gráfica sigue en decimal */
    f = calc_fn_compile(c, "2*sin(x - pi/4) + 1", ANG_RAD, err, sizeof err);
    check(f && calc_fn_eval(c, f, 3 * 3.14159265358979323846 / 4, &yv) && fabs(yv - 3) < 1e-12, "gráfica: modo entero");
    calc_fn_free(f);
    int sg; check(calc_get_word(c, &sg) == 32 && sg, "gráfica: el modo entero sigue igual");
    calc_set_word(c, 0, 0);
    calc_free(c);
}

static void test_logic(void)
{
    Calc *c = calc_new();
    char err[256];
    /* como se introduce */
    calc_set_as_entered(c, 1);
    ok_val(c, "1 + 2 * 3", 9);
    ok_val(c, "1 + (2 * 3)", 7);
    ok_val(c, "2 + 3 ^ 2", 25);
    ok_val(c, "10 - 2 - 3", 5);
    ok_val(c, "5 * -3 + 1", -14);
    ok_val(c, "250 + 12% * 2", 560);
    ok_val(c, "100 / 4 * 2", 50);
    ok_val(c, "1 + 2pi * 0", 0);
    ok_val(c, "sqrt(1 + 3 * 4)", 4);
    ok_val(c, "1 + 2 * 3 == 9", 1);
    calc_set_as_entered(c, 0);
    ok_val(c, "1 + 2 * 3", 7);
    calc_eval(c, "f(x) = x + 2*3", NULL, err, sizeof err);
    calc_set_as_entered(c, 1);
    ok_val(c, "f(1)", 7);   /* la función se definió con prioridad normal */
    calc_set_as_entered(c, 0);

    /* RPN: 3 Enter 2 Enter 1 + × = 9 */
    total++;
    if (calc_rpn_push(c, "3", err, sizeof err) != CALC_VALUE || calc_rpn_push(c, "2", err, sizeof err) != CALC_VALUE ||
        calc_rpn_push(c, "1", err, sizeof err) != CALC_VALUE) { fails++; printf("FALLA  rpn push: %s\n", err); }
    calc_rpn_apply(c, "y + x", 2, 2, err, sizeof err);
    calc_rpn_apply(c, "y * x", 2, 2, err, sizeof err);
    ok_rpn(c, 0, "9");
    total++; if (calc_rpn_depth(c) != 1) { fails++; printf("FALLA  rpn profundidad %d\n", calc_rpn_depth(c)); }
    ok_val(c, "ans", 9);
    /* último x, intercambio, rotación */
    calc_rpn_cmd(c, RPN_LASTX);
    ok_rpn(c, 0, "3");
    calc_rpn_cmd(c, RPN_SWAP);
    ok_rpn(c, 0, "9");
    ok_rpn(c, 1, "3");
    calc_rpn_push(c, "100", err, sizeof err);
    calc_rpn_cmd(c, RPN_ROLL_DOWN);   /* 100 al fondo: 100 3 9 */
    ok_rpn(c, 0, "9");
    ok_rpn(c, 2, "100");
    calc_rpn_cmd(c, RPN_ROLL_UP);     /* vuelve: 3 9 100 */
    ok_rpn(c, 0, "100");
    /* porcentaje: y queda */
    calc_rpn_cmd(c, RPN_CLEAR);
    calc_rpn_push(c, "250", err, sizeof err);
    calc_rpn_push(c, "12", err, sizeof err);
    calc_rpn_apply(c, "y*x/100", 2, 1, err, sizeof err);
    ok_rpn(c, 0, "30");
    ok_rpn(c, 1, "250");
    calc_rpn_apply(c, "y + x", 2, 2, err, sizeof err);
    ok_rpn(c, 0, "280");
    /* funciones y error sin cambiar la pila */
    calc_rpn_apply(c, "cos(x)", 1, 1, err, sizeof err);
    calc_rpn_cmd(c, RPN_DROP);
    total++;
    if (calc_rpn_apply(c, "y + x", 2, 2, err, sizeof err) != CALC_ERROR || calc_rpn_depth(c) != 0) { fails++; printf("FALLA  rpn sin valores\n"); }
    calc_rpn_push(c, "[1, 2; 3, 4]", err, sizeof err);
    calc_rpn_apply(c, "det(x)", 1, 1, err, sizeof err);
    ok_rpn(c, 0, "-2");
    /* memorias: STO y M+ con la variable */
    calc_rpn_store(c, "mem3", 0, err, sizeof err);
    calc_rpn_store(c, "mem3", 1, err, sizeof err);
    ok_val(c, "mem3", -4);
    /* una variable x del usuario no se confunde con x de la pila */
    ok_val(c, "x = 1000", 1000);
    calc_rpn_push(c, "5", err, sizeof err);
    calc_rpn_apply(c, "x^2", 1, 1, err, sizeof err);
    ok_rpn(c, 0, "25");
    ok_val(c, "x", 1000);
    /* 32 niveles: el del fondo se pierde */
    calc_rpn_cmd(c, RPN_CLEAR);
    for (int i = 1; i <= 40; i++) { char s[8]; snprintf(s, sizeof s, "%d", i); calc_rpn_push(c, s, err, sizeof err); }
    total++; if (calc_rpn_depth(c) != 32) { fails++; printf("FALLA  rpn 32 niveles: %d\n", calc_rpn_depth(c)); }
    ok_rpn(c, 31, "9");
    calc_free(c);
}

/* cuadro Tasa: tasa por omisión, conversiones, porcentajes y su configuración (tasas.c) */
static void set_fin(Calc *c, double rate, int kind, int comp, int ppy, int advance, int begin)
{
    CalcFin f;
    calc_get_fin(c, &f);
    f.rate = rate; f.kind = kind; f.comp = comp; f.ppy = ppy; f.advance = advance; f.pay_begin = begin;
    total++;
    if (!calc_set_fin(c, &f, NULL, 0)) { fails++; printf("FALLA  calc_set_fin(%g, %d, %d, %d)\n", rate, kind, comp, ppy); }
}

static void test_fin_rate(void)
{
    Calc *c = calc_new();
    /* por omisión: 12 % nominal mes vencido, pagos al final */
    ok_val(c, "tasa_periodo()", 0.01);
    ok_val(c, "tasa_nominal()", 0.12);
    ok_val(c, "round(tasa_efectiva(), 12)", 0.126825030132);
    ok_val(c, "period_rate()", 0.01);
    ok_val(c, "pmt(tasa_periodo(), 12, 1000)", -88.8487886783417);
    /* 24 % nominal trimestre vencido, pagos mensuales: 6 % trimestral equivale a 1.9613 % mensual */
    set_fin(c, 24, FIN_RATE_NOMINAL, 4, 12, 0, 0);
    ok_val(c, "tasa_periodo()", 0.01961282242221629);
    /* 24 % nominal mes anticipado: 2 % anticipado = 2.0408 % vencido */
    set_fin(c, 24, FIN_RATE_NOMINAL, 12, 12, 1, 0);
    ok_val(c, "tasa_periodo()", 0.020408163265306124);
    ok_val(c, "tasa_efectiva()", 0.27434521242337717);
    /* 26.8242 % efectiva anual = 2 % mensual */
    set_fin(c, 26.82417945625455, FIN_RATE_EFFECTIVE, 12, 12, 0, 0);
    ok_val(c, "tasa_periodo()", 0.02);
    /* 20 % efectivo anual anticipado = 25 % vencido */
    set_fin(c, 20, FIN_RATE_EFFECTIVE, 12, 1, 1, 0);
    ok_val(c, "tasa_efectiva()", 0.25);
    /* 12 % nominal con capitalización continua */
    set_fin(c, 12, FIN_RATE_NOMINAL, 0, 12, 0, 0);
    ok_val(c, "tasa_efectiva()", 0.12749685157937574);
    ok_val(c, "tasa_periodo()", 0.010050167084168171);
    /* 2 % por período, 12 pagos al año */
    set_fin(c, 2, FIN_RATE_PERIODIC, 12, 12, 0, 0);
    ok_val(c, "tasa_periodo()", 0.02);
    ok_val(c, "tasa_nominal()", 0.24);
    ok_val(c, "tasa_efectiva()", 0.2682417945625455);
    /* pagos al inicio: el tipo por omisión de las funciones; el escrito manda */
    set_fin(c, 12, FIN_RATE_NOMINAL, 12, 12, 0, 1);
    ok_val(c, "pmt(0.01, 12, 1000)", -87.96909770132838);
    ok_val(c, "pmt(0.01, 12, 1000, 0, 0)", -88.8487886783417);
    /* configuraciones no válidas: no cambian nada */
    CalcFin f, bad;
    calc_get_fin(c, &f);
    bad = f; bad.comp = 0; bad.advance = 1;            /* continua y anticipada */
    total++; if (calc_set_fin(c, &bad, NULL, 0)) { fails++; puts("FALLA  continua anticipada aceptada"); }
    bad = f; bad.rate = 1200; bad.advance = 1;         /* 100 % anticipado por período */
    total++; if (calc_set_fin(c, &bad, NULL, 0)) { fails++; puts("FALLA  100 % anticipado aceptado"); }
    bad = f; bad.markup = 100; bad.markup_on_price = 1;
    total++; if (calc_set_fin(c, &bad, NULL, 0)) { fails++; puts("FALLA  margen del 100 % sobre el precio aceptado"); }
    ok_val(c, "tasa_periodo()", 0.01);
    /* impuesto, margen y descuento */
    f.tax = 19; f.markup = 25; f.markup_on_price = 0; f.discount = 10;
    calc_set_fin(c, &f, NULL, 0);
    ok_val(c, "con_impuesto(100)", 119);
    ok_val(c, "sin_impuesto(119)", 100);
    ok_val(c, "add_tax(100)", 119);
    ok_val(c, "con_margen(100)", 125);
    ok_val(c, "sin_margen(125)", 100);
    ok_val(c, "con_descuento(200)", 180);
    ok_val(c, "sin_descuento(180)", 200);
    f.markup_on_price = 1;
    calc_set_fin(c, &f, NULL, 0);
    ok_val(c, "con_margen(100)", 100 / 0.75);
    ok_val(c, "sin_margen(100 / 0.75)", 100);
    ok_err(c, "tasa_periodo = 3");                     /* nombre de función: no es una variable */
    ok_val(c, "tasa = 0.05", 0.05);                    /* "tasa" sigue libre para el usuario */
    /* la configuración como texto: se escribe y se vuelve a leer igual */
    char text[1024] = "";
    calc_fin_config_write(c, text, sizeof text);
    Calc *d = calc_new();
    for (char *line = text; *line;) {
        char *e = strchr(line, '\n');
        if (e) *e = 0;
        calc_fin_config_line(d, line);
        if (!e) break;
        line = e + 1;
    }
    CalcFin g2;
    calc_get_fin(d, &g2);
    total++;
    if (g2.rate != f.rate || g2.kind != f.kind || g2.comp != f.comp || g2.ppy != f.ppy || g2.advance != f.advance ||
        g2.pay_begin != f.pay_begin || g2.tax != f.tax || g2.markup != f.markup ||
        g2.markup_on_price != f.markup_on_price || g2.discount != f.discount) { fails++; printf("FALLA  configuración fin_ releída distinta:\n%s", text); }
    total++;
    if (!calc_fin_config_line(d, "fin_tasa=abc") || !calc_fin_config_line(d, "fin_futura=1") || calc_fin_config_line(d, "tema=1")) {
        fails++; puts("FALLA  calc_fin_config_line con claves raras");
    }
    ok_val(d, "con_margen(100)", 100 / 0.75);
    calc_free(d);
    calc_free(c);
}

int main(void)
{
    /* NCALC_IDIOMA=en: los mismos casos con los mensajes en inglés */
    const char *lang = getenv("NCALC_IDIOMA");
    if (lang && !strncmp(lang, "en", 2)) calc_set_language(CALC_LANG_EN);
    Calc *c = calc_new();

    /* aritmética y prioridad */
    ok_val(c, "1 + 2 * 3", 7);
    ok_val(c, "(1 + 2) * 3", 9);
    ok_val(c, "2 ^ 3 ^ 2", 512);
    ok_val(c, "-2 ^ 2", -4);
    ok_val(c, "2 ^ -1", 0.5);
    ok_val(c, "2 ** 10", 1024);
    ok_val(c, "7 % 3", 1);
    ok_val(c, "-7 % 3", 2);
    /* % sin operando después: porcentaje, con recargo y descuento como en las calculadoras */
    ok_val(c, "12%", 0.12);
    ok_val(c, "250 + 12%", 280);
    ok_val(c, "125 - 5%", 118.75);
    ok_val(c, "250 * 17.5%", 43.75);
    ok_val(c, "5 / 16%", 31.25);
    ok_val(c, "250 + 12% - 30", 250);
    ok_val(c, "(100 + 10%) * 2", 220);
    ok_val(c, "10 % (4)", 2);
    ok_val(c, "5!", 120);
    ok_val(c, "1.5e3 + .5", 1500.5);
    ok_val(c, "0xFF + 0b101 + 0o17", 255 + 5 + 15);
    ok_val(c, "2pi", 2 * 3.14159265358979323846);
    ok_val(c, "3(4 + 1)", 15);
    ok_val(c, "(1 + 1)(2 + 2)", 8);
    ok_val(c, "2e", 2 * 2.71828182845904523536);

    /* funciones */
    calc_set_angle(c, ANG_DEG);
    ok_val(c, "sin(30)", 0.5);
    ok_val(c, "sin(180)", 0);
    ok_val(c, "cos(90)", 0);
    ok_val(c, "cos(360)", 1);
    ok_val(c, "atan(1)", 45);
    ok_val(c, "sin(17.2416666666667)", 0.2964026699);
    calc_set_angle(c, ANG_RAD);
    ok_val(c, "cos(pi)", -1);
    ok_val(c, "atan2(1, 1)", 0.78539816339744830962);
    calc_set_angle(c, ANG_DEG);
    ok_val(c, "sqrt(16) + cbrt(27)", 7);
    ok_val(c, "root(2, 3)", 1.2599210498948732);
    ok_val(c, "root(-8, 3)", -2);
    ok_val(c, "log(1000)", 3);
    ok_val(c, "log(8, 2)", 3);
    ok_val(c, "ln(e)", 1);
    ok_val(c, "nPr(10, 5)", 30240);
    ok_val(c, "nCr(10, 5)", 252);
    ok_val(c, "gamma(5)", 24);
    ok_val(c, "round(3.14159, 2)", 3.14);
    ok_val(c, "max(3, 9, 2) + min(4, 1)", 10);
    ok_val(c, "avg(1, 2, 3, 4)", 2.5);
    ok_val(c, "gcd(12, 18) + lcm(4, 6)", 18);

    /* bits */
    ok_val(c, "0xF0 | 0x0F", 255);
    ok_val(c, "0xFF & 0x0F", 15);
    ok_val(c, "xor(5, 3)", 6);
    ok_val(c, "1 << 4", 16);
    ok_val(c, "256 >> 2", 64);
    ok_val(c, "~0", -1);

    /* lógica */
    ok_val(c, "3 > 2 && 2 > 1", 1);
    ok_val(c, "!(1 == 1) || 0", 0);
    ok_val(c, "if(5 > 3, 10, 20)", 10);

    /* variables y funciones de usuario */
    ok_val(c, "r = 2", 2);
    ok_val(c, "pi r^2", 4 * 3.14159265358979323846);
    ok_val(c, "ans / pi", 4);
    ok_val(c, "a = 3; b = 4; hypot(a, b)", 5);
    ok_val(c, "f(x) = x^2 + 1; f(3)", 10);
    ok_val(c, "g(x, y) = f(x) + y; g(2, 10)", 15);
    ok_val(c, "fib(n) = if(n < 2, n, fib(n-1) + fib(n-2)); fib(15)", 610);
    ok_val(c, "fact2(n) = if(n <= 1, 1, n * fact2(n - 1)); fact2(10)", 3628800);
    ok_val(c, "x = 100; f(2)", 5);              /* el parámetro x tapa a la variable global */
    ok_val(c, "h(t) = t + r; h(1)", 3);         /* las funciones ven las variables globales */

    test_language(c);
    test_database();
    test_table_edit();
    test_save_data();
    test_table_editor();
    test_migration();
    test_logic();
    test_fin_rate();
    test_currency();

    /* errores */
    ok_err(c, "1 / 0");
    ok_err(c, "sqrt(-1)");
    ok_err(c, "ln(0)");
    ok_err(c, "noexiste + 1");
    ok_err(c, "(1 + 2");
    ok_err(c, "1 + 2)");
    ok_err(c, "2 3");
    ok_err(c, "pi = 3");
    ok_err(c, "sin = 2");
    ok_err(c, "sin(1, 2)");
    ok_err(c, "f(1, 2)");
    ok_err(c, "loop(n) = loop(n); loop(1)");
    ok_err(c, "tan(90)");
    ok_err(c, "1.5 & 1");
    ok_err(c, "3 $ 4");

    /* formato */
    calc_set_format(c, FMT_NORMAL, 12);
    ok_fmt(c, 0.1 + 0.2, "0.3");
    ok_fmt(c, 1234567.0, "1234567");
    ok_fmt(c, 1e20, "1e20");
    ok_fmt(c, -0.0, "0");
    calc_set_format(c, FMT_FIX, 2);
    ok_fmt(c, 3.14159, "3.14");
    ok_fmt(c, -0.001, "0.00");
    calc_set_format(c, FMT_SCI, 4);
    ok_fmt(c, 123456, "1.235e5");
    calc_set_format(c, FMT_ENG, 4);
    ok_fmt(c, 123400, "123.4e3");
    ok_fmt(c, 0.00012, "120.0e-6");
    ok_fmt(c, 999999, "1.000e6");
    calc_set_format(c, FMT_NORMAL, 12);
    calc_set_base(c, 16);
    ok_fmt(c, 255, "FF");
    ok_fmt(c, -255, "-FF");
    calc_set_base(c, 2);
    ok_fmt(c, 10, "1010");
    calc_set_base(c, 36);
    ok_fmt(c, 743385932, "CALC98");   /* ejemplo de base 36 de la documentación */
    calc_set_base(c, 10);

    test_integer_modes();
    test_units();
    test_display_modes();
    test_fractions_stats_finance();
    test_complex_matrix();
    test_dates_graphs();

    calc_free(c);
    printf("%d/%d pruebas correctas\n", total - fails, total);
    return fails != 0;
}
