/**
 * @file Battery.h
 * @brief Battery v0.1.27 — façade unifiée « tout type de batterie ».
 * @author FOURNET Olivier (olivier.fournet@free.fr)
 * @license GPL-3.0-only
 *
 * ─────────────────────────────────────────────────────────────────────────────
 * CE QUE CE DÉPÔT EST
 * ─────────────────────────────────────────────────────────────────────────────
 * Le dépôt `Battery` est un WORKSPACE (pas une librairie) : un conteneur git
 * dont les librairies filles sont des SOUS-MODULES épinglés, plus cet en-tête
 * qui les câble. Aucun algorithme n'est réimplémenté ici :
 *
 *     CoulombsAh           3.1.2  intégrateur PUR (compte, ne modélise rien)
 *     BatteryModels        2.17.3  modèle physique, 20 technologies
 *     BatteryKalman        2.5.1  SoC fusionné + capacité apprise (EKF 2D)
 *     BatteryLifePredictor 1.6.1  usure, SOH, fin de vie
 *     BatteryFusion        1.1.1  arbitrage d'estimations (médiane + MAD)
 *
 * Dépendance EXTERNE (pas un sous-module de ce dépôt) : `Statistiques-Arduino`
 * 1.0.0, dont `BatteryFusion.h` inclut `Statistiques.h`. Son dossier local est
 * `_GitHub/Statistiques-Arduino` ; c'est au projet consommateur de la déclarer.
 *
 * ─────────────────────────────────────────────────────────────────────────────
 * ORDRE D'INCLUSION
 * ─────────────────────────────────────────────────────────────────────────────
 * Imposé par les dépendances croisées, et appliqué ci-dessous :
 *     CoulombsAh → BatteryModels → BatteryKalman → BatteryLifePredictor
 *     → BatteryFusion
 * `BatteryKalman.h` inclut `BatteryModels.h` et `CoulombsAh.h` ;
 * `BatteryLifePredictor.h` inclut les deux précédents ;
 * `BatteryFusion.h` inclut `Statistiques.h` (dépôt SÉPARÉ : `Fo170/Statistiques-Arduino`).
 * ⚠️ AUCUNE des cinq librairies ne déclare ses propres dépendances dans son
 *    `library.json` (`"dependencies": {}`) : le jeu est porté par les
 *    SOUS-MODULES de ce dépôt, SAUF `Statistiques-Arduino` qui reste à la
 *    charge du projet. Sans elle, `BatteryFusion.h` ne compile pas.
 *
 * ─────────────────────────────────────────────────────────────────────────────
 * LE CÂBLAGE (ce que la façade fait à chaque `update()`)
 * ─────────────────────────────────────────────────────────────────────────────
 *   1. rendement faradique η appliqué au COURANT, puis intégration dans
 *      `Ah_GD` (CoulombsAh) : ΔC = I·η·Δt ;
 *   2. `BatteryKalman::update(V, I, T, dt_s)` — il lit le delta de `Ah_GD` en
 *      micro-coulombs ENTIERS (exact) et en déduit SoC, capacité, cycles ;
 *   3. `BatteryLifePredictor::update(V, I, T, dt_h)` — usure calendaire +
 *      cycles (Miner, rainflow), SOH, EOL ;
 *   4. `EstimateArbiter` — arbitrage des DEUX estimations de capacité
 *      (`C_hat` apprise, `C_wear` par usure) avec leur masque de dépendances.
 *
 * ⚠️ L'ORDRE EST UNE CONTRAINTE, PAS UNE COMMODITÉ : `BatteryKalman` calcule
 *    `dAh` par différence de `getNetMicroCoulombs()`. Alimenter `Ah_GD` APRÈS
 *    `kalman.update()` décale d'un échantillon toute l'intégration du SoC.
 *
 * ─────────────────────────────────────────────────────────────────────────────
 * CE QUE LA FAÇADE NE FAIT PAS
 * ─────────────────────────────────────────────────────────────────────────────
 *  • Aucune persistance : les états restent accessibles (`socData()`,
 *    `kalmanState()`, `life().getState()`, `coulomb()`), à l'appelant de les
 *    sauvegarder (cf. Fo170/Persistance) ;
 *  • Aucun modèle de gazage (loi PVsyst) : η est CONSTANT par direction, ce qui
 *    suffit à la démonstration mais sur-compte la charge sur un plomb qui gaze
 *    (mesuré : +38 %). Un projet qui a besoin du gazage surcharge η lui-même
 *    via `setEfficiency()` avant l'échantillon, ou utilise CoulombsAh en direct ;
 *  • Aucun `SocEkf` / `RlsIdentifier` : ils restent disponibles via
 *    `model()` et `BatteryModels.h` pour qui veut l'EKF d'état et l'AFFRLS.
 *
 * RAM : mesuré sur ESP8266 — `sizeof(Battery)` = 2744 o (dont BatteryModel 632,
 * BatteryLifeState 420, SoCData 52, KalmanState2D 48). Aucune allocation
 * dynamique, aucun STL.
 */

#ifndef BATTERY_H
#define BATTERY_H

#include <Arduino.h>
#include <math.h>

// ── Dépendances agrégées (voir « ORDRE D'INCLUSION » ci-dessus) ─────────────
#include "CoulombsAh.h"
#include "BatteryModels.h"
#include "BatteryKalman.h"
#include "BatteryLifePredictor.h"
#include "BatteryFusion.h"

// Version de la librairie (source UNIQUE)
#define __BATTERY_H_VERSION__ "0.1.27"

// ── Versions ÉPINGLÉES des cinq librairies agrégées ─────────────────────────
// Toute modification de l'une d'elles se répercute ICI, dans le tableau de
// versions du README.md et dans le CHANGELOG.md — ensemble, avec le gitlink
// du sous-module correspondant.
#define BATTERY_PIN_COULOMBSAH           "3.1.2"
#define BATTERY_PIN_BATTERYMODELS        "2.17.3"
#define BATTERY_PIN_BATTERYKALMAN        "2.5.1"
#define BATTERY_PIN_BATTERYLIFEPREDICTOR "1.6.1"
#define BATTERY_PIN_BATTERYFUSION        "1.1.1"

