# Especificación funcional — calculadora programable AmazingCalc 1.0

Proyecto original, escrito desde cero en C. Calc98 (© Flow Simulation Limited) se usa
**solo como referencia funcional** a partir de su documentación de ayuda y de su uso
normal. No se descompila, desensambla ni reutiliza ningún código, gráfico, texto,
nombre o recurso de Calc98.

## 1. Arquitectura

```
nueva_calc/
├── src/core/      Motor en C11 puro (sin dependencias, igual en Windows y Linux)
├── src/cli/       Consola de texto (pruebas y uso por scripts)
├── src/gui/win32/ Interfaz nativa Windows (API Win32, sin DLL extra)
├── src/gui/gtk/   Interfaz nativa Linux (GTK 3 del sistema)
├── src/gui/common/ Común a las dos interfaces: teclados de los modos, temas y traducciones
├── tests/         Pruebas automáticas del motor
└── docs/
```

Objetivo de tamaño: **300–600 KB** por plataforma, sin dependencias que distribuir.

## 2. Inventario de funciones (referencia: lo que ofrece una calculadora científica completa)

Estado: ✅ hecho en el motor · ⏳ pendiente

### 2.1 Lógica de entrada
| Función | Estado |
|---|---|
| Algebraica (con prioridad de operadores y paréntesis) | ✅ |
| "Como se introduce" (sin prioridad, estilo calculadora simple) | ✅ (`calc_set_as_entered`, sólo la línea de la calculadora) |
| RPN (pila, Enter, x↔y, R↓, R↑, LASTx, STO/RCL, CLx) | ✅ (`calc_rpn_*`; pila de 32 niveles) |
| Completar los paréntesis que faltan al calcular (opción) | ✅ |

### 2.2 Aritmética y científicas
| Función | Estado |
|---|---|
| + − × ÷, cambio de signo, paréntesis | ✅ |
| Porcentaje (%, recargo, descuento: `250 + 12%` = 280) | ✅ |
| 1/x, x², √x, x^a, raíz a-ésima | ✅ |
| log, ln, logaritmo en base arbitraria, exp | ✅ |
| sin cos tan y sus inversas; hiperbólicas e inversas | ✅ |
| Modo de ángulo: grados, radianes, gradianes | ✅ |
| Factorial, nPr, nCr, gamma | ✅ |
| Polar ↔ rectangular | ⏳ (ya existen `hypot` y `atan2`) |
| Constantes π, e | ✅ |
| Memoria (Min, MR, M+ con 10 memorias M0-M9, variables `mem0`..`mem9`) | ✅ |

### 2.3 Modos numéricos
| Función | Estado |
|---|---|
| Decimal | ✅ |
| Modos que cambian el teclado (menú Modo, Ctrl+1 a Ctrl+9) | ✅ |
| Binario, octal, hexadecimal: se escribe directamente en la base (`FF`, `777`, `1010`) | ✅ |
| Base N (2 a 36), entrada y salida | ✅ |
| Complemento a dos con tamaño de palabra 8/16/32/64 bits, con o sin signo; división entera | ✅ |
| Operadores de bits: AND OR XOR NOT, desplazamientos | ✅ |
| Sexagesimal: ángulo (° ′ ″) y hora (h:m:s), escritura directa y presentación | ✅ |
| Números romanos (1 a 3999) | ✅ |
| Dirección IPv4 (escritura directa, máscaras con AND) | ✅ |
| Fracciones (denominador máximo, impropias, números mixtos 1 1/2) | ✅ |
| Pies/pulgadas, con fracciones de 1/16 | ✅ |
| Números complejos (modo Complejos: `3+4i`, `sqrt(-1)`) | ✅ |
| Matrices: `[1, 2; 3, 4]`, `A[i, j]`, det, inv, solve; cuadrícula dentro de la pantalla en el modo Matrices | ✅ |

### 2.4 Formato de pantalla
| Función | Estado |
|---|---|
| Normal, fijo, científico, ingeniería, nº de dígitos | ✅ |
| Símbolo decimal (punto/coma) y separador de miles (coma, punto, espacio, apóstrofo) | ✅ |
| Alineación, fuente y colores del resultado | ✅ |

### 2.5 Estadística
| Función | Estado |
|---|---|
| Entrada de datos, n, suma, suma de cuadrados, media, media geométrica, mediana | ✅ |
| Desviación estándar poblacional y muestral | ✅ |

