# generar_particulas.ps1 — genera datos/fuente/particles.csv (partículas elementales y hadrones
# comunes), una de las tablas de fábrica con que el Makefile arma datos/amazingcalc.db.
#
# Fuente: Review of Particle Physics, Particle Data Group, edición 2024
#   S. Navas et al. (Particle Data Group), Phys. Rev. D 110, 030001 (2024); https://pdg.lbl.gov
# Se usan los valores centrales de las tablas resumen (Summary Tables). Las masas de los quarks
# ligeros son MS-bar a 2 GeV; las de c y b, m(m) en MS-bar; la del top, de medidas directas.
# Para las partículas que se dan por su anchura total Γ (W, Z, H, η, resonancias) la vida
# media se calcula como τ = ħ/Γ con ħ = 6.582119569e-22 MeV·s.
# Momento magnético: leptones en unidades de su propio magnetón eħ/2m (para el electrón es μB),
# bariones en magnetones nucleares μN. Dipolo eléctrico: límites superiores, en e·cm.
#
# Campos de cada línea: simbolo|signo|nombre|nombre_en|tipo|generacion|masa_MeV|carga|espin|
#   vida (segundos, "estable", "G=<anchura en MeV>" o vacío)|momento_mag|unidad_mag|dipolo_ecm|
#   antiparticula|quarks|nota|nota_en
#
# Uso:  .\herramientas\generar_particulas.ps1

$hbar = 6.582119569e-22   # MeV·s

