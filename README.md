
# Proyecto II: Co-diseño Hardware/Software de SoC con Hardware Personalizado para Reproductor de Audio Avanzado

## 1. Información General
* **Institución:** Instituto Tecnológico de Costa Rica
* **Escuela:** Ingeniería en Computadores
* **Curso:** CE-1113 Sistemas Empotrados
* **Profesor:** Dr.-Ing. Jeferson González Gómez
* **Fecha de entrega:** 30 de noviembre, 2026
* **Equipo:** Giancarlo Vega, Bryan Feng, Alisson Redondo, Sebastian Chaves

## 2. Descripción del Proyecto

El proyecto consiste en el co-diseño hardware/software de un SoC avanzado para un reproductor de audio portátil en una tarjeta Altera DE-SoC1, utilizando una metodología de diseño a nivel de sistema (System Level Design). El equipo aplicará un flujo de trabajo moderno que incluye el modelado de sistemas heterogéneos y el análisis de trade-offs para particionar funciones entre el procesador HPS y la lógica FPGA. Se implementará un sistema Bare Metal con acceso directo al hardware, evitando bibliotecas de abstracción (HAL) para desarrollar filtros digitales en tiempo real y controladores de almacenamiento personalizados. El enfoque técnico integra la gestión de metadatos y la lógica de reproducción con aceleradores de hardware dedicados, justificando cada decisión arquitectural basándose en el rendimiento y la latencia. 

## 3. Estructura Organizativa (Roles)

* **Giancarlo Vega:** Entorno de Quartus, control de reproducción de los botones, configuración de Platform Designer.
* **Bryan Feng:** NIOS, HPS, implementación inicial de PCM.
* **Alisson Redondo:** Boot de linux, acceso a las canciones de la tarjeta SD, implementación completa
* **Sebastian Chaves:** Códec del audio, filtros iniciales y el ADC del volumen. 


## 4. Matriz de Requerimientos