### 2.6 Financieras
| Función | Estado |
|---|---|
| Tasas de interés e impuestos | ✅ (porcentajes con la tecla %) |
| Pago de ahorro, pago de préstamo, interés, plazo, plazo de anualidad, valor presente/futuro | ✅ (`pmt`, `rate`, `nper`, `pv`, `fv`) |
| Interés y capital de cada cuota y acumulados, tasa efectiva y nominal, crecimiento y duración | ✅ (`ipmt`, `ppmt`, `cumipmt`, `cumprinc`, `effect`, `nominal`, `rri`, `pduration`) (1.2) |
| Flujos de caja: VPN, valor presente del flujo, TIR, TIR modificada, período de recuperación simple y descontado | ✅ (`npv`, `pvcf`, `irr`, `mirr`, `payback`, `dpayback`; flujos como argumentos o con Dat) (1.2) |
| Depreciación: línea recta, saldo doblemente decreciente, suma de dígitos, saldo fijo decreciente | ✅ (`sln`/`sld`, `ddb`, `syd`, `db`) (1.2) |
| Cuadro Tasa (tecla *Tasa…* o Ctrl+Mayús+T): tasa nominal, efectiva o por período, vencida o anticipada, capitalización (1 a 365 o continua), pagos por año, pagos al inicio o al final, impuesto (TAX), margen (M/U, sobre el costo o sobre el precio) y descuento (D/C), con las tasas equivalentes al momento; son los valores por omisión de las finanzas (`tasa_periodo()` en las teclas, tipo de pago por omisión) y se guardan con la configuración. Teclas *i*/*EA*, *+Imp*/*−Imp*, *M/U*/*−M/U*, *D/C*/*−D/C* | ✅ (1.3) |

### 2.7 Base de datos científica
| Función | Estado |
|---|---|
| Conversión de unidades: tabla editable `unidades` (20 magnitudes, ~180 unidades: también viscosidad, densidad, caudal, consumo de combustible y monedas del euro), función `convertir`, ventana Ctrl+U y teclas cnv> / <cnv | ✅ |
| Constantes físicas CODATA 2022 (tabla `constantes`, función `constante`, ventana Ctrl+F con búsqueda y editor) | ✅ |
| Conversión de monedas: 206 monedas, metales y criptomonedas (tabla `monedas`), función `divisa`, ventana (Ctrl+Mayús+O) con búsqueda, favoritas, intercambio e insertar; tasas del día de internet (fawazahmed0 y TRM de Colombia) en otro hilo, guardadas para usarlas sin conexión, y actualización diaria opcional al abrir (función propia, no está en Calc98) | ✅ (1.3) |
| Propiedades de materiales | ⏳ |
| Tabla periódica (118 elementos, tabla `elementos`) | ✅ datos, ventana gráfica (Ctrl+P) y ficha de cada elemento |
| Partículas elementales (51, PDG 2024, tabla `particulas`) | ✅ diagrama por secciones, antipartículas y ficha de cada partícula |
| Calculadora nutricional: 523 alimentos (Colombia, Latinoamérica y el mundo) y 700 medidas caseras (USDA SR Legacy y FNDDS), tablas `alimentos` y `porciones`, ventana Ctrl+N con plato y totales (función propia, no está en Calc98) | ✅ |
| Vitaminas y minerales de cada alimento y del plato (22 nutrientes, USDA SR Legacy), con % del valor diario (FDA) y enlace a la fuente | ✅ |
| Calorías y proteína (Ctrl+G): metabolismo basal (Mifflin-St Jeor, Harris-Benedict revisada y original, Katch-McArdle), gasto diario con 5 factores de actividad, objetivos para bajar o subir de peso, proteína por kilo según la actividad y reparto de las calorías; enlazada con la calculadora nutricional (función propia) | ✅ |

> Los datos (unidades, constantes, elementos) se compilarán a partir de fuentes públicas
> (CODATA, NIST, IUPAC), no copiados del archivo de propiedades de Calc98.

### 2.8 Utilidades
| Función | Estado |
|---|---|
| Cronómetro, cuenta regresiva y hora actual (modo Tiempo: teclas inicio, parar, vuelta, a cero, cuenta y ahora; flechas → ← ↑ ↓ con la entrada vacía; el tiempo queda en `ans` en horas) | ✅ |
| Pomodoro: estudio, descanso, ciclos y descanso final, con aviso modal y dos sonidos, pausa, saltar y detener (Herramientas > Pomodoro, Ctrl+D; función propia, no está en Calc98) | ✅ |
| Tabla ASCII (0-127, en la base del modo; tecla ASCII en los modos enteros, Herramientas > Tabla ASCII, Ctrl+Mayús+A) | ✅ |
| Gráficas de funciones: hasta 4 funciones de x, radianes (marcas en π) o grados, zoom y desplazamiento con el ratón, valores bajo el cursor, asíntotas, análisis (período, amplitud, línea media, desfase, máximos, mínimos, ceros), modelo A·f(B·x + C) + D y copiar imagen (Herramientas > Gráficas de funciones, Ctrl+Mayús+G; versión 1.1, no está en Calc98) | ✅ |
| Calculadora de fechas: diferencia en años, meses, semanas y días y total de días, contar el último día, sumar o restar días, semanas, meses o años; funciones `dias_entre`, `sumar_dias`, `sumar_meses`, `dia_semana`, `hoy` (Herramientas > Calculadora de fechas, Ctrl+Mayús+D; versión 1.1) | ✅ |
| Acerca de: versión, autor, correo, GitHub, fecha y licencia (versión 1.1) | ✅ |
| Guardar datos como / Cargar datos (funciones, memorias, variables y datos de estadística en un `.ncp`; antes de cargar se guarda lo actual en `sesion_anterior.ncp`) | ✅ |
| Valores de fábrica (Opciones: borra `ventana.ini` y vuelve a abrir AmazingCalc; no toca funciones, memorias ni tablas) | ✅ |
| Copiar/pegar pantalla | ⏳ |
| Atajos de teclado configurables (Herramientas > Atajos de teclado, Ctrl+Mayús+K; se guardan en `ventana.ini`) | ✅ |
| Tecla Shift (segunda función: sinh, log₂, ∛, nCr, MC, M−, <cnv, <<1...; F2) | ✅ |
| Teclado horizontal (funciones a la izquierda, teclas principales a la derecha; Ctrl+Mayús+H) | ✅ |
| Idioma de la interfaz y de los mensajes: español e inglés (Herramientas > Opciones; `:idioma` en la consola) | ✅ |
| Temas Claro, Oscuro y Ámbar en todas las ventanas | ✅ |
| Ayuda al pasar el ratón: globo (qué hace, sintaxis, ejemplo, Shift, RPN) y barra de estado en teclas, menús y ventanas secundarias; Opciones > Ayuda con 4 opciones (versión 1.2; textos en `gui/common/ayuda.c`) | ✅ Windows, ⏳ Linux |

