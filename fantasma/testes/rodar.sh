#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 LPZ (NexoVR). Additional terms under GPL section 7: see NOTICE.md
# No Ubuntu (WSL): confere as respostas falsas sem o console.
set -e
cd "$(dirname "$0")"; mkdir -p ../build/testes
gcc -std=gnu11 -Wall -Wextra -fsanitize=address,undefined -O1 -g -DFAN_SEM_REDE teste_fantasma.c ../src/fantasma.c -o ../build/testes/teste_fantasma -lm -lpthread
../build/testes/teste_fantasma
gcc -std=gnu11 -Wall -Wextra -fsanitize=address,undefined -O1 -g teste_cabeca.c ../src/cabeca.c ../src/cabeca_rede.c ../src/fantasma.c -o ../build/testes/teste_cabeca -lm -lpthread
../build/testes/teste_cabeca
gcc -std=gnu11 -w -ffunction-sections -Wl,--gc-sections -fsanitize=address,undefined -O1 -g -DFAN_SEM_REDE -I../engine/media/include -I../engine/include -I../src desenho_maos.c ../src/fantasma.c -Wl,--unresolved-symbols=ignore-all -o ../build/testes/desenho_maos -lm -lpthread
../build/testes/desenho_maos
gcc -std=gnu11 -Wall -Wextra -fsanitize=address,undefined -O1 -g teste_avisos.c -o ../build/testes/teste_avisos
../build/testes/teste_avisos
gcc -std=gnu11 -Wall -Wextra -O1 -g teste_vr_start.c -o ../build/testes/teste_vr_start -lpthread
../build/testes/teste_vr_start
gcc -std=gnu11 -Wall -Wextra -fsanitize=address,undefined -O1 -g teste_captura_troca.c -o ../build/testes/teste_captura_troca -lpthread
../build/testes/teste_captura_troca
gcc -std=gnu11 -Wall -Wextra -O1 teste_canto.c -o ../build/testes/teste_canto
../build/testes/teste_canto
gcc -std=gnu11 -Wall -Wextra -fsanitize=address,undefined -O1 -g teste_abertura.c -o ../build/testes/teste_abertura
../build/testes/teste_abertura
gcc -std=gnu11 -Wall -Wextra -fsanitize=address,undefined -O1 -g teste_aparelho.c -o ../build/testes/teste_aparelho
../build/testes/teste_aparelho
# every setting of the picture's program is looked up: one that is not stays 0 there, and a brightness of 0 is a black picture
for n in $(sed -n 's/^static struct { GLint \(.*\); } u_im;.*/\1/p' ../app_quest/src/desenho.c | tr -d ','); do
    grep -q "U($n);" ../app_quest/src/desenho.c || { echo "FALHOU: desenho.c never looks up u_im.$n"; exit 1; }
done
gcc -std=gnu11 -Wall -Wextra -fsanitize=address,undefined -O1 -g teste_offset.c -o ../build/testes/teste_offset -lm
../build/testes/teste_offset
gcc -std=gnu11 -Wall -Wextra -fsanitize=address,undefined -O1 -g teste_stick_chord.c -o ../build/testes/teste_stick_chord
../build/testes/teste_stick_chord
gcc -std=gnu11 -Wall -Wextra -fsanitize=address,undefined -O1 -g teste_pad_haptics.c -o ../build/testes/teste_pad_haptics -lm
../build/testes/teste_pad_haptics
sed 's/\r$//' ../residente/biblioteca.c | sed -n '/^typedef struct.* lnc_param;/p;/^static struct {/,/^} L;/p;/^static uint32_t aberto(/,/^}/p;/^static int mudou_de_ideia(/p;/^static void abrir_jogo(/,/^}/p' > ../build/abrir_real.inc
gcc -std=gnu11 -Wall -Wextra -fsanitize=address,undefined -O1 -g teste_vr1.c -o ../build/testes/teste_vr1 -lpthread
../build/testes/teste_vr1
sed 's/\r$//' ../vr1/ghost/ps4/payload/main.c | sed -n '/^static struct sockaddr_in ctl_addr(/,/^}/p;/^static void \*nexo_porta(/,/^}/p' > ../build/porta_real.inc
gcc -std=gnu11 -Wall -Wextra -fsanitize=address,undefined -O1 -g teste_vr1_porta.c -o ../build/testes/teste_vr1_porta -lpthread
../build/testes/teste_vr1_porta
gcc -std=gnu11 -Wall -Wextra -fsanitize=address,undefined -O1 -g teste_saltos.c -o ../build/testes/teste_saltos
gcc -O1 -fPIC -shared -fcf-protection=none -Wl,-z,lazy -Wl,-z,norelro teste_cabeca.c ../src/cabeca.c -o ../build/testes/saltos_reais.so
../build/testes/teste_saltos ../build/testes/saltos_reais.so
sh ./rodar_religar.sh
gcc -std=gnu11 -Wall -Wextra -fsanitize=address,undefined -O1 -g -Ifalso_android teste_relatorio.c -o ../build/testes/teste_relatorio -lpthread
../build/testes/teste_relatorio
[ -d ../build/testes/raiz ] && find ../build/testes/raiz -depth -type d -empty -delete
gcc -std=gnu11 -Wall -Wextra -fsanitize=address,undefined -O1 -g teste_relatos.c -o ../build/testes/teste_relatos
../build/testes/teste_relatos
# o menu de verdade precisa dos cabecalhos do NDK (GLES3, KHR, jni.h): sem eles em build/testes/ndk, pula
if [ -f ../build/testes/ndk/jni.h ]; then
gcc -std=gnu11 -Wall -Wextra -fsanitize=address,undefined -O1 -g -Ifalso_android -I../build/testes/ndk teste_atualizar.c -o ../build/testes/teste_atualizar -lm -lpthread -Wl,--unresolved-symbols=ignore-all
../build/testes/teste_atualizar
sh ./rodar_tunel.sh
fi
