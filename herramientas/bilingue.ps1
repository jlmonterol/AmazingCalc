# bilingue.ps1 — deja las tablas de datos en español y en inglés.
#
# 1. Agrega a alimentos, porciones, unidades y constantes las columnas gemelas en inglés
#    (nombre_en, grupo_en...), con las traducciones que tenía el programa. Una columna que ya
#    existe no se toca: así se respetan las traducciones que el usuario haya escrito.
#    (elementos.csv y particulas.csv salen de generar_elementos.ps1 y generar_particulas.ps1.)
# 2. Escribe datos/columnas.csv: el título de cada tabla y de cada columna en los dos idiomas.
#    Las filas de tablas que este script no conoce (agregadas por el usuario) se conservan.
#
# Convención: la columna X_en es la traducción al inglés de la columna X. Una celda de X_en
# vacía significa "igual que en español" y sólo se permite cuando X está vacía o es un número.
#
# Uso:  .\herramientas\bilingue.ps1        (se puede volver a ejecutar sin riesgo)

$ErrorActionPreference = 'Stop'
$raiz = Split-Path $PSScriptRoot
$datos = Join-Path $raiz 'datos'
$utf8 = New-Object Text.UTF8Encoding $false

# ---------- traducciones: las del programa y algunas propias de los datos ----------
$tr = @{}
foreach ($f in 'src\core\textos_en.c', 'src\gui\common\textos.c') {
    $t = [IO.File]::ReadAllText((Join-Path $raiz $f))
    foreach ($m in [regex]::Matches($t, '\{\s*"((?:[^"\\]|\\.)*)"\s*,\s*"((?:[^"\\]|\\.)*)"\s*\}')) {
        $tr[$m.Groups[1].Value] = $m.Groups[2].Value
    }
}
# clases del método del plato (columna plato de alimentos)
$extra = @{ 'verdura' = 'vegetable'; 'proteína' = 'protein'; 'menestra' = 'legume'; 'carbohidrato' = 'carbohydrate'
            'fruta' = 'fruit'; 'lácteo' = 'dairy'; 'fruto seco' = 'nut'; 'grasa' = 'fat'; 'azúcar' = 'sugar' }
foreach ($k in $extra.Keys) { $tr[$k] = $extra[$k] }
# nombres de unidades que se escriben igual en inglés
$iguales = 'stone', 'kelvin', 'pascal', 'bar', 'torr', 'newton', 'byte', 'bit', 'kilobyte', 'megabyte',
           'gigabyte', 'terabyte', 'kibibyte', 'mebibyte', 'gibibyte', 'tebibyte', 'hertz', 'watt', 'joule', 'radian', 'poise', 'stokes', 'dina', 'gauss'

function Campo([string]$s) { if ($s -match '[,"\r\n]') { '"' + $s.Replace('"', '""') + '"' } else { $s } }

# agrega a la tabla las columnas gemelas pedidas (base => columna en inglés) que no tenga
function Agregar-Gemelas([string]$tabla, [string[]]$columnas) {
    $ruta = Join-Path $datos "$tabla.csv"
    $texto = [IO.File]::ReadAllText($ruta, $utf8)
    $nl = if ($texto.Contains("`r`n")) { "`r`n" } else { "`n" }
    $lineas = @($texto.TrimEnd("`r", "`n") -split "`r?`n")
    $filas = @(Import-Csv $ruta -Encoding utf8)
    if ($lineas.Count -ne $filas.Count + 1) { throw "$tabla.csv: hay celdas con saltos de línea; no se puede agregar columnas así" }
    $cab = $filas[0].psobject.Properties.Name
    $faltan = @()
    foreach ($c in $columnas) {
        if ($cab -notcontains $c) { throw "$tabla.csv no tiene la columna $c" }
        if ($cab -contains "${c}_en") { "  $tabla.${c}_en ya existe: no se cambia"; continue }
        $lineas[0] += ",${c}_en"
        for ($i = 0; $i -lt $filas.Count; $i++) {
            $v = $filas[$i].$c
            $en = ''
            if ($v -ne '' -and $v -notmatch '^[-+]?[0-9.]+([eE][-+]?\d+)?$') {
                if ($tr.ContainsKey($v)) { $en = $tr[$v] }
                elseif ($iguales -contains $v) { $en = $v }
                else { $faltan += "$tabla.$c = $v" }
            }
            $lineas[$i + 1] += ',' + (Campo $en)
        }
        "  $tabla.${c}_en agregada"
    }
    [IO.File]::WriteAllText($ruta, ($lineas -join $nl) + $nl, $utf8)
    foreach ($f in $faltan) { Write-Warning "sin traducción: $f" }
}

"Columnas en inglés:"
Agregar-Gemelas 'alimentos' 'nombre', 'grupo', 'plato'
Agregar-Gemelas 'porciones' 'alimento', 'medida'
Agregar-Gemelas 'unidades' 'categoria', 'nombre'
Agregar-Gemelas 'constantes' 'nombre', 'grupo'

