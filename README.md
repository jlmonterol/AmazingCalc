# AmazingCalc 1.3.1

**Calculadora científica programable para Windows y Linux, escrita desde cero en C.**

*A programmable scientific calculator for Windows and Linux, written from scratch in C. Its interface,
messages and data tables are available in Spanish and English.*

AmazingCalc reúne en un programa pequeño, de unos 2 MB y sin instalación, una calculadora
científica completa, un lenguaje de programación, una base de datos SQLite de tablas editables y un
conjunto de herramientas para el estudio y la ciencia: conversión de unidades, constantes físicas,
tabla periódica, partículas elementales, gráficas de funciones con su análisis, calculadora de
fechas, calculadora nutricional con vitaminas y minerales, y un Pomodoro.

## Contenido

- [Concepto](#concepto)
- [Objetivo](#objetivo)
- [Funcionalidad](#funcionalidad)
- [Tecnologías utilizadas](#tecnologías-utilizadas)
- [Arquitectura](#arquitectura)
- [Estructura del proyecto](#estructura-del-proyecto)
- [Descargar](#descargar)
- [Compilar](#compilar)
- [Guía de uso](#guía-de-uso)
- [Usar la consola](#usar-la-consola)
- [Pruebas](#pruebas)
- [Datos y fuentes](#datos-y-fuentes)
- [Documentación](#documentación)
- [Origen y licencia de Calc98](#origen-y-licencia-de-calc98)
- [Licencia](#licencia)

## Concepto

AmazingCalc nace como una calculadora inspirada en **Calc98**, la calculadora científica clásica de
Windows, pero reescrita de forma original e independiente y llevada más allá:

- **Una calculadora de escritorio de verdad**, con teclado en pantalla, historial y modos que
  cambian el teclado (hexadecimal, fracciones, estadística, finanzas, complejos, matrices...).
- **Programable:** variables, funciones propias y un lenguaje con bloques `if`, `while`, `for` y
  `func`, para escribir y ejecutar programas `.ncp` desde un editor integrado o la consola.
- **Con datos dentro:** tablas en una base SQLite (elementos, partículas, unidades, constantes,
  alimentos) que se consultan desde las fórmulas con `buscar(...)` y se editan desde el propio programa.
- **Nativa en cada sistema:** ventanas Win32 en Windows y GTK 3 en Linux sobre un mismo motor de
  cálculo, sin entornos de ejecución ni bibliotecas pesadas.
- **Bilingüe:** toda la interfaz, los mensajes, las tablas y sus columnas están en español y en
  inglés.

## Objetivo

1. Ofrecer una calculadora científica **rápida, liviana y portátil**: un ejecutable y una carpeta
   `datos/` que se pueden llevar en una memoria USB, sin instalar nada.
2. Cubrir las funciones de una calculadora clásica de escritorio y **añadir programabilidad**, de modo
   que los cálculos repetitivos se conviertan en funciones y programas reutilizables.
3. Tener a mano **datos científicos de fuentes verificables** (CODATA, IUPAC/PubChem, PDG, USDA, FDA)
   que el usuario puede consultar, ampliar y corregir.
4. Servir como **herramienta de estudio**: nutrición, energía diaria, tabla periódica, partículas y
   un Pomodoro para organizar las sesiones de estudio.
5. Mantener **un solo motor portable en C11** con dos interfaces nativas que se comportan igual en
   Windows y en Linux.

## Funcionalidad

| Área | Qué hace |
|---|---|
| Cálculo | Operadores, funciones científicas, constantes `pi` y `e`, `ans`, porcentajes, memorias M0-M9, tecla Shift con segundas funciones |
| Lógicas de cálculo | Algebraica, como se introduce (1 + 2 × 3 = 9) y RPN con pila |
| Modos | Decimal, hexadecimal, binario, octal y base N (8 a 64 bits); ángulo, tiempo, pies y pulgadas, números romanos, IP; fracciones, estadística, finanzas, complejos y matrices con cuadrícula |
| Programación | Variables, funciones de una línea y con bloque, recursión, `if / elif / else`, `while`, `for`, texto; editor de programas con F5 |
| Base de datos | Tablas en una base SQLite, editables en una ventana con búsqueda, filtro, orden, varias filas a la vez, deshacer y rehacer, copiar y pegar con Excel; consultables desde fórmulas y con `sql()`; importar y exportar CSV; copia de fábrica para restaurar |
| Finanzas | Pago, valor presente y futuro, plazo y tasa; VPN, TIR, TIRM, valor presente de flujos de caja, período de recuperación; interés y capital de cada cuota; tasa efectiva y nominal; depreciación SLN, DDB, SYD y DB; cuadro *Tasa…* con la tasa por omisión (nominal, efectiva o por período, vencida o anticipada, capitalización, pagos por año, pagos al inicio o al final) e impuesto, margen y descuento |
| Monedas | 206 monedas, metales y criptomonedas con nombres en español e inglés; tasas del día de internet (fawazahmed0 y la TRM oficial de Colombia), que se guardan y sirven sin conexión; búsqueda, favoritas y la función `divisa()` |
| Conversión de unidades | 179 unidades en 20 magnitudes, incluido el consumo de combustible y las monedas del euro |
| Gráficas | Hasta 4 funciones de x en el plano cartesiano, en radianes (marcas en múltiplos de π) o grados; acercar, alejar y mover con el ratón; valores bajo el cursor; asíntotas punteadas; análisis: período, amplitud, línea media, desfase, máximos, mínimos, ceros y asíntotas; modelo A·sen(B·x + C) + D |
| Fechas | Diferencia entre dos fechas en años, meses, semanas y días, total de días (y "atrás" si la segunda es anterior); sumar o restar días, semanas, meses o años; funciones `dias_entre`, `sumar_dias`, `sumar_meses`, `dia_semana` y `hoy` |
| Ciencia | 46 constantes CODATA 2022, tabla periódica de 118 elementos con ficha completa, 51 partículas elementales (PDG 2024) |
| Nutrición | 523 alimentos (con prioridad a los de Colombia y Latinoamérica) y 700 medidas caseras; calorías, macronutrientes, 10 minerales y 12 vitaminas con % del valor diario; plato saludable; calorías y proteína diarias |
| Estudio | Pomodoro con estudio, descanso, ciclos y descanso final, aviso modal y dos sonidos; cronómetro y cuenta regresiva |
| Utilidades | Tabla ASCII, atajos de teclado configurables, teclado horizontal, guardar y cargar datos |
| Personalización | Español o inglés, temas Claro, Oscuro y Ámbar, símbolo decimal, separador de miles, fuente y colores |
| Consola | `ncalc`: el mismo motor en modo interactivo, con una expresión o con un archivo de programa |

La [guía de uso](#guía-de-uso) describe cada ventana en detalle, y
[docs/ESPECIFICACION.md](docs/ESPECIFICACION.md) compara cada función con Calc98.

## Tecnologías utilizadas

| Tecnología | Uso |
|---|---|
| **C11** (C puro) | Todo el programa: motor, consola e interfaces |
| **API Win32** (user32, gdi32, comctl32, comdlg32, shell32, dwmapi, uxtheme, winmm, winhttp) | Interfaz de Windows, temas, alta resolución (DPI por monitor), sonidos y descarga de las tasas de las monedas |
| **GTK 3** (con GLib, GDK, Pango y Cairo) | Interfaz de Linux |
| **libcurl** | Descarga de las tasas de las monedas en Linux |
| **GCC**: WinLibs (MinGW-w64, UCRT) en Windows, GCC del sistema en Linux | Compilación |
| **GNU Make** y **PowerShell** (`build.ps1`) | Construcción, pruebas y versiones portátiles |
| **windres** | Icono, manifiesto y datos de versión del `.exe` |
| **CSV** (UTF-8) | Formato de todas las tablas de datos |
| **PowerShell** (`herramientas/`) | Generar tablas a partir de las fuentes y revisar las traducciones |
| **Python 3** (`herramientas/generar_monedas.py`) | Generar la tabla de monedas de fábrica |
| PipeWire, PulseAudio o ALSA (`pw-play`, `paplay`, `aplay`) | Sonidos del Pomodoro en Linux |

No usa frameworks, motores de interfaz ni bibliotecas externas además de las del sistema (en Linux, GTK 3 y libcurl). Los
sonidos del Pomodoro se generan en el propio programa, y el icono, con un script.

## Arquitectura

```
          ┌──────────────────┐   ┌──────────────────┐   ┌──────────────────┐
          │ Interfaz Windows │   │  Interfaz Linux  │   │     Consola      │
          │ src/gui/win32    │   │ src/gui/gtk      │   │ src/cli          │
          │ (API Win32)      │   │ (GTK 3)          │   │ (ncalc)          │
          └────────┬─────────┘   └────────┬─────────┘   └────────┬─────────┘
                   └──────────┬───────────┘                      │
                    ┌─────────┴─────────┐                        │
                    │ Lógica común de   │                        │
                    │ las ventanas      │                        │
                    │ src/gui/common    │                        │
                    └─────────┬─────────┘                        │
                              └──────────────┬───────────────────┘
                                   ┌─────────┴─────────┐
                                   │ Motor de cálculo  │
                                   │ src/core          │──── datos/amazingcalc.db
                                   └───────────────────┘
```

- **Motor** (`src/core`): analizador léxico y sintáctico, evaluador, funciones, números complejos,
  matrices, formato de resultados, tablas en SQLite, archivos de sesión y mensajes en dos idiomas. No
  depende de ninguna interfaz; su API está en `calc.h`.
- **Lógica común** (`src/gui/common`): lo que comparten las dos interfaces sin dibujar nada:
  teclados de cada modo, temas, textos traducidos, nutrición, Pomodoro, cronómetro, tabla periódica,
  atajos, energía, formato de la pantalla, escalas y análisis de las gráficas y textos de las fechas.
- **Interfaces** (`src/gui/win32`, `src/gui/gtk`): un archivo por ventana, con el mismo nombre en
  las dos, de modo que cada función se implementa igual en ambos sistemas.
- **Traducciones:** la clave es el texto en español; `T()` (ventanas) y `TR()` (motor) devuelven el
  texto en inglés de `src/gui/common/textos.c` y `src/core/textos_en.c`.

## Estructura del proyecto

```
AmazingCalc_C/
├── README.md                  este archivo
├── Makefile                   compilación con GNU Make (Windows y Linux)
├── build.ps1                  compilación en Windows con WinLibs
├── src/
│   ├── core/                  motor de cálculo, portable
│   │   ├── calc.h             API pública del motor
│   │   ├── version.h          nombre, versión, autor y fecha (Acerca de y recursos)
│   │   ├── internal.h         tipos y funciones internos
│   │   ├── lexer.c            analizador léxico
│   │   ├── parser.c           analizador sintáctico (algebraica, como se introduce, RPN)
│   │   ├── eval.c             evaluador, variables, funciones y bloques del lenguaje
│   │   ├── builtins.c         funciones matemáticas, de estadística y finanzas
│   │   ├── cplx.c             números complejos
│   │   ├── matrix.c           matrices
│   │   ├── format.c           formato de resultados en cada modo
│   │   ├── db.c               tablas en SQLite: consulta, edición, sql(), migración y restauración
│   │   ├── fechas.c           calendario: diferencia, sumas y funciones de fechas
│   │   ├── fileio.c           sesiones y programas .ncp
│   │   ├── lang.c             idioma de los mensajes
│   │   └── textos_en.c        mensajes del motor en inglés
│   ├── cli/
│   │   └── main.c             consola ncalc
│   └── gui/
│       ├── common/            lógica compartida por las dos interfaces
│       │   ├── modos.c        teclados de cada modo y tecla Shift
│       │   ├── pantalla.c     formato de la pantalla (decimales, miles)
│       │   ├── temas.c        temas Claro, Oscuro y Ámbar
│       │   ├── textos.c       textos de la interfaz en inglés
│       │   ├── atajos.c       atajos de teclado configurables
│       │   ├── nutricion.c    alimentos, plato, vitaminas y minerales
│       │   ├── energia.c      metabolismo, calorías y proteína diarias
│       │   ├── pomodoro.c     lógica, textos y sonidos del Pomodoro
│       │   ├── graficas.c     escalas, muestreo y análisis de las gráficas
│       │   ├── calendario.c   textos de la calculadora de fechas
│       │   ├── cronometro.c   cronómetro y cuenta regresiva
│       │   ├── periodica.c    distribución de la tabla periódica
│       │   ├── constantes.c   constantes físicas
│       │   └── ascii.c        tabla ASCII
│       ├── win32/             interfaz de Windows (API Win32)
│       │   ├── app.c          ventana principal, menús y configuración
│       │   ├── app.rc         recursos: icono, manifiesto y versión
│       │   ├── app.manifest   estilos visuales, DPI y UTF-8
│       │   ├── app.ico        icono
│       │   ├── tema.c         temas en todos los controles
│       │   ├── editor.c       editor de programas
│       │   ├── viewers.c      tablas y memoria
│       │   ├── matrices.c     cuadrícula de matrices
│       │   ├── convert.c      conversión de unidades
│       │   ├── constantes.c   constantes físicas
│       │   ├── periodica.c    tabla periódica
│       │   ├── particulas.c   partículas elementales
│       │   ├── detalle.c      ficha de un elemento o partícula
│       │   ├── nutricion.c    calculadora nutricional
│       │   ├── micronutrientes.c  vitaminas y minerales
│       │   ├── energia.c      calorías y proteína
│       │   ├── pomodoro.c     Pomodoro y su aviso
│       │   ├── graficas.c     gráficas de funciones (GDI+)
│       │   ├── fechas.c       calculadora de fechas
│       │   ├── acerca.c       ventana Acerca de
│       │   ├── ascii.c        tabla ASCII
│       │   ├── atajos.c       atajos de teclado
│       │   ├── opciones.c     opciones
│       │   ├── LEEME.txt      instrucciones de la versión portátil
│       │   └── README.txt     las mismas, en inglés
│       └── gtk/               interfaz de Linux (GTK 3), con los mismos archivos
│           ├── ...            app.c, editor.c, viewers.c, pomodoro.c, graficas.c (cairo)...
│           ├── amazingcalc.desktop  acceso del menú de aplicaciones
│           ├── amazingcalc.png      icono
│           ├── crear-acceso-directo.sh   (y create-shortcut.sh, en inglés)
│           └── LEEME.txt, README.txt
├── datos/
│   └── fuente/                datos de fábrica en CSV, en español e inglés (con ellos se genera
│       │                      amazingcalc_default.db al compilar)
│       ├── elements.csv       118 elementos químicos
│       ├── particles.csv      51 partículas elementales
│       ├── units.csv          179 unidades
│       ├── constants.csv      46 constantes físicas
│       ├── foods.csv          523 alimentos, con minerales y vitaminas
│       ├── portions.csv       700 medidas caseras
│       └── _titles.csv        títulos de tablas y columnas en los dos idiomas
├── ejemplos/
│   └── matematicas.ncp        programa de ejemplo del lenguaje
├── examples/
│   └── mathematics.ncp        el mismo, en inglés
├── docs/
│   ├── ESPECIFICACION.md      funciones, estado y comparación con Calc98
│   ├── LENGUAJE.md            referencia del lenguaje de programación
│   ├── BASE_DE_DATOS.md       base de datos, ventana Tablas, sql(), migración desde la 1.1
│   └── FUENTES_ALIMENTOS.md   registro del USDA de cada alimento
├── herramientas/              scripts de PowerShell para el desarrollo
│   ├── generar_elementos.ps1  crea la tabla de elementos desde los datos de PubChem
│   ├── generar_particulas.ps1 crea la tabla de partículas
│   ├── indexar_usda.py        indexa los CSV de USDA FoodData Central
│   ├── generar_alimentos.py   agrega a foods.csv y portions.csv los alimentos de la lista
│   ├── generar_icono.ps1      dibuja el icono
│   ├── revisar_textos.ps1     comprueba que todo texto tenga traducción
│   └── fuentes/               datos de origen (PubChem) y lista de alimentos del USDA
├── tests/
│   ├── test_core.c            pruebas del motor
│   └── test_comunes.c         pruebas de nutrición, Pomodoro, gráficas y fechas
├── LICENSE                    licencia MIT
└── .gitignore                 archivos que no se suben al repositorio
```

Al compilar se crea `build/` (en Linux, `build/Linux/`). Al usar la calculadora, se crean en `datos/`
la base del usuario (`amazingcalc.db`), la sesión (`sesion.ncp`) y las copias de `respaldos/`. Ninguno se sube al repositorio
(ver `.gitignore`), igual que las carpetas portátiles `VersionFinalWindows/` y `VersionFinalLinux/`
que crea `version-final`.

## Descargar

Los programas listos para usar, sin compilar, están en
[Releases](https://github.com/jlmonterol/amazingcalc/releases): una carpeta portátil para Windows
10 u 11 de 64 bits y otra para Linux de 64 bits con GTK 3. Se descomprimen y se usan sin instalar.
Para otras distribuciones o sistemas, se compila como se explica abajo.

## Compilar

**Windows** (GCC de WinLibs, con el enlace `C:\winlibs` hacia su carpeta `mingw64`):

```powershell
.\build.ps1 gui      # calculadora con ventanas -> build\AmazingCalc.exe
.\build.ps1          # consola -> build\ncalc.exe
.\build.ps1 test     # pruebas del motor, de los nutrientes y del Pomodoro
.\build.ps1 version-final   # carpeta portátil VersionFinalWindows\
```

`version-final` crea `VersionFinalWindows\`, una carpeta portátil con los programas, las tablas y los
ejemplos, que se puede mover o copiar a otro equipo con Windows 10 u 11 de 64 bits (no incluye la
sesión ni la configuración de quien la compila). Al repetirlo se actualizan los programas y los
ejemplos; las tablas que ya estén no se reemplazan (pueden tener cambios del usuario) y se avisa
de las que son distintas de las del proyecto.

`build.ps1` evita un error de GCC al enlazar cuando el compilador está en una ruta con
espacios.

**Linux** (GCC, `make` y GTK 3, que ya traen casi todas las distribuciones):

```sh
sudo apt install build-essential libgtk-3-dev libcurl4-openssl-dev   # Debian, Ubuntu, Mint
sudo dnf install gcc make gtk3-devel libcurl-devel                   # Fedora
make gtk && ./build/Linux/amazingcalc               # calculadora con ventanas
make && make test                                 # consola y pruebas
make version-final                                # carpeta portátil VersionFinalLinux/
make instalar-usuario                             # opcional: menú de aplicaciones, sin sudo
sudo make install                                 # opcional: instalarla en /usr/local
```

En Linux lo compilado va a `build/Linux/` (en Windows, a `build\`). `make instalar-usuario`
pone en el menú de aplicaciones un acceso con icono a esa versión (`make desinstalar-usuario`
lo quita). Sin instalar, usa la carpeta `datos/` del proyecto.

`make version-final` crea `VersionFinalLinux/`, una carpeta portátil que se puede mover o copiar
a cualquier sitio u otro equipo: lleva la calculadora, la consola, las tablas en `datos/` (donde
guarda también la sesión y la configuración), los ejemplos, el icono y
`crear-acceso-directo.sh` (o `create-shortcut.sh`), que la pone en el menú de aplicaciones desde donde esté. Al repetirlo
pasa lo mismo que en Windows con los programas, los ejemplos y las tablas.

Instalada, guarda tablas, sesión y
configuración en `~/.local/share/amazingcalc/` (la primera vez crea `amazingcalc.db` a partir de la copia de fábrica `amazingcalc_default.db`; si
encuentra las tablas `.csv` de la 1.1, pasa sus datos a la base).

## Guía de uso

`build\AmazingCalc.exe` (Windows) o `build/Linux/amazingcalc` (Linux) abre la calculadora; las dos
versiones tienen las mismas ventanas, menús y atajos:

- **Pantalla:** historial (doble clic en una línea la reutiliza), línea de entrada y resultado.
  Enter calcula, Esc borra, ↑ ↓ recuperan entradas anteriores. Un operador al empezar
  continúa desde el último resultado (`ans`).
- **Teclas de calculadora clásica:** *Min* guarda en la memoria, *MR* la recupera, *M+* le
  suma; la tecla *M0* elige una de las 10 memorias (M0-M9) y muestra sus valores. La tecla
  *%* hace recargos y descuentos (`250 + 12 %` = 280, `125 - 5 %` = 118.75).
- **Tecla Shift** (o F2): las teclas muestran su segunda función en color, para una sola
  pulsación: *sin* → *sinh* (y las demás hiperbólicas), *ln* → *log₂*, *log* → *logₓy*, *√* → *∛*,
  *eˣ* → *2ˣ*, *10ˣ* → *ʸ√x*, *x²* → *x³*, *xʸ* → *x⁻¹*, *n!* → *nCr*, *π* → *nPr*, *e* → *rand*,
  *Min* → *MC* (borra la memoria), *M+* → *M−*, *cnv>* → *<cnv*, *<<* → *<<1*...
- **Lógica de cálculo** (menú Modo u Opciones):
  - *Algebraica* (la normal): respeta la prioridad de los operadores, `1 + 2 × 3` = 7.
  - *Como se introduce*: sin prioridad, de izquierda a derecha como una calculadora sencilla,
    `1 + 2 × 3` = 9. Sólo afecta a la línea de la calculadora (no a los programas ni a las
    funciones definidas).
  - *RPN* (Ctrl+R entra y sale): notación polaca inversa con pila, como las calculadoras HP.
    La pila (X abajo, Y, Z, T...) ocupa el lugar del historial. `3` Enter `4` `+` da 7; con
    la entrada vacía, Enter duplica x y ⌫ quita x. Las teclas cambian: `=` es *Enter*, `(`
    *x↔y*, `)` *R↓*, `,` *R↑*, *ans* es *LASTx* (último x), *AC* es *CLx*, *Min*/*MR* son
    *STO*/*RCL*. Las funciones toman sus argumentos de la pila (`pmt` toma z, y, x). Con el
    teclado, + − × ÷ ^ escritos después de un número operan sobre la pila. Menú Modo > Pila RPN
    tiene todas las órdenes. Si una operación falla, la pila no cambia.
- **Completar paréntesis** (Opciones, activado por omisión): al calcular se cierran los
  paréntesis que faltan, así `cos(5` + Enter da `cos(5)`. Se cierran al calcular y no al
  escribir un número porque un número puede tener varias cifras (`cos(50`) o seguir con más
  cálculo (`cos(2pi`, `cos(30+15`).
- **Modos** (menú Modo): cada modo tiene su teclado.
  - *Decimal, Hexadecimal, Binario, Octal y Base N* (Ctrl+1 a Ctrl+4). En los modos
    enteros se escribe directamente en la base (`FF + 1`), hay AND/OR/XOR/NOT y
    desplazamientos, la división es entera y el resultado se ajusta al tamaño de palabra
    (8 a 64 bits, con o sin signo: `-1` en 16 bits es `FFFF`).
  - *Ángulo* `12°30'15"`, *Tiempo* `1:30:15`, *Pies y pulgadas* `5' 7 1/2"`, *Números
    romanos* `MCMXCIV` y *Dirección IP* `192.168.1.10` (Ctrl+5 a Ctrl+9). Estos valores
    se pueden escribir en cualquier modo; el modo decide cómo se muestra el resultado.
  - **Cronómetro** (modo Tiempo): *inicio*, *parar*, *vuelta* (congela la pantalla y sigue
    contando), *a cero*, *cuenta* (cuenta regresiva desde lo escrito, p. ej. `0:05:00`, o desde
    el tiempo mostrado; avisa con un sonido al llegar a cero) y *ahora* (la hora actual; *ahora*
    y luego *inicio* hacen un reloj). Con la entrada vacía, → inicia, ← para, ↑ marca vuelta y
    ↓ pone a cero; también F5-F9 y F4. Al parar, el tiempo queda en `ans` (en horas, como
    `1:30:00`) para usarlo en un cálculo o guardarlo en una memoria.
  - **Tabla ASCII** (tecla *ASCII* en los modos enteros, Herramientas > Tabla ASCII o Ctrl+Mayús+A): los
    códigos 0-127 en la base del modo, con el carácter y su descripción (los de control, con
    su secuencia `^C` y su nombre). Doble clic o Enter escribe el código en la calculadora.
  - *Fracciones* (`1 1/2 + 2/3` = `2 1/6`), *Estadística* (Dat agrega datos; n, Σx, x̄,
    σn, σn−1, mediana...) y *Finanzas* (pago, VA, VF, nper y tasa, como en las hojas de cálculo; desde la 1.2 también
    VPN, TIR, TIRM, valor presente de flujos de caja, período de recuperación, interés y capital
    de cada cuota, tasa efectiva y nominal, y depreciación SLN, DDB, SYD y DB).
  - **Cuadro Tasa** (tecla *Tasa…* del modo Finanzas o Herramientas > Tasa de interés y
    porcentajes, Ctrl+Mayús+T): la tasa de interés (nominal anual, efectiva anual o por período de pago),
    vencida o anticipada (descuento), la capitalización (1 a 365 veces al año o continua), los
    pagos por año, si los pagos son al inicio o al final, y los porcentajes de impuesto, margen
    (sobre el costo o sobre el precio de venta) y descuento. Muestra al momento la tasa por
    período, la efectiva anual y la nominal equivalentes. Son los valores por omisión de las
    finanzas: las teclas *pago*, *VA*, *VF*, *nper*, *VPN*... escriben `tasa_periodo()` como
    tasa (se puede borrar y escribir un número), y `pmt`, `pv`, `fv`, `nper`, `rate`, `ipmt`,
    `ppmt`, `cumipmt` y `cumprinc` usan el tipo de pago del cuadro cuando no se escribe. Las
    teclas *i*/*EA* dan la tasa por período y la efectiva anual; *+Imp*/*−Imp*, *M/U*/*−M/U* y
    *D/C*/*−D/C* agregan o quitan el impuesto, el margen y el descuento. Se guarda con la
    configuración.
  - *Complejos* (`(3+4i)*(1-2i)` = `11-2i`, `sqrt(-4)` = `2i`) y *Matrices* (`[1, 2; 3, 4]`,
    `det`, `inv`, `solve`...). En el modo Matrices la pantalla de la calculadora muestra una
    cuadrícula (hasta 12×12, con barras de desplazamiento) para escribir los valores, sobre el
    historial; Ver > Cuadrícula de matrices (Ctrl+K) pasa a ese modo.
- **Conversión de unidades** (Ctrl+U o la tecla *unid*): longitud, área, volumen, masa,
  tiempo, velocidad, temperatura, presión, energía, potencia, fuerza, ángulo, datos,
  frecuencia, viscosidad, densidad, caudal, consumo de combustible (L/100 km, km/L, mpg) y
  las monedas del euro. Las unidades están en la tabla `unidades` y se pueden editar.
  Después de insertar una conversión, las teclas *cnv>* y *<cnv* la repiten (y la inversa).
- **Conversión de monedas** (Herramientas, Ctrl+Mayús+O): 206 monedas (159 monedas vigentes con los DEG del
  FMI, oro, plata, platino, paladio y 43 criptomonedas) con nombres en español e inglés. Se escribe la cantidad y
  se eligen las monedas de origen y destino (⇄ las intercambia); se ven el resultado, la tasa
  en los dos sentidos y su fecha. La lista de abajo muestra cuánto es la cantidad en cada
  moneda, se busca por código o nombre (sin importar tildes) y las favoritas (★) van primero.
  *Actualizar tasas* baja las del día de internet: las de [fawazahmed0/exchange-api](https://github.com/fawazahmed0/exchange-api)
  (gratuitas, diarias, con una réplica si la primera dirección falla) y, para el peso
  colombiano, la TRM oficial de la Superintendencia Financiera publicada en datos.gov.co. Un
  solo archivo trae todas las monedas, porque cualquier par se calcula pasando por el dólar.
  Las tasas se guardan en la tabla `monedas` con su fecha y su fuente, y sirven sin conexión.
  En Opciones, *Actualizar las tasas de las monedas una vez al día al abrir* lo hace solo, en
  segundo plano. En fórmulas: `divisa(100, "USD", "COP")` (también `currency`).
- **Constantes físicas** (Ctrl+F): 46 constantes CODATA 2022 con su unidad; búsqueda, grupos,
  orden por columna, insertar el valor o `constante("h")` (en inglés, `constant("h")`), y agregar, modificar o borrar.
- **Tabla periódica** (Ctrl+P): los 118 elementos en su lugar, coloreados por categoría.
  Los elementos sin isótopos estables llevan el símbolo de radiactividad. Un clic abre la
  **ficha** del elemento con todos sus datos:
  nombre en español e inglés, masa, grupo, período, bloque, estado, configuración electrónica,
  electronegatividad, radio, energía de ionización, afinidad electrónica, estados de
  oxidación, puntos de fusión y ebullición (K y °C), densidad y año de descubrimiento. Un clic
  en un valor en color lo inserta en la calculadora; *Copiar todo* copia la ficha. Doble clic
  (o Enter) inserta la masa; *Insertar búsqueda* inserta `buscar("elementos", ...)` (en inglés, `lookup("elements", ...)`). Las
  flechas recorren los elementos y la ficha los sigue; Espacio la abre.
- **Partículas elementales** (Herramientas > Partículas elementales): 51 partículas dibujadas como
  círculos por secciones (quarks, leptones, bosones de gauge, Higgs, bariones y mesones) y
  coloreadas por tipo. Un clic abre su ficha: masa en MeV/c², kg y u, carga, espín, vida
  media, momento magnético, momento dipolar eléctrico, antipartícula, contenido de quarks y
  notas (PDG 2024). El interruptor *Antipartículas* (o la tecla A) muestra las antipartículas (con la carga, el
  momento magnético y los quarks cambiados). *Ver como tabla* abre la tabla `particulas` en
  la ventana Tablas; también con `buscar("particulas", "simbolo", "mu", "masa_MeV")`.
- Las dos tablas tienen los nombres en español y en inglés (`nombre` y `nombre_en`): las
  ventanas muestran el del idioma de la interfaz.
- **Calculadora nutricional** (Ctrl+N): 523 alimentos (arepa, patacón, yuca, fríjol cargamanto,
  lulo, uchuva, guanábana, empanadas, tamales, pupusas, quesos, carnes, frutas, verduras, platos
  del mundo...) con calorías, proteína, grasa,
  carbohidratos y fibra. La cantidad se escribe en g, kg, oz, lb o en medidas caseras
  (1 taza, 1 huevo grande, 1 cucharada, 1 puñado; cada alimento muestra sólo sus medidas) y *Agregar al plato* suma una comida
  completa. El gráfico *Plato saludable* compara esa comida con el método del plato (la mitad
  de verduras, un cuarto de proteínas y otro de carbohidratos; modelo del Minsa o de Harvard y
  Canadá) y dice cuánto agregar o quitar. *Vitaminas y minerales...* muestra 10 minerales y 12
  vitaminas de la porción y del plato, con el porcentaje del valor diario, y abre la ficha del
  alimento en el USDA (ver [docs/FUENTES_ALIMENTOS.md](docs/FUENTES_ALIMENTOS.md)). Un clic en el encabezado de una columna ordena (p. ej. por proteína). Datos de USDA FoodData Central en las tablas `alimentos` y `porciones`,
  que se pueden editar.
- **Calorías y proteína** (Ctrl+G): metabolismo basal con Mifflin-St Jeor, Harris-Benedict
  (revisada u original) o Katch-McArdle, gasto diario según la actividad, calorías para mantener,
  bajar o subir de peso (con aviso si quedan bajo el mínimo recomendado) y la proteína diaria
  según el ejercicio, con su reparto por comida. La calculadora nutricional muestra qué parte de
  esa meta cubre el plato.
- **Pomodoro** (Herramientas > Pomodoro, Ctrl+D): minutos de estudio, de descanso, número de ciclos y
  descanso final. Al terminar cada período suena un aviso (uno para el estudio y otro distinto
  para el descanso) y una ventana modal dice qué terminó y qué sigue; el siguiente empieza al
  aceptarla. Se puede pausar, saltar un período o detener por completo, también desde el aviso.
  Sigue aunque se cierre su ventana: el tiempo se ve en el título de la calculadora.
- **Gráficas de funciones** (Herramientas > Gráficas de funciones, Ctrl+Mayús+G): hasta cuatro funciones
  de `x` (y1 a y4), cada una con su color y su casilla para mostrarla u ocultarla. Usan todo lo de
  la calculadora: `2*sin(x - pi/4) + 1`, `tan(x)`, `f(x)^2` con una función propia `f`. La unidad
  de x es radianes (marcas en múltiplos de π: π/2, π, 3π/2...) o grados (90°, 180°...); la
  primera vez se toma la de la calculadora. La rueda del ratón acerca o aleja (con Mayús sólo x,
  con Ctrl sólo y), arrastrar mueve el plano, doble clic vuelve a la vista inicial y las flechas,
  `+` y `-` hacen lo mismo con el teclado. Al pasar el ratón se ven x e y de cada curva. La vista
  se puede escribir (`-2pi` a `2pi`) y la *y automática* se ajusta a las funciones. Donde la
  función salta al infinito (asíntotas de `tan`) la curva se corta y se marca una línea punteada.
  El **análisis** de la función elegida da el corte con el eje y, el período, la amplitud, la
  línea media, la frecuencia angular B y el desfase respecto de `sen x`, los máximos, los mínimos,
  los ceros y las asíntotas, escritos como fórmulas (`x = π/4 + k·2π`). El **modelo**
  `y = A·f(B·x + C) + D`, con `f` seno, coseno o tangente, arma la función y la pone en y1.
  *Nombres de los ejes* rotula x, -x, y y -y en los extremos del plano (se puede quitar).
  *Copiar imagen* lleva la gráfica al portapapeles.
- **Calculadora de fechas** (Herramientas > Calculadora de fechas, Ctrl+Mayús+D): día, mes y año de las
  fechas *Desde* y *Hasta* (con el día de la semana y el botón *Hoy*) y la diferencia en años,
  meses, semanas y días, más el total de días; si *Hasta* es anterior dice "atrás". Por ejemplo,
  del 20 de agosto al 15 de diciembre de 2026: 3 meses, 3 semanas y 4 días, total 117 días. Se
  puede contar también el último día, intercambiar las fechas e insertar el total en la
  calculadora. Abajo, sumar o restar días, semanas, meses o años a la fecha *Desde*.
- **Acerca de** (Ayuda > Acerca de AmazingCalc): versión, autores, correo, repositorio de
  GitHub, fecha y licencia.
- **Menús:** *Archivo*, *Modo*, *Formato* (formato y dígitos, unidad de ángulo), *Ver* (lo que
  cambia la ventana de la calculadora: memoria y funciones, cuadrícula de matrices, limpiar
  historial, *Siempre visible* y *Teclado horizontal*), *Herramientas* (tablas, unidades,
  constantes, tabla periódica, partículas, ASCII, gráficas, fechas, nutrición, calorías,
  Pomodoro, opciones y atajos, en grupos separados) y *Ayuda*. *Teclado horizontal* (Ctrl+Mayús+H) pone las funciones
  a la izquierda y las teclas principales a la derecha, para pantallas anchas.
- **Atajos de teclado** (Herramientas > Atajos de teclado, Ctrl+Mayús+K): todas las órdenes (abrir
  ventanas, cambiar de modo, cronómetro, Shift...) pueden tener un atajo con Ctrl, Alt o Mayús
  y una letra o un número, o una tecla F1-F12. *Cambiar* espera la combinación nueva, *Quitar*
  la deja sin atajo y *Valores de fábrica* vuelve a los de siempre. Los menús muestran el atajo
  actual. De fábrica: Partículas Ctrl+Mayús+P, Fracciones Ctrl+0, Estadística Ctrl+Mayús+E,
  Finanzas Ctrl+Mayús+I, Complejos Ctrl+Mayús+C, Matrices Ctrl+Mayús+M, Gráficas Ctrl+Mayús+G,
  Fechas Ctrl+Mayús+D, Monedas Ctrl+Mayús+O, Tasa de interés Ctrl+Mayús+T, Limpiar historial
  Ctrl+L, además de los de siempre.
- **Guardar datos como / Cargar datos** (menú Archivo, Ctrl+Mayús+S y Ctrl+O): guardan en un
  `.ncp` las funciones, memorias, variables y datos de estadística, para llevarlos a otro equipo
  o tener varios juegos de datos. Al cargar, lo actual se guarda antes en
  `datos/sesion_anterior.ncp`.
- **Ayuda al pasar el ratón:** cada tecla, menú y control de las ventanas tiene una explicación.
  En las teclas, el globo dice qué hace, la sintaxis y un ejemplo (`sin(30) = 0.5`), la función con
  Shift y, en RPN, qué toma de la pila; en la barra de estado sale un resumen de una línea. En
  Opciones > *Ayuda* se elige *Globos y barra de estado*, *Sólo barra de estado*, *Sólo globos* o
  *Desactivada*.
- **Opciones** (Herramientas > Opciones): idioma de toda la interfaz y de los mensajes (español o
  inglés; la primera vez está en inglés) y tema **Claro**, **Oscuro** o **Ámbar**
  para todas las ventanas; lógica de cálculo, *Completar paréntesis* y **Ayuda** (ver abajo). En *Pantalla*: símbolo decimal (punto o coma), separador de miles
  (ninguno, coma, punto, espacio o apóstrofo), alineación, fuente y colores del resultado.
  La entrada se sigue escribiendo con punto decimal. Los cambios se ven al momento y se
  guardan al salir. *Valores de fábrica* borra la configuración (guardada en la base de datos: idioma, tema,
  pantalla, modo, teclado y atajos) y vuelve a abrir AmazingCalc; no toca las funciones, las
  memorias ni las tablas.
- **Editor de programas** (Ctrl+E): abrir y guardar `.ncp`, ejecutar con F5, salida de
  `print` y la línea con error resaltada. Lo que define queda disponible en la calculadora.
- **Tablas** (Ctrl+T): muestra y edita las tablas de la base de datos. **Buscar** mientras se
  escribe (sin tildes ni mayúsculas, en los dos idiomas; `=gas` busca la celda exacta) y limitarlo
  a una columna; ordenar con un clic en el título. Doble clic, F2 o escribir edita la celda
  (Enter guarda, Esc cancela, Tab pasa a la siguiente); Enter o *Insertar* la lleva a la
  calculadora. Varias filas a la vez, *Deshacer* (Ctrl+Z) y *Rehacer* (Ctrl+Y), copiar y pegar con
  Excel (Ctrl+C, Ctrl+V). El botón **Más ▾** inserta o duplica filas, restaura filas o tablas de
  fábrica, cambia los títulos de una columna, borra columnas, renombra, duplica o borra tablas
  propias y hace una copia de la base. *Importar CSV...* y *Exportar CSV...* pasan datos a otros
  programas. Detalles en [docs/BASE_DE_DATOS.md](docs/BASE_DE_DATOS.md#la-ventana-tablas).
  Los títulos y los datos salen en el idioma de la interfaz; **Mostrar todas las columnas**
  enseña la tabla tal como es.
- **Archivo > Restaurar base de datos de fábrica...** vuelve a poner las tablas que vienen con
  AmazingCalc (con una copia previa en `datos/respaldos/`); **Archivo > Hacer copia de la base de
  datos** guarda una copia cuando quiera.
- **Memoria y funciones** (Ctrl+M): variables y funciones guardadas; insertar u olvidar.
- La sesión y la configuración (posición, modo, idioma, tema, atajos) se guardan al salir
  (`datos/sesion.ncp` y la base de datos).

## Usar la consola

```
build/ncalc                  # interactivo (en Linux: build/Linux/ncalc)
build/ncalc -e "nCr(10,5)"   # una expresión
build/ncalc programa.ncp     # un archivo de programa (ver ejemplos/)
```

Los mensajes salen en inglés; en español con `:idioma es` (o `:language es`) dentro de la
consola, o con la variable de entorno `NCALC_IDIOMA=es` (o `NCALC_LANGUAGE=es`). Las funciones de tablas tienen nombre en inglés
(`lookup`, `cell_value`, `show_table`...) y las tablas y columnas se pueden nombrar por su
título en inglés: `lookup("elements", "symbol", "Fe", "atomic mass (u)")`. Los comandos de la consola
también tienen los dos nombres (`:guardar` o `:save`, `:tabla` o `:table`, `:ver` o `:view`...).

Ejemplo de sesión:

```
[DEG] > r = 2
  = 2
[DEG] > area(r) = pi r^2
[DEG] > area(3)
  = 28.2743338823
[DEG] > fib(n) = if(n < 2, n, fib(n-1) + fib(n-2))
[DEG] > fib(20)
  = 6765
[DEG] > :hex
[DEG base 16] > 255 + 1
  = 100
```

## Pruebas

```powershell
.\build.ps1 test     # Windows
```

```sh
make test            # Linux
```

- `tests/test_core.c`: 590 pruebas del motor (operadores, modos, lenguaje, base de datos, migración
  desde la 1.1, finanzas, formato, fechas y funciones para las gráficas...).
- `tests/test_comunes.c`: 659 pruebas de la lógica común (búsqueda, orden, copiar y pegar de la
  ventana Tablas; minerales y vitaminas comparados con el USDA, totales del plato, ciclo completo del Pomodoro, pausa, límites y sonidos; marcas de los
  ejes, curvas, asíntotas y análisis de las gráficas; textos de las fechas).
- En Windows, `build.ps1 test` revisa además que cada texto de la interfaz y cada columna de las
  tablas tenga su traducción (`herramientas/revisar_textos.ps1`).

## Datos y fuentes

| Tabla | Fuente |
|---|---|
| `elements` (`elementos`) | Pesos atómicos estándar de IUPAC (CIAAW) y datos de PubChem (NIH) |
| `particles` (`particulas`) | Particle Data Group, *Review of Particle Physics* 2024 |
| `constants` (`constantes`) | CODATA 2022 (NIST) |
| `units` (`unidades`) | Definiciones del SI y factores de conversión estándar; tasas fijas de conversión al euro |
| `foods`, `portions` (`alimentos`, `porciones`) | USDA FoodData Central, SR Legacy y FNDDS 2021-2023 (dominio público): un registro por alimento, en [docs/FUENTES_ALIMENTOS.md](docs/FUENTES_ALIMENTOS.md) |
| Valores diarios | FDA, 21 CFR 101.9 |

Una celda vacía en una tabla significa que la fuente no tiene el dato; no se estima. Todas las
tablas se pueden editar o ampliar desde **Herramientas > Tablas**; los datos de fábrica están también
en CSV en `datos/fuente/`.

## Documentación

- [docs/ESPECIFICACION.md](docs/ESPECIFICACION.md): todas las funciones y su estado.
- [docs/LENGUAJE.md](docs/LENGUAJE.md): referencia del lenguaje de programación.
- [docs/BASE_DE_DATOS.md](docs/BASE_DE_DATOS.md): base de datos, ventana Tablas, consultas, `sql()`, migración y restauración.
- [docs/FUENTES_ALIMENTOS.md](docs/FUENTES_ALIMENTOS.md): fuentes de cada alimento.

## Origen y licencia de Calc98

AmazingCalc es un proyecto **original e independiente**. Se inspira en las funciones de Calc98, de
Flow Simulation Limited, y respeta su licencia: no se descompiló, desensambló ni se aplicó ingeniería
inversa a Calc98, y no se usan sus recursos, archivos de datos, nombre ni marca. Sólo sirvieron de
referencia su documentación de ayuda y su comportamiento visible. Todo el código, el diseño y los
datos son propios o vienen de las fuentes públicas citadas arriba.

## Licencia

Copyright © 2026 Jose Luis Montero Castellanos y Jose Luis Montero Laguado
([jlmonterol@outlook.com](mailto:jlmonterol@outlook.com)).
Repositorio: <https://github.com/jlmonterol/amazingcalc>

AmazingCalc se distribuye bajo la [licencia MIT](LICENSE): se puede usar, copiar, modificar y
distribuir libremente, también con fines comerciales, siempre que se conserve el aviso de copyright
y de la licencia. Se entrega sin garantía.

Los datos de las tablas vienen de las fuentes públicas citadas en [Datos y fuentes](#datos-y-fuentes),
que conservan sus propias condiciones de uso.
