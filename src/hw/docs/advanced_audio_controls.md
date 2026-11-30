# Controles avanzados: volumen ADC y tiempo MM:SS

## Arquitectura recomendada

```mermaid
flowchart LR
    AD7928[AD7928 canal externo] --> ADCIP[ADC Controller Avalon-MM]
    ADCIP --> NIOS[Nios bare-metal]
    NIOS -->|puntero directo| VOL[AudioVolumeScaler / VOLUME]
    PCM[PCM FIFO 16-bit] --> DSP[AudioFilter]
    DSP --> VOL
    VOL --> SER[AudioOutputSerializer]
    SER --> WM[WM8731]
    AUDIO[ sample_valid 48 kHz ] --> TIME[PlaybackTimeHex]
    TIME --> HEX[HEX0..HEX5]
```

Hay dos decisiones válidas para volumen:

1. **Software:** Nios lee el ADC y escribe `gain` en el módulo Avalon `AudioFilterControlAvalon` o en un PIO dedicado.
2. **Hardware:** `AudioVolumeScaler` recibe `gain` y escala cada canal antes del serializador.

Para evitar lógica duplicada se recomienda una única propiedad `gain` compartida y el escalador en hardware.

## Mapas de registros

Las bases siguientes son ejemplos hasta que Platform Designer genere la interfaz real:

| Slave | Offset | Nombre | Contrato |
|---|---:|---|---|
| ADC Controller | `0x00` | `SAMPLE` | Resultado 12 bits de la última conversión |
| ADC Controller | `0x04` | `STATUS` | Bit 0 = dato válido/conversión completada |
| ADC Controller | `0x08` | `CONTROL` | Canal de entrada `[2:0]` |
| Audio volume | `0x00` | `FILTER_SEL` | Modo existente de filtro |
| Audio volume | `0x04` | `VOLUME` | Ganancia `[7:0]`: `0` silencia, `255` casi unidad |
| HEX export | conductor plano | `HEX[27:0]` | Seis grupos de 7 segmentos activos en bajo |

La dirección física de cada slave se obtiene de `.sopcinfo`, del System Console o del reporte Platform Designer. No deben asumirse las direcciones placeholder usadas en `adc_volume_demo.c`.

## Integración en Platform Designer

1. Instalar/adicionar el ADC Controller compatible con el conversor físico; seleccionar canal `0` para el potenciómetro.
2. Conectar `clk` y `reset` del ADC al reloj/RESET de 50 MHz.
3. Exportar el Avalon-MM slave del ADC como interfaz del Nios.
4. Agregar `AudioFilterControlAvalon` al sistema o un wrapper Avalon nuevo con 32-bit data, `chipselect`, `address`, `write`, `read` y `writedata`.
5. Conservar un único propietario del volumen: Nios escribe, HDL escala.
6. Exportar `HEX[27:0]` si se usa PIO, o conectar directamente las siete señales por display al top de la placa.

## Conexión RTL propuesta

```systemverilog
wire signed [15:0] scaled_left;
wire signed [15:0] scaled_right;
wire scaled_valid;

AudioVolumeScaler volume_inst (
    .clk(audio_clk),
    .rst_n(audio_rst_n),
    .sample_in(filtered_sample),
    .sample_valid(filtered_valid),
    .gain(volume),
    .sample_out(scaled_left),
    .out_valid(scaled_valid)
);

assign scaled_right = scaled_left;

PlaybackTimeHex #(.TICKS_PER_SECOND(48000)) time_inst (
    .clk(audio_clk),
    .rst_n(audio_rst_n),
    .sample_valid(scaled_valid),
    .playing(1'b1),
    .reset_time(reset_time),
    .hex(hex_data)
);

assign HEX = hex_data;
```

Para audio estéreo se deben instanciar dos escaladores independientes o transformar uno para procesar los dos canales, porque el módulo provisto escala una sola muestra mono.

## Verificación aislada

Pruebas disponibles:

```sh
iverilog -g2012 -o tb_volume \
  src/hw/rtl/audio/AudioVolumeScaler.sv \
  src/hw/rtl/audio/tb_AudioVolumeScaler.sv
vvp tb_volume

iverilog -g2012 -o tb_hex \
  src/hw/rtl/PlaybackTimeHex.sv \
  src/hw/rtl/tb_PlaybackTimeHex.sv
vvp tb_hex
```

Casos mínimos:

- Ganancia cero da exactamente cero.
- `32767 * 255/256` da `32639`.
- `-32768 * 255/256` da `-32640`.
- Valores positivos/negativos extremos se saturan.
- `00:00`, `00:01`, `01:00` y `99:59` producen patrones HEX correctos.
- Silenciar muestra no altera el contador del tiempo.

## Saturación y distorsión

- Mantener PCM y coeficiente signed en 16/32 bits.
- Multiplicar antes de dividir y conservar 32 bits: `[-32768,32767] * 255` cabe en 32 bits.
- Escalar por `gain/256` evita división larga; `gain=255` es unidad práctica.
- Saturar para impedir wrap-around.
- Aplicar ganancia sólo después de filtros para evitar saturar antes y perder información.
- Evitar cambios bruscos: el ADC produce escalones; opcionalmente aplicar suavizado `gain[n]=(15gain[n-1]+raw)/16` en software.
- Para audio estéreo procesar cada canal por separado.
- El escalado completo de 4096 a 256 no necesita ganancia mayor que 1; si se desea una ganancia adicional, limitarla a `[0,255]` o ampliar la saturación y documentar el máximo.
