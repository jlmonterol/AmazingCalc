/* main.c — consola de AmazingCalc.
 *
 *   ncalc                 modo interactivo
 *   ncalc -e "2+2"        evalúa una expresión o programa y termina
 *   ncalc programa.ncp    ejecuta un archivo de programa
 *   ncalc --restaurar-base [tabla]     (o --restore-database)
 *                         vuelve a poner las tablas de fábrica (todas o una) desde
 *                         datos/amazingcalc_default.db; las tablas propias se conservan
 *   ncalc --instalar-fabrica base.db carpeta
 *                         copia base.db como carpeta/amazingcalc_default.db, de sólo lectura
 *   ncalc --crear-base carpeta tabla1.csv tabla2.csv...
 *                         crea de nuevo carpeta/amazingcalc.db con esas tablas (lo usa el Makefile
 *                         para armar la base de fábrica con las tablas de datos/fuente)
 *
 * Los mensajes salen en inglés; NCALC_IDIOMA=es (o NCALC_LANGUAGE=es) los pone en español y, en el modo interactivo,
 * se cambia con el comando :idioma en | es. Los comandos
 * de la consola tienen nombre en español y en inglés (:guardar o :save), y valen los dos siempre.
 */
#ifndef _WIN32
#define _POSIX_C_SOURCE 200809L
#endif
#include "calc.h"
#include "version.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>
#include <shellapi.h>
#else
#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

#define T(s) calc_tr(s)   /* texto de la consola en el idioma elegido */

/* Ayuda de :help (un solo texto para poder traducirlo entero). */
static const char HELP_ES[] =
        "Expresiones:  2+3*4   (1+2)^2   2pi   5!   sin(30)   log(8, 2)   0xFF + 0b101\n"
        "Operadores:   + - * / % ^ !   == != < <= > >=   and or not   & | ~ << >>\n"
        "Variables:    r = 2;  area = pi r^2        'ans' guarda el último resultado\n"
        "Texto:        nombre = \"Hierro\"   \"a\" + \"b\"   str(x)  num(\"3.5\")  len(t)  type(x)\n"
        "Funciones:    f(x) = x^2 + 1               if(cond, sí, no) dentro de expresiones\n"
        "Programas (varias líneas; la consola espera hasta el 'end'):\n"
        "    func factorial(n)            for i = 1 to 10 step 2      while x < 100\n"
        "        r = 1                        print(i, i^2)               x = x * 2\n"
        "        for k = 2 to n               end                     end\n"
        "            r = r * k\n"
        "        end                      if x > 0 then ... elif x < 0 then ... else ... end\n"
        "        return r                 break  continue  global nombre\n"
        "    end\n"
        "Integradas:   sin cos tan asin acos atan atan2 sinh cosh tanh asinh acosh atanh\n"
        "              sqrt cbrt root exp ln log log2 abs floor ceil round trunc frac sign\n"
        "              mod hypot min max sum avg fact nPr nCr gamma gcd lcm xor rand\n"
        "              todeg torad print   constantes: pi e   comentarios: # ...\n"
        "Comandos:     :deg :rad :grad        modo de ángulo\n"
        "              :norm [n] :fix [n] :sci [n] :eng [n]   formato y dígitos\n"
        "              :dec :hex :oct :bin :base N             base de salida\n"
        "              :ver normal|dms|hora|pies|romano|ip|fraccion   :complejo\n"
        "              :load archivo.ncp   :vars  :funcs  :help  :idioma es|en  :quit\n"
        "Base de datos (datos/amazingcalc.db, SQLite):\n"
        "              dato(\"elementos\", 26, \"masa\")    buscar(\"elementos\", \"simbolo\", \"Fe\", \"masa\")\n"
        "              buscar_fila(t, col, valor)   filas(t)  columnas(t)  columna(t, n)\n"
        "              crear_tabla(t, \"col1\", ...)  agregar(t, v1, ...)  poner(t, fila, col, v)\n"
        "              borrar_fila(t, fila)  existe_tabla(t)  mostrar(t [, desde [, cuántas]])\n"
        "              importar_csv(\"archivo.csv\", t [, reemplazar])  exportar_csv(t, \"archivo.csv\" [, \";\"])\n"
        "              sql(\"SELECT name_es FROM elements WHERE number = 26\")   (sólo consultas que leen)\n"
        "Sesión:       funciones y variables se guardan al salir y se cargan al iniciar\n"
        "              :guardar   :borrar nombre   :tabla nombre [desde [cuántas]]   :datos";