// ── Réglages par défaut (surchargeables par #define avant #include) ─────────
#ifndef BATTERY_ETA_CHARGE
#define BATTERY_ETA_CHARGE 0.90f      // rendement faradique en charge (plomb 0,80-0,90)
#endif
#ifndef BATTERY_ETA_DISCHARGE
#define BATTERY_ETA_DISCHARGE 1.00f   // décharge : intégrée telle que mesurée
#endif
#ifndef BATTERY_FUSION_K
#define BATTERY_FUSION_K 3.0f         // seuil d'outlier, en nombre de MAD
#endif
#ifndef BATTERY_FUSION_SIGMA_FLOOR_REL
#define BATTERY_FUSION_SIGMA_FLOOR_REL 0.05f  // < 5 % d'écart n'est PAS un désaccord
#endif
#ifndef BATTERY_CAPACITY_MIN_AH
#define BATTERY_CAPACITY_MIN_AH 0.5f  // plancher : en dessous, la valeur est ignorée
#endif
#ifndef BATTERY_CCCV_TAIL_PCT
#define BATTERY_CCCV_TAIL_PCT 0.05f   // courant de queue CC-CV = 5 % de C (C/20)
#endif
#ifndef BATTERY_CONF_LEARNED
#define BATTERY_CONF_LEARNED 0.80f    // crédibilité a priori de C_hat (apprise)
#endif
#ifndef BATTERY_CONF_WEAR
#define BATTERY_CONF_WEAR 0.55f       // crédibilité a priori de C_wear (usure)
#endif
#ifndef BATTERY_CONF_ENERGY
#define BATTERY_CONF_ENERGY 0.45f     // crédibilité a priori de C_energy (bilan Wh)
#endif
#ifndef BATTERY_CONF_RELAX
#define BATTERY_CONF_RELAX 0.65f      // crédibilité a priori de C_relax (ancre de repos)
#endif
#ifndef BATTERY_RELAX_I_MAX
#define BATTERY_RELAX_I_MAX 0.0f      // courant max « repos » (A) ; 0 = C_nom/100 auto
#endif
#ifndef BATTERY_RELAX_MIN_MS
#define BATTERY_RELAX_MIN_MS 300000   // repos minimal (ms) pour une ancre relaxée (5 min)
#endif
#ifndef BATTERY_RELAX_DELTA_SOC
#define BATTERY_RELAX_DELTA_SOC 20.0f // ΔSoC (%) entre deux ancres pour fermer un segment
#endif
#ifndef BATTERY_ENERGY_DELTA_SOC
#define BATTERY_ENERGY_DELTA_SOC 20.0f // ΔSoC (%) pour fermer un segment énergétique
#endif
// ── Consensus SoC (socFused) : confiances DYNAMIQUES ───────────────────────
// Chaque source est créditée selon la QUALITÉ de ses paramètres au moment de
// la fusion (pas une valeur figée). OCV = référence chimie (base plus haute),
// dégradée par l'incertitude d'ancre, l'absence d'identification et le courant.
#ifndef BATTERY_SOC_CONF_COULOMB
#define BATTERY_SOC_CONF_COULOMB 0.70f   // base : crédibilité du compteur coulomb
#endif
#ifndef BATTERY_SOC_CONF_OCV
#define BATTERY_SOC_CONF_OCV 0.85f       // base : crédibilité de l'OCV (avant pénalités)
#endif
#ifndef BATTERY_SOC_CONF_PNGV
#define BATTERY_SOC_CONF_PNGV 0.50f      // crédibilité du bulk PNGV (corrélé au coulomb)
#endif
#ifndef BATTERY_SOC_OCV_UNCERT_K
#define BATTERY_SOC_OCV_UNCERT_K 0.15f   // pénalité par point d'incertitude d'ancre (u_ancre)
#endif
#ifndef BATTERY_SOC_OCV_RLS_BONUS
#define BATTERY_SOC_OCV_RLS_BONUS 0.10f  // bonus quand R0/R1/τ1 identifiés (AFFRLS)
#endif
#ifndef BATTERY_SOC_LOAD_I_A
#define BATTERY_SOC_LOAD_I_A 0.20f       // au-delà, la correction OCV (I·R) est pénalisée
#endif
#ifndef BATTERY_SOC_LOAD_PENALTY
#define BATTERY_SOC_LOAD_PENALTY 0.85f   // facteur de pénalité sous fort courant
#endif
#ifndef BATTERY_LIFE_CHUNK_S
#define BATTERY_LIFE_CHUNK_S 3600.0f  // pas maximal d'un appel au prédicteur (1 h)
#endif
#ifndef BATTERY_LIFE_MAX_CHUNKS
#define BATTERY_LIFE_MAX_CHUNKS 24    // rattrapage maximal : 24 h de trou
#endif

// ============================================================
// VERSIONS RÉELLEMENT COMPILÉES
// ============================================================
/**
 * @struct BatteryVersions
 * @brief Versions des cinq librairies telles que le compilateur les a vues.
 *
 * Sert à vérifier qu'un projet n'a pas résolu une version différente de celle
 * que `Battery` a été validée avec (une fourchette `@^x.y.z` laisse entrer une
 * mineure supérieure sans trace).
 */
struct BatteryVersions {
    const char* battery;
    const char* coulombsAh;
    const char* batteryModels;
    const char* batteryKalman;
    const char* batteryLifePredictor;
    const char* batteryFusion;
};

/** @brief Versions compilées (chaînes des macros `__*_H_VERSION__`). */
inline BatteryVersions batteryVersions() {
    BatteryVersions v;
    v.battery              = __BATTERY_H_VERSION__;
    v.coulombsAh           = __COULOMBSAH_H_VERSION__;
    v.batteryModels        = __BATTERYMODELS_H_VERSION__;
    v.batteryKalman        = __BATTERYKALMAN_H_VERSION__;
    v.batteryLifePredictor = __BATTERYLIFEPREDICTOR_H_VERSION__;
    v.batteryFusion        = __BATTERYFUSION_H_VERSION__;
    return v;
}

/**
 * @brief Les versions compilées sont-elles EXACTEMENT celles épinglées ?
 * @return true si les cinq librairies correspondent aux `BATTERY_PIN_*`.
 *
 * À appeler une fois au démarrage et à journaliser : un `false` signifie
 * qu'une dépendance a été résolue en dehors du jeu validé.
 */
inline bool batteryVersionsMatch() {
    const BatteryVersions v = batteryVersions();
    return strcmp(v.coulombsAh,           BATTERY_PIN_COULOMBSAH)           == 0
        && strcmp(v.batteryModels,        BATTERY_PIN_BATTERYMODELS)        == 0
        && strcmp(v.batteryKalman,        BATTERY_PIN_BATTERYKALMAN)        == 0
        && strcmp(v.batteryLifePredictor, BATTERY_PIN_BATTERYLIFEPREDICTOR) == 0
        && strcmp(v.batteryFusion,        BATTERY_PIN_BATTERYFUSION)        == 0;
}

// ============================================================
// FAÇADE
// ============================================================
/**
 * @class Battery
 * @brief Une batterie : un compteur, un modèle, un filtre, un prédicteur.
 *
 * Usage minimal :
 * @code
 *   // plomb AGM, 6 cellules, 100 Ah, résistance interne = défaut techno (8 mΩ/cellule)
 *   Battery batt(TECH_AGM, 6, 100.0f, 0.0f);
 *   void setup() { batt.begin(); }
 *   void loop() {
 *       if (!batt.update(tension_V, courant_A, temperature_C, dt_s)) return;
 *       float soc = batt.soc();          // %
 *       float cap = batt.capacity();     // Ah
 *   }
 * @endcode
 *
 * ⚠️ Le 4ᵉ paramètre est en **mΩ PAR CELLULE** (voir le constructeur).
 *
 * ⚠️ `capacityAh == 0` place `BatteryModel` en auto-détection (comportement
 *    de la librairie) ET prive le prédicteur de vie de sa capacité neuve :
 *    `isLifeReady()` reste alors `false` et l'usure n'est PAS calculée.
 *    Toujours fournir une capacité nominale pour avoir le SOH.
 */
class Battery {
public:
    /**
     * @param tech         Technologie (TECH_AGM, TECH_LIFEPO4, … 20 valeurs)
     * @param cells        Cellules en série (6 pour un 12 V au plomb)
     * @param capacityAh   Capacité nominale (Ah) ; 0 = auto-détection, pas de SOH
     * @param rInt_mOhm    Résistance interne en **mΩ PAR CELLULE** — c'est
     *                     l'unité de `BatteryModel::R25_mOhm` (plomb AGM : 8 mΩ
     *                     par cellule, soit 48 mΩ pour un 12 V). Passer une
     *                     valeur « batterie » (ex. 5 mΩ pour 6 cellules) donne
     *                     une résistance 6× trop grande et un OCV sur-corrigé
     *                     sous courant. 0 = défaut de la technologie.
     */
    Battery(BatteryTech tech = TECH_AGM, uint8_t cells = 6,
            float capacityAh = 0.0f, float rInt_mOhm = 0.0f)
        : _model(tech, cells, capacityAh, rInt_mOhm),
          _kalman(&_soc, &_kalmanState, &_model, &_coulomb) {}

    // ⚠️ NON COPIABLE : `_kalman` et `_life` gardent des POINTEURS vers `_soc`,
    //    `_kalmanState`, `_model` et `_coulomb`, membres de CETTE instance. Une
    //    copie implicite compilerait sans bruit et le clone piloterait les
    //    membres de l'original. (C++11 : supprime aussi le déplacement.)
    Battery(const Battery&) = delete;
    Battery& operator=(const Battery&) = delete;

