# revisar_textos.ps1 — comprueba que la interfaz y las tablas estén completas en los dos idiomas.
# Lo ejecuta ".\build.ps1 test" después de las pruebas del motor; también se puede usar solo:
#     .\herramientas\revisar_textos.ps1
#
# Errores (hacen fallar la prueba):
#   - claves repetidas en las tablas de traducción (src/core/textos_en.c, src/gui/common/textos.c,
#     y la de la consola en src/cli/main.c);
#   - pares cuyo inglés no tiene los mismos marcadores de formato (%s, %d, %.0f...) en el mismo orden;
#   - celdas de texto sin traducción en una columna gemela _en de datos/*.csv;
#   - columnas o tablas de datos/ sin título en datos/columnas.csv (o con un título vacío).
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

# ---------- tablas de datos: gemelas _en y títulos ----------
$datos = Join-Path $raiz 'datos'
$titulos = @{}
$rutaTit = Join-Path $datos 'columnas.csv'
if (Test-Path $rutaTit) {
    foreach ($r in Import-Csv $rutaTit -Encoding utf8) {
        $k = "$($r.tabla)|$($r.columna)"
        if ($titulos.ContainsKey($k)) { $errores.Add("columnas.csv: título repetido para $($r.tabla).$($r.columna)") }
        $titulos[$k] = 1
        if (-not $r.titulo -or -not $r.titulo_en) { $errores.Add("columnas.csv: falta un título de $($r.tabla).$($r.columna)") }
    }
} else { $errores.Add('falta datos/columnas.csv') }

foreach ($f in Get-ChildItem $datos -Filter *.csv) {
    $tabla = $f.BaseName
    $cab = @(((Get-Content $f.FullName -TotalCount 1 -Encoding utf8) -replace '^﻿', '').Split(',') | ForEach-Object { $_.Trim('"') })
    if ($tabla -ne 'columnas') {   # una tabla de prueba o del usuario puede no tener títulos: sólo las del programa
        $delPrograma = $titulos.ContainsKey("$tabla|")
        if ($delPrograma) {
            foreach ($c in $cab) { if (-not $titulos.ContainsKey("$tabla|$c")) { $errores.Add("columnas.csv: falta el título de $tabla.$c") } }
        }
    }
    $gemelas = @($cab | Where-Object { $_ -like '*_en' -and $cab -contains $_.Substring(0, $_.Length - 3) })
    if (-not $gemelas) { continue }
    $n = 1
    foreach ($r in Import-Csv $f.FullName -Encoding utf8) {
        $n++
        foreach ($g in $gemelas) {
            $base = $g.Substring(0, $g.Length - 3)
            $v = $r.$base
            if ($v -and -not $r.$g -and $v -notmatch '^[-+]?[0-9.]+([eE][-+]?\d+)?$') {
                # en las tablas generadas, una gemela vacía es "igual que en español" sólo si así se escribe igual
                if ($tabla -in 'elementos', 'particulas') { continue }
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
