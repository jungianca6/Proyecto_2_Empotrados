// Prueba en tarjeta del componente audio_dsp. Bare metal, solo punteros.
// Registros: ver src/hw/docs/audio_dsp.md. Salida por la JTAG UART.
#include <stdint.h>
#include "player_proto.h"

#define REG32(a)        (*(volatile uint32_t *)(uintptr_t)(a))

#define MTIME           REG32(0x00020000u)      // 32 bits bajos, 50 MHz
#define LEDS            REG32(0x00020040u)
#define SWITCHES        REG32(0x00020060u)
#define UART_DATA       REG32(0x00020080u)
#define UART_CTRL       REG32(0x00020084u)

#define DSP(off)        REG32(0x00020100u + (off))
#define DSP_CONTROL     DSP(0x00)
#define DSP_STATUS      DSP(0x04)
#define DSP_FILTER      DSP(0x08)
#define DSP_COEF_ADDR   DSP(0x0C)
#define DSP_COEF_DATA   DSP(0x10)
#define DSP_RATE        DSP(0x14)
#define DSP_PCM_WR      DSP(0x18)
#define DSP_PCM_RD      DSP(0x1C)
#define DSP_COUNT       DSP(0x20)
#define DSP_UNDERRUNS   DSP(0x24)
#define DSP_VOLUME      DSP(0x28)
#define DSP_ID          DSP(0x2C)

#define CTRL_RAM        ((volatile uint32_t *)NIOSV_CTRL_RAM_BASE)
#define PCM_RAM         ((volatile uint32_t *)NIOSV_PCM_RAM_BASE)
#define CTRL_WORDS      1024u

#define ENABLE          1u
#define CLEAR           2u
#define UNDERRUN        4u
#define TICKS_PER_MS    50000u

// Un cuarto de periodo de un seno de 128 muestras, amplitud 5000
static const int16_t quarter[33] = {
    0, 245, 490, 734, 975, 1215, 1451, 1684, 1913, 2138, 2357, 2571, 2778,
    2978, 3172, 3358, 3536, 3705, 3865, 4016, 4157, 4289, 4410, 4520, 4619,
    4708, 4785, 4850, 4904, 4946, 4976, 4994, 5000};

static int uart_wait;           // 0: descartar texto si no hay terminal

static void putch(char c)
{
    while ((UART_CTRL >> 16) == 0)
        if (!uart_wait) return;
    UART_DATA = (uint8_t)c;
}

static void print(const char *s)
{
    while (*s) putch(*s++);
}

static void print_dec(uint32_t v)       // sin division (rv32i)
{
    static const uint32_t p[] = {1000000000u, 100000000u, 10000000u, 1000000u,
                                 100000u, 10000u, 1000u, 100u, 10u, 1u};
    int started = 0;
    for (int i = 0; i < 10; i++) {
        char d = '0';
        while (v >= p[i]) { v -= p[i]; d++; }
        if (d != '0' || started || i == 9) { putch(d); started = 1; }
    }
}

static void print_hex(uint32_t v)
{
    for (int s = 28; s >= 0; s -= 4)
        putch("0123456789ABCDEF"[(v >> s) & 15u]);
}

static void field(const char *name, uint32_t v)
{
    print(name);
    print_dec(v);
}

static int result(int ok)
{
    print(ok ? " OK\n" : " FALLA\n");
    return ok;
}

void trap_report(uint32_t cause, uint32_t pc)
{
    uart_wait = 1;
    print("\nTRAMPA mcause=");
    print_hex(cause);
    print(" mepc=");
    print_hex(pc);
    print("\n");
}

static void delay_ms(uint32_t ms)
{
    while (ms--) {
        uint32_t t0 = MTIME;
        while (MTIME - t0 < TICKS_PER_MS) { }
    }
}

// Detiene el DSP, llena `words` palabras de anillo y lo arranca desde cero
static void dsp_start(uint32_t rate, uint32_t words)
{
    DSP_CONTROL = 0;
    delay_ms(1);
    DSP_RATE = rate;
    DSP_PCM_WR = DSP_PCM_RD + words;
    DSP_CONTROL = ENABLE | CLEAR;
}

static int test_registers(void)
{
    DSP_CONTROL = CLEAR;
    delay_ms(1);
    uint32_t id = DSP_ID;
    DSP_COEF_ADDR = 15;
    uint32_t c15 = DSP_COEF_DATA;
    DSP_RATE = 96000;                   // debe limitarse a 48000
    DSP_VOLUME = 999;                   // debe limitarse a 256
    uint32_t rate = DSP_RATE, vol = DSP_VOLUME;
    DSP_FILTER = 2;
    uint32_t filt = DSP_FILTER;
    DSP_FILTER = 0;

    print("[1] Registros: ID=");
    print_hex(id);
    field(" coef15=", c15);
    field(" rate=", rate);
    field(" vol=", vol);
    field(" filtro=", filt);
    return result(id == 0x44535031u && c15 == 4088u && rate == 48000u &&
                  vol == 256u && filt == 2u);
}

static uint32_t ram_errors(volatile uint32_t *ram, uint32_t words, uint32_t key)
{
    uint32_t errors = 0;
    for (uint32_t i = 0; i < words; i++) ram[i] = i ^ (i << 16) ^ key;
    for (uint32_t i = 0; i < words; i++)
        if (ram[i] != (i ^ (i << 16) ^ key)) errors++;
    return errors;
}