    // ------------------------------------------------------------
    // Initialisation
    // ------------------------------------------------------------
    /**
     * @brief Câble et démarre les cinq briques.
     * @param initialWearPct Usure initiale (0-100 %) — batterie de récupération
     *
     * ⚠️ ORDRE DE RESTAURATION — les deux moitiés ne se traitent pas pareil :
     *    • AVANT `begin()` : `socData()`, `kalmanState()` et
     *      `coulomb().deserialize()` — sinon `BatteryKalman::begin()` écrase
     *      `SoC_coulomb` par `SoC_voltage` ;
     *    • APRÈS `begin()` : `life().setState()` — `BatteryLifePredictor::begin()`
     *      appelle `resetState()` et effacerait un état restauré trop tôt.
     *
     * ⚠️ IDEMPOTENT PAR GARDE : un second `begin()` retourne immédiatement.
     *    Sans ce garde-fou il rejouerait `resetState()` sur le prédicteur de
     *    vie et effacerait usure, cycles, historiques et régression.
     */
    void begin(float initialWearPct = 0.0f) {
        if (_begun) return;
        _begun = true;

        _kalman.begin();

        // Modèle PNGV ACTIVÉ par défaut (v0.1.25) : `pngvSoC()` devient le 3ᵉ
        // observateur du consensus SoC. Auto-calibré sur la capacité nominale ;
        // sans capacité connue (auto-détection), il reste inactif sans erreur.
        // `clearPngvModel()` le désactive.
        _model.setPngvModel();

        _capacityNew = _model.getNominalCapacity();
        _lifeReady   = (_capacityNew > BATTERY_CAPACITY_MIN_AH);
        if (_lifeReady) {
            _life.begin(&_model, &_kalman, _capacityNew, initialWearPct);
            syncCapacityPrior();
        }
    }

    // ------------------------------------------------------------
    // Cycle principal
    // ------------------------------------------------------------
    /**
     * @brief Un échantillon : intègre, estime, prédit, arbitre.
     *
     * @param voltage      Tension batterie (V) — PAS par cellule
     * @param current      Courant (A), POSITIF en charge, négatif en décharge
     * @param temperature  Température batterie (°C)
     * @param dt_s         Intervalle écoulé depuis l'appel précédent (s)
     *
     * Appeler à cadence fixe (≥ 1 Hz ; 10 Hz conseillé pour la dynamique du
     * modèle). Un `dt_s` faux fausse TOUTES les constantes de temps : le modèle
     * les divise par `dt_s`, l'intégration le multiplie.
     *
     * @return false si l'échantillon a été REJETÉ (non démarré, valeur non
     *         finie, dt_s ≤ 0) — un capteur muet est ainsi distinguable d'un
     *         échantillon traité.
     */
    bool update(float voltage, float current, float temperature, float dt_s) {
        if (!_begun) return false;
        if (!isfinite(voltage) || !isfinite(current) || !isfinite(temperature)) return false;
        if (!isfinite(dt_s) || dt_s <= 0.0f) return false;

        // 1. Intégration — η porte sur le COURANT, jamais sur dt.
        //    v0.1.10 : sur un PLOMB, `setGassingModel(true)` remplace l'η de
        //    charge constant par la loi PVsyst (`tech_Pb_chargeEfficiency`) :
        //    au-delà du seuil de dégagement, une part du courant part en gaz et
        //    ne charge pas. Sans cela, η = 0,90 sur-comptait la charge.
        float eta;
        if (current > 0.0f) {
            eta = _gasEnabled
                ? tech_Pb_chargeEfficiency(current,
                                           voltage / (float)_model.getCellCount(),
                                           temperature, _etaCharge,
                                           _gasIref, _gasDelta, _gasV25, _gasTempco)
                : _etaCharge;
        } else {
            eta = (current < 0.0f) ? _etaDischarge : 1.0f;
        }
        const float dC = current * eta * dt_s;
        if (isfinite(dC)) _coulomb.addCoulombs(dC);

        // Énergie (Wh) — v0.1.16 : ∫ V·I·dt sur le courant BRUT (pas η — l'énergie
        // est le travail électrique réel, l'η ne s'applique qu'à la charge acceptée).
        const float dE = voltage * current * dt_s / 3600.0f;
        if (isfinite(dE)) _energyWh += dE;

        // 2. Modèle + Kalman (lit le delta de Ah_GD en µC entiers).
        _kalman.update(voltage, current, temperature, dt_s);

        // 2.1. PNGV : aligné sur le SoC du Kalman au PREMIER échantillon (sinon
        //      il démarrerait à 100 % — V_cb = 0 — et intégrerait sur une base
        //      fausse). L'écart d'un échantillon d'intégration est négligeable.
        if (_model.isPngvOn() && !_pngvAligned) {
            _model.setPngvSoC(soc());
            _pngvAligned = true;
        }

        // 2bis. Nœud thermique interne (v0.1.15) : prédit T interne — chauffage
        //       Joule I²·R moins perte vers l'ambiance. Désactivé par défaut
        //       (predictedTemperature() == température mesurée).
        _model.setAmbientTemperature(temperature);
        _model.updateThermal(current, dt_s);

        // 2ter. Segment énergétique (v0.1.20) : accumule ΔWh et ΔSoC pour estimer
        //       une capacité par bilan énergétique C_energy = |ΔWh| / (V_nom·|ΔSoC|/100).
        //       3ᵉ source INDÉPENDANTE de l'arbitre (à côté de C_hat et C_wear) :
        //       elle pèse la TENSION (supercondensateur, chute de tension sous charge),
        //       ce que le comptage coulomb pur ignore.
        if (_lifeReady) {
            if (isnan(_segSocStart)) _segSocStart = soc();
            if (isfinite(dE)) _segWh += dE;
            const float dSoc = soc() - _segSocStart;
            if (fabsf(dSoc) >= BATTERY_ENERGY_DELTA_SOC) {
                const float vNom = techNominalVoltagePerCell(_model.getTechnology())
                                 * (float)_model.getCellCount();
                if (vNom > 0.0f && fabsf(dSoc) > 0.01f)
                    _energyCap = fabsf(_segWh) / (vNom * (fabsf(dSoc) / 100.0f));
                _segWh = 0.0f;
                _segSocStart = soc();
            }
        }

        // 2quater. Ancre de RELAXATION (v0.1.21) : un repos prolongé (I ≈ 0)
        //          fait relaxer la tension vers l'OCV — une ancre de SoC de haute
        //          qualité, INDÉPENDANTE du Kalman (OCV pur, pas de feedback
        //          coulomb). Deux ancres espacées donnent C = |ΔAh| / |ΔSoC|.
        {
            const float iRestMax = (BATTERY_RELAX_I_MAX > 0.0f)
                ? BATTERY_RELAX_I_MAX
                : max(_model.getNominalCapacity() / 100.0f, 0.01f);   // C/100, plancher 10 mA (auto-détection)
            if (fabsf(current) < iRestMax) {
                const float ms = dt_s * 1000.0f;
                if (ms < 4294967295.0f) {
                    const uint32_t inc  = (uint32_t)ms;
                    const uint32_t cap  = (uint32_t)BATTERY_RELAX_MIN_MS;
                    // Saturé au seuil de déclenchement : au-delà de 5 min de repos,
                    // le compteur ne sert plus — évite le wrap uint32 sur un repos
                    // très long (segment jamais fermé).
                    _relaxMs = (inc >= cap) ? cap : min(_relaxMs + inc, cap);
                }
            } else {
                _relaxMs = 0;
            }
            if (_relaxMs >= BATTERY_RELAX_MIN_MS && !_relaxAnchored) {
                _relaxLastSoc = _model.ocvToSoc(voltage, temperature);
                _relaxLastAh  = _coulomb.getAhNet();
                _relaxAnchored = true;
                _relaxMs = 0;
            }
            if (_relaxAnchored && _relaxMs >= BATTERY_RELAX_MIN_MS) {
                const float dSoc = _model.ocvToSoc(voltage, temperature) - _relaxLastSoc;
                if (fabsf(dSoc) >= BATTERY_RELAX_DELTA_SOC) {
                    const float dAh = _coulomb.getAhNet() - _relaxLastAh;
                    if (fabsf(dSoc) > 0.01f)
                        _relaxCap = fabsf(dAh) / (fabsf(dSoc) / 100.0f);
                    _relaxAnchored = false;
                    _relaxMs = 0;
                }
            }
        }

        // 3. Prédiction de vie (heures, pas secondes).
        //    ⚠️ `BatteryLifePredictor::update()` IGNORE `dt_hours > 1 h` (garde
        //    interne, BatteryLifePredictor.h:296). Un trou d'échantillonnage
        //    (deep-sleep) gelait donc usure, cycles et SOH SANS aucun signe. On
        //    découpe en tranches ≤ 1 h, plafonnées à BATTERY_LIFE_MAX_CHUNKS
        //    (au-delà, le trou n'est pas rattrapé — c'est assumé et borné).
        if (_lifeReady) {
            // Le pas est borné à 3600 s MÊME si BATTERY_LIFE_CHUNK_S est
            // surchargé plus haut : au-delà, `dt_hours > 1` et le prédicteur
            // rejette l'échantillon en silence (le gel reviendrait).
            const float pas_max = (BATTERY_LIFE_CHUNK_S < 3600.0f) ? BATTERY_LIFE_CHUNK_S
                                                                   : 3600.0f;
            float reste_s = dt_s;
            uint8_t n = 0;
            while (reste_s > 0.0f && n < BATTERY_LIFE_MAX_CHUNKS) {
                const float pas = (reste_s > pas_max) ? pas_max : reste_s;
                _life.update(voltage, current, temperature, pas / 3600.0f);
                reste_s -= pas;
                n++;
            }
            // ⚠️ Après un rattrapage (plusieurs tranches), `pushSocHistory()` a
            //    reçu N fois la MÊME tension : l'anneau des SoC est écrasé et
            //    `life().runRainflow()` n'y trouve plus d'extrema. Le rainflow
            //    utile est celui du flux temps réel, pas celui d'un rattrapage.
            syncCapacityPrior();
        }

        // 4. Arbitrage des deux estimations de capacité.
        _fusion = resolveCapacity();

        // 5. Phase de charge modélisée + température courante (v0.1.10).
        _stage = computeChargeStage(voltage, current);
        _tLast = temperature;
        _iLast = current;
        _vLast = voltage;

        // 6. Fin de charge NICKEL par −ΔV / ΔT (v0.1.10).
        //    Le signal est une PENTE : elle demande deux échantillons.
        //    dV/dt en mV/cellule/min, dT/dt en °C/min.
        _eoc = false;
        if (techIsNickel(_model.getTechnology()) && current > 0.0f && _havePrev) {
            const float cells = (float)_model.getCellCount();
            const float par_min = 60.0f / dt_s;
            const float dv_mV_min = (voltage - _vPrev) / cells * 1000.0f * par_min;
            const float dt_C_min  = (temperature - _tPrev) * par_min;
            _eoc = (_model.getTechnology() == TECH_NIMH)
                 ? tech_NiMh_endOfCharge(dv_mV_min, dt_C_min)
                 : tech_NiCd_endOfCharge(dv_mV_min, dt_C_min);
        }
        _vPrev = voltage;
        _tPrev = temperature;
        _havePrev = true;

        return true;
    }

