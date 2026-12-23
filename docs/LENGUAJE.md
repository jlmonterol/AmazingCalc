# Lenguaje de programación de AmazingCalc

Los programas se escriben en la consola (que espera hasta el `end` de cada bloque) o en
archivos `.ncp`. Las sentencias se separan con salto de línea o con `;`. Un `\` al final
de una línea continúa la sentencia en la siguiente. Los comentarios empiezan con `#`.

## Valores

| Tipo | Ejemplos |
|---|---|
| Número | `42`, `3.5`, `1.2e-3`, `0xFF`, `0b1010`, `0o17`, `pi`, `e` |
| Texto | `"Hierro"`, `"línea\nnueva"`, `"comillas \"así\""` |

`type(x)` devuelve `"número"`, `"texto"`, `"complejo"`, `"matriz"` o `"nada"`; con los mensajes en inglés,
`"number"`, `"text"`, `"complex"`, `"matrix"` o `"nothing"`. Comparar directamente funciona con los dos nombres en
cualquier idioma: `type(x) == "número"` y `type(x) == "number"` dan lo mismo.

### Números con unidades

Se pueden escribir directamente, en cualquier modo; el resultado es un número normal:

| Escritura | Valor |
|---|---|
| `12°30'15"`, `12° 30′ 15″`, `30°` | ángulo; se pasa a la unidad de ángulo actual (`sin(30°)` = 0.5 también en radianes) |
| `1:30`, `1:30:15.5` | tiempo, en horas (`1:30` = 1.5) |
| `5'`, `5' 7"`, `5' 7 1/2"`, `7 1/2"`, `3/8"` | longitud, en pulgadas (`5' 7"` = 67) |
| `192.168.1.10` | dirección IPv4, como entero de 32 bits |

Las funciones `dms(g, m, s)`, `hms(h, m, s)` e `ip(a, b, c, d)` hacen lo mismo con
números calculados. `romano(1994)` da `"MCMXCIV"` y `romano("XIV")` da 14 (en inglés, `roman`); en el modo
Números romanos, `XIV + X` se puede escribir tal cual.

Los modos de la calculadora (Ángulo, Tiempo, Pies y pulgadas, Romanos, Dirección IP) sólo
cambian cómo se muestra el resultado: `13°15'15"`, `16:15:20`, `5' 10 7/8"`, `MMXXVI`,
`192.168.1.0`. En la consola: `:ver dms | hora | pies | romano | ip | fraccion | normal`
(o `:view dms | time | feet | roman | ip | fraction | normal`).

### Fracciones, estadística y finanzas

- **Fracciones:** `1 1/2` (entero, espacio, fracción) es un número mixto. En el modo
  Fracciones el resultado se muestra como `2 1/6` o `13/6` (Modo > Opciones de fracciones:
  denominador máximo y fracciones impropias). Si no hay una fracción exacta con ese
  denominador, se muestra en decimal (`pi`).
- **Estadística:** `dat(x, ...)` agrega datos al registro y devuelve cuántos hay;
  `clrdat()` lo vacía. Sin argumentos, `count() sum() sumsq() avg() geomean() median()
  min() max() var() varp() stdev() stdevp()` usan el registro; con argumentos, sólo los
  argumentos: `avg(1, 2, 3)`. `var`/`stdev` son muestrales (n − 1); `varp`/`stdevp`,
  poblacionales (n). El registro no se guarda al salir.
- **Finanzas**, como en las hojas de cálculo: tasa por período en tanto por uno, el dinero
  que se paga es negativo y el que se recibe positivo, `tipo` 0 = pagos al final del
  período y 1 = al principio. Si no se escribe `tipo`, se usa el del cuadro **Tasa** (al final,
  si no se cambió).

**Cuadro Tasa.** Los valores del cuadro Tasa (tecla *Tasa…* del modo Finanzas) son los valores
por omisión de las finanzas, y estas funciones los leen. No tienen argumentos (las de
porcentajes, uno) y sus nombres están reservados; `tasa` sigue libre para una variable.

