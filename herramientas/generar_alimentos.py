"""Uso: python generar_alimentos.py usda.db datos/fuente herramientas/fuentes/alimentos_usda_1.2.tsv
(agrega a foods.csv y portions.csv los alimentos de la lista que todavía no están)
Genera las filas nuevas de foods.csv y portions.csv a partir de seleccion.tsv y los datos del USDA."""
import csv, re, sqlite3, sys
from fractions import Fraction

dbpath, fuente = sys.argv[1], sys.argv[2]
db = sqlite3.connect(dbpath)

GROUPS = {"E": ("Eggs and dairy", "Huevos y lácteos"), "M": ("Meat and fish", "Carnes y pescados"),
          "G": ("Grains and starchy roots", "Cereales y tubérculos"), "L": ("Legumes", "Legumbres"),
          "N": ("Nuts and seeds", "Frutos secos y semillas"), "F": ("Fruit", "Frutas"), "V": ("Vegetables", "Verduras"),
          "S": ("Fats and sugars", "Grasas y azúcares"), "D": ("Prepared dishes", "Platos preparados"),
          "B": ("Beverages", "Bebidas"), "W": ("Sweets and snacks", "Dulces y pasabocas"),
          "C": ("Condiments and sauces", "Condimentos y salsas")}
PLATES = {"p": ("protein", "proteína"), "c": ("carbohydrate", "carbohidrato"), "v": ("vegetable", "verdura"),
          "f": ("fruit", "fruta"), "d": ("dairy", "lácteo"), "l": ("legume", "menestra"), "n": ("nut", "fruto seco"),
          "g": ("fat", "grasa"), "s": ("sugar", "azúcar"), "": ("", "")}
SOURCES = {"SR": "USDA FoodData Central (SR Legacy)", "FNDDS": "USDA FoodData Central (FNDDS 2021-2023)"}
COLS = [("kcal", 1008), ("protein", 1003), ("fat", 1004), ("carbs", 1005), ("fiber", 1079), ("calcium", 1087),
        ("iron", 1089), ("magnesium", 1090), ("phosphorus", 1091), ("potassium", 1092), ("sodium", 1093),
        ("zinc", 1095), ("copper", 1098), ("manganese", 1101), ("selenium", 1103), ("vitamin_a", 1106),
        ("vitamin_c", 1162), ("vitamin_d", 1114), ("vitamin_e", 1109), ("vitamin_k", 1185), ("vitamin_b1", 1165),
        ("vitamin_b2", 1166), ("vitamin_b3", 1167), ("vitamin_b5", 1170), ("vitamin_b6", 1175), ("folate", 1190),
        ("vitamin_b12", 1178)]

# medidas caseras: (patrón sobre la descripción en inglés, singular, plural)
MEASURES = [
    (r"^cup\b", "taza", "tazas"), (r"^(tbsp|tablespoon)\b", "cucharada", "cucharadas"),
    (r"^(tsp|teaspoon)\b", "cucharadita", "cucharaditas"), (r"^slices?\b", "tajada", "tajadas"),
    (r"^fillet\b", "filete", "filetes"), (r"^(small/regular |large |small )?fillet\b", "filete", "filetes"),
    (r"^piece\b", "porción", "porciones"), (r"^serving\b", "porción", "porciones"),
    (r"^medium\b", "unidad mediana", "unidades medianas"), (r"^large\b", "unidad grande", "unidades grandes"),
    (r"^small\b", "unidad pequeña", "unidades pequeñas"), (r"^fruit\b", "fruta", "frutas"),
    (r"^egg\b", "huevo", "huevos"), (r"^tortilla\b", "tortilla", "tortillas"), (r"^tamale\b", "tamal", "tamales"),
    (r"^enchilada\b", "enchilada", "enchiladas"), (r"^sandwich\b", "sándwich", "sándwiches"),
    (r"^cookie\b", "galleta", "galletas"), (r"^bagel\b", "bagel", "bagels"), (r"^croissant\b", "croissant", "croissants"),
    (r"^pancake\b", "panqueque", "panqueques"), (r"^waffle\b", "waffle", "waffles"), (r"^bar\b", "barra", "barras"),
    (r"^olive\b", "aceituna", "aceitunas"), (r"^date\b", "dátil", "dátiles"), (r"^prune\b", "ciruela pasa", "ciruelas pasas"),
    (r"^anchovy\b", "anchoa", "anchoas"), (r"^sardine\b", "sardina", "sardinas"), (r"^hot dog\b", "perro caliente", "perros calientes"),
    (r"^pita\b", "pan pita", "panes pita"), (r"^plantain\b", "plátano", "plátanos"), (r"^ear\b", "mazorca", "mazorcas"),
    (r"^chayote\b", "guatila", "guatilas"), (r"^leek\b", "puerro", "puerros"), (r"^beet\b", "remolacha", "remolachas"),
    (r"^fritter\b", "buñuelo", "buñuelos"), (r"^hallaca\b", "hallaca", "hallacas"), (r"^patty\b", "unidad", "unidades"),
    (r"^link\b", "unidad", "unidades"), (r"^pepper\b", "unidad", "unidades"), (r"^(potato|sweetpotato)\b", "unidad", "unidades"),
    (r"^drumstick\b", "pernil", "perniles"), (r"^breast\b", "pechuga", "pechugas"), (r"^chop\b", "chuleta", "chuletas"),
    (r"^container\b", "envase", "envases"), (r"^can or bottle\b", "lata o botella", "latas o botellas"),
    (r"^jigger\b", "trago", "tragos"), (r"^pomegranate\b", "granada", "granadas"), (r"^pod", "vaina", "vainas"),
    (r"^spear\b", "espárrago", "espárragos"), (r"^sheets?\b", "lámina", "láminas"), (r"^head\b", "cabeza", "cabezas"),
    (r"^leaf\b", "hoja", "hojas"), (r"^sapodilla\b", "fruta", "frutas"), (r"^pad\b", "penca", "pencas"),
    (r"^lobster\b", "langosta", "langostas"), (r"^liver\b", "hígado", "hígados"), (r"^tail\b", "cola", "colas"),
    (r"^chili\b", "chile", "chiles"), (r"^whole\b", "unidad entera", "unidades enteras"), (r"^root\b", "raíz", "raíces"),
    (r"^package\b", "paquete", "paquetes"), (r"^packet\b", "sobre", "sobres"), (r"^bag\b", "bolsa", "bolsas"),
    (r"^can\b", "lata", "latas"), (r"^oz\b", "onza (28 g)", "onzas"),
]
ADJ = {"sliced": "en rodajas", "chopped": "picado", "diced": "en cubos", "cubes": "en cubos", "shredded": "rallado",
       "pureed": "en puré", "whole": "entero", "halves": "en mitades", "crumbled": "desmenuzado", "pieces": "en trozos",
       "ground": "molido", "packed": "compacto", "pulp": "pulpa", "sections": "en gajos", "melted": "derretido",
       "cooked": "cocido", "leaves": "hojas", "arils": "granos", "pitted": "sin semilla", "boneless": "sin hueso",
       "slices": "en rodajas", "thawed": "descongelado", "balls": "en bolitas", "flaked": "en hojuelas",
       "undrained": "con líquido", "whipped": "batido"}