$datos = @'
e|e⁻|electrón|electron|leptón|1|0.51099895|-1|1/2|estable|-1.00115965218|eħ/2m|< 4.1e-30|e⁺|||
mu|μ⁻|muon|muon|leptón|2|105.6583755|-1|1/2|2.1969811e-6|-1.00116592059|eħ/2m|< 1.8e-19|μ⁺|||
tau|τ⁻|tau|tau|leptón|3|1776.93|-1|1/2|2.903e-13||||τ⁺|||
nue|νe|neutrino electrónico|electron neutrino|leptón|1||0|1/2|estable||||ν̄e||masa < 0.8 eV (límite directo, desintegración del tritio)|mass < 0.8 eV (direct limit, tritium decay)
numu|νμ|neutrino muónico|muon neutrino|leptón|2||0|1/2|estable||||ν̄μ||masa muy pequeña (oscilaciones de neutrinos)|very small mass (neutrino oscillations)
nutau|ντ|neutrino tauónico|tau neutrino|leptón|3||0|1/2|estable||||ν̄τ||masa muy pequeña (oscilaciones de neutrinos)|very small mass (neutrino oscillations)
u|u|quark arriba (up)|up quark|quark|1|2.16|+2/3|1/2|||||ū||masa MS-bar a 2 GeV; confinado en hadrones|MS-bar mass at 2 GeV; confined in hadrons
d|d|quark abajo (down)|down quark|quark|1|4.70|-1/3|1/2|||||d̄||masa MS-bar a 2 GeV; confinado en hadrones|MS-bar mass at 2 GeV; confined in hadrons
s|s|quark extraño (strange)|strange quark|quark|2|93.5|-1/3|1/2|||||s̄||masa MS-bar a 2 GeV; confinado en hadrones|MS-bar mass at 2 GeV; confined in hadrons
c|c|quark encanto (charm)|charm quark|quark|2|1273.0|+2/3|1/2|||||c̄||masa MS-bar m(m); confinado en hadrones|MS-bar mass m(m); confined in hadrons
b|b|quark fondo (bottom)|bottom quark|quark|3|4183|-1/3|1/2|||||b̄||masa MS-bar m(m); confinado en hadrones|MS-bar mass m(m); confined in hadrons
t|t|quark cima (top)|top quark|quark|3|172570|+2/3|1/2|||||t̄||masa de medidas directas; se desintegra antes de formar hadrones|mass from direct measurements; decays before forming hadrons
gamma|γ|fotón|photon|bosón de gauge||0|0|1|estable||||γ||interacción electromagnética; masa < 1e-18 eV|electromagnetic interaction; mass < 1e-18 eV
g|g|gluón|gluon|bosón de gauge||0|0|1|||||g||interacción fuerte; confinado|strong interaction; confined
W|W⁺|bosón W|W boson|bosón de gauge||80369.2|+1|1|G=2085||||W⁻||interacción débil; Γ = 2.085 GeV|weak interaction; Γ = 2.085 GeV
Z|Z⁰|bosón Z|Z boson|bosón de gauge||91188.0|0|1|G=2495.5||||Z⁰||interacción débil; Γ = 2.4955 GeV|weak interaction; Γ = 2.4955 GeV
H|H⁰|bosón de Higgs|Higgs boson|bosón escalar||125200|0|0|G=3.7||||H⁰||Γ = 3.7 MeV|Γ = 3.7 MeV
p|p|protón|proton|barión||938.27208816|+1|1/2|estable|2.7928473446|μN|< 2.1e-25|p̄|uud||
n|n|neutrón|neutron|barión||939.5654205|0|1/2|878.4|-1.9130427|μN|< 1.8e-26|n̄|udd|vida media del neutrón libre|lifetime of the free neutron
Lambda|Λ⁰|lambda|lambda|barión||1115.683|0|1/2|2.617e-10|-0.613|μN|< 1.5e-16|Λ̄⁰|uds||
Sigma+|Σ⁺|sigma más|sigma plus|barión||1189.37|+1|1/2|8.018e-11|2.458|μN||Σ̄⁻|uus||
Sigma0|Σ⁰|sigma cero|sigma zero|barión||1192.642|0|1/2|7.4e-20||||Σ̄⁰|uds|se desintegra en Λ γ|decays to Λ γ
Sigma-|Σ⁻|sigma menos|sigma minus|barión||1197.449|-1|1/2|1.479e-10|-1.160|μN||Σ̄⁺|dds||
Xi0|Ξ⁰|xi cero|xi zero|barión||1314.86|0|1/2|2.90e-10|-1.250|μN||Ξ̄⁰|uss||
Xi-|Ξ⁻|xi menos|xi minus|barión||1321.71|-1|1/2|1.639e-10|-0.6507|μN||Ξ̄⁺|dss||
Omega-|Ω⁻|omega menos|omega minus|barión||1672.45|-1|3/2|8.21e-11|-2.02|μN||Ω̄⁺|sss||
Delta++|Δ⁺⁺|delta doble más|delta plus plus|barión||1232|+2|3/2|G=117||||Δ̄⁻⁻|uuu|resonancia Δ(1232): masa y anchura de Breit-Wigner aproximadas|Δ(1232) resonance: approximate Breit-Wigner mass and width
Delta+|Δ⁺|delta más|delta plus|barión||1232|+1|3/2|G=117||||Δ̄⁻|uud|resonancia Δ(1232): masa y anchura de Breit-Wigner aproximadas|Δ(1232) resonance: approximate Breit-Wigner mass and width
Delta0|Δ⁰|delta cero|delta zero|barión||1232|0|3/2|G=117||||Δ̄⁰|udd|resonancia Δ(1232): masa y anchura de Breit-Wigner aproximadas|Δ(1232) resonance: approximate Breit-Wigner mass and width
Delta-|Δ⁻|delta menos|delta minus|barión||1232|-1|3/2|G=117||||Δ̄⁺|ddd|resonancia Δ(1232): masa y anchura de Breit-Wigner aproximadas|Δ(1232) resonance: approximate Breit-Wigner mass and width
Lambdac+|Λc⁺|lambda c|lambda c|barión||2286.46|+1|1/2|2.026e-13||||Λ̄c⁻|udc|barión con encanto|charmed baryon
pi+|π⁺|pion cargado|charged pion|mesón||139.57039|+1|0|2.6033e-8||||π⁻|ud̄||
pi0|π⁰|pion neutro|neutral pion|mesón||134.9768|0|0|8.43e-17||||π⁰|(uū − dd̄)/√2||
K+|K⁺|kaon cargado|charged kaon|mesón||493.677|+1|0|1.2380e-8||||K⁻|us̄||
K0|K⁰|kaon neutro|neutral kaon|mesón||497.611|0|0|||||K̄⁰|ds̄|se observa como KS y KL|observed as KS and KL
KS|K⁰S|kaon S (corto)|K-short|mesón||497.611|0|0|8.954e-11||||K⁰S||mezcla de K⁰ y anti-K⁰|mixture of K⁰ and anti-K⁰
KL|K⁰L|kaon L (largo)|K-long|mesón||497.611|0|0|5.116e-8||||K⁰L||mezcla de K⁰ y anti-K⁰|mixture of K⁰ and anti-K⁰
eta|η|eta|eta|mesón||547.862|0|0|G=1.31e-3||||η||Γ = 1.31 keV|Γ = 1.31 keV
rho0|ρ⁰|rho cero|rho zero|mesón||775.26|0|1|G=147.4||||ρ⁰|(uū − dd̄)/√2|resonancia ρ(770); Γ = 147.4 MeV|ρ(770) resonance; Γ = 147.4 MeV
omega|ω|omega|omega|mesón||782.66|0|1|G=8.68||||ω|(uū + dd̄)/√2|ω(782); Γ = 8.68 MeV|ω(782); Γ = 8.68 MeV
etap|η′|eta prima|eta prime|mesón||957.78|0|0|G=0.188||||η′||η′(958); Γ = 0.188 MeV|η′(958); Γ = 0.188 MeV
phi|φ|fi|phi|mesón||1019.461|0|1|G=4.249||||φ|ss̄|φ(1020); Γ = 4.249 MeV|φ(1020); Γ = 4.249 MeV
Kstar+|K*⁺|kaon K* cargado|charged K*|mesón||891.67|+1|1|G=51.4||||K*⁻|us̄|K*(892); Γ = 51.4 MeV|K*(892); Γ = 51.4 MeV
D+|D⁺|mesón D cargado|charged D meson|mesón||1869.66|+1|0|1.033e-12||||D⁻|cd̄|mesón con encanto|charmed meson
D0|D⁰|mesón D neutro|neutral D meson|mesón||1864.84|0|0|4.103e-13||||D̄⁰|cū|mesón con encanto|charmed meson
Ds+|Ds⁺|mesón Ds|Ds meson|mesón||1968.35|+1|0|5.012e-13||||Ds⁻|cs̄|mesón con encanto y extrañeza|charmed strange meson
Jpsi|J/ψ|J/psi|J/psi|mesón||3096.900|0|1|G=0.0926||||J/ψ|cc̄|charmonio J/ψ(1S); Γ = 92.6 keV|charmonium J/ψ(1S); Γ = 92.6 keV
B+|B⁺|mesón B cargado|charged B meson|mesón||5279.41|+1|0|1.638e-12||||B⁻|ub̄|mesón con fondo|bottom meson
B0|B⁰|mesón B neutro|neutral B meson|mesón||5279.72|0|0|1.517e-12||||B̄⁰|db̄|mesón con fondo|bottom meson
Bs0|Bs⁰|mesón Bs|Bs meson|mesón||5366.93|0|0|1.520e-12||||B̄s⁰|sb̄|mesón con fondo y extrañeza|bottom strange meson
Upsilon|Υ|ípsilon|upsilon|mesón||9460.40|0|1|G=0.05402||||Υ|bb̄|bottomonio Υ(1S); Γ = 54.02 keV|bottomonium Υ(1S); Γ = 54.02 keV
'@ -split "`n" | Where-Object { $_.Trim() }

