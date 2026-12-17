# Uso: python indexar_usda.py <carpeta con los CSV del USDA descomprimidos>  (crea usda.db)
import csv, sqlite3, sys, os
base = sys.argv[1]
db = sqlite3.connect(os.path.join(base, "usda.db"))
db.executescript("DROP TABLE IF EXISTS food; DROP TABLE IF EXISTS fn; DROP TABLE IF EXISTS portion;"
 "CREATE TABLE food(id INTEGER PRIMARY KEY, src TEXT, descr TEXT, cat TEXT);"
 "CREATE TABLE fn(id INTEGER, nut INTEGER, amt REAL); CREATE TABLE portion(id INTEGER, seq INTEGER, amount REAL, unit TEXT, modifier TEXT, descr TEXT, grams REAL);")
NUT = {1008,1003,1004,1005,1079,1087,1089,1090,1091,1092,1093,1095,1098,1101,1103,1106,1162,1114,1109,1185,1165,1166,1167,1170,1175,1190,1178}
for d, src in [("FoodData_Central_sr_legacy_food_csv_2018-04", "SR"), ("FoodData_Central_survey_food_csv_2024-10-31", "FNDDS")]:
    p = os.path.join(base, d, d)
    units = {}
    if os.path.exists(os.path.join(p, "measure_unit.csv")):
        units = {r["id"]: r["name"] for r in csv.DictReader(open(os.path.join(p, "measure_unit.csv"), encoding="utf-8"))}
    cats = {}
    if os.path.exists(os.path.join(p, "food_category.csv")):
        cats = {r["id"]: r["description"] for r in csv.DictReader(open(os.path.join(p, "food_category.csv"), encoding="utf-8"))}
    for r in csv.DictReader(open(os.path.join(p, "food.csv"), encoding="utf-8")):
        db.execute("INSERT OR REPLACE INTO food VALUES(?,?,?,?)", (int(r["fdc_id"]), src, r["description"], cats.get(r["food_category_id"], r["food_category_id"])))
    rows = []
    nbr = {}
    for r in csv.DictReader(open(os.path.join(p, "nutrient.csv"), encoding="utf-8")):
        if r.get("nutrient_nbr"): nbr.setdefault(r["nutrient_nbr"].split(".")[0], int(r["id"]))
    for r in csv.DictReader(open(os.path.join(p, "food_nutrient.csv"), encoding="utf-8")):
        n = int(r["nutrient_id"])
        if src == "FNDDS": n = nbr.get(r["nutrient_id"], -1)
        if n in NUT and r["amount"] != "": rows.append((int(r["fdc_id"]), n, float(r["amount"])))
    db.executemany("INSERT INTO fn VALUES(?,?,?)", rows)
    rows = []
    for r in csv.DictReader(open(os.path.join(p, "food_portion.csv"), encoding="utf-8")):
        rows.append((int(r["fdc_id"]), int(r["seq_num"] or 0), float(r["amount"] or 0), units.get(r["measure_unit_id"], ""), r["modifier"], r["portion_description"], float(r["gram_weight"] or 0)))
    db.executemany("INSERT INTO portion VALUES(?,?,?,?,?,?,?)", rows)
db.execute("CREATE INDEX i1 ON fn(id)"); db.execute("CREATE INDEX i2 ON portion(id)")
db.commit()
print(db.execute("SELECT src,count(*) FROM food GROUP BY src").fetchall())
print(db.execute("SELECT nut,count(DISTINCT id) FROM fn JOIN food USING(id) WHERE src='FNDDS' GROUP BY nut").fetchall())