| Código | Categoría | Requerimiento | Descripción Detallada |
| :--- | :--- | :--- | :--- |
| **REQ-01** | Usuario | Reproducción de audio | El sistema debe soportar al menos 10 canciones almacenadas en una tarjeta SD, en formato WAV PCM de 16 bits y con frecuencias de muestreo de 8 kHz, 16 kHz y 44.1 kHz. |
| **REQ-02** | Usuario | Navegación de pistas | El reproductor debe permitir navegar secuencialmente entre las canciones mediante las funciones Anterior y Siguiente. Al finalizar una canción, debe iniciar automáticamente la siguiente. |
| **REQ-03** | Usuario | Selección de filtros | El sistema debe ofrecer al menos tres filtros digitales diferentes, seleccionables mediante switches físicos. El filtro activo debe poder cambiarse durante la reproducción. |
| **REQ-04** | Funcional | Módulo de hardware personalizado | Se debe diseñar e implementar un componente de hardware personalizado con registros de control, estado y datos, accesibles mediante una interfaz de memoria mapeada (Avalon-MM). |
| **REQ-05** | Funcional | Procesamiento DSP | Se deben implementar al menos tres filtros digitales seleccionables. Al menos uno debe ser un bloque DSP personalizado, diseñado e implementado en HDL dentro de la FPGA. Los filtros restantes pueden implementarse en software o mediante bloques de catálogo de FPGA. |
| **REQ-06** | Funcional | Interfaz de audio | El procesamiento y envío del flujo de audio hacia el códec debe realizarse mediante la FPGA, utilizando la IP de Audio de Platform Designer. El HPS no debe encargarse directamente de controlar el códec. |
| **REQ-07** | Funcional | Gestión de almacenamiento | El HPS (ARM Cortex-A9) debe ejecutar Linux desde la tarjeta SD y gestionar el acceso al sistema de archivos para localizar y leer los archivos de audio almacenados en ella. |
| **REQ-08** | Funcional | Parseo de metadatos | El software ejecutado en el HPS debe interpretar la información de los archivos WAV para obtener la duración y, cuando estén disponibles, el título, artista y álbum de cada canción. |
| **REQ-09** | Funcional | Visualización de información | El sistema debe mostrar los metadatos de la canción actual (título, artista, álbum), mediante una interfaz externa LCD, VGA o TFT. También debe mostrar el filtro activo y el número de canción actual respecto al total disponible. |
| **REQ-10** | Funcional | Control temporal | El sistema debe medir y visualizar el tiempo transcurrido de reproducción en formato MM:SS mediante los displays de siete segmentos de la tarjeta. La implementación del control temporal puede realizarse mediante temporizadores de hardware o contadores en software. |
| **REQ-11** | Funcional | Control de reproducción | El reproductor debe implementar las funciones Play, Pausa, Stop, Anterior y Siguiente mediante los botones físicos de la tarjeta. La detección de las pulsaciones debe utilizar interrupciones. |
| **REQ-12** | Funcional | Estado de reproducción | El sistema debe indicar claramente si el reproductor se encuentra en estado Reproduciendo, Pausado o Detenido. |
| **REQ-13** | Funcional | Control de volumen | El sistema debe permitir ajustar el volumen de reproducción mediante un potenciómetro conectado al conversor ADC AD7928 de la tarjeta, utilizando la IP ADC Controller de Platform Designer. |
| **REQ-14** | Funcional | Bypass de filtros | El sistema debe permitir desactivar el procesamiento de los filtros digitales, de forma que la señal de audio pueda reproducirse sin filtrado ni distorsiones audibles introducidas por el procesamiento DSP. |
| **REQ-15** | Funcional | Comunicación entre procesadores | El sistema debe implementar un mecanismo de comunicación entre el HPS y el Nios V/m que permita coordinar las solicitudes de reproducción, pausa, detención y navegación de pistas, así como comunicar los estados relevantes del reproductor. |
| **REQ-16** | Funcional | Transferencia de datos de audio | El sistema debe implementar un mecanismo de transferencia de bloques de muestras PCM desde el HPS hacia la FPGA. Este mecanismo debe permitir que la lógica de audio consuma las muestras a la frecuencia de reproducción correspondiente, sin depender de la temporización de Linux. |
| **REQ-17** | No Funcional | Tiempo de inicio | El sistema completo, incluyendo el arranque de Linux en el HPS y la inicialización del firmware del Nios V/m, debe estar operativo en un tiempo inferior a 10 segundos después de encender o reiniciar la tarjeta. |
| **REQ-18** | No Funcional | Latencia de control | El tiempo de respuesta del sistema ante las interrupciones generadas por los botones físicos debe ser inferior a 200 ms. |
| **REQ-19** | No Funcional | Latencia de filtros | El cambio dinámico entre filtros digitales durante la reproducción debe completarse en menos de 100 ms. |
| **REQ-20** | No Funcional | Estabilidad de reproducción | El sistema debe mantener una reproducción continua, sin interrupciones audibles ocasionadas por el vaciado de buffers, errores de sincronización o problemas de comunicación entre los componentes. |
| **REQ-21** | Restricción | Desarrollo Bare Metal | El firmware del Nios V/m debe desarrollarse en C Bare Metal y utilizar acceso directo a los periféricos mediante punteros a direcciones de memoria mapeada, evitando las funciones de abstracción del HAL y las macros `IORD`/`IOWR`. |
| **REQ-22** | Restricción | Procesamiento de audio en FPGA | La ruta de reproducción hacia el códec debe utilizar la lógica de la FPGA y la IP de Audio de Platform Designer. El HPS debe encargarse de la lectura y suministro de los datos de audio, no de generar directamente las señales de audio del códec. |
| **REQ-23** | Restricción | Procesadores del sistema | La arquitectura debe integrar tanto el HPS (ARM Cortex-A9 ejecutando Linux) como el procesador Nios V/m (ejecutando firmware Bare Metal), de acuerdo con las indicaciones del profesor. |
| **REQ-24** | Verificación | Verificación del hardware personalizado | El módulo de hardware personalizado y el filtro DSP implementado en HDL deben verificarse de forma aislada antes de su integración al sistema completo, mediante testbenches o rutinas de prueba de software. Se deben documentar los casos de prueba y sus resultados. |

## 5. Flujo de Trabajo en Git

### 5.1. Estrategia de Ramas
* `main`: Rama de producción (código estable).
* `development`: Rama de integración para el trabajo diario.
* `feat/nombre-tarea`: Desarrollo de nuevas funciones.
* `fix/nombre-error`: Corrección de fallos.

### 5.2. Convención de Commits (Conventional Commits)
Formato: `tipo(alcance): descripción`
* `feat`: Nueva funcionalidad.
* `fix`: Corrección de errores.
* `docs`: Cambios en README o documentación de atributos (DI/AC).
* `refactor`: Mejoras en código existente sin cambiar comportamiento.
* `chore`: Mantenimiento general del proyecto.
* `test`: Creación o actualización de pruebas.
* `ci`: Cambios en flujos de CI/CD.
* `build`: Cambios de compilación, toolchain o sistema de build.
* `perf`: Optimización de rendimiento.
* `style`: Cambios de estilo/formato sin impacto funcional.