    // ------------------------------------------------------------
    // Configuration
    // ------------------------------------------------------------
    /**
     * @brief Rendement faradique par direction.
     * @param etaCharge    0 EXCLU…1 en charge (plomb 0,80-0,90 ; Li 0,95-0,99)
     * @param etaDischarge 0 EXCLU…1 en décharge (1,0 = tel que mesuré)
     *
     * ⚠️ Une valeur hors ]0 ; 1] est REFUSÉE en silence (la précédente reste
     *    en vigueur) : `eta == 0` n'est pas « tout perdu », c'est « invalide ».
     */
    void setEfficiency(float etaCharge, float etaDischarge) {
        if (isfinite(etaCharge) && etaCharge > 0.0f && etaCharge <= 1.0f)
            _etaCharge = etaCharge;
        if (isfinite(etaDischarge) && etaDischarge > 0.0f && etaDischarge <= 1.0f)
            _etaDischarge = etaDischarge;
    }

    /**
     * @brief Active la loi de GAZAGE (PVsyst) sur le rendement de charge.
     *
     * @param enable  true = η de charge calculé par `tech_Pb_chargeEfficiency()`
     * @param iRef_A  Courant de dégagement au seuil (A) — 0,45 A calé
     * @param delta   Pente exponentielle (V⁻¹) — 11,7 PVsyst
     * @param vGas25  Seuil de dégagement à 25 °C (V/cell) — 2,35
     * @param tempco  Dérive du seuil (V/°C/cell) — −0,005
     *
     * ⚠️ **Plomb seulement** (`techUsesGassing()`) : sur une autre technologie,
     *    l'appel est sans effet (`isGassingModelOn()` reste false) — un lithium
     *    ne gazze pas dans son domaine d'usage, et NiMH/NiCd ont leur propre
     *    signal de fin de charge (−ΔV, `tech_NiMh_endOfCharge()`).
     *
     * ⚠️ `eta_base` reste `setEfficiency()` : la loi de gazage ne peut que
     *    RÉDUIRE η, jamais l'augmenter.
     */
    void setGassingModel(bool enable, float iRef_A = 0.45f, float delta = 11.7f,
                         float vGas25 = 2.35f, float tempco = -0.005f) {
        _gasEnabled = enable && techUsesGassing(_model.getTechnology());
        if (isfinite(iRef_A) && iRef_A > 0.0f)  _gasIref   = iRef_A;
        if (isfinite(delta)  && delta  > 0.0f)  _gasDelta  = delta;
        if (isfinite(vGas25) && vGas25 > 0.0f)  _gasV25    = vGas25;
        if (isfinite(tempco))                   _gasTempco = tempco;
    }

    /** @return La loi de gazage est-elle active ? */
    bool isGassingModelOn() const { return _gasEnabled; }

    // ------------------------------------------------------------
    // Phase de charge, marge thermique, vieillissement SEI (v0.1.10)
    // ------------------------------------------------------------
    /** Phases de charge publiées par la façade (les codes diffèrent selon la
     *  technologie : `tech_Pb_chargeStage` vs `tech_LiIon_cccvPhase`). */
    enum ChargeStage : uint8_t {
        STAGE_NONE = 0, STAGE_BULK, STAGE_ABSORPTION, STAGE_FLOAT,
        STAGE_CC, STAGE_CV
    };

    /**
     * @brief Phase de CHARGE modélisée, calculée au dernier `update()`.
     *
     * - **plomb** : `BULK` / `ABSORPTION` / `FLOAT` (`tech_Pb_chargeStage`) ;
     * - **lithium** : `CC` / `CV` (`tech_LiIon_cccvPhase`, queue à
     *   `BATTERY_CCCV_TAIL_PCT` × capacité) ;
     * - « — » : hors charge, ou technologie sans phase modélisée.
     *
     * ⚠️ Différent de `chargeState()` : celui-ci est *détecté* par
     *    `BatteryKalman` (Float / Discharge / Bulk / …), celui-là est la phase
     *    de CHARGE *modélisée* par la technologie.
     */
    const char* chargeStage() const {
        switch (_stage) {
            case STAGE_BULK:       return "BULK";
            case STAGE_ABSORPTION: return "ABSORPTION";
            case STAGE_FLOAT:      return "FLOAT";
            case STAGE_CC:         return "CC";
            case STAGE_CV:         return "CV";
            default:               return "-";
        }
    }

    /** @return Phase de charge en clair (pour le code appelant). */
    ChargeStage chargeStageId() const { return (ChargeStage)_stage; }

    /**
     * @return Marge thermique [0 ; 1] du lithium : **0 jusqu'à 45 °C, 1 à
     *         80 °C** pour la famille Li-ion (`tech_LiIon_thermalRunawayRisk`),
     *         **0 jusqu'à 120 °C, 1 à 200 °C** pour le LTO
     *         (`tech_LTO_thermalRunawayRisk`) ; **0** hors lithium.
     *
     * v0.1.11 — aiguillé par `techThermalRunawayRisk()` : le LTO héritait de
     * la rampe Li-ion, ce qui n'est pas sa chimie (anode spinelle à 1,55 V).
     *
     * Indicateur de MARGE (pas d'incident) : il monte avant le danger.
     */
    float thermalRisk() const {
        return techThermalRunawayRisk(_model.getTechnology(), _tLast);
    }

    /**
     * @brief Dépôt de lithium (plating) au courant et à la température courants
     *        — v0.1.11.
     *
     * **true** = charger dans ces conditions dépose du lithium métallique sur
     * l'anode (perte irréversible ET risque de court-circuit).
     *
     * Seuils par chimie (`techPlatingRisk`) : **sous 0 °C** pour Li-ion et
     * LiFePO4, **sous −30 °C** pour le LTO (son anode ne descend jamais au
     * potentiel du lithium métallique) ; **false** hors lithium.
     *
     * ⚠️ La façade ne coupe pas la charge : elle signale.
     */
    bool platingRisk() const {
        return techPlatingRisk(_model.getTechnology(), _tLast, _iLast);
    }

