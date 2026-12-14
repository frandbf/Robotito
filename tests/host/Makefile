# Pruebas en el computador del código de Robotito que no toca hardware.
#   make -C tests/host        compila y corre todo (con AddressSanitizer y UBSan)
CXX ?= c++
# -ffp-contract=off: sin FMA (multiplicar y sumar en un paso), como el Cortex-M0 de la placa.
# Con FMA, el Mac redondea distinto que Robotito y las pruebas de matematica.cpp mienten.
CXXFLAGS ?= -std=c++17 -O1 -g -Wall -Wextra -Werror -fno-omit-frame-pointer -ffp-contract=off \
            -fsanitize=address,undefined -fno-sanitize-recover=all
FUENTES := principal.cpp $(wildcard probar_*.cpp)

# Se recompila siempre (tarda poco): así nunca corre un programa de pruebas viejo.
probar:
	$(CXX) $(CXXFLAGS) -I. -o pruebas $(FUENTES) -lm
	./pruebas

.PHONY: probar
