AmazingCalc for Windows — portable version
==========================================
(En español: LEEME.txt)

This folder has everything the calculator needs, and you can move or copy it anywhere: to a USB
drive or to another Windows computer. There is nothing to install: the calculator always uses the
data folder next to it. Move the whole folder, not just the program.

  AmazingCalc.exe     the calculator with windows (double-click)
  ncalc.exe           the console version (ncalc, or ncalc -e "2+2")
  datos\              the data folder. It comes with the factory database
                      (amazingcalc_default.db, read-only). The first time, the calculator creates
                      amazingcalc.db from it, with all the tables and settings; your session
                      (sesion.ncp) is also saved here. Backups go to the backups folder inside it
  examples\           sample program in English (File > Run program file)
  ejemplos\           the same sample program in Spanish

Language: the calculator starts in English. To change it, use Tools > Options > Language.

Data folder in English: with the calculator closed, you can rename datos to data. The calculator
finds it under either name (if both exist, it uses datos).

Upgrading: copy the new programs and datos\amazingcalc_default.db over your folder (if you renamed
datos to data, put that file in data). Your tables, settings and session are kept. Coming from 1.1,
your .csv tables and settings (ventana.ini) move to the database by themselves the first time, and
the original files are left in the backup-1.1 folder, inside the data folder.

Shortcut: right-click AmazingCalc.exe > Show more options > Send to > Desktop. If you move the
folder, create it again.

Put the folder where you can write (Documents, Desktop, a USB drive). In "Program Files" Windows
does not let the calculator save the session or the changes to the tables.

When you open it on another computer, Windows may warn that the program is from an unknown
publisher, because it has no digital signature.

Requirements: 64-bit Windows 10 or 11.