### 5.3. Pull Requests
* Todo PR debe estar vinculado a un **Issue**.


# Guía de compilación y ejecución — Reproductor de audio V5

Proyecto II — Sistemas Empotrados · DE1-SoC · Quartus Prime Lite 25.1std

## 1. Arranque autónomo (demostración)

Con la tarjeta apagada, insertar la microSD preparada, bajar SW2, conectar la salida de audio, ajustar el potenciómetro y encender. U-Boot carga `de1_soc_audio_v5.rbf`, el Nios V/m ejecuta su firmware incorporado y Linux HPS inicia el reproductor automáticamente. No hace falta JTAG ni iniciar sesión.

## 2. Ubuntu: configurar el entorno

```bash
cd ~/Proyecto_2_Empotrados
source src/scripts/general/env.sh
```

Verificar herramientas:

```bash
command -v quartus_sh
command -v qsys-generate
command -v elf2hex
command -v arm-linux-gnueabihf-gcc
```

## 3. Ubuntu: compilar el firmware Bare Metal

Desde la raíz del repositorio:

```bash
bash src/sw/niosv_wav/build.sh
ls -lh src/sw/niosv_wav/out/wav_bridge.elf
```

El firmware se compila para Nios V/m (RISC-V), con inicialización propia y acceso directo a registros, sin HAL. La advertencia del linker sobre el segmento RWX apareció en la compilación funcional.

## 4. Ubuntu: compilar el programa Linux HPS

Desde la raíz del repositorio:

```bash
mkdir -p src/sw/hps_linux/out
arm-linux-gnueabihf-gcc -O2 -Wall -Wextra -static \
    src/sw/hps_linux/wav_fpga_player.c \
    src/sw/hps_linux/hps_player.c \
    src/sw/hps_linux/pcm_ring.c \
    src/sw/hps_linux/wav_reader.c \
    -o src/sw/hps_linux/out/wav_fpga_player_v4_arm
```

El ejecutable ARM conserva el nombre V4 porque no fue necesario modificarlo para la reproducción continua V5.

## 5. Ubuntu: generación completa de hardware (solo si cambió el hardware)

No es necesario repetir este paso para ejecutar el V5 ya generado. Si se regenera el hardware, después se debe incorporar el ELF actualizado según la sección 6.

```bash
cd ~/Proyecto_2_Empotrados
source src/scripts/general/env.sh
cd src/hw
qsys-generate firstSystem.qsys --synthesis=VERILOG \
    --output-directory="$PWD/gen" \
    --family="Cyclone V" --part=5CSEMA5F31C6
cd quartus_build
quartus_sh --flow compile de1_soc_audio
```

## 6. Ubuntu: incorporar el firmware Bare Metal al RBF

Desde la raíz del repositorio, con una base de compilación de Quartus válida y RAM configurada para inicialización (64 KiB, 32 bits):

```bash
cd ~/Proyecto_2_Empotrados
source src/scripts/general/env.sh
mkdir -p ~/Respaldos/Proyecto_2_Funcional
elf2hex \
    --input="$PWD/src/sw/niosv_wav/out/wav_bridge.elf" \
    --output="$HOME/Respaldos/Proyecto_2_Funcional/firstSystem_RAM_boot_v5.hex" \
    --base=0x00000000 --end=0x0000FFFF \
    --width=32 --little-endian-mem --record=4

cp ~/Respaldos/Proyecto_2_Funcional/firstSystem_RAM_boot_v5.hex \
    src/hw/gen/synthesis/submodules/firstSystem_RAM.hex
cp src/hw/gen/synthesis/submodules/{firstSystem_RAM.hex,csr_mlab.mif,debug_rom.mif} \
    src/hw/quartus_build/

cd src/hw/quartus_build
quartus_cdb de1_soc_audio --update_mif
```

Comprobar que no haya errores y que se procese `firstSystem_RAM.hex` antes de continuar:

```bash
quartus_asm de1_soc_audio
```

Si el ensamblado finaliza correctamente:

```bash
quartus_cpf -c de1_soc_audio.sof de1_soc_audio_v5.rbf
ls -lh de1_soc_audio.sof de1_soc_audio_v5.rbf
sha256sum de1_soc_audio_v5.rbf
```

