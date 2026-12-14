# Pruebas en el computador del código de Robotito que no toca hardware.
#   make -C tests/host        compila y corre todo (con AddressSanitizer y UBSan)
CXX ?= c++
CXXFLAGS ?= -std=c++17 -O1 -g -Wall -Wextra -Werror -fno-omit-frame-pointer \
            -fsanitize=address,undefined -fno-sanitize-recover=all
FUENTES := principal.cpp $(wildcard probar_*.cpp)

# Se recompila siempre (tarda poco): así nunca corre un programa de pruebas viejo.
probar:
	$(CXX) $(CXXFLAGS) -I. -o pruebas $(FUENTES) -lm
	./pruebas

.PHONY: probar
