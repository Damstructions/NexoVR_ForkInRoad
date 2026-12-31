#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# On Ubuntu (WSL), after construir_residente.sh: the layers of Resident Evil 4, drawn by the real program. sh testes/rodar_layers.sh [picture.ppm]
set -e
cd "$(dirname "$0")"; mkdir -p ../build/testes
gcc -std=gnu11 -w -O1 -g -msse2 -DFAN_FRAME_US_PADRAO=16667u -I../src -I../modulo teste_layers.c ../src/fantasma.c ../build/modulo/espelho_pc.o \
    -Wl,--unresolved-symbols=ignore-all -o ../build/testes/teste_layers -lm -lpthread
../build/testes/teste_layers "$@"