Hash SHA-256 del RBF V5 probado el 30 de noviembre de 2026 (una recompilación puede producir un hash distinto):

```text
07d07ee521416f59013192b10b30f8324082616f50e6b4e62af2ed4dbbc0b66b
```

## 7. Ubuntu: preparar la microSD (solo si hace falta actualizarla)

Apagar la DE1-SoC de forma segura antes de retirar la tarjeta. Identificar el dispositivo; `/dev/sda1` fue la partición FAT en la computadora utilizada, pero puede cambiar.

```bash
lsblk -o NAME,SIZE,FSTYPE,MOUNTPOINTS
udisksctl mount -b /dev/sda1
SD="$(findmnt -n -o TARGET /dev/sda1)"
echo "$SD"
ls -lh "$SD"
df -h "$SD"
```

Ejecutar las copias únicamente después de comprobar que `SD` apunta a la microSD correcta. Preservar los archivos originales del sistema, el RBF V4 y los archivos de diagnóstico.

```bash
cp -v ~/Respaldos/Proyecto_2_Funcional/de1_soc_audio_v5.rbf "$SD/"
# Si se necesita instalar o actualizar el ejecutable ARM:
cp -v ~/Documentos/GitHub/Proyecto_2_Empotrados/src/sw/hps_linux/out/wav_fpga_player_v4_arm "$SD/"
mkdir -p "$SD/canciones"
cp -v ~/Musica/Proyecto_2/canciones_wav/*.wav "$SD/canciones/"
sync
ls -lh "$SD/canciones/"
sha256sum "$SD/de1_soc_audio_v5.rbf"
udisksctl unmount -b /dev/sda1
```

La tarjeta funcional ya contiene diez canciones PCM WAV de 16 bits, estéreo, 44.1 kHz. Los WAV de diagnóstico se conservaron en `pruebas_audio/`. No es necesario copiar canciones comerciales al repositorio Git.

## 8. Ubuntu: abrir la consola serial de Linux HPS / U-Boot

```bash
sudo screen /dev/ttyUSB0 115200
```

Si ya existe una sesión:

```bash
sudo screen -ls
sudo screen -d -r ID_DE_SESION
```

Para cerrar una sesión desde otra terminal:

```bash
sudo screen -S ID_DE_SESION -X quit
```

## 9. U-Boot: arranque manual y configuración persistente

Interrumpir el autoboot con espacio. En el prompt `SOCFPGA_CYCLONE5 #` (no en Ubuntu ni Linux HPS):

```text
printenv fpgaload
printenv bootcmd
```

Configuración V5 validada:

```text
setenv fpgaload 'fatload mmc 0:1 0x2000000 de1_soc_audio_v5.rbf && fpga load 0 0x02000000 ${filesize}'
setenv bootcmd 'run mmcload && run fpgaload && run bridge_enable_handoff && run mmcboot'
run bootcmd
```

Para guardar permanentemente, primero probar el arranque temporal. Después detener la reproducción, apagar/reiniciar de forma segura, interrumpir U-Boot, volver a establecer las variables anteriores y, antes de `run bootcmd`, ejecutar:

```text
saveenv
```

El resultado esperado es `Writing to MMC(0)... done`. La tarjeta actual ya tiene esta configuración persistente; no es necesario repetirla para la defensa. Se conserva `bootdelay=5` para recuperación.

Alternativa manual, si se requiere ejecutar cada etapa por separado (detenerse si alguna falla):

```text
run mmcload
fatload mmc 0:1 0x02000000 de1_soc_audio_v5.rbf
fpga load 0 0x02000000 ${filesize}
run bridge_enable_handoff
run mmcboot
```

Si aparece `bootcmd` con un carácter extraño, escribir el comando manualmente en la consola serial.

## 10. Linux HPS: verificar ejecución automática

Iniciar sesión como `root` en la consola serial. En el prompt `root@socfpga:~#`:

```sh
ps | grep wav_fpga
head -n 15 /tmp/audio_player.log
tail -n 5 /tmp/audio_player.log
cat /var/run/audio_player.pid
```

Monitorear en tiempo real (`Ctrl+C` sale del monitoreo, no del reproductor):

```sh
tail -f /tmp/audio_player.log
```

Ver secuencia de pistas:

```sh
grep 'track=' /tmp/audio_player.log | awk '{print $1}' | uniq
```

