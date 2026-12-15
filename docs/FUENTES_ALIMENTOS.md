# Fuentes de los alimentos

Todos los valores de `datos/alimentos.csv` (calorías, proteína, grasa, carbohidratos, fibra,
minerales y vitaminas) salen de **USDA FoodData Central, conjunto SR Legacy** (*National Nutrient
Database for Standard Reference*, versión final, abril de 2018), del Departamento de Agricultura
de los Estados Unidos. Es de dominio público (CC0). Se consultó el 12 de diciembre de 2026 por la
API oficial, por número de registro.

- Cada alimento corresponde a **un solo registro** y sus datos no se mezclan con otras fuentes.
- El enlace de cada fila abre la ficha oficial. Necesita un navegador con JavaScript.
- Los valores son por 100 g de parte comestible y son promedios: cambian con la variedad, el suelo,
  la marca y la preparación. La API los da con tres cifras, así que pueden diferir de la ficha en el
  redondeo.
- SR Legacy no trae la biotina (B7) ni el yodo, así que no están en la tabla.
- Lo que el registro no trae se deja vacío; no se estima. Se indica en la última columna.
- Los valores diarios son los de las etiquetas de la FDA:
  [21 CFR 101.9(c)](https://www.ecfr.gov/current/title-21/section-101.9).

| Alimento | Registro del USDA (SR Legacy) | NDB | FDC | Sin dato |
|---|---|---|---|---|
| Huevo entero crudo | Egg, whole, raw, fresh | 01123 | [171287](https://fdc.nal.usda.gov/food-details/171287/nutrients) |  |
| Huevo cocido (duro) | Egg, whole, cooked, hard-boiled | 01129 | [173424](https://fdc.nal.usda.gov/food-details/173424/nutrients) |  |
| Huevo frito | Egg, whole, cooked, fried | 01128 | [173423](https://fdc.nal.usda.gov/food-details/173423/nutrients) |  |
| Huevo revuelto | Egg, whole, cooked, scrambled | 01132 | [172187](https://fdc.nal.usda.gov/food-details/172187/nutrients) |  |
| Clara de huevo | Egg, white, raw, fresh | 01124 | [172183](https://fdc.nal.usda.gov/food-details/172183/nutrients) |  |
| Leche entera | Milk, whole, 3.25% milkfat, with added vitamin D | 01077 | [171265](https://fdc.nal.usda.gov/food-details/171265/nutrients) |  |
| Leche descremada | Milk, nonfat, fluid, with added vitamin A and vitamin D (fat free or skim) | 01085 | [171269](https://fdc.nal.usda.gov/food-details/171269/nutrients) |  |
| Yogur natural entero | Yogurt, plain, whole milk | 01116 | [171284](https://fdc.nal.usda.gov/food-details/171284/nutrients) |  |
| Yogur griego natural descremado | Yogurt, Greek, plain, nonfat (Includes foods for USDA's Food Distribution Program) | 01256 | [170894](https://fdc.nal.usda.gov/food-details/170894/nutrients) |  |
| Queso cheddar | Cheese, cheddar (Includes foods for USDA's Food Distribution Program) | 01009 | [173414](https://fdc.nal.usda.gov/food-details/173414/nutrients) |  |
| Queso mozzarella | Cheese, mozzarella, whole milk | 01026 | [170845](https://fdc.nal.usda.gov/food-details/170845/nutrients) |  |
| Queso fresco | Cheese, fresh, queso fresco | 01228 | [172223](https://fdc.nal.usda.gov/food-details/172223/nutrients) |  |
| Queso blanco | Cheese, white, queso blanco | 01229 | [172224](https://fdc.nal.usda.gov/food-details/172224/nutrients) | C, folato |
| Queso parmesano | Cheese, parmesan, hard | 01033 | [170848](https://fdc.nal.usda.gov/food-details/170848/nutrients) |  |
| Queso cottage | Cheese, cottage, creamed, large or small curd | 01012 | [172179](https://fdc.nal.usda.gov/food-details/172179/nutrients) |  |
| Mantequilla | Butter, salted | 01001 | [173410](https://fdc.nal.usda.gov/food-details/173410/nutrients) |  |
| Pechuga de pollo asada (sin piel) | Chicken, broilers or fryers, breast, meat only, cooked, roasted | 05064 | [171477](https://fdc.nal.usda.gov/food-details/171477/nutrients) |  |
| Muslo de pollo asado (sin piel) | Chicken, broilers or fryers, thigh, meat only, cooked, roasted | 05098 | [172388](https://fdc.nal.usda.gov/food-details/172388/nutrients) |  |
| Carne de res molida 85% magra (cocida) | Beef, ground, 85% lean meat / 15% fat, patty, cooked, broiled | 23568 | [174032](https://fdc.nal.usda.gov/food-details/174032/nutrients) |  |
| Lomo de cerdo asado (magro) | Pork, fresh, loin, tenderloin, separable lean only, cooked, roasted | 10061 | [168250](https://fdc.nal.usda.gov/food-details/168250/nutrients) |  |
| Atún en agua (escurrido) | Fish, tuna, light, canned in water, without salt, drained solids | 15184 | [171986](https://fdc.nal.usda.gov/food-details/171986/nutrients) | A, D, E, K |
| Salmón cocido | Fish, salmon, Atlantic, farmed, cooked, dry heat | 15237 | [175168](https://fdc.nal.usda.gov/food-details/175168/nutrients) |  |
| Tilapia cocida | Fish, tilapia, cooked, dry heat | 15262 | [175177](https://fdc.nal.usda.gov/food-details/175177/nutrients) |  |
| Camarones cocidos | Crustaceans, shrimp, cooked | 15271 | [175180](https://fdc.nal.usda.gov/food-details/175180/nutrients) | selenio, A, C, D, E, K, B1, B2, B3, B5, B6, folato, B12 |
| Arroz blanco cocido | Rice, white, long-grain, regular, enriched, cooked | 20045 | [168878](https://fdc.nal.usda.gov/food-details/168878/nutrients) |  |
| Arroz integral cocido | Rice, brown, long-grain, cooked (Includes foods for USDA's Food Distribution Program) | 20037 | [169704](https://fdc.nal.usda.gov/food-details/169704/nutrients) |  |
| Avena en hojuelas | Cereals, oats, regular and quick, not fortified, dry | 08120 | [173904](https://fdc.nal.usda.gov/food-details/173904/nutrients) |  |
| Pasta cocida | Pasta, cooked, enriched, without added salt | 20121 | [169737](https://fdc.nal.usda.gov/food-details/169737/nutrients) |  |
| Pan blanco | Bread, white, commercially prepared (includes soft bread crumbs) | 18069 | [174924](https://fdc.nal.usda.gov/food-details/174924/nutrients) |  |
| Pan integral | Bread, whole-wheat, commercially prepared | 18075 | [172688](https://fdc.nal.usda.gov/food-details/172688/nutrients) |  |
| Tortilla de maíz | Tortillas, ready-to-bake or -fry, corn | 18363 | [175036](https://fdc.nal.usda.gov/food-details/175036/nutrients) |  |
| Quinua cocida | Quinoa, cooked | 20137 | [168917](https://fdc.nal.usda.gov/food-details/168917/nutrients) | B5 |
| Maíz dulce cocido | Corn, sweet, yellow, cooked, boiled, drained, without salt | 11168 | [169999](https://fdc.nal.usda.gov/food-details/169999/nutrients) |  |
| Papa cocida (sin piel) | Potatoes, boiled, cooked in skin, flesh, without salt | 11365 | [170438](https://fdc.nal.usda.gov/food-details/170438/nutrients) |  |
| Papas fritas | Fast foods, potato, french fried in vegetable oil | 21138 | [170698](https://fdc.nal.usda.gov/food-details/170698/nutrients) |  |
| Batata (camote) horneada | Sweet potato, cooked, baked in skin, flesh, without salt | 11508 | [168483](https://fdc.nal.usda.gov/food-details/168483/nutrients) |  |
| Yuca cruda | Cassava, raw | 11134 | [169985](https://fdc.nal.usda.gov/food-details/169985/nutrients) |  |
| Plátano cocido | Plantains, green, boiled | 09543 | [168216](https://fdc.nal.usda.gov/food-details/168216/nutrients) | A, D, E, folato, B12 |
| Lentejas cocidas | Lentils, mature seeds, cooked, boiled, without salt | 16070 | [172421](https://fdc.nal.usda.gov/food-details/172421/nutrients) |  |
| Frijoles negros cocidos | Beans, black, mature seeds, cooked, boiled, without salt | 16015 | [173735](https://fdc.nal.usda.gov/food-details/173735/nutrients) |  |
| Frijoles rojos cocidos | Beans, kidney, all types, mature seeds, cooked, boiled, without salt | 16028 | [173740](https://fdc.nal.usda.gov/food-details/173740/nutrients) |  |
| Garbanzos cocidos | Chickpeas (garbanzo beans, bengal gram), mature seeds, cooked, boiled, without salt | 16057 | [173757](https://fdc.nal.usda.gov/food-details/173757/nutrients) |  |
| Arvejas (guisantes) cocidas | Peas, green, frozen, cooked, boiled, drained, without salt | 11313 | [170017](https://fdc.nal.usda.gov/food-details/170017/nutrients) |  |
| Tofu firme | Tofu, raw, firm, prepared with calcium sulfate | 16426 | [172475](https://fdc.nal.usda.gov/food-details/172475/nutrients) | A, E, K |
| Maní tostado (sin sal) | Peanuts, all types, dry-roasted, without salt | 16390 | [173806](https://fdc.nal.usda.gov/food-details/173806/nutrients) |  |
| Mantequilla de maní | Peanut butter, smooth style, with salt (Includes foods for USDA's Food Distribution Program) | 16098 | [174266](https://fdc.nal.usda.gov/food-details/174266/nutrients) |  |
| Almendras | Nuts, almonds | 12061 | [170567](https://fdc.nal.usda.gov/food-details/170567/nutrients) |  |
| Nueces | Nuts, walnuts, english | 12155 | [170187](https://fdc.nal.usda.gov/food-details/170187/nutrients) |  |
| Marañón (anacardo) | Nuts, cashew nuts, raw | 12087 | [170162](https://fdc.nal.usda.gov/food-details/170162/nutrients) |  |
| Pistachos | Nuts, pistachio nuts, raw | 12151 | [170184](https://fdc.nal.usda.gov/food-details/170184/nutrients) | K |
| Semillas de chía | Seeds, chia seeds, dried | 12006 | [170554](https://fdc.nal.usda.gov/food-details/170554/nutrients) | A, D, K, B5, B6, folato |
| Banano | Bananas, raw | 09040 | [173944](https://fdc.nal.usda.gov/food-details/173944/nutrients) |  |
| Manzana (con piel) | Apples, raw, with skin (Includes foods for USDA's Food Distribution Program) | 09003 | [171688](https://fdc.nal.usda.gov/food-details/171688/nutrients) |  |
| Naranja | Oranges, raw, all commercial varieties | 09200 | [169097](https://fdc.nal.usda.gov/food-details/169097/nutrients) |  |
| Aguacate | Avocados, raw, all commercial varieties | 09037 | [171705](https://fdc.nal.usda.gov/food-details/171705/nutrients) |  |
| Fresas | Strawberries, raw | 09316 | [167762](https://fdc.nal.usda.gov/food-details/167762/nutrients) |  |
| Mango | Mangos, raw | 09176 | [169910](https://fdc.nal.usda.gov/food-details/169910/nutrients) |  |
| Papaya | Papayas, raw | 09226 | [169926](https://fdc.nal.usda.gov/food-details/169926/nutrients) |  |
| Piña | Pineapple, raw, all varieties | 09266 | [169124](https://fdc.nal.usda.gov/food-details/169124/nutrients) |  |
| Uvas | Grapes, red or green (European type, such as Thompson seedless), raw | 09132 | [174683](https://fdc.nal.usda.gov/food-details/174683/nutrients) |  |
| Sandía | Watermelon, raw | 09326 | [167765](https://fdc.nal.usda.gov/food-details/167765/nutrients) |  |
| Brócoli | Broccoli, raw | 11090 | [170379](https://fdc.nal.usda.gov/food-details/170379/nutrients) |  |
| Zanahoria | Carrots, raw | 11124 | [170393](https://fdc.nal.usda.gov/food-details/170393/nutrients) |  |
| Tomate | Tomatoes, red, ripe, raw, year round average | 11529 | [170457](https://fdc.nal.usda.gov/food-details/170457/nutrients) |  |
| Lechuga romana | Lettuce, cos or romaine, raw | 11251 | [169247](https://fdc.nal.usda.gov/food-details/169247/nutrients) |  |
| Espinaca | Spinach, raw | 11457 | [168462](https://fdc.nal.usda.gov/food-details/168462/nutrients) |  |
| Cebolla | Onions, raw | 11282 | [170000](https://fdc.nal.usda.gov/food-details/170000/nutrients) |  |
| Pepino (con piel) | Cucumber, with peel, raw | 11205 | [168409](https://fdc.nal.usda.gov/food-details/168409/nutrients) |  |
| Aceite de oliva | Oil, olive, salad or cooking | 04053 | [171413](https://fdc.nal.usda.gov/food-details/171413/nutrients) |  |
| Aceite vegetal | Oil, soybean, salad or cooking | 04044 | [171411](https://fdc.nal.usda.gov/food-details/171411/nutrients) |  |
| Azúcar blanca | Sugars, granulated | 19335 | [169655](https://fdc.nal.usda.gov/food-details/169655/nutrients) |  |
| Miel | Honey | 19296 | [169640](https://fdc.nal.usda.gov/food-details/169640/nutrients) |  |
| Chocolate oscuro 70-85% | Chocolate, dark, 70-85% cacao solids | 19904 | [170273](https://fdc.nal.usda.gov/food-details/170273/nutrients) | C, D, folato |

## Valores corregidos en la versión 1.0

Al unir cada alimento a un solo registro cambiaron las calorías y macronutrientes de ocho filas que
antes venían de otro registro parecido: cheddar, mozzarella, parmesano, muslo de pollo (de 209 a
179 kcal), pan blanco, plátano cocido (de 116 a 121 kcal; el registro es de plátano verde hervido),
tofu firme y mantequilla de maní (de 588 a 598 kcal). También dos medidas caseras: 1 taza de plátano
cocido (de 154 a 137 g) y 1 muslo de pollo (de 52 a 116 g).