| Función | Da |
|---|---|
| `tasa_periodo()` (`period_rate`) | tasa efectiva por período de pago, en tanto por uno: con 12 % nominal mes vencido, 0.01. Es la que escriben las teclas *pago*, *VA*, *VF*, *nper*, *VPN*...: `pmt(tasa_periodo(), 12, 1000)` |
| `tasa_efectiva()` (`effective_rate`) | tasa efectiva anual equivalente: 0.126825 |
| `tasa_nominal()` (`nominal_rate`) | tasa nominal anual capitalizable en el período de pago: 0.12 |
| `con_impuesto(x)` / `sin_impuesto(x)` (`add_tax` / `remove_tax`) | precio con el impuesto, o sin él a partir del precio que lo incluye: con 19 %, `con_impuesto(100)` = 119 |
| `con_margen(x)` / `sin_margen(x)` (`add_markup` / `remove_markup`) | precio de venta a partir del costo, o el costo a partir del precio. Con 25 % sobre el costo, 125; sobre el precio de venta, 100 / 0.75 = 133.33 |
| `con_descuento(x)` / `sin_descuento(x)` (`add_discount` / `remove_discount`) | precio con el descuento, o el original a partir del precio con descuento |

Conversiones: con la tasa nominal `r` y `m` capitalizaciones al año, la tasa por capitalización es
`r/m` (anticipada: `d/(1 − d)`) y la efectiva anual `(1 + r/m)^m − 1`; continua, `e^r − 1`. Con `p`
pagos al año, la tasa por período de pago es `(1 + EA)^(1/p) − 1`.

| Función | Calcula |
|---|---|
| `pmt(tasa, n, va [, vf [, tipo]])` | pago periódico: `pmt(0.05/12, 360, 200000)` = −1073.64 |
| `pv(tasa, n, pago [, vf [, tipo]])` | valor presente |
| `fv(tasa, n, pago [, va [, tipo]])` | valor futuro |
| `nper(tasa, pago, va [, vf [, tipo]])` | número de períodos |
| `rate(n, pago, va [, vf [, tipo [, estimación]]])` | tasa por período |
| `ipmt(tasa, período, n, va [, vf [, tipo]])` | parte de la cuota de un período que es interés |
| `ppmt(tasa, período, n, va [, vf [, tipo]])` | parte de la cuota de un período que es capital (amortización) |
| `cumipmt(tasa, n, va, inicio, fin [, tipo])` | interés pagado entre dos períodos |
| `cumprinc(tasa, n, va, inicio, fin [, tipo])` | capital pagado entre dos períodos |
| `effect(tasa_nominal, períodos_por_año)` | tasa efectiva anual: `effect(0.12, 12)` = 0.1268 |
| `nominal(tasa_efectiva, períodos_por_año)` | tasa nominal anual |
| `rri(n, va, vf)` | tasa de crecimiento por período equivalente |
| `pduration(tasa, va, vf)` | períodos para que `va` llegue a `vf` |

**Flujos de caja.** `f0` es el flujo del inicio (casi siempre la inversión, negativa) y
`f1, f2...` los del final de cada período. Si se dan sólo las tasas (o nada, en `irr` y
`payback`), se usan los datos del registro de estadística: `dat(-1000, 300, 400, 500)` y
después `npv(0.1)` o `irr()`. Así funcionan las teclas **Dat**, **VPN**, **TIR** y **recup**
del modo Finanzas.

| Función | Calcula |
|---|---|
| `npv(tasa, f0, f1, ...)` | valor presente neto (VPN): `f0 + f1/(1+tasa) + f2/(1+tasa)² ...` |
| `pvcf(tasa, f1, f2, ...)` | valor presente de un flujo de caja, con el primer flujo al final del período 1. Es la función VNA (NPV) de las hojas de cálculo |
| `irr(f0, f1, ...)` | tasa interna de retorno (TIR): la tasa con la que el VPN es 0 |
| `mirr(tasa_financiamiento, tasa_reinversión, f0, f1, ...)` | TIR modificada |
| `payback(f0, f1, ...)` | período de recuperación de la inversión (con fracción del período) |
| `dpayback(tasa, f0, f1, ...)` | período de recuperación con los flujos descontados |

Ejemplo: `npv(0.1, -10000, 3000, 4200, 6800)` = 1307.29 e
`irr(-70000, 12000, 15000, 18000, 21000, 26000)` = 0.0866 (8.66 %).

**Depreciación**, con los nombres de las hojas de cálculo: costo, valor residual (de
salvamento), vida útil en períodos y el período que se calcula.

| Función | Método |
|---|---|
| `sln(costo, residual, vida)` (también `sld`) | línea recta: lo mismo cada período |
| `ddb(costo, residual, vida, período [, factor])` | saldo doblemente decreciente (factor 2 si se omite); no baja del residual |
| `syd(costo, residual, vida, período)` | suma de los dígitos de los años |
| `db(costo, residual, vida, período [, meses])` | saldo fijo decreciente (meses del primer año, 12 si se omite) |