static const char HELP_EN[] =
    "Expressions:  2+3*4   (1+2)^2   2pi   5!   sin(30)   log(8, 2)   0xFF + 0b101\n"
    "Operators:    + - * / % ^ !   == != < <= > >=   and or not   & | ~ << >>\n"
    "Variables:    r = 2;  area = pi r^2        'ans' holds the last result\n"
    "Text:         name = \"Iron\"   \"a\" + \"b\"   str(x)  num(\"3.5\")  len(t)  type(x)\n"
    "Functions:    f(x) = x^2 + 1               if(cond, yes, no) inside expressions\n"
    "Programs (several lines; the console waits until the 'end'):\n"
    "    func factorial(n)            for i = 1 to 10 step 2      while x < 100\n"
    "        r = 1                        print(i, i^2)               x = x * 2\n"
    "        for k = 2 to n               end                     end\n"
    "            r = r * k\n"
    "        end                      if x > 0 then ... elif x < 0 then ... else ... end\n"
    "        return r                 break  continue  global name\n"
    "    end\n"
    "Built-in:     sin cos tan asin acos atan atan2 sinh cosh tanh asinh acosh atanh\n"
    "              sqrt cbrt root exp ln log log2 abs floor ceil round trunc frac sign\n"
    "              mod hypot min max sum avg fact nPr nCr gamma gcd lcm xor rand\n"
    "              todeg torad print   constants: pi e   comments: # ...\n"
    "Commands:     :deg :rad :grad        angle mode\n"
    "              :norm [n] :fix [n] :sci [n] :eng [n]   format and digits\n"
    "              :dec :hex :oct :bin :base N             output base\n"
    "              :view normal|dms|time|feet|roman|ip|fraction   :complex\n"
    "              :load file.ncp   :vars  :funcs  :help  :language en|es  :quit\n"
    "Database (amazingcalc.db, SQLite):\n"
    "              cell_value(\"elements\", 26, \"name\")   lookup(\"elements\", \"symbol\", \"Fe\", \"mass\")\n"
    "              lookup_row(t, col, value)   table_rows(t)  table_columns(t)  column_name(t, n)\n"
    "              create_table(t, \"col1\", ...)  add_row(t, v1, ...)  set_cell(t, row, col, v)\n"
    "              delete_row(t, row)  table_exists(t)  show_table(t [, from [, how many]])\n"
    "              convert(v, \"from\", \"to\")  constant(\"name\")   (the Spanish names also work)\n"
    "              import_csv(\"file.csv\", t [, replace])  export_csv(t, \"file.csv\" [, \";\"])\n"
    "              sql(\"SELECT name FROM elements WHERE number = 26\")   (read-only queries)\n"
    "              tables and columns can also be named by their titles in either language\n"
    "Session:      functions and variables are saved on exit and loaded on start\n"
    "              :save   :delete name   :table name [from [how many]]   :data";

/* Textos propios de la consola, en inglés (los del motor están en src/core/textos_en.c). */
static const CalcText CLI_TEXTS[] = {
    { HELP_ES, HELP_EN },
    { "  la base debe estar entre 2 y 36", "  the base must be between 2 and 36" },
    { "  modo complejo %s (3+4i, sqrt(-1))\n", "  complex mode %s (3+4i, sqrt(-1))\n" },
    { "activado", "on" },
    { "desactivado", "off" },
    { "  uso: :ver normal | dms | hora | pies | romano | ip | fraccion", "  usage: :view normal | dms | time | feet | roman | ip | fraction" },
    { "  sesión guardada en %s/sesion.ncp\n", "  session saved to %s/sesion.ncp\n" },
    { "  error: %s\n", "  error: %s\n" },
    { "  no existe la variable o función '%s'\n", "  there is no variable or function '%s'\n" },
    { "  carpeta de datos: %s\n", "  data folder: %s\n" },
    { "  nombre de tabla inválido", "  invalid table name" },
    { "  uso: :load archivo.ncp", "  usage: :load file.ncp" },
    { "  cargado: %s\n", "  loaded: %s\n" },
    { "  comando desconocido: :%s  (:help para ayuda)\n", "  unknown command: :%s  (:help for help)\n" },
    { "  uso: :idioma es | en", "  usage: :language en | es" },
    { "  idioma: español", "  language: English" },
    { "%s %s — calculadora programable (:help para ayuda, :quit para salir)", "%s %s — programmable calculator (:help for help, :quit to exit)" },
    { "aviso: %s\n", "warning: %s\n" },
    { "uso: ncalc [-e \"expresión\" | programa.ncp | --restaurar-base [tabla]]", "usage: ncalc [-e \"expression\" | program.ncp | --restore-database [table]]" },
    { "Base de datos creada: %s/amazingcalc.db (%d tablas)\n", "Database created: %s/amazingcalc.db (%d tables)\n" },
};

