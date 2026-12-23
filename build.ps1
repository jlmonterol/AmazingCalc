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
# y la configuración). Sólo lleva la base de datos de fábrica (amazingcalc_default.db, de sólo
# lectura), no la sesión, la base ni la configuración de quien la compila. Si la carpeta ya existe,
# se actualizan los programas y la base de fábrica; amazingcalc.db (la del usuario) no se toca.
if ($Target -eq "version-final") {
    & mingw32-make all gui $ld
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
    $ErrorActionPreference = "Stop"
    $dist = "$PSScriptRoot\VersionFinalWindows"
    New-Item -ItemType Directory -Force "$dist\datos", "$dist\ejemplos", "$dist\examples" | Out-Null
    foreach ($exe in "AmazingCalc.exe", "ncalc.exe") {
        Copy-Item "$PSScriptRoot\build\$exe" $dist -Force
        & strip "$dist\$exe"
        if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
    }
    Copy-Item "$PSScriptRoot\src\gui\win32\LEEME.txt", "$PSScriptRoot\src\gui\win32\README.txt" $dist -Force
    # los ejemplos son del programa: siempre se actualizan. La base de datos puede tener cambios
    # del usuario: sólo se copia la de fábrica si falta (la 1.2 migra las tablas .csv de la 1.1)
    Copy-Item "$PSScriptRoot\ejemplos\*.ncp" "$dist\ejemplos" -Force
    Copy-Item "$PSScriptRoot\examples\*.ncp" "$dist\examples" -Force
    # la copia de fábrica (de sólo lectura) siempre se renueva; amazingcalc.db, la del usuario, no se toca:
    # el programa la crea a partir de la de fábrica la primera vez y pasa a ella los datos de la 1.1
    & "$PSScriptRoot\build\ncalc.exe" --instalar-fabrica "$PSScriptRoot\build\fabrica\amazingcalc.db" "$dist\datos"
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
    Write-Output "Lista: $dist (se puede mover o copiar entera)"
    exit 0
}

& mingw32-make $Target $ld
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
# las pruebas incluyen la revisión de traducciones (interfaz y tablas en español e inglés)
if ($Target -eq "test") { & "$PSScriptRoot\herramientas\revisar_textos.ps1"; exit $LASTEXITCODE }
exit 0
