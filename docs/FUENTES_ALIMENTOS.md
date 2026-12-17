# Fuentes de los alimentos

Todos los valores de la tabla `foods` (`alimentos`; en el código fuente, `datos/fuente/foods.csv`)
y las medidas caseras de `portions` salen de **USDA FoodData Central**, del Departamento de
Agricultura de los Estados Unidos, que es de dominio público (CC0). Se usan dos de sus bases:

- **SR Legacy** (*National Nutrient Database for Standard Reference*, versión final, abril de
  2018): alimentos básicos. Los 73 alimentos de la 1.0 y la 1.1 se consultaron el 12 de
  diciembre de 2026 por la API oficial; los de la 1.2, en el archivo CSV completo de abril de 2018.
- **FNDDS 2021-2023** (*Food and Nutrient Database for Dietary Studies*, publicada el 31 de
  octubre de 2024): platos preparados y bebidas (arepa dominicana, pupusas, enchiladas, horchata,
  yuca frita...). No trae manganeso ni vitamina B5: esas celdas quedan vacías.

La columna `source` de cada fila dice de qué base viene y `source_id` su número de registro (FDC).

**Otras fuentes revisadas.** La *Tabla de Composición de Alimentos Colombianos* del ICBF no publica
una licencia abierta, así que no se usó. Por eso faltan alimentos colombianos que el USDA no tiene,
como la panela, el ajiaco, el pandebono, la arracacha, el chontaduro, el borojó o la curuba. La
"mora" es la zarzamora del USDA, no la mora de Castilla.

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

## Alimentos agregados en la versión 1.2

450 alimentos, elegidos en este orden de prioridad: alimentos de **Colombia**, luego de
**Latinoamérica** y luego alimentos conocidos del **resto del mundo**. La lista y el programa que
la genera están en `herramientas/fuentes/alimentos_usda_1.2.tsv` y `herramientas/generar_alimentos.py`.

### Colombia (197)

