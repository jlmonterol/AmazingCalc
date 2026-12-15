# generar_icono.ps1 — dibuja el icono de AmazingCalc: src/gui/win32/app.ico y src/gui/gtk/amazingcalc.png
# (varios tamaños en PNG dentro de un solo .ico).
Add-Type -AssemblyName System.Drawing

function New-IconPng([int]$size) {
    $bmp = New-Object System.Drawing.Bitmap $size, $size
    $g = [System.Drawing.Graphics]::FromImage($bmp)
    $g.SmoothingMode = 'AntiAlias'
    $g.TextRenderingHint = 'AntiAliasGridFit'
    $g.Clear([System.Drawing.Color]::Transparent)

    $r = [Math]::Max(2, [int]($size * 0.22))
    $path = New-Object System.Drawing.Drawing2D.GraphicsPath
    $w = $size - 1
    $path.AddArc(0, 0, $r, $r, 180, 90)
    $path.AddArc($w - $r, 0, $r, $r, 270, 90)
    $path.AddArc($w - $r, $w - $r, $r, $r, 0, 90)
    $path.AddArc(0, $w - $r, $r, $r, 90, 90)
    $path.CloseFigure()
    $rect = New-Object System.Drawing.Rectangle 0, 0, $size, $size
    $brush = New-Object System.Drawing.Drawing2D.LinearGradientBrush $rect, ([System.Drawing.Color]::FromArgb(0, 120, 215)), ([System.Drawing.Color]::FromArgb(0, 70, 150)), 90
    $g.FillPath($brush, $path)

    # pantalla clara arriba
    $sx = [int]($size * 0.16); $sy = [int]($size * 0.14); $sw = $size - 2 * $sx; $sh = [int]($size * 0.26)
    $g.FillRectangle((New-Object System.Drawing.SolidBrush ([System.Drawing.Color]::FromArgb(235, 245, 255))), $sx, $sy, $sw, $sh)

    # símbolo f(x) abajo
    $font = New-Object System.Drawing.Font 'Segoe UI', ([float]($size * 0.36)), ([System.Drawing.FontStyle]::Bold), ([System.Drawing.GraphicsUnit]::Pixel)
    $fmt = New-Object System.Drawing.StringFormat
    $fmt.Alignment = 'Center'; $fmt.LineAlignment = 'Center'
    $area = New-Object System.Drawing.RectangleF 0, ([float]($size * 0.40)), ([float]$size), ([float]($size * 0.56))
    $g.DrawString('ƒx', $font, [System.Drawing.Brushes]::White, $area, $fmt)
    $g.Dispose()

    $ms = New-Object System.IO.MemoryStream
    $bmp.Save($ms, [System.Drawing.Imaging.ImageFormat]::Png)
    $bmp.Dispose()
    return ,$ms.ToArray()
}

$sizes = 16, 24, 32, 48, 64, 256
$pngs = foreach ($s in $sizes) { ,(New-IconPng $s) }

$out = New-Object System.IO.MemoryStream
$bw = New-Object System.IO.BinaryWriter $out
$bw.Write([UInt16]0); $bw.Write([UInt16]1); $bw.Write([UInt16]$sizes.Count)
$offset = 6 + 16 * $sizes.Count
for ($i = 0; $i -lt $sizes.Count; $i++) {
    $s = $sizes[$i]
    $bw.Write([byte]($(if ($s -ge 256) { 0 } else { $s })))
    $bw.Write([byte]($(if ($s -ge 256) { 0 } else { $s })))
    $bw.Write([byte]0); $bw.Write([byte]0)
    $bw.Write([UInt16]1); $bw.Write([UInt16]32)
    $bw.Write([UInt32]$pngs[$i].Length); $bw.Write([UInt32]$offset)
    $offset += $pngs[$i].Length
}
foreach ($p in $pngs) { $bw.Write($p) }
$bw.Flush()
$dest = Join-Path $PSScriptRoot '..\src\gui\win32\app.ico'
[IO.File]::WriteAllBytes($dest, $out.ToArray())
"Icono generado: $dest"
# PNG de 256 px para Linux (lanzador .desktop e icono de la ventana GTK)
$png = Join-Path $PSScriptRoot '..\src\gui\gtk\amazingcalc.png'
[IO.File]::WriteAllBytes($png, $pngs[$sizes.Count - 1])
"Icono generado: $png"