/* muestra la ayuda de :help */
static void print_help(void)
{
    puts(T(HELP_ES));
}
/* print() de los programas: cada texto en su línea */
static void on_print(const char *text, void *ud)
{
    (void)ud;
    puts(text);
}

/* una línea de :vars */
static void show_var(const char *name, const char *value, void *ud)
{
    (void)ud;
    printf("  %s = %s\n", name, value);
}

/* una línea de :funcs */
static void show_fn(const char *sig, void *ud)
{
    (void)ud;
    printf("  %s\n", sig);
}

/* :norm, :fix, :sci, :eng con número de dígitos opcional */
static void set_fmt(Calc *c, NumFormat f, const char *arg)
{
    int d;
    calc_get_format(c, &d);
    if (arg && *arg) d = atoi(arg);
    calc_set_format(c, f, d);
}

/* ejecuta un comando de consola (:algo); devuelve 0 para salir */
static int command(Calc *c, const char *line)
{
    char cmd[32] = "", arg[512] = "";
    sscanf(line + 1, "%31s %511[^\n]", cmd, arg);

    if (!strcmp(cmd, "quit") || !strcmp(cmd, "q") || !strcmp(cmd, "exit")) return 0;
    else if (!strcmp(cmd, "help"))  print_help();
    else if (!strcmp(cmd, "deg"))   calc_set_angle(c, ANG_DEG);
    else if (!strcmp(cmd, "rad"))   calc_set_angle(c, ANG_RAD);
    else if (!strcmp(cmd, "grad"))  calc_set_angle(c, ANG_GRAD);
    else if (!strcmp(cmd, "norm"))  set_fmt(c, FMT_NORMAL, arg);
    else if (!strcmp(cmd, "fix"))   set_fmt(c, FMT_FIX, arg);
    else if (!strcmp(cmd, "sci"))   set_fmt(c, FMT_SCI, arg);
    else if (!strcmp(cmd, "eng"))   set_fmt(c, FMT_ENG, arg);
    else if (!strcmp(cmd, "dec"))   calc_set_base(c, 10);
    else if (!strcmp(cmd, "hex"))   calc_set_base(c, 16);
    else if (!strcmp(cmd, "oct"))   calc_set_base(c, 8);
    else if (!strcmp(cmd, "bin"))   calc_set_base(c, 2);
    else if (!strcmp(cmd, "base")) {
        if (!calc_set_base(c, atoi(arg))) puts(T("  la base debe estar entre 2 y 36"));
    }
    else if (!strcmp(cmd, "complejo") || !strcmp(cmd, "complex")) {
        calc_set_complex(c, !calc_get_complex(c));
        printf(T("  modo complejo %s (3+4i, sqrt(-1))\n"), T(calc_get_complex(c) ? "activado" : "desactivado"));
    }
    else if (!strcmp(cmd, "ver") || !strcmp(cmd, "view")) {
        static const char *const names[] = { "normal", "dms", "hora", "pies", "romano", "ip", "fraccion" };
        static const char *const names_en[] = { "normal", "dms", "time", "feet", "roman", "ip", "fraction" };
        int found = 0;
        for (int i = 0; i < 7; i++)
            if (!strcmp(arg, names[i]) || !strcmp(arg, names_en[i])) { calc_set_display(c, (DisplayMode)i); found = 1; }
        if (!found) puts(T("  uso: :ver normal | dms | hora | pies | romano | ip | fraccion"));
    }
    else if (!strcmp(cmd, "idioma") || !strcmp(cmd, "language")) {
        if (!strcmp(arg, "en")) calc_set_language(CALC_LANG_EN);
        else if (!strcmp(arg, "es")) calc_set_language(CALC_LANG_ES);
        else { puts(T("  uso: :idioma es | en")); return 1; }
        puts(T("  idioma: español"));
    }
    else if (!strcmp(cmd, "vars"))  calc_each_var(c, show_var, NULL);
    else if (!strcmp(cmd, "funcs")) calc_each_func(c, show_fn, NULL);
    else if (!strcmp(cmd, "guardar") || !strcmp(cmd, "save")) {
        char err[300];
        if (calc_save_session(c, err, sizeof err)) printf(T("  sesión guardada en %s/sesion.ncp\n"), calc_get_data_dir(c));
        else printf(T("  error: %s\n"), err);
    }
    else if (!strcmp(cmd, "borrar") || !strcmp(cmd, "delete")) {
        if (!calc_delete(c, arg)) printf(T("  no existe la variable o función '%s'\n"), arg);
    }
    else if (!strcmp(cmd, "datos") || !strcmp(cmd, "data")) printf(T("  carpeta de datos: %s\n"), calc_get_data_dir(c));
    else if (!strcmp(cmd, "tabla") || !strcmp(cmd, "table")) {
        char name[128] = "", prog[300], out[64], err[300];
        double from = 1, count = 20;
        sscanf(arg, "%127s %lf %lf", name, &from, &count);
        if (strchr(name, '"') || strchr(name, '\\')) { puts(T("  nombre de tabla inválido")); return 1; }
        snprintf(prog, sizeof prog, "mostrar(\"%s\", %.0f, %.0f)", name, from, count);
        if (calc_eval_text(c, prog, out, sizeof out, err, sizeof err) == CALC_ERROR) printf(T("  error: %s\n"), err);
    }
    else if (!strcmp(cmd, "load")) {
        char err[300];
        if (!arg[0]) puts(T("  uso: :load archivo.ncp"));
        else if (calc_run_file(c, arg, err, sizeof err) == CALC_ERROR) printf(T("  error: %s\n"), err);
        else printf(T("  cargado: %s\n"), arg);
    }
    else printf(T("  comando desconocido: :%s  (:help para ayuda)\n"), cmd);
    return 1;
}

