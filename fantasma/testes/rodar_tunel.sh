#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# The tunnel's two ends, without a console or a headset. Needs the NDK headers in build/testes/ndk (see rodar.sh).
set -e
cd "$(dirname "$0")"; mkdir -p ../build/testes
F="-std=gnu11 -Wall -Wextra -fsanitize=${SAN:-address,undefined} -O1 -g -Ifalso_android -I../build/testes/ndk"
gcc $F -Dtunel_iniciar=ps5_tunel_iniciar -c ../residente/tunel.c -o ../build/testes/tunel_ps5.o
gcc $F '-DTUN_PORTA_DO_APP(p)=((p)+1000)' -c ../app_quest/src/tunel.c -o ../build/testes/tunel_app.o
gcc $F teste_tunel.c ../build/testes/tunel_ps5.o ../build/testes/tunel_app.o -o ../build/testes/teste_tunel -lpthread
timeout 60 ../build/testes/teste_tunel