## 3. Funciones nuevas: programabilidad

| Función | Estado |
|---|---|
| Variables con nombre: `a = 3.5`, variable `ans` | ✅ |
| Funciones de usuario: `f(x, y) = x^2 + y` (con recursión) | ✅ |
| Varias instrucciones por línea con `;` | ✅ |
| Comparaciones y lógica: `== != < <= > >= && \|\| !` | ✅ |
| Condicional en expresión: `if(cond, a, b)` | ✅ |
| Multiplicación implícita: `2pi`, `3(4+1)` | ✅ |
| Bloques `if / elif / else`, `while`, `for ... step`, `break`, `continue` | ✅ |
| Funciones con bloque (`func ... end`), `return`, variables locales y `global` | ✅ |
| Texto: literales, concatenación, `str`, `num`, `len`, `print` | ✅ |
| Protección contra bucles infinitos y cancelación | ✅ |
| Programas en archivos (`.ncp`), `:load` en la consola | ✅ |
| Sesión: funciones y memoria se guardan al salir y se cargan al iniciar | ✅ |
| Base de datos SQLite (1.2) con consultas desde el lenguaje y `sql()` de sólo lectura, importar y exportar CSV, migración desde la 1.1, copia de fábrica para restaurar y copias de seguridad (ver [BASE_DE_DATOS.md](BASE_DE_DATOS.md)) | ✅ |
| Ventana Tablas: búsqueda, filtro por columna, orden, varias filas, deshacer y rehacer, copiar y pegar con Excel, restaurar filas o tablas de fábrica, renombrar, duplicar y borrar tablas propias (1.2) | ✅ |
| Editor de tablas en el visor: celdas, filas, columnas, tabla nueva, deshacer, guardado al momento, convivencia con Excel (función propia, no está en Calc98) | ✅ |
| Grabación de secuencias de teclas como programa | ⏳ |
| Editor de programas en la GUI (F5, sangría automática, marca la línea con error) | ✅ |
| Ejecución paso a paso / botón para detener un programa | ⏳ |
| Gráficas de funciones | ⏳ (idea) |
| Resolución numérica de ecuaciones, derivada e integral numérica | ⏳ (idea) |

## 4. Hoja de ruta

1. ✅ Motor + consola: expresiones, variables, funciones de usuario.
2. ✅ Lenguaje de programación (ver [LENGUAJE.md](LENGUAJE.md)).
2b. ✅ Base de datos integrada (tablas, persistencia).
3. Modos numéricos: ✅ enteros (Hex, Bin, Oct, Base N, tamaño de palabra). ✅ ángulo y hora sexagesimal, pies/pulgadas, romanos, IP. ✅ fracciones. ✅ complejos y matrices.
4. ✅ Fracciones, estadística y finanzas.
5. ✅ Interfaz Win32: calculadora, editor de programas, visor de tablas y de memoria.
6. ✅ Interfaz GTK 3 para Linux: mismas ventanas que la de Windows; `make install` con lanzador e icono.
7. ✅ Unidades y constantes físicas. Siguen: utilidades.
8. ✅ Opciones: idioma (español/inglés) y temas (Claro, Oscuro, Ámbar).

## 5. Traducciones

Los textos se escriben en español en el código y se traducen al mostrarlos con `calc_tr()`
(motor, `TR()` en `internal.h`) o `T()` (interfaces). Las tablas de pares español → inglés son
`src/core/textos_en.c` (mensajes del motor) y `src/gui/common/textos.c` (menús, ventanas,
teclas, magnitudes y nombres de unidades). Un texto sin traducción se muestra en español; con
la variable de entorno `NCALC_FALTANTES=archivo` se anotan los que falten. Para agregar otro
idioma: un nuevo valor en `CalcLang`, un campo más en `CalcText` y su texto en cada par de las tablas. No se traducen las
palabras del lenguaje (`if`, `buscar`...), los nombres de las tablas y columnas ni los datos.