/* indicador del prompt: unidad de ángulo y base si no es 10 */
static const char *status_line(const Calc *c)
{
    static char s[64];
    static const char *ang[] = { "DEG", "RAD", "GRAD" };
    int b = calc_get_base(c);
    if (b == 10) snprintf(s, sizeof s, "%s", ang[calc_get_angle(c)]);
    else snprintf(s, sizeof s, "%s base %d", ang[calc_get_angle(c)], b);
    return s;
}

/* evalúa y muestra; devuelve 1 si hubo error */
static int run_and_show(Calc *c, const char *src, int interactive)
{
    char out[1024], err[300];
    CalcStatus st = calc_eval_text(c, src, out, sizeof out, err, sizeof err);
    if (st == CALC_ERROR) {
        fprintf(stderr, interactive ? "  error: %s\n" : "error: %s\n", err);
        return 1;
    }
    if (st == CALC_VALUE) printf(interactive ? "  = %s\n" : "%s\n", out);
    if (st == CALC_TEXT)  printf(interactive ? "  = \"%s\"\n" : "%s\n", out);
    return 0;
}

/* quita el fin de línea */
static void chomp(char *s)
{
    size_t n = strlen(s);
    while (n && (s[n - 1] == '\n' || s[n - 1] == '\r')) s[--n] = '\0';
}

/* bucle interactivo: lee líneas, junta los programas de varias líneas y los ejecuta */
static int repl(Calc *c)
{
    char line[4096];
    char *buf = NULL;     /* programa de varias líneas en construcción */
    size_t len = 0;

    printf(T("%s %s — calculadora programable (:help para ayuda, :quit para salir)"), AC_NAME, AC_VERSION);
    putchar('\n');
    for (;;) {
        if (buf) printf("%*s ... ", (int)strlen(status_line(c)) + 1, "");
        else printf("[%s] > ", status_line(c));
        fflush(stdout);
        if (!fgets(line, sizeof line, stdin)) break;
        chomp(line);

        if (!buf && line[0] == ':') {
            if (!command(c, line)) break;
            continue;
        }
        size_t ll = strlen(line);
        char *nb = realloc(buf, len + ll + 2);
        if (!nb) { fprintf(stderr, "%s\n", T("memoria insuficiente")); break; }
        buf = nb;
        memcpy(buf + len, line, ll);
        len += ll;
        buf[len++] = '\n';
        buf[len] = '\0';

        /* línea vacía dentro de un bloque abierto: se sigue esperando */
        if (calc_needs_more(buf)) continue;

        run_and_show(c, buf, 1);
        free(buf);
        buf = NULL;
        len = 0;
    }
    free(buf);
    return 0;
}

