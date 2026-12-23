# AmazingCalc — compila con GCC en Linux y con MinGW-w64 (w64devkit / MSYS2) en Windows.
# En Linux todo lo compilado va a build/Linux (en Windows, a build\), para no mezclarlo.
#   make          -> consola (build/Linux/ncalc)
#   make gtk      -> calculadora con ventanas en Linux (build/Linux/amazingcalc, necesita libgtk-3-dev y libcurl4-openssl-dev)
#   make gui      -> calculadora con ventanas en Windows (build/AmazingCalc.exe)
#   make test     -> pruebas del motor
#   make escritorio -> build/Linux/amazingcalc.desktop e icono junto al ejecutable (Linux)
#   make instalar-usuario / desinstalar-usuario  -> menú de aplicaciones del usuario, sin sudo
#   make version-final -> VersionFinalLinux/: carpeta portátil con ejecutables, tablas e icono
#   sudo make install / uninstall   (Linux; PREFIX=/usr/local por defecto)
#   make clean

ifeq ($(origin CC),default)
  CC := gcc
endif
CFLAGS  ?= -std=c11 -O2 -Wall -Wextra -pedantic
LDLIBS  := -lm
# Opciones extra de enlace (build.ps1 las usa para evitar rutas con espacios en Windows)
EXTRA_LDFLAGS ?=

ifeq ($(OS),Windows_NT)
  EXE   := .exe
  MKDIR  = if not exist $(BUILD) mkdir $(BUILD)
  RMDIR  = if exist $(BUILD) rmdir /s /q $(BUILD)
  TESTRUN = "$(BUILD)/test_core.exe"
  TESTRUN2 = "$(BUILD)/test_comunes.exe"
  CLI_LIBS := -lshell32
else
  EXE   :=
  MKDIR  = mkdir -p $(BUILD)
  RMDIR  = rm -rf $(BUILD)
  TESTRUN = ./$(BUILD)/test_core
  TESTRUN2 = ./$(BUILD)/test_comunes
  CLI_LIBS :=
endif

CORE_SRC := src/core/lexer.c src/core/parser.c src/core/eval.c \
            src/core/builtins.c src/core/format.c src/core/db.c src/core/fileio.c \
            src/core/cplx.c src/core/matrix.c src/core/lang.c src/core/textos_en.c src/core/fechas.c src/core/tasas.c
CORE_HDR := src/core/calc.h src/core/internal.h src/core/version.h

# SQLite (dominio público, src/third_party/sqlite): la base de datos de las tablas. Se compila una
# sola vez, aparte y sin los avisos estrictos del resto del código.
SQLITE_DIR  := src/third_party/sqlite
SQLITE_OPTS := -DSQLITE_THREADSAFE=0 -DSQLITE_OMIT_LOAD_EXTENSION -DSQLITE_OMIT_DEPRECATED \
               -DSQLITE_DQS=0 -DSQLITE_DEFAULT_MEMSTATUS=0 -DSQLITE_ENABLE_FTS5 -DSQLITE_OMIT_SHARED_CACHE
