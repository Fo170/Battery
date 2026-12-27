/*
 * BasicBattery — exemple minimal de la librairie Battery (v0.1.11)
 *
 * Câble les cinq librairies agrégées et affiche, une fois par seconde :
 *   SoC fusionné, SoC coulomb, capacité retenue, SOH, état de charge.
 *
 * ⚠️ Les trois grandeurs mesurées sont SIMULÉES ici (profils de tension et de
 *    courant) : l'exemple doit tourner sur n'importe quelle carte sans
 *    INA226. Remplacer les lignes marquées « CAPTEUR » par les lectures
 *    réelles (tension en V, courant en A — positif en charge).
 *
 * Câblage de l'ordre d'inclusion : un seul #include suffit.
 *   #include <Battery.h>
 */

#include <Battery.h>

// Plomb AGM 12 V : 6 cellules, 100 Ah.
// ⚠️ 4ᵉ paramètre = résistance interne en mΩ PAR CELLULE (unité de
//    BatteryModel::R25_mOhm). 0 = défaut de la technologie (AGM : 8 mΩ/cellule,
//    soit 48 mΩ pour le pack). Passer ici une valeur « batterie » (5 mΩ)
//    donnerait 30 mΩ réels : 6× trop, et un OCV sur-corrigé sous courant.
Battery batt(TECH_AGM, 6, 100.0f, 0.0f);

uint32_t lastMs = 0;

// ⚠️ Ce sketch n'utilise QUE Serial.print/println : `Serial.printf` n'existe
//    pas sur AVR (Uno, Mega) — le garder rendrait l'exemple non portable.
//    Les clés passent par F() pour rester en flash sur AVR.
static void printKV(const __FlashStringHelper* cle, const char* val) {
    Serial.print(cle); Serial.println(val);
}

void setup() {
    Serial.begin(115200);
    delay(200);

    // Vérifie que les cinq dépendances sont bien celles épinglées.
    BatteryVersions v = batteryVersions();
    printKV(F("Battery       "), v.battery);
    printKV(F("CoulombsAh    "), v.coulombsAh);
    printKV(F("BatteryModels "), v.batteryModels);
    printKV(F("BatteryKalman "), v.batteryKalman);
    printKV(F("LifePredictor "), v.batteryLifePredictor);
    printKV(F("BatteryFusion "), v.batteryFusion);
    printKV(F("Versions conformes : "), batteryVersionsMatch() ? "OUI" : "NON");
    Serial.println();

    // Rendement faradique plomb : 0,90 en charge, 1,0 en décharge.
    batt.setEfficiency(0.90f, 1.00f);

    batt.begin();          // capacité neuve connue → le SOH est calculé
    lastMs = millis();
}

void loop() {
    uint32_t now = millis();
    float dt_s = (now - lastMs) / 1000.0f;
    if (dt_s < 1.0f) return;          // 1 Hz : largement assez ici
    lastMs = now;

    // ── CAPTEUR : remplacer par les lectures réelles ─────────────────────
    // Profil jouet : décharge lente de 12,6 V à 11,8 V, puis charge.
    static float t = 0.0f;
    t += dt_s;
    float voltage   = 12.6f - 0.8f * (0.5f - 0.5f * cosf(t / 3600.0f));
    float current   = -2.0f;                 // −2 A : décharge
    float temperature = 25.0f;               // °C
    // ─────────────────────────────────────────────────────────────────────

    if (!batt.update(voltage, current, temperature, dt_s)) return;

    Serial.print(F("V="));   Serial.print(voltage, 2);
    Serial.print(F(" I="));   Serial.print(current, 2);
    Serial.print(F(" | SoC=")); Serial.print(batt.soc(), 1);
    Serial.print(F(" (coul ")); Serial.print(batt.socCoulomb(), 1);
    Serial.print(F(", V "));    Serial.print(batt.socVoltage(), 1);
    Serial.print(F(") C="));    Serial.print(batt.capacity(), 2);
    Serial.print(F(" Ah  SOH="));
    if (batt.isLifeReady()) Serial.print(batt.soh(), 1);
    else                    Serial.print(F("n/a"));   // soh() vaut −1 sans capacité neuve
    Serial.print(F("%  "));     Serial.print(batt.chargeState());
    Serial.print(F("  ["));     Serial.print(batt.learningPhase());
    Serial.println(F("]"));

    if (batt.isStateDirty()) {
        // Ici : sauvegarder socData(), kalmanState(), life().getState() et
        // coulomb().serialize() avec Fo170/Persistance, puis :
        batt.clearStateDirty();
    }
}