# ---------- títulos: tabla, columna, título en español, título en inglés ----------
# (columna vacía = el título de la tabla misma)
$titulos = @'
elementos||elementos|elements
elementos|numero|número atómico|atomic number
elementos|simbolo|símbolo|symbol
elementos|nombre|nombre|name
elementos|masa|masa atómica (u)|atomic mass (u)
elementos|grupo|grupo|group
elementos|periodo|periodo|period
elementos|bloque|bloque|block
elementos|categoria|categoría|category
elementos|estado|estado a 25 °C|state at 25 °C
elementos|electronegatividad|electronegatividad (Pauling)|electronegativity (Pauling)
elementos|configuracion|configuración electrónica|electron configuration
elementos|radio_pm|radio atómico (pm)|atomic radius (pm)
elementos|ionizacion_eV|energía de ionización (eV)|ionization energy (eV)
elementos|afinidad_eV|afinidad electrónica (eV)|electron affinity (eV)
elementos|oxidacion|estados de oxidación|oxidation states
elementos|fusion_K|punto de fusión (K)|melting point (K)
elementos|ebullicion_K|punto de ebullición (K)|boiling point (K)
elementos|densidad_g_cm3|densidad (g/cm³)|density (g/cm³)
elementos|descubrimiento|descubrimiento|discovery
elementos|radiactivo|radiactivo|radioactive
particulas||partículas|particles
particulas|simbolo|símbolo|symbol
particulas|signo|notación|notation
particulas|nombre|nombre|name
particulas|tipo|tipo|type
particulas|generacion|generación|generation
particulas|masa_MeV|masa (MeV/c²)|mass (MeV/c²)
particulas|carga|carga (e)|charge (e)
particulas|espin|espín|spin
particulas|vida_s|vida media (s)|mean lifetime (s)
particulas|momento_mag|momento magnético|magnetic moment
particulas|unidad_mag|unidad del momento|moment unit
particulas|dipolo_ecm|momento dipolar eléctrico (e·cm)|electric dipole moment (e·cm)
particulas|antiparticula|antipartícula|antiparticle
particulas|quarks|quarks|quarks
particulas|nota|nota|note
unidades||unidades|units
unidades|categoria|magnitud|quantity
unidades|unidad|símbolo|symbol
unidades|nombre|nombre|name
unidades|factor|factor|factor
unidades|desplazamiento|desplazamiento|offset
unidades|otros|otros nombres|other names
constantes||constantes|constants
constantes|simbolo|símbolo|symbol
constantes|nombre|nombre|name
constantes|valor|valor|value
constantes|unidad|unidad|unit
constantes|grupo|grupo|group
alimentos||alimentos|foods
alimentos|nombre|alimento|food
alimentos|grupo|grupo|group
alimentos|kcal|kcal por 100 g|kcal per 100 g
alimentos|proteina|proteína (g)|protein (g)
alimentos|grasa|grasa (g)|fat (g)
alimentos|carbohidratos|carbohidratos (g)|carbohydrates (g)
alimentos|fibra|fibra (g)|fiber (g)
alimentos|plato|parte del plato|plate part
porciones||porciones|portions
porciones|alimento|alimento|food
porciones|medida|medida|measure
porciones|gramos|gramos|grams
columnas||columnas|columns
columnas|tabla|tabla|table
columnas|columna|columna|column
columnas|titulo|título|title
'@ -split "`n" | Where-Object { $_.Trim() } | ForEach-Object { $_.TrimEnd("`r") }

$conocidas = @{}
$salida = New-Object System.Collections.Generic.List[string]
$salida.Add('tabla,columna,titulo,titulo_en')
foreach ($l in $titulos) {
    $tb, $col, $es, $en = $l.Split('|')
    $conocidas[$tb] = 1
    $salida.Add((@($tb, $col, $es, $en) | ForEach-Object { Campo $_ }) -join ',')
    # la gemela en inglés de una columna de texto: "nombre (inglés)" / "name (English)"
    if ($col -and (Test-Path (Join-Path $datos "$tb.csv"))) {
        $cab = (Get-Content (Join-Path $datos "$tb.csv") -TotalCount 1 -Encoding utf8).Split(',')
        if ($cab -contains "${col}_en") {
            $salida.Add((@($tb, "${col}_en", "$es (inglés)", "$en (English)") | ForEach-Object { Campo $_ }) -join ',')
        }
    }
}
$ruta = Join-Path $datos 'columnas.csv'
if (Test-Path $ruta) {   # filas del usuario para otras tablas
    foreach ($f in Import-Csv $ruta -Encoding utf8) {
        if (-not $conocidas.ContainsKey($f.tabla)) {
            $salida.Add((@($f.tabla, $f.columna, $f.titulo, $f.titulo_en) | ForEach-Object { Campo $_ }) -join ',')
        }
    }
}
# toda columna de las tablas conocidas debe tener título
foreach ($tb in $conocidas.Keys) {
    $archivo = Join-Path $datos "$tb.csv"
    if ($tb -eq 'columnas' -or -not (Test-Path $archivo)) { continue }
    foreach ($c in (Get-Content $archivo -TotalCount 1 -Encoding utf8).Split(',')) {
        if (-not ($salida | Where-Object { $_ -like "$tb,$c,*" })) { Write-Warning "columna sin título: $tb.$c" }
    }
}
[IO.File]::WriteAllText($ruta, ($salida -join "`n") + "`n", $utf8)
"Escrito: $ruta ($($salida.Count - 1) títulos)"
