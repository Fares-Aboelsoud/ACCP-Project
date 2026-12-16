#ifndef IO_H
#define IO_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// Buttons for LCD Keypad Shield A0
enum Button_t { BTN_NONE = 0, BTN_RIGHT, BTN_UP, BTN_DOWN, BTN_LEFT, BTN_SELECT };

void Io_Init(void);
Button_t Io_ReadButton(void);

// Temperature of cabin from LM35 in tenths of a degree (e.g. 253 = 25.3 °C)
int16_t Io_ReadTempTenths(void);

// Temperature of cabin from LM35 in whole degrees Celsius
uint16_t Io_ReadTempCelsius(void);

#ifdef __cplusplus
}
#endif

#endif