BusyBox requiere `head -n 15`, no `head -15`.

## 11. Linux HPS: ejecución manual

El servicio automático ya se encuentra instalado en la tarjeta funcional. No iniciar una segunda instancia del reproductor simultáneamente.

Primero subir SW2 y esperar que `tail -n 5 /tmp/audio_player.log` muestre `state=0` y `wr=rd`. Después:

```sh
/etc/init.d/audio_player stop
ps | grep wav_fpga
```

Comprobar que la instancia anterior terminó. Si la microSD aún no está montada:

```sh
mkdir -p /mnt/sdcard
mount -t vfat -o ro /dev/mmcblk0p1 /mnt/sdcard
```

Verificar y ejecutar con SW2 abajo:

```sh
ls -lh /mnt/sdcard/canciones/
/mnt/sdcard/wav_fpga_player_v4_arm /mnt/sdcard/canciones/*.wav
```

Para finalizar esta ejecución manual, subir SW2, comprobar el estado detenido y los contadores iguales en la salida, y luego pulsar Ctrl+C.

Para iniciar mediante el servicio en vez de manualmente (no ejecutar ambos a la vez):

```sh
/etc/init.d/audio_player start
```

Comprobar enlaces de inicio automático:

```sh
ls -l /etc/rc*.d/*audio_player
cat /etc/init.d/audio_player
```

La configuración SysVinit usa `S99audio_player` en rc5.d y `K01audio_player` en rc0.d y rc6.d. El servicio monta la SD en solo lectura si hace falta y ejecuta el catálogo WAV en segundo plano.

## 12. Controles físicos

| Control | Función |
|---|---|
| KEY0 | Reset FPGA (evitar durante la reproducción; no equivale a reiniciar Linux) |
| KEY1 | Play/Pause; reiniciar pista detenida con SW2 abajo |
| KEY2 | Siguiente canción |
| KEY3 | Canción anterior |
| SW2 | Stop (arriba); habilitar reproducción (abajo) |
| SW1:SW0 = 00 | Bypass |
| SW1:SW0 = 01 | Pasa-bajos FIR |
| SW1:SW0 = 10 | Pasa-altos |
| SW1:SW0 = 11 | Bass Boost |
| Potenciómetro | Volumen |
| Displays | Tiempo MM:SS |

## 13. Linux HPS: apagado seguro

Subir SW2 y comprobar que el reproductor esté detenido:

```sh
tail -n 5 /tmp/audio_player.log
```

Esperar `state=0` y `wr=rd`. Si el reproductor fue iniciado por el servicio:

```sh
/etc/init.d/audio_player stop
sync
poweroff
```

Esperar a que Linux complete el apagado antes de cortar alimentación o retirar la microSD. Para reiniciar, usar `reboot` en lugar de `poweroff` tras detener el reproductor y ejecutar `sync`.

## 14. Diagnóstico opcional: descarga JTAG del firmware

No es necesaria para la versión autónoma. Reservar para desarrollo con una configuración FPGA compatible y el HPS coordinado/detenido; reiniciar únicamente el Nios V mientras Linux usa la memoria compartida puede desincronizar el protocolo.

```bash
cd ~/Documentos/GitHub/Proyecto_2_Empotrados
source src/scripts/general/env.sh
bash src/scripts/nios/download.sh src/sw/niosv_wav/out/wav_bridge.elf
```

## 15. Estado y limitaciones

- Arranque autónomo V5, catálogo de diez canciones y avance continuo comprobados durante las pruebas físicas.
- Encendido en frío observado: 25 s; no demuestra cumplimiento del límite de inicio tras reset de 10 s.
- Latencias de botones, filtros y transición entre pistas pendientes de medición formal.
- Metadatos en interfaz externa pendientes. ADC funcional con calibración experimental; modelo exacto indicado por el enunciado no confirmado.
- Esta guía recopila los comandos de las sesiones de desarrollo; no se ha ejecutado una reconstrucción completa desde un clon limpio. El servicio instalado en Linux HPS y la configuración de U-Boot deben conservarse o reproducirse al preparar otra tarjeta.
  
# Diagrama de Arquitectura
<img width="526" height="886" alt="Captura desde 2026-11-30 14-25-06" src="https://github.com/user-attachments/assets/3b5d5a36-bef1-4b96-aba9-4ee7904b33c5" />

# Resultados 
https://github.com/user-attachments/assets/ecb6b90a-07af-4359-bd10-827c31f9f2d8