/* Carpeta de datos: variable de entorno NCALC_DATOS (o NCALC_DATA), o "datos" (o "data") junto al
 * ejecutable. */
static void find_data_dir(char *buf, size_t sz)
{
    const char *env = getenv("NCALC_DATOS");
    if (!env || !*env) env = getenv("NCALC_DATA");
    if (env && *env) { snprintf(buf, sz, "%s", env); return; }
    char exe[2048] = "";
#ifdef _WIN32
    wchar_t w[2048];
    DWORD n = GetModuleFileNameW(NULL, w, 2048);
    if (n == 0 || n >= 2048 || !WideCharToMultiByte(CP_UTF8, 0, w, -1, exe, sizeof exe, NULL, NULL)) exe[0] = '\0';
#else
    ssize_t n = readlink("/proc/self/exe", exe, sizeof exe - 1);
    exe[n > 0 ? n : 0] = '\0';
#endif
    char *slash = strrchr(exe, '/');
    char *bslash = strrchr(exe, '\\');
    if (bslash && (!slash || bslash > slash)) slash = bslash;
    if (!slash) { snprintf(buf, sz, "datos"); return; }
    *slash = '\0';
    /* si el ejecutable está en build/ (Windows) o build/Linux (Linux), la carpeta datos/ del
     * proyecto está uno o dos niveles arriba */
    size_t len = (size_t)(slash - exe);
    const char *base = len >= 11 && !strcmp(slash - 11, "build/Linux") ? "/../../datos"
                     : len >= 5 && (!strcmp(slash - 5, "build") || !strcmp(slash - 5, "BUILD")) ? "/../datos" : !strcmp(calc_data_folder(exe), "data") ? "/data" : "/datos";
    snprintf(buf, sz, "%s%s", exe, base);
#ifndef _WIN32
    /* instalada (make install): sin datos/ junto al ejecutable se usa la carpeta del usuario,
     * la misma que la interfaz GTK, con las tablas de <prefijo>/share/amazingcalc */
    struct stat st;
    if (stat(buf, &st) == 0 && S_ISDIR(st.st_mode)) return;
    const char *xdg = getenv("XDG_DATA_HOME"), *home = getenv("HOME");
    char share[2100];
    if (xdg && *xdg) snprintf(share, sizeof share, "%s", xdg);
    else if (home && *home) snprintf(share, sizeof share, "%s/.local/share", home);
    else return;
    mkdir(share, 0755);
    if (snprintf(buf, sz, "%s/amazingcalc", share) >= (int)sz) return;
    /* antes de la versión 1.0 la carpeta se llamaba nuevacalc: se conserva lo del usuario */
    char old[2200];
    snprintf(old, sizeof old, "%s/nuevacalc", share);
    if (stat(buf, &st) != 0) rename(old, buf);
    mkdir(buf, 0755);
    snprintf(share, sizeof share, "%s/../share/amazingcalc", exe);
    DIR *d = opendir(share);
    if (!d) return;
    struct dirent *e;
    while ((e = readdir(d))) {
        size_t n = strlen(e->d_name);
        if (n < 4 || (strcmp(e->d_name + n - 4, ".csv") && strcmp(e->d_name + n - 3, ".db"))) continue;   /* la base y tablas sueltas */
        char from[4200], to[4200];
        snprintf(from, sizeof from, "%s/%s", share, e->d_name);
        snprintf(to, sizeof to, "%s/%s", buf, e->d_name);
        /* la base de fábrica (de sólo lectura, nunca cambia aquí) se renueva si la instalada es otra */
        if (!strcmp(e->d_name, "amazingcalc_default.db")) {
            struct stat sf;
            if (stat(to, &st) == 0 && stat(from, &sf) == 0 && st.st_size == sf.st_size && st.st_mtime >= sf.st_mtime) continue;
            remove(to);
        } else if (stat(to, &st) == 0) continue;
        FILE *in = fopen(from, "rb"), *out = in ? fopen(to, "wb") : NULL;
        char chunk[8192];
        size_t got;
        if (in && out) while ((got = fread(chunk, 1, sizeof chunk, in)) > 0) fwrite(chunk, 1, got, out);
        if (out) fclose(out);
        if (in) fclose(in);
    }
    closedir(d);
#endif
}