    // ------------------------------------------------------------
    // Nœud thermique interne — v0.1.15
    // ------------------------------------------------------------
    /**
     * @brief Active le nœud thermique interne (PRÉDIT la température).
     * @param cTh_jPerK Capacité thermique (J/K)
     * @param rTh_kPerW Résistance thermique vers l'ambiance (K/W)
     *
     * Désactivé par défaut : `predictedTemperature()` suit alors la température
     * mesurée. Une fois activé, le modèle intègre I²·R (chauffage Joule) et la
     * perte vers l'ambiance pour prédire la température **cœur** — utile avec un
     * capteur externe, ou pour anticiper un emballement sous fort courant.
     */
    void setThermalNode(float cTh_jPerK, float rTh_kPerW) {
        _model.setThermalNode(cTh_jPerK, rTh_kPerW);
    }

    /** @return Température interne PRÉDITE (°C) — mesurée si nœud désactivé. */
    float predictedTemperature() const { return _model.getInternalTemperature(); }

    /** @return Le nœud thermique interne est-il actif ? */
    bool isThermalNodeOn() const { return _model.isThermalNodeOn(); }

    // ------------------------------------------------------------
    // Modèle PNGV — v0.1.17
    // ------------------------------------------------------------
    /**
     * @brief Active le modèle PNGV : SoC **lisse** par capacité de bulk, plus
     *        une tension terminale PNGV **complète** calculée en parallèle.
     *
     * `pngvSoC()` devient un 3ᵉ observateur de SoC (continu, sans bissection),
     * à comparer avec `socVoltage()` et `socCoulomb()`. `pngvVoltage()` prédit
     * la tension du PNGV complet **sans interférer** avec la tension réellement
     * utilisée par le filtre (voie OCV-table).
     *
     * ⚠️ Activé PAR DÉFAUT dans `begin()` (v0.1.25) ; `clearPngvModel()` le
     *    désactive. Le SoC PNGV est auto-aligné sur le Kalman au 1ᵉʳ échantillon.
     */
    void setPngvModel() { _model.setPngvModel(); _pngvAligned = false; }
    /** @brief Désactive le modèle PNGV (`pngvSoC()` → −1). */
    void clearPngvModel() { _model.clearPngvModel(); _pngvAligned = false; }
    /** @brief Surcharge la capacité de bulk (F) au lieu de l'auto-calibrage. */
    void setPngvCapacitance(float c_b_f) { _model.setPngvCapacitance(c_b_f); }
    /** @brief Aligne le SoC PNGV sur un SoC connu (ex. à la restauration). */
    void setPngvSoC(float soc_pct) { _model.setPngvSoC(soc_pct); _pngvAligned = true; }
    /** @return SoC PNGV (%) — lisse et monotone ; **−1** si désactivé */
    float pngvSoC() const { return _model.pngvSoC(); }
    /** @return Tension terminale PNGV complète (V **batterie**) ; **NAN** si off */
    float pngvVoltage() const {
        const float v = _model.pngvVoltage();
        return isnan(v) ? v : v * (float)_model.getCellCount();
    }
    /** @return Tension de bulk V_cb (V **batterie**) ; **NAN** si off */
    float pngvBulkVoltage() const {
        const float v = _model.pngvBulkVoltage();
        return isnan(v) ? v : v * (float)_model.getCellCount();
    }
    /** @return Le modèle PNGV est-il actif ? */
    bool isPngvOn() const { return _model.isPngvOn(); }

    // ------------------------------------------------------------
    // OCV universel Shepherd/Tremblay — v0.1.18
    // ------------------------------------------------------------
    /**
     * @brief Remplace l'OCV par le modèle universel de Shepherd/Tremblay :
     *        `E_OCV(s) = E0 − K/s + A·exp(−B·C_nom·(1−s))`. Toutes technologies.
     * @param e0 V     — tension de référence
     * @param k  V     — polarisation (chute de fin de décharge)
     * @param a  V     — amplitude exponentielle (début de décharge)
     * @param b  Ah⁻¹  — constante inverse de la zone exponentielle
     */
    void setOcvShepherd(float e0, float k, float a, float b) {
        _model.setOcvShepherd(e0, k, a, b);
    }
    void clearOcvShepherd() { _model.clearOcvShepherd(); }
    bool hasOcvShepherd() const { return _model.hasOcvShepherd(); }

    /**
     * @return Vitesse RELATIVE de croissance SEI (vieillissement calendaire) :
     *         1,00 à 25 °C et 50 % de SoC ; **1,0** hors lithium.
     *
     * Dépend de la TEMPÉRATURE **et du SoC** — ce que le modèle de vie
     * (`BatteryLifePredictor`) ne fait pas : son calendaire ne dépend que de T.
     */
    float seiRate() {
        return techSeiRate(_model.getTechnology(), _tLast, _kalman.getSoC());
    }

    /**
     * @return Fin de charge **nickel** détectée au dernier `update()` (−ΔV ou
     *         ΔT/Δt, `tech_NiMh_endOfCharge` / `tech_NiCd_endOfCharge`) ;
     *         **false** hors NiMH/NiCd/NiZn, hors charge, ou au premier
     *         échantillon (il faut deux points pour une pente).
     *
     * ⚠️ La façade ne COUPE pas la charge : elle signale. Un NiMH qui ne voit
     *    jamais son −ΔV reste en surcharge — c'est à l'appelant d'agir.
     */
    bool endOfCharge() const { return _eoc; }

    /**
     * @return Le courant de charge est-il un courant de **surcharge** ?
     *         (`tech_NiMh_overcharge`, seuil **C/10**) — true seulement sur une
     *         chimie nickel, en charge, au-delà de C/10.
     */
    bool overcharge() const {
        return techIsNickel(_model.getTechnology())
            && tech_NiMh_overcharge(_iLast, _model.getNominalCapacity());
    }

    /** @return L'excès de courant de charge au-delà de C/10 (A) — 0 sinon. */
    float overchargeCurrent() const {
        return techIsNickel(_model.getTechnology())
             ? tech_NiMh_overchargeCurrent(_iLast, _model.getNominalCapacity())
             : 0.0f;
    }

    /**
     * @brief Ancre de SoC **BASSE** (coupure atteinte en décharge) — v0.1.10.
     *
     * NiFe et sodium seulement : leur OCV est déclarée inexploitable, les
     * segments ancrés sur l'OCV sont désactivés, donc le SoC n'a plus d'ancre.
     * La coupure (`getMinVoltage()`) en est une — elle ne dépend pas de l'OCV.
     *
     * @return true si la batterie est EN DÉCHARGE à sa tension de coupure.
     *         À l'appelant d'enchaîner `kalman().syncToEmpty()`.
     *
     * ⚠️ `false` pour toute technologie dont l'OCV est fiable : elle a une
     *    bien meilleure ancre (l'OCV elle-même).
     */
    bool anchorEmpty() const {
        const float cells = (float)_model.getCellCount();
        if (cells <= 0.0f) return false;
        return techEmptyAnchor(_model.getTechnology(), _vLast / cells, _iLast,
                               _model.getMinVoltage() / cells);
    }

    /**
     * @brief Ancre de SoC **HAUTE** (fin de charge) — v0.1.10, NiFe/sodium.
     *
     * @return true si EN CHARGE, à `getMaxVoltage()`, courant de queue atteint
     *         (`BATTERY_CCCV_TAIL_PCT` × capacité). À l'appelant d'enchaîner
     *         `kalman().syncToFull()`.
     */
    bool anchorFull() const {
        const float cells = (float)_model.getCellCount();
        if (cells <= 0.0f) return false;
        return techFullAnchor(_model.getTechnology(), _vLast / cells, _iLast,
                              _model.getMaxVoltage() / cells,
                              BATTERY_CCCV_TAIL_PCT * _model.getNominalCapacity());
    }

