/**
 * @file Battery.h
 * @brief Battery v0.1.0 — façade unifiée « tout type de batterie ».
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
 *     CoulombsAh           3.1.0  intégrateur PUR (compte, ne modélise rien)
 *     BatteryModels        2.3.0  modèle physique, 20 technologies
 *     BatteryKalman        2.4.1  SoC fusionné + capacité apprise (EKF 2D)
 *     BatteryLifePredictor 1.5.0  usure, SOH, fin de vie
 *     BatteryFusion        1.1.0  arbitrage d'estimations (médiane + MAD)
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
#define __BATTERY_H_VERSION__ "0.1.0"

// ── Versions ÉPINGLÉES des cinq librairies agrégées ─────────────────────────
// Toute modification de l'une d'elles se répercute ICI, dans le tableau de
// versions du README.md et dans le CHANGELOG.md — ensemble, avec le gitlink
// du sous-module correspondant.
#define BATTERY_PIN_COULOMBSAH           "3.1.0"
#define BATTERY_PIN_BATTERYMODELS        "2.3.0"
#define BATTERY_PIN_BATTERYKALMAN        "2.4.1"
#define BATTERY_PIN_BATTERYLIFEPREDICTOR "1.5.0"
#define BATTERY_PIN_BATTERYFUSION        "1.1.0"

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
 *   Battery batt(TECH_AGM, 6, 100.0f, 5.0f);   // plomb AGM, 6 cellules, 100 Ah
 *   void setup() { batt.begin(); }
 *   void loop() {
 *       batt.update(tension_V, courant_A, temperature_C, dt_s);
 *       float soc = batt.soc();          // %
 *       float cap = batt.capacity();     // Ah
 *   }
 * @endcode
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
     * @param rInt_mOhm    Résistance interne (mΩ batterie) ; 0 = défaut techno
     */
    Battery(BatteryTech tech = TECH_AGM, uint8_t cells = 6,
            float capacityAh = 0.0f, float rInt_mOhm = 0.0f)
        : _model(tech, cells, capacityAh, rInt_mOhm),
          _kalman(&_soc, &_kalmanState, &_model, &_coulomb) {}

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
     */
    void begin(float initialWearPct = 0.0f) {
        _kalman.begin();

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
     */
    void update(float voltage, float current, float temperature, float dt_s) {
        if (!isfinite(voltage) || !isfinite(current) || !isfinite(temperature)) return;
        if (!isfinite(dt_s) || dt_s <= 0.0f) return;

        // 1. Intégration — η porte sur le COURANT, jamais sur dt.
        const float eta = (current > 0.0f) ? _etaCharge
                        : (current < 0.0f ? _etaDischarge : 1.0f);
        const float dC = current * eta * dt_s;
        if (isfinite(dC)) _coulomb.addCoulombs(dC);

        // 2. Modèle + Kalman (lit le delta de Ah_GD en µC entiers).
        _kalman.update(voltage, current, temperature, dt_s);

        // 3. Prédiction de vie (heures, pas secondes).
        if (_lifeReady) {
            _life.update(voltage, current, temperature, dt_s / 3600.0f);
            syncCapacityPrior();
        }

        // 4. Arbitrage des deux estimations de capacité.
        _fusion = resolveCapacity();

        _lastV = voltage;
        _lastI = current;
        _lastT = temperature;
    }

    // ------------------------------------------------------------
    // Configuration
    // ------------------------------------------------------------
    /**
     * @brief Rendement faradique par direction.
     * @param etaCharge    0…1 en charge (plomb 0,80-0,90 ; Li 0,95-0,99)
     * @param etaDischarge 0…1 en décharge (1,0 = tel que mesuré)
     */
    void setEfficiency(float etaCharge, float etaDischarge) {
        if (isfinite(etaCharge) && etaCharge > 0.0f && etaCharge <= 1.0f)
            _etaCharge = etaCharge;
        if (isfinite(etaDischarge) && etaDischarge > 0.0f && etaDischarge <= 1.0f)
            _etaDischarge = etaDischarge;
    }

    /**
     * @brief Déclare une capacité MESURÉE (décharge contrôlée).
     *
     * Trois effets, dans cet ordre (cf. BatteryKalman 2.4.1) :
     *   1. `setCapacity()` — impose `C_hat` et resserre `P[0][0]` ;
     *   2. `setCapacityPrior()` — cohérence immédiate de la garde croisée ;
     *   3. `setWearInit()` — l'usure est recalée SANS recompter calendaire ni
     *      cycles (sinon le SOH oscille).
     *
     * ⚠️ C'est un RECALAGE, pas une régulation : ne pas appeler à chaque
     *    échantillon.
     *
     * @return false si la valeur est refusée (< BATTERY_CAPACITY_MIN_AH)
     */
    bool setMeasuredCapacity(float ah) {
        if (!isfinite(ah) || ah <= BATTERY_CAPACITY_MIN_AH) return false;
        _kalman.setCapacity(ah);
        _kalman.setCapacityPrior(ah);
        if (_lifeReady) {
            float wearInit = (1.0f - ah / _capacityNew)
                           - _life.wearCalendar() - _life.wearCycle();
            _life.setWearInit(wearInit);
        }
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

    /** @return Capacité réellement utilisée pour intégrer le SoC (Ah) */
    float capacity() { return _kalman.getEffectiveCapacity(); }
    /** @return Capacité apprise par segments `C_hat` (Ah) ; 0 = pas encore apprise */
    float capacityLearned() { return _kalman.getKalmanC(); }
    /** @return Capacité déduite de l'usure (Ah) ; 0 si le prédicteur est inactif */
    float capacityWear() const { return _lifeReady ? _life.getCapacityCurrent() : 0.0f; }
    /** @return Capacité arbitrée (Ah) — lecture seule, ne pilote RIEN */
    float capacityFused() const { return _fusion.value; }
    /** @return Confiance de l'arbitrage (0…1) */
    float capacityFusedConfidence() const { return _fusion.confidence; }
    /** @return L'arbitre a-t-il pu conclure ? */
    bool capacityFusedValid() const { return _fusion.valid; }

    /** @return État de santé (%) = capacité courante / capacité neuve */
    float soh() const { return _lifeReady ? _life.getSOH() : -1.0f; }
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

    float        _etaCharge    = BATTERY_ETA_CHARGE;
    float        _etaDischarge = BATTERY_ETA_DISCHARGE;
    float        _capacityNew  = 0.0f;
    bool         _lifeReady    = false;
    FusionResult _fusion;

    float _lastV = 0.0f;
    float _lastI = 0.0f;
    float _lastT = 25.0f;

    /**
     * @brief Publie la capacité d'usure comme référence INDÉPENDANTE.
     *
     * `BatteryKalman` s'en sert pour sa garde croisée : au-delà de 40 % d'écart
     * avec `C_hat`, c'est l'usure qui fait foi. Sans cette alimentation, un
     * `C_hat` périmé masque indéfiniment la capacité réelle.
     */
    void syncCapacityPrior() {
        const float cWear = _life.getCapacityCurrent();
        if (isfinite(cWear) && cWear > BATTERY_CAPACITY_MIN_AH)
            _kalman.setCapacityPrior(cWear);
    }

    /**
     * @brief Arbitre `C_hat` (compteur) et `C_wear` (usure).
     *
     * Les masques de dépendances sont DÉCLARÉS, pas décoratifs : `C_hat` vient
     * du compteur (`COULOMB`), `C_wear` du modèle d'usure (`WEAR`). Deux
     * sources indépendantes ⇒ la confiance peut dépasser 0,60 ; une seule ⇒
     * elle est plafonnée à 0,60 par l'arbitre.
     *
     * La capacité NOMINALE n'entre PAS dans l'arbitrage : c'est une valeur de
     * plaque, pas une mesure de l'état actuel — l'y mettre tirerait la médiane
     * vers une valeur fausse dès que la batterie a vieilli.
     */
    FusionResult resolveCapacity() {
        _arbiter.reset();
        const float cHat = _kalman.getKalmanC();
        if (isfinite(cHat) && cHat > BATTERY_CAPACITY_MIN_AH)
            _arbiter.add(cHat, 0.80f, SourceMask::COULOMB);
        const float cWear = capacityWear();
        if (isfinite(cWear) && cWear > BATTERY_CAPACITY_MIN_AH)
            _arbiter.add(cWear, 0.55f, SourceMask::WEAR);
        return _arbiter.resolve(BATTERY_FUSION_K, 0, BATTERY_FUSION_SIGMA_FLOOR_REL);
    }
};

#endif // BATTERY_H
