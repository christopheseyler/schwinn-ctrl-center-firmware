# Firmware — console Schwinn 800IC (ex-IC8)

Projet PlatformIO pour la carte **Waveshare ESP32-S3-Touch-LCD-3.5** (ST7796 + FT6336), montée **en portrait** (320 × 480), port USB-A de recharge en haut.

| Composant | Version |
|---|---|
| Plateforme | pioarduino (Arduino-ESP32 3.3.x) |
| Interface | LVGL 9.6.0 + LovyanGFX 1.3.0 |
| Bluetooth | NimBLE-Arduino 2.5.2 |

## Organisation

```
lib/ic800_core/src/     cœur portable, sans Arduino, testé sur PC
  cadence, intensity, power_model, ride_metrics, ble_protocol   (capteurs, puissance, trames BLE)
  workout, workouts_builtin   programmes d'entraînement et leur déroulement (consignes, % dans la plage)
  session                     séance : prêt -> en cours <-> pause -> terminée, historiques (cadence, intensité, FC)
  profile                     profil, FC max, kcal (Keytel avec la FC, sinon travail mécanique)
  format, version             textes affichés, comparaison de versions (OTA)
src/app/                application
  live_data.h             instantané lu par l'interface + commandes UiCommand
  app_model.*             cœur de l'application sans matériel (partagé avec le simulateur)
  esp_app.*, esp_services.*   démarrage ESP32, tâches, services ; settings_store (NVS) ; sim_source
src/ui/                 interface LVGL (textes en anglais)
  ui.*, theme.*, text.*, widgets.*   navigation, charte, textes calés sur le PSD, éléments communs
  screens/                splash, accueil, RPM Session, Training, résumé, réglages
  design_tokens.h, images/, fonts/   générés depuis resources/ (ne pas modifier à la main)
src/board/              carte Waveshare : broches, LovyanGFX, écran + tactile + LVGL, rétroéclairage
src/ble/                serveur FTMS / CPS / CSC / FC et client ceinture cardio (NimBLE)
src/net/                Wi-Fi et mise à jour OTA depuis GitHub
include/                lv_conf.h, display_config.h (rotation), ota_config.h, fw_version.h
resources/              charte graphique Screens.psd et polices (Digit, HemiHead)
tools/                  psd_export.py, gen_fonts.ps1, ui_compare.py, ui_sim/, version.py, calibration
docs/ui/                maquettes exportées du PSD et captures du simulateur
```

## Écrans

- **Splash** « Schwinn IC8 », comme dans le PSD, puis **Home** : Start RPM Session, Training Session, Settings.
- **RPM Session** :
  - écran prêt avec START ;
  - écran de séance conforme au PSD : durée, cadence, intensité 0–100 %, FC (si capteur), kcal ;
  - valeurs en afficheur à segments (`SegmentLabel`) : cases fixes, « 8 » éteints en gris sous les chiffres blancs ;
  - balayage vers le bas : volet Pause / Play et Stop, à maintenir 4 s (arc animé) ; balayage vers le haut pour refermer ;
  - résumé en fin de séance.
- **Training Session** :
  - 8 programmes intégrés (`workouts_builtin.cpp`) ;
  - détail avec le profil des blocs ;
  - écran en cours : bloc, compte à rebours, consignes en vert / bleu / orange, 3-2-1 avec flash, Skip dans le volet ;
  - résumé avec le % de temps dans la plage.