    /**
     * @brief Combien vaut une ancre **OCV** pour CETTE batterie, maintenant —
     *        v0.1.12.
     *
     * Le filtre apprend la capacité en fermant des segments entre deux ancres :
     * `C = dAh / (dSoC/100)`. Tout le poids de cette mesure repose sur la
     * qualité de l'ancre, et cette qualité **dépend de la chimie** : un LiFePO4
     * posé sur son plateau (2 mV par point de SoC) vaut ~2,5 points, un NiFe 15,
     * un sodium 10, une OCV franche (plomb, Li-ion, LTO, supercap) 1.
     *
     * La valeur suit la tension : un LiFePO4 en zone pentue (3,45–3,60 V/cell)
     * redescend à 0,3 point — la même batterie n'a pas la même ancre selon
     * l'endroit de sa courbe.
     *
     * @return points de SoC (≥ 1) ; **100** si la tension courante sort de la
     *         plage de la chimie (ancre inexploitable).
     */
    float anchorUncertaintyPct() const {
        return _kalman.anchorSoCUncertaintyPct(ANCHOR_OCV_MESURE);
    }

    // ------------------------------------------------------------
    // SOH par résistance (ESR) — v0.1.10
    // ------------------------------------------------------------
    /**
     * @brief Déclare l'ESR **MESURÉE** (Ω, batterie entière).
     *
     * Le SOH n'était calculé que par la **capacité** (`soh()`). Or un lithium
     * ou un supercondensateur perd aussi — et parfois d'abord — sa résistance :
     * l'ESR monte. Un SOH « capacité seule » peut rester à 90 % sur une
     * batterie qui ne tient plus la puissance.
     *
     * @param ohms ESR mesurée en ohms (batterie entière, pas par cellule)
     * @return false si la valeur est refusée (≤ 0, non finie)
     */
    bool setMeasuredEsr(float ohms) {
        if (!isfinite(ohms) || ohms <= 0.0f) return false;
        _esrMeasured = ohms;
        return true;
    }

    /**
     * @return ESR mesurée / ESR nominale (1,0 = neuf) ; **−1** si l'ESR n'a pas
     *         été mesurée ou si la nominale est nulle.
     */
    float esrFactor() const {
        const float cells = (float)_model.getCellCount();
        const float nominal = _model.getInternalResistance() * cells / 1000.0f;  // mΩ/cell × cells → Ω
        if (!(_esrMeasured > 0.0f) || !(nominal > 0.0f)) return -1.0f;
        return _esrMeasured / nominal;
    }

    /**
     * @return **SOH par résistance** (%) : `100·(2 − facteur)`, ESR doublée =
     *         fin de vie ; **−1** si non calculable ou si la technologie ne se
     *         juge pas sur l'ESR (plomb, nickel, alkaline).
     *
     * @see setMeasuredEsr()
     */
    float sohFromEsr() const {
        const float f = esrFactor();
        if (f < 0.0f) return -1.0f;
        return techSohFromEsr(_model.getTechnology(), f);
    }

    /**
     * @brief Déclare une capacité MESURÉE (décharge contrôlée).
     *
     * Trois effets (cf. BatteryKalman 2.4.1) :
     *   1. `setWearInit()` — l'usure est recalée SANS recompter calendaire ni
     *      cycles (sinon le SOH oscille) ;
     *   2. `setCapacity()` — impose `C_hat`, resserre `P[0][0]` **et** pose
     *      `_capacityPrior` (le `setCapacityPrior()` explicite était redondant) ;
     *   3. l'appelant republie le prior au cycle suivant (`syncCapacityPrior`).
     *
     * ⚠️ C'est un RECALAGE, pas une régulation : ne pas appeler à chaque
     *    échantillon.
     *
     * ⚠️ ORDRE : l'usure est validée AVANT de toucher `C_hat`. Sinon un refus
     *    de `setWearInit()` laissait `C_hat` imposé et un prior périmé, que la
     *    garde croisée rejette ensuite (écart > 40 %) — le recalage était perdu
     *    tout en retournant `true`.
     *
     * @return false si la valeur est refusée (≤ BATTERY_CAPACITY_MIN_AH, non
     *         finie, avant `begin()`, ou si le recalage d'usure échoue)
     */
    bool setMeasuredCapacity(float ah) {
        if (!isfinite(ah) || ah <= BATTERY_CAPACITY_MIN_AH) return false;
        if (!_begun) return false;

        if (_lifeReady) {
            float wearInit = (1.0f - ah / _capacityNew)
                           - _life.wearCalendar() - _life.wearCycle();
            if (!isfinite(wearInit)) return false;
            // ⚠️ Un `ah` SUPÉRIEUR à la capacité neuve donnerait une usure
            //    initiale négative : la ramener à 0 en silence laissait
            //    `capacityWear() != ah`, donc un prior qui rejette le `C_hat`
            //    mesuré (le symptôme même du correctif F2). On refuse.
            if (wearInit < 0.0f) return false;
            wearInit = constrain(wearInit, 0.0f, 1.0f);
            if (!_life.setWearInit(wearInit)) return false;
        }

        _kalman.setCapacity(ah);
        return true;
    }

    // ------------------------------------------------------------
    // Grandeurs publiées
    // ------------------------------------------------------------
    /** @return SoC fusionné (%) — la valeur à afficher */
    float soc() { return _kalman.getSoC(); }
    /** @return SoC du compteur seul (%) — factuel, ne dérive pas avec la tension */
    float socCoulomb() { return _kalman.getSoCCoulomb(); }
    /** @return SoC déduit de l'OCV corrigé (%) */
    float socVoltage() { return _kalman.getSoCVoltage(); }

    // ------------------------------------------------------------
    // CONSENSUS SoC — v0.1.19 (médiane + MAD des 3 observateurs)
    // ------------------------------------------------------------
    /**
     * @brief SoC de consensus — fusion par médiane + MAD à confiances DYNAMIQUES.
     *
     * Chaque observateur est crédité selon la QUALITÉ de ses paramètres au
     * moment de la fusion (v0.1.24) :
     *  • `socCoulomb()` — compteur ∫I·η·dt : fiable court terme, pénalisé si la
     *    capacité est hypothétique (`wasInitFromHypothesis`) ou inconnue (0) ;
     *  • `socVoltage()` — OCV : référence de la CHIMIE (base haute), dégradée
     *    par l'incertitude d'ancre `u_ancre` (plateau LiFePO4, NiFe/sodium),
     *    bonifiée si `R0/R1/τ1` sont identifiés (`hasPolarizationFromRLS`),
     *    pénalisée sous fort courant (correction I·R incertaine) ;
     *  • `pngvSoC()` — bulk, corrélé au coulomb (même ∫I·dt) → masque COULOMB.
     *
     * ⚠️ Deux sources INDÉPENDANTES seulement (coulomb + OCV) : la médiane de
     *    2 vaut leur moyenne (aucun rejet d'outlier) ; le rejet n'agit qu'avec
     *    le 3ᵉ observateur (PNGV, opt-in).
     *
     * @return SoC (%) ; retombe sur `soc()` si aucune estimation exploitable.
     */
    float socFused() {
        _socArbiter.reset();

        // Coulomb : fiable court terme (∫I·η·dt), dérive long terme (C incertain).
        const float sC = socCoulomb();
        if (isfinite(sC) && sC >= 0.0f && sC <= 100.0f) {
            float confC = BATTERY_SOC_CONF_COULOMB;
            if (_kalman.wasInitFromHypothesis()) confC *= 0.85f;   // C_hat hypothétique
            const float capAh = capacity();
            if (!isfinite(capAh) || capAh <= 0.0f) confC = 0.0f;   // capacité inconnue/NaN → figé
            if (confC > 0.0f)
                _socArbiter.add(sC, constrain(confC, 0.0f, 1.0f), SourceMask::COULOMB);
        }

        // OCV : référence de la chimie, dégradée par l'incertitude d'ancre,
        // l'absence d'identification et le fort courant.
        const float sV = socVoltage();
        if (isfinite(sV) && sV >= 0.0f && sV <= 100.0f) {
            const float cells = (float)_model.getCellCount();
            const float vCell = (cells > 0.0f) ? _vLast / cells : _vLast;
            const float uAncre = _model.ocvAnchorUncertaintyPct(vCell);   // pts de SoC
            float confV = BATTERY_SOC_CONF_OCV / (1.0f + BATTERY_SOC_OCV_UNCERT_K * uAncre);
            if (_model.hasPolarizationFromRLS()) confV += BATTERY_SOC_OCV_RLS_BONUS;
            if (fabsf(_iLast) > BATTERY_SOC_LOAD_I_A) confV *= BATTERY_SOC_LOAD_PENALTY;
            if (confV > 0.0f)
                _socArbiter.add(sV, constrain(confV, 0.0f, 1.0f), SourceMask::OCV);
        }

        // PNGV : lisse (bulk), mais intègre le courant comme le coulomb.
        const float sP = pngvSoC();
        if (isfinite(sP) && sP >= 0.0f && sP <= 100.0f)
            _socArbiter.add(sP, BATTERY_SOC_CONF_PNGV, SourceMask::COULOMB);

        _socFusion = _socArbiter.resolve(BATTERY_FUSION_K, 0, BATTERY_FUSION_SIGMA_FLOOR_REL);
        return _socFusion.valid ? _socFusion.value : soc();
    }
    /** @return Confiance du consensus SoC (0…1) */
    float socFusedConfidence() const { return _socFusion.confidence; }
    /** @return Nombre d'observateurs retenus (outliers écartés) */
    uint8_t socFusedUsed() const { return _socFusion.used; }
    /** @return Nombre d'observateurs écartés comme outliers */
    uint8_t socFusedRejected() const { return _socFusion.rejected; }


