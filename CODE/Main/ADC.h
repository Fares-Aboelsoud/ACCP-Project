#ifndef ADC_H
#define ADC_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// Initializes the ADC peripheral module (AVcc reference voltage, 128 prescaler)
void Adc_Init(void);

// Returns 10 bit digitized value on selected ADC channel (0 to 7)
uint16_t Adc_ReadChannel(uint8_t channel);

#ifdef __cplusplus
}
#endif

#endif