def num(x):
    if x == int(x): return str(int(x))
    f = Fraction(x).limit_denominator(8)
    return f"{f.numerator}/{f.denominator}" if abs(float(f) - x) < 1e-6 else f"{x:g}"


def portions(fid):
    out = []
    for amount, unit, modifier, descr, grams in db.execute(
            "SELECT amount,unit,modifier,descr,grams FROM portion WHERE id=? AND grams>0 ORDER BY seq", (fid,)):
        text = descr or (modifier if unit in ("", "undetermined") else f"{unit} {modifier}")
        text = (text or "").strip()
        if not text or "yield" in text.lower() or "not specified" in text.lower() or "refuse" in text.lower(): continue
        m = re.match(r"^([\d./]+)\s+(.*)$", text)
        if m:
            try: amount = float(Fraction(m.group(1)))
            except ValueError: continue
            text = m.group(2)
        if not amount: amount = 1
        base = re.sub(r"\s*\(.*?\)", "", text).strip().lower()
        if "nlea" in base or "fl oz" in base: continue
        es = None
        for pat, sg, pl in MEASURES:
            mm = re.match(pat, base)
            if mm:
                es = f"{num(amount)} {sg if amount <= 1 else pl}"
                rest = base[mm.end():].strip(" ,")
                adj = [ADJ[w] for w in re.findall(r"[a-z]+", rest) if w in ADJ]
                if rest and not adj and not re.fullmatch(r"(any size|regular|whole)?", rest):
                    es = None   # no sabemos traducir lo que sigue
                elif adj:
                    es += ", " + ", ".join(dict.fromkeys(adj))
                break
        if not es: continue
        en = f"{num(amount)} {text}".replace('"', "″")
        out.append((en, round(grams, 2), es))
        if len(out) == 2: break
    return out


fh = open(f"{fuente}/foods.csv", encoding="utf-8", newline="")
foods = list(csv.reader(fh)); fh.close()
header = foods[0]
ph = open(f"{fuente}/portions.csv", encoding="utf-8", newline="")
pors = list(csv.reader(ph)); ph.close()
en_names = {r[0].lower() for r in foods[1:]}
es_names = {r[header.index("name_es")].lower() for r in foods[1:]}
newf, newp, sinp = [], [], 0
for line in open(sys.argv[3], encoding="utf-8"):
    if line.startswith("fdc_id"): continue
    fid, src, descr, en, es, g, p, reg = line.rstrip("\n").split("\t")
    if en.lower() in en_names or es.lower() in es_names: continue
    en_names.add(en.lower()); es_names.add(es.lower())
    vals = dict(db.execute("SELECT nut, amt FROM fn WHERE id=?", (fid,)).fetchall())
    row = {"name": en, "group": GROUPS[g][0], "plate": PLATES[p][0], "source": SOURCES[src], "source_id": fid,
           "name_es": es, "group_es": GROUPS[g][1], "plate_es": PLATES[p][1]}
    for c, n in COLS:
        row[c] = f"{round(vals[n], 3):g}" if n in vals else ""
    assert row["kcal"] != "", en
    newf.append([row[h] for h in header])
    ps = portions(fid)
    if not ps: sinp += 1
    for pen, grams, pes in ps:
        newp.append([en, pen, f"{grams:g}", es, pes])
with open(f"{fuente}/foods.csv", "w", encoding="utf-8", newline="") as f:
    csv.writer(f, lineterminator="\n").writerows(foods + newf)
with open(f"{fuente}/portions.csv", "w", encoding="utf-8", newline="") as f:
    csv.writer(f, lineterminator="\n").writerows(pors + newp)
print("alimentos nuevos", len(newf), "porciones nuevas", len(newp), "sin porción", sinp)