- **Settings** (barre d'icônes du PSD) :
  - Profile : genre, poids, taille, âge, FC max, FTP, luminosité, veille ;
  - Bluetooth : ceinture cardio, appareils connectés (3 au plus, 2 avec une ceinture appairée : limite de la pile NimBLE de l'Arduino), services et données envoyées ;
  - Network : Wi-Fi ;
  - Calibration : assistant de l'intensité, paramètres du vélo, diagnostic des capteurs ;
  - Update : OTA, état du système.

Les écrans qui ne sont pas encore dessinés dans le PSD (accueil, entraînement, résumé, contenu des réglages) ont une mise en page provisoire dans le style de la charte.

## Charte graphique

`resources/Screens.psd` est la référence. Après chaque modification du PSD ou des polices :

```powershell
& "C:\Program Files\KiCad\10.0\bin\python.exe" -I tools/psd_export.py
```

```powershell
powershell -ExecutionPolicy Bypass -File tools\gen_fonts.ps1
```

- `psd_export.py` exporte chaque écran en PNG (`docs/ui/maquettes/`), génère `src/ui/design_tokens.h` (position, taille, couleur et police de chaque calque), les icônes en masques A8 avec leur halo (`src/ui/images/`), et signale les polices manquantes.
- `gen_fonts.ps1` convertit Digit et HemiHead pour LVGL (lv_font_conv, Node.js), en calant les tailles sur Photoshop (hauteur des chiffres et capitales mesurée dans le PSD).
- Les textes sont placés par `TokenLabel` (`src/ui/text.h`) sur les boîtes du PSD : encre réelle des glyphes, espacement des lettres calé sur la largeur de la maquette.

## Simulateur d'interface (PC)

```powershell
powershell -ExecutionPolicy Bypass -File tools\ui_sim\run_ui_sim.ps1
```

```powershell
& "C:\Program Files\KiCad\10.0\bin\python.exe" -I tools/ui_compare.py
```

- Le simulateur compile LVGL, l'interface et `AppModel` avec MSVC, et joue des scénarios scriptés : touchers, balayages, maintien du Stop, capteurs simulés.
- Il écrit une capture PNG par étape dans `docs/ui/`. Il faut Visual Studio Build Tools et les sources LVGL de `.pio/libdeps` (un `pio run` suffit).
- `ui_compare.py` mesure chaque texte du splash et de l'écran de séance contre le PSD : tolérance ±2 px, écarts connus listés dans le script. Il écrit aussi `docs/ui/compare_*.png` (maquette | capture | différence).

## Mise à jour OTA

- La console vérifie les **GitHub Releases** du dépôt public (onglet Update, et une fois au démarrage si l'option est cochée).
- Elle compare la version publiée à la sienne (SemVer), télécharge `firmware.bin`, contrôle son SHA-256 (champ `digest` de l'asset ou `firmware.bin.sha256`), puis l'écrit dans la partition OTA libre et redémarre dessus.
- La nouvelle image n'est validée qu'une fois l'interface affichée. Sinon le bootloader revient à l'ancienne.
- Pas d'installation pendant une séance ni sans Wi-Fi.
- Publication : un tag `v*` déclenche `.github/workflows/release.yml` à la racine du dépôt. Le workflow lance les tests, compile avec la version du tag et le nom du dépôt (`OTA_GITHUB_REPO`), puis publie `firmware.bin`, `firmware.bin.sha256` et `firmware-factory.bin` (premier flash en USB).
- Une compilation locale n'a pas de dépôt configuré (`include/ota_config.h`).

## Commandes

```powershell
pio run -e waveshare35 -t upload
```

```powershell
pio device monitor
```

```powershell
powershell -ExecutionPolicy Bypass -File test\native\run_tests.ps1
```

```powershell
python -I tools/test_fit_power_model.py
```

## État

- ✅ Cœur logiciel : 61 tests sur PC (capteurs, puissance, BLE, entraînements, séance, profil, versions).
- ✅ Interface complète dans le simulateur, conforme au PSD pour le splash et l'écran de séance.
- ⏳ Sur la carte (phase 1) :
  - rotation de l'écran (`display_config.h`), `invert` / `rgb_order` et bornes du tactile (`src/board/lgfx_waveshare35.hpp`) ;
  - alimentation de l'écran par l'AXP2101 (rails par défaut supposés suffisants).
- ⏳ Capteurs réels : `IC800_SIM_SENSORS=1` dans `platformio.ini` tant que l'ISR du reed (IO47) et la lecture de l'AS5600 (IO38 / IO39) ne sont pas écrites.
- ⏳ Assistants de calibration de la puissance (phase 3).
