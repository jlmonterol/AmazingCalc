# revisar_textos.ps1 — comprueba que la interfaz y las tablas estén completas en los dos idiomas.
# Lo ejecuta ".\build.ps1 test" después de las pruebas del motor; también se puede usar solo:
#     .\herramientas\revisar_textos.ps1
#
# Errores (hacen fallar la prueba):
#   - claves repetidas en las tablas de traducción (src/core/textos_en.c, src/gui/common/textos.c,
#     y la de la consola en src/cli/main.c);
#   - pares cuyo inglés no tiene los mismos marcadores de formato (%s, %d, %.0f...) en el mismo orden;
#   - celdas de texto sin traducción en una columna gemela _es de datos/fuente/*.csv (las tablas
#     de fábrica con que se arma datos/amazingcalc.db);
#   - columnas o tablas de datos/fuente sin título en _titles.csv (o con un título vacío), o
#     nombres en español de la 1.1 (alias_es) repetidos en una tabla.
# Avisos (no la hacen fallar):
#   - textos pasados a T(), TW(), TG(), TR() o tr_widget() que no están en ninguna tabla de
#     traducción y tienen letras propias del español (á, é, ñ, ¿...): seguramente falta traducirlos.

$ErrorActionPreference = 'Stop'
$raiz = Split-Path $PSScriptRoot
$errores = New-Object System.Collections.Generic.List[string]
$avisos = New-Object System.Collections.Generic.List[string]
$parRe = '\{\s*"((?:[^"\\]|\\.)*)"\s*,\s*"((?:[^"\\]|\\.)*)"\s*\}'
# (sin la bandera espacio: "5 % de grasa" es texto, no un formato)
$fmtRe = '%[-+#0]*\d*(\.\d+)?(l|ll|z)?[sdifgeExXuc%]'

# ---------- tablas de traducción ----------
$claves = @{}
foreach ($f in 'src\core\textos_en.c', 'src\gui\common\textos.c', 'src\cli\main.c') {   # main.c: textos de la consola
    $texto = [IO.File]::ReadAllText((Join-Path $raiz $f))
    $vistas = New-Object 'System.Collections.Generic.HashSet[string]' ([StringComparer]::Ordinal)
    foreach ($m in [regex]::Matches($texto, $parRe)) {
        $es = $m.Groups[1].Value; $en = $m.Groups[2].Value
        $claves[$es] = 1
        if (-not $vistas.Add($es)) { $errores.Add("${f}: clave repetida `"$es`"") }
        $a = ([regex]::Matches($es, $fmtRe) | ForEach-Object Value) -join ' '
        $b = ([regex]::Matches($en, $fmtRe) | ForEach-Object Value) -join ' '
        if ($a -ne $b) { $errores.Add("${f}: marcadores distintos en `"$es`" ($a) -> `"$en`" ($b)") }
    }
}

