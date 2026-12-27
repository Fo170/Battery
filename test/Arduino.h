// ============================================================
// test/Arduino.h — shim minimal pour compiler la façade `Battery`
// (et ses cinq librairies filles, header-only) sur PC (hôte),
// sans carte ni SDK. Fournit : constrain(), min/max, math, stdio,
// types, PROGMEM/pgm_read_*, millis(), Serial.
//
// Ne vit QUE dans test/ : aucune des librairies n'inclut ce fichier
// en production (elles incluent <Arduino.h>, fourni par le SDK).
// ============================================================
#pragma once

#include <math.h>
#include <stdint.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <stdarg.h>

template <typename T> T constrain(T x, T a, T b) { return x < a ? a : (x > b ? b : x); }

#ifndef max
#define max(a, b) ((a) > (b) ? (a) : (b))
#endif
#ifndef min
#define min(a, b) ((a) < (b) ? (a) : (b))
#endif

// F() / PSTR() : macros Arduino (chaîne en flash). Sur hôte = identité.
#ifndef F
#define F(s) (s)
#endif
#ifndef PSTR
#define PSTR(s) (s)
#endif

// PROGMEM : sur l'hôte, la « flash » est la RAM, la lecture est directe.
// BatteryLifePredictor déclare ses tables PROGMEM et les lit par pgm_read_*.
#ifndef PROGMEM
#define PROGMEM
#endif
#ifndef pgm_read_byte
#define pgm_read_byte(p)  (*(const uint8_t*)(p))
#define pgm_read_word(p)  (*(const uint16_t*)(p))
#define pgm_read_dword(p) (*(const uint32_t*)(p))
#define pgm_read_float(p) (*(const float*)(p))
#define pgm_read_ptr(p)   (*(const void* const*)(p))
#endif

// Horloge hôte : millis() est utilisé par BatteryKalman (machines à états,
// portes temporelles). Pilotable par le test pour franchir les seuils.
static unsigned long g_host_millis = 0UL;
static inline unsigned long millis() { return g_host_millis; }
static inline unsigned long micros() { return g_host_millis * 1000UL; }
static inline void host_set_millis(unsigned long ms) { g_host_millis = ms; }
static inline void host_advance_millis(unsigned long d) { g_host_millis += d; }

// Serial minimal : aucune librairie n'écrit dessus (CoulombsAh 3.1.1 a
// neutralisé printDebug), mais le compilateur exige les symboles au cas où.
class __FlashStringHelper;
struct HostSerial {
    void begin(unsigned long) {}
    void print(const char* s) { fputs(s, stdout); }
    void print(float v)        { printf("%f", v); }
    void print(int v)          { printf("%d", v); }
    void print(unsigned long v){ printf("%lu", v); }
    void print(char c)         { fputc(c, stdout); }
    void print(const __FlashStringHelper* s) { fputs((const char*)s, stdout); }
    void print(float v, int dec) { printf("%.*f", dec, (double)v); }
    void println(const char* s) { fputs(s, stdout); fputc('\n', stdout); }
    void println(float v)       { printf("%f\n", v); }
    void println(int v)         { printf("%d\n", v); }
    void println(unsigned long v){ printf("%lu\n", v); }
    void println()              { fputc('\n', stdout); }
    void println(float v, int dec) { printf("%.*f\n", dec, (double)v); }
    void println(const __FlashStringHelper* s) { fputs((const char*)s, stdout); fputc('\n', stdout); }
    void printf(const char* f, ...) { va_list a; va_start(a, f); vprintf(f, a); va_end(a); }
};
static HostSerial Serial;