/* punto de entrada: ver el comentario del principio del archivo */
int main(int argc, char **argv)
{
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
    /* argv llega en la página de códigos ANSI ("galón" se estropea): se relee en UTF-16 y se pasa a UTF-8 */
    int wargc;
    LPWSTR *wargv = CommandLineToArgvW(GetCommandLineW(), &wargc);
    if (wargv && wargc == argc) {
        for (int i = 0; i < argc; i++) {
            int n = WideCharToMultiByte(CP_UTF8, 0, wargv[i], -1, NULL, 0, NULL, NULL);
            char *s = n > 0 ? malloc((size_t)n) : NULL;   /* vive hasta el final del programa */
            if (s && WideCharToMultiByte(CP_UTF8, 0, wargv[i], -1, s, n, NULL, NULL)) argv[i] = s;
        }
    }
    if (wargv) LocalFree(wargv);
#endif
    calc_add_texts(CLI_TEXTS, sizeof CLI_TEXTS / sizeof CLI_TEXTS[0]);
    const char *lang = getenv("NCALC_IDIOMA");   /* en inglés salvo NCALC_IDIOMA=es */
    if (!lang || !*lang) lang = getenv("NCALC_LANGUAGE");
    calc_set_language(lang && !strncmp(lang, "es", 2) ? CALC_LANG_ES : CALC_LANG_EN);
    Calc *c = calc_new();
    if (!c) { fprintf(stderr, "%s\n", T("memoria insuficiente")); return 1; }
    calc_set_print(c, on_print, NULL);
    int rc = 0;
    if (argc >= 3 && !strcmp(argv[1], "--crear-base")) {
        char err[600];
        calc_set_data_dir(c, argv[2]);
        if (!calc_db_create(c, (const char *const *)(argv + 3), argc - 3, err, sizeof err)) {
            fprintf(stderr, "ncalc --crear-base: %s\n", err);
            rc = 1;
        } else {
            printf(T("Base de datos creada: %s/amazingcalc.db (%d tablas)\n"), argv[2], argc - 3);
        }
        calc_free(c);
        return rc;
    }
    if (argc == 4 && !strcmp(argv[1], "--instalar-fabrica")) {
        char err[600];
        if (!calc_install_default(argv[2], argv[3], err, sizeof err)) {
            fprintf(stderr, "ncalc --instalar-fabrica: %s\n", err);
            rc = 1;
        }
        calc_free(c);
        return rc;
    }
    char dir[2048];
    find_data_dir(dir, sizeof dir);
    calc_set_data_dir(c, dir);
    {   /* la primera vez: base a partir de la de fábrica y datos de la 1.1 (el aviso va a stderr) */
        static char report[8192];
        int m = calc_migrate(c, report, sizeof report);
        if (m < 0) fprintf(stderr, T("aviso: %s\n"), report);
        else if (m > 0) fprintf(stderr, "%s\n", report);
    }
    calc_fin_load_settings(c);   /* la tasa y los porcentajes del cuadro Tasa de la calculadora */

    if ((argc == 2 || argc == 3) && (!strcmp(argv[1], "--restaurar-base") || !strcmp(argv[1], "--restore-database"))) {
        static char report[4096];
        rc = !calc_db_restore(c, argc == 3 ? argv[2] : NULL, report, sizeof report);
        fprintf(rc ? stderr : stdout, "%s\n", report);
    } else if (argc == 3 && !strcmp(argv[1], "-e")) {
        rc = run_and_show(c, argv[2], 0);
    } else if (argc == 2 && strcmp(argv[1], "-h") && strcmp(argv[1], "--help")) {
        char err[300];
        if (calc_run_file(c, argv[1], err, sizeof err) == CALC_ERROR) {
            fprintf(stderr, "%s: error: %s\n", argv[1], err);
            rc = 1;
        }
    } else if (argc == 1) {
        char err[1500];
        if (calc_load_session(c, err, sizeof err) == CALC_ERROR) fprintf(stderr, T("aviso: %s\n"), err);
        rc = repl(c);
        if (!calc_save_session(c, err, sizeof err)) fprintf(stderr, T("aviso: %s\n"), err);
    } else {
        puts(T("uso: ncalc [-e \"expresión\" | programa.ncp | --restaurar-base [tabla]]"));
        print_help();
    }
    calc_free(c);
    return rc;
}