# ---------- textos de la interfaz sin traducción ----------
foreach ($f in Get-ChildItem (Join-Path $raiz 'src') -Recurse -Include *.c) {
    if ($f.Name -in 'textos.c', 'textos_en.c') { continue }
    $texto = [IO.File]::ReadAllText($f.FullName)
    foreach ($m in [regex]::Matches($texto, '\b(?:T|TW|TG|TR|tr_widget\([^,]+,)\s*\(?\s*"((?:[^"\\]|\\.)*)"\s*\)')) {
        $s = $m.Groups[1].Value
        if ($claves.ContainsKey($s) -or $s -notmatch '[áéíóúñÁÉÍÓÚÑ¿¡]') { continue }
        $linea = ($texto.Substring(0, $m.Index) -split "`n").Count
        $avisos.Add("$($f.Name):${linea}: sin traducción: `"$s`"")
    }
}

# ---------- ayuda: globos traducidos y menús con descripción ----------
# Todo texto de tr_tooltip() debe estar en la tabla de traducción (tenga o no tildes), y toda
# opción de menú de las dos interfaces debe tener su descripción en src/gui/common/ayuda.c.
$ayuda = [IO.File]::ReadAllText((Join-Path $raiz 'src\gui\common\ayuda.c'))
$iniMenus = $ayuda.IndexOf('static const MenuHelp MENUS[]')
$menusAyuda = @{}
if ($iniMenus -lt 0) { $errores.Add('ayuda.c: no se encontró la tabla MENUS') }
else {
    $bloque = $ayuda.Substring($iniMenus, $ayuda.IndexOf('};', $iniMenus) - $iniMenus)
    foreach ($m in [regex]::Matches($bloque, '\{\s*"((?:[^"\\]|\\.)*)"\s*,')) { $menusAyuda[$m.Groups[1].Value] = 1 }
}
function Clave-Menu([string]$s) {
    $s = ($s -split '\\t')[0] -replace '[&_]', ''
    return $s.TrimEnd('.', ' ', '…')
}
foreach ($f in Get-ChildItem (Join-Path $raiz 'src\gui') -Recurse -Include *.c) {
    $texto = [IO.File]::ReadAllText($f.FullName)
    foreach ($m in [regex]::Matches($texto, '\btr_tooltip\s*\([^,;]+,\s*"((?:[^"\\]|\\.)*)"\s*\)')) {
        $s = $m.Groups[1].Value
        if (-not $claves.ContainsKey($s)) {
            $linea = ($texto.Substring(0, $m.Index) -split "`n").Count
            $errores.Add("$($f.Name):${linea}: globo sin traducción: `"$s`"")
        }
    }
    if ($f.Name -eq 'app.c' -and $menusAyuda.Count) {
        foreach ($m in [regex]::Matches($texto, '\badd_(?:item|cmd|popup|menu|check|radio)\s*\([^"\n;]*?"((?:[^"\\]|\\.)*)"')) {
            $k = Clave-Menu $m.Groups[1].Value
            if (-not $menusAyuda.ContainsKey($k)) {
                $linea = ($texto.Substring(0, $m.Index) -split "`n").Count
                $errores.Add("$($f.Directory.Name)/$($f.Name):${linea}: menú sin ayuda en ayuda.c: `"$k`"")
            }
        }
    }
}

# ---------- tablas de fábrica (datos/fuente): gemelas _es y títulos ----------
$datos = Join-Path $raiz 'datos\fuente'
$titulos = @{}
$aliasVistos = @{}
$rutaTit = Join-Path $datos '_titles.csv'
if (Test-Path $rutaTit) {
    foreach ($r in Import-Csv $rutaTit -Encoding utf8) {
        $k = "$($r.table)|$($r.column)"
        if ($titulos.ContainsKey($k)) { $errores.Add("_titles.csv: título repetido para $($r.table).$($r.column)") }
        $titulos[$k] = 1
        if (-not $r.title -or -not $r.title_es) { $errores.Add("_titles.csv: falta un título de $($r.table).$($r.column)") }
        if ($r.alias_es) {
            $ka = "$($r.table)|$($r.alias_es)".ToLower()
            if ($aliasVistos.ContainsKey($ka)) { $errores.Add("_titles.csv: nombre en español repetido en $($r.table): $($r.alias_es)") }
            $aliasVistos[$ka] = 1
        }
    }
} else { $errores.Add('falta datos/fuente/_titles.csv') }

foreach ($f in Get-ChildItem $datos -Filter *.csv) {
    $tabla = $f.BaseName
    if ($tabla -eq '_titles') { continue }
    $cab = @(((Get-Content $f.FullName -TotalCount 1 -Encoding utf8) -replace '^﻿', '').Split(',') | ForEach-Object { $_.Trim('"') })
    if (-not $titulos.ContainsKey("$tabla|")) { $errores.Add("_titles.csv: falta el título de la tabla $tabla") }
    foreach ($c in $cab) { if (-not $titulos.ContainsKey("$tabla|$c")) { $errores.Add("_titles.csv: falta el título de $tabla.$c") } }
    $gemelas = @($cab | Where-Object { $_ -like '*_es' -and $cab -contains $_.Substring(0, $_.Length - 3) })
    if (-not $gemelas) { continue }
    $n = 1
    foreach ($r in Import-Csv $f.FullName -Encoding utf8) {
        $n++
        foreach ($g in $gemelas) {
            $base = $g.Substring(0, $g.Length - 3)
            $v = $r.$base
            if ($v -and -not $r.$g -and $v -notmatch '^[-+]?[0-9.]+([eE][-+]?\d+)?$') {
                # en las tablas generadas, una gemela vacía es "igual que en inglés" sólo si así se escribe igual
                if ($tabla -in 'elements', 'particles') { continue }
                $errores.Add("${tabla}.csv fila ${n}: falta $g de `"$v`"")
            }
        }
    }
}

foreach ($a in $avisos) { Write-Host "aviso: $a" -ForegroundColor Yellow }
foreach ($e in $errores) { Write-Host "error: $e" -ForegroundColor Red }
if ($errores.Count) { Write-Host "Revisión de textos: $($errores.Count) errores"; exit 1 }
Write-Host "Revisión de textos correcta ($($claves.Count) traducciones de la interfaz, $($avisos.Count) avisos)"
exit 0
