#include <avr/io.h>
#include "IO.h"
#include "ADC.h"

/* Pin assignment:
 * Buttons: A0 ("ADC0")
 * Temperature Sensor LM35: A1 ("ADC1") */

#define TEMP_SAMPLES  8U   /* samples averaged per read */

void Io_Init(void) {
    /* Pins A0 and A1 are analogue only (set up in Adc_Init()).
     * Turn off their digital buffers: save power, reduce noise. */
    DIDR0 |= (1 << ADC0D) | (1 << ADC1D);
}

Button_t Io_ReadButton(void) {
    uint16_t adc_val = Adc_ReadChannel(0);

    /* Thresholds for standard Keypad Shield resistor ladder */
    if (adc_val > 900) return BTN_NONE;
    if (adc_val < 60)  return BTN_RIGHT;
    if (adc_val < 200) return BTN_UP;
    if (adc_val < 400) return BTN_DOWN;
    if (adc_val < 600) return BTN_LEFT;
    if (adc_val < 850) return BTN_SELECT;

    return BTN_NONE;   /* guard band for 850..900 range */
}

int16_t Io_ReadTempTenths(void) {
    /* Take an average of 8 ADC samples at A1 for stability */
    uint32_t sum = 0;
    for (uint8_t i = 0; i < TEMP_SAMPLES; i++) {
        sum += Adc_ReadChannel(1);
    }

    /* The LM35 outputs 10mV per °C, 1 ADC bit = 5000 mV / 1024
     * T(0.1°C) = avg * 5000 / 1024 = sum * 5000 / (1024 * 8)
     * Adding half the divisor rounds up instead of truncating. */
    const uint32_t div = 1024UL * TEMP_SAMPLES;
    return (int16_t)((sum * 5000UL + div / 2U) / div);
}

uint16_t Io_ReadTempCelsius(void) {
    /* Whole degrees, rounded to nearest */
    return (uint16_t)((Io_ReadTempTenths() + 5) / 10);
}