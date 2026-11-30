#include <stdint.h>
#include "player_proto.h"

#define REG32(a) (*(volatile uint32_t *)(uintptr_t)(a))

#define MTIME       REG32(0x00020000u)
#define LEDS        REG32(0x00020040u)
#define HEX_DISPLAY REG32(0x00020050u)
#define SWITCHES    REG32(0x00020060u)
#define DSP(off)    REG32(0x00020100u + (off))

#define DSP_CONTROL DSP(0x00)
#define DSP_FILTER  DSP(0x08)
#define DSP_RATE    DSP(0x14)
#define DSP_PCM_WR  DSP(0x18)
#define DSP_PCM_RD  DSP(0x1C)
#define DSP_COUNT   DSP(0x20)
#define DSP_VOLUME  DSP(0x28)
#define DSP_ID      DSP(0x2C)

#define CTRL ((volatile player_ctrl_t *)NIOSV_CTRL_RAM_BASE)

#define DSP_ENABLE 1u
#define DSP_CLEAR  2u

static void barrier(void)
{
    __asm__ volatile ("fence iorw, iorw" ::: "memory");
}

/* La rutina de arranque existente llama a esta función ante una trampa. */
void trap_report(uint32_t cause, uint32_t pc)
{
    (void)cause;
    (void)pc;
    DSP_CONTROL = 0;
    LEDS = 0x200u;

    while (1) { }
}

/* Patrones de siete segmentos activos en bajo. */
static const uint8_t hex_digits[10] = {
    0x40, /* 0 */
    0x79, /* 1 */
    0x24, /* 2 */
    0x30, /* 3 */
    0x19, /* 4 */
    0x12, /* 5 */
    0x02, /* 6 */
    0x78, /* 7 */
    0x00, /* 8 */
    0x10  /* 9 */
};

/* Mostrar tiempo de reproduccion en formato MM:SS. */
static void display_time(uint32_t elapsed)
{
    if (elapsed > 5999u)
        elapsed = 5999u;

    uint32_t minutes = elapsed / 60u;
    uint32_t seconds = elapsed % 60u;

    uint32_t m10 = minutes / 10u;
    uint32_t m1  = minutes % 10u;
    uint32_t s10 = seconds / 10u;
    uint32_t s1  = seconds % 10u;

    HEX_DISPLAY =
        ((uint32_t)hex_digits[m10] << 21) |
        ((uint32_t)hex_digits[m1]  << 14) |
        ((uint32_t)hex_digits[s10] << 7)  |
        ((uint32_t)hex_digits[s1]);
}

static void stop_dsp(void)
{
    DSP_CONTROL = 0;

    /* Esperar a que el secuenciador termine una operación pendiente. */
    uint32_t t0 = MTIME;
    while ((uint32_t)(MTIME - t0) < 50000u) { }
}

/* Reinicio inicial: debe ejecutarse antes de iniciar la aplicación HPS. */
static void initialize_shared_memory(void)
{
    volatile uint32_t *words = (volatile uint32_t *)CTRL;

    for (uint32_t i = 0; i < sizeof(player_ctrl_t) / 4u; ++i)
        words[i] = 0;

    CTRL->state = ST_STOPPED;
    CTRL->pcm_size = PCM_RING_WORDS;
    CTRL->pcm_rd = DSP_PCM_RD;
    CTRL->pcm_wr = DSP_PCM_RD;

    barrier();
}

static void request_first_track(void)
{
    stop_dsp();

    uint32_t rd = DSP_PCM_RD;

    CTRL->pcm_rd = rd;
    CTRL->pcm_wr = rd;
    CTRL->track_idx = 0;
    CTRL->state = ST_LOADING;
    CTRL->elapsed_sec = 0;
    display_time(0);
    CTRL->hps_flags = 0;

    CTRL->evt = EVT_REQ_LOAD;

    barrier();
    CTRL->evt_seq++;
}

