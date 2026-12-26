# Changelog — Battery

Le format suit [Keep a Changelog](https://keepachangelog.com/fr/1.1.0/).
Ce dépôt est un **workspace** : il ne contient aucun algorithme, seulement le
jeu de versions des librairies filles et la façade qui les câble.

## [0.1.0] — 2026-12-26

### Ajouté

- **Workspace à sous-modules** (`.gitmodules`) épinglant cinq librairies :
  - `CoulombsAh` **v3.1.0** — intégrateur pur (compte, ne modélise rien)
  - `BatteryModels` **v2.3.0** — modèle physique, 18 modules, polarisation
    AFFRLS unique
  - `BatteryKalman` **v2.4.1** — garde croisée sur la capacité publiée,
    `setCapacity()`
  - `BatteryLifePredictor` **v1.5.0** — `setWearInit()`, header auto-suffisant
  - `BatteryFusion` **v1.1.0** — `EstimateArbiter` + `sigmaFloorRel`
- **Dépendances externes** (aucune n'est un sous-module ; dossiers locaux dans
  `_GitHub/`) :
  - `Statistiques-Arduino` **v1.0.0** — **requise** par `BatteryFusion.h`,
    déclarée en `lib_deps` dans l'exemple ;
  - `Persistance` **v1.0.1** — **optionnelle** : sauvegarde des états
    (EEPROM / FRAM / LittleFS). Aucune des cinq librairies ne l'inclut
    (CoulombsAh l'a retirée en 3.1.0) ; la façade ne persiste rien.
- **Graphe de dépendances** (celui du code, pas des `library.json` qui sont tous
  `"dependencies": {}`) :

  | Librairie | Version | Dépend de |
  |---|---|---|
  | BatteryModels | 2.3.0 | — |
  | CoulombsAh | 3.1.0 | — (ne dépend **plus** de Persistance) |
  | BatteryKalman | 2.4.1 | BatteryModels, CoulombsAh |
  | BatteryLifePredictor | 1.5.0 | BatteryModels, BatteryKalman |
  | BatteryFusion | 1.1.0 | Statistiques-Arduino |
- **Façade `src/Battery.h`** (hors sous-module, versionnée ici) :
  - classe `Battery` : `begin()`, `update(V, I, T, dt_s)`, `setEfficiency()`,
    `setMeasuredCapacity()`, accesseurs SoC / capacité / SOH / usure / EOL /
    état de charge / phase d'apprentissage ;
  - câblage imposé : η sur le **courant** → intégration `Ah_GD` →
    `BatteryKalman::update()` (delta en µC entiers) → `BatteryLifePredictor` →
    `EstimateArbiter` ;
  - garde de versions : `batteryVersions()` et `batteryVersionsMatch()`
    comparent les versions compilées aux constantes `BATTERY_PIN_*` ;
  - RAM mesurée : `sizeof(Battery)` = 2744 o sur ESP8266.
- **Exemple** `examples/BasicBattery/` compilable par `pio run` contre le dépôt
  tel quel (vérifié : SUCCESS, RAM 32 924 o, Flash 303 603 o sur d1_mini).
  `Statistiques-Arduino` y est déclarée en `lib_deps` (seul téléchargement).

### Notes de conception

- La capacité **nominale** n'entre pas dans l'arbitrage : c'est une valeur de
  plaque, pas une mesure de l'état actuel.
- `update()` **doit** alimenter `Ah_GD` avant `BatteryKalman::update()` :
  celui-ci calcule `dAh` par différence de `getNetMicroCoulombs()`.
- Aucune persistance : les états restent accessibles (`socData()`,
  `kalmanState()`, `life().getState()`, `coulomb()`).
- Le modèle de **gazage** (loi PVsyst) n'est pas dans la façade : η est constant
  par direction.

### Connu

- `CoulombsAh` 3.1.0 ne déclare que `espressif8266` dans son `library.json` :
  en `lib_compat_mode = strict`, la façade est donc limitée à cette plateforme
  tant que les autres ne sont pas déclarées.
- Avertissement de compilation amont (sans effet) :
  `BatteryKalman.h:1643: unused variable 'dt_h'`.
- Portabilité mesurée (PlatformIO 6.1.19) : ESP8266 ✅ tel quel ; ESP32 ✅ avec
  `lib_compat_mode = off` (ou la liste `platforms` corrigée dans CoulombsAh) ;
  RP2040 `pico` ✅ et RP2350 `rpipico2` ✅ (plateforme
  `maxgerhardt/platform-raspberrypi`) avec les deux correctifs CoulombsAh ;
  **STM32 `bluepill_f103c8` ✅** (4 796 o RAM, 49 664 o flash — 75,8 % des 64 Ko),
  **SAMD21 `zero` ✅** (6 572 o RAM, 59 824 o flash) et **Teensy 4.0 ✅**
  (16 640 o de variables, 63 440 o de code) avec les mêmes correctifs ;
  AVR Mega 2560 ✅ après correction de `Serial.printf` dans
  `CoulombsAh::printDebug()` ; **Uno ❌** (4 250 o RAM pour 2 048, 52 Ko flash
  pour 32 Ko). Détail et correctifs dans le README, section « Plateformes ».
- Le cœur **arduino-mbed** (plateforme `raspberrypi` officielle), **libmaple**
  (STM32) et **ArduinoCore-samd** n'ont pas `Serial.printf` : même blocage qu'en
  AVR — seule la branche ESP (ESP8266/ESP32) expose cette API.

### Modifié

- `examples/BasicBattery/BasicBattery.ino` : n'utilise plus `Serial.printf`
  (absent sur AVR) mais `Serial.print`/`println` — l'exemple devient portable.
- `README.md` : sections « Plateformes » (mesures + correctifs CoulombsAh),
  « Démarrer un projet PlatformIO » (lib_deps, récupération de la façade,
  `platformio.ini` minimal vérifié) et « Récapitulatif — fiche technique ».

### Fichiers PlatformIO

- `platformio.ini` (racine) : harnais de compilation du workspace
  (`src_dir = examples/BasicBattery`, `lib_extra_dirs = .`,
  `lib_compat_mode = strict`). `pio run` → **SUCCESS** sur `d1_mini`. Les envs
  `esp32dev`, `pico` et `megaatmega2560` sont présentes mais **commentées** :
  elles échouent encore sur les deux points CoulombsAh (voir « Plateformes »).
- `lib_deps.ini` (racine) : catalogue des six pins (5 briques + Statistiques),
  + Persistance en commentaire. Même forme que `_INCLUDE_/Arduino/lib_deps.ini`
  (pas de section `[env]`, donc à recopier et non à inclure par `extra_configs`).
