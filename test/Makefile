# ============================================================
# test/Makefile — compilation et exécution des tests natifs
# (hôte, sans carte). Vérifie que la façade + 5 sous-modules
# compilent et produisent des grandeurs saines.
#
# Usage :
#   make -C test            # compile + exécute smoke_battery
#   make -C test run        # idem
#   make -C test clean      # supprime le binaire
#
# Les chemins sont relatifs au répertoire test/ (d'où les `..`).
# `Statistiques-Arduino` vit à côté du dépôt (`_GitHub/`), d'où `../..`.
# ============================================================

CXX      ?= g++
CXXFLAGS ?= -std=c++11 -Wall -Wextra

INC := -I. -I../src \
       -I../CoulombsAh/src -I../BatteryModels/src -I../BatteryKalman/src \
       -I../BatteryLifePredictor/src -I../BatteryFusion/src \
       -I../../Statistiques-Arduino/src

BIN := smoke_battery
SRC := smoke_battery.cpp

all: $(BIN)

$(BIN): $(SRC) Arduino.h
	$(CXX) $(CXXFLAGS) $(INC) $(SRC) -o $(BIN)

run: $(BIN)
	./$(BIN)

clean:
	rm -f $(BIN)

.PHONY: all run clean