    /**
     * @return Capacité réellement utilisée pour intégrer le SoC (Ah)
     *
     * ⚠️ Peut valoir **0** avant le premier apprentissage (aucune capacité
     *    connue, ni apprise, ni usure, ni nominale) : `BatteryKalman` saute
     *    alors l'intégration du courant (`BatteryKalman.h:1681`), donc le SoC
     *    coulomb ne bouge plus — en silence. Vérifier `capacity() > 0`.
     */
    float capacity() { return _kalman.getEffectiveCapacity(); }
    /** @return Capacité apprise par segments `C_hat` (Ah) ; 0 = pas encore apprise */
    float capacityLearned() { return _kalman.getKalmanC(); }
    /** @return Capacité déduite de l'usure (Ah) ; 0 si le prédicteur est inactif */
    float capacityWear() const { return _lifeReady ? _life.getCapacityCurrent() : 0.0f; }
    /** @return Capacité par bilan énergétique (Ah) ; 0 = pas encore de segment fermé */
    float capacityEnergy() const { return _energyCap; }
    /** @return Capacité par ancre de relaxation (Ah) ; 0 = pas encore deux ancres */
    float capacityRelax() const { return _relaxCap; }
    /** @return Capacité arbitrée (Ah) — lecture seule, ne pilote RIEN */
    float capacityFused() const { return _fusion.value; }
    /** @return Confiance de l'arbitrage (0…1) */
    float capacityFusedConfidence() const { return _fusion.confidence; }
    /** @return L'arbitre a-t-il pu conclure ? */
    bool capacityFusedValid() const { return _fusion.valid; }

    /**
     * @return État de santé (%) ; **−1** si le prédicteur de vie est inactif
     *         (`isLifeReady() == false`)
     *
     * v0.1.13 — SOH publié = **min(capacité, ESR)** quand l'ESR est mesurée et
     * exploitable (lithium, supercondensateur) : une batterie peut garder sa
     * capacité tout en perdant sa résistance — l'ESR est souvent le facteur qui
     * dégrade en premier. Sans ESR, le SOH reste celui de la capacité.
     *
     * ⚠️ À ne pas confondre avec `life().getSOH()` qui, dans ce même cas,
     *    retourne **100** (`BatteryLifePredictor.h:692`) — une valeur qui se
     *    lirait « batterie neuve ». La façade renvoie −1 précisément pour ça.
     */
    float soh() const {
        if (!_lifeReady) return -1.0f;
        const float sCap = _life.getSOH();
        const float sEsr = sohFromEsr();   // -1 si non mesurée ou techno non-ESR
        return (sEsr >= 0.0f && sEsr < sCap) ? sEsr : sCap;
    }
    /** @return Usure totale (0…1) = initiale + calendaire + cycles */
    float wear() const { return _lifeReady ? _life.wearTotal() : -1.0f; }
    /** @return Vie résiduelle estimée (années) ; < 0 = non calculable */
    float remainingLifeYears() const {
        return _lifeReady ? _life.getRemainingLifeYears() : -1.0f;
    }
    /** @return Jours avant fin de vie ; < 0 = non calculable */
    float daysToEOL() const { return _lifeReady ? _life.getDaysToEOL() : -1.0f; }

    /** @return Charge NETTE intégrée depuis le démarrage (Ah) */
    float ahIntegrated() const { return _coulomb.getAhNet(); }
    /** @return Ah encore restituables au régime courant ; < 0 = inconnu */
    float ahAvailable() { return _kalman.getAhAvailable(); }

    /** @return Énergie NETTE intégrée depuis le démarrage (Wh) — v0.1.16 */
    float energyWh() const { return _energyWh; }
    /**
     * @return Énergie encore restituable (Wh) = capacité × V_nom × SoC/100 ;
     *         **< 0** si non calculable (capacité ou tension nominale nulle).
     */
    float energyAvailableWh() {
        const float cap = capacity();
        const float vNom = techNominalVoltagePerCell(_model.getTechnology())
                         * (float)_model.getCellCount();
        if (!(cap > 0.0f) || !(vNom > 0.0f)) return -1.0f;
        return cap * vNom * soc() / 100.0f;
    }

    /** @return État de charge détecté (« Float », « Discharge », …) */
    const char* chargeState() { return _kalman.getChargeStateStr(); }
    /** @return Phase d'apprentissage Kalman */
    const char* learningPhase() { return _kalman.getLearningPhaseStr(); }
    /** @return Confiance du filtre (0…1) */
    float confidence() { return _kalman.getConfidence(); }

    /** @return Un état a-t-il changé depuis la dernière sauvegarde ? */
    bool isStateDirty() { return _kalman.isStateDirty(); }
    /** @brief Marque l'état comme sauvegardé (à appeler après persistance) */
    void clearStateDirty() { _kalman.clearStateDirty(); }

    /** @return Le prédicteur de vie est-il actif (capacité neuve connue) ? */
    bool isLifeReady() const { return _lifeReady; }

    /** @return `begin()` a-t-il été appelé ? (`update()` refuse avant) */
    bool isBegun() const { return _begun; }

    // ------------------------------------------------------------
    // Accès aux briques (persistance, réglages avancés, diagnostic)
    // ------------------------------------------------------------
    BatteryModel&        model()        { return _model; }
    Ah_GD&               coulomb()      { return _coulomb; }
    BatteryKalman&       kalman()       { return _kalman; }
    BatteryLifePredictor& life()        { return _life; }
    SoCData&             socData()      { return _soc; }
    KalmanState2D&       kalmanState()  { return _kalmanState; }

private:
    // ⚠️ ORDRE DE DÉCLARATION = ordre d'initialisation. `_kalman` reçoit les
    //    adresses des quatre membres précédents : les déplacer casse le câblage.
    BatteryModel         _model;
    Ah_GD                _coulomb;
    SoCData              _soc;
    KalmanState2D        _kalmanState;
    BatteryKalman        _kalman;
    BatteryLifePredictor _life;
    EstimateArbiter      _arbiter;
    EstimateArbiter      _socArbiter;   // consensus SoC (v0.1.19)

