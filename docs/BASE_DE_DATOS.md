# Base de datos de AmazingCalc

Desde la versión 1.2 las tablas están en una **base de datos SQLite**, en la carpeta **`datos/`**
que está junto al ejecutable (se puede cambiar con la variable de entorno `NCALC_DATOS` o `NCALC_DATA`; el comando
`:datos` muestra cuál se usa). La carpeta también se puede llamar **`data/`**: si no hay `datos/` con una
base y sí `data/`, se usa esa.

| Archivo | Contenido |
|---|---|
| `datos/amazingcalc.db` | **Base de datos del usuario**: todas las tablas (las que vienen con AmazingCalc y las propias), los títulos de las columnas en español e inglés y la configuración de la ventana |
| `datos/amazingcalc_default.db` | **Copia de fábrica**, de sólo lectura. Viene con el programa y sirve para crear la base la primera vez y para restaurarla |
| `datos/sesion.ncp` | **Sesión**: sus funciones y variables (memoria). Es un archivo de texto aparte; se guarda al salir y se carga al iniciar |
| `datos/respaldos/` | Copias de la base que hace el programa antes de restaurar o borrar algo, y las que usted pida. Si la carpeta se crea con la interfaz en inglés se llama `backups/`; la que ya exista se sigue usando |

- La primera vez que se abre, AmazingCalc crea `amazingcalc.db` a partir de la copia de fábrica.
  Así, un paquete nuevo nunca borra los cambios del usuario.
- **Desde la 1.1:** si en `datos/` están las tablas `.csv` y `ventana.ini` de la 1.1, se pasan a la
  base automáticamente. Las filas que usted cambió o agregó se conservan; los archivos originales
  y una copia quedan en `datos/respaldo-1.1` (con un `LEEME.txt`; en inglés, `backup-1.1` y `README.txt`). Se muestra un resumen de lo que
  se hizo.
- **Restaurar:** *Archivo > Restaurar base de datos de fábrica...* vuelve a poner las tablas de
  fábrica como vienen (las tablas propias no se tocan) y guarda antes una copia en
  `datos/respaldos/`. En la consola: `ncalc --restaurar-base [tabla]`.
- **Copia de seguridad:** *Archivo > Hacer copia de la base de datos* (o en la ventana Tablas,
  *Más ▾*) guarda `datos/respaldos/amazingcalc-AAAAMMDD-HHMMSS.db`.
