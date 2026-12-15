#!/bin/sh
# crear-acceso-directo.sh — pone AmazingCalc, con su icono, en el menú de aplicaciones del usuario,
# apuntando a esta carpeta. Si se mueve la carpeta, se vuelve a ejecutar desde el sitio nuevo.
#   ./crear-acceso-directo.sh          crea o actualiza el acceso
#   ./crear-acceso-directo.sh quitar   lo quita
set -e
DIR=$(cd "$(dirname "$0")" && pwd)
APPS="${XDG_DATA_HOME:-$HOME/.local/share}/applications"
ARCHIVO="$APPS/amazingcalc.desktop"

if [ "$1" = "quitar" ]; then
    rm -f "$ARCHIVO"
    update-desktop-database "$APPS" 2>/dev/null || true
    echo "Acceso directo quitado."
    exit 0
fi

if [ ! -x "$DIR/amazingcalc" ]; then
    echo "No se encuentra $DIR/amazingcalc" >&2
    exit 1
fi
mkdir -p "$APPS"
rm -f "$APPS/nuevacalc.desktop"   # el nombre anterior a la 1.0
cat > "$ARCHIVO" <<EOF
[Desktop Entry]
Type=Application
Name=AmazingCalc
GenericName=Calculadora programable
Comment=Calculadora científica programable con base de datos de tablas
Exec="$DIR/amazingcalc"
Path=$DIR
Icon=$DIR/amazingcalc.png
Terminal=false
Categories=Utility;Calculator;
Keywords=calculadora;calculator;científica;programable;tabla periódica;
StartupNotify=true
StartupWMClass=amazingcalc
EOF
chmod +x "$ARCHIVO"
update-desktop-database "$APPS" 2>/dev/null || true
echo "AmazingCalc está en el menú de aplicaciones (apunta a $DIR)."
