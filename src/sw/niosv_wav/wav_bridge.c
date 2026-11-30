#include <stdint.h>
#include "player_proto.h"

#define REG32(a) (*(volatile uint32_t *)(uintptr_t)(a))

#define MTIME       REG32(0x00020000u)
#define LEDS        REG32(0x00020040u)
#define HEX_DISPLAY REG32(0x00020050u)
#define SWITCHES    REG32(0x00020060u)
#define BTN_IRQ_MASK REG32(0x00020078u)
#define BTN_EDGE     REG32(0x0002007Cu)

#define KEY_PLAY_PAUSE 0x02u
#define KEY_NEXT       0x04u
#define KEY_PREVIOUS   0x08u
#define SW_STOP        0x04u

#define KEY_MASK \
    (KEY_PLAY_PAUSE | KEY_NEXT | KEY_PREVIOUS)
#define BUTTON_IRQ_CAUSE 0x80000010u

#define DSP(off)    REG32(0x00020100u + (off))

#define DSP_CONTROL DSP(0x00)
#define DSP_FILTER  DSP(0x08)
#define DSP_RATE    DSP(0x14)
#define DSP_PCM_WR  DSP(0x18)
#define DSP_PCM_RD  DSP(0x1C)
#define DSP_COUNT   DSP(0x20)
#define DSP_VOLUME  DSP(0x28)
#define DSP_ID      DSP(0x2C)

#define ADC_START   REG32(0x00020200u)
#define ADC_AUTO    REG32(0x00020204u)
#define ADC_CH7     REG32(0x0002021Cu)

#define ADC_MASK    0x0FFFu
#define ADC_MIN     3100u
#define ADC_MAX     4095u

static uint32_t current_volume = 0u;
static uint32_t adc_tick = 0u;
static uint32_t adc_pending = 0u;

#define CTRL ((volatile player_ctrl_t *)NIOSV_CTRL_RAM_BASE)

#define DSP_ENABLE 1u
#define DSP_CLEAR  2u

static void barrier(void)
{
    __asm__ volatile ("fence iorw, iorw" ::: "memory");
}

static void adc_setup(void)
{
    ADC_AUTO = 0u;
    ADC_START = 1u;

    barrier();

    adc_tick = MTIME;
    adc_pending = 1u;
}