Ejemplo: `sln(30000, 7500, 10)` = 2250, `ddb(2400, 300, 10, 1)` = 480,
`syd(30000, 7500, 10, 1)` = 4090.91.

### Números complejos

`cplx(3, 4)` es 3 + 4i y funciona en cualquier modo. En el modo **Complejos** (o con
`:complejo` en la consola) también se puede escribir `3+4i`, `2.5i` o `i` sola, y
`sqrt(-4)`, `ln(-1)` o `(-8)^(1/3)` dan un complejo en lugar de un error. Si existe una
variable `i`, `i` sola es esa variable (la barra de estado lo avisa); `1i` sigue siendo la
unidad imaginaria. El resultado se muestra como `3+4i`; un complejo con parte imaginaria 0
es un número normal.

- Operadores `+ - * / ^`, `==` y `!=` (`<` y `>` dan error: los complejos no se ordenan).
- `real(z) imag(z) abs(z) arg(z) conj(z)`; `polar(r, ángulo)` crea r·(cos + i sen) con el
  ángulo en la unidad actual, y `arg` lo devuelve en esa unidad.
- Aceptan complejos: `sqrt exp ln log sin cos tan sinh cosh tanh abs`.

### Matrices

`[1, 2; 3, 4]` es una matriz de 2×2: las comas separan elementos y el punto y coma, filas.
`[1, 2, 3]` es un vector fila y `[1; 2; 3]`, un vector columna. Sólo contienen números
reales, hasta 1000×1000.

- `A[i, j]` es un elemento (desde 1) y `v[k]`, un elemento de un vector; `A[i, j] = 5`
  cambia un elemento (las copias de A no cambian: `B = A` copia).
- `A + B`, `A - B` (mismo tamaño), `A * B` (producto de matrices), `A / B` = A·inv(B),
  `2 * A`, `A / 2`, `A ^ 3`, `A ^ -1` (inversa), `-A`, `A == B`.
- `det(A) inv(A) trans(A) trace(A) rows(A) cols(A) norm(A)`; `ident(n)`, `zeros(f [, c])`;
  `dot(u, v)`, `cross(u, v)` (vectores de 3); `solve(A, b)` resuelve A·x = b.
- En la calculadora, el modo **Matrices** muestra en la misma pantalla, sobre el historial,
  una cuadrícula de hasta 12×12 con flechas para filas y columnas (Ver > Cuadrícula de
  matrices o Ctrl+K pasan a ese modo; la tecla *Cuadrícula* lleva el foco a la primera
  celda). *Guardar* (o Enter en una celda) crea la variable (las celdas aceptan expresiones
  como `pi/2`), *Cargar* trae una matriz existente, *Ver ans* muestra `ans` e *Insertar*
  escribe el nombre en la línea de entrada. Los avisos aparecen en el historial.

## Operadores (de menor a mayor prioridad)

| Operadores | Significado |
|---|---|
| `=` | asignación |
| `or` `\|\|` · `and` `&&` | lógicos (con cortocircuito) |
| `\|` · `&` | bits (enteros) |
| `==` `!=` `<>` `<` `<=` `>` `>=` | comparación (números o textos) |
| `<<` `>>` | desplazamiento de bits |
| `+` `-` | suma y resta; `+` también une textos |
| `*` `/` `%` | producto, división, módulo; `2pi` y `3(x+1)` multiplican |
| `-` `not` `!` `~` | unarios |
| `^` `**` | potencia (asociativa por la derecha: `2^3^2` = 512) |
| `n!` | factorial |
| `x%` | porcentaje: `%` sin nada a la derecha vale `x/100` (`12%` = 0.12) |

El porcentaje funciona como en las calculadoras de bolsillo: `a + x%` suma el x % de `a`
(recargo: `250 + 12%` = 280) y `a - x%` lo resta (descuento: `125 - 5%` = 118.75); con `*` y
`/` es el número dividido por 100 (`250 * 17.5%` = 43.75). Con un operando a la derecha, `%`
sigue siendo el módulo (`7 % 3` = 1).

Verdadero es cualquier número distinto de 0 o cualquier texto no vacío.

## Sentencias

```
if condición [then]
    ...
elif condición [then]
    ...
else
    ...
end

while condición [do]
    ...
end

for i = inicio to fin [step paso] [do]
    ...
end

break        # sale del bucle
continue     # pasa a la siguiente vuelta
```