$tipos = @{ 'leptón' = 'lepton'; 'quark' = 'quark'; 'bosón de gauge' = 'gauge boson'; 'bosón escalar' = 'scalar boson'
            'barión' = 'baryon'; 'mesón' = 'meson' }
$inv = [Globalization.CultureInfo]::InvariantCulture
function Campo([string]$s) { if ($s -match '[,"]') { '"' + $s.Replace('"', '""') + '"' } else { $s } }

# nombres de columna en inglés; las que terminan en _es tienen el texto en español
$filas = @('symbol,notation,name,name_es,type,type_es,generation,mass_MeV,charge,spin,lifetime_s,' +
           'magnetic_moment,moment_unit,edm_e_cm,antiparticle,quarks,note,note_es,lifetime_s_es')
foreach ($linea in $datos) {
    $f = $linea.TrimEnd("`r").Split('|')
    if ($f.Count -ne 17) { throw "Línea con $($f.Count) campos (se esperaban 17): $linea" }
    $sim, $signo, $nom, $nom_en, $tipo, $gen, $masa, $carga, $espin, $vida, $mu, $umu, $edm, $anti, $quarks, $nota, $nota_en = $f
    if (-not $tipos.ContainsKey($tipo)) { throw "Tipo desconocido: $tipo" }
    if ($vida -like 'G=*') {   # vida media a partir de la anchura: τ = ħ/Γ
        $gamma = [double]::Parse($vida.Substring(2), $inv)
        $vida = ($hbar / $gamma).ToString('0.###e+0', $inv) -replace 'e\+', 'e'
    }
    $campos = @($sim, $signo, $nom_en, $nom, $tipos[$tipo], $tipo, $gen, $masa, $carga, $espin, $(if ($vida -eq 'estable') { 'stable' } else { $vida }),
                $mu, $umu, $edm, $anti, $quarks, $nota_en, $nota, $vida) | ForEach-Object { Campo $_ }
    $filas += $campos -join ','
}
$destino = Join-Path $PSScriptRoot '..\datos\fuente\particles.csv'
[IO.File]::WriteAllText((Resolve-Path (Split-Path $destino)).Path + '\particles.csv', ($filas -join "`n") + "`n", (New-Object Text.UTF8Encoding $false))
"Generado: $destino ($($filas.Count - 1) partículas)"
