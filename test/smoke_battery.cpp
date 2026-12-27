// ============================================================
// test/smoke_battery.cpp — fumée sur la façade `Battery`.
//
// Instancie la façade pour CHAQUE technologie (1..19, TECH_UNKNOWN=0
// exclu), la démarre (`begin`), lui injecte sa tension nominale à
// courant nul, et vérifie les invariants de base :
//   • aucune valeur NaN/∞ ;
//   • soc() ∈ [0, 100] ;
//   • capacity() > 0 (la capacité nominale est fournie au constructeur) ;
//   • batteryVersionsMatch() == true (jeu de versions épinglé cohérent).
//
// Ce test ne valide PAS la précision des modèles (pas d'oracle), seulement
// que la façade se construit, démarre et produit des grandeurs saines pour
// les 19 technologies rechargeables + Alkaline (hors périmètre mais
// instanciable).
//
// Compilation : `make -C test` (voir test/Makefile), ou à la main :
//   g++ -std=c++11 -Wall -Wextra -Itest -Isrc -ICoulombsAh/src
//       -IBatteryModels/src -IBatteryKalman/src -IBatteryLifePredictor/src
//       -IBatteryFusion/src -I../Statistiques-Arduino/src
//       test/smoke_battery.cpp -o test/smoke_battery
// ============================================================
#include <cstdio>
#include <cmath>
#include <Arduino.h>
#include <Battery.h>

static int echecs = 0;

static void attendre(const char* quoi, float obtenu, float minv, float maxv) {
    bool ok = isfinite(obtenu) && obtenu >= minv && obtenu <= maxv;
    printf("   [%s] %-40s %.4f (attendu [%.2f, %.2f])\n",
           ok ? "OK" : "KO", quoi, (double)obtenu, (double)minv, (double)maxv);
    if (!ok) echecs++;
}

int main() {
    printf("=== 0. Jeu de versions ===\n");
    BatteryVersions v = batteryVersions();
    printf("   facade        %s\n", v.battery);
    printf("   CoulombsAh    %s\n", v.coulombsAh);
    printf("   BatteryModels %s\n", v.batteryModels);
    printf("   BatteryKalman %s\n", v.batteryKalman);
    printf("   BatteryLife   %s\n", v.batteryLifePredictor);
    printf("   BatteryFusion %s\n", v.batteryFusion);
    if (!batteryVersionsMatch()) {
        printf("   [KO] versions non conformes aux pins BATTERY_PIN_*\n");
        echecs++;
    } else {
        printf("   [OK] versions conformes\n");
    }

    for (uint8_t t = 1; t < TECH_COUNT; ++t) {
        Battery batt((BatteryTech)t, 6, 100.0f, 5.0f);
        batt.begin();
        batt.setEfficiency(0.90f, 1.00f);

        float vNom = batt.model().getNominalVoltage();
        printf("\n=== Techno %2u : %s (V_nom = %.2f V) ===\n",
               t, batt.model().getTechnologyName(), (double)vNom);

        if (!isfinite(vNom) || vNom <= 0.0f) {
            printf("   [KO] tension nominale invalide\n");
            echecs++;
            continue;
        }

        // 5 échantillons à courant nul, tension nominale, 25 °C, 1 Hz.
        for (int i = 0; i < 5; ++i) {
            host_advance_millis(1000UL);
            batt.update(vNom, 0.0f, 25.0f, 1.0f);
        }

        attendre("soc()",            batt.soc(),            0.0f, 100.0f);
        attendre("socCoulomb()",     batt.socCoulomb(),     0.0f, 100.0f);
        attendre("socVoltage()",     batt.socVoltage(),     0.0f, 100.0f);
        attendre("capacity()",       batt.capacity(),       0.0f, 1.0e6f);
        attendre("capacityFused()",  batt.capacityFused(), -1.0f, 1.0e6f);
        attendre("socFused()",       batt.socFused(),       0.0f, 100.0f);

        float soh = batt.soh();
        if (isfinite(soh) && soh >= 0.0f && soh <= 100.0f) {
            printf("   [OK] soh() = %.2f %%\n", (double)soh);
        } else if (soh == -1.0f) {
            printf("   [--] soh() = -1 (predicteur inactif)\n");
        } else {
            printf("   [KO] soh() = %f (invalide)\n", (double)soh);
            echecs++;
        }
    }

    printf("\n%s (%d echec(s))\n", echecs ? "=== ECHEC ===" : "=== PASS ===", echecs);
    return echecs ? 1 : 0;
}