static void start_track(void)
{
    uint32_t rd = DSP_PCM_RD;
    uint32_t wr = CTRL->pcm_wr;
    uint32_t available = wr - rd;
    uint32_t rate = CTRL->sample_rate;

    if (available == 0 || available > PCM_RING_WORDS ||
        rate == 0 || rate > 48000u) {
        CTRL->state = ST_STOPPED;
        LEDS = 0x100u;
        return;
    }

    stop_dsp();

    DSP_RATE = rate;
    uint32_t filter = SWITCHES & 0x03u;

    DSP_FILTER = filter;
    CTRL->filter = filter;
    DSP_VOLUME = 256;

    DSP_PCM_WR = wr;

    /* CLEAR limpia el procesamiento, pero NO reinicia DSP_PCM_RD. */
    DSP_CONTROL = DSP_CLEAR;

    /* Esperar a que el hardware procese CLEAR. */
    while (DSP_CONTROL & DSP_CLEAR) { }

    DSP_CONTROL = DSP_ENABLE;

    CTRL->state = ST_PLAYING;
    LEDS = 0x00Fu;
}

static void process_command(void)
{
    uint32_t seq = CTRL->cmd_seq;

    if (seq == CTRL->ack_seq)
        return;

    barrier();

    uint32_t cmd = CTRL->cmd;

    if (cmd == CMD_LIST_READY) {
        if (CTRL->track_count > 0 &&
            CTRL->state == ST_STOPPED) {
            /*
             * Confirmar primero LIST_READY.
             * Así Linux puede atender el evento de carga.
             */
            CTRL->ack_seq = seq;
            barrier();
            request_first_track();
            return;
        }
    } else if (cmd == CMD_TRACK_READY) {
        if (CTRL->state == ST_LOADING)
            start_track();
    } else if (cmd == CMD_TRACK_ERROR) {
        stop_dsp();
        CTRL->state = ST_STOPPED;
        LEDS = 0x100u;
    }

    barrier();
    CTRL->ack_seq = seq;
}

static void update_playback(void)
{
    if (CTRL->state != ST_PLAYING)
        return;

    /* Seleccion dinamica mediante SW1 y SW0. */
    uint32_t filter = SWITCHES & 0x03u;

    if (filter != CTRL->filter) {
        DSP_FILTER = filter;
        barrier();
        CTRL->filter = filter;
    }

    /*
     * El DSP solo debe conocer muestras ya publicadas por Linux.
     */
    uint32_t wr = CTRL->pcm_wr;
    DSP_PCM_WR = wr;

    /*
     * Publicar las muestras realmente consumidas
     * para liberar espacio en el anillo del HPS.
     */
    uint32_t rd = DSP_PCM_RD;
    barrier();
    CTRL->pcm_rd = rd;

    uint32_t rate = CTRL->sample_rate;
    if (rate != 0) {
        CTRL->elapsed_sec = DSP_COUNT / rate;
        display_time(CTRL->elapsed_sec);
    }

    /*
     * EOF solo significa que Linux terminó de escribir.
     * Esperamos hasta consumir el último bloque.
     */
    if ((CTRL->hps_flags & HPS_FLAG_EOF) && rd == wr) {
        stop_dsp();
        CTRL->state = ST_STOPPED;
        LEDS = 0x055u;
    }
}

int main(void)
{
    LEDS = 0;

    stop_dsp();

    if (DSP_ID != 0x44535031u) {
        LEDS = 0x200u;
        while (1) { }
    }

    DSP_PCM_WR = DSP_PCM_RD;
    initialize_shared_memory();
    display_time(0);

    /* LED0: firmware listo, esperando Linux. */
    LEDS = 1u;

    uint32_t last_tick = MTIME;

    while (1) {
        if (CTRL->magic != PLAYER_MAGIC)
            continue;

        process_command();

        /* Actualizar reproducción aproximadamente cada 1 ms. */
        uint32_t now = MTIME;

        if ((uint32_t)(now - last_tick) >= 50000u) {
            last_tick = now;
            update_playback();
        }
    }
}
