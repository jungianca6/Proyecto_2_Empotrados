#include <stdint.h>

/*
 * Base addresses are obtained from the Platform Designer address map.
 * Replace these constants after generation and confirm .sopcinfo / .html.
 * No alt_* HAL and no IORD/IOWR macros are used.
 */
#ifndef ADC_AD7928_BASE
#define ADC_AD7928_BASE       0xFF210000u
#endif
#ifndef AUDIO_VOLUME_BASE
#define AUDIO_VOLUME_BASE     0x00020080u
#endif

#define MMIO32(addr) (*(volatile uint32_t *)(uintptr_t)(addr))

struct adc_controller_mm {
    volatile uint32_t sample; /* offset 0x00: RO, ADC value */
    volatile uint32_t status; /* offset 0x04: RO, valid/busy */
    volatile uint32_t control;/* offset 0x08: RW, start/channel */
};

struct volume_control_mm {
    volatile uint32_t filter_sel; /* offset 0x00 */
    volatile uint32_t volume;     /* offset 0x04, gain 0..255 */
    volatile uint32_t status;     /* offset 0x08 */
};

static uint32_t adc_read_channel(uint32_t channel)
{
    struct adc_controller_mm *adc =
        (struct adc_controller_mm *)(uintptr_t)ADC_AD7928_BASE;

    /* Contract adapted to a typical Avalon ADC Controller: */
    adc->control = channel & 0x7u;
    while ((adc->status & 0x1u) == 0u) { }

    return adc->sample & 0xFFFu; /* AD7928 is 12-bit */
}

static void volume_write(uint32_t gain_0_255)
{
    struct volume_control_mm *ctl =
        (struct volume_control_mm *)(uintptr_t)AUDIO_VOLUME_BASE;
    ctl->volume = gain_0_255 & 0xFFu;
}

int main(void)
{
    for (;;) {
        uint32_t raw = adc_read_channel(0u);

        /* Lower limit: 0x000, upper limit: 0xFFF. */
        if (raw > 0xFFFu)
            raw = 0xFFFu;

        /* 0..255, linear digital gain. */
        uint32_t gain = (raw * 255u + 2047u) / 4095u;
        volume_write(gain);
    }
}
