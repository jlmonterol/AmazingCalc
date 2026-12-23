AmazingCalc for Linux — portable version
========================================
(En español: LEEME.txt)

This folder has everything the calculator needs, and you can move or copy it anywhere: to a USB
drive or to another Linux computer. There is nothing to install: the calculator always uses the
data folder next to it. Move the whole folder, not just the program.

  amazingcalc              the calculator with windows (double-click, or ./amazingcalc)
  ncalc                    the console version (./ncalc, or ./ncalc -e "2+2")
  datos/                   the data folder. It comes with the factory database
                           (amazingcalc_default.db, read-only). The first time, the calculator
                           creates amazingcalc.db from it, with all the tables and settings; your
                           session (sesion.ncp) is also saved here. Backups go to the backups
                           folder inside it
  examples/                sample program in English (File > Run program file)
  ejemplos/                the same sample program in Spanish
  amazingcalc.png          icon
  create-shortcut.sh       adds AmazingCalc with its icon to the applications menu
                           (crear-acceso-directo.sh is the same)

Language: the calculator starts in English. To change it, use Tools > Options > Language.

Data folder in English: with the calculator closed, you can rename datos to data. The calculator
finds it under either name (if both exist, it uses datos).

Upgrading: copy the new programs and datos/amazingcalc_default.db over your folder (if you renamed
datos to data, put that file in data). Your tables, settings and session are kept. Coming from 1.1,
your .csv tables and settings (ventana.ini) move to the database by themselves the first time, and
the original files are left in the backup-1.1 folder, inside the data folder.

Applications menu: run ./create-shortcut.sh. If you move the folder, run it again from the new
place. To remove it: ./create-shortcut.sh remove

Requirements: 64-bit (x86-64) Linux with GTK 3 and libcurl (to download the exchange rates), which
almost every desktop distribution includes, and the C library (glibc) 2.38 or newer: Ubuntu 24.04,
Zorin OS 18, Linux Mint 22, Debian 13, Fedora 39 or later. On older distributions, build it there
with "make gtk".