SQLITE_OBJ  = $(BUILD)/sqlite3.o
INC := -Isrc/core -I$(SQLITE_DIR)
FUENTE  := $(wildcard datos/fuente/*.csv)
FABRICA  = $(BUILD)/fabrica

ifeq ($(OS),Windows_NT)
  BUILD := build
else
  BUILD := build/Linux
endif

all: $(BUILD)/ncalc$(EXE) $(FABRICA)/amazingcalc.db

$(SQLITE_OBJ): $(SQLITE_DIR)/sqlite3.c $(SQLITE_DIR)/sqlite3.h | $(BUILD)
	$(CC) -O2 -w $(SQLITE_OPTS) -c -o $@ $(SQLITE_DIR)/sqlite3.c

# Base de datos de fábrica: se genera con ncalc a partir de las tablas de datos/fuente (que son
# las que se guardan en el repositorio, para ver en cada versión qué datos cambiaron).
$(FABRICA)/amazingcalc.db: $(FUENTE) $(BUILD)/ncalc$(EXE)
	"$(BUILD)/ncalc$(EXE)" --crear-base $(FABRICA) $(FUENTE)

# datos/amazingcalc_default.db: la copia de fábrica, de sólo lectura, que acompaña al programa.
# Se renueva cada vez que cambian los datos de fábrica. La base del usuario (amazingcalc.db) la
# crea el programa a partir de ella la primera vez que se abre, y nunca se reemplaza al compilar.
datos/amazingcalc_default.db: $(FABRICA)/amazingcalc.db
	"$(BUILD)/ncalc$(EXE)" --instalar-fabrica $(FABRICA)/amazingcalc.db datos

base-de-datos: $(FABRICA)/amazingcalc.db
	"$(BUILD)/ncalc$(EXE)" --instalar-fabrica $(FABRICA)/amazingcalc.db datos

$(BUILD)/ncalc$(EXE): $(CORE_SRC) $(CORE_HDR) src/cli/main.c $(SQLITE_OBJ) | $(BUILD)
	$(CC) $(CFLAGS) $(INC) -o $@ $(CORE_SRC) src/cli/main.c $(SQLITE_OBJ) $(EXTRA_LDFLAGS) $(CLI_LIBS) $(LDLIBS)

$(BUILD)/test_core$(EXE): $(CORE_SRC) $(CORE_HDR) tests/test_core.c $(SQLITE_OBJ) | $(BUILD)
	$(CC) $(CFLAGS) $(INC) -DFABRICA=\"$(FABRICA)\" -o $@ $(CORE_SRC) tests/test_core.c $(SQLITE_OBJ) $(EXTRA_LDFLAGS) $(LDLIBS)

# Interfaz gráfica de Windows (API Win32)
COMMON_SRC := src/gui/common/modos.c src/gui/common/temas.c src/gui/common/textos.c src/gui/common/nutricion.c src/gui/common/pantalla.c src/gui/common/constantes.c src/gui/common/periodica.c src/gui/common/energia.c src/gui/common/cronometro.c src/gui/common/ascii.c src/gui/common/atajos.c src/gui/common/pomodoro.c src/gui/common/graficas.c src/gui/common/calendario.c src/gui/common/tablavista.c src/gui/common/ayuda.c src/gui/common/tasacuadro.c src/gui/common/monedas.c
COMMON_HDR := src/gui/common/modos.h src/gui/common/temas.h src/gui/common/textos.h src/gui/common/nutricion.h src/gui/common/pantalla.h src/gui/common/constantes.h src/gui/common/periodica.h src/gui/common/energia.h src/gui/common/cronometro.h src/gui/common/ascii.h src/gui/common/atajos.h src/gui/common/pomodoro.h src/gui/common/graficas.h src/gui/common/calendario.h src/gui/common/tablavista.h src/gui/common/ayuda.h src/gui/common/tasacuadro.h src/gui/common/monedas.h
GUI_SRC := src/gui/win32/app.c src/gui/win32/editor.c src/gui/win32/viewers.c src/gui/win32/convert.c src/gui/win32/matrices.c src/gui/win32/tema.c src/gui/win32/opciones.c src/gui/win32/nutricion.c src/gui/win32/constantes.c src/gui/win32/periodica.c src/gui/win32/particulas.c src/gui/win32/detalle.c src/gui/win32/energia.c src/gui/win32/ascii.c src/gui/win32/atajos.c src/gui/win32/micronutrientes.c src/gui/win32/pomodoro.c src/gui/win32/acerca.c src/gui/win32/fechas.c src/gui/win32/graficas.c src/gui/win32/globos.c src/gui/win32/tasa.c src/gui/win32/red.c src/gui/win32/monedas.c
GUI_DEP := src/gui/win32/gui.h src/gui/win32/app.rc src/gui/win32/app.manifest src/gui/win32/app.ico

gui: $(BUILD)/AmazingCalc.exe datos/amazingcalc_default.db

$(BUILD)/app_res.o: $(GUI_DEP) src/core/version.h | $(BUILD)
	windres --include-dir src/gui/win32 --include-dir src/core -o $@ src/gui/win32/app.rc

$(BUILD)/AmazingCalc.exe: $(CORE_SRC) $(CORE_HDR) $(GUI_SRC) $(COMMON_SRC) $(COMMON_HDR) src/gui/win32/gui.h $(BUILD)/app_res.o $(SQLITE_OBJ) | $(BUILD)
	$(CC) $(CFLAGS) -Wno-missing-field-initializers -municode -mwindows $(INC) -Isrc/gui/common -o $@ $(CORE_SRC) $(COMMON_SRC) $(GUI_SRC) $(BUILD)/app_res.o $(SQLITE_OBJ) $(EXTRA_LDFLAGS) -lcomctl32 -lcomdlg32 -lgdi32 -lshell32 -ldwmapi -luxtheme -lwinmm -lgdiplus -lwinhttp $(LDLIBS)

# Interfaz gráfica de Linux (GTK 3, la del sistema). GLib usa extensiones de GNU: gnu11.
GTK_SRC := src/gui/gtk/app.c src/gui/gtk/editor.c src/gui/gtk/viewers.c src/gui/gtk/convert.c src/gui/gtk/matrices.c src/gui/gtk/opciones.c src/gui/gtk/nutricion.c src/gui/gtk/constantes.c src/gui/gtk/periodica.c src/gui/gtk/particulas.c src/gui/gtk/detalle.c src/gui/gtk/energia.c src/gui/gtk/ascii.c src/gui/gtk/atajos.c src/gui/gtk/micronutrientes.c src/gui/gtk/pomodoro.c src/gui/gtk/acerca.c src/gui/gtk/fechas.c src/gui/gtk/graficas.c src/gui/gtk/tasa.c src/gui/gtk/red.c src/gui/gtk/monedas.c
GTK_PKG := gtk+-3.0
PREFIX  ?= /usr/local

gtk: $(BUILD)/amazingcalc datos/amazingcalc_default.db

$(BUILD)/amazingcalc: $(CORE_SRC) $(CORE_HDR) $(GTK_SRC) $(COMMON_SRC) $(COMMON_HDR) src/gui/gtk/gui.h $(SQLITE_OBJ) | $(BUILD)
	$(CC) -std=gnu11 -O2 -Wall -Wextra -Wno-missing-field-initializers $(INC) -Isrc/gui/common $(shell pkg-config --cflags $(GTK_PKG) libcurl) -o $@ \
	    $(CORE_SRC) $(COMMON_SRC) $(GTK_SRC) $(SQLITE_OBJ) $(shell pkg-config --libs $(GTK_PKG) libcurl) $(LDLIBS)

# Acceso directo para usar la versión de build/Linux sin instalarla: el .desktop con la ruta
# completa del ejecutable y del icono (un ejecutable de Linux no lleva el icono dentro: lo
# pone el escritorio a partir del .desktop). El icono también va junto al ejecutable.
APPS_DIR  := $(HOME)/.local/share/applications
ICONS_DIR := $(HOME)/.local/share/icons/hicolor/256x256/apps

escritorio: $(BUILD)/amazingcalc.desktop $(BUILD)/amazingcalc.png

$(BUILD)/amazingcalc.png: src/gui/gtk/amazingcalc.png | $(BUILD)
	cp $< $@

$(BUILD)/amazingcalc.desktop: src/gui/gtk/amazingcalc.desktop $(BUILD)/amazingcalc | $(BUILD)
	sed -e 's|^Exec=.*|Exec="$(CURDIR)/$(BUILD)/amazingcalc"|' \
	    -e 's|^Icon=.*|Icon=$(CURDIR)/$(BUILD)/amazingcalc.png|' \
	    -e 's|^\[Desktop Entry\]|&\nPath=$(CURDIR)/$(BUILD)|' $< > $@
	chmod +x $@

# en el menú de aplicaciones del usuario (sin sudo), apuntando a la versión de build/Linux
instalar-usuario: escritorio
	install -Dm644 $(BUILD)/amazingcalc.png $(ICONS_DIR)/amazingcalc.png
	install -Dm755 $(BUILD)/amazingcalc.desktop $(APPS_DIR)/amazingcalc.desktop
	rm -f $(APPS_DIR)/nuevacalc.desktop $(ICONS_DIR)/nuevacalc.png   # el nombre anterior a la 1.0
	-update-desktop-database $(APPS_DIR) 2>/dev/null
	-gtk-update-icon-cache -q -t $(HOME)/.local/share/icons/hicolor 2>/dev/null

desinstalar-usuario:
	rm -f $(APPS_DIR)/amazingcalc.desktop $(ICONS_DIR)/amazingcalc.png
	-update-desktop-database $(APPS_DIR) 2>/dev/null

# Versión portátil: se puede mover a cualquier sitio u otro equipo. La calculadora usa la
# carpeta datos/ que tiene al lado (y guarda ahí la sesión y la configuración). Sólo lleva las
# tablas .csv, no la sesión ni la configuración de quien la compila. Si la carpeta ya existe,
# se actualizan los programas y los ejemplos, y se copian las tablas que falten; las distintas
# de las del proyecto no se pisan (pueden tener cambios del usuario), pero se avisa.
DIST := VersionFinalLinux

version-final: $(BUILD)/amazingcalc $(BUILD)/ncalc $(FABRICA)/amazingcalc.db
	mkdir -p $(DIST)/datos $(DIST)/ejemplos $(DIST)/examples
	rm -f $(DIST)/nuevacalc $(DIST)/nuevacalc.png   # el nombre anterior a la 1.0
	rm -f $(DIST)/amazingcalc $(DIST)/ncalc   # se borra antes de copiar: así se puede actualizar aunque la calculadora esté abierta
	cp $(BUILD)/amazingcalc $(BUILD)/ncalc src/gui/gtk/crear-acceso-directo.sh src/gui/gtk/create-shortcut.sh $(DIST)/
	strip $(DIST)/amazingcalc $(DIST)/ncalc
	-chmod 755 $(DIST)/amazingcalc $(DIST)/ncalc $(DIST)/crear-acceso-directo.sh $(DIST)/create-shortcut.sh 2>/dev/null
	cp src/gui/gtk/amazingcalc.png src/gui/gtk/LEEME.txt src/gui/gtk/README.txt $(DIST)/
	cp ejemplos/*.ncp $(DIST)/ejemplos/
	cp examples/*.ncp $(DIST)/examples/
	"$(BUILD)/ncalc" --instalar-fabrica $(FABRICA)/amazingcalc.db $(DIST)/datos   # la de fábrica; amazingcalc.db no se toca
	@echo "Lista: $(DIST)/ (se puede mover o copiar entera)"

install: $(BUILD)/amazingcalc $(BUILD)/ncalc $(FABRICA)/amazingcalc.db
	install -Dm755 $(BUILD)/amazingcalc $(DESTDIR)$(PREFIX)/bin/amazingcalc
	install -Dm755 $(BUILD)/ncalc $(DESTDIR)$(PREFIX)/bin/ncalc
	install -Dm644 src/gui/gtk/amazingcalc.desktop $(DESTDIR)$(PREFIX)/share/applications/amazingcalc.desktop
	install -Dm644 src/gui/gtk/amazingcalc.png $(DESTDIR)$(PREFIX)/share/icons/hicolor/256x256/apps/amazingcalc.png
	install -Dm444 $(FABRICA)/amazingcalc.db $(DESTDIR)$(PREFIX)/share/amazingcalc/amazingcalc_default.db

uninstall:
	rm -f $(DESTDIR)$(PREFIX)/bin/amazingcalc $(DESTDIR)$(PREFIX)/bin/ncalc
	rm -f $(DESTDIR)$(PREFIX)/share/applications/amazingcalc.desktop
	rm -f $(DESTDIR)$(PREFIX)/share/icons/hicolor/256x256/apps/amazingcalc.png
	rm -rf $(DESTDIR)$(PREFIX)/share/amazingcalc

# la parte común de las interfaces (nutrientes y Pomodoro), sin ventanas
$(BUILD)/test_comunes$(EXE): $(CORE_SRC) $(CORE_HDR) $(COMMON_SRC) $(COMMON_HDR) tests/test_comunes.c $(SQLITE_OBJ) | $(BUILD)
	$(CC) $(CFLAGS) -Wno-missing-field-initializers $(INC) -Isrc/gui/common -DFABRICA=\"$(FABRICA)\" -o $@ $(CORE_SRC) $(COMMON_SRC) tests/test_comunes.c $(SQLITE_OBJ) $(EXTRA_LDFLAGS) $(LDLIBS)

test: $(BUILD)/test_core$(EXE) $(BUILD)/test_comunes$(EXE) $(FABRICA)/amazingcalc.db
	$(TESTRUN)
	$(TESTRUN2)

$(BUILD):
	$(MKDIR)

clean:
	$(RMDIR)

.PHONY: all gui gtk base-de-datos version-final escritorio instalar-usuario desinstalar-usuario install uninstall test clean
