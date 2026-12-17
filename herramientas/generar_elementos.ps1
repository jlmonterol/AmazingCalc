# generar_elementos.ps1 — genera datos/fuente/elements.csv (tabla periódica, 118 elementos), una
# de las tablas de fábrica con que el Makefile arma datos/amazingcalc.db.
#
# Fuentes (datos públicos):
#   - Masa atómica: pesos atómicos estándar abreviados de IUPAC (CIAAW). Para los
#     elementos sin isótopos estables (Tc, Pm, Po y siguientes, excepto Th, Pa y U)
#     se usa el número másico del isótopo más estable, como es habitual en las tablas.
#   - Electronegatividad: escala de Pauling; vacía cuando no hay un valor aceptado.
#   - Grupo, periodo, bloque, categoría y estado (a 25 °C) se calculan abajo.
#   - Los nombres de las columnas están en inglés. Las que terminan en _es tienen el texto en
#     español de la columna del mismo nombre (name_es, category_es, state_es, discovery_es).
#   - Radiactivo (1/0): el elemento no tiene ningún isótopo estable: Tc (43), Pm (61) y del
#     Bi (83) en adelante. El Bi-209 se desintegra con una vida media de unos 2e19 años
#     (medida en 2003), por eso se cuenta entre los elementos sin isótopos estables.
#   - Nombre en inglés, configuración electrónica, radio atómico (pm), energía de ionización y
#     afinidad electrónica (eV), estados de oxidación, puntos de fusión y ebullición (K),
#     densidad (g/cm³) y año de descubrimiento: tabla periódica de PubChem (NCBI, dominio
#     público), guardada en herramientas/fuentes/pubchem_tabla_periodica.csv y descargada de
#     https://pubchem.ncbi.nlm.nih.gov/rest/pug/periodictable/CSV
#
# Uso:  .\herramientas\generar_elementos.ps1

