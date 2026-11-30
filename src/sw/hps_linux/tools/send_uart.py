#!/usr/bin/env python3
import gzip
import hashlib
import pathlib
import sys
import time

import serial

PORT = "/dev/ttyUSB0"
BAUD = 115200

SOURCE = pathlib.Path("src/sw/hps_linux/out/check_bridges_arm")
DEST = "/tmp/check_bridges_arm"

original = SOURCE.read_bytes()
payload = gzip.compress(original, compresslevel=9, mtime=0)
digest = hashlib.md5(original).hexdigest()

print("Original:", len(original), "bytes")
print("Comprimido:", len(payload), "bytes")
print("MD5 esperado:", digest)

ready = b"\x02GO\x03"
done = b"\x02DONE\x03"

with serial.Serial(
    PORT,
    BAUD,
    timeout=0.2,
    write_timeout=10,
    xonxoff=False,
    rtscts=False,
    dsrdtr=False,
) as ser:

    time.sleep(0.3)
    ser.reset_input_buffer()

    # Despertar la consola antes de enviar el comando.
    ser.write(b"\n")
    time.sleep(0.3)
    ser.reset_input_buffer()

    command = (
        "stty raw -echo; "
        "printf '\\002GO\\003'; "
        f"dd of={DEST}.gz bs=1 count={len(payload)} "
        "2>/tmp/uart_dd.log; "
        "stty sane; "
        f"gunzip -c {DEST}.gz > {DEST}; "
        f"md5sum {DEST}; "
        "printf '\\002DONE\\003\\n'\n"
    )

    ser.write(command.encode("ascii"))

    print("Esperando confirmación del HPS...")
    buffer = bytearray()
    deadline = time.monotonic() + 20

    while ready not in buffer:
        if time.monotonic() > deadline:
            sys.exit("ERROR: HPS no confirmó recepción.")
        buffer.extend(ser.read(4096))
        if len(buffer) > 16384:
            del buffer[:-8192]

    print("HPS preparado. Enviando datos...")

    # Envío con pausas para proteger el búfer serial.
    for offset in range(0, len(payload), 64):
        ser.write(payload[offset:offset + 64])
        ser.flush()
        time.sleep(0.012)

        if offset and offset % 32768 < 64:
            print(f"Enviados {offset}/{len(payload)} bytes")

    print("Archivo enviado. Esperando verificación...")

    buffer = bytearray()
    deadline = time.monotonic() + 120

    while done not in buffer:
        if time.monotonic() > deadline:
            sys.exit("ERROR: No llegó la confirmación final.")
        buffer.extend(ser.read(4096))

    output = buffer.decode("ascii", errors="replace")
    print(output)

    if digest not in output:
        sys.exit("ERROR: MD5 incorrecto. NO ejecutar el archivo.")

    print("OK: transferencia íntegra y MD5 correcto.")