En una sola línea: `if x > 0 then print(x) end` · `for i = 1 to 3 do print(i) end`.

## Funciones

```
area(r) = pi r^2                 # de una línea: devuelve la expresión

func cuota(capital, tasa, meses) # con bloque: devuelve lo que indique 'return'
    i = tasa / 100 / 12
    return capital * i / (1 - (1 + i)^-meses)
end
```

- Las variables asignadas dentro de una función son **locales**.
- Una función puede **leer** las variables globales. Para **modificarlas** se declara
  `global nombre`.
- Se permite la recursión (hasta 200 niveles).
- `if(cond, a, b)` es la versión de expresión: sólo evalúa la rama elegida.

## Funciones integradas

| Grupo | Funciones |
|---|---|
| Trigonometría | `sin cos tan asin acos atan atan2 todeg torad` (según el modo de ángulo) |
| Hiperbólicas | `sinh cosh tanh asinh acosh atanh` |
| Potencias y logaritmos | `sqrt cbrt root(x, n) exp ln log(x) log(x, base) log2` |
| Redondeo | `abs floor ceil round(x) round(x, decimales) trunc frac sign mod` |
| Varias | `hypot gcd lcm xor rand() rand(a, b)` |
| Estadística | `dat clrdat count sum sumsq avg geomean median min max var varp stdev stdevp` |
| Finanzas | `pmt pv fv nper rate ipmt ppmt cumipmt cumprinc effect nominal rri pduration npv pvcf irr mirr payback dpayback sln sld ddb syd db`; cuadro Tasa: `tasa_periodo tasa_efectiva tasa_nominal con_impuesto sin_impuesto con_margen sin_margen con_descuento sin_descuento` |
| Monedas | `divisa(cantidad, "de", "a")` (`currency`): `divisa(100, "USD", "COP")`; por código o por nombre |
| Complejos | `cplx real imag arg conj polar` |
| Matrices | `det inv trans trace rows cols norm ident zeros dot cross solve` |
| Combinatoria | `fact nPr nCr gamma` |
| Texto | `print(...) str(x) num(texto) len(texto) type(x)` |
| Sexagesimal, IP, romanos | `dms(g, m, s) hms(h, m, s) ip(a, b, c, d) romano(x)` (`roman`) |
| Fechas | `dias_entre sumar_dias sumar_meses dia_semana hoy`, y en inglés `days_between add_days add_months weekday today` (ver abajo) |
| Tablas (base de datos `datos/amazingcalc.db`) | `dato buscar buscar_fila filas columnas columna crear_tabla agregar poner borrar_fila existe_tabla mostrar convertir constante`, y en inglés `cell_value lookup lookup_row table_rows table_columns column_name create_table add_row set_cell delete_row table_exists show_table convert constant` (ver [BASE_DE_DATOS.md](BASE_DE_DATOS.md)) |

### Fechas

Las fechas se escriben como texto, `"AAAA-MM-DD"` o `"DD/MM/AAAA"` (también con `-` o `.` en
lugar de `/`), o con `"hoy"` (`"today"`). Van del año 1 al 9999 del calendario gregoriano.

| Función | Resultado |
|---|---|
| `dias_entre(a, b)` | días de `a` a `b`; negativo si `b` es anterior. `dias_entre("2026-08-20", "15/12/2026")` = 117 |
| `sumar_dias(fecha, n)` | la fecha `n` días después (antes si `n` es negativo), como `"AAAA-MM-DD"`: `sumar_dias("2026-08-20", 117)` = `"2026-12-15"` |
| `sumar_meses(fecha, n)` | `n` meses después; si el día no existe queda el último del mes: `sumar_meses("2026-01-31", 1)` = `"2026-02-28"` |
| `dia_semana(fecha)` | 1 = lunes ... 7 = domingo: `dia_semana("2026-12-15")` = 2 (martes) |
| `hoy()` | la fecha de hoy, `"AAAA-MM-DD"` |

Para la diferencia en años, meses, semanas y días se usa **Herramientas > Calculadora de fechas**.

### Gráficas

En **Herramientas > Gráficas de funciones** cada función se escribe como una expresión de `x`:
`2*sin(x - pi/4) + 1`, `tan(x)/2`, `f(x) + 1` con una función propia `f`. La `x` de la gráfica es
local: no cambia la variable `x` de la calculadora. No se permiten asignaciones ni definiciones.

## Seguridad

Un programa se detiene con error si supera 100 millones de pasos (bucles infinitos). La
interfaz gráfica también podrá detenerlo con un botón.
