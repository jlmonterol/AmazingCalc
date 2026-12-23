/* version.h — nombre, versión, fecha y autor de AmazingCalc, en un solo lugar.
 *
 * Lo usan la consola, las dos interfaces (ventana Acerca de) y los recursos de Windows
 * (app.rc). Al publicar una versión nueva se cambian estas líneas y, a mano, el número de
 * src/gui/win32/app.manifest (un manifiesto no puede leer este archivo). */
#ifndef AMAZINGCALC_VERSION_H
#define AMAZINGCALC_VERSION_H

#define AC_NAME        "AmazingCalc"
#define AC_VERSION     "1.3.1"
#define AC_VERSION_RC  1,3,1,0            /* para VERSIONINFO de app.rc */
#define AC_VERSION_TXT "1.3.1"
#define AC_YEAR        2026               /* fecha de la versión */
#define AC_MONTH       12
#define AC_DAY         22
#define AC_AUTHOR1     "Jose Luis Montero Castellanos" /* autores: Acerca de, LICENSE y app.rc */
#define AC_AUTHOR2     "Jose Luis Montero Laguado"
#define AC_AUTHOR      AC_AUTHOR1 ", " AC_AUTHOR2  /* titulares del copyright (app.rc) */
#define AC_EMAIL       "jlmonterol@outlook.com"
#define AC_URL         "https://github.com/jlmonterol/amazingcalc"
#define AC_LICENSE     "MIT"

#endif