| Alimento | Registro del USDA | Base | FDC | Sin dato |
|---|---|---|---|---|
| Arepa de maíz | Restaurant, Latino, arepa (unleavened cornmeal bread) | SR Legacy | [168070](https://fdc.nal.usda.gov/food-details/168070/nutrients) | C, D, folato |
| Harina de maíz blanco precocida | Corn flour, masa, enriched, white | SR Legacy | [169694](https://fdc.nal.usda.gov/food-details/169694/nutrients) |  |
| Mazorca (maíz tierno) cruda | Corn, sweet, yellow, raw | SR Legacy | [169998](https://fdc.nal.usda.gov/food-details/169998/nutrients) |  |
| Maíz pelado (mote) en lata | Hominy, canned, white | SR Legacy | [169701](https://fdc.nal.usda.gov/food-details/169701/nutrients) |  |
| Patacón (plátano verde frito) | Plantains, green, fried | SR Legacy | [168199](https://fdc.nal.usda.gov/food-details/168199/nutrients) | selenio, D, E, K, folato, B12 |
| Plátano verde crudo | Plantains, green, raw | SR Legacy | [168215](https://fdc.nal.usda.gov/food-details/168215/nutrients) | selenio, A, D, E, K, folato, B12 |
| Plátano maduro crudo | Plantains, yellow, raw | SR Legacy | [169130](https://fdc.nal.usda.gov/food-details/169130/nutrients) |  |
| Plátano maduro asado | Plantains, yellow, baked | SR Legacy | [169131](https://fdc.nal.usda.gov/food-details/169131/nutrients) |  |
| Tajadas de plátano maduro fritas | Plantain, cooked with oil | FNDDS | [2709559](https://fdc.nal.usda.gov/food-details/2709559/nutrients) | manganeso, B5 |
| Mariquitas (chips de plátano) | Snacks, plantain chips, salted | SR Legacy | [173142](https://fdc.nal.usda.gov/food-details/173142/nutrients) |  |
| Yuca cocida | Cassava, cooked | FNDDS | [2709564](https://fdc.nal.usda.gov/food-details/2709564/nutrients) | manganeso, B5 |
| Yuca frita | Yuca fries | FNDDS | [2709565](https://fdc.nal.usda.gov/food-details/2709565/nutrients) | manganeso, B5 |
| Casabe (pan de yuca) | Casabe, cassava bread | FNDDS | [2709566](https://fdc.nal.usda.gov/food-details/2709566/nutrients) | manganeso, B5 |
| Chips de yuca | Snacks, yucca (cassava) chips, salted | SR Legacy | [173152](https://fdc.nal.usda.gov/food-details/173152/nutrients) | A, C, D, folato, B12 |
| Papa con cáscara cruda | Potatoes, flesh and skin, raw | SR Legacy | [170026](https://fdc.nal.usda.gov/food-details/170026/nutrients) |  |
| Papa asada con cáscara | Potatoes, baked, flesh and skin, without salt | SR Legacy | [170093](https://fdc.nal.usda.gov/food-details/170093/nutrients) |  |
| Batata cruda | Sweet potato, raw, unprepared (Includes foods for USDA's Food Distribution Program) | SR Legacy | [168482](https://fdc.nal.usda.gov/food-details/168482/nutrients) |  |
| Ñame cocido | Yam, cooked, boiled, drained, or baked, without salt | SR Legacy | [170072](https://fdc.nal.usda.gov/food-details/170072/nutrients) |  |
| Ñame crudo | Yam, raw | SR Legacy | [170071](https://fdc.nal.usda.gov/food-details/170071/nutrients) |  |
| Malanga (yautía) cruda | Yautia (tannier), raw | SR Legacy | [169401](https://fdc.nal.usda.gov/food-details/169401/nutrients) | E, K |
| Taro (papa china) cocido | Taro, cooked, without salt | SR Legacy | [168486](https://fdc.nal.usda.gov/food-details/168486/nutrients) |  |
| Ahuyama cruda | Pumpkin, raw | SR Legacy | [168448](https://fdc.nal.usda.gov/food-details/168448/nutrients) |  |
| Ahuyama (calabaza butternut) cruda | Squash, winter, butternut, raw | SR Legacy | [169295](https://fdc.nal.usda.gov/food-details/169295/nutrients) |  |
| Guatila (cidra, chayote) cruda | Chayote, fruit, raw | SR Legacy | [170402](https://fdc.nal.usda.gov/food-details/170402/nutrients) |  |
| Arroz blanco crudo | Rice, white, long-grain, regular, raw, unenriched | SR Legacy | [169756](https://fdc.nal.usda.gov/food-details/169756/nutrients) |  |
| Arroz con coco | Rice, cooked with coconut milk | FNDDS | [2709032](https://fdc.nal.usda.gov/food-details/2709032/nutrients) | manganeso, B5 |
| Arroz con pollo | Restaurant, Latino, chicken and rice, entree, prepared | SR Legacy | [167659](https://fdc.nal.usda.gov/food-details/167659/nutrients) | A, C, D, folato |
| Arroz con fríjol negro | Restaurant, Latino, Arroz con frijoles negros (rice and black beans) | SR Legacy | [168064](https://fdc.nal.usda.gov/food-details/168064/nutrients) | A, C, D, folato, B12 |
| Empanada de carne | Restaurant, Latino, empanadas, beef, prepared | SR Legacy | [167660](https://fdc.nal.usda.gov/food-details/167660/nutrients) |  |
| Empanada de pollo | Empanada, chicken | FNDDS | [2708713](https://fdc.nal.usda.gov/food-details/2708713/nutrients) | manganeso, B5 |
| Tamal de maíz | Restaurant, Latino, tamale, corn | SR Legacy | [167664](https://fdc.nal.usda.gov/food-details/167664/nutrients) |  |
| Tamal de cerdo | Restaurant, Latino, tamale, pork | SR Legacy | [168067](https://fdc.nal.usda.gov/food-details/168067/nutrients) |  |
| Buñuelo | Restaurant, Latino, bunuelos (fried yeast bread) | SR Legacy | [168071](https://fdc.nal.usda.gov/food-details/168071/nutrients) | A, C, D, folato, B12 |
| Sopa de mondongo | Restaurant, Latino, tripe soup | SR Legacy | [168069](https://fdc.nal.usda.gov/food-details/168069/nutrients) | C, D, folato |
| Sopa de fríjol negro | Restaurant, Latino, black bean soup | SR Legacy | [168068](https://fdc.nal.usda.gov/food-details/168068/nutrients) | C, D, folato |
| Fríjol cargamanto cocido | Beans, cranberry (roman), mature seeds, cooked, boiled, without salt | SR Legacy | [173736](https://fdc.nal.usda.gov/food-details/173736/nutrients) | A, E, K |
| Fríjol cargamanto crudo | Beans, cranberry (roman), mature seeds, raw | SR Legacy | [175189](https://fdc.nal.usda.gov/food-details/175189/nutrients) | E, K |
| Fríjol negro crudo | Beans, black, mature seeds, raw | SR Legacy | [173734](https://fdc.nal.usda.gov/food-details/173734/nutrients) |  |
| Fríjol rojo crudo | Beans, kidney, red, mature seeds, raw | SR Legacy | [173744](https://fdc.nal.usda.gov/food-details/173744/nutrients) |  |
| Fríjol pinto cocido | Beans, pinto, mature seeds, cooked, boiled, without salt | SR Legacy | [175200](https://fdc.nal.usda.gov/food-details/175200/nutrients) |  |
| Fríjol blanco cocido | Beans, white, mature seeds, cooked, boiled, without salt | SR Legacy | [175203](https://fdc.nal.usda.gov/food-details/175203/nutrients) |  |
| Guandú cocido | Pigeon peas (red gram), mature seeds, cooked, boiled, without salt | SR Legacy | [172437](https://fdc.nal.usda.gov/food-details/172437/nutrients) | E, K |
| Guandú crudo | Pigeon peas (red gram), mature seeds, raw | SR Legacy | [172436](https://fdc.nal.usda.gov/food-details/172436/nutrients) | E, K |
| Lentejas crudas | Lentils, raw | SR Legacy | [172420](https://fdc.nal.usda.gov/food-details/172420/nutrients) |  |
| Habas cocidas | Broadbeans (fava beans), mature seeds, cooked, boiled, without salt | SR Legacy | [173753](https://fdc.nal.usda.gov/food-details/173753/nutrients) |  |
| Arveja verde cruda | Peas, green, raw | SR Legacy | [170419](https://fdc.nal.usda.gov/food-details/170419/nutrients) |  |
| Habichuela cruda | Beans, snap, green, raw | SR Legacy | [169961](https://fdc.nal.usda.gov/food-details/169961/nutrients) |  |
| Habichuela cocida | Beans, snap, green, cooked, boiled, drained, without salt | SR Legacy | [169141](https://fdc.nal.usda.gov/food-details/169141/nutrients) |  |
| Lulo (pulpa) | Naranjilla (lulo) pulp, frozen, unsweetened | SR Legacy | [167790](https://fdc.nal.usda.gov/food-details/167790/nutrients) | D, B12 |
| Uchuva | Groundcherries, (cape-gooseberries or poha), raw | SR Legacy | [173043](https://fdc.nal.usda.gov/food-details/173043/nutrients) | magnesio, potasio, sodio, zinc, cobre, manganeso, selenio, D, E, K, B5, B6, folato |
| Guanábana | Soursop, raw | SR Legacy | [167761](https://fdc.nal.usda.gov/food-details/167761/nutrients) | manganeso |
| Guayaba | Guavas, common, raw | SR Legacy | [173044](https://fdc.nal.usda.gov/food-details/173044/nutrients) |  |
| Gulupa (maracuyá morado) | Passion-fruit, (granadilla), purple, raw | SR Legacy | [169108](https://fdc.nal.usda.gov/food-details/169108/nutrients) | manganeso, B5 |
| Jugo de maracuyá natural | Passion-fruit juice, yellow, raw | SR Legacy | [169110](https://fdc.nal.usda.gov/food-details/169110/nutrients) | manganeso, B5 |
| Maracuyá | Passion fruit, raw | FNDDS | [2709248](https://fdc.nal.usda.gov/food-details/2709248/nutrients) | manganeso, B5 |
| Feijoa | Feijoa, raw | SR Legacy | [168176](https://fdc.nal.usda.gov/food-details/168176/nutrients) | selenio, D |
| Chirimoya | Cherimoya, raw | SR Legacy | [173953](https://fdc.nal.usda.gov/food-details/173953/nutrients) | selenio, D, K |
| Zapote (mamey) | Sapote, mamey, raw | SR Legacy | [167760](https://fdc.nal.usda.gov/food-details/167760/nutrients) | selenio, D, K, folato |
| Acerola (cereza) | Acerola, (west indian cherry), raw | SR Legacy | [171686](https://fdc.nal.usda.gov/food-details/171686/nutrients) | manganeso, D, E, K |
| Carambola | Carambola, (starfruit), raw | SR Legacy | [171715](https://fdc.nal.usda.gov/food-details/171715/nutrients) |  |
| Tamarindo | Tamarinds, raw | SR Legacy | [167763](https://fdc.nal.usda.gov/food-details/167763/nutrients) | manganeso |
| Pitahaya | Dragon fruit | FNDDS | [2709234](https://fdc.nal.usda.gov/food-details/2709234/nutrients) | manganeso, B5 |
| Mora | Blackberries, raw | SR Legacy | [173946](https://fdc.nal.usda.gov/food-details/173946/nutrients) |  |
| Coco (pulpa fresca) | Nuts, coconut meat, raw | SR Legacy | [170169](https://fdc.nal.usda.gov/food-details/170169/nutrients) |  |
| Coco rallado seco | Nuts, coconut meat, dried (desiccated), not sweetened | SR Legacy | [170170](https://fdc.nal.usda.gov/food-details/170170/nutrients) |  |
| Mandarina | Tangerines, (mandarin oranges), raw | SR Legacy | [169105](https://fdc.nal.usda.gov/food-details/169105/nutrients) |  |
| Limón (limón Tahití) | Limes, raw | SR Legacy | [168155](https://fdc.nal.usda.gov/food-details/168155/nutrients) |  |
| Limón amarillo | Lemons, raw, without peel | SR Legacy | [167746](https://fdc.nal.usda.gov/food-details/167746/nutrients) |  |
| Melón | Melons, cantaloupe, raw | SR Legacy | [169092](https://fdc.nal.usda.gov/food-details/169092/nutrients) |  |
| Pera | Pears, raw | SR Legacy | [169118](https://fdc.nal.usda.gov/food-details/169118/nutrients) |  |
| Durazno | Peaches, yellow, raw | SR Legacy | [169928](https://fdc.nal.usda.gov/food-details/169928/nutrients) |  |
| Ciruela | Plums, raw | SR Legacy | [169949](https://fdc.nal.usda.gov/food-details/169949/nutrients) |  |
| Toronja | Grapefruit, raw, pink and red, all areas | SR Legacy | [174673](https://fdc.nal.usda.gov/food-details/174673/nutrients) |  |
| Níspero (zapotillo) | Sapodilla, raw | SR Legacy | [167759](https://fdc.nal.usda.gov/food-details/167759/nutrients) | manganeso, D, E, K |
| Arándanos | Blueberries, raw | SR Legacy | [171711](https://fdc.nal.usda.gov/food-details/171711/nutrients) |  |
| Frambuesas | Raspberries, raw | SR Legacy | [167755](https://fdc.nal.usda.gov/food-details/167755/nutrients) |  |
| Jugo de naranja exprimido | Orange juice, raw (Includes foods for USDA's Food Distribution Program) | SR Legacy | [169098](https://fdc.nal.usda.gov/food-details/169098/nutrients) |  |
| Jugo de maracuyá 100% | Passion fruit juice, 100% | FNDDS | [2709328](https://fdc.nal.usda.gov/food-details/2709328/nutrients) | manganeso, B5 |
| Jugo de guanábana (néctar) | Soursop, nectar | FNDDS | [2709350](https://fdc.nal.usda.gov/food-details/2709350/nutrients) | manganeso, B5 |
| Jugo de guayaba (néctar) | Guava nectar | FNDDS | [2709344](https://fdc.nal.usda.gov/food-details/2709344/nutrients) | manganeso, B5 |
| Avena (bebida) | Atole de avena | FNDDS | [2710605](https://fdc.nal.usda.gov/food-details/2710605/nutrients) | manganeso, B5 |
| Café (tinto) | Beverages, coffee, brewed, prepared with tap water | SR Legacy | [171890](https://fdc.nal.usda.gov/food-details/171890/nutrients) |  |
| Chocolate caliente con leche | Hot chocolate / cocoa, made with whole or reduced fat (2%) milk | FNDDS | [2705473](https://fdc.nal.usda.gov/food-details/2705473/nutrients) | manganeso, B5 |
| Agua de coco | Nuts, coconut water (liquid from coconuts) | SR Legacy | [170174](https://fdc.nal.usda.gov/food-details/170174/nutrients) |  |
| Bocadillo (dulce de guayaba) | Guava paste | FNDDS | [2710307](https://fdc.nal.usda.gov/food-details/2710307/nutrients) | manganeso, B5 |
| Arequipe (dulce de leche) | Dulce de Leche | SR Legacy | [173461](https://fdc.nal.usda.gov/food-details/173461/nutrients) |  |
| Arroz con leche | Restaurant, Latino, arroz con leche (rice pudding) | SR Legacy | [168063](https://fdc.nal.usda.gov/food-details/168063/nutrients) | A, C, D, K, folato |
| Azúcar morena | Sugars, brown | SR Legacy | [168833](https://fdc.nal.usda.gov/food-details/168833/nutrients) |  |
| Melaza | Molasses | SR Legacy | [168820](https://fdc.nal.usda.gov/food-details/168820/nutrients) |  |
| Hogao (sofrito) | Sauce, sofrito, prepared from recipe | SR Legacy | [171174](https://fdc.nal.usda.gov/food-details/171174/nutrients) | selenio, A, D, E, K, B12 |
| Chicharrón (cuero de cerdo frito) | Pork skin rinds | FNDDS | [2705902](https://fdc.nal.usda.gov/food-details/2705902/nutrients) | manganeso, B5 |
| Tocino (barriga de cerdo) crudo | Pork, fresh, belly, raw | SR Legacy | [167812](https://fdc.nal.usda.gov/food-details/167812/nutrients) | D |
| Morcilla (rellena) | Blood sausage | SR Legacy | [171618](https://fdc.nal.usda.gov/food-details/171618/nutrients) |  |
| Chorizo crudo | Sausage, pork, chorizo, link or ground, raw | SR Legacy | [173859](https://fdc.nal.usda.gov/food-details/173859/nutrients) | B5 |
| Chorizo cocido | Chorizo | FNDDS | [2706179](https://fdc.nal.usda.gov/food-details/2706179/nutrients) | manganeso, B5 |
| Sobrebarriga de res | Beef, steak, flank | FNDDS | [2705827](https://fdc.nal.usda.gov/food-details/2705827/nutrients) | manganeso, B5 |
| Costilla de res | Beef, shortribs | FNDDS | [2705845](https://fdc.nal.usda.gov/food-details/2705845/nutrients) | manganeso, B5 |
| Cola (rabo) de res | Beef, oxtails | FNDDS | [2705843](https://fdc.nal.usda.gov/food-details/2705843/nutrients) | manganeso, B5 |
| Lengua de res | Tongue | FNDDS | [2706160](https://fdc.nal.usda.gov/food-details/2706160/nutrients) | manganeso, B5 |
| Hígado de res | Liver, beef | FNDDS | [2706153](https://fdc.nal.usda.gov/food-details/2706153/nutrients) | manganeso, B5 |
| Hígado de pollo | Liver, chicken | FNDDS | [2706154](https://fdc.nal.usda.gov/food-details/2706154/nutrients) | manganeso, B5 |
| Mondongo (callo) | Tripe | FNDDS | [2706162](https://fdc.nal.usda.gov/food-details/2706162/nutrients) | manganeso, B5 |
| Bagre crudo | Fish, catfish, channel, farmed, raw | SR Legacy | [175165](https://fdc.nal.usda.gov/food-details/175165/nutrients) |  |
| Bagre asado | Fish, catfish, baked or broiled | FNDDS | [2706235](https://fdc.nal.usda.gov/food-details/2706235/nutrients) | manganeso, B5 |
| Trucha asada | Fish, trout, baked or broiled | FNDDS | [2706303](https://fdc.nal.usda.gov/food-details/2706303/nutrients) | manganeso, B5 |
| Trucha arcoíris cruda | Fish, trout, rainbow, wild, raw | SR Legacy | [175154](https://fdc.nal.usda.gov/food-details/175154/nutrients) | D, E, K |
| Pargo rojo | Fish, snapper | FNDDS | [2706283](https://fdc.nal.usda.gov/food-details/2706283/nutrients) | manganeso, B5 |
| Sardinas en lata | Fish, sardines, canned | FNDDS | [2706293](https://fdc.nal.usda.gov/food-details/2706293/nutrients) | manganeso, B5 |
| Cilantro | Coriander (cilantro) leaves, raw | SR Legacy | [169997](https://fdc.nal.usda.gov/food-details/169997/nutrients) |  |
| Cebolla larga (de rama) | Onions, spring or scallions (includes tops and bulb), raw | SR Legacy | [170005](https://fdc.nal.usda.gov/food-details/170005/nutrients) |  |
| Ajo | Garlic, raw | SR Legacy | [169230](https://fdc.nal.usda.gov/food-details/169230/nutrients) |  |
| Perejil | Parsley, fresh | SR Legacy | [170416](https://fdc.nal.usda.gov/food-details/170416/nutrients) |  |
| Pimentón rojo | Peppers, sweet, red, raw | SR Legacy | [170108](https://fdc.nal.usda.gov/food-details/170108/nutrients) |  |
| Pimentón verde | Peppers, sweet, green, raw | SR Legacy | [170427](https://fdc.nal.usda.gov/food-details/170427/nutrients) |  |
| Ají picante rojo | Peppers, chili, green, canned | SR Legacy | [168577](https://fdc.nal.usda.gov/food-details/168577/nutrients) | cobre, manganeso, E, K |
| Repollo | Cabbage, raw | SR Legacy | [169975](https://fdc.nal.usda.gov/food-details/169975/nutrients) |  |
| Repollo morado | Cabbage, red, raw | SR Legacy | [169977](https://fdc.nal.usda.gov/food-details/169977/nutrients) |  |
| Coliflor | Cauliflower, raw | SR Legacy | [169986](https://fdc.nal.usda.gov/food-details/169986/nutrients) |  |
| Remolacha | Beets, raw | SR Legacy | [169145](https://fdc.nal.usda.gov/food-details/169145/nutrients) |  |
| Berenjena | Eggplant, raw | SR Legacy | [169228](https://fdc.nal.usda.gov/food-details/169228/nutrients) |  |
| Calabacín | Squash, summer, zucchini, includes skin, raw | SR Legacy | [169291](https://fdc.nal.usda.gov/food-details/169291/nutrients) |  |
| Apio | Celery, raw | SR Legacy | [169988](https://fdc.nal.usda.gov/food-details/169988/nutrients) |  |
| Lechuga crespa | Lettuce, green leaf, raw | SR Legacy | [169249](https://fdc.nal.usda.gov/food-details/169249/nutrients) |  |
| Lechuga (iceberg) | Lettuce, iceberg (includes crisphead types), raw | SR Legacy | [169248](https://fdc.nal.usda.gov/food-details/169248/nutrients) |  |
| Acelga | Chard, swiss, raw | SR Legacy | [169991](https://fdc.nal.usda.gov/food-details/169991/nutrients) |  |
| Champiñones | Mushrooms, white, raw | SR Legacy | [169251](https://fdc.nal.usda.gov/food-details/169251/nutrients) |  |
| Rábanos | Radishes, raw | SR Legacy | [169276](https://fdc.nal.usda.gov/food-details/169276/nutrients) |  |
| Puerro | Leeks, (bulb and lower leaf-portion), raw | SR Legacy | [169246](https://fdc.nal.usda.gov/food-details/169246/nutrients) |  |
| Maíz blanco tierno crudo | Corn, sweet, white, raw | SR Legacy | [168538](https://fdc.nal.usda.gov/food-details/168538/nutrients) |  |
| Zanahoria cocida | Carrots, cooked, boiled, drained, without salt | SR Legacy | [170394](https://fdc.nal.usda.gov/food-details/170394/nutrients) |  |
| Tomate cocido | Tomatoes, red, ripe, cooked | SR Legacy | [170050](https://fdc.nal.usda.gov/food-details/170050/nutrients) |  |
| Maní crudo | Peanuts, all types, raw | SR Legacy | [172430](https://fdc.nal.usda.gov/food-details/172430/nutrients) |  |
| Ajonjolí | Seeds, sesame seeds, whole, dried | SR Legacy | [170150](https://fdc.nal.usda.gov/food-details/170150/nutrients) |  |
| Manteca de cerdo | Lard | SR Legacy | [171401](https://fdc.nal.usda.gov/food-details/171401/nutrients) |  |
| Aceite de palma | Oil, palm | SR Legacy | [171015](https://fdc.nal.usda.gov/food-details/171015/nutrients) | manganeso, D |
| Aceite de canola | Oil, canola | SR Legacy | [172336](https://fdc.nal.usda.gov/food-details/172336/nutrients) |  |
| Aceite de girasol | Oil, sunflower, linoleic, (approx. 65%) | SR Legacy | [171025](https://fdc.nal.usda.gov/food-details/171025/nutrients) | manganeso |
| Margarina | Margarine, regular, 80% fat, composite, stick, with salt | SR Legacy | [172346](https://fdc.nal.usda.gov/food-details/172346/nutrients) | manganeso |
| Mayonesa | Salad dressing, mayonnaise, regular | SR Legacy | [171009](https://fdc.nal.usda.gov/food-details/171009/nutrients) |  |
| Salsa de tomate (kétchup) | Catsup | SR Legacy | [168556](https://fdc.nal.usda.gov/food-details/168556/nutrients) |  |
| Mostaza | Mustard, prepared, yellow | SR Legacy | [172234](https://fdc.nal.usda.gov/food-details/172234/nutrients) |  |
| Sal de cocina | Salt, table | SR Legacy | [173468](https://fdc.nal.usda.gov/food-details/173468/nutrients) |  |
| Vinagre | Vinegar, distilled | SR Legacy | [172237](https://fdc.nal.usda.gov/food-details/172237/nutrients) |  |
| Leche semidescremada 2% | Milk, reduced fat, fluid, 2% milkfat, with added vitamin A and vitamin D | SR Legacy | [171267](https://fdc.nal.usda.gov/food-details/171267/nutrients) |  |
| Leche entera en polvo | Milk, dry, whole, with added vitamin D | SR Legacy | [170876](https://fdc.nal.usda.gov/food-details/170876/nutrients) |  |
| Leche condensada | Milk, condensed, sweetened | FNDDS | [2705402](https://fdc.nal.usda.gov/food-details/2705402/nutrients) | manganeso, B5 |
| Suero costeño (leche agria) | Milk, buttermilk, fluid, cultured, lowfat | SR Legacy | [170874](https://fdc.nal.usda.gov/food-details/170874/nutrients) |  |
| Yogur natural bajo en grasa | Yogurt, plain, low fat | SR Legacy | [170886](https://fdc.nal.usda.gov/food-details/170886/nutrients) |  |
| Yogur con fruta | Yogurt, fruit, low fat,9 g protein/8 oz | SR Legacy | [170889](https://fdc.nal.usda.gov/food-details/170889/nutrients) |  |
| Crema de leche | Cream, fluid, heavy whipping | SR Legacy | [170859](https://fdc.nal.usda.gov/food-details/170859/nutrients) |  |
| Crema agria | Cream, sour, cultured | SR Legacy | [171257](https://fdc.nal.usda.gov/food-details/171257/nutrients) |  |
| Queso crema | Cheese, cream | SR Legacy | [173418](https://fdc.nal.usda.gov/food-details/173418/nutrients) |  |
| Queso ricota | Cheese, ricotta, part skim milk | SR Legacy | [171248](https://fdc.nal.usda.gov/food-details/171248/nutrients) |  |
| Queso mozzarella semidescremado | Cheese, mozzarella, part skim milk | SR Legacy | [170847](https://fdc.nal.usda.gov/food-details/170847/nutrients) |  |
| Queso holandés (gouda) | Cheese, gouda | SR Legacy | [171241](https://fdc.nal.usda.gov/food-details/171241/nutrients) |  |
| Pernil de pollo asado | Chicken, broilers or fryers, drumstick, meat and skin, cooked, roasted | SR Legacy | [173612](https://fdc.nal.usda.gov/food-details/173612/nutrients) |  |
| Alas de pollo asadas | Chicken, broilers or fryers, wing, meat and skin, cooked, roasted | SR Legacy | [173630](https://fdc.nal.usda.gov/food-details/173630/nutrients) |  |
| Pollo asado con piel | Chicken, broilers or fryers, meat and skin, cooked, roasted | SR Legacy | [171450](https://fdc.nal.usda.gov/food-details/171450/nutrients) |  |
| Pechuga de pollo cruda | Chicken, broiler or fryers, breast, skinless, boneless, meat only, raw | SR Legacy | [171077](https://fdc.nal.usda.gov/food-details/171077/nutrients) |  |
| Carne molida de res cruda | Beef, ground, 80% lean meat / 20% fat, raw | SR Legacy | [174036](https://fdc.nal.usda.gov/food-details/174036/nutrients) |  |
| Chuleta de cerdo asada | Pork, fresh, loin, center loin (chops), bone-in, separable lean and fat, cooked, broiled | SR Legacy | [167827](https://fdc.nal.usda.gov/food-details/167827/nutrients) |  |
| Costilla de cerdo | Pork, fresh, spareribs, separable lean and fat, cooked, braised | SR Legacy | [167854](https://fdc.nal.usda.gov/food-details/167854/nutrients) |  |
| Jamón | Pork, cured, ham, boneless, regular (approximately 11% fat), roasted | SR Legacy | [167872](https://fdc.nal.usda.gov/food-details/167872/nutrients) |  |
| Salchicha de cerdo cocida | Sausage, pork and beef, fresh, cooked | SR Legacy | [174579](https://fdc.nal.usda.gov/food-details/174579/nutrients) |  |
| Salchicha tipo perro caliente | Frankfurter, beef, unheated | SR Legacy | [173862](https://fdc.nal.usda.gov/food-details/173862/nutrients) |  |
| Mortadela | Bologna, beef and pork | SR Legacy | [172013](https://fdc.nal.usda.gov/food-details/172013/nutrients) |  |
| Tocineta frita | Pork, cured, bacon, pre-sliced, cooked, pan-fried | SR Legacy | [168322](https://fdc.nal.usda.gov/food-details/168322/nutrients) |  |
| Mojarra (tilapia) cruda | Fish, tilapia, raw | SR Legacy | [175176](https://fdc.nal.usda.gov/food-details/175176/nutrients) |  |
| Camarón crudo | Crustaceans, shrimp, raw | SR Legacy | [175179](https://fdc.nal.usda.gov/food-details/175179/nutrients) | selenio, A, C, D, E, K, B1, B2, B3, B5, B6, folato, B12 |
| Bacalao seco salado | Fish, cod, Atlantic, dried and salted | SR Legacy | [174190](https://fdc.nal.usda.gov/food-details/174190/nutrients) |  |
| Atún en aceite (escurrido) | Fish, tuna, light, canned in oil, drained solids | SR Legacy | [173708](https://fdc.nal.usda.gov/food-details/173708/nutrients) |  |
| Huevo de codorniz | Egg, quail, whole, fresh, raw | SR Legacy | [172191](https://fdc.nal.usda.gov/food-details/172191/nutrients) |  |
| Pan de hamburguesa | Rolls, hamburger or hotdog, plain | SR Legacy | [172796](https://fdc.nal.usda.gov/food-details/172796/nutrients) |  |
| Pan francés | Bread, french or vienna (includes sourdough) | SR Legacy | [172675](https://fdc.nal.usda.gov/food-details/172675/nutrients) |  |
| Galletas de soda | Crackers, saltines (includes oyster, soda, soup) | SR Legacy | [172746](https://fdc.nal.usda.gov/food-details/172746/nutrients) |  |
| Pasta seca | Pasta, dry, enriched | SR Legacy | [169736](https://fdc.nal.usda.gov/food-details/169736/nutrients) |  |
| Granola | Cereals ready-to-eat, granola, homemade | SR Legacy | [171646](https://fdc.nal.usda.gov/food-details/171646/nutrients) |  |
| Harina de trigo | Wheat flour, white, all-purpose, enriched, bleached | SR Legacy | [168894](https://fdc.nal.usda.gov/food-details/168894/nutrients) |  |
| Fécula de maíz (maicena) | Cornstarch | SR Legacy | [169698](https://fdc.nal.usda.gov/food-details/169698/nutrients) |  |
| Almidón de yuca (tapioca) | Tapioca, pearl, dry | SR Legacy | [169717](https://fdc.nal.usda.gov/food-details/169717/nutrients) |  |
| Crispetas (palomitas) | Snacks, popcorn, air-popped | SR Legacy | [167959](https://fdc.nal.usda.gov/food-details/167959/nutrients) |  |
| Papas fritas de paquete | Snacks, potato chips, plain, salted | SR Legacy | [169677](https://fdc.nal.usda.gov/food-details/169677/nutrients) |  |
| Cacao en polvo | Cocoa, dry powder, unsweetened | SR Legacy | [169593](https://fdc.nal.usda.gov/food-details/169593/nutrients) |  |
| Chocolate con leche | Candies, milk chocolate | SR Legacy | [167587](https://fdc.nal.usda.gov/food-details/167587/nutrients) |  |
| Helado de vainilla | Ice creams, vanilla | SR Legacy | [167575](https://fdc.nal.usda.gov/food-details/167575/nutrients) |  |
| Mermelada | Jams and preserves | SR Legacy | [169641](https://fdc.nal.usda.gov/food-details/169641/nutrients) |  |
| Gaseosa de cola | Beverages, carbonated, cola, regular | SR Legacy | [174852](https://fdc.nal.usda.gov/food-details/174852/nutrients) |  |
| Gaseosa de limón | Beverages, carbonated, lemon-lime soda, no caffeine | SR Legacy | [173205](https://fdc.nal.usda.gov/food-details/173205/nutrients) |  |
| Cerveza | Alcoholic beverage, beer, regular, all | SR Legacy | [168746](https://fdc.nal.usda.gov/food-details/168746/nutrients) |  |
| Limonada | Lemonade, frozen concentrate, white, prepared with water | SR Legacy | [173217](https://fdc.nal.usda.gov/food-details/173217/nutrients) | D |
| Té negro | Beverages, tea, black, brewed, prepared with tap water | SR Legacy | [173227](https://fdc.nal.usda.gov/food-details/173227/nutrients) |  |
| Aromática de manzanilla | Beverages, tea, herb, brewed, chamomile | SR Legacy | [174156](https://fdc.nal.usda.gov/food-details/174156/nutrients) |  |
| Agua | Beverages, water, tap, municipal | SR Legacy | [175103](https://fdc.nal.usda.gov/food-details/175103/nutrients) |  |
| Sirope de chocolate | Beverages, chocolate syrup | SR Legacy | [174117](https://fdc.nal.usda.gov/food-details/174117/nutrients) |  |
| Aguacate criollo (papelillo) | Avocados, raw, Florida | SR Legacy | [171707](https://fdc.nal.usda.gov/food-details/171707/nutrients) | selenio, K |
| Jugo de piña | Pineapple juice, canned or bottled, unsweetened, without added ascorbic acid | SR Legacy | [169947](https://fdc.nal.usda.gov/food-details/169947/nutrients) |  |
| Jugo de mango (néctar) | Mango nectar, canned | SR Legacy | [167785](https://fdc.nal.usda.gov/food-details/167785/nutrients) |  |

### Latinoamérica (136)

| Alimento | Registro del USDA | Base | FDC | Sin dato |
|---|---|---|---|---|
| Guayaba fresa (arazá) | Guavas, strawberry, raw | SR Legacy | [173045](https://fdc.nal.usda.gov/food-details/173045/nutrients) | zinc, cobre, manganeso, selenio, D, E, K, B5, B6, folato |
| Mamey | Mammy-apple, (mamey), raw | SR Legacy | [169909](https://fdc.nal.usda.gov/food-details/169909/nutrients) | manganeso, D, E, K |
| Carne de cerdo frita (carnitas) | Pork, carnitas | FNDDS | [2705864](https://fdc.nal.usda.gov/food-details/2705864/nutrients) | manganeso, B5 |
| Ceviche | Ceviche | FNDDS | [2706463](https://fdc.nal.usda.gov/food-details/2706463/nutrients) | manganeso, B5 |
| Pupusa de queso | Restaurant, Latino, pupusas con queso (pupusas, cheese) | SR Legacy | [167662](https://fdc.nal.usda.gov/food-details/167662/nutrients) |  |
| Pupusa de fríjol | Restaurant, Latino, pupusas con frijoles (pupusas, bean) | SR Legacy | [167661](https://fdc.nal.usda.gov/food-details/167661/nutrients) | A, C, D, folato, B12 |
| Pupusa de cerdo | Restaurant, Latino, pupusas del cerdo (pupusas, pork) | SR Legacy | [167663](https://fdc.nal.usda.gov/food-details/167663/nutrients) |  |
| Tamal dulce | Tamale, sweet | FNDDS | [2708038](https://fdc.nal.usda.gov/food-details/2708038/nutrients) | manganeso, B5 |
| Tamal de pollo | Tamale, chicken | FNDDS | [2708573](https://fdc.nal.usda.gov/food-details/2708573/nutrients) | manganeso, B5 |
| Hallaca | Hayacas, Puerto Rican style | FNDDS | [2708718](https://fdc.nal.usda.gov/food-details/2708718/nutrients) | manganeso, B5 |
| Enchilada de pollo | Enchilada, chicken | FNDDS | [2708568](https://fdc.nal.usda.gov/food-details/2708568/nutrients) | manganeso, B5 |
| Enchilada de res | Enchilada, beef | FNDDS | [2708566](https://fdc.nal.usda.gov/food-details/2708566/nutrients) | manganeso, B5 |
| Enchilada de queso | Enchilada, no meat | FNDDS | [2708569](https://fdc.nal.usda.gov/food-details/2708569/nutrients) | manganeso, B5 |
| Burrito de fríjol | Burrito, with beans, no cheese | FNDDS | [2708547](https://fdc.nal.usda.gov/food-details/2708547/nutrients) | manganeso, B5 |
| Burrito de res con queso | Burrito, beef, cheese | FNDDS | [2708535](https://fdc.nal.usda.gov/food-details/2708535/nutrients) | manganeso, B5 |
| Burrito de pollo con fríjol y arroz | Burrito, chicken, with beans and rice, cheese | FNDDS | [2708546](https://fdc.nal.usda.gov/food-details/2708546/nutrients) | manganeso, B5 |
| Quesadilla de queso | Quesadilla, cheese only | FNDDS | [2708591](https://fdc.nal.usda.gov/food-details/2708591/nutrients) | manganeso, B5 |
| Quesadilla de pollo | Quesadilla, chicken | FNDDS | [2708593](https://fdc.nal.usda.gov/food-details/2708593/nutrients) | manganeso, B5 |
| Taco de res (tortilla de harina) | Taco, flour tortilla, beef, cheese | FNDDS | [2708522](https://fdc.nal.usda.gov/food-details/2708522/nutrients) | manganeso, B5 |
| Taco de pollo (tortilla de harina) | Taco, flour tortilla, chicken, cheese | FNDDS | [2708526](https://fdc.nal.usda.gov/food-details/2708526/nutrients) | manganeso, B5 |
| Tazón de burrito con pollo | Burrito bowl, chicken | FNDDS | [2708560](https://fdc.nal.usda.gov/food-details/2708560/nutrients) | manganeso, B5 |
| Guacamole | Guacamole, NFS | FNDDS | [2709307](https://fdc.nal.usda.gov/food-details/2709307/nutrients) | manganeso, B5 |
| Pico de gallo | Salsa, pico de gallo | FNDDS | [2709737](https://fdc.nal.usda.gov/food-details/2709737/nutrients) | manganeso, B5 |
| Salsa verde | Salsa verde or salsa, green | FNDDS | [2709743](https://fdc.nal.usda.gov/food-details/2709743/nutrients) | manganeso, B5 |
| Salsa roja casera | Salsa, red, homemade | FNDDS | [2709739](https://fdc.nal.usda.gov/food-details/2709739/nutrients) | manganeso, B5 |
| Salsa de mole | Mole sauce | FNDDS | [2707151](https://fdc.nal.usda.gov/food-details/2707151/nutrients) | manganeso, B5 |
| Pollo en mole | Chicken with mole sauce | FNDDS | [2706439](https://fdc.nal.usda.gov/food-details/2706439/nutrients) | manganeso, B5 |
| Pozole | Soup, pozole | FNDDS | [2707129](https://fdc.nal.usda.gov/food-details/2707129/nutrients) | manganeso, B5 |
| Chiles rellenos de queso | Chiles rellenos, cheese-filled | FNDDS | [2710043](https://fdc.nal.usda.gov/food-details/2710043/nutrients) | manganeso, B5 |
| Picadillo de res | Stewed seasoned ground beef, Mexican style | FNDDS | [2706393](https://fdc.nal.usda.gov/food-details/2706393/nutrients) | manganeso, B5 |
| Pollo guisado en salsa de tomate (tinga) | Stewed chicken with tomato-based sauce, Mexican style | FNDDS | [2706424](https://fdc.nal.usda.gov/food-details/2706424/nutrients) | manganeso, B5 |
| Arroz con gandules | Restaurant, Latino, Arroz con grandules (rice and pigeonpeas) | SR Legacy | [168066](https://fdc.nal.usda.gov/food-details/168066/nutrients) | selenio, A, C, D, folato, B12 |
| Arroz con fríjol rojo | Restaurant, Latino, Arroz con habichuelas colorados (Rice And Red Beans) | SR Legacy | [168065](https://fdc.nal.usda.gov/food-details/168065/nutrients) | A, C, D, folato, B12 |
| Arroz con habichuelas guisadas | Rice with stewed beans, Puerto Rican style | FNDDS | [2708980](https://fdc.nal.usda.gov/food-details/2708980/nutrients) | manganeso, B5 |
| Asopao de pollo | Soupy rice with chicken, Puerto Rican style | FNDDS | [2708974](https://fdc.nal.usda.gov/food-details/2708974/nutrients) | manganeso, B5 |
| Fricasé de pollo | Chicken fricassee, Puerto Rican style | FNDDS | [2706710](https://fdc.nal.usda.gov/food-details/2706710/nutrients) | manganeso, B5 |
| Cerdo guisado | Stewed pork, Puerto Rican style | FNDDS | [2706412](https://fdc.nal.usda.gov/food-details/2706412/nutrients) | manganeso, B5 |
| Chivo guisado | Stewed goat, Puerto Rican style | FNDDS | [2706414](https://fdc.nal.usda.gov/food-details/2706414/nutrients) | manganeso, B5 |
| Carne guisada con papas | Beef stew with potatoes, Puerto Rican style | FNDDS | [2706503](https://fdc.nal.usda.gov/food-details/2706503/nutrients) | manganeso, B5 |
| Bistec encebollado | Beef steak with onions, Puerto Rican style | FNDDS | [2706754](https://fdc.nal.usda.gov/food-details/2706754/nutrients) | manganeso, B5 |
| Camarones al ajillo | Shrimp in garlic sauce, Puerto Rican style | FNDDS | [2706465](https://fdc.nal.usda.gov/food-details/2706465/nutrients) | manganeso, B5 |
| Pescado frito en salsa | Fried fish with sauce, Puerto Rican style | FNDDS | [2706868](https://fdc.nal.usda.gov/food-details/2706868/nutrients) | manganeso, B5 |
| Ensalada de bacalao | Codfish salad, Puerto Rican style, Serenata | FNDDS | [2706871](https://fdc.nal.usda.gov/food-details/2706871/nutrients) | manganeso, B5 |
| Pimentón relleno | Stuffed green pepper, Puerto Rican style | FNDDS | [2706633](https://fdc.nal.usda.gov/food-details/2706633/nutrients) | manganeso, B5 |
| Pastelón de plátano maduro | Ripe plantain meat pie, Puerto Rican style | FNDDS | [2710140](https://fdc.nal.usda.gov/food-details/2710140/nutrients) | manganeso, B5 |
| Mofongo | Green plantain with cracklings, Puerto Rican style | FNDDS | [2710139](https://fdc.nal.usda.gov/food-details/2710139/nutrients) | manganeso, B5 |
| Papa rellena frita | Fried stuffed potatoes, Puerto Rican style | FNDDS | [2710138](https://fdc.nal.usda.gov/food-details/2710138/nutrients) | manganeso, B5 |
| Papas guisadas | Stewed potatoes, Puerto Rican style | FNDDS | [2709416](https://fdc.nal.usda.gov/food-details/2709416/nutrients) | manganeso, B5 |
| Sándwich cubano | Cuban sandwich | FNDDS | [2706973](https://fdc.nal.usda.gov/food-details/2706973/nutrients) | manganeso, B5 |
| Pan cubano | Bread, Cuban | FNDDS | [2707604](https://fdc.nal.usda.gov/food-details/2707604/nutrients) | manganeso, B5 |
| Arepa dominicana | Arepa Dominicana | FNDDS | [2707828](https://fdc.nal.usda.gov/food-details/2707828/nutrients) | manganeso, B5 |
| Quesadilla salvadoreña | Bread, salvadoran sweet cheese (quesadilla salvadorena) | SR Legacy | [167526](https://fdc.nal.usda.gov/food-details/167526/nutrients) |  |
| Pastelitos de guayaba | Pastry, Pastelitos de Guava (guava pastries) | SR Legacy | [167528](https://fdc.nal.usda.gov/food-details/167528/nutrients) | A, C, D, folato, B12 |
| Churros | Churros | FNDDS | [2708070](https://fdc.nal.usda.gov/food-details/2708070/nutrients) | manganeso, B5 |
| Flan | Flan | FNDDS | [2705683](https://fdc.nal.usda.gov/food-details/2705683/nutrients) | manganeso, B5 |
| Dulce de leche | Dulce de leche | FNDDS | [2705699](https://fdc.nal.usda.gov/food-details/2705699/nutrients) | manganeso, B5 |
| Horchata con leche | Horchata, made with milk | FNDDS | [2710603](https://fdc.nal.usda.gov/food-details/2710603/nutrients) | manganeso, B5 |
| Horchata | Horchata, made with water | FNDDS | [2710602](https://fdc.nal.usda.gov/food-details/2710602/nutrients) | manganeso, B5 |
| Atole | Atole | FNDDS | [2710607](https://fdc.nal.usda.gov/food-details/2710607/nutrients) | manganeso, B5 |
| Champurrado | Atole de chocolate | FNDDS | [2710608](https://fdc.nal.usda.gov/food-details/2710608/nutrients) | manganeso, B5 |
| Agua de tamarindo | Tamarind drink | FNDDS | [2710568](https://fdc.nal.usda.gov/food-details/2710568/nutrients) | manganeso, B5 |
| Pitanga | Pitanga, (surinam-cherry), raw | SR Legacy | [169129](https://fdc.nal.usda.gov/food-details/169129/nutrients) | zinc, cobre, manganeso, selenio, D, E, K, B5, B6, folato |
| Tomatillo (tomate verde) | Tomatillos, raw | SR Legacy | [168566](https://fdc.nal.usda.gov/food-details/168566/nutrients) |  |
| Nopales crudos | Nopales, raw | SR Legacy | [168571](https://fdc.nal.usda.gov/food-details/168571/nutrients) |  |
| Nopales cocidos | Nopales, cooked, without salt | SR Legacy | [169388](https://fdc.nal.usda.gov/food-details/169388/nutrients) |  |
| Jícama | Yambean (jicama), raw | SR Legacy | [170073](https://fdc.nal.usda.gov/food-details/170073/nutrients) |  |
| Chile jalapeño | Peppers, jalapeno, raw | SR Legacy | [168576](https://fdc.nal.usda.gov/food-details/168576/nutrients) |  |
| Chile serrano | Peppers, serrano, raw | SR Legacy | [169395](https://fdc.nal.usda.gov/food-details/169395/nutrients) |  |
| Chile verde picante | Peppers, hot chili, green, raw | SR Legacy | [170497](https://fdc.nal.usda.gov/food-details/170497/nutrients) |  |
| Chile pasilla seco | Peppers, pasilla, dried | SR Legacy | [168579](https://fdc.nal.usda.gov/food-details/168579/nutrients) | E, K |
| Chile ancho seco | Peppers, ancho, dried | SR Legacy | [169396](https://fdc.nal.usda.gov/food-details/169396/nutrients) | E, K |
| Fríjol canario (peruano) | Peruvian beans, from dried | FNDDS | [2707387](https://fdc.nal.usda.gov/food-details/2707387/nutrients) | manganeso, B5 |
| Quinua cruda | Quinoa, uncooked | SR Legacy | [168874](https://fdc.nal.usda.gov/food-details/168874/nutrients) | C |
| Amaranto crudo | Amaranth grain, uncooked | SR Legacy | [170682](https://fdc.nal.usda.gov/food-details/170682/nutrients) |  |
| Amaranto cocido | Amaranth grain, cooked | SR Legacy | [170683](https://fdc.nal.usda.gov/food-details/170683/nutrients) | A, C, D, K, B5, folato, B12 |
| Harina de maíz morado | Corn flour, whole-grain, blue (harina de maiz morado) | SR Legacy | [168921](https://fdc.nal.usda.gov/food-details/168921/nutrients) | A, C, D, E, K, folato, B12 |
| Harina de maíz amarillo (masa) | Corn flour, yellow, masa, enriched | SR Legacy | [169749](https://fdc.nal.usda.gov/food-details/169749/nutrients) | E, K |
| Masa de maíz cocida | Masa harina, cooked | FNDDS | [2708376](https://fdc.nal.usda.gov/food-details/2708376/nutrients) | manganeso, B5 |
| Maíz pozolero cocido | Hominy, cooked | FNDDS | [2709933](https://fdc.nal.usda.gov/food-details/2709933/nutrients) | manganeso, B5 |
| Tortilla de harina | Tortillas, ready-to-bake or -fry, flour, refrigerated | SR Legacy | [175037](https://fdc.nal.usda.gov/food-details/175037/nutrients) |  |
| Totopos (chips de tortilla) | Snacks, tortilla chips, plain, white corn, salted | SR Legacy | [167558](https://fdc.nal.usda.gov/food-details/167558/nutrients) |  |
| Chips de plátano maduro | Plantain chips | FNDDS | [2709563](https://fdc.nal.usda.gov/food-details/2709563/nutrients) | manganeso, B5 |
| Kéfir | Kefir | FNDDS | [2705394](https://fdc.nal.usda.gov/food-details/2705394/nutrients) | manganeso, B5 |
| Queso añejo | Cheese, mexican, queso anejo | SR Legacy | [172201](https://fdc.nal.usda.gov/food-details/172201/nutrients) |  |
| Queso chihuahua | Cheese, mexican, queso chihuahua | SR Legacy | [173438](https://fdc.nal.usda.gov/food-details/173438/nutrients) |  |
| Queso asadero | Cheese, mexican, queso asadero | SR Legacy | [173437](https://fdc.nal.usda.gov/food-details/173437/nutrients) |  |
| Queso cotija | Cheese, mexican, queso cotija | SR Legacy | [170898](https://fdc.nal.usda.gov/food-details/170898/nutrients) | manganeso, B5 |
| Fríjol negro (caraota) cocido | Beans, black turtle, mature seeds, cooked, boiled, without salt | SR Legacy | [175187](https://fdc.nal.usda.gov/food-details/175187/nutrients) |  |
| Fríjoles refritos | Refried beans, canned, traditional style | SR Legacy | [172438](https://fdc.nal.usda.gov/food-details/172438/nutrients) |  |
| Fríjol caupí (cabecita negra) cocido | Cowpeas, common (blackeyes, crowder, southern), mature seeds, cooked, boiled, without salt | SR Legacy | [173759](https://fdc.nal.usda.gov/food-details/173759/nutrients) |  |
| Pallar (fríjol lima) cocido | Lima beans, large, mature seeds, cooked, boiled, without salt | SR Legacy | [174253](https://fdc.nal.usda.gov/food-details/174253/nutrients) |  |
| Nuez del Brasil (castaña) | Nuts, brazilnuts, dried, unblanched | SR Legacy | [170569](https://fdc.nal.usda.gov/food-details/170569/nutrients) |  |
| Jurel en lata | Fish, mackerel, jack, canned, drained solids | SR Legacy | [175121](https://fdc.nal.usda.gov/food-details/175121/nutrients) |  |
| Pulpo cocido | Mollusks, octopus, common, cooked, moist heat | SR Legacy | [174249](https://fdc.nal.usda.gov/food-details/174249/nutrients) |  |
| Calamar crudo | Mollusks, squid, mixed species, raw | SR Legacy | [174223](https://fdc.nal.usda.gov/food-details/174223/nutrients) |  |
| Calamar frito | Mollusks, squid, mixed species, cooked, fried | SR Legacy | [171982](https://fdc.nal.usda.gov/food-details/171982/nutrients) | D, E, K |
| Mejillones cocidos | Mollusks, mussel, blue, cooked, moist heat | SR Legacy | [174217](https://fdc.nal.usda.gov/food-details/174217/nutrients) | D, E, K |
| Almejas cocidas | Mollusks, clam, mixed species, cooked, moist heat | SR Legacy | [171975](https://fdc.nal.usda.gov/food-details/171975/nutrients) | D, E, K |
| Cangrejo cocido | Crustaceans, crab, blue, cooked, moist heat | SR Legacy | [174205](https://fdc.nal.usda.gov/food-details/174205/nutrients) |  |
| Langosta cocida | Crustaceans, spiny lobster, mixed species, cooked, moist heat | SR Legacy | [172009](https://fdc.nal.usda.gov/food-details/172009/nutrients) | D, E, K |
| Chivo asado | Game meat, goat, cooked, roasted | SR Legacy | [175304](https://fdc.nal.usda.gov/food-details/175304/nutrients) | B5 |
| Conejo asado | Game meat, rabbit, domesticated, composite of cuts, cooked, roasted | SR Legacy | [172522](https://fdc.nal.usda.gov/food-details/172522/nutrients) | D, E, K |
| Conejo crudo | Game meat, rabbit, wild, raw | SR Legacy | [174347](https://fdc.nal.usda.gov/food-details/174347/nutrients) | zinc, cobre, manganeso, D, E, K, B5, B6, folato, B12 |
| Solomillo de res asado | Beef, top sirloin, steak, separable lean and fat, trimmed to 1/8" fat, all grades, cooked, broiled | SR Legacy | [168727](https://fdc.nal.usda.gov/food-details/168727/nutrients) |  |
| Asado de tira | Beef, rib, shortribs, separable lean and fat, choice, cooked, braised | SR Legacy | [168613](https://fdc.nal.usda.gov/food-details/168613/nutrients) |  |
| Carne de res sudada (pecho) | Beef, chuck, arm pot roast, separable lean and fat, trimmed to 1/8" fat, all grades, cooked, braised | SR Legacy | [168667](https://fdc.nal.usda.gov/food-details/168667/nutrients) |  |
| Corazón de res (anticucho) | Beef, variety meats and by-products, heart, cooked, simmered | SR Legacy | [169448](https://fdc.nal.usda.gov/food-details/169448/nutrients) |  |
| Riñón de res | Beef, variety meats and by-products, kidneys, cooked, simmered | SR Legacy | [169450](https://fdc.nal.usda.gov/food-details/169450/nutrients) |  |
| Mollejas de pollo | Chicken, gizzard, all classes, cooked, simmered | SR Legacy | [171457](https://fdc.nal.usda.gov/food-details/171457/nutrients) |  |
| Pavo asado | Turkey, whole, meat only, cooked, roasted | SR Legacy | [171481](https://fdc.nal.usda.gov/food-details/171481/nutrients) |  |
| Leche de coco | Nuts, coconut milk, canned (liquid expressed from grated meat and water) | SR Legacy | [170173](https://fdc.nal.usda.gov/food-details/170173/nutrients) | selenio, E, K |
| Crema de coco | Nuts, coconut cream, canned, sweetened | SR Legacy | [170171](https://fdc.nal.usda.gov/food-details/170171/nutrients) |  |
| Néctar de guanábana en lata | Guanabana nectar, canned | SR Legacy | [168196](https://fdc.nal.usda.gov/food-details/168196/nutrients) |  |
| Jugo de acerola | Acerola juice, raw | SR Legacy | [171687](https://fdc.nal.usda.gov/food-details/171687/nutrients) | manganeso, D |
| Jugo de gulupa | Passion-fruit juice, purple, raw | SR Legacy | [169109](https://fdc.nal.usda.gov/food-details/169109/nutrients) | manganeso, B5 |
| Néctar de tamarindo | Tamarind nectar, canned | SR Legacy | [167786](https://fdc.nal.usda.gov/food-details/167786/nutrients) | selenio, D |
| Néctar de papaya | Papaya nectar, canned | SR Legacy | [169107](https://fdc.nal.usda.gov/food-details/169107/nutrients) |  |
| Tuna (higo chumbo) | Prickly pears, raw | SR Legacy | [167750](https://fdc.nal.usda.gov/food-details/167750/nutrients) | manganeso, D, E, K, B5 |
| Fruta de pan | Breadfruit, raw | SR Legacy | [171714](https://fdc.nal.usda.gov/food-details/171714/nutrients) |  |
| Palmitos | Hearts of palm, canned | SR Legacy | [168569](https://fdc.nal.usda.gov/food-details/168569/nutrients) | E, K |
| Calabaza horneada | Squash, winter, all varieties, cooked, baked, without salt | SR Legacy | [170490](https://fdc.nal.usda.gov/food-details/170490/nutrients) |  |
| Pimentón amarillo | Peppers, sweet, yellow, raw | SR Legacy | [169383](https://fdc.nal.usda.gov/food-details/169383/nutrients) | E, K |
| Maíz tierno en lata | Corn, sweet, yellow, canned, whole kernel, drained solids | SR Legacy | [169214](https://fdc.nal.usda.gov/food-details/169214/nutrients) |  |
| Comino | Spices, cumin seed | SR Legacy | [170923](https://fdc.nal.usda.gov/food-details/170923/nutrients) | B5 |
| Orégano seco | Spices, oregano, dried | SR Legacy | [171328](https://fdc.nal.usda.gov/food-details/171328/nutrients) |  |
| Ají en polvo | Spices, chili powder | SR Legacy | [171319](https://fdc.nal.usda.gov/food-details/171319/nutrients) |  |
| Pimentón en polvo (paprika) | Spices, paprika | SR Legacy | [171329](https://fdc.nal.usda.gov/food-details/171329/nutrients) |  |
| Sazón con achiote | Seasoning mix, dry, sazon, coriander & annatto | SR Legacy | [172242](https://fdc.nal.usda.gov/food-details/172242/nutrients) | magnesio, fósforo, potasio, zinc, cobre, manganeso, selenio, A, D, E, K, B1, B2, B3, B5, B6, folato, B12 |
| Esencia de vainilla | Vanilla extract | SR Legacy | [173471](https://fdc.nal.usda.gov/food-details/173471/nutrients) |  |
| Canela molida | Spices, cinnamon, ground | SR Legacy | [171320](https://fdc.nal.usda.gov/food-details/171320/nutrients) |  |
| Clavos de olor | Spices, cloves, ground | SR Legacy | [171321](https://fdc.nal.usda.gov/food-details/171321/nutrients) |  |
| Pimienta negra | Spices, pepper, black | SR Legacy | [170931](https://fdc.nal.usda.gov/food-details/170931/nutrients) |  |
| Laurel | Spices, bay leaf | SR Legacy | [170917](https://fdc.nal.usda.gov/food-details/170917/nutrients) | E, K, B5 |
| Tomillo seco | Spices, thyme, dried | SR Legacy | [170938](https://fdc.nal.usda.gov/food-details/170938/nutrients) | B5 |
| Chochos (altramuces) cocidos | Lupins, mature seeds, cooked, boiled, without salt | SR Legacy | [172424](https://fdc.nal.usda.gov/food-details/172424/nutrients) | E, K |
| Empanada sin carne | Empanada, no meat | FNDDS | [2708710](https://fdc.nal.usda.gov/food-details/2708710/nutrients) | manganeso, B5 |

### Resto del mundo (117)

| Alimento | Registro del USDA | Base | FDC | Sin dato |
|---|---|---|---|---|
| Paella de mariscos | Seafood paella, Puerto Rican style | FNDDS | [2708973](https://fdc.nal.usda.gov/food-details/2708973/nutrients) | manganeso, B5 |
| Pizza de queso | Pizza, cheese topping, regular crust, frozen, cooked | SR Legacy | [170317](https://fdc.nal.usda.gov/food-details/170317/nutrients) |  |
| Lasaña de queso | Lasagna, cheese, frozen, prepared | SR Legacy | [173333](https://fdc.nal.usda.gov/food-details/173333/nutrients) |  |
| Pasta en salsa de tomate | Pasta with tomato sauce, no meat, canned | SR Legacy | [172100](https://fdc.nal.usda.gov/food-details/172100/nutrients) |  |
| Salsa marinera | Sauce, pasta, spaghetti/marinara, ready-to-serve | SR Legacy | [171192](https://fdc.nal.usda.gov/food-details/171192/nutrients) |  |
| Pesto | Sauce, pesto, ready-to-serve, refrigerated | SR Legacy | [171579](https://fdc.nal.usda.gov/food-details/171579/nutrients) | selenio, D, folato, B12 |
| Croissant (cruasán) | Croissants, butter | SR Legacy | [174987](https://fdc.nal.usda.gov/food-details/174987/nutrients) |  |
| Pan de centeno | Bread, rye | SR Legacy | [172684](https://fdc.nal.usda.gov/food-details/172684/nutrients) |  |
| Bagel | Bagels, plain, enriched, with calcium propionate (includes onion, poppy, sesame) | SR Legacy | [174899](https://fdc.nal.usda.gov/food-details/174899/nutrients) |  |
| Chucrut | Sauerkraut, canned, solids and liquids | SR Legacy | [169279](https://fdc.nal.usda.gov/food-details/169279/nutrients) |  |
| Salchicha bratwurst | Bratwurst, pork, cooked | SR Legacy | [171620](https://fdc.nal.usda.gov/food-details/171620/nutrients) |  |
| Gazpacho | Soup, gazpacho | FNDDS | [2710106](https://fdc.nal.usda.gov/food-details/2710106/nutrients) | manganeso, B5 |
| Queso brie | Cheese, brie | SR Legacy | [172177](https://fdc.nal.usda.gov/food-details/172177/nutrients) |  |
| Queso azul | Cheese, blue | SR Legacy | [172175](https://fdc.nal.usda.gov/food-details/172175/nutrients) |  |
| Queso suizo | Cheese, swiss | SR Legacy | [171251](https://fdc.nal.usda.gov/food-details/171251/nutrients) |  |
| Queso feta | Cheese, feta | SR Legacy | [173420](https://fdc.nal.usda.gov/food-details/173420/nutrients) |  |
| Queso provolone | Cheese, provolone | SR Legacy | [170850](https://fdc.nal.usda.gov/food-details/170850/nutrients) |  |
| Queso de cabra fresco | Cheese, goat, soft type | SR Legacy | [173435](https://fdc.nal.usda.gov/food-details/173435/nutrients) |  |
| Leche de cabra | Milk, goat, fluid, with added vitamin D | SR Legacy | [171278](https://fdc.nal.usda.gov/food-details/171278/nutrients) |  |
| Aceitunas negras | Olives, ripe, canned (small-extra large) | SR Legacy | [169094](https://fdc.nal.usda.gov/food-details/169094/nutrients) |  |
| Aceitunas verdes | Olives, pickled, canned or bottled, green | SR Legacy | [169096](https://fdc.nal.usda.gov/food-details/169096/nutrients) | manganeso |
| Anchoas en aceite | Fish, anchovy, european, canned in oil, drained solids | SR Legacy | [174183](https://fdc.nal.usda.gov/food-details/174183/nutrients) |  |
| Caballa cocida | Fish, mackerel, Atlantic, cooked, dry heat | SR Legacy | [175120](https://fdc.nal.usda.gov/food-details/175120/nutrients) | D, E, K |
| Bacalao fresco cocido | Fish, cod, Atlantic, cooked, dry heat | SR Legacy | [171956](https://fdc.nal.usda.gov/food-details/171956/nutrients) |  |
| Salmón crudo | Fish, salmon, Atlantic, farmed, raw | SR Legacy | [175167](https://fdc.nal.usda.gov/food-details/175167/nutrients) |  |
| Salmón ahumado | Fish, salmon, chinook, smoked | SR Legacy | [173687](https://fdc.nal.usda.gov/food-details/173687/nutrients) |  |
| Atún fresco crudo | Fish, tuna, fresh, yellowfin, raw | SR Legacy | [175159](https://fdc.nal.usda.gov/food-details/175159/nutrients) |  |
| Ostras crudas | Mollusks, oyster, eastern, wild, raw | SR Legacy | [171978](https://fdc.nal.usda.gov/food-details/171978/nutrients) |  |
| Ternera asada | Veal, leg (top round), separable lean only, cooked, roasted | SR Legacy | [173822](https://fdc.nal.usda.gov/food-details/173822/nutrients) | D, K |
| Pato asado | Duck, domesticated, meat only, cooked, roasted | SR Legacy | [172411](https://fdc.nal.usda.gov/food-details/172411/nutrients) |  |
| Pavo molido cocido | Turkey, Ground, cooked | SR Legacy | [171506](https://fdc.nal.usda.gov/food-details/171506/nutrients) |  |
| Yema de huevo | Egg, yolk, raw, fresh | SR Legacy | [172184](https://fdc.nal.usda.gov/food-details/172184/nutrients) |  |
| Tortilla de huevo (omelet) | Egg, whole, cooked, omelet | SR Legacy | [172185](https://fdc.nal.usda.gov/food-details/172185/nutrients) |  |
| Hamburguesa sencilla | Fast foods, hamburger; single, regular patty; plain | SR Legacy | [170693](https://fdc.nal.usda.gov/food-details/170693/nutrients) |  |
| Hamburguesa con queso | Fast foods, cheeseburger; single, regular patty; plain | SR Legacy | [170690](https://fdc.nal.usda.gov/food-details/170690/nutrients) |  |
| Perro caliente | Hot dog, NFS | FNDDS | [2706166](https://fdc.nal.usda.gov/food-details/2706166/nutrients) | manganeso, B5 |
| Pollo frito apanado | Fast Foods, Fried Chicken, Breast, meat and skin and breading | SR Legacy | [170756](https://fdc.nal.usda.gov/food-details/170756/nutrients) |  |
| Panqueques | Pancakes, plain, prepared from recipe | SR Legacy | [175009](https://fdc.nal.usda.gov/food-details/175009/nutrients) | D, E, K |
| Waffles | Waffles, plain, prepared from recipe | SR Legacy | [175039](https://fdc.nal.usda.gov/food-details/175039/nutrients) | D, E, K |
| Macarrones con queso | Macaroni and Cheese, canned entree | SR Legacy | [173325](https://fdc.nal.usda.gov/food-details/173325/nutrients) |  |
| Chili con carne | Chili con carne with beans, canned entree | SR Legacy | [172097](https://fdc.nal.usda.gov/food-details/172097/nutrients) |  |
| Sopa de pollo con fideos | Soup, chicken noodle, canned, prepared with equal volume water | SR Legacy | [172909](https://fdc.nal.usda.gov/food-details/172909/nutrients) |  |
| Crema de tomate | Soup, tomato, canned, prepared with equal volume water, commercial | SR Legacy | [171176](https://fdc.nal.usda.gov/food-details/171176/nutrients) | B5 |
| Ensalada de papa | Potato salad with egg | SR Legacy | [173343](https://fdc.nal.usda.gov/food-details/173343/nutrients) |  |
| Ensalada César | Caesar salad, with romaine, no dressing | FNDDS | [2709591](https://fdc.nal.usda.gov/food-details/2709591/nutrients) | manganeso, B5 |
| Pastel de manzana | Pie, apple, commercially prepared, enriched flour | SR Legacy | [175011](https://fdc.nal.usda.gov/food-details/175011/nutrients) |  |
| Brownie | Cookies, brownies, commercially prepared | SR Legacy | [172713](https://fdc.nal.usda.gov/food-details/172713/nutrients) |  |
| Galletas con chispas de chocolate | Cookies, chocolate chip, commercially prepared, regular, higher fat, enriched | SR Legacy | [172716](https://fdc.nal.usda.gov/food-details/172716/nutrients) | B5 |
| Torta de chocolate | Cake, chocolate, prepared from recipe without frosting | SR Legacy | [172697](https://fdc.nal.usda.gov/food-details/172697/nutrients) | A, D, E, K |
| Torta de queso (cheesecake) | Cake, cheesecake, commercially prepared | SR Legacy | [172711](https://fdc.nal.usda.gov/food-details/172711/nutrients) |  |
| Gelatina | Gelatin desserts, dry mix, prepared with water | SR Legacy | [169596](https://fdc.nal.usda.gov/food-details/169596/nutrients) |  |
| Jarabe de arce | Syrups, maple | SR Legacy | [169661](https://fdc.nal.usda.gov/food-details/169661/nutrients) |  |
| Hojuelas de maíz (corn flakes) | Cereals ready-to-eat, RALSTON Corn Flakes | SR Legacy | [174648](https://fdc.nal.usda.gov/food-details/174648/nutrients) | folato |
| Bebida de almendras sin azúcar | Beverages, almond milk, unsweetened, shelf stable | SR Legacy | [174832](https://fdc.nal.usda.gov/food-details/174832/nutrients) |  |
| Bebida de soya | Soymilk, original and vanilla, with added calcium, vitamins A and D | SR Legacy | [172456](https://fdc.nal.usda.gov/food-details/172456/nutrients) |  |
| Bebida de avena | Oat milk | FNDDS | [2705412](https://fdc.nal.usda.gov/food-details/2705412/nutrients) | manganeso, B5 |
| Jugo de manzana | Apple juice, canned or bottled, unsweetened, without added ascorbic acid | SR Legacy | [173933](https://fdc.nal.usda.gov/food-details/173933/nutrients) |  |
| Vino tinto | Alcoholic beverage, wine, table, red | SR Legacy | [173190](https://fdc.nal.usda.gov/food-details/173190/nutrients) |  |
| Vino blanco | Alcoholic beverage, wine, table, white | SR Legacy | [174837](https://fdc.nal.usda.gov/food-details/174837/nutrients) |  |
| Licor destilado 40% (ron, vodka, whisky) | Alcoholic beverage, distilled, all (gin, rum, vodka, whiskey) 80 proof | SR Legacy | [174815](https://fdc.nal.usda.gov/food-details/174815/nutrients) |  |
| Café expreso | Beverages, coffee, brewed, espresso, restaurant-prepared | SR Legacy | [171891](https://fdc.nal.usda.gov/food-details/171891/nutrients) |  |
| Té verde | Beverages, tea, green, brewed, regular | SR Legacy | [171917](https://fdc.nal.usda.gov/food-details/171917/nutrients) | B5 |
| Fideos de arroz cocidos | Rice noodles, cooked | SR Legacy | [168914](https://fdc.nal.usda.gov/food-details/168914/nutrients) |  |
| Ramen instantáneo (seco) | Soup, ramen noodle, any flavor, dry | SR Legacy | [171177](https://fdc.nal.usda.gov/food-details/171177/nutrients) |  |
| Arroz frito (chino) | Rice, fried, with chicken | FNDDS | [2708953](https://fdc.nal.usda.gov/food-details/2708953/nutrients) | manganeso, B5 |
| Sopa de miso | Soup, miso or tofu | FNDDS | [2707455](https://fdc.nal.usda.gov/food-details/2707455/nutrients) | manganeso, B5 |
| Tofu suave | Tofu, raw, regular, prepared with calcium sulfate | SR Legacy | [172476](https://fdc.nal.usda.gov/food-details/172476/nutrients) | A |
| Edamame | Edamame, frozen, prepared | SR Legacy | [168411](https://fdc.nal.usda.gov/food-details/168411/nutrients) |  |
| Alga nori | Seaweed, laver, raw | SR Legacy | [168458](https://fdc.nal.usda.gov/food-details/168458/nutrients) |  |
| Repollo chino (bok choy) | Cabbage, chinese (pak-choi), raw | SR Legacy | [170390](https://fdc.nal.usda.gov/food-details/170390/nutrients) |  |
| Hongos shiitake | Mushrooms, shiitake, raw | SR Legacy | [169242](https://fdc.nal.usda.gov/food-details/169242/nutrients) | A, C, E, K, B12 |
| Jengibre | Ginger root, raw | SR Legacy | [169231](https://fdc.nal.usda.gov/food-details/169231/nutrients) |  |
| Cúrcuma | Spices, turmeric, ground | SR Legacy | [172231](https://fdc.nal.usda.gov/food-details/172231/nutrients) |  |
| Curry en polvo | Spices, curry powder | SR Legacy | [170924](https://fdc.nal.usda.gov/food-details/170924/nutrients) |  |
| Salsa de soya | Soy sauce made from soy and wheat (shoyu) | SR Legacy | [174277](https://fdc.nal.usda.gov/food-details/174277/nutrients) |  |
| Salsa teriyaki | Sauce, teriyaki, ready-to-serve | SR Legacy | [171167](https://fdc.nal.usda.gov/food-details/171167/nutrients) |  |
| Aceite de ajonjolí | Oil, sesame, salad or cooking | SR Legacy | [171016](https://fdc.nal.usda.gov/food-details/171016/nutrients) | manganeso |
| Aceite de coco | Oil, coconut | SR Legacy | [171412](https://fdc.nal.usda.gov/food-details/171412/nutrients) |  |
| Aceite de maíz | Oil, corn, industrial and retail, all purpose salad or cooking | SR Legacy | [171029](https://fdc.nal.usda.gov/food-details/171029/nutrients) | manganeso |
| Ghee (mantequilla clarificada) | Butter oil, anhydrous | SR Legacy | [173412](https://fdc.nal.usda.gov/food-details/173412/nutrients) |  |
| Lichi | Litchis, raw | SR Legacy | [169086](https://fdc.nal.usda.gov/food-details/169086/nutrients) | B5 |
| Granada | Pomegranates, raw | SR Legacy | [169134](https://fdc.nal.usda.gov/food-details/169134/nutrients) |  |
| Kiwi | Kiwifruit, green, raw | SR Legacy | [168153](https://fdc.nal.usda.gov/food-details/168153/nutrients) |  |
| Dátiles | Dates, medjool | SR Legacy | [168191](https://fdc.nal.usda.gov/food-details/168191/nutrients) | selenio, E, B12 |
| Higos frescos | Figs, raw | SR Legacy | [173021](https://fdc.nal.usda.gov/food-details/173021/nutrients) |  |
| Albaricoque | Apricots, raw | SR Legacy | [171697](https://fdc.nal.usda.gov/food-details/171697/nutrients) |  |
| Uvas pasas | Raisins, dark, seedless (Includes foods for USDA's Food Distribution Program) | SR Legacy | [168165](https://fdc.nal.usda.gov/food-details/168165/nutrients) | B5 |
| Ciruelas pasas | Plums, dried (prunes), uncooked | SR Legacy | [168162](https://fdc.nal.usda.gov/food-details/168162/nutrients) |  |
| Cerezas | Cherries, sweet, raw | SR Legacy | [171719](https://fdc.nal.usda.gov/food-details/171719/nutrients) |  |
| Hummus | Hummus, commercial | SR Legacy | [174289](https://fdc.nal.usda.gov/food-details/174289/nutrients) |  |
| Falafel | Falafel, home-prepared | SR Legacy | [172455](https://fdc.nal.usda.gov/food-details/172455/nutrients) | E, K |
| Tabulé | Tabbouleh | FNDDS | [2709131](https://fdc.nal.usda.gov/food-details/2709131/nutrients) | manganeso, B5 |
| Pan árabe (pita) | Bread, pita, white, enriched | SR Legacy | [174915](https://fdc.nal.usda.gov/food-details/174915/nutrients) |  |
| Cuscús cocido | Couscous, cooked | SR Legacy | [169700](https://fdc.nal.usda.gov/food-details/169700/nutrients) |  |
| Trigo bulgur cocido | Bulgur, cooked | SR Legacy | [170287](https://fdc.nal.usda.gov/food-details/170287/nutrients) |  |
| Cebada perlada cocida | Barley, pearled, cooked | SR Legacy | [170285](https://fdc.nal.usda.gov/food-details/170285/nutrients) |  |
| Mijo cocido | Millet, cooked | SR Legacy | [168871](https://fdc.nal.usda.gov/food-details/168871/nutrients) |  |
| Tef cocido | Teff, cooked | SR Legacy | [168918](https://fdc.nal.usda.gov/food-details/168918/nutrients) | selenio, C, D, E, K, B5 |
| Tahini (pasta de ajonjolí) | Seeds, sesame butter, tahini, from roasted and toasted kernels (most common type) | SR Legacy | [170189](https://fdc.nal.usda.gov/food-details/170189/nutrients) |  |
| Semillas de girasol | Seeds, sunflower seed kernels, dried | SR Legacy | [170562](https://fdc.nal.usda.gov/food-details/170562/nutrients) |  |
| Semillas de ahuyama | Seeds, pumpkin and squash seed kernels, dried | SR Legacy | [170556](https://fdc.nal.usda.gov/food-details/170556/nutrients) |  |
| Linaza | Seeds, flaxseed | SR Legacy | [169414](https://fdc.nal.usda.gov/food-details/169414/nutrients) |  |
| Nueces de macadamia | Nuts, macadamia nuts, raw | SR Legacy | [170178](https://fdc.nal.usda.gov/food-details/170178/nutrients) | K |
| Avellanas | Nuts, hazelnuts or filberts | SR Legacy | [170581](https://fdc.nal.usda.gov/food-details/170581/nutrients) |  |
| Nueces pecanas | Nuts, pecans | SR Legacy | [170182](https://fdc.nal.usda.gov/food-details/170182/nutrients) |  |
| Lentejas rojas crudas | Lentils, pink or red, raw | SR Legacy | [174284](https://fdc.nal.usda.gov/food-details/174284/nutrients) | E, K |
| Yogur griego entero | Yogurt, Greek, plain, whole milk | SR Legacy | [171304](https://fdc.nal.usda.gov/food-details/171304/nutrients) |  |
| Queso paneer | Cheese, paneer | FNDDS | [2705740](https://fdc.nal.usda.gov/food-details/2705740/nutrients) | manganeso, B5 |
| Quimbombó (okra) | Okra, raw | SR Legacy | [169260](https://fdc.nal.usda.gov/food-details/169260/nutrients) |  |
| Espárragos | Asparagus, raw | SR Legacy | [168389](https://fdc.nal.usda.gov/food-details/168389/nutrients) |  |
| Col rizada (kale) | Kale, raw | SR Legacy | [168421](https://fdc.nal.usda.gov/food-details/168421/nutrients) |  |
| Rúgula | Arugula, raw | SR Legacy | [169387](https://fdc.nal.usda.gov/food-details/169387/nutrients) |  |
| Puré de papa | Potatoes, mashed, home-prepared, whole milk and butter added | SR Legacy | [168555](https://fdc.nal.usda.gov/food-details/168555/nutrients) |  |
| Albahaca fresca | Basil, fresh | SR Legacy | [172232](https://fdc.nal.usda.gov/food-details/172232/nutrients) |  |
| Hierbabuena | Spearmint, fresh | SR Legacy | [173475](https://fdc.nal.usda.gov/food-details/173475/nutrients) | selenio, E, K |
| Helado de chocolate | Ice creams, chocolate | SR Legacy | [168809](https://fdc.nal.usda.gov/food-details/168809/nutrients) |  |
| Barra de granola | Snacks, granola bars, hard, plain | SR Legacy | [167542](https://fdc.nal.usda.gov/food-details/167542/nutrients) |  |
