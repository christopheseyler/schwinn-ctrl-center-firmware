# Calibration de la puissance

## Principe

Le frein magnétique dissipe une puissance qui dépend de la position des aimants (capteur d'intensité) et de la vitesse du volant. Le firmware la calcule ainsi :

```
P = K × a(position, f) × f
```

- **f** : fréquence d'impulsions du capteur du volant (Hz) ;
- **a** : décélération libre du volant à cette position et à cette vitesse (Hz/s), mesurée par des essais de décélération ;
- **K** : un seul nombre (inertie du volant et constantes du capteur), ajusté sur une puissance de référence.

La table `a(position, f)` est indexée sur la **valeur brute** du capteur. Recalibrer l'intensité affichée (0–100 %) ne change donc pas la puissance.

Avant toute calibration, le firmware utilise une table **provisoire** (`src/model/power_table.h`) : 40 / 195 / 500 W à 90 rpm pour 0 / 50 / 100 %.

## Prérequis

- Intensité calibrée (desserré à fond / serré à fond) dans les réglages.
- Nombre d'impulsions par tour de pédalier renseigné (relevé de la phase 0). L'étape B le mesure aussi précisément.
- Pour l'étape B : le **câble en Y**, qui laisse la console d'origine branchée en parallèle de l'ESP32.

## Étape A — décélérations (≈ 30 min)

À faire pour **11 positions** (0, 10, 20 … 100 % d'intensité affichée), **2 essais** par position et **par sens d'approche** :

1. Placez le bouton sur la position :
   - **T** (en serrant) : partez d'une position plus desserrée et serrez jusqu'à la valeur ;
   - **L** (en desserrant) : partez d'une position plus serrée et desserrez jusqu'à la valeur.
2. Lancez l'essai sur l'écran, puis pédalez jusqu'à environ **110 rpm**. Aux fortes intensités, pédalez simplement le plus vite possible.
3. **Retirez les pieds** et laissez le volant ralentir jusqu'à ce que l'écran indique la fin de l'essai (vers 20 rpm).

> ⚠️ Le 800IC est à **pignon fixe** : les pédales continuent de tourner pendant la décélération. Posez les pieds hors de leur trajectoire (sur le cadre) et n'essayez pas de les rattraper.

Ordre conseillé : de 0 à 100 % en serrant (T), puis de 100 à 0 % en desserrant (L).

## Étape B — mise à l'échelle sur la console d'origine (≈ 15 min)

Console d'origine branchée via le câble en Y, aucune appli connectée à elle. L'ESP32 s'y connecte en Bluetooth (FTMS) et enregistre sa puissance, sa cadence et sa vitesse.

Faites une dizaine de **paliers d'1 minute** à cadence et intensité constantes. Les transitions sont écartées automatiquement. Par exemple :

| Intensité | Cadence |
|---|---|
| 0 % | 70 puis 100 rpm |
| 20 % | 90 rpm |
| 30 % | 60 rpm |
| 40 % | 100 rpm |
| 50 % | 80 rpm |
| 60 % | 70 rpm |
| 70 % | 90 rpm |
| 80 % | 60 rpm |
| 100 % | 50 rpm |

## Étape C — validation

- Une sortie **différente** de l'étape B, toujours en Y, pour comparer la puissance calculée à celle de la console position par position. Objectif : ±5 %.
- Une décélération à 50 % **après 45 min d'effort** pour mesurer la dérive thermique du frein. Une compensation n'est ajoutée que si l'écart dépasse 3 %.

## Ajustement

Les fichiers sont écrits par le firmware sur sa mémoire flash. Le module d'export (menu Calibration → Exporter, par USB) arrive avec la phase 3.

```powershell
python -I tools/fit_power_model.py fit coastdown.csv --steady steady.csv -o src/model/power_table.h
```

Le script écrit la nouvelle table dans `src/model/power_table.h` (à recompiler) et un rapport `rapport_calibration.md` à côté. Ce rapport contient :

- **les essais retenus ou ignorés** (un essai est ignoré au-delà de 15 % de résidu, par exemple si les pieds ont touché les pédales) ;
- **la répétabilité** : écart entre les deux essais d'une même position et d'un même sens, objectif < 3 % ;
- **l'effet du sens d'approche** : différence de freinage entre T et L à valeur brute égale. Elle est nulle si le capteur suit bien les aimants ; sinon le jeu vis ↔ capteur est mesuré ici ;
- **K, l'erreur moyenne et le biais par position** par rapport à la console ;
- **le nombre d'impulsions par tour de pédalier et la loi de vitesse** de la console.

Options :
- `--lag N` : différences prises sur N impulsions, si le volant porte N aimants inégalement espacés ;
- `--k` : fixe l'échelle sans étape B.

## Formats

`coastdown.csv` (une ligne par impulsion) :

```
run,raw,direction,t_us
1,3006.2,T,1000000
```

`steady.csv` (un échantillon par seconde ; les colonnes de référence peuvent être vides) :

```
t_ms,raw,pulse_hz,ref_power_w,ref_cadence_rpm,ref_speed_kmh
0,11000.4,5.3312,182,80,17.06
```

## Tests du script

```powershell
python -I tools/test_fit_power_model.py
```

Ces tests simulent un frein aux paramètres connus (44 décélérations avec bruit d'horodatage, paliers avec 2 % de bruit sur la référence). Ils vérifient que l'ajustement retrouve K à moins de 1 % et la puissance à moins de 2 % sur toute la grille.