static void update_volume(void)
{
    uint32_t now = MTIME;

    if (adc_pending) {

        /* Esperar 10 ms por la conversion. */
        if ((uint32_t)(now - adc_tick) < 500000u)
            return;

        uint32_t raw = ADC_CH7 & ADC_MASK;
        uint32_t volume;

        if (raw >= ADC_MAX)
            volume = 0u;
        else if (raw <= ADC_MIN)
            volume = 256u;
        else
            volume = ((ADC_MAX - raw) * 256u)
                   / (ADC_MAX - ADC_MIN);

        if (volume != current_volume) {
            current_volume = volume;
            DSP_VOLUME = volume;
        }

        adc_pending = 0u;
        adc_tick = now;

    } else {

        if ((uint32_t)(now - adc_tick) >= 500000u) {
            ADC_START = 1u;
            barrier();

            adc_pending = 1u;
            adc_tick = now;
        }
    }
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

static volatile uint32_t button_events = 0;
static uint32_t last_button_tick = 0;

/* Rutina de interrupcion Bare Metal. */
void __attribute__((interrupt("machine"), aligned(4)))
player_irq_handler(void)
{
    uint32_t cause;

    __asm__ volatile ("csrr %0, mcause" : "=r"(cause));

    if (cause != BUTTON_IRQ_CAUSE) {
        uint32_t pc;
        __asm__ volatile ("csrr %0, mepc" : "=r"(pc));
        trap_report(cause, pc);
        return;
    }

    uint32_t captured = BTN_EDGE;

    /* Reconocer la interrupcion del PIO. */
    BTN_EDGE = 0;
    barrier();

    uint32_t now = MTIME;

    /* Antirrebote de 50 ms. */
    if ((uint32_t)(now - last_button_tick) >= 2500000u) {
        button_events |= captured & KEY_MASK;
        last_button_tick = now;
    }
}

static void buttons_setup(void)
{
    __asm__ volatile ("csrci mstatus, 8" ::: "memory");

    BTN_IRQ_MASK = 0;
    BTN_EDGE = 0;

    button_events = 0;
    last_button_tick = MTIME - 2500000u;

    uintptr_t handler = (uintptr_t)player_irq_handler;

    __asm__ volatile (
        "csrw mtvec, %0" :: "r"(handler) : "memory"
    );

    BTN_IRQ_MASK = KEY_MASK;

    uint32_t irq_mask = 1u << 16;

    barrier();

    __asm__ volatile (
        "csrw mie, %0" :: "r"(irq_mask) : "memory"
    );

    __asm__ volatile ("csrsi mstatus, 8" ::: "memory");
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

static void request_track(uint32_t index);

static void request_stop(void)
{
    stop_dsp();

    uint32_t rd = DSP_PCM_RD;

    DSP_PCM_WR = rd;
    CTRL->pcm_rd = rd;
    CTRL->elapsed_sec = 0;

    display_time(0);

    CTRL->state = ST_STOPPED;
    CTRL->evt = EVT_REQ_STOP;

    LEDS = 0x055u;

    barrier();
    CTRL->evt_seq++;
}

static void process_buttons(void)
{
    uint32_t events;
    uint32_t previous_status;

    /* Lectura y limpieza atomica respecto a la ISR. */
    __asm__ volatile (
        "csrrci %0, mstatus, 8"
        : "=r"(previous_status)
        :
        : "memory"
    );

    events = button_events;
    button_events = 0;

    if (previous_status & 8u) {
        __asm__ volatile ("csrsi mstatus, 8" ::: "memory");
    }

    /* No cambiar de pista durante una carga pendiente. */
    if (CTRL->state == ST_LOADING ||
        CTRL->evt_seq != CTRL->evt_ack ||
        CTRL->cmd_seq != CTRL->ack_seq)
        return;

    if (SWITCHES & SW_STOP) {
        if (CTRL->state == ST_PLAYING ||
            CTRL->state == ST_PAUSED)
            request_stop();

        return;
    }

    if (CTRL->state == ST_STOPPED) {
        if ((events & KEY_PLAY_PAUSE) &&
            CTRL->track_count > 0u)
            request_track(CTRL->track_idx);

        return;
    }

    if (CTRL->state == ST_PLAYING ||
        CTRL->state == ST_PAUSED) {

        uint32_t count = CTRL->track_count;
        uint32_t index = CTRL->track_idx;

        if (count > 0u) {

            if (events & KEY_NEXT) {

                uint32_t next = (index + 1u) % count;

                request_track(next);
                return;
            }

            if (events & KEY_PREVIOUS) {

                uint32_t previous =
                    (index == 0u) ? count - 1u : index - 1u;

                request_track(previous);
                return;
            }
        }
    }

    if (!(events & KEY_PLAY_PAUSE))
        return;
    if (CTRL->state == ST_PLAYING) {

        stop_dsp();

        CTRL->pcm_rd = DSP_PCM_RD;

        if (CTRL->sample_rate != 0) {
            CTRL->elapsed_sec =
                DSP_COUNT / CTRL->sample_rate;

            display_time(CTRL->elapsed_sec);
        }

        barrier();
        CTRL->state = ST_PAUSED;

        LEDS = 0x003u;

    } else if (CTRL->state == ST_PAUSED) {

        DSP_PCM_WR = CTRL->pcm_wr;

        DSP_CONTROL = DSP_ENABLE;

        CTRL->state = ST_PLAYING;

        LEDS = 0x00Fu;
    }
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

static void request_track(uint32_t index)
{
    if (index >= CTRL->track_count)
        return;

    /* No sobrescribir operaciones pendientes. */
    if (CTRL->evt_seq != CTRL->evt_ack ||
        CTRL->cmd_seq != CTRL->ack_seq)
        return;

    /* Detener el consumo de muestras de la pista anterior. */
    stop_dsp();

    uint32_t rd = DSP_PCM_RD;

    DSP_PCM_WR = rd;
    CTRL->pcm_rd = rd;

    CTRL->track_idx = index;
    CTRL->state = ST_LOADING;
    CTRL->elapsed_sec = 0;

    display_time(0);

    LEDS = 0x007u;

    /* Solicitar al HPS la nueva pista. */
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
    DSP_VOLUME = current_volume;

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
            request_track(0u);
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

        barrier();

        /* Confirmar que no quedan muestras pendientes. */
        if (rd != CTRL->pcm_wr)
            return;

        /* Esperar operaciones pendientes entre HPS y Nios V. */
        if (CTRL->evt_seq != CTRL->evt_ack ||
            CTRL->cmd_seq != CTRL->ack_seq)
            return;

        /* Stop tiene prioridad sobre el avance automatico. */
        if ((SWITCHES & SW_STOP) || CTRL->track_count == 0u) {
            request_stop();
            return;
        }

        /* Reproduccion continua y circular. */
        uint32_t next =
            (CTRL->track_idx + 1u) % CTRL->track_count;

        request_track(next);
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
    buttons_setup();
    adc_setup();

    /* LED0: firmware listo, esperando Linux. */
    LEDS = 1u;

    uint32_t last_tick = MTIME;

    while (1) {
        if (CTRL->magic != PLAYER_MAGIC)
            continue;

        process_command();
        process_buttons();

        /* Actualizar reproducción aproximadamente cada 1 ms. */
        uint32_t now = MTIME;

        if ((uint32_t)(now - last_tick) >= 50000u) {
            last_tick = now;

            update_volume();
            update_playback();
        }
    }
}
