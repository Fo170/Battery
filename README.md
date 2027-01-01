# Battery

Workspace de **modélisation et d'estimation d'état de batterie** pour
Arduino / ESP8266, avec une **façade** qui allège le code appelant.

> Plateformes : voir [« Plateformes »](#plateformes) — l'ESP8266 marche tel
> quel, l'ESP32 demande une correction de `library.json` dans CoulombsAh, et
> l'AVR une correction de `printDebug()`. Le tout tient sur Mega 2560, pas sur
> Uno.

> Ce dépôt **n'est pas une librairie** : c'est un conteneur git qui rassemble
> des librairies sœurs (sous-modules), chacune avec son propre dépôt, sa propre
> version et son propre historique, **plus** un en-tête de façade
> (`src/Battery.h`) qui les câble.

Reprise de [Fo170/BatteryModelsAlgorithms](https://github.com/Fo170/BatteryModelsAlgorithms)
— même principe de sous-modules — à laquelle s'ajoute la façade. Toute
évolution d'une librairie fille se répercute **d'abord** ici (c'est ici que le
jeu de versions est déclaré), puis dans `BatteryModelsAlgorithms`.

## Contenu

| Librairie | Version | Rôle | Dépend de |
|---|---|---|---|
| `BatteryModels` | **2.17.3** | Modèles physiques : OCV (tables + cubique + **Shepherd**), Thévenin, thermique (Arrhenius + nœud interne), hystérésis (1 ou 2 états), 2ᵉ RC, gassing, Peukert/η, PNGV (SoC lisse), AFFRLS (`RlsIdentifier`), EKF d'état (`SocEkf`) | — |
| `CoulombsAh` | **3.1.2** | Intégrateur **pur** : comptage coulombs (C) et ampères-heures (Ah) à deux étages, compteurs bruts chargé/déchargé. **Ni** Peukert, **ni** η, **ni** SoC (politiques du projet) | — |
| `BatteryKalman` | **2.5.1** | Filtre de Kalman étendu 2D (capacité + vieillissement), phases Bootstrap → Tracking, `SegmentValidator`, garde croisée sur la capacité publiée, Peukert sur la conversion Ah→SoC, incertitude d'ancre **par technologie** | BatteryModels, CoulombsAh |
| `BatteryLifePredictor` | **1.6.1** | Prédiction de vie : usure calendaire + cycles (Rainflow), EFC, SOH, EOL, sulfatation, `setWearInit()`, accélération calendaire par technologie (SEI/PSoC/corrosion) | BatteryModels, BatteryKalman |
| `BatteryFusion` | **1.1.1** | Arbitrage d'estimations multiples : médiane + MAD, masque de dépendances, `sigmaFloorRel` | Statistiques-Arduino |

⚠️ Les dépendances indiquées sont celles du **code** (`#include` réels des
versions épinglées), pas celles des `library.json` : les cinq librairies
déclarent `"dependencies": {}` — voir ci-dessous.

Chaîne de dépendances (`A ──► B` = « A inclut B ») :

```
                          ┌────────────┐
                          │ CoulombsAh │
                          └─────┬──────┘
                                │
   BatteryModels ───────┬───────┴───────► BatteryKalman
          ▲             │                      ▲
          │             │                      │
          └─────────────┴──── BatteryLifePredictor
                         (inclut BatteryModels + BatteryKalman)

   BatteryFusion ──► Statistiques-Arduino  (externe, hors sous-module)
```

> Écart avec les tables plus anciennes : `CoulombsAh` **3.1.0** ne dépend plus
> de `Persistance` (dépendance retirée : le header n'inclut qu'`Arduino.h`), et
> `BatteryFusion` n'existait pas.

### Dépendances externes

Ni l'une ni l'autre n'est un sous-module de ce dépôt : chacune vit à côté, dans
`_GitHub/`.

| Librairie | Version | Statut | Pourquoi |
|---|---|---|---|
| [Fo170/Statistiques-Arduino](https://github.com/Fo170/Statistiques-Arduino) | **1.0.0** | **REQUISE** | `BatteryFusion.h` inclut `Statistiques.h` (médiane, MAD) |
| [Fo170/Persistance](https://github.com/Fo170/Persistance) | **1.0.1** | optionnelle | sauvegarde des états (EEPROM / FRAM / LittleFS) — **aucune** des cinq librairies ne l'inclut |

Dossiers locaux : `_GitHub/Statistiques-Arduino` et `_GitHub/Persistance`.

À fournir par le projet consommateur :

```ini
lib_deps =
    https://github.com/Fo170/Statistiques-Arduino@1.0.0
    ; optionnel, si le projet persiste les états :
    https://github.com/Fo170/Persistance@1.0.1
```

⚠️ **Aucune** des librairies filles ne déclare ses propres dépendances dans son
`library.json` (`"dependencies": {}`) : ce qui n'est pas un sous-module ici doit
être déclaré par le projet qui compile.

`Persistance` reste utile même si rien ne l'impose : la façade **ne persiste
rien**, elle expose seulement les états (`socData()`, `kalmanState()`,
`life().getState()`, `coulomb()`). Backends : `persistance_EEPROM.h`,
`persistance_FRAM.h` (via `FRAM_I2C_FM24CL16B`), `persistance_LittleFS.h`.

## Arborescence

```
Battery/
├── src/Battery.h          ← façade (hors sous-module, versionnée ici)
├── examples/BasicBattery/  exemple compilable (.ino + son platformio.ini)
├── platformio.ini         harnais : compile la façade + les 5 sous-modules
├── lib_deps.ini           catalogue des pins, à recopier dans un projet
├── CoulombsAh/            sous-module → Fo170/CoulombsAh        @ v3.1.2
├── BatteryModels/         sous-module → Fo170/BatteryModels     @ v2.17.3
├── BatteryKalman/         sous-module → Fo170/BatteryKalman     @ v2.5.1
├── BatteryLifePredictor/  sous-module → Fo170/BatteryLifePredictor @ v1.6.1
├── BatteryFusion/         sous-module → Fo170/BatteryFusion     @ v1.1.1
├── test/                  test natif de fumée (mock Arduino.h + smoke_battery)
├── .gitmodules  .gitignore  LICENSE
├── README.md
└── CHANGELOG.md
```

Les cinq pins sont les **derniers tags publiés** en amont (vérifié le 2026-12-26
par `git ls-remote --tags`).

## Cartographie des fichiers et formules clés

### Quel fichier fait quoi

| Fichier | Rôle | Ce qu'il contient |
|---|---|---|
| `src/Battery.h` | **façade** | `begin()`/`update()`, accesseurs (`soc()`, `socFused()`, `capacity()`, `soh()`…), le câblage des 5 briques et le **consensus SoC** |
| `BatteryModels/src/BatteryModelsCore.h` | socle commun | enums `TECH_*`, structs (`TechParams`, `OcvPoly`, `DetectionConfig`, `KalmanTuning`), interpolation OCV |
| `BatteryModels/src/BatteryModelPhy.h` | **modèle physique** | Thévenin 2-RC, hystérésis (1/2 états), gazage, nœud thermique, **Shepherd/Tremblay**, **PNGV** |
| `BatteryModels/src/tech/<Famille>.h` | comportement par chimie | `TECH_PARAMS_*` + `tech_<X>_*` (OCV, Peukert, SEI, ESR…) |
| `BatteryModels/src/tech/TechRegistry.h` | aiguillage | route chaque `tech` vers sa famille |
| `BatteryModels/src/SocEkf.h` | **EKF d'état SoC** | filtre d'ordre 3 sur `[SoC, V1, V2]` |
| `BatteryModels/src/RlsIdentifier.h` | **AFFRLS** | identification en ligne de `R0, R1, τ1` |
| `CoulombsAh/src/CoulombsAh.h` | **intégrateur pur** | compteur Ah/µC à deux étages (`Ah_GD`) |
| `BatteryKalman/src/BatteryKalman.h` | **EKF 2D** | `[C_hat, dC_dCycle]`, segments ancrés, garde croisée |
| `BatteryLifePredictor/src/BatteryLifePredictor.h` | **usure/SOH/EOL** | Miner + rainflow, calendaire (SEI/PSoC), sulfatation |
| `BatteryFusion/src/BatteryFusion.h` | **arbitre** | `EstimateArbiter` : médiane + MAD + masque de dépendances |

### Formules mathématiques clés

**Thévenin 2-RC** (`BatteryModelPhy.h`) :
```
V_terminal = OCV(SoC) + h + I·R0 + V1 + V2
Vk(t)      = Vk·e^(−Δt/τk) + Rk·(1 − e^(−Δt/τk))·I    (τk = Rk·Ck)
R0(T)      = R25 · exp( E_a/R · (1/T − 1/298) )        (Arrhenius si E_a_R > 0)
```

**Peukert** (`k_peukert`) : `C_eff(I) = C_nom · (I_ref/I)^(k−1)` — la capacité
effective chute quand le courant monte.

**Hystérésis** (`BatteryModelPhy.h`) :
```
1 état :  h → +h_max en charge, −h_max en décharge, τ = 1/γ
2 états : h = h_ch + h_dis,  h_ch ∈ [0,+M_ch], h_dis ∈ [−M_dis,0]
```

**Nœud thermique** : `C_th·dT/dt = I²·R_tot − (T − T_amb)/R_th`.

**PNGV** (capacité de bulk) : `C_b = C_nom·3600/ΔV_ocv`, `dV_cb/dt = −I/C_b`,
`SoC = 1 − V_cb/ΔV_ocv`.

**Shepherd/Tremblay** (OCV universel) :
`E_OCV(s) = E0 − K/s + A·exp(−B·C_nom·(1−s))`.

**Consensus (MAD)** (`BatteryFusion.h`) : médiane + MAD·1,4826 ; un estimateur
est outlier si `|v − médiane| > k·MAD·1,4826`. Facteur 1,4826 ≈ σ sur loi normale
(Rousseeuw & Croux 1993).

**EKF** (`SocEkf.h`) : prédiction coulomb `s ← s + I·Δt/(3600·C)`, correction
par `Vt = OCV(s) + I·R0 + V1 + V2`, gain `K = P·Hᵀ·(H·P·Hᵀ + R)⁻¹`.

## Récupérer le dépôt

```bash
git clone https://github.com/Fo170/Battery.git
cd Battery
git submodule update --init --recursive      # les cinq librairies filles
```

`git submodule status` affiche le commit épinglé de chacune (`(v2.17.3)` …).
Les dépendances externes (`Statistiques-Arduino`, `Persistance`) ne sont pas
récupérées par cette commande : voir « Dépendances externes » ci-dessus.

## Utiliser la façade

```cpp
#include <Battery.h>

// AGM, 6 cellules, 100 Ah. 4ᵉ paramètre = R interne en mΩ PAR CELLULE
// (0 = défaut de la technologie : 8 mΩ/cellule pour AGM, soit 48 mΩ le pack).
Battery batt(TECH_AGM, 6, 100.0f, 0.0f);

void setup() {
    batt.setEfficiency(0.90f, 1.00f);      // rendement faradique charge/décharge
    batt.begin();                          // capacité neuve connue → SOH calculé
}

void loop() {
    float dt_s = (millis() - t0) / 1000.0f; t0 = millis();
    if (!batt.update(tension_V, courant_A, temperature_C, dt_s)) return;  // rejeté

    Serial.printf("SoC=%.1f%%  C=%.2f Ah  SOH=%.1f%%  %s\n",
                  batt.soc(), batt.capacity(), batt.soh(), batt.chargeState());
}
```

Ce que fait `update()` — **dans cet ordre, qui est une contrainte** :

1. rendement faradique η appliqué au **courant**, puis intégration dans `Ah_GD` :
   `ΔC = I·η·Δt` ;
2. `BatteryKalman::update(V, I, T, dt_s)` — il lit le delta de `Ah_GD` en
   micro-coulombs **entiers** (exact) et en déduit SoC, capacité, cycles ;
3. `BatteryLifePredictor::update(V, I, T, dt_h)` — usure, SOH, EOL ;
4. `EstimateArbiter` — arbitrage des deux estimations de capacité (`C_hat`
   apprise / `C_wear` par usure), avec leur masque de dépendances.

### Accesseurs

| Méthode | Unité | Sens |
|---|---|---|
| `soc()` | % | SoC fusionné — la valeur à afficher |
| `socCoulomb()` / `socVoltage()` | % | les deux composantes |
| `socFused()` | % | consensus **dynamique** (médiane + MAD, confiances par qualité des paramètres) de `socCoulomb`/`socVoltage`/`pngvSoC` |
| `capacity()` | Ah | capacité réellement utilisée pour intégrer le SoC |
| `capacityLearned()` | Ah | `C_hat` apprise par segments |
| `capacityWear()` | Ah | capacité déduite de l'usure |
| `capacityEnergy()` | Ah | capacité par bilan énergétique (ΔWh/ΔSoC) |
| `capacityRelax()` | Ah | capacité par ancre de relaxation (repos → OCV) |
| `capacityFused()` | Ah | résultat de l'arbitre (lecture seule, ne pilote rien) |
| `soh()` / `wear()` | % / 0…1 | état de santé, usure totale |
| `remainingLifeYears()` / `daysToEOL()` | années / jours | < 0 = non calculable |
| `ahIntegrated()` / `ahAvailable()` | Ah | intégré net / restituable au régime courant |
| `chargeState()` / `learningPhase()` | — | « Float », « Discharge »… / phase Kalman |
| `chargeStage()` / `chargeStageId()` | — | phase de **charge modélisée** : `BULK`/`ABSORPTION`/`FLOAT` (plomb) ou `CC`/`CV` (lithium) |
| `thermalRisk()` | 0…1 | marge thermique du lithium (Li-ion 45→80 °C, **LTO 120→200 °C**) |
| `platingRisk()` | — | dépôt de lithium en charge (Li-ion/LFP sous 0 °C, **LTO sous −30 °C**) |
| `anchorUncertaintyPct()` | points de SoC | ce que vaut une ancre **OCV** maintenant : LFP 2,5 sur plateau / 0,3 en zone pentue, NiFe 15, sodium 10, OCV franche 1 |
| `seiRate()` | × | vitesse relative de croissance SEI (1,00 à 25 °C / 50 %) |
| `endOfCharge()` | — | fin de charge **nickel** (−ΔV / ΔT) |
| `overcharge()` / `overchargeCurrent()` | — / A | surcharge NiMH au-delà de C/10 |
| `anchorEmpty()` / `anchorFull()` | — | ancres de SoC **sans OCV** (NiFe, sodium) |
| `sohFromEsr()` / `esrFactor()` | % / × | SOH par **résistance** (lithium, supercap) |
| `setGassingModel()` / `isGassingModelOn()` | — | loi de gazage PVsyst (plomb) |
| `setMeasuredEsr(ohms)` | Ω | déclare l'ESR mesurée (batterie entière) |
| `model()`, `kalman()`, `coulomb()`, `life()`, `socData()`, `kalmanState()` | — | accès direct aux briques (persistance, réglages) |

### Vérifier les versions

Chaque librairie déclare sa version dans son propre header — **une seule source
de vérité par librairie** :

```cpp
#define __BATTERYMODELS_H_VERSION__          "2.17.3"   // BatteryModelsCore.h
#define __BATTERYKALMAN_H_VERSION__          "2.5.1"   // BatteryKalman.h
#define __BATTERYLIFEPREDICTOR_H_VERSION__   "1.6.1"   // BatteryLifePredictor.h
#define __COULOMBSAH_H_VERSION__             "3.1.2"   // CoulombsAh.h
#define __BATTERYFUSION_H_VERSION__          "1.1.1"   // BatteryFusion.h
#define __STATISTIQUES_H_VERSION__           "1.0.0"   // Statistiques.h (externe)
#define __BATTERY_H_VERSION__                "0.1.27"   // Battery.h (façade)
```

⚠️ `__COULOMBSAH_H_VERSION__` et non `__COULOMB_H_VERSION__` : ce dernier
appartenait à l'ancienne librairie `Coulomb.h`, séparée depuis CoulombsAh 3.1.0.

La façade les agrège — un projet hôte peut alimenter une page `/version` sans
recopier les numéros :

```cpp
BatteryVersions v = batteryVersions();   // chaînes compilées
bool ok = batteryVersionsMatch();        // exactement les versions épinglées ?
```

## Conventions

- **Signe** : `I > 0` = charge, `I < 0` = décharge ⇒
  `V_terminal = OCV + I·R0 + V1 + V2`.
- **Unités** : `R_int` / `R2` de `BatteryModels` en **mΩ par cellule** ;
  `R0` / `R1` de `RlsIdentifier` en **Ω batterie**.
- **OCV monotone croissant sur [0,1]** — l'inverse par bissection l'exige.
- **Pas de membre nommé `_P`, `_C`, `_r`, `_q`, `_x`** : macros du SDK ESP8266.
- Header-only, C++11, aucune allocation dynamique, aucun STL.
- Commentaires, README et CHANGELOG en **français**.

## Plateformes

Mesuré le 2026-12-26 (PlatformIO 6.1.19, `framework = arduino`) :

| Cible | Résultat | RAM | Flash | Ce qu'il faut pour que ça passe |
|---|---|---|---|---|
| ESP8266 `d1_mini` | ✅ **SUCCESS** | 32 816 / 81 920 (40 %) | 304 863 / 1 044 464 (29 %) | rien — c'est la cible de référence |
| ESP32 `esp32dev` | ✅ **SUCCESS** | 24 204 / 327 680 (7,4 %) | 299 753 / 1 310 720 (22,9 %) | rien depuis **CoulombsAh 3.1.1** |
| RP2040 `pico` | ✅ **SUCCESS** | 43 488 / 270 336 (16,1 %) | 4 634 / 2 097 152 (0,2 %) | rien depuis CoulombsAh 3.1.1 |
| RP2350 `rpipico2` | ✅ **SUCCESS**\* | 17 596 / 524 288 (3,4 %) | 66 344 / 4 190 208 (1,6 %) | board RP2350 = plateforme `maxgerhardt/platform-raspberrypi` (la `raspberrypi` officielle 1.20.0 n'a que `pico` et `nanorp2040connect`) |
| STM32 `bluepill_f103c8` | ✅ **SUCCESS** | 3 964 / 20 480 (19,4 %) | 50 740 / 65 536 (77,4 %) | rien depuis CoulombsAh 3.1.1 |
| SAMD21 `zero` (atmelsam) | ✅ **SUCCESS** | 5 740 / 32 768 (17,5 %) | 60 784 / 262 144 (23,2 %) | rien depuis **BatteryLifePredictor 1.5.1** (`atmelsam` manquant) |
| Teensy 4.0 `teensy40` | ✅ **SUCCESS** | 15 808 / 512 Ko RAM1 | 64 464 + 12 952 + 8 596 / 2 Mo | rien depuis CoulombsAh 3.1.1 |
| AVR `megaatmega2560` | ✅ **SUCCESS** | 3 531 / 8 192 (43 %) | 54 256 / 253 952 (21 %) | rien depuis CoulombsAh 3.1.1 |
| AVR `uno` (ATmega328) | ❌ ne rentre pas | ~3 500 / 2 048 (>100 %) | ~54 000 / 32 256 (>100 %) | rien à corriger : la RAM et la flash manquent |

Toutes ces cibles compilent désormais en **`lib_compat_mode = strict`**, sans
aucun contournement : les six `[env:*]` de `platformio.ini` sont actifs.

\* RP2350 mesuré avec la fourche de plateforme ; les autres avec les plateformes
officielles.

### Les deux corrections qui ont débloqué les plateformes (faites en v3.1.1)

**1. `CoulombsAh/library.json`** — seule librairie à ne déclarer qu'une plateforme.
En `lib_compat_mode = strict`, elle était **exclue** du graphe et la façade
échouait sur `#include "CoulombsAh.h"` (`No such file or directory`) :

```json
"platforms": ["espressif8266", "espressif32", "atmelsam", "teensy", "ststm32", "raspberrypi", "atmelavr"]
```

**2. `CoulombsAh.h` → `printDebug()` neutralisée** — `Serial.printf` est une API
ESP. Le corps d'une méthode membre est analysé même si elle n'est jamais
appelée, donc **l'inclusion seule échouait** sur AVR, arduino-mbed (RP2040),
libmaple (STM32) et ArduinoCore-samd (SAMD21). La section « Diagnostic » est
désormais **entre `/* … */`** : elle n'est plus compilée du tout.

```cpp
    /*
    void printDebug() const {
        Serial.println(F("--- CoulombsAh (deux etages, brut) ---"));
        Serial.printf("Ah charges    : %lld + %.9f = %.9f\n", /* … */);
        /* … */
    }
    */
```

⚠️ **`Ah_GD::printDebug()` n'existe plus** : un appelant doit retirer son appel
(connu à ce jour : `Coulometre/src/Ah_fct.h:150`, `gd.printDebug();`).

**3. (SAMD21 seulement) `BatteryLifePredictor/library.json`** — il lui manquait
`atmelsam` (six plateformes sur sept) → **v1.5.1** : `BatteryLifePredictor.h:
No such file or directory` sur `zero`.

> `Statistiques-Arduino` compile sur AVR avec deux avertissements
> `floating constant exceeds range of 'double'` (littéraux hors plage, sans
> effet ici).

## Architecture du modèle physique (v2.4.0 → v2.17.3)

Depuis la **v2.4.0**, `BatteryModels` est découpé en deux niveaux :

| Fichier | Contenu |
|---|---|
| `src/BatteryModelsCore.h` | enums, macros PROGMEM, `OcvPoly`, `DetectionConfig`, `KalmanTuning`, `TechParams` + **socle OCV partagé** : `battReadTableFloat`, `ocvTableInterp`, `ocvTableInterpInverse`, `ocvSocFromPoly`, `ocvFromSocPoly` |
| `src/tech/<Famille>.h` | tables OCV + `TECH_PARAMS_<TECH>` **et le comportement de la technologie** (`tech_<X>_*`) |
| `src/tech/TechRegistry.h` | `techParamsCopy()` **et l'aiguillage** : `techNominalVoltagePerCell`, `techUsesPoly`, `techOcvToSoc`, `techSocToOcv`, `techPeukertIref`, `techOcvReliable`, `techAutoDetect` |
| `src/BatteryModelPhy.h` | **modèle physique COMMUN** — plus aucun `switch (tech)` : Thévenin, 2ᵉ RC, hystérésis, gassing, Peukert, thermique, `detectChargeState`, `correctVoltageToOCV` |

Le fichier s'appelait `BatteryModel.h` jusqu'à la v2.3.0 ; il a été renommé
**`BatteryModelPhy.h`** en v2.4.0 (les includes de `BatteryModels.h` et de
`SocEkf.h` suivent). **Aucune formule n'a changé** : la sortie est identique au
bit près à la v2.3.0 pour les 20 technologies.

### Fonctions ajoutées par technologie

| Lot | Fichier | Fonctions |
|---|---|---|
| **a** (v2.4.0) | tous les `tech/*.h` | `_nominalVoltagePerCell`, `_ocvToSoc`, `_socToOcv`, `_peukertIref`, `_ocvReliable`, `_autoDetectMatch` / `_autoDetectPick` — extraites des `switch (tech)` de `BatteryModel.h` |
| **b** (v2.5.0) | `tech/Pb.h` | `tech_Pb_gassingThreshold(T)`, `tech_Pb_gasCurrent(V,T)`, `tech_Pb_chargeEfficiency(I,V,T,η_base)`, `tech_Pb_hysteresisMaxPerCell()`, `tech_Pb_hysteresisGammaPerS()` |
| **b** | `tech/NiMh.h`, `tech/NiCd.h` | `tech_NiMh_endOfCharge(dVdt, dTdt)`, `tech_NiCd_endOfCharge(dVdt, dTdt)` |
| **c** (v2.6.0) | `tech/LiFePO4.h` | `tech_LiFePO4_plateauConfidence(V)`, `tech_LiFePO4_platingRisk(T, I)` |
| **c** | `tech/LiIon.h` | `tech_LiIon_thermalRunawayRisk(T)`, `tech_LiIon_cccvPhase(V, I, v_abs, i_tail)`, `tech_LiIon_seiRate(T, SoC)` |
| **c** | `tech/NiFe.h`, `tech/Sodium.h` | `tech_NiFe_ocvAnchorUncertaintyPct()` (15), `tech_Sodium_ocvAnchorUncertaintyPct()` (10) |
| **c** | `tech/Supercap.h` | `tech_Supercap_selfDischargePctPerDay(T)`, `tech_Supercap_esrAgingFactor(T, cycles)` |
| **Plomb** (v2.7.0) | `tech/Pb.h` | `tech_Pb_chargeStage(V, I, v_float, v_abs, i_float_max)` → `PB_STAGE_IDLE/BULK/ABSORPTION/FLOAT`, `tech_Pb_psocFactor(h_psoc, h_eq)`, `tech_Pb_corrosionRate(T)` ; gazage **paramétrable** (`i_ref, delta, v_gas25, tempco` en arguments) |
| **Plomb** | `tech/TechRegistry.h` | `techUsesGassing(tech)` — plomb seulement (FLOODED, AGM, GEL, PBC) |
| **Lithium** (v2.8.0) | `tech/LiFePO4.h`, `tech/LTO.h` | `tech_LiFePO4_seiRate(T, SoC)` (Ea/R 5500 K), `tech_LTO_seiRate(T, SoC)` (4000 K), `tech_LiFePO4_ocvAnchorUncertaintyPct(V)` = `100·(1−confiance)` |
| **Lithium** | `tech/LiIon.h` | `tech_LiIon_sohFromEsr(esrFactor)` — SOH par **résistance** (`100·(2−f)`, ESR doublée = EOL) |
| **Lithium** | `tech/TechRegistry.h` | `techSeiRate(tech, T, SoC)` (tout le lithium), `techIsLithium(tech)` |
| **Nickel** (v2.9.0) | `tech/NiMh.h`, `tech/NiCd.h` | `tech_NiMh_overcharge(I, C)`, `tech_NiMh_overchargeCurrent(I, C)` (surcharge > C/10), `tech_NiCd_memoryFactor(dod, cycles)` |
| **Nickel** | `tech/TechRegistry.h` | `techIsNickel(tech)` (NiMH, NiCd, NiZn — signal −ΔV commun) |
| **NiFe/Sodium** (v2.10.0) | `tech/NiFe.h`, `tech/Sodium.h` | `tech_NiFe_emptyAnchor`/`_fullAnchor`, `tech_Sodium_emptyAnchor`/`_fullAnchor` (ancres sans OCV), `tech_NiFe_electrolyteTopUpDue(500 h)` |
| **NiFe/Sodium** | `tech/TechRegistry.h` | `techEmptyAnchor(tech, …)`, `techFullAnchor(tech, …)` — NiFe et sodium seulement |
| **Supercap** (v2.11.0) | `tech/Supercap.h` | `tech_Supercap_energyWh(C, V, V_min)`, `tech_Supercap_sohFromEsr(esrFactor)`, `tech_Supercap_isEol(esrFactor, capFactor)` |
| **Supercap** | `tech/TechRegistry.h` | `techSohFromEsr(tech, esrFactor)` — lithium + supercap (`100·(2−f)`), **−1** ailleurs |
| **LTO** (v2.12.0) | `tech/LTO.h` | `tech_LTO_thermalRunawayRisk(T)` (**120→200 °C**), `tech_LTO_platingRisk(T, I)` (charge possible jusqu'à **−30 °C**) |
| **LTO** | `tech/LiIon.h` | `tech_LiIon_platingRisk(T, I)` — charge sous 0 °C (la famille n'avait que la variante LiFePO4) |
| **LTO** | `tech/TechRegistry.h` | `techThermalRunawayRisk(tech, T)`, `techPlatingRisk(tech, T, I)` — le LTO n'hérite plus de la rampe Li-ion |
| **u_ancre** (v2.13.0) | `tech/TechRegistry.h` | `techOcvAnchorUncertaintyPct(tech, V_cell)` — LiFePO4 → la brique, NiFe 15, sodium 10, **1 point** ailleurs |
| **u_ancre** | `BatteryModelPhy.h` | `BatteryModel::ocvAnchorUncertaintyPct(V_cell)` — la méthode que lit `BatteryKalman` (même rôle que `isOcvReliable()`) |
| **u_ancre** | `tech/LiFePO4.h` | `tech_LiFePO4_ocvAnchorUncertaintyPct(V)` **réécrite** : `u = σ_V/(dV/dSoC)` sur fenêtre centrée ±5 pts (`BATTERYMODELS_LIFEPO4_OCV_SIGMA_V` = 5 mV/cellule) |

**Branché dans la façade** :

| Brique | Version | Accesseur |
|---|---|---|
| Gazage PVsyst (plomb) | v0.1.6 | `setGassingModel()` / `isGassingModelOn()` |
| Phase de charge modélisée | v0.1.7 | `chargeStage()` → `BULK`/`ABSORPTION`/`FLOAT` (plomb) ou `CC`/`CV` (lithium) |
| Marge thermique (lithium) | v0.1.7 | `thermalRisk()` |
| Vieillissement SEI f(T, SoC) | v0.1.7 | `seiRate()` |
| Fin de charge nickel (−ΔV / ΔT) | v0.1.8 | `endOfCharge()` |
| Surcharge NiMH (C/10) | v0.1.8 | `overcharge()`, `overchargeCurrent()` |
| Ancres de SoC sans OCV (NiFe/sodium) | v0.1.9 | `anchorEmpty()`, `anchorFull()` |
| SOH par ESR (lithium, supercap) | v0.1.10 | `setMeasuredEsr()`, `esrFactor()`, `sohFromEsr()` |
| Sécurité LTO (thermique + plating) | v0.1.11 | `thermalRisk()` (aiguillé), `platingRisk()` |
| Incertitude d'ancre par technologie | v0.1.12 | `anchorUncertaintyPct()` (BatteryKalman 2.5.0 + BatteryModels 2.13.0) |

⚠️ Les **autres** briques (v2.5.0 / v2.6.0 / reste du Plomb et du Nickel) sont
encore des **briques de décision** : elles *disent* (seuils, confiances,
facteurs) mais ne sont pas branchées dans `BatteryKalman` ni dans la façade.

## Algorithmes par technologie — ce qui existe, ce qui manque

### Couverture actuelle, technologie par technologie

| Techno (`TECH_*`) | OCV | Électrique | Thermique | Vieillissement | Spécifique | Ce qui MANQUE |
|---|---|---|---|---|---|---|
| **Plomb** : `FLOODED` `AGM` `GEL` `PBC` | polynôme quadratique (`OcvPoly`) | Thévenin 1 RC + 2ᵉ RC + hystérésis 1 état + **gassing** ✅ loi PVsyst (v2.5.0) **branchée** dans la façade (v0.1.6) | Arrhenius (`E_a_R`≈3200), `tau_pol` thermique | Miner + rainflow + **sulfatation** + égalisation (BLP) + **PSoC** + **corrosion** (v2.7.0) | Peukert (k≈1,10 AGM / 1,20 Gel), `I_ref = C/20`, η de charge corrigé du gazage, **charge 3 phases** (v2.7.0) | hystérésis **2 états** (Plett), température interne |
| **LiFePO4** | table 7 pts | idem sans gassing | Arrhenius | Miner + rainflow + **SEI f(T,SoC)** (v2.8.0) | Peukert k≈1,05, **confiance de plateau** (v2.6.0), **plating** (v2.6.0), **u_ancre** en points de SoC (v2.8.0) | ancre alternative sur plateau |
| **Li-ion** : `LION` `LIPO` `NMC` `NCA` `LMNO` `LCO` | table 9 pts | idem | Arrhenius | Miner + rainflow + **SEI f(SoC)** (v2.6.0) | **marge thermique**, **phases CC-CV**, **SOH par ESR** (v2.8.0) | rien de structurel — reste à **brancher** ces fonctions dans le filtre |
| **`LTO`** | table 9 pts | idem | Arrhenius | Miner + rainflow + **SEI f(T,SoC)** (v2.8.0) | **marge thermique propre** (v2.12.0 : 120→200 °C), **plating sous −30 °C** (v2.12.0), **branchés** v0.1.11 | rien de structurel — vivier de cycles très élevé, paramètres génériques |
| **NiMH / NiCd / NiZn** | **polynôme** (peu fiable) | idem | Arrhenius | Miner | Peukert, **fin de charge −ΔV/ΔT** (v2.5.0, **branchée** v0.1.8), **surcharge C/10** + **effet mémoire** (v2.9.0) | rien de structurel |
| **`NIFE`** | polynôme **non fiable** (`isOcvReliable()=false`, segments OCV désactivés) | idem | Arrhenius | Miner | `I_ref = C/20`, **incertitude d'ancre OCV = 15 pts** (v2.6.0), **ancres coupure/fin de charge** (v2.10.0, **branchées** v0.1.9) | appoint d'électrolyte : exposé (500 h), à planifier par l'appelant |
| **`SODIUM`** | table 9 pts mais `isOcvReliable()=false` | idem | Arrhenius | Miner | **incertitude d'ancre OCV = 10 pts** (v2.6.0), **ancres coupure/fin de charge** (v2.10.0) | rien de structurel |
| **`SUPERCAP`** (EDLC) | SoC **par énergie** `(V²−V_min²)/(V_max²−V_min²)` | ESR seule (pas de RC) | — | **autodécharge** (v2.6.0), **vieillissement ESR** (v2.6.0), **SOH par ESR + EOL normalisée** (v2.11.0) | Peukert neutralisé, **énergie en Wh** (v2.11.0) | rien de structurel |
| **`ALKALINE`** | polynôme | idem | — | — | `is_rechargeable = false` | rien (primaire, hors périmètre) |

### Algorithmes : présents / absents

| Famille | État | Où |
|---|---|---|
| OCV table + interpolation | ✅ | `BatteryModels` (9 technos) |
| OCV polynôme / cubique (override) | ✅ | `ocvSocFromPoly` (libre), `BatteryModel::setOcvPolynomial` |
| Thévenin 1 RC, 2ᵉ branche RC | ✅ | `correctVoltageToOCV` |
| Hystérésis | ⚠️ 1 état seulement (réglage plomb exposé) | `setHysteresis`, `tech_Pb_hysteresisMaxPerCell/GammaPerS` |
| Gassing (loi) | ✅ **v2.5.0**, **branchée** (v0.1.6) — PVsyst `I_gas = I_ref·exp(Δ·(V−V_gas(T)))` | `tech_Pb_gassingThreshold`, `tech_Pb_gasCurrent`, `tech_Pb_chargeEfficiency`, `Battery::setGassingModel` |
| Charge 3 phases (plomb) | ✅ **v2.7.0** — BULK / ABSORPTION / FLOAT | `tech_Pb_chargeStage` |
| PSoC + corrosion (plomb) | ✅ **v2.7.0** | `tech_Pb_psocFactor`, `tech_Pb_corrosionRate` |
| Fin de charge NiMH / NiCd | ✅ **v2.5.0**, **branchée** (v0.1.8) — −ΔV / dT/dt | `tech_NiMh_endOfCharge`, `tech_NiCd_endOfCharge`, `Battery::endOfCharge` |
| Surcharge NiMH + effet mémoire NiCd | ✅ **v2.9.0** | `tech_NiMh_overcharge`, `tech_NiMh_overchargeCurrent`, `tech_NiCd_memoryFactor` |
| Peukert | ✅ (modèle) / ✅ (conversion SoC) | `getEffectiveCapacity`, `BatteryKalman::setSoCPeukert` |
| Rendement η | ✅ constant par direction (+ gazage PVsyst sur plomb, v0.1.6) | `Battery::setEfficiency`, `Battery::setGassingModel` |
| Comptage coulombs 2 étages | ✅ | `CoulombsAh::Ah_GD` |
| AFFRLS (R0, R1, τ1) | ✅ | `RlsIdentifier` |
| EKF d'état (SoC) | ✅ | `SocEkf` |
| EKF 2D (capacité + vieillissement) | ✅ | `BatteryKalman` |
| Validation de segments (qualité, garde croisée) | ✅ | `SegmentValidator`, `crossGuard` |
| Miner + rainflow + EFC | ✅ | `BatteryLifePredictor` |
| Sulfatation + égalisation (plomb) | ✅ | `BatteryLifePredictor` |
| Kalman 1D (dérive de capacité) | ✅ | `BatteryLifePredictor` |
| Fusion médiane + MAD | ✅ (2 estimations seulement) | `EstimateArbiter` |
| Détecteur de plateau (LiFePO4) | ✅ **v2.6.0** — `1/(1+|pente|/0,5)`, max réel 0,71 ; **v2.13.0** : ce n'est PAS une confiance d'ancre | `tech_LiFePO4_plateauConfidence` |
| **Incertitude d'ancre OCV** (points de SoC) | ✅ **v2.6.0/v2.8.0** (briques), **aiguillée et branchée v2.13.0 / v0.1.12** — `u = σ_V/(dV/dSoC)` : LFP **2,5 pts** sur plateau, **0,3** en zone pentue, NiFe 15, sodium 10, OCV franche 1 | `tech_LiFePO4_ocvAnchorUncertaintyPct`, `techOcvAnchorUncertaintyPct`, `BatteryModel::ocvAnchorUncertaintyPct`, `BatteryKalman::anchorSoCUncertaintyPct`, `Battery::anchorUncertaintyPct()` |
| Risque de lithium-plating | ✅ **v2.6.0** — charge sous 0 °C (Li-ion, LFP) ; **v2.12.0** : LTO −30 °C, **branché** v0.1.11 | `tech_LiFePO4_platingRisk`, `tech_LiIon_platingRisk`, `tech_LTO_platingRisk`, `techPlatingRisk` |
| Marge thermique Li-ion | ✅ **v2.6.0** — 0 à 45 °C → 1 à 80 °C ; **v2.12.0** : LTO 120 → 200 °C, **branchée** v0.1.11 | `tech_LiIon_thermalRunawayRisk`, `tech_LTO_thermalRunawayRisk`, `techThermalRunawayRisk` |
| Phases de charge CC-CV | ✅ **v2.6.0** | `tech_LiIon_cccvPhase` |
| Vieillissement calendaire **fonction du SoC** | ✅ **v2.6.0** (Li-ion), **étendu v2.8.0** à LFP/LTO — 1,00 à 25 °C / 50 % | `tech_LiIon_seiRate`, `techSeiRate` |
| Incertitude d'ancre OCV (NiFe, sodium) | ✅ **v2.6.0** — 15 / 10 points | `tech_NiFe_ocvAnchorUncertaintyPct`, `tech_Sodium_…` |

⚠️ **v2.13.0 — la brique LiFePO4 était INVERSÉE** : elle valait
`100·(1 − plateauConfidence)` et `plateauConfidence` récompense une pente
**faible** → le plateau recevait 29 points et la zone **pentue** 75 à 80,
l'exact contraire de la physique. Désormais `u = σ_V/(dV/dSoC)` mesuré sur une
fenêtre **centrée** de ±5 points (`σ_V` = 5 mV/cellule, surchargeable par
`BATTERYMODELS_LIFEPO4_OCV_SIGMA_V`).
| Autodécharge + vieillissement ESR (supercap) | ✅ **v2.6.0** — 5 %/j (Q10=2), ESR ×2/+20 °C | `tech_Supercap_selfDischargePctPerDay`, `…_esrAgingFactor` |
| **Analyse de relaxation** (τ1/τ2 après coupure) | ⚠️ **ancre de repos** ✅ (`capacityRelax()` — v0.1.21, OCV pur au repos → `C = ΔAh/ΔSoC`) ; l'ajustement fin de τ1/τ2 reste hors-ligne (HPPC) | `Battery::capacityRelax` |
| **Énergie / SoE (Wh) / SoP** | ⚠️ **suivi d'énergie** ✅ (`energyWh()`, `energyAvailableWh()` — v0.1.16) ; **producteur `ENERGY` pour l'arbitre** ✅ (`capacityEnergy()` — v0.1.20, `C = |ΔWh|/(V_nom·|ΔSoC|/100)`) | `Battery::energyWh` / `energyAvailableWh` / `capacityEnergy` |
| **Fusion OCV + RLS dans l'arbitre** | ❌ (`SourceMask::OCV`/`RLS` déclarés, jamais produits) | — |
| **EKF conjoint** (SoC + C + R0 ensemble) | ❌ | — |
| **UKF / points sigma** | ❌ | — |
| **Modèle thermique interne** (nœud batterie) | ✅ **v2.15.0 / v0.1.15** — `setThermalNode(c_th, r_th)` + `updateThermal()` prédisent T interne (Joule I²·R moins perte (T−T_amb)/R_th) ; `predictedTemperature()` | `BatteryModel::setThermalNode` / `Battery::setThermalNode` |
| **SOH par résistance** (ESR) | ✅ **v2.8.0** (lithium), **v2.11.0** (supercap + aiguillage) — `100·(2−facteur)`, ESR doublée = EOL | `tech_LiIon_sohFromEsr`, `tech_Supercap_sohFromEsr`, `techSohFromEsr`, `Battery::sohFromEsr()` |
| **Hystérésis 2 états** (Plett) | ✅ **v2.14.0** — `setHysteresis2State()` (branches charge/décharge séparées, `h = h_ch + h_dis`, asymétriques) ; opt-in, le mode 1 état reste le défaut | `BatteryModel::setHysteresis2State` / `isHysteresis2State` |
| **Interpolation monotone (PCHIP)** | ❌ — linéaire par morceaux | — |
| **Débruitage Hampel / Savitzky-Golay** | ❌ (la lib `Smoothing` existe dans l'écosystème, non utilisée ici) | — |

> ⚠️ Les fonctions **v2.5.0 / v2.6.0** sont des **briques de décision** : elles
> disent (seuils, confiances, facteurs) mais **ne sont pas encore branchées**
> dans la façade ni dans `BatteryKalman` — le gazage PVsyst, par exemple, ne
> remplace pas `Battery::setEfficiency()` tant que l'appelant ne l'utilise pas.
> Leurs constantes sont **indicatives** (ordres de grandeur) sauf `I_ref` du
> gazage, calé sur un bilan d'énergie réel.

> Les trois ❌ marqués `SourceMask::*` sont les moins coûteux à combler : le masque
> de dépendances est **déjà prévu** dans `BatteryFusion`, il manque seulement le
> producteur de l'estimation. Tant qu'ils manquent, l'arbitre n'a que **deux**
> sources (`COULOMB` + `WEAR`) et ne peut donc rejeter aucun outlier.

## Compiler et vérifier

Pas de suite de tests unitaires formelle : **la vérification = la compilation**
+ le test natif de fumée `test/` (voir plus bas).

```bash
# Harnais du dépôt : compile la façade + les cinq sous-modules épinglés
pio run                    # env par défaut = d1_mini (ESP8266)
pio run -e d1_mini         # explicite
cd examples/BasicBattery
pio run                    # l'exemple seul (même chose, depuis son dossier)
```

Les deux passent par `lib_extra_dirs` : le dépôt est compilé **tel quel**,
seule la dépendance externe `Statistiques-Arduino` est téléchargée (`lib_deps`).
Attendu :

```
Dependency Graph
|-- Statistiques @ 1.0.0+sha.d15f2ea
|-- src
|-- CoulombsAh @ 3.1.2
|-- BatteryModels @ 2.17.3
|-- BatteryKalman @ 2.5.1
|-- BatteryLifePredictor @ 1.6.1
|-- BatteryFusion @ 1.1.1
```

### Harnais natifs (sans carte)

**`test/`** (à la racine) porte le test de fumée de la façade : un mock
`Arduino.h` jetable, un binaire `smoke_battery` qui instancie `Battery` pour
les **19 technologies + Alkaline**, et un `Makefile`.

```bash
make -C test            # compile + exécute ; attendu : « === PASS === (0 echec) »
```

Il vérifie : versions conformes aux pins, `soc() ∈ [0,100]`, `capacity() > 0`,
aucune valeur NaN, pour chaque technologie alimentée à sa tension nominale
(courant nul). Il ne valide **pas** la précision des modèles (pas d'oracle).

`BatteryKalman` porte en outre les harnais historiques : 10
reproductions `doc/_repro_*.cpp` + un contrôle de compilation. Ils s'incluent
la **vraie** `CoulombsAh` (`Ah_GD`) — aucun compteur n'est mocké :

```bash
cd BatteryKalman
g++ -std=c++11 -I doc/_syntax -I src -I ../CoulombsAh/src -fsyntax-only doc/_syntax/test_bk.cpp
g++ -std=c++11 -I doc/_repro_mocks -I src -I ../CoulombsAh/src \
    doc/_repro_fusion.cpp -o fusion && ./fusion        # PASS
g++ -std=c++11 -I doc/_repro_mocks -I src -I ../CoulombsAh/src \
    doc/_repro_restore.cpp -o restore && ./restore     # K8/K9 OK
```

## Démarrer un projet PlatformIO

### 1. Les dépendances

Recopier `lib_deps.ini` (catalogue, sans section `[env]`) dans le `lib_deps` du
projet, ou reprendre le bloc ci-dessous — **tags exacts**, jamais `@^x.y.z` :

```ini
lib_deps =
    https://github.com/Fo170/CoulombsAh@3.1.2
    https://github.com/Fo170/BatteryModels@2.17.3
    https://github.com/Fo170/BatteryKalman@2.5.1
    https://github.com/Fo170/BatteryLifePredictor@1.6.1
    https://github.com/Fo170/BatteryFusion@1.1.1
    https://github.com/Fo170/Statistiques-Arduino@1.0.0
    ; optionnel, si le projet persiste les états :
    ;https://github.com/Fo170/Persistance@1.0.1
```

`Statistiques-Arduino` est **obligatoire** : aucune des cinq librairies ne
déclare ses dépendances, et `BatteryFusion.h` inclut `Statistiques.h`.

### 2. La façade

`Battery.h` **n'est pas publiée** comme librairie PlatformIO (ce dépôt n'a pas
de `library.json`) : deux façons de l'obtenir —

- copier `src/Battery.h` dans le `include/` du projet (le plus simple, c'est un
  en-tête unique et autonome) ;
- ou pointer `lib_extra_dirs` sur un clone local du dépôt.

### 3. `platformio.ini` minimal

```ini
[env:d1_mini]
platform = espressif8266
board = d1_mini
framework = arduino
monitor_speed = 115200

lib_deps =
    https://github.com/Fo170/CoulombsAh@3.1.2
    https://github.com/Fo170/BatteryModels@2.17.3
    https://github.com/Fo170/BatteryKalman@2.5.1
    https://github.com/Fo170/BatteryLifePredictor@1.6.1
    https://github.com/Fo170/BatteryFusion@1.1.1
    https://github.com/Fo170/Statistiques-Arduino@1.0.0

lib_ldf_mode = chain+
lib_compat_mode = strict
```

Vérifié : ce `platformio.ini` + `Battery.h` dans `include/` + l'exemple →
**SUCCESS** (RAM 33 632 / 81 920, Flash 304 927 / 1 044 464).

Pour une autre cible que l'ESP8266, voir [« Plateformes »](#plateformes) : il
faut d'abord CoulombsAh 3.1.1 (`platforms` + `printDebug`).

## Mettre à jour une librairie fille

1. Éditer et committer dans **son** dépôt (`git -C <Lib> checkout main` puis
   commit, tag, push) ;
2. `git -C <Lib> checkout vX.Y.Z` (le sous-module revient en HEAD détachée sur
   le tag) ;
3. mettre à jour la constante `BATTERY_PIN_*` correspondante dans
   `src/Battery.h`, le tableau ci-dessus et `CHANGELOG.md` ;
4. `git add <Lib> src/Battery.h README.md CHANGELOG.md` puis commit dans ce dépôt ;
5. répercuter dans `BatteryModelsAlgorithms`.

## Récapitulatif — fiche technique

**Workspace `Fo170/Battery` v0.1.27** — conteneur git (branche `main`) +
façade `src/Battery.h`. Licence **GPL-3.0-only**. Header-only, C++11, zéro
allocation dynamique. Vérification = compilation (`pio run` dans l'exemple).

### Les briques

| # | Lib | Ver. | Macro de version | Rôle en une ligne | Dépend de | Origine |
|---|---|---|---|---|---|---|
| 1 | **BatteryModels** | 2.17.3 | `__BATTERYMODELS_H_VERSION__` | Modèle physique : 20 technos, OCV (table/cubique/Shepherd), Thévenin, thermique, hystérésis (1/2 états), 2ᵉ RC, gassing, PNGV, Peukert/η, AFFRLS, `SocEkf` | — | sous-module |
| 2 | **CoulombsAh** | 3.1.2 | `__COULOMBSAH_H_VERSION__` | Intégrateur **pur** : compte Ah/C/µC à deux étages, compteurs bruts chg/dis | — | sous-module |
| 3 | **BatteryKalman** | 2.5.1 | `__BATTERYKALMAN_H_VERSION__` | SoC fusionné + capacité apprise (EKF 2D), segments ancrés, `SegmentValidator`, garde croisée | 1, 2 | sous-module |
| 4 | **BatteryLifePredictor** | 1.6.1 | `__BATTERYLIFEPREDICTOR_H_VERSION__` | Usure calendaire + cycles (Miner, rainflow), SOH, EOL, sulfatation, accélération calendaire par techno | 1, 3 | sous-module |
| 5 | **BatteryFusion** | 1.1.1 | `__BATTERYFUSION_H_VERSION__` | `EstimateArbiter` : médiane + MAD, masque de dépendances, `sigmaFloorRel` | 7 | sous-module |
| 6 | **Battery** (façade) | 0.1.27 | `__BATTERY_H_VERSION__` | Classe `Battery` : `begin`/`update` + accesseurs, câblage imposé, garde de versions | 1→5, 7 | `src/Battery.h` |
| 7 | **Statistiques-Arduino** | 1.0.0 | `__STATISTIQUES_H_VERSION__` | `Statistiques::median()`, `mad()` | — | **externe requise** |
| 8 | **Persistance** | 1.0.1 | `__PERSISTANCE_H_VERSION__` | Sauvegarde EEPROM / FRAM / LittleFS | — | externe optionnelle |

### Comportement de la façade

| Élément | Valeur |
|---|---|
| Constructeur | `Battery(tech, cells, capacityAh, rInt_mOhm)` — défauts `TECH_AGM, 6, 0, 0` ; `rInt_mOhm` en **mΩ par cellule** |
| Copie | **interdite** (`copy ctor` + `operator=` supprimés : pointeurs internes) |
| Cycle | `bool update(V, I, T, dt_s)` — 1 Hz mini, 10 Hz conseillé ; `false` = échantillon rejeté |
| Démarrage | `begin()` idempotent (`_begun`), `isBegun()` ; `update()` refuse avant `begin()` |
| Ordre interne | η·I·Δt → `Ah_GD` → `BatteryKalman` → `BatteryLifePredictor` → `EstimateArbiter` |
| η par défaut | 0,90 charge / 1,00 décharge (`setEfficiency`) |
| Arbitrage | `C_hat` (`COULOMB`, conf. 0,80 × (0,5 + 0,5·`confidence()`) — × 0,7 si `wasInitFromHypothesis()`) + `C_wear` (`WEAR`, 0,55) ; `k = 3`, plancher 5 % |
| Trou d'échantillonnage | rattrapé par tranches ≤ 1 h, max 24 (`BATTERY_LIFE_CHUNK_S`, `BATTERY_LIFE_MAX_CHUNKS`) |
| Persistance | **aucune** — exposer `socData()`, `kalmanState()`, `life().getState()`, `coulomb()` |
| RAM | `sizeof(Battery)` ≈ 2,7 Ko (ESP8266) — 3 champs `_last*` retirés en 0.1.1 ; mesure AVR à refaire |
| Signe | `I > 0` = charge ⇒ `V_terminal = OCV + I·R0 + V1 + V2` |

### Plateformes mesurées

| Cible | État | RAM | Flash |
|---|---|---|---|
| ESP8266 `d1_mini` | ✅ tel quel | 32 816 / 81 920 | 304 863 / 1 044 464 |
| ESP32 `esp32dev` | ✅ + 2 correctifs | 25 036 / 327 680 | 298 717 / 1 310 720 |
| RP2040 `pico` | ✅ + 2 correctifs | 44 320 / 270 336 | 4 634 / 2 097 152 |
| RP2350 `rpipico2` | ✅ + 2 correctifs | 17 596 / 524 288 | 66 344 / 4 190 208 |
| STM32 `bluepill_f103c8` | ✅ + 2 correctifs | 4 796 / 20 480 | 49 664 / 65 536 |
| SAMD21 `zero` | ✅ + 2 correctifs | 6 572 / 32 768 | 59 824 / 262 144 |
| Teensy 4.0 `teensy40` | ✅ + 2 correctifs | 16 640 / 512 Ko | 63 440 + 12 952 + 8 596 / 2 Mo |
| AVR `megaatmega2560` | ✅ + 2 correctifs | 4 250 / 8 192 | 52 802 / 253 952 |
| AVR `uno` | ❌ RAM + flash | 4 250 / 2 048 | 52 326 / 32 256 |

« 2 correctifs » = `platforms` + `Serial.printf` dans **CoulombsAh** (→ v3.1.1) —
détail en [« Plateformes »](#plateformes).

## Évolutions

| Version | Date | Contenu |
|---|---|---|
| **0.1.26** | 2026-12-27 | **Cycle 2 (chasse aux bugs)** — pins CoulombsAh **3.1.2**, BatteryKalman **2.5.1**, BatteryLifePredictor **1.6.1** ; `_relaxMs` saturé |
| **0.1.25** | 2026-12-27 | **PNGV activé par défaut** — `begin()` active `setPngvModel()` (3ᵉ observateur du consensus), alignement auto au 1ᵉʳ échantillon, `clearPngvModel()` |
| **0.1.24** | 2026-12-27 | **Consensus SoC dynamique** — `socFused()` à confiances calculées (coulomb pénalisé si `C_hat` hypothétique, OCV dégradé par `u_ancre`, bonifié si `R0/R1/τ1` identifiés, pénalisé sous charge) |
| **0.1.23** | 2026-12-27 | **Pin BatteryModels 2.17.2** (réentrance `getTechnologyName`, doc η) |
| **0.1.22** | 2026-12-27 | **Cycle 1 (chasse aux bugs)** — pins BatteryModels **2.17.1** ; ancre relaxation (cast borné, plancher 10 mA) ; `lib_ignore = test` |
| **0.1.21** | 2026-12-27 | **Producteur RELAX** — `capacityRelax()` (ancre de repos → OCV pur, `C = |ΔAh|/|ΔSoC|`), arbitre de capacité à **4 sources** |
| **0.1.20** | 2026-12-27 | **Producteur ENERGY** — `capacityEnergy()` (bilan énergétique), arbitre de capacité à **3 sources** |
| **0.1.19** | 2026-12-27 | **Consensus SoC** — `socFused()` (médiane + MAD des 3 observateurs), `socFusedConfidence/Used/Rejected` |
| **0.1.18** | 2026-12-27 | **Shepherd/Tremblay** — pin BatteryModels **2.17.0** : `setOcvShepherd()` (OCV universel) |
| **0.1.17** | 2026-12-27 | **PNGV** — pin BatteryModels **2.16.0** : `setPngvModel()` (SoC lisse par bulk) |
| **0.1.16** | 2026-12-27 | **Suivi d'énergie** — `energyWh()`, `energyAvailableWh()` |
| **0.1.15** | 2026-12-27 | **Nœud thermique** — pin BatteryModels **2.15.0** : `setThermalNode()`, `predictedTemperature()` |
| **0.1.14** | 2026-12-27 | **Hystérésis 2 états** — pin BatteryModels **2.14.0** : `setHysteresis2State()` (Plett) |
| **0.1.13** | 2026-12-27 | **SOH min(capacité, ESR)** — pin BatteryLifePredictor **1.6.0** (SEI lithium, PSoC/corrosion plomb dans le calendaire) |
| **0.1.12** | 2026-12-27 | **Incertitude d'ancre par technologie** — pins BatteryModels **2.13.0** + BatteryKalman **2.5.0** : `anchorUncertaintyPct()`. Le filtre créditait toute ancre OCV de ±1 point ; un LiFePO4 sur son plateau en vaut 2,5, un NiFe 15, un sodium 10. Corrigé au passage : la brique LiFePO4 était **inversée** (le plateau recevait 29 points, la zone pentue 80) |
| **0.1.11** | 2026-12-27 | **Étape LTO** — pin BatteryModels **2.12.0** : `thermalRisk()` **aiguillé** (le LTO n'hérite plus de la rampe Li-ion 45→80 °C, il a la sienne 120→200 °C) + nouveau `platingRisk()` (Li-ion/LFP sous 0 °C, **LTO sous −30 °C**)
| **0.1.10** | 2026-12-26 | **Étape Supercondensateur** — pin BatteryModels **2.11.0** + **branchement** du SOH par résistance : `setMeasuredEsr()`, `esrFactor()`, `sohFromEsr()`
| **0.1.9** | 2026-12-26 | **Étape NiFe/Sodium** — pin BatteryModels **2.10.0** + **branchement** de `anchorEmpty()` / `anchorFull()` (ancres de SoC sans OCV)
| **0.1.8** | 2026-12-26 | **Étape Nickel** — pin BatteryModels **2.9.0** + **branchement** de `endOfCharge()` (−ΔV/ΔT), `overcharge()` et `overchargeCurrent()` (C/10) |
| **0.1.7** | 2026-12-26 | **Étape Lithium** — pin BatteryModels **2.8.0** + **branchement** de 3 briques : `chargeStage()` (CC/CV ou BULK/ABSORPTION/FLOAT), `thermalRisk()`, `seiRate()` |
| **0.1.6** | 2026-12-26 | **Étape Plomb** — pin BatteryModels **2.7.0** + **branchement du gazage** : `Battery::setGassingModel()` remplace l'η de charge par la loi PVsyst (plomb seulement, désactivé par défaut) |
| **0.1.5** | 2026-12-26 | **Portabilité** — pins CoulombsAh **3.1.1** (`platforms` + `printDebug`) et BatteryLifePredictor **1.5.1** (`atmelsam`) : les 7 cibles compilent en `lib_compat_mode = strict` |
| **0.1.4** | 2026-12-26 | **Lot (c)** — pin BatteryModels **2.6.0** : LiFePO4, Li-ion, NiFe/sodium, supercondensateur |
| **0.1.3** | 2026-12-26 | **Lot (b)** — pin BatteryModels **2.5.0** : gazage plomb, fin de charge NiMH/NiCd |
| **0.1.2** | 2026-12-26 | **Lot (a)** — pin BatteryModels **2.4.0** : `BatteryModel.h` → **`BatteryModelPhy.h`**, découpage du comportement par technologie dans `tech/*.h`, socle OCV en fonctions libres. Non-régression prouvée (diff vide sur les 20 technos) |
| **0.1.1** | 2026-12-26 | **Chasse aux bugs** — 17 findings (1 critique, 5 majeurs, 11 mineurs) + 5 de la revue finale : unité `rInt_mOhm` (mΩ/cellule), `setMeasuredCapacity()` (usure validée avant `C_hat`), `Battery` non copiable, rattrapage des trous d'échantillonnage, `begin()` idempotent, confiances d'arbitrage dérivées, prior remis à 0, `update()` → `bool`, URLs `.git@tag` |
| **0.1.0** | 2026-12-26 | Création : workspace à 5 sous-modules épinglés + façade `src/Battery.h` + exemple + harnais PlatformIO. Plateformes mesurées (ESP8266 tel quel ; ESP32/RP2040/RP2350/AVR/STM32/SAMD21/Teensy après 2 correctifs CoulombsAh) |

### Évolutions côté librairies filles (dépôt `BatteryModels`)

| Version | Contenu |
|---|---|
| **2.13.0** | **incertitude d'ancre OCV** — `techOcvAnchorUncertaintyPct()`, `BatteryModel::ocvAnchorUncertaintyPct()` ; **corrigé** : `tech_LiFePO4_ocvAnchorUncertaintyPct()` était inversée (plateau 29 pts / pentu 80) → `u = σ_V/(dV/dSoC)` (plateau 2,5 pts, pentu 0,3) |
| **2.12.0** | **étape LTO** — sécurité thermique propre (120→200 °C au lieu de 45→80 °C), charge possible jusqu'à −30 °C, `tech_LiIon_platingRisk()`, `techThermalRunawayRisk()`, `techPlatingRisk()`
| **2.11.0** | **étape Supercondensateur** — énergie au-dessus de V_min, SOH par ESR, fin de vie normalisée (ESR ×2 ou C −20 %), `techSohFromEsr()`
| **2.10.0** | **étape NiFe/Sodium** — ancres de SoC sans OCV (coupure / fin de charge), appoint d'électrolyte NiFe, `techEmptyAnchor()` / `techFullAnchor()`
| **2.9.0** | **étape Nickel** — surcharge NiMH (C/10), effet mémoire NiCd, `techIsNickel()` |
| **2.8.0** | **étape Lithium** — SEI par chimie (Li-ion 5000 K, LFP 5500 K, LTO 4000 K), `techSeiRate()`, `techIsLithium()`, SOH par ESR, u_ancre LiFePO4 |
| **2.7.0** | **étape Plomb** — charge 3 phases (BULK/ABSORPTION/FLOAT), PSoC, corrosion, gazage paramétrable, `techUsesGassing()` |
| **2.6.0** | lot (c) — 7 fonctions de décision (LiFePO4, Li-ion, NiFe/sodium, supercap) |
| **2.5.0** | lot (b) — gazage plomb (PVsyst) + `-ΔV` NiMH/NiCd |
| **2.4.0** | lot (a) — `BatteryModelPhy.h` + comportement par technologie dans `tech/*.h` |
| 2.3.0 | (amont) `R_pol` lissé, polarisation AFFRLS unique |
| 2.0.0 | (amont) fractionnement en 18 modules, `switch` nominatif |

### Étapes par technologie — état

| Étape | BatteryModels | Battery | État |
|---|---|---|---|
| **a** — découpage par technologie | 2.4.0 | 0.1.2 | ✅ fait |
| **b** — gazage plomb + −ΔV NiMH/NiCd | 2.5.0 | 0.1.3 | ✅ fait |
| **c** — LiFePO4, Li-ion, NiFe/sodium, supercap | 2.6.0 | 0.1.4 | ✅ fait |
| **Plomb** — charge 3 phases, PSoC, corrosion + **gazage branché** | 2.7.0 | 0.1.6 | ✅ fait |
| **Lithium** — SEI par chimie, SOH par ESR, u_ancre LFP + **3 briques branchées** | 2.8.0 | 0.1.7 | ✅ fait |
| **Nickel** — surcharge NiMH, effet mémoire NiCd + **endOfCharge/overcharge branchés** | 2.9.0 | 0.1.8 | ✅ fait |
| **NiFe / Sodium** — ancres de SoC sans OCV + **anchorEmpty/anchorFull branchés** | 2.10.0 | 0.1.9 | ✅ fait |
| **Supercondensateur** — énergie Wh, SOH par ESR, EOL + **sohFromEsr branché** | 2.11.0 | 0.1.10 | ✅ fait |
| **LTO** — sécurité thermique propre, charge à froid, **thermalRisk/platingRisk branchés** | 2.12.0 | 0.1.11 | ✅ fait |
| **Alkaline** | — | — | ⬜ **hors périmètre par décision** (primaire non rechargeable — non modélisé) |

### Reste à faire

1. **Arbitre multi-sources** :
   ✅ **Fait** (v0.1.20/v0.1.21) : producteurs **`ENERGY`** (`capacityEnergy()`
   = `|ΔWh|/(V_nom·|ΔSoC|/100)`) et **`RELAX`** (`capacityRelax()` = ancre de
   repos → OCV pur → `C = |ΔAh|/|ΔSoC|`). `resolveCapacity()` arbitre 4 sources :
   `C_hat` (COULOMB) + `C_wear` (WEAR) + `C_energy` (ENERGY) + `C_relax` (RELAX).
   La MAD est pleinement discriminante.
   ⬜ **Reste (mineur)** : l'ajustement fin de τ1/τ2 (HPPC hors-ligne) n'est pas
   branché — l'ancre de repos suffit pour le producteur RELAX.
2. **Brancher le reste** :
   ✅ **Fait** (v0.1.13 / BatteryLifePredictor 1.6.0) : `techSeiRate` ⇒
   calendaire (lithium), `tech_Pb_psocFactor`/`tech_Pb_corrosionRate` ⇒ usure
   (plomb), `tech_LiIon_sohFromEsr`/`tech_Supercap_isEol` ⇒ SOH publié
   (`soh()` = min(capacité, ESR)).
   ✅ **Fait** : `u_ancre` ⇒ `SegmentValidator` + `R_ancre` (v2.13.0 / v2.5.0 /
   v0.1.12).
3. **Alkaline** — primaire **non rechargeable** → **hors périmètre par décision** :
   pas de charge, pas de thermique, pas de vieillissement à modéliser. L'énum
   `TECH_ALKALINE` reste (auto-détection + OCV de décharge), mais aucune étape
   de modélisation n'est prévue.
4. **Aucun test unitaire** : la compilation est la seule non-régression.
   Les harness natifs des étapes (`cmp*.cpp`, hors dépôt) sont à pérenniser
   dans `test/`. Côté `BatteryKalman`, les 10 `doc/_repro_*.cpp` et le contrôle
   de compilation **recompilent et passent** depuis v2.5.0 (mocks `Coulomb.h`
   supprimés : c'est la vraie `CoulombsAh` qui est incluse).
5. ✅ **Fait** — les deux manques structurels du modèle physique sont comblés :
   **hystérésis 2 états** (Plett) en v2.14.0 (`setHysteresis2State()`) et
   **modèle thermique interne** en v2.15.0 (`setThermalNode()`).

> ✅ **Fait depuis** : les correctifs **CoulombsAh 3.1.1** (`platforms` +
> `printDebug`) et **BatteryLifePredictor 1.5.1** (`atmelsam`) — les 7 cibles
> compilent en `lib_compat_mode = strict` (v0.1.5).

## Licence

GPL-3.0-only — voir [LICENSE](LICENSE).