$datos = @'
H|Hidrógeno|1.008|2.20
He|Helio|4.0026|
Li|Litio|6.94|0.98
Be|Berilio|9.0122|1.57
B|Boro|10.81|2.04
C|Carbono|12.011|2.55
N|Nitrógeno|14.007|3.04
O|Oxígeno|15.999|3.44
F|Flúor|18.998|3.98
Ne|Neón|20.180|
Na|Sodio|22.990|0.93
Mg|Magnesio|24.305|1.31
Al|Aluminio|26.982|1.61
Si|Silicio|28.085|1.90
P|Fósforo|30.974|2.19
S|Azufre|32.06|2.58
Cl|Cloro|35.45|3.16
Ar|Argón|39.95|
K|Potasio|39.098|0.82
Ca|Calcio|40.078|1.00
Sc|Escandio|44.956|1.36
Ti|Titanio|47.867|1.54
V|Vanadio|50.942|1.63
Cr|Cromo|51.996|1.66
Mn|Manganeso|54.938|1.55
Fe|Hierro|55.845|1.83
Co|Cobalto|58.933|1.88
Ni|Níquel|58.693|1.91
Cu|Cobre|63.546|1.90
Zn|Zinc|65.38|1.65
Ga|Galio|69.723|1.81
Ge|Germanio|72.630|2.01
As|Arsénico|74.922|2.18
Se|Selenio|78.971|2.55
Br|Bromo|79.904|2.96
Kr|Kriptón|83.798|3.00
Rb|Rubidio|85.468|0.82
Sr|Estroncio|87.62|0.95
Y|Itrio|88.906|1.22
Zr|Circonio|91.224|1.33
Nb|Niobio|92.906|1.6
Mo|Molibdeno|95.95|2.16
Tc|Tecnecio|98|1.9
Ru|Rutenio|101.07|2.2
Rh|Rodio|102.91|2.28
Pd|Paladio|106.42|2.20
Ag|Plata|107.87|1.93
Cd|Cadmio|112.41|1.69
In|Indio|114.82|1.78
Sn|Estaño|118.71|1.96
Sb|Antimonio|121.76|2.05
Te|Telurio|127.60|2.1
I|Yodo|126.90|2.66
Xe|Xenón|131.29|2.60
Cs|Cesio|132.91|0.79
Ba|Bario|137.33|0.89
La|Lantano|138.91|1.10
Ce|Cerio|140.12|1.12
Pr|Praseodimio|140.91|1.13
Nd|Neodimio|144.24|1.14
Pm|Prometio|145|
Sm|Samario|150.36|1.17
Eu|Europio|151.96|
Gd|Gadolinio|157.25|1.20
Tb|Terbio|158.93|
Dy|Disprosio|162.50|1.22
Ho|Holmio|164.93|1.23
Er|Erbio|167.26|1.24
Tm|Tulio|168.93|1.25
Yb|Iterbio|173.05|
Lu|Lutecio|174.97|1.27
Hf|Hafnio|178.49|1.3
Ta|Tantalio|180.95|1.5
W|Wolframio|183.84|2.36
Re|Renio|186.21|1.9
Os|Osmio|190.23|2.2
Ir|Iridio|192.22|2.20
Pt|Platino|195.08|2.28
Au|Oro|196.97|2.54
Hg|Mercurio|200.59|2.00
Tl|Talio|204.38|1.62
Pb|Plomo|207.2|2.33
Bi|Bismuto|208.98|2.02
Po|Polonio|209|2.0
At|Astato|210|2.2
Rn|Radón|222|
Fr|Francio|223|
Ra|Radio|226|0.9
Ac|Actinio|227|1.1
Th|Torio|232.04|1.3
Pa|Protactinio|231.04|1.5
U|Uranio|238.03|1.38
Np|Neptunio|237|1.36
Pu|Plutonio|244|1.28
Am|Americio|243|
Cm|Curio|247|
Bk|Berkelio|247|
Cf|Californio|251|
Es|Einstenio|252|
Fm|Fermio|257|
Md|Mendelevio|258|
No|Nobelio|259|
Lr|Laurencio|266|
Rf|Rutherfordio|267|
Db|Dubnio|268|
Sg|Seaborgio|269|
Bh|Bohrio|270|
Hs|Hasio|269|
Mt|Meitnerio|278|
Ds|Darmstatio|281|
Rg|Roentgenio|282|
Cn|Copernicio|285|
Nh|Nihonio|286|
Fl|Flerovio|289|
Mc|Moscovio|290|
Lv|Livermorio|293|
Ts|Teneso|294|
Og|Oganesón|294|
'@ -split "`n" | Where-Object { $_.Trim() }

$inicioPeriodo = @(1, 3, 11, 19, 37, 55, 87, 119)
$gases     = 'H','He','N','O','F','Ne','Cl','Ar','Kr','Xe','Rn'
$liquidos  = 'Br','Hg'
$metaloides = 'B','Si','Ge','As','Sb','Te'
$noMetales = 'H','C','N','O','P','S','Se'

$pubchem = @{}
Import-Csv (Join-Path $PSScriptRoot 'fuentes\pubchem_tabla_periodica.csv') -Encoding utf8 | ForEach-Object { $pubchem[[int]$_.AtomicNumber] = $_ }
$ingles = @{ 'metal alcalino' = 'alkali metal'; 'metal alcalinotérreo' = 'alkaline earth metal'; 'lantánido' = 'lanthanide'
         'actínido' = 'actinide'; 'gas noble' = 'noble gas'; 'halógeno' = 'halogen'; 'metal de transición' = 'transition metal'
         'metaloide' = 'metalloid'; 'no metal' = 'nonmetal'; 'metal del bloque p' = 'post-transition metal'; 'desconocida' = 'unknown'
         'gas' = 'gas'; 'líquido' = 'liquid'; 'sólido' = 'solid'; 'desconocido' = 'unknown' }
# campo CSV: entre comillas si tiene comas o comillas
function Campo([string]$s) { if ($s -match '[,"]') { '"' + $s.Replace('"', '""') + '"' } else { $s } }

$filas = @('number,symbol,name,mass,group,period,block,category,state,electronegativity,' +
           'name_es,category_es,state_es,configuration,radius_pm,ionization_eV,affinity_eV,oxidation,' +
           'melting_K,boiling_K,density_g_cm3,discovery,radioactive,discovery_es')
