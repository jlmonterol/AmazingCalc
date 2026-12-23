#!/bin/sh
# crear-acceso-directo.sh — pone AmazingCalc, con su icono, en el menú de aplicaciones del usuario,
# apuntando a esta carpeta. Si se mueve la carpeta, se vuelve a ejecutar desde el sitio nuevo.
#   ./crear-acceso-directo.sh          crea o actualiza el acceso
#   ./crear-acceso-directo.sh quitar   lo quita
# create-shortcut.sh hace lo mismo con los mensajes en inglés (remove para quitarlo).
set -e
DIR=$(cd "$(dirname "$0")" && pwd)
APPS="${XDG_DATA_HOME:-$HOME/.local/share}/applications"
ARCHIVO="$APPS/amazingcalc.desktop"

# di "mensaje en español" "message in English"
di() { if [ "$AC_LANG" = "en" ]; then echo "$2"; else echo "$1"; fi; }

if [ "$1" = "quitar" ] || [ "$1" = "remove" ]; then
    rm -f "$ARCHIVO"
    update-desktop-database "$APPS" 2>/dev/null || true
    di "Acceso directo quitado." "Shortcut removed."
    exit 0
fi

if [ ! -x "$DIR/amazingcalc" ]; then
    di "No se encuentra $DIR/amazingcalc" "$DIR/amazingcalc was not found" >&2
    exit 1
fi
mkdir -p "$APPS"
rm -f "$APPS/nuevacalc.desktop"   # el nombre anterior a la 1.0
cat > "$ARCHIVO" <<EOF
[Desktop Entry]
Type=Application
Name=AmazingCalc
GenericName=Programmable calculator
GenericName[es]=Calculadora programable
Comment=Programmable scientific calculator with a database of tables
Comment[es]=Calculadora científica programable con base de datos de tablas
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
di "AmazingCalc está en el menú de aplicaciones (apunta a $DIR)." "AmazingCalc is in the applications menu (it points to $DIR)."
