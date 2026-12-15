# build.ps1 — compila en Windows con WinLibs (GCC).
#   .\build.ps1                consola  -> build\ncalc.exe
#   .\build.ps1 gui            calculadora con ventanas -> build\AmazingCalc.exe
#   .\build.ps1 test           pruebas del motor y revisión de traducciones (herramientas\revisar_textos.ps1)
#   .\build.ps1 version-final  VersionFinalWindows\: carpeta portátil con programas y tablas
#   .\build.ps1 clean
#
# GCC falla al enlazar si está instalado en una ruta con espacios (p. ej. el perfil
# "C:\Users\Nombre Apellido"). Por eso se usa el enlace C:\winlibs y la opción -B.
param([string]$Target = "all")

$gccRoot = "C:\winlibs"
if (-not (Test-Path "$gccRoot\bin\gcc.exe")) {
    Write-Error "No se encuentra GCC en $gccRoot. Instale WinLibs y cree el enlace C:\winlibs."
    exit 1
}
$env:Path = "$gccRoot\bin;" + $env:Path
$ld = "EXTRA_LDFLAGS=-B$($gccRoot -replace '\\','/')/x86_64-w64-mingw32/lib/"

# Versión portátil: la calculadora usa la carpeta datos\ que tiene al lado (y guarda ahí la sesión
# y la configuración). Sólo lleva las tablas .csv, no la sesión ni la configuración de quien la
# compila. Si la carpeta ya existe, se actualizan los programas y se agregan las tablas que falten,
# sin pisar las que se hayan cambiado.
if ($Target -eq "version-final") {
    & mingw32-make all gui $ld
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
    $ErrorActionPreference = "Stop"
    $dist = "$PSScriptRoot\VersionFinalWindows"
    New-Item -ItemType Directory -Force "$dist\datos", "$dist\ejemplos" | Out-Null
    foreach ($exe in "AmazingCalc.exe", "ncalc.exe") {
        Copy-Item "$PSScriptRoot\build\$exe" $dist -Force
        & strip "$dist\$exe"
        if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
    }
    Copy-Item "$PSScriptRoot\src\gui\win32\LEEME.txt" $dist -Force
    # los ejemplos son del programa: siempre se actualizan. Las tablas pueden tener cambios del
    # usuario: sólo se copian las que faltan, y se avisa de las que son distintas
    Copy-Item "$PSScriptRoot\ejemplos\*.ncp" "$dist\ejemplos" -Force
    foreach ($f in Get-ChildItem "$PSScriptRoot\datos\*.csv") {
        $to = "$dist\datos\$($f.Name)"
        if (-not (Test-Path $to)) { Copy-Item $f.FullName $to }
        elseif ((Get-FileHash $f.FullName).Hash -ne (Get-FileHash $to).Hash) {
            Write-Output "Aviso: datos\$($f.Name) de VersionFinalWindows es distinta de la del proyecto y no se reemplaza (puede tener cambios del usuario; bórrela para poner la del proyecto)"
        }
    }
    Write-Output "Lista: $dist (se puede mover o copiar entera)"
    exit 0
}

& mingw32-make $Target $ld
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
# las pruebas incluyen la revisión de traducciones (interfaz y tablas en español e inglés)
if ($Target -eq "test") { & "$PSScriptRoot\herramientas\revisar_textos.ps1"; exit $LASTEXITCODE }
exit 0