    float        _etaCharge    = BATTERY_ETA_CHARGE;
    float        _etaDischarge = BATTERY_ETA_DISCHARGE;
    uint8_t      _stage        = STAGE_NONE;   // phase de charge (v0.1.10)
    float        _tLast        = 25.0f;        // dernière température vue
    float        _iLast        = 0.0f;         // dernier courant vu (v0.1.10)
    float        _vLast        = 0.0f;         // dernière tension vue (v0.1.10)
    float        _esrMeasured  = 0.0f;         // ESR mesurée, Ω batterie (v0.1.10)
    float        _energyWh     = 0.0f;         // énergie nette intégrée (Wh) — v0.1.16
    // Segment énergétique (v0.1.20) — 3ᵉ source de capacité pour l'arbitre.
    float        _segWh        = 0.0f;         // ΔWh accumulé depuis le début du segment
    float        _segSocStart  = NAN;          // SoC (%) au début du segment (NAN = init)
    float        _energyCap    = 0.0f;         // C_energy estimée (Ah), 0 = pas encore
    // Ancre de relaxation (v0.1.21) — 4ᵉ source de capacité (RELAX).
    uint32_t     _relaxMs      = 0;            // durée de repos courante (ms)
    bool         _relaxAnchored = false;       // une ancre relaxée est-elle enregistrée ?
    float        _relaxLastSoc = 0.0f;         // SoC OCV (%) à la dernière ancre
    float        _relaxLastAh  = 0.0f;         // Ah coulomb à la dernière ancre
    float        _relaxCap     = 0.0f;         // C_relax (Ah), 0 = pas encore
    bool         _eoc          = false;        // fin de charge nickel (v0.1.10)
    float        _vPrev        = 0.0f;         // échantillon précédent (pente)
    float        _tPrev        = 0.0f;
    bool         _havePrev     = false;

    // Gazage (plomb) — v0.1.10. Désactivé par défaut : le comportement de
    // `update()` reste alors exactement celui d'avant.
    bool  _gasEnabled = false;
    float _gasIref    = 0.45f;    // A    — courant de dégagement au seuil
    float _gasDelta   = 11.7f;    // V⁻¹  — pente exponentielle (PVsyst)
    float _gasV25     = 2.35f;    // V/cell — seuil à 25 °C
    float _gasTempco  = -0.005f;  // V/°C/cell
    float        _capacityNew  = 0.0f;
    bool         _lifeReady    = false;
    bool         _begun        = false;
    bool         _pngvAligned  = false;   // PNGV aligné sur le SoC du Kalman ?
    FusionResult _fusion;
    FusionResult _socFusion;   // résultat du consensus SoC (v0.1.19)

    /**
     * @brief Publie la capacité d'usure comme référence INDÉPENDANTE.
     *
     * `BatteryKalman` s'en sert pour sa garde croisée : au-delà de 40 % d'écart
     * avec `C_hat`, c'est l'usure qui fait foi. Sans cette alimentation, un
     * `C_hat` périmé masque indéfiniment la capacité réelle.
     *
     * ⚠️ Quand l'usure devient inexploitable (≤ BATTERY_CAPACITY_MIN_AH, ex.
     *    100 % d'usure), le prior est REMIS À ZÉRO : 0 = garde inactive. Le
     *    laisser à sa dernière valeur publiait une référence périmée.
     */
    void syncCapacityPrior() {
        const float cWear = _life.getCapacityCurrent();
        if (isfinite(cWear) && cWear > BATTERY_CAPACITY_MIN_AH)
            _kalman.setCapacityPrior(cWear);
        else
            _kalman.setCapacityPrior(0.0f);
    }

    /**
     * @brief Phase de charge modélisée (v0.1.10).
     *
     * Plomb : `tech_Pb_chargeStage()` avec les seuils de la TECHNOLOGIE
     * (`getFloatVoltage()` / `getAbsorptionVoltage()` du modèle, ramenés par
     * cellule) et le courant de floating maximal de sa `DetectionConfig`.
     * Lithium : `tech_LiIon_cccvPhase()` avec la tension d'absorption par
     * cellule et une queue de charge à `BATTERY_CCCV_TAIL_PCT` × capacité.
     *
     * @return code `Battery::ChargeStage`
     */
    uint8_t computeChargeStage(float voltage, float current) {
        if (!(current > 0.0f)) return STAGE_NONE;
        const BatteryTech t = _model.getTechnology();
        const float cells = (float)_model.getCellCount();
        if (cells <= 0.0f) return STAGE_NONE;
        const float v_cell = voltage / cells;

        if (techUsesGassing(t)) {                 // plomb
            const DetectionConfig& d = _model.getDetectionConfig();
            float i_float_max = max(d.float_current_min_A,
                                    _model.getNominalCapacity() * d.float_current_factor);
            switch (tech_Pb_chargeStage(v_cell, current,
                                        _model.getFloatVoltage() / cells,
                                        _model.getAbsorptionVoltage() / cells,
                                        i_float_max)) {
                case PB_STAGE_BULK:       return STAGE_BULK;
                case PB_STAGE_ABSORPTION: return STAGE_ABSORPTION;
                case PB_STAGE_FLOAT:      return STAGE_FLOAT;
                default:                  return STAGE_NONE;
            }
        }
        if (techIsLithium(t)) {                   // lithium : CC-CV
            switch (tech_LiIon_cccvPhase(v_cell, current,
                                         _model.getAbsorptionVoltage() / cells,
                                         BATTERY_CCCV_TAIL_PCT * _model.getNominalCapacity())) {
                case 1:  return STAGE_CC;
                case 2:  return STAGE_CV;
                default: return STAGE_NONE;
            }
        }
        return STAGE_NONE;
    }

    /**
     * @brief Arbitre `C_hat` (compteur) et `C_wear` (usure).
     *
     * Les masques de dépendances sont DÉCLARÉS, pas décoratifs : `C_hat` vient
     * du compteur (`COULOMB`), `C_wear` du modèle d'usure (`WEAR`). Deux
     * sources indépendantes ⇒ la confiance peut dépasser 0,60 ; une seule ⇒
     * elle est plafonnée à 0,60 par l'arbitre.
     *
     * ⚠️ La confiance de `C_hat` n'est PAS une constante : elle est modulée par
     *    la confiance du filtre et par la nature de son initialisation. Une
     *    capacité née d'une hypothèse FLOAT (`wasInitFromHypothesis()`) n'a pas
     *    l'autorité d'une capacité née d'une ancre mesurée — sans cette
     *    modulation, un `C_hat` encore hypothétique pesait autant qu'un mesuré.
     *
     * ⚠️ Avec DEUX estimations, l'arbitre ne rejette aucun outlier (la MAD ne
     *    devient discriminante qu'à partir de trois) : `capacityFused()` est
     *    alors une moyenne pondérée, pas un arbitrage. C'est structurel.
     *
     * La capacité NOMINALE n'entre PAS dans l'arbitrage : c'est une valeur de
     * plaque, pas une mesure de l'état actuel — l'y mettre tirerait la médiane
     * vers une valeur fausse dès que la batterie a vieilli.
     */
    FusionResult resolveCapacity() {
        _arbiter.reset();

        const float cHat = _kalman.getKalmanC();
        if (isfinite(cHat) && cHat > BATTERY_CAPACITY_MIN_AH) {
            float c = BATTERY_CONF_LEARNED * (0.5f + 0.5f * _kalman.getConfidence());
            if (_kalman.wasInitFromHypothesis()) c *= 0.7f;
            _arbiter.add(cHat, constrain(c, 0.05f, 1.0f), SourceMask::COULOMB);
        }

        const float cWear = capacityWear();
        if (isfinite(cWear) && cWear > BATTERY_CAPACITY_MIN_AH)
            _arbiter.add(cWear, BATTERY_CONF_WEAR, SourceMask::WEAR);

        // 3ᵉ source (v0.1.20) : capacité par bilan énergétique (ΔWh/ΔSoC). Pèse
        // la tension → indépendante de C_hat (ΔAh/ΔSoC) et C_wear (usure).
        if (isfinite(_energyCap) && _energyCap > BATTERY_CAPACITY_MIN_AH)
            _arbiter.add(_energyCap, BATTERY_CONF_ENERGY, SourceMask::ENERGY);

        // 4ᵉ source (v0.1.21) : capacité par ANCRE DE RELAXATION (repos → OCV
        // pur, C = ΔAh/ΔSoC entre deux ancres). Indépendante du Kalman (pas de
        // feedback coulomb sur le SoC d'ancre).
        if (isfinite(_relaxCap) && _relaxCap > BATTERY_CAPACITY_MIN_AH)
            _arbiter.add(_relaxCap, BATTERY_CONF_RELAX, SourceMask::RELAX);

        return _arbiter.resolve(BATTERY_FUSION_K, 0, BATTERY_FUSION_SIGMA_FLOOR_REL);
    }
};

#endif // BATTERY_H
