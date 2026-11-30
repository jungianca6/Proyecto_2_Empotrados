#!/usr/bin/env bash
set -euo pipefail

cd "$(dirname "$0")"

CROSS=${CROSS:-riscv32-unknown-elf-}

mkdir -p out

"${CROSS}gcc" \
    -march=rv32i_zicsr \
    -mabi=ilp32 \
    -Os -Wall -Wextra -Werror \
    -ffreestanding -nostdlib \
    -msmall-data-limit=0 \
    -I ../common \
    -T ../niosv_test/link.ld \
    -Wl,--no-relax \
    ../niosv_test/start.S \
    wav_bridge.c \
    -lgcc \
    -o out/wav_bridge.elf

"${CROSS}size" out/wav_bridge.elf

echo "Firmware generado: $PWD/out/wav_bridge.elf"