static int test_ram(void)
{
    uint32_t c = ram_errors(CTRL_RAM, CTRL_WORDS, 0xA5A5A5A5u) +
                 ram_errors(CTRL_RAM, CTRL_WORDS, 0x5A5A5A5Au);
    uint32_t p = ram_errors(PCM_RAM, PCM_RING_WORDS, 0xA5A5A5A5u) +
                 ram_errors(PCM_RAM, PCM_RING_WORDS, 0x5A5A5A5Au);
    field("[2] RAM: errores CTRL_RAM=", c);
    field(" PCM_RAM=", p);
    return result(c == 0 && p == 0);
}

// Palabras consumidas en 200 ms: debe ser frecuencia / 5
static int test_rate(void)
{
    static const uint32_t rate[4] = {8000, 16000, 44100, 48000};
    static const uint32_t expected[4] = {1600, 3200, 8820, 9600};
    int all = 1;
    for (uint32_t i = 0; i < PCM_RING_WORDS; i++) PCM_RAM[i] = 0;
    DSP_VOLUME = 256;
    print("[3] Consumo en 200 ms\n");
    for (int k = 0; k < 4; k++) {
        dsp_start(rate[k], PCM_RING_WORDS);
        delay_ms(200);
        DSP_CONTROL = 0;
        uint32_t n = DSP_COUNT, u = DSP_UNDERRUNS;
        uint32_t tol = (k < 2) ? 20u : 90u;     // cerca de 1 %
        field("    ", rate[k]);
        field(" Hz: ", n);
        field(" (esperado ", expected[k]);
        field(") faltantes=", u);
        all &= result(n + tol >= expected[k] && n <= expected[k] + tol && u == 0);
    }
    return all;
}

static int test_underrun(void)
{
    dsp_start(48000, 100);              // solo 100 palabras disponibles
    delay_ms(20);
    uint32_t st = DSP_STATUS, n = DSP_COUNT, u = DSP_UNDERRUNS;
    DSP_CONTROL = 0;
    delay_ms(1);
    DSP_STATUS = UNDERRUN;              // se limpia escribiendo 1
    uint32_t st2 = DSP_STATUS;
    field("[4] Underrun: consumidas=", n);
    field(" faltantes=", u);
    print(" STATUS=");
    print_hex(st);
    print(" tras limpiar=");
    print_hex(st2);
    return result(n == 100 && u > 700 && (st & UNDERRUN) && !(st2 & UNDERRUN));
}

static int32_t sine128(uint32_t i)
{
    uint32_t k = i & 63u;
    if (k > 32) k = 64 - k;
    return (i & 64u) ? -quarter[k] : quarter[k];
}

// 375 Hz + 6000 Hz a 48 kHz; el anillo contiene un numero entero de periodos
static void fill_tones(int left_on, int right_on)
{
    for (uint32_t i = 0; i < PCM_RING_WORDS; i++) {
        uint32_t s = (uint32_t)(sine128(i) + sine128(i << 4)) & 0xFFFFu;
        PCM_RAM[i] = (left_on ? s : 0) | (right_on ? s << 16 : 0);
    }
}

static void interactive(uint32_t passed)
{
    static const char *name[4] = {"bypass", "pasa-bajos", "pasa-altos", "realce"};
    uint32_t old = ~0u;

    print("[5] Audio continuo: 375 Hz + 6000 Hz\n"
          "    SW1-SW0 filtro, SW2 calla izq, SW3 calla der,\n"
          "    SW4 volumen mitad, SW9 pausa\n");
    uart_wait = 0;
    fill_tones(1, 1);
    DSP_VOLUME = 256;
    dsp_start(48000, PCM_RING_WORDS);
    uint32_t last = MTIME;

    for (;;) {
        DSP_PCM_WR = DSP_PCM_RD + PCM_RING_WORDS;   // el anillo nunca se vacia
        uint32_t sw = SWITCHES & 0x21Fu;
        uint32_t filter = sw & 3u;
        if (sw != old) {
            if (((sw ^ old) & 0x0Cu) != 0) {
                fill_tones(!(sw & 0x04u), !(sw & 0x08u));
                DSP_PCM_WR = DSP_PCM_RD + PCM_RING_WORDS;
            }
            DSP_FILTER = filter;
            DSP_VOLUME = (sw & 0x10u) ? 128u : 256u;
            DSP_CONTROL = (sw & 0x200u) ? 0u : ENABLE;
            print("    filtro=");
            print(name[filter]);
            field(" izq=", !(sw & 0x04u));
            field(" der=", !(sw & 0x08u));
            field(" vol=", (sw & 0x10u) ? 128u : 256u);
            field(" pausa=", (sw >> 9) & 1u);
            print("\n");
            old = sw;
        }
        LEDS = passed | ((DSP_STATUS & UNDERRUN) << 5) | (filter << 8);
        if (MTIME - last >= 2000u * TICKS_PER_MS) {
            last += 2000u * TICKS_PER_MS;
            field("    consumidas=", DSP_COUNT);
            field(" faltantes=", DSP_UNDERRUNS);
            print("\n");
        }
    }
}

int main(void)
{
    uart_wait = 1;              // KEY0 reinicia sin recargar .data
    LEDS = 0;
    DSP_CONTROL = 0;
    print("\n== Prueba audio_dsp (CE-1113) ==\n");
    uint32_t passed = 0;
    passed |= (uint32_t)test_registers() << 0;
    passed |= (uint32_t)test_ram()       << 1;
    passed |= (uint32_t)test_rate()      << 2;
    passed |= (uint32_t)test_underrun()  << 3;
    LEDS = passed;
    uint32_t n = (passed & 1u) + ((passed >> 1) & 1u) +
                 ((passed >> 2) & 1u) + ((passed >> 3) & 1u);
    field("RESULTADO: ", n);
    print("/4 pruebas OK\n");
    interactive(passed);
}
