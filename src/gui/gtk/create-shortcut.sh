#!/bin/sh
# create-shortcut.sh — adds AmazingCalc, with its icon, to your applications menu, pointing to this
# folder. If you move the folder, run it again from the new place.
#   ./create-shortcut.sh          creates or updates the shortcut
#   ./create-shortcut.sh remove   removes it
AC_LANG=en exec sh "$(dirname "$0")/crear-acceso-directo.sh" "$@"
