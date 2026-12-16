#include <avr/io.h>
#include "ADC.h"

void Adc_Init(void) {
    // Set AVcc (5V) as reference voltage (REFS0 = 1)
    ADMUX = (1 << REFS0);

    // Enable ADC and configure prescaler as 128 (16 Mhz/128 = 125 KHz ADC clock)
    ADCSRA = (1 << ADEN) | (1 << ADPS2) | (1 << ADPS1) | (1 << ADPS0);
}

uint16_t Adc_ReadChannel(uint8_t channel) {
    // Maintain reference voltage bits and select ADC channel (0..7)
    ADMUX = (ADMUX & 0xF0) | (channel & 0x07);

    // Start the conversion process
    ADCSRA |= (1 << ADSC);

    // Wait until conversion is complete
    while (ADCSRA & (1 << ADSC));

    // Return 10-bit value
    return ADC;
}