$z = 0
foreach ($linea in $datos) {
    $z++
    $sim, $nombre, $masa, $en = $linea.Trim().Split('|')

    $periodo = 0
    while ($z -ge $inicioPeriodo[$periodo + 1]) { $periodo++ }
    $periodo++
    $o = $z - $inicioPeriodo[$periodo - 1]   # posición dentro del periodo, desde 0

    $grupo = ''
    switch ($periodo) {
        1 { $grupo = if ($z -eq 1) { 1 } else { 18 } }
        { $_ -in 2, 3 } { $grupo = if ($o -lt 2) { $o + 1 } else { $o + 11 } }
        { $_ -in 4, 5 } { $grupo = $o + 1 }
        { $_ -in 6, 7 } {
            if ($o -lt 2) { $grupo = $o + 1 }
            elseif ($o -le 15) { $grupo = '' }          # La–Yb, Ac–No: bloque f
            else { $grupo = $o - 13 }                   # Lu/Lr = 3 ... Rn/Og = 18
        }
    }

    $bloque = if ($grupo -eq '') { 'f' }
              elseif ($z -eq 2 -or $grupo -le 2) { 's' }
              elseif ($grupo -le 12) { 'd' }
              else { 'p' }

    $categoria =
        if ($z -ge 109) { 'desconocida' }
        elseif ($grupo -eq 1 -and $z -ne 1) { 'metal alcalino' }
        elseif ($grupo -eq 2) { 'metal alcalinotérreo' }
        elseif (($z -ge 57 -and $z -le 71)) { 'lantánido' }
        elseif (($z -ge 89 -and $z -le 103)) { 'actínido' }
        elseif ($grupo -eq 18) { 'gas noble' }
        elseif ($grupo -eq 17) { 'halógeno' }
        elseif ($bloque -eq 'd') { 'metal de transición' }
        elseif ($sim -in $metaloides) { 'metaloide' }
        elseif ($sim -in $noMetales) { 'no metal' }
        else { 'metal del bloque p' }

    $estado = if ($z -ge 100) { 'desconocido' }
              elseif ($sim -in $gases) { 'gas' }
              elseif ($sim -in $liquidos) { 'líquido' }
              else { 'sólido' }

    $pc = $pubchem[$z]
    if (-not $pc -or $pc.Symbol -ne $sim) { throw "PubChem no tiene el elemento $z ($sim)" }
    $conf = ($pc.ElectronConfiguration -replace '\s*\(predicted\)', '').Trim()   # desde Rf son configuraciones previstas
    $desc = if ($pc.YearDiscovered -eq 'Ancient') { 'antigüedad' } else { $pc.YearDiscovered }
    $desc_en = if ($pc.YearDiscovered -eq 'Ancient') { 'antiquity' } else { $desc }
    # sin ningún isótopo estable: Tc, Pm y del Bi en adelante
    $radiactivo = if ($z -eq 43 -or $z -eq 61 -or $z -ge 83) { 1 } else { 0 }
    # inglés en la columna base y español en la gemela _es
    $campos = @($z, $sim, $pc.Name, $masa, $grupo, $periodo, $bloque, $ingles[$categoria], $ingles[$estado], $en,
                $nombre, $categoria, $estado, $conf, $pc.AtomicRadius, $pc.IonizationEnergy, $pc.ElectronAffinity,
                $pc.OxidationStates, $pc.MeltingPoint, $pc.BoilingPoint, $pc.Density, $desc_en, $radiactivo, $desc) | ForEach-Object { Campo $_ }
    $filas += $campos -join ','
}

if ($z -ne 118) { throw "Se esperaban 118 elementos y hay $z" }
$destino = Join-Path $PSScriptRoot '..\datos\fuente\elements.csv'
New-Item -ItemType Directory -Force (Split-Path $destino) | Out-Null
[IO.File]::WriteAllText((Resolve-Path (Split-Path $destino)).Path + '\elements.csv', ($filas -join "`n") + "`n", (New-Object Text.UTF8Encoding $false))
"Generado: $destino ($z elementos)"