- La base es un archivo SQLite normal: se puede abrir con [DB Browser for SQLite](https://sqlitebrowser.org/)
  u otro programa, con AmazingCalc cerrado.

## Nombres en inglés y en español

Las tablas y columnas tienen nombre interno en **inglés** (`elements`, `foods`, `name`,
`atomic_mass`...) y conservan los nombres en **español** de la 1.1 como alias, así que los
programas de antes siguen funcionando:

```
dato("elementos", 79, "nombre")      → "Oro"      (alias de la 1.1)
cell_value("elements", 79, "name")   → "Gold"
```

| Tabla | Alias de la 1.1 | Contenido |
|---|---|---|
| `elements` | `elementos` | tabla periódica (118 elementos) |
| `particles` | `particulas` | partículas elementales |
| `units` | `unidades` | unidades de medida |
| `constants` | `constantes` | constantes físicas CODATA 2022 |
| `foods` | `alimentos` | 523 alimentos con macronutrientes, minerales y vitaminas |
| `portions` | `porciones` | 700 medidas caseras |
| `currencies` | `monedas` | 206 monedas, metales y criptomonedas con su tasa por dólar |

Cada tabla y columna tiene además un **título** en los dos idiomas (tabla interna `_titles`), que
es lo que se ve en las ventanas. En el lenguaje, una tabla o columna se puede nombrar por su
nombre, por su alias o por cualquiera de sus títulos.

- **Columnas gemelas.** Los textos que se traducen tienen dos columnas: `name` / `name_es`,
  `group` / `group_es`... Con la interfaz en inglés se ve la inglesa y con la interfaz en español
  la española; la ventana muestra una sola columna. La casilla **Mostrar todas las columnas** de
  la ventana Tablas enseña la tabla tal como es.
- `buscar` busca el valor en la columna y en su gemela: `buscar("alimentos", "nombre",
  "Almonds", "kcal")` encuentra las almendras aunque se escriba el nombre en inglés.
- `herramientas\revisar_textos.ps1` (parte de `.\build.ps1 test`) comprueba que no falten
  traducciones ni títulos.

## Los datos de fábrica en el código fuente

El repositorio guarda los datos de fábrica como CSV en **`datos/fuente/`** (`elements.csv`,
`foods.csv`, `portions.csv`, `_titles.csv`...), para que GitHub muestre qué cambió en cada versión y
cualquiera pueda revisarlos. Al compilar, `make` (o `.\build.ps1`) genera con ellos
`amazingcalc_default.db`; los paquetes de descarga sólo llevan esa base, sin `.csv` sueltos.

## La ventana Tablas

*Herramientas > Tablas* (Ctrl+T) muestra y edita cualquier tabla:

- **Buscar** (Ctrl+F) mientras se escribe, sin distinguir mayúsculas ni tildes y en los dos
  idiomas: varias palabras deben estar todas; `=gas` busca la celda exacta. La lista **en:** limita
  la búsqueda a una columna.
- **Ordenar:** clic en el título de una columna (de menor a mayor, de mayor a menor, sin orden).
- **Editar:** doble clic, F2, *Editar* o empezar a escribir. Enter guarda, Esc cancela, Tab pasa
  a la columna siguiente. Supr vacía la celda. Un número se guarda como número (se acepta la coma
  decimal, `3,5`); entre comillas se guarda como texto (`"007"`).
- **Insertar en la calculadora:** Enter (fuera del editor) o *Insertar*.
- **Varias filas a la vez** (Mayús o Ctrl con el ratón, Ctrl+A todas): borrar, copiar o restaurar.
- **Deshacer y rehacer:** Ctrl+Z y Ctrl+Y (hasta 2000 pasos; una orden sobre muchas filas se
  deshace de una vez).
- **Copiar y pegar con Excel:** Ctrl+C copia la celda (o las filas elegidas) y Ctrl+V pega desde
  la celda elegida; si se pega más de lo que cabe, se agregan filas.
- **Más ▾** (o clic derecho): insertar fila arriba, duplicar fila, copiar con títulos, restaurar
  una fila o la tabla de fábrica, títulos de la columna en español e inglés, borrar columna,
  renombrar, duplicar o borrar la tabla, y hacer una copia de la base.
- **Importar CSV...** y **Exportar CSV...**: el separador (`,` o `;`) y la coma decimal se
  detectan solos.
- **Protecciones:** las tablas que vienen con AmazingCalc no se pueden renombrar ni borrar, ni
  sus columnas de fábrica (los programas y las ventanas las usan); se pueden duplicar y cambiar la
  copia. Antes de borrar una tabla o restaurar una de fábrica se guarda una copia de la base.
- Cada cambio se guarda al momento. Las ventanas que usan la tabla (tabla periódica, partículas,
  unidades, constantes, nutrición) se actualizan solas.

## Funciones

Las tablas y las columnas se nombran con texto entre comillas (por su nombre, su alias o su
título en cualquier idioma, ver arriba). Las columnas también se pueden indicar por número (1 = la
primera). Las filas se numeran desde 1. Las búsquedas de texto no distinguen mayúsculas. Cada
función tiene también un nombre en inglés (`rows` y `cols` ya son de las matrices, por eso las
de tablas se llaman `table_rows` y `table_columns`).

| Función | En inglés | Resultado |
|---|---|---|
| `dato(t, fila, col)` | `cell_value` | valor de una celda |
| `buscar(t, col_clave, valor, col_resultado)` | `lookup` | valor de `col_resultado` en la primera fila donde `col_clave` (o su gemela) = `valor` (error si no existe) |
| `buscar_fila(t, col_clave, valor)` | `lookup_row` | número de la primera fila que coincide, o 0 |
| `filas(t)` · `columnas(t)` · `columna(t, n)` | `table_rows` · `table_columns` · `column_name` | tamaño de la tabla y nombre de la columna n |
| `crear_tabla(t, "col1", "col2", ...)` | `create_table` | crea una tabla vacía |
| `agregar(t, v1, v2, ...)` | `add_row` | agrega una fila; devuelve su número |
| `poner(t, fila, col, valor)` | `set_cell` | cambia una celda |
| `borrar_fila(t, fila)` | `delete_row` | elimina una fila |
| `existe_tabla(t)` | `table_exists` | 1 o 0 |
| `mostrar(t [, desde [, cuántas]])` | `show_table` | imprime la tabla alineada (20 filas por defecto), con los títulos y los textos en el idioma de la interfaz |
| `sql(consulta)` | `sql` | consulta **de sólo lectura** (`SELECT`) en la base. Con una sola fila y una sola columna devuelve ese valor; si no, muestra las filas (hasta 2000) |
| `importar_csv(archivo, t [, reemplazar])` | `import_csv` | crea la tabla `t` con un archivo CSV (o le agrega filas); con `reemplazar` distinto de 0, la reemplaza. Devuelve las filas leídas |
| `exportar_csv(t, archivo [, sep])` | `export_csv` | guarda la tabla en un CSV (separador `","` o `";"`) |
| `convertir(valor, de, a)` | `convert` | conversión de unidades con la tabla `units` (ver abajo); acepta el nombre en inglés (`"inch"`) |
| `constante(nombre)` | `constant` | valor de una constante física de la tabla `constants` (ver abajo); acepta el nombre en inglés |
| `divisa(cantidad, de, a)` | `currency` | conversión de monedas con la tabla `currencies` (ver abajo): `divisa(100, "USD", "COP")` |

Los cambios se guardan al terminar cada cálculo.

## Ejemplos

```
buscar("elementos", "simbolo", "Fe", "masa")        → 55.845
dato("elementos", 79, "nombre")                      → "Oro"
sql("SELECT count(*) FROM foods")                    → 523
sql("SELECT name_es, kcal FROM foods WHERE group_es = 'Frutas' ORDER BY kcal DESC LIMIT 5")

# masa molar a partir de símbolos
func masa(s)
    return buscar("elementos", "simbolo", s, "masa")
end
2 masa("H") + masa("O")                              → 18.015

# contar los gases nobles
n = 0
for z = 1 to filas("elementos")
    if dato("elementos", z, "categoria") == "gas noble" then n = n + 1 end
end
n                                                    → 6

# una tabla propia
crear_tabla("gastos", "fecha", "concepto", "monto")
agregar("gastos", "2026-12-01", "Libros", 35.5)
exportar_csv("gastos", "gastos.csv", ";")
```

## Comandos de la consola

| Comando | Acción |
|---|---|
| `:tabla nombre [desde [cuántas]]` (`:table`) | muestra una tabla |
| `:guardar` (`:save`) | guarda la sesión ahora (también se guarda al salir) |
| `:borrar nombre` (`:delete`) | olvida una variable o función |
| `:vars` · `:funcs` | lista la memoria y las funciones |
| `:datos` (`:data`) | muestra la carpeta de datos |
| `ncalc --restaurar-base [tabla]` (`--restore-database`) | restaura la base de fábrica (o sólo una tabla), con copia previa |

## Tabla periódica

La tabla `elements` (`datos/fuente/elements.csv`) se genera con
[herramientas/generar_elementos.ps1](../herramientas/generar_elementos.ps1) a partir de
datos públicos:

- **Masa:** pesos atómicos estándar abreviados de IUPAC. Para los elementos sin isótopos
  estables se usa el número másico del isótopo más estable.
- **Electronegatividad:** escala de Pauling, vacía donde no hay un valor aceptado.
- **Estado** a 25 °C. Los elementos desde Fm (100) quedan como "desconocido".
- **Nombre en inglés y propiedades físicas:** tabla periódica de PubChem (NCBI, dominio
  público), guardada en [herramientas/fuentes/pubchem_tabla_periodica.csv](../herramientas/fuentes/pubchem_tabla_periodica.csv)
  y descargada de <https://pubchem.ncbi.nlm.nih.gov/rest/pug/periodictable/CSV>.

| columna | contenido |
|---|---|
| `numero`, `simbolo`, `nombre`, `nombre_en` | número atómico, símbolo y nombre en español e inglés |
| `masa` | masa atómica en u |
| `grupo`, `periodo`, `bloque` | lugar en la tabla (sin grupo: lantánidos y actínidos) |
| `categoria`, `estado` (y `categoria_en`, `estado_en`) | familia química y estado a 25 °C |
| `electronegatividad` | escala de Pauling |
| `configuracion` | configuración electrónica (prevista desde Rf) |
| `radio_pm` | radio de van der Waals en pm |
| `ionizacion_eV`, `afinidad_eV` | primera energía de ionización y afinidad electrónica, en eV |
| `oxidacion` | estados de oxidación comunes, p. ej. `+6, +3, +2` |
| `fusion_K`, `ebullicion_K` | puntos de fusión y ebullición en K |
| `densidad_g_cm3` | densidad en g/cm³ |
| `descubrimiento` | año, o `antigüedad` |
| `radiactivo` | 1 si no tiene ningún isótopo estable (Tc, Pm y del Bi en adelante), si no 0 |

```
buscar("elementos", "nombre_en", "Gold", "numero")      → 79
buscar("elementos", "simbolo", "Fe", "fusion_K")        → 1811
```

Se pueden agregar columnas editando el CSV. La ventana **Herramientas > Tabla periódica** (Ctrl+P)
dibuja la tabla con estos datos (columnas `numero`, `simbolo`, `periodo` y, si están, `grupo`,
`categoria`...); los elementos sin grupo se colocan en las filas de lantánidos y actínidos. Un
clic abre la ficha del elemento con todas las columnas de arriba.

## Partículas elementales

La tabla `particles` (`datos/fuente/particles.csv`) se genera con
[herramientas/generar_particulas.ps1](../herramientas/generar_particulas.ps1). Tiene 51
partículas: los 6 leptones, los 6 quarks, los bosones de gauge (fotón, gluón, W, Z), el bosón
de Higgs, 14 bariones (protón, neutrón, Λ, Σ, Ξ, Ω, las cuatro Δ(1232) y Λc) y 20 mesones (π,
K, K*, η, η′, ρ, ω, φ, D, Ds, J/ψ, B, Bs, Υ). Columnas:

| columna | contenido |
|---|---|
| `simbolo` | nombre ASCII para buscar: `e`, `mu`, `nue`, `u`, `W`, `p`, `pi+`, `KS`... |
| `signo` | símbolo con letras griegas y carga: μ⁻, Σ⁺, K⁰... |
| `nombre`, `nombre_en` | nombre en español e inglés |
| `tipo`, `tipo_en`, `generacion` | leptón, quark, bosón de gauge, bosón escalar, barión o mesón |
| `masa_MeV` | masa en MeV/c² (vacía en los neutrinos: ver `nota`) |
| `carga` | en unidades de e; las de los quarks como texto (`+2/3`, `-1/3`) |
| `espin` | `1/2`, `1`, `0`, `3/2` |
| `vida_s` | vida media en segundos, o `estable` |
| `momento_mag`, `unidad_mag` | momento magnético: leptones en su magnetón eħ/2m, bariones en μN |
| `dipolo_ecm` | límite superior del momento dipolar eléctrico, en e·cm |
| `antiparticula` | símbolo de la antipartícula (igual a `signo` si es su propia antipartícula) |
| `quarks` | contenido de quarks de los hadrones |
| `nota`, `nota_en` | esquema de la masa de los quarks, anchura Γ, límites |

Los valores son los del *Review of Particle Physics* del Particle Data Group, edición 2024
(S. Navas et al., Phys. Rev. D 110, 030001; <https://pdg.lbl.gov>). Las masas de los quarks
ligeros (u, d, s) son las del esquema MS-bar a 2 GeV; las de c y b, m(m) en MS-bar; la del
top, de medidas directas. La vida media de las partículas que el PDG da por su anchura total Γ
(W, Z, H, η, las resonancias Δ, ρ, ω, φ, K*, J/ψ, Υ) se calcula como τ = ħ/Γ. La masa de las
Δ(1232) es el valor aproximado de Breit-Wigner.

```
buscar("particulas", "simbolo", "mu", "masa_MeV")             → 105.6583755
buscar("particulas", "nombre", "protón", "masa_MeV") / buscar("particulas", "simbolo", "e", "masa_MeV")   → 1836.15267343
```

**Herramientas > Partículas elementales** dibuja las partículas por secciones; un clic abre la ficha con
todas las columnas (y la masa en kg y en u, calculadas). La casilla *Antipartículas* muestra
cada antipartícula con la carga y el momento magnético de signo contrario y los quarks
cambiados por sus antiquarks (también con la tecla A). Las filas que se agreguen al CSV aparecen en la sección
"Otras". *Ver como tabla* abre el visor de tablas.

## Unidades

La tabla `units` (alias `unidades`) tiene las columnas (por sus alias de la 1.1) `categoria`, `unidad` (símbolo), `nombre`,
`factor`, `desplazamiento` y `otros`. Para cada unidad:

    valor en la unidad base de su magnitud = valor × factor + desplazamiento

El desplazamiento sólo hace falta en temperaturas (°C y °F respecto de K). En `otros` van
nombres alternativos separados por espacios, útiles para lo que cuesta escribir: `m2` por
`m²`, `C` por `°C`. Una unidad se busca por símbolo (distingue mayúsculas: `mm` no es
`Mm`), luego en `otros` y por último por nombre.

```
convertir(1, "mi", "km")                     → 1.609344
convertir(100, "C", "F")                     → 212
convertir(3, "galón estadounidense", "L")    → 11.356235352
```

Se pueden agregar unidades o magnitudes nuevas con una fila más. Los factores son los
valores exactos por definición (pulgada = 0.0254 m, libra = 0.45359237 kg, caloría = 4.184 J).
La ventana **Herramientas > Conversión de unidades** (Ctrl+U) usa la misma tabla.

Magnitudes: longitud, área, volumen, masa, tiempo, velocidad, temperatura, presión, energía,
potencia, fuerza, ángulo, datos, frecuencia, viscosidad dinámica (Pa·s, P, cP, reyn) y
cinemática (m²/s, St, cSt), densidad (kg/m³, g/cm³, lb/ft³...), caudal (m³/s, L/min, gpm,
cfm, bbl/d...), consumo de combustible y monedas.

**Unidades recíprocas.** Un factor negativo indica que la unidad es inversamente proporcional
a la base: valor en la base = |factor| / valor. Así funciona el consumo de combustible, cuya
base es km/L: `L/100km` tiene factor −100 y `mpg` (millas por galón) es directa:

```
convertir(8, "L/100km", "mpg")               → 29.4018...
convertir(15, "km/L", "L/100km")             → 6.6667...
```

**Monedas.** La magnitud «Moneda (tasas fijas del euro)» tiene el euro y las 20 monedas que
reemplazó, con la tasa de conversión irrevocable fijada al entrar al euro (por ejemplo
1 EUR = 166.386 ESP = 1.95583 DEM). No son cotizaciones: para otras monedas se puede agregar
una fila con la tasa del día (factor = euros por unidad).

```
convertir(1000, "ESP", "EUR")                → 6.01012...
```

En la calculadora, las teclas **cnv>** y **<cnv** repiten la última conversión insertada desde
la ventana de conversión (y su inversa) con el número de la entrada o el último resultado.

## Constantes físicas

La tabla `constants` (alias `constantes`) tiene las columnas (por sus alias de la 1.1) `simbolo`, `nombre`, `valor`, `unidad` y `grupo`
(Universales, Electromagnéticas, Atómicas y nucleares, Físico-químicas y Valores adoptados):
46 constantes con los valores CODATA 2022 publicados por NIST
(<https://physics.nist.gov/cuu/Constants/>). Las que son exactas por definición del SI
(c, h, e, k, NA...) tienen todas sus cifras.

```
constante("h")                               → 6.62607015e-34
constante("c")^2 * constante("me") / constante("eV")   → 510998.95  (energía del electrón en eV)
constante("constante de Planck")             → 6.62607015e-34
```

Se busca primero por símbolo (distingue mayúsculas: `h` no es `H`) y después por nombre. La
ventana **Herramientas > Constantes físicas** (Ctrl+F) permite buscar, filtrar por grupo, ordenar,
insertar el valor o la llamada `constante(...)`, y agregar, modificar o borrar constantes;
los cambios se guardan en la base.

## Monedas

La tabla `currencies` (alias `monedas`) tiene las columnas `code` (código ISO 4217, alias
`codigo`), `name` / `name_es`, `symbol`, `kind` / `kind_es` (moneda, metal o criptomoneda),
`per_usd` (unidades de la moneda por un dólar), `date` (fecha de la tasa) y `source` (de dónde
salió). Trae 206 filas: 159 monedas vigentes con los DEG del FMI, oro, plata, platino, paladio
(por onza troy) y 43 criptomonedas, con las tasas del 17 de diciembre de 2026.

```
divisa(100, "USD", "COP")              → 347611 (con la TRM de ese día)
divisa(50, "euro", "peso mexicano")    → por nombre, en español o en inglés
```

**Herramientas > Conversión de monedas** baja las tasas del día y las escribe en esta tabla:

- [fawazahmed0/exchange-api](https://github.com/fawazahmed0/exchange-api), gratuita y diaria:
  `usd.json` trae las tasas de todas las monedas por un dólar (unos 8 KB); si la dirección de
  jsDelivr falla, se usa la réplica de Cloudflare Pages.
- Para el peso colombiano, la TRM oficial (Superintendencia Financiera) del conjunto
  `32sa-8pi3` de datos.gov.co: la vigente en la fecha de las demás tasas.

Las filas que la descarga no trae conservan su tasa. Las tasas también se pueden escribir a mano
en la ventana Tablas. Restaurar la tabla de fábrica vuelve a las tasas del 17 de diciembre.
Los datos de fábrica salen de `herramientas/generar_monedas.py` (nombres propios en los dos
idiomas y la tasa del día en que se generó).

Las tablas de fábrica nuevas, como ésta (1.3), se copian solas a la base del usuario al abrir el
programa si no las tiene, con sus títulos; las demás tablas no se tocan.

## Alimentos (calculadora nutricional)

La tabla `foods` (alias `alimentos`) tiene una fila por alimento con las columnas `nombre`, `grupo`,
`kcal`, `proteina`, `grasa`, `carbohidratos` y `fibra`, todas **por 100 g** de la parte
comestible, y `plato`, la clase del alimento para el método del plato (ver abajo). La tabla `portions` (alias `porciones`) tiene las medidas caseras: `alimento` (el mismo nombre
que en `alimentos`), `medida` (`1 taza`, `1 huevo grande`...) y `gramos`.

Los valores provienen de **USDA FoodData Central** (bases *SR Legacy* y *FNDDS 2021-2023*,
Departamento de Agricultura de los EE. UU., de dominio público; la columna `source` dice de cuál), igual que los pesos de las medidas caseras
(por ejemplo, 1 taza de arroz blanco cocido = 158 g y 1 onza de almendras = 28.35 g).
Son valores medios de referencia: cambian con la variedad, la receta y la forma de cocinar,
así que conviene usar el alimento ya cocido cuando se pesa cocido.

La ventana **Herramientas > Calculadora nutricional** (Ctrl+N) usa estas tablas: se busca el
alimento (sin importar tildes ni mayúsculas, en español o en inglés), se escribe la cantidad
en g, kg, oz, lb o en una medida casera y se ven calorías, proteína, grasa, carbohidratos,
fibra y el reparto de las calorías (4 kcal/g de proteína y carbohidratos, 9 kcal/g de grasa).
*Agregar al plato* suma porciones para ver el total de una comida.

### Vitaminas y minerales

Después de `plato`, la tabla tiene 22 columnas, siempre por 100 g de parte comestible:

| Unidad | Columnas |
|---|---|
| mg | `calcio`, `hierro`, `magnesio`, `fosforo`, `potasio`, `sodio`, `zinc`, `cobre`, `manganeso`, `vitamina_c`, `vitamina_e`, `vitamina_b1`, `vitamina_b2`, `vitamina_b3`, `vitamina_b5`, `vitamina_b6` |
| µg | `selenio`, `vitamina_a` (RAE), `vitamina_d` (D2 + D3), `vitamina_k` (K1), `folato` (EFD, equivalentes de folato dietético), `vitamina_b12` |

`fdc_id` es el número del registro del USDA: los datos de la fila se comprueban en
`https://fdc.nal.usda.gov/food-details/<fdc_id>/nutrients`. La lista completa, con el nombre
de cada registro, está en [FUENTES_ALIMENTOS.md](FUENTES_ALIMENTOS.md).

**Una celda vacía significa que el USDA no publicó el dato, no que sea cero.** La ventana lo
muestra como «—», y si falta en algún alimento del plato, la suma lleva «≥» porque es un
mínimo. Al agregar alimentos propios conviene dejar vacío lo que no se conozca. En una fórmula,
`buscar("alimentos", "nombre", "Espinaca", "hierro")` da 2.71.

El botón *Vitaminas y minerales...* de la calculadora nutricional muestra esos valores para la
porción elegida y para el plato, con el porcentaje del valor diario de las etiquetas de la FDA
(21 CFR 101.9, adultos y niños desde 4 años). El del sodio es un
límite, no una meta.

### Método del plato

A la derecha del plato, un gráfico lo compara con el **plato saludable**: la mitad del plato
con verduras, un cuarto con proteínas y un cuarto con carbohidratos. El anillo de afuera es
la meta y el círculo de adentro es el plato armado; al lado se ve el porcentaje de cada parte
y cuánto agregar (o cuánto sobra) para equilibrarlo, sin achicar lo ya servido.

La columna `plato` de `alimentos` dice a qué parte va cada alimento:

| `plato` | Ejemplos | Minsa (Perú) | Harvard y Canadá |
|---|---|---|---|
| `verdura` | brócoli, tomate, lechuga | verduras | verduras |
| `proteína` | pollo, pescado, huevo, queso | proteínas | proteínas |
| `carbohidrato` | arroz, pan, quinua, papa, camote, yuca | carbohidratos | carbohidratos |
| `menestra` | lentejas, frijoles, garbanzos | carbohidratos | proteínas |
| `fruta` | naranja, mango | fuera del plato (postre) | verduras y frutas |
| `fruto seco` | maní, almendras | fuera del plato | proteínas |
| `lácteo`, `grasa`, `azúcar` | leche, aceite, miel | fuera del plato | fuera del plato |

El modelo se elige en la lista *Plato saludable*; el de omisión es el del **Minsa**
(Guías Alimentarias para la Población Peruana, RM 1353-2018/MINSA: la mitad de verduras, un
cuarto de alimentos de origen animal y un cuarto de cereales, granos andinos, menestras o
tubérculos, en un plato de 23 cm). El de la Asociación Americana de Diabetes reparte igual
que el del Minsa. Harvard (*Healthy Eating Plate*) y la guía alimentaria de Canadá ponen la
fruta junto a las verduras y las menestras con las proteínas; Harvard no cuenta la papa como
verdura, igual que aquí.

Dos límites: la comparación es **por peso**, mientras que el método mide la superficie del
plato (las hojas pesan poco y ocupan mucho), así que es aproximada; y es una **guía
educativa**, no reemplaza la indicación de un médico o nutricionista, en especial con
diabetes. Si la tabla no tiene la columna `plato`, la clase se deduce del grupo.

### Calorías y proteína

La ventana **Herramientas > Calorías y proteína** (Ctrl+G, o el botón del mismo nombre en la
calculadora nutricional) estima cuánta energía y cuánta proteína necesita una persona adulta al
día. No usa tablas: las fórmulas están en `src/gui/common/energia.c`.

**Metabolismo basal (TMB)**, con P = peso (kg), E = estatura (cm), A = edad (años):

| Fórmula | Hombres | Mujeres |
|---|---|---|
| Mifflin-St Jeor (1990), la de omisión | 10 P + 6.25 E − 5 A + 5 | 10 P + 6.25 E − 5 A − 161 |
| Harris-Benedict revisada (Roza y Shizgal, 1984) | 88.362 + 13.397 P + 4.799 E − 5.677 A | 447.593 + 9.247 P + 3.098 E − 4.330 A |
| Harris-Benedict original (1918) | 66.473 + 13.7516 P + 5.0033 E − 6.755 A | 655.0955 + 9.5634 P + 1.8496 E − 4.6756 A |
| Katch-McArdle (pide el % de grasa) | 370 + 21.6 × masa magra (kg) | igual |

Mifflin-St Jeor es la que mejor estima el gasto de reposo en adultos según la revisión de la
Academia de Nutrición y Dietética (Frankenfield y otros, 2005); Katch-McArdle conviene a
personas muy musculosas, si se conoce su % de grasa.

**Gasto diario** = TMB × factor de actividad: sedentario 1.2, ligera 1.375, moderada 1.55,
intensa 1.725 y muy intensa 1.9.

**Objetivos.** Un kilo de peso corporal se cuenta como unas 7700 kcal (es una aproximación:
el cuerpo se adapta y la pérdida real se hace más lenta). Bajar 0,25, 0,5 o 1 kg por semana
resta 275, 550 o 1100 kcal al día; ganar músculo suma un 5 % o un 10 %. Se marca *bajo el
mínimo* lo que queda por debajo de 1200 kcal (mujeres) o 1500 kcal (hombres), el mínimo
habitual sin supervisión profesional, y *más del 1 % del peso* lo que pierde más de eso por semana. Para el objetivo elegido
nunca se propone menos que ese mínimo.

**Proteína**, en gramos por kilo de peso al día:

| Actividad | g/kg | Base |
|---|---|---|
| Poca actividad física | 0.8 a 1.0 | ingesta recomendada de 0.8 g/kg (Institute of Medicine, 2005) |
| Ejercicio aeróbico o de resistencia | 1.2 a 1.4 | ACSM, Academia de Nutrición y Dietistas de Canadá (Thomas y otros, 2016) |
| Fuerza, para ganar músculo | 1.6 a 2.2 | metaanálisis de Morton y otros (2018): beneficio hasta unos 1.6 g/kg, rango superior 2.2 |
| Bajar grasa entrenando fuerza | 1.8 a 2.7 | Helms y otros (2014): 2.3 a 3.1 g/kg de masa magra |
| Adulto mayor (65 años o más) | 1.0 a 1.2 | grupo PROT-AGE (Bauer y otros, 2013) |

La dieta vegetariana suma un 10 % (la proteína vegetal se digiere algo peor). Con un IMC de 30 o
más se usa el peso de referencia (el de un IMC de 25 para la estatura), para no exagerar la
cantidad. La proteína se reparte entre las comidas del día (unos 0.4 g/kg por comida en 4
comidas, según Schoenfeld y Aragon, 2018). El reparto de las calorías pone la proteína del
centro del rango, la grasa en el 30 % de las calorías y los carbohidratos en el resto.

Cuando la ventana tiene datos válidos, la calculadora nutricional muestra qué parte de esa meta
(calorías y proteína) cubre el plato armado. Todo son estimaciones para adultos sanos: no sirven
para embarazo, lactancia, niños o enfermedades (por ejemplo, la renal, en la que la proteína se
limita), y no reemplazan a un profesional.

Fuentes del método del plato: [Minsa](https://www.gob.pe/institucion/minsa/noticias/1265287-minsa-impulsa-y-promueve-una-alimentacion-saludable-para-prevenir-enfermedades),
[ADA, *Plan Your Plate*](https://professional.diabetes.org/sites/dpro/files/2025-05/PE25-Plan-Your-Plate-FINAL-5-22-25.pdf),
[Harvard, *Healthy Eating Plate*](https://nutritionsource.hsph.harvard.edu/healthy-eating-plate/),
[Canadá, *Eat well plate*](https://food-guide.canada.ca/en/tips-for-healthy-eating/make-healthy-meals-with-the-eat-well-plate).
Se pueden agregar alimentos o medidas con una fila más (por ejemplo, la arepa o el plátano
maduro frito, con los valores de la tabla de composición de su país). Las tablas también se
usan desde el lenguaje:

```
buscar("alimentos", "nombre", "Maní tostado (sin sal)", "kcal") * 28.35 / 100   → 166.4145
```
