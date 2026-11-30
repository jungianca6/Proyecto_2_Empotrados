#!/usr/bin/env bash
# Compila el firmware de prueba. Requiere riscv32-unknown-elf-gcc en el PATH
# (source src/scripts/general/env.sh). CROSS permite usar otro prefijo.
set -e
cd "$(dirname "$0")"
CROSS=${CROSS:-riscv32-unknown-elf-}
mkdir -p out
"${CROSS}gcc" -march=rv32i_zicsr -mabi=ilp32 -Os -Wall -Wextra -Werror \
    -ffreestanding -nostdlib -msmall-data-limit=0 -I ../common \
    -T link.ld -Wl,--no-relax start.S dsp_test.c -lgcc -o out/dsp_test.elf
"${CROSS}size" out/dsp_test.elf
echo "ELF: $PWD/out/dsp_test.elf"
