# Changelog — Battery

Le format suit [Keep a Changelog](https://keepachangelog.com/fr/1.1.0/).
Ce dépôt est un **workspace** : il ne contient aucun algorithme, seulement le
jeu de versions des librairies filles et la façade qui les câble.

## [0.1.27] — 2026-12-31 — robustesse (consensus SoC) + pins du cycle 3

### Corrigé

- `socFused()` — la confiance coulomb gelait sur `capacity() <= 0` sans filtrer
  NaN (`NaN <= 0` est faux → confiance non pénalisée). Garde `isfinite` ajoutée.
- `socFused()` — confiance PNGV figée `0.50f` en dur → `BATTERY_SOC_CONF_PNGV`
  (surchargeable, cohérent avec les autres `BATTERY_SOC_CONF_*`).
- Segment énergétique — seuil `20.0f` en dur → `BATTERY_ENERGY_DELTA_SOC`
  (distinct de `BATTERY_RELAX_DELTA_SOC` : deux notions réglables séparément).
- Doc d'en-tête : version façade et sous-modules alignées sur les pins réels.

### Dépendances

- `BatteryModels` **2.17.2 → 2.17.3** (SocEkf/RlsIdentifier/OCV : gardes NaN).
- `BatteryFusion` **1.1.0 → 1.1.1** (synchronisation header/manifests/CHANGELOG).

## [0.1.26] — 2026-12-27 — pins des correctifs du cycle 2

### Corrigé

- `update()` — `_relaxMs` saturé à `BATTERY_RELAX_MIN_MS` (évite le wrap uint32
  sur un repos très long où le segment n'est jamais fermé).

### Dépendances

- `CoulombsAh` **3.1.1 → 3.1.2** (débordements int64).
- `BatteryKalman` **2.5.0 → 2.5.1** (garde pointeurs nuls).
- `BatteryLifePredictor` **1.6.0 → 1.6.1** (signe Arrhenius, version, division, cast).

## [0.1.25] — 2026-12-27 — modèle PNGV activé par défaut

### Modifié

- `begin()` active désormais le **modèle PNGV** (`_model.setPngvModel()`) :
  `pngvSoC()` devient le **3ᵉ observateur** du consensus SoC (`socFused()`).
  Auto-calibré sur la capacité nominale ; sans capacité connue (auto-détection),
  il reste inactif sans erreur.
- **Alignement auto** au 1ᵉʳ échantillon : `setPngvSoC(soc())` (sinon le PNGV
  démarrerait à 100 % — `V_cb = 0` — et intégrerait sur une base fausse).
- `clearPngvModel()` ajouté (désactivation) ; `setPngvModel()`/`setPngvSoC()`
  gèrent désormais le drapeau `_pngvAligned`.

## [0.1.24] — 2026-12-27 — consensus SoC à confiances DYNAMIQUES

### Modifié

- `socFused()` : les confiances ne sont plus figées (0,70 / 0,60 / 0,50) mais
  **calculées selon la qualité des paramètres** au moment de la fusion :
  - **coulomb** (`BATTERY_SOC_CONF_COULOMB` 0,70) : pénalisé si `C_hat` est
    hypothétique (`wasInitFromHypothesis()`) ou si la capacité est inconnue
    (`capacity() <= 0` → source écartée) ;
  - **OCV** (`BATTERY_SOC_CONF_OCV` 0,85, base plus haute car référence chimie) :
    dégradé par l'incertitude d'ancre `u_ancre` (`ocvAnchorUncertaintyPct`),
    bonifié de `BATTERY_SOC_OCV_RLS_BONUS` si `R0/R1/τ1` identifiés
    (`hasPolarizationFromRLS()`), pénalisé sous fort courant
    (`BATTERY_SOC_LOAD_I_A` / `BATTERY_SOC_LOAD_PENALTY`).
- `@brief` de `socFused()` corrigé : le rejet d'outlier n'agit qu'avec un
  3ᵉ observateur (PNGV, opt-in) ; avec 2 sources la médiane vaut leur moyenne.
- 6 macros de réglage ajoutées (surchargeables avant `#include`) :
  `BATTERY_SOC_CONF_COULOMB`, `BATTERY_SOC_CONF_OCV`, `BATTERY_SOC_OCV_UNCERT_K`,
  `BATTERY_SOC_OCV_RLS_BONUS`, `BATTERY_SOC_LOAD_I_A`, `BATTERY_SOC_LOAD_PENALTY`.

## [0.1.23] — 2026-12-27 — pin BatteryModels 2.17.2 (réentrance + doc η)

### Dépendance

- `BatteryModels` **2.17.1 → 2.17.2** (gitlink + pin) : `getTechnologyName()`
  réentrant (buffer par instance), renommage `_variableEfficiency` →
  `_constantEfficiency` + doc η alignée.

### Facade

- Aucun changement de code (`src/Battery.h` : seul le pin/version changent).

## [0.1.22] — 2026-12-27 — robustesse (recherche de bugs)

### Corrigé

- `update()` — ancre de relaxation : `_relaxMs += (uint32_t)(dt_s*1000)` pouvait
  être un **cast float→uint32 non borné** (UB si `dt_s > ~49 j`). Garde ajoutée
  (`ms < 4294967295.0f` avant cast).
- `update()` — ancre de relaxation **morte en auto-détection** : `iRestMax =
  C_nom/100 = 0` ⇒ `fabsf(current) < 0` jamais vrai. Plancher absolu de **10 mA**
  ajouté (`max(C_nom/100, 0.01f)`).
- `platformio.ini` — `test/` contient un mock `Arduino.h` (harnais hôte) que LDF
  découvrait comme librairie (`-Itest` AVANT le framework) et qui **masquait le
  vrai `<Arduino.h>`** → échec des 7 cibles. Exclu via `lib_ignore = test`.
- Pin `BATTERY_PIN_BATTERYMODELS` → **2.17.1** (correctifs de robustesse du
  modèle physique : div. par zéro thermique, gardes `isfinite` hystérésis,
  validation `setOcvShepherd`).

### Dépendance

- `BatteryModels` **2.17.0 → 2.17.1** (gitlink + pin).

## [0.1.21] — 2026-12-27 — producteur RELAX (ancre de relaxation)

### Ajouté

- `capacityRelax()` : capacité par **ancre de relaxation** — détecte le repos
  (`|I| < C/100` pendant ≥ 5 min), ancre le SoC sur l'**OCV pur** (`ocvToSoc`),
  puis `C = |ΔAh| / |ΔSoC|` entre deux ancres espacées de ≥ 20 %.
- `resolveCapacity()` arbitre désormais **4 sources** : `C_hat` (COULOMB),
  `C_wear` (WEAR), `C_energy` (ENERGY) **et** `C_relax` (RELAX).

L'ancre de relaxation est **indépendante du Kalman** : elle lit l'OCV au repos,
sans feedback coulomb — c'est le pendant en ligne de l'extraction HPPC hors-ligne.

## [0.1.20] — 2026-12-27 — arbitre de capacité à 3 sources (bilan énergétique)

### Ajouté

- `capacityEnergy()` : capacité par **bilan énergétique** `C = |ΔWh| / (V_nom·|ΔSoC|/100)`,
  estimée sur des segments de ±20 % de SoC.
- `resolveCapacity()` arbitre désormais **3 sources** : `C_hat` (COULOMB),
  `C_wear` (WEAR) **et** `C_energy` (ENERGY) — la MAD devient réellement
  discriminante (elle ne rejette un outlier qu'à partir de 3 sources).

La source énergie pèse la **tension** (supercondensateur, chute sous charge),
ce que le comptage coulomb pur ignore — elle est indépendante de `C_hat` et
`C_wear`.

## [0.1.19] — 2026-12-27 — consensus SoC (médiane + MAD des 3 observateurs)

### Ajouté

- `socFused()` — fusion **robuste** des 3 observateurs de SoC
  (`socCoulomb()`, `socVoltage()`, `pngvSoC()`) par **médiane + MAD** (rejet
  d'outlier) : un observateur qui dérive est écarté par les deux autres.
- `socFusedConfidence()`, `socFusedUsed()`, `socFusedRejected()` — diagnostic
  du consensus.

C'est le mécanisme de convergence des 3 modèles en parallèle (coulomb, OCV,
PNGV) — chacun se cadre sur les deux autres via l'`EstimateArbiter`.

## [0.1.18] — 2026-12-27 — OCV universel Shepherd/Tremblay

### Ajouté

- `setOcvShepherd(e0, k, a, b)` / `clearOcvShepherd()` / `hasOcvShepherd()` —
  remplace l'OCV par le modèle universel `E_OCV = E0 − K/s + A·exp(−B·C_nom·(1−s))`,
  valable pour **toutes** les technologies.
- **Pin `BatteryModels` 2.16.0 → 2.17.0**.

### Non-régression

Désactivé par défaut : aucun impact tant que `setOcvShepherd()` n'est pas appelé.

## [0.1.17] — 2026-12-27 — modèle PNGV (SoC lisse + tension parallèle)

### Ajouté

- `setPngvModel()` / `setPngvCapacitance()` / `setPngvSoC()` — capacité de bulk
  qui intègre le courant en un SoC **lisse** (`pngvSoC()`, 3ᵉ observateur à
  côté de `socVoltage()` et `socCoulomb()`).
- `pngvVoltage()` / `pngvBulkVoltage()` — tension terminale PNGV **complète**
  (V batterie), calculée en parallèle pour **comparaison**, sans interférer
  avec la voie OCV-table.
- **Pin `BatteryModels` 2.15.0 → 2.16.0**.

### Non-régression

Modèle **désactivé par défaut** : aucun impact tant que `setPngvModel()` n'est
pas appelé.

## [0.1.16] — 2026-12-27 — suivi d'énergie (Wh)

### Ajouté

- `energyWh()` — énergie **nette** intégrée depuis le démarrage (Wh, `∫V·I·dt`).
- `energyAvailableWh()` — énergie encore restituable (Wh) = capacité × V_nom ×
  SoC/100.

Le suivi d'énergie est le fondement du producteur `SourceMask::ENERGY` pour
l'arbitre à 3 sources (avec `RELAX`, l'analyse de relaxation) — le câblage de
ces producteurs dans `EstimateArbiter` reste à faire (nécessite une estimation
de capacité indépendante par bilan énergétique et par relaxation).

## [0.1.15] — 2026-12-27 — nœud thermique interne

### Ajouté

- `setThermalNode(cTh, rTh)`, `predictedTemperature()`, `isThermalNodeOn()` —
  la façade prédit la température **interne** (chauffage Joule I²·R moins perte
  vers l'ambiance) au lieu de se contenter de la température mesurée.
- **Pin `BatteryModels` 2.14.0 → 2.15.0** : `BatteryModel::setThermalNode()`,
  `updateThermal()`, `getInternalTemperature()`.

### Non-régression

Nœud **désactivé par défaut** : `predictedTemperature()` suit la température
mesurée tant que `setThermalNode()` n'est pas appelé.

## [0.1.14] — 2026-12-27 — hystérésis deux états (Plett)

### Modifié

- **Pin `BatteryModels` 2.13.0 → 2.14.0** : `BatteryModel::setHysteresis2State()`
  (branches charge/décharge séparées, `h = h_ch + h_dis`), `isHysteresis2State()`.
  Le mode **1 état reste le défaut** (non-régression) ; accès via
  `batt.model().setHysteresis2State(...)`.

## [0.1.13] — 2026-12-27 — briques non branchées : SEI, PSoC/corrosion, SOH ESR

### Modifié

- **Pin `BatteryLifePredictor` 1.5.1 → 1.6.0** : `calendarAcceleration()` — le
  vieillissement **calendaire** dépend désormais de la technologie (SEI `f(T,SoC)`
  pour le lithium, PSoC × corrosion pour le plomb) au lieu du plancher Q10
  (température seule).
- **`soh()`** publie maintenant **min(capacité, ESR)** quand l'ESR est mesurée
  (lithium, supercondensateur) : une batterie peut garder sa capacité tout en
  perdant sa résistance — `setMeasuredEsr()` alimente enfin le SOH publié.

### Corrigé

- **Pins `BatteryModels` et `BatteryKalman` périmés** : les macros
  `BATTERY_PIN_BATTERYMODELS` (`2.11.0`) et `BATTERY_PIN_BATTERYKALMAN` (`2.4.1`)
  n'avaient pas suivi les gitlinks (2.13.0 / 2.5.0) → `batteryVersionsMatch()`
  retournait `false`. Réalignées sur **2.13.0** / **2.5.0**. L'en-tête de
  `Battery.h` (« v0.1.10 ») est aussi remis à jour.

## [0.1.12] — 2026-12-27 — incertitude d'ancre par technologie

### Modifié

- **Pin `BatteryModels` 2.12.0 → 2.13.0** : `techOcvAnchorUncertaintyPct(tech, V_cell)`,
  `BatteryModel::ocvAnchorUncertaintyPct(V_cell)` ; **corrigé** —
  `tech_LiFePO4_ocvAnchorUncertaintyPct()` était **inversée**.
- **Pin `BatteryKalman` 2.4.1 → 2.5.0** : `anchorSoCUncertaintyPct(kind)`,
  `anchorCapacitySigmaPct()`, `anchorCapacityVariancePct()`.

### Ajouté

- **`anchorUncertaintyPct()`** — ce que vaut une ancre **OCV** pour cette
  batterie, maintenant, en **points de SoC**.

### Pourquoi

Le filtre apprend la capacité en fermant des segments entre deux ancres :
`C = dAh / (dSoC/100)`. Tout le poids de cette mesure repose sur l'ancre — et
l'incertitude de l'ancre était une **constante par nature d'ancre** (±1 point
pour un repos long), qui **ignorait la chimie** :

| Techno | Ancre OCV avant | après |
|---|---|---|
| plomb, Li-ion, LTO, supercap | 1 point | 1 point (inchangé) |
| **LiFePO4 sur son plateau** | 1 point | **2,5 points** |
| **LiFePO4 en zone pentue** | 1 point | **1 point** (0,3 mesuré, la base reprend) |
| **NiFe / sodium** | 1 point | **15 / 10 points** |

### Corrigé au passage — une brique inversée

`tech_LiFePO4_ocvAnchorUncertaintyPct()` valait `100·(1 − plateauConfidence)`,
et `plateauConfidence` récompense une pente **faible** : le plateau recevait
29 points (par chance plausible) et la zone **pentue 75 à 80** — l'exact
contraire de la physique, où une courbe raide donne une bien meilleure
résolution en tension. Elle vaut désormais `u = σ_V/(dV/dSoC)`, pente mesurée
sur une fenêtre **centrée** de ±5 points (`σ_V` = 5 mV/cellule).
`plateauConfidence` reste le **détecteur de plateau** qu'elle a toujours mesuré.

## [0.1.11] — 2026-12-27 — étape LTO

### Modifié

- **Pin `BatteryModels` 2.11.0 → 2.12.0** (sous-module) : **étape LTO** —
  `tech_LTO_thermalRunawayRisk()`, `tech_LTO_platingRisk()`,
  `tech_LiIon_platingRisk()`, `techThermalRunawayRisk()`, `techPlatingRisk()`.
- **`thermalRisk()` est AIGUILLÉ** : il appelait `tech_LiIon_thermalRunawayRisk()`
  pour **tout** le lithium, donc le LTO héritait d'une rampe 45 → 80 °C. Il passe
  par `techThermalRunawayRisk()` : **LTO 0 jusqu'à 120 °C, 1 à 200 °C** ; la
  famille Li-ion est inchangée au bit près.

### Ajouté

- **`platingRisk()`** — dépôt de lithium (lithium plating) au courant et à la
  température courants : **charge sous 0 °C** pour Li-ion et LiFePO4, **charge
  sous −30 °C** pour le LTO (son anode spinelle ne descend jamais au potentiel
  du lithium métallique) ; **false** hors lithium.
  ⚠️ La façade ne coupe pas la charge : elle signale.
  Au passage, la brique `tech_LiFePO4_platingRisk()` (v2.6.0) cesse d'être
  orpheline : c'est ce même accesseur qui l'expose.

## [0.1.10] — 2026-12-26 — étape Supercondensateur

### Modifié

- **Pin `BatteryModels` 2.10.0 → 2.11.0** (sous-module) : **étape
  Supercondensateur** — `tech_Supercap_energyWh()`, `tech_Supercap_sohFromEsr()`,
  `tech_Supercap_isEol()`, `techSohFromEsr()`.

### Ajouté — la façade branche le SOH par résistance

- **`setMeasuredEsr(ohms)`** — déclare l'ESR **mesurée** (Ω batterie entière).
  Le SOH n'était calculé que par la **capacité** ; or un lithium ou un
  supercondensateur perd aussi — et parfois d'abord — sa résistance.
- **`esrFactor()`** → ESR mesurée / ESR nominale (`getInternalResistance()` ×
  cellules / 1000), 1,0 = neuf ; −1 si non renseignée.
- **`sohFromEsr()`** → **SOH par résistance** `100·(2 − facteur)` (ESR doublée =
  fin de vie) ; −1 si non calculable **ou** si la technologie ne se juge pas sur
  l'ESR (plomb, nickel, alkaline).

## [0.1.9] — 2026-12-26 — étape NiFe/Sodium

### Modifié

- **Pin `BatteryModels` 2.9.0 → 2.10.0** (sous-module) : **étape NiFe/Sodium** —
  ancres de SoC **sans OCV** (`tech_NiFe_emptyAnchor`/`_fullAnchor`,
  `tech_Sodium_emptyAnchor`/`_fullAnchor`), appoint d'électrolyte NiFe,
  `techEmptyAnchor()` / `techFullAnchor()`.

### Ajouté — la façade branche les ancres de repli

- **`anchorEmpty()`** → true si la batterie est **en décharge à sa tension de
  coupure** (`getMinVoltage()`). À l'appelant d'enchaîner `kalman().syncToEmpty()`.
- **`anchorFull()`** → true si **en charge à `getMaxVoltage()`** avec le courant
  de queue atteint (`BATTERY_CCCV_TAIL_PCT` × C) → `kalman().syncToFull()`.
- **NiFe et sodium seulement** : pour une technologie dont l'OCV est fiable,
  ces accesseurs renvoient toujours `false` — elle a une bien meilleure ancre.

Pourquoi : `isOcvReliable() = false` désactive les segments OCV, donc `C_hat` ne
s'apprend pas **et le SoC n'a plus d'ancre**. La coupure et la fin de charge
n'en dépendent pas.

## [0.1.8] — 2026-12-26 — étape Nickel

### Modifié

- **Pin `BatteryModels` 2.8.0 → 2.9.0** (sous-module) : **étape Nickel** —
  `tech_NiMh_overcharge()` / `tech_NiMh_overchargeCurrent()` (surcharge au-delà
  de **C/10**), `tech_NiCd_memoryFactor()` (effet mémoire), `techIsNickel()`.

### Ajouté — la façade branche la fin de charge nickel

- **`endOfCharge()`** → fin de charge **NiMH / NiCd / NiZn** détectée par
  **−ΔV ou ΔT/Δt** entre deux échantillons (`tech_NiMh_endOfCharge` /
  `tech_NiCd_endOfCharge`). `false` hors nickel, hors charge, ou au premier
  échantillon (une pente demande deux points).
  ⚠️ La façade **signale**, elle ne coupe pas la charge.
- **`overcharge()`** / **`overchargeCurrent()`** → courant de charge au-delà de
  **C/10** (surcharge NiMH : la charge n'est plus absorbée, elle s'hydrolyse) et
  l'excès en ampères.
- `BATTERY_PIN_BATTERYMODELS` → `"2.9.0"` ; README, `lib_deps.ini`, exemple alignés.

## [0.1.7] — 2026-12-26 — étape Lithium

### Modifié

- **Pin `BatteryModels` 2.7.0 → 2.8.0** (sous-module) : **étape Lithium** —
  `tech_LiFePO4_seiRate()` (Ea/R 5500 K), `tech_LTO_seiRate()` (4000 K),
  `techSeiRate()` (aiguillage tout le lithium), `techIsLithium()`,
  `tech_LiIon_sohFromEsr()`, `tech_LiFePO4_ocvAnchorUncertaintyPct()`.

### Ajouté — la façade branche trois briques lithium

- **`chargeStage()`** → `"BULK"`/`"ABSORPTION"`/`"FLOAT"` (plomb) ou
  `"CC"`/`"CV"` (lithium, queue à `BATTERY_CCCV_TAIL_PCT` × C) ou `"-"`.
  Distinct de `chargeState()` (état *détecté*) : ici la phase est *modélisée*.
  `chargeStageId()` renvoie l'enum `Battery::ChargeStage`.
- **`thermalRisk()`** → marge thermique [0 ; 1] du lithium (0 à 45 °C → 1 à
  80 °C) ; 0 hors lithium.
- **`seiRate()`** → vitesse relative de croissance SEI (1,00 à 25 °C / 50 %) ;
  1,0 hors lithium. C'est le vieillissement calendaire **fonction du SoC**.

## [0.1.6] — 2026-12-26 — étape Plomb (branchement du gazage)

### Modifié

- **Pin `BatteryModels` 2.6.0 → 2.7.0** (sous-module) : étape **Plomb** —
  `tech_Pb_chargeStage()` (BULK / ABSORPTION / FLOAT), `tech_Pb_psocFactor()`,
  `tech_Pb_corrosionRate()`, gazage **paramétrable**, `techUsesGassing()`.
- **La façade branche enfin le gazage** : `Battery::setGassingModel(bool,
  iRef_A, delta, vGas25, tempco)` remplace l'η de charge constant par
  `tech_Pb_chargeEfficiency()` — au-delà du seuil de dégagement, une part du
  courant part en gaz et ne charge pas. **Plomb seulement**
  (`techUsesGassing()`) ; **désactivé par défaut** (comportement de `update()`
  inchangé tant qu'on ne l'active pas). `isGassingModelOn()` pour l'état.
- `BATTERY_PIN_BATTERYMODELS` → `"2.7.0"` ; README, `lib_deps.ini`, exemple alignés.

## [0.1.5] — 2026-12-26 — portabilité : les cibles autres qu'ESP8266 compilent en `strict`

### Modifié

- **Pin `CoulombsAh` 3.1.0 → 3.1.1** : `library.json` déclare enfin les sept
  plateformes (il n'avait que `espressif8266` → librairie **exclue** du graphe en
  `lib_compat_mode = strict`) et `printDebug()` garde son `Serial.printf` par
  architecture (absent sur AVR, arduino-mbed, libmaple, ArduinoCore-samd).
- **Pin `BatteryLifePredictor` 1.5.0 → 1.5.1** : `atmelsam` ajouté à
  `platforms` (six sur sept → `BatteryLifePredictor.h` introuvable sur SAMD21).
- `platformio.ini` : les six `[env:*]` (`d1_mini`, `esp32dev`, `pico`,
  `megaatmega2560`, `stm32`, `samd`, `teensy40`) sont **décommentés et actifs** —
  toutes compilent en `strict`, sans `lib_compat_mode = off`.
- `BATTERY_PIN_COULOMBSAH` → `"3.1.1"`, `BATTERY_PIN_BATTERYLIFEPREDICTOR` →
  `"1.5.1"` ; README (tableau Plateformes réécrit), `lib_deps.ini`, exemple alignés.

### Vérifié (PlatformIO 6.1.19, `lib_compat_mode = strict`)

| Cible | RAM | Flash |
|---|---|---|
| ESP8266 `d1_mini` | 32 816 / 81 920 | 304 863 / 1 044 464 |
| ESP32 `esp32dev` | 24 204 / 327 680 | 299 753 / 1 310 720 |
| RP2040 `pico` | 43 488 / 270 336 | 4 634 / 2 097 152 |
| STM32 `bluepill_f103c8` | 3 964 / 20 480 | 50 740 / 65 536 (77,4 %) |
| SAMD21 `zero` | 5 740 / 32 768 | 60 784 / 262 144 |
| Teensy 4.0 `teensy40` | 15 808 RAM1 | 64 464 + 12 952 + 8 596 |
| AVR `megaatmega2560` | 3 531 / 8 192 | 54 256 / 253 952 |

## [0.1.4] — 2026-12-26 — lot (c)

### Modifié

- **Pin `BatteryModels` 2.5.0 → 2.6.0** (sous-module) : LiFePO4, Li-ion,
  NiFe/sodium, supercondensateur.
  - `tech_LiFePO4_plateauConfidence()` — confiance d'ancre OCV `1/(1+|pente|/0,5)`
    (**max réel 0,71** : le plateau n'est pas parfaitement plat) ;
    `tech_LiFePO4_platingRisk()` — charge sous 0 °C ;
  - `tech_LiIon_thermalRunawayRisk()` (0 à 45 °C → 1 à 80 °C),
    `tech_LiIon_cccvPhase()` (0/CC/CV), `tech_LiIon_seiRate()` — vieillissement
    calendaire **fonction du SoC** (1,00 à 25 °C / 50 %) ;
  - `tech_NiFe_ocvAnchorUncertaintyPct()` = 15 pts,
    `tech_Sodium_ocvAnchorUncertaintyPct()` = 10 pts ;
  - `tech_Supercap_selfDischargePctPerDay()` (5 %/j à 25 °C, Q10 = 2),
    `tech_Supercap_esrAgingFactor()` (ESR ×2 par +20 °C, +50 %/100 k cycles).
- `BATTERY_PIN_BATTERYMODELS` → `"2.6.0"` ; README, `lib_deps.ini`, exemple alignés.

## [0.1.3] — 2026-12-26 — lot (b)

### Modifié

- **Pin `BatteryModels` 2.4.0 → 2.5.0** (sous-module) : **gazage du plomb** et
  **fin de charge NiMH/NiCd**.
  - `tech_Pb_gassingThreshold()` / `tech_Pb_gasCurrent()` — loi PVsyst
    `I_gas = I_ref·exp(Δ·(V_cell − V_gas(T)))` (V_gas25 2,35 V/cell, Δ 11,7 V⁻¹,
    I_ref 0,45 A calé, tempco −0,005 V/°C/cell) ;
  - `tech_Pb_chargeEfficiency()` — `η = min(η_base, 1 − I_gas/I)`, **échec
    fermé** (I_gas non fini ⇒ η = 0) ;
  - `tech_Pb_hysteresisMaxPerCell()` (0,2 V/cell) /
    `tech_Pb_hysteresisGammaPerS()` (1/300 s) ;
  - `tech_NiMh_endOfCharge()` (−ΔV ≤ −5 mV/cell/min ou dT/dt ≥ 1 °C/min) et
    `tech_NiCd_endOfCharge()` (−10 mV/cell/min).
- `BATTERY_PIN_BATTERYMODELS` → `"2.5.0"` ; README, `lib_deps.ini`, exemple alignés.

## [0.1.2] — 2026-12-26

### Modifié

- **Pin `BatteryModels` 2.3.0 → 2.4.0** (sous-module) : découpage par
  technologie. `BatteryModel.h` est renommé **`BatteryModelPhy.h`** (modèle
  physique **commun**, plus aucun `switch (tech)`) ; chaque `tech/<Famille>.h`
  porte le comportement de sa technologie et `tech/TechRegistry.h` aiguille.
  **Aucune formule modifiée** — sortie identique au bit près à la 2.3.0 pour
  les 20 technologies (comparaison numérique avant/après).
- `BATTERY_PIN_BATTERYMODELS` → `"2.4.0"` ; README, `lib_deps.ini`, exemple
  alignés.

## [0.1.1] — 2026-12-26

Correctifs de la chasse aux bugs (17 findings : 1 critique, 5 majeurs,
11 mineurs — détail dans « Chasse aux bugs » plus bas).

### Corrigé

- **critique** — `rInt_mOhm` est en **mΩ PAR CELLULE** (unité de
  `BatteryModel::R25_mOhm`), pas « mΩ batterie » : la documentation disait le
  contraire et l'exemple passait 5 mΩ pour 6 cellules → résistance 6× trop
  grande, OCV sur-corrigé sous courant. L'exemple passe désormais `0.0f`
  (défaut de la technologie).
- `setMeasuredCapacity()` : l'usure est validée **avant** de toucher `C_hat`,
  `wearInit` est borné dans [0;1] et le booléen de `setWearInit()` est propagé
  (il était ignoré → `true` renvoyé avec un prior périmé que la garde croisée
  rejetait ensuite). Refusé avant `begin()`.
- `Battery` n'est **plus copiable** (`copy ctor` + `operator=` supprimés) :
  `_kalman`/`_life` gardent des pointeurs vers des membres de l'instance, une
  copie implicite pilotait les membres de l'original.
- `update()` découpe l'appel au prédicteur de vie en tranches ≤ 1 h
  (`BATTERY_LIFE_CHUNK_S`, max `BATTERY_LIFE_MAX_CHUNKS` = 24) : un `dt_s`
  supérieur à 3600 s gelait usure, cycles et SOH **sans aucun signe**
  (`BatteryLifePredictor::update()` ignore `dt_hours > 1`).
- `begin()` est idempotent (`_begun`) et `update()` refuse avant `begin()` :
  un second `begin()` effaçait l'usure (`resetState`), et un `update()` avant
  `begin()` injectait tout le compteur restauré dans le SoC (`last_Uc = 0`).
- Confiances d'arbitrage : `BATTERY_CONF_LEARNED` (0,80) / `BATTERY_CONF_WEAR`
  (0,55) ne sont plus des constantes en dur — `C_hat` est modulé par
  `getConfidence()` et par `wasInitFromHypothesis()` (une capacité née d'une
  hypothèse FLOAT pesait autant qu'une mesurée).
- `syncCapacityPrior()` remet le prior à **0** quand l'usure devient
  inexploitable (100 % d'usure) au lieu de laisser une référence périmée.

### Modifié

- `update()` renvoie **`bool`** (`false` = échantillon rejeté : non démarré,
  valeur non finie, `dt_s ≤ 0`) — un capteur muet est distinguable.
- `setMeasuredCapacity()` ne rappelle plus `setCapacityPrior()` (`setCapacity()`
  le pose déjà).
- Membres `_lastV/_lastI/_lastT` supprimés (écrits, jamais lus — 12 o).
- Documentation : `capacity()` peut valoir 0 (intégration du SoC sautée),
  `soh()` = −1 alors que `life().getSOH()` = 100, η = 0 est refusé, borne `≤`.
- `lib_deps` : URLs en forme `.git@<tag>` (convention Fo170) partout.
- Exemple : utilise le retour de `update()`, garde `soh()` par `isLifeReady()`,
  clés de log en `F()`.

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

---

# Chasse aux bugs — vérification (étape 5) — 2026-12-26

Cycle 1 du skill `bug-hunt` (mode AUTO). Périmètre : `src/Battery.h`,
`examples/BasicBattery/BasicBattery.ino`, `platformio.ini`, `lib_deps.ini`,
`examples/BasicBattery/platformio.ini`. Analyse de départ : `analyse.md`
(artefact de travail, non versionné). 17 findings (F1 → F17), tous corrigés.

## Findings

| Id | Sévérité | Origine (fichier:ligne) | Statut | Preuve (correctif + build) |
|---|---|---|---|---|
| F1 | majeur | `src/Battery.h:204` ; `BasicBattery.ino:19` | resolved | `src/Battery.h:204-210` : `rInt_mOhm` documenté « mΩ PAR CELLULE » (unité `BatteryModel::R25_mOhm`, 6× sur un 12 V) ; `BasicBattery.ino:18-23` : 4ᵉ argument `0.0f` (défaut techno) + commentaire ; build SUCCESS |
| F2 | majeur | `src/Battery.h:295-303` | resolved | `src/Battery.h:352-366` : `!_begun` → `false` (`:354`) ; `wearInit` borné par `constrain(wearInit, 0, 1)` (`:360`) ; retour de `setWearInit()` propagé (`:361`) ; `_kalman.setCapacity(ah)` déplacé APRÈS l'usure (`:364`) ; build SUCCESS |
| F3 | majeur | `src/Battery.h:196-197` | resolved | `src/Battery.h:220-221` : `Battery(const Battery&) = delete;` + `operator=` supprimé (C++11) ; build SUCCESS |
| F4 | majeur | `src/Battery.h:253-255` | resolved | `src/Battery.h:120-124` : `BATTERY_LIFE_CHUNK_S` 3600 s / `BATTERY_LIFE_MAX_CHUNKS` 24 ; boucle `:295-303` en tranches ≤ 1 h (le prédicteur ignore `dt_hours > 1 h`) ; build SUCCESS |
| F5 | majeur | `src/Battery.h:213-221`, `:239-241` | resolved | `_begun` (`:464`) ; `begin()` idempotent (`:242-243`) ; `update()` refuse avant `begin()` (`:275`) ; `isBegun()` (`:437`) ; build SUCCESS |
| F6 | mineur | `src/Battery.h:422-424` | resolved | `src/Battery.h:114-118` : `BATTERY_CONF_LEARNED` 0.80 / `BATTERY_CONF_WEAR` 0.55 ; modulation `:512-516` par `getConfidence()` (`BatteryKalman.h:2095`) et `wasInitFromHypothesis()` (`BatteryKalman.h:2139`) ; build SUCCESS |
| F7 | majeur | `src/Battery.h:399-402` | resolved | `src/Battery.h:478-484` : `else _kalman.setCapacityPrior(0.0f)` — prior remis à zéro quand l'usure est inexploitable (garde croisée inactive) ; build SUCCESS |
| F8 | mineur | `src/Battery.h:297-298` | resolved | `src/Battery.h:364` : seul `setCapacity(ah)` subsiste (il pose déjà `_capacityPrior`) ; build SUCCESS |
| F9 | mineur | `src/Battery.h:261-263` | resolved | `_lastV` / `_lastI` / `_lastT` supprimés : plus aucune occurrence dans `src/Battery.h` ; build SUCCESS |
| F10 | majeur | `src/Battery.h:239-241` | resolved | `src/Battery.h:274` : `bool update(...)` ; `false` sur rejet (`:275-277`), `true` sinon (`:310`) ; build SUCCESS |
| F11 | mineur | `src/Battery.h:318` | resolved | `src/Battery.h:378-387` : `capacity()` peut valoir 0 → intégration du SoC sautée (`BatteryKalman.h:1681`) ; build SUCCESS |
| F12 | mineur | `src/Battery.h:331` | resolved | `src/Battery.h:398-405` : `soh()` = −1 si `!_lifeReady`, à ne pas confondre avec `life().getSOH()` = 100 ; build SUCCESS |
| F13 | mineur | `src/Battery.h:274-279` | resolved | `src/Battery.h:318-324` : « 0 EXCLU…1 », refus silencieux explicité (`eta == 0` = invalide, pas « tout perdu ») ; build SUCCESS |
| F14 | mineur | `src/Battery.h:293` vs `:296` | resolved | `src/Battery.h:349` : le contrat annonce `≤ BATTERY_CAPACITY_MIN_AH`, aligné sur le code ; build SUCCESS |
| F15 | mineur | `BasicBattery.ino:68`, `:74` | resolved | `BasicBattery.ino:71` : `if (!batt.update(...)) return;` ; `:80-81` : `soh()` gardé par `isLifeReady()`, sinon `n/a` ; build SUCCESS |
| F16 | mineur | `BasicBattery.ino:33-42` | resolved | `BasicBattery.ino:30` : `printKV(const __FlashStringHelper* cle, const char* val)` ; 7 appels via `F()` (`:40-46`) ; build SUCCESS |
| F17 | mineur | `platformio.ini:43`, `lib_deps.ini:21-26`, `examples/BasicBattery/platformio.ini:32` | resolved | URLs en forme `.git@<tag>` pour les 6 pins (et `Persistance` commentée) ; build SUCCESS |

Note F12 : la référence citée dans le commentaire (`BatteryLifePredictor.h:692`)
pointe une ligne au-dessus du `return 100.0f` (`:693`) — décalage sans effet.

## Preuves

| Commande | Env | Résultat | RAM | Flash |
|---|---|---|---|---|
| `pio run` (racine) | `[env:d1_mini]` ESP8266 | **SUCCESS** (8,73 s) | 32 688 o / 81 920 o (39,9 %) | 305 083 o / 1 044 464 o (29,2 %) |
| `pio run` (dans `examples/BasicBattery`) | `[env:d1_mini]` ESP8266 | **SUCCESS** (9,15 s) | 32 688 o / 81 920 o (39,9 %) | 305 083 o / 1 044 464 o (29,2 %) |

PlatformIO 6.1.19. Les deux builds compilent le même jeu de sources
(`src_dir = examples/BasicBattery` à la racine), d'où des chiffres identiques.
Un seul avertissement, amont et sans effet :
`BatteryKalman.h:1643: unused variable 'dt_h'`.

Référence avant correctifs (fiche 0.1.0 ci-dessus) : RAM 32 924 o,
Flash 303 603 o → écart mesuré : RAM −236 o, Flash +1 480 o.

Aucun test unitaire dans le dépôt : la compilation est la seule
non-régression disponible (AGENTS §3).

## Invariants vérifiés (AGENTS.md §6)

| Invariant | État | Vérification |
|---|---|---|
| `Ah_GD` alimenté AVANT `BatteryKalman::update()` | ✅ | `src/Battery.h:283` (`addCoulombs`) puis `:286` (`_kalman.update`) |
| Ordre de déclaration des membres inchangé | ✅ | `src/Battery.h:452-458` : `_model`, `_coulomb`, `_soc`, `_kalmanState`, `_kalman`, `_life`, `_arbiter` |
| Aucun membre `_P`, `_C`, `_r`, `_q`, `_x` | ✅ | aucun de ces noms dans `src/Battery.h` |
| Header-only, C++11, sans allocation dynamique | ✅ | aucun `new` / `malloc` / `String` / `std::vector` ; `= delete` est C++11 |
| Aucun `Serial.printf` dans l'exemple | ✅ | `BasicBattery.ino` : `Serial.print` / `println` seulement (mention en commentaire `:27`) |
| Restauration `socData()` / `kalmanState()` / `coulomb()` avant `begin()`, `life().setState()` après | ✅ | documenté `src/Battery.h:230-239` ; `_begun` rend en plus un second `begin()` inoffensif |
| `setMeasuredCapacity()` = recalage, jamais par échantillon | ✅ | aucun appel dans `update()` (`:274-311`) |
| Capacité nominale hors arbitrage | ✅ | `resolveCapacity()` `:508-522` : `C_hat` (`COULOMB`) + `C_wear` (`WEAR`) uniquement |

## Reste à faire

1. **`SourceMask::OCV` / `RELAX` / `ENERGY` : aucun producteur.** Les bits
   existent (`BatteryFusion.h:89`, `:91`, `:92`) mais la façade n'alimente que
   `COULOMB` et `WEAR` (`src/Battery.h:515`, `:520`). Avec deux estimations, la
   MAD ne devient discriminante qu'à trois : `capacityFused()` est une moyenne
   pondérée, pas un arbitrage (aucun rejet d'outlier). Limite de périmètre, à
   traiter dans un cycle dédié (brancher une source OCV ou un bilan énergétique).
2. **Aucun test unitaire.** Un comportement faux mais compilable passe
   inaperçu. Priorité : tests d'invariants (ordre `Ah_GD` → `update`, `_begun`,
   `update()` avant `begin()`, bornes de `wearInit`, découpage F4) sur un env natif.
3. **`analyse.md` et `changelog.md` sont des artefacts de travail.**
   `analyse.md` n'est pas suivi par git. Ce fichier (`CHANGELOG.md` =
   `changelog.md` sous Windows) est suivi et porte aussi la fiche 0.1.0 :
   décider avant commit — exclure les artefacts de travail via `.gitignore`, ou
   ne committer que la partie « Changelog ». Aucun commit ni push à cette étape.

