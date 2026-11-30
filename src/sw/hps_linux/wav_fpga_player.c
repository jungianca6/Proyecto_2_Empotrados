#define _POSIX_C_SOURCE 200809L

#include "hps_player.h"

#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <time.h>
#include <unistd.h>

#define BRIDGE_SIZE 0x20000u

static volatile sig_atomic_t running = 1;

static void on_signal(int sig)
{
    (void)sig;
    running = 0;
}

static void sleep_ms(long ms)
{
    struct timespec ts = {ms / 1000, (ms % 1000) * 1000000L};
    nanosleep(&ts, NULL);
}

int main(int argc, char **argv)
{
    if (argc < 2) {
        fprintf(stderr,
                "Uso: %s archivo1.wav [archivo2.wav ...]\n",
                argv[0]);
        return 1;
    }

    const char *const *tracks =
        (const char *const *)(argv + 1);

    size_t track_count = (size_t)(argc - 1);

    signal(SIGINT, on_signal);
    signal(SIGTERM, on_signal);

    int fd = open("/dev/mem", O_RDWR | O_SYNC);
    if (fd < 0) {
        perror("No se pudo abrir /dev/mem");
        return 1;
    }

    void *map = mmap(
        NULL,
        BRIDGE_SIZE,
        PROT_READ | PROT_WRITE,
        MAP_SHARED,
        fd,
        (off_t)HPS_LWBRIDGE_BASE
    );

    if (map == MAP_FAILED) {
        perror("mmap del puente HPS-FPGA");
        close(fd);
        return 1;
    }

    volatile player_ctrl_t *ctrl =
        (volatile player_ctrl_t *)(
            (char *)map + HPS_CTRL_RAM_OFFSET
        );

    volatile uint32_t *pcm =
        (volatile uint32_t *)(
            (char *)map + HPS_PCM_RAM_OFFSET
        );

    /*
    * Nios V debe haber inicializado CTRL_RAM.
    * Se permite iniciar una nueva reproducción si
    * el protocolo está detenido y no tiene operaciones
    * ni muestras PCM pendientes.
    */
    if ((ctrl->magic != 0 &&
        ctrl->magic != PLAYER_MAGIC) ||
        ctrl->pcm_size != PCM_RING_WORDS ||
        ctrl->state != ST_STOPPED ||
        ctrl->cmd_seq != ctrl->ack_seq ||
        ctrl->evt_seq != ctrl->evt_ack ||
        ctrl->pcm_wr != ctrl->pcm_rd) {
        fprintf(stderr,
                "CTRL_RAM no presenta el estado inicial esperado.\n"
                "magic=%08X size=%u state=%u\n",
                (unsigned)ctrl->magic,
                (unsigned)ctrl->pcm_size,
                (unsigned)ctrl->state);

        munmap(map, BRIDGE_SIZE);
        close(fd);
        return 1;
    }

    hps_player_t player;

    if (hps_player_init(
        &player, ctrl, pcm, tracks, track_count) != 0) {
        fprintf(stderr, "Error al iniciar HPS player\n");
        munmap(map, BRIDGE_SIZE);
        close(fd);
        return 1;
    }

    printf("HPS player iniciado\n");
    printf("Canciones disponibles: %zu\n", track_count);

    for (size_t i = 0; i < track_count; ++i) {
        printf("[%zu] %s\n", i + 1, tracks[i]);
    }

    fflush(stdout);

    int started = 0;
    int finished = 0;
    unsigned ticks = 0;

    while (running) {
        hps_player_poll(&player);

        if (ctrl->state == ST_PLAYING)
            started = 1;

        /* Permanecer disponible para reiniciar una pista. */

        if (!started && ticks >= 10000u) {
            fprintf(stderr,
                    "Timeout esperando inicio de reproducción\n");
            break;
        }

        if (++ticks % 1000u == 0) {
            printf("track=%u/%u state=%u wr=%u rd=%u elapsed=%u\n",
                  (unsigned)(ctrl->track_idx + 1u),
                  (unsigned)ctrl->track_count,
                  (unsigned)ctrl->state,
                  (unsigned)ctrl->pcm_wr,
                  (unsigned)ctrl->pcm_rd,
                  (unsigned)ctrl->elapsed_sec);
            fflush(stdout);
        }

        sleep_ms(1);
    }

    finished =
        ctrl->state == ST_STOPPED &&
        ctrl->evt_seq == ctrl->evt_ack &&
        ctrl->cmd_seq == ctrl->ack_seq &&
        ctrl->pcm_wr == ctrl->pcm_rd;

    hps_player_close(&player);

    if (finished)
        printf("Reproducción finalizada\n");
    else
        printf("Reproducción interrumpida o incompleta\n");

    munmap(map, BRIDGE_SIZE);
    close(fd);

    return finished ? 0 : 1;
}
