#ifndef F_CPU
#define F_CPU 16000000UL
#endif

#include <avr/io.h>
#include <util/delay.h>
#include <stdlib.h>
#include "LCD.h"

/* Pin Assignment for LCD Shield:
 * RS -> Pin 8 (PB0), EN -> Pin 9 (PB1), Backlight -> Pin 10 (PB2)
 * Data D4..D7 -> Pins 4..7 (PD4..PD7)
 */

static inline void Lcd_PulseEnable(void) {
    PORTB |= (1 << PB1);         // EN high
    _delay_us(1);
    PORTB &= ~(1 << PB1);       // EN low
    _delay_us(100);
}

static inline void Lcd_Write4Bits(uint8_t nibble) {
    // Clear PD4..PD7 and write upper 4 bits of 'nibble' to PD4..PD7
    PORTD = (PORTD & 0x0F) | (nibble & 0xF0);
    Lcd_PulseEnable();
}

void Lcd_SendCommand(uint8_t cmd) {
    PORTB &= ~(1 << PB0);       // RS = 0 (for command)
    Lcd_Write4Bits(cmd);
    Lcd_Write4Bits(cmd << 4);

    if (cmd < 4) {              // Clear and Home commands need extra delay
        _delay_ms(2);
    }
}

void Lcd_SendChar(char data) {
    PORTB |= (1 << PB0);        // RS = 1 (for data)
    Lcd_Write4Bits(data);
    Lcd_Write4Bits(data << 4);
}

void Lcd_SendString(const char *str) {
    while (*str) {
        Lcd_SendChar(*str++);
    }
}

void Lcd_SetCursor(uint8_t row, uint8_t col) {
    uint8_t address = (row == 0) ? (0x80 + col) : (0xC0 + col);
    Lcd_SendCommand(address);
}

void Lcd_PrintNumber(int16_t num) {
    char str[8];
    itoa(num, str, 10);
    Lcd_SendString(str);
}

void Lcd_Clear(void) {
    Lcd_SendCommand(0x01);
}

void Lcd_Init(void) {
    // PB0 (RS), PB1 (EN), PB2 (Backlight) outputs
    DDRB |= (1 << PB0) | (1 << PB1) | (1 << PB2);

    // Turn backlight ON (Pin 10 HIGH)
    PORTB |= (1 << PB2);

    // Outputs for LCD data lines PD4..PD7
    DDRD |= 0xF0;

    _delay_ms(50);            // Power-up delay

    // 4-bit initialization sequence
    PORTB &= ~(1 << PB0);
    Lcd_Write4Bits(0x30);
    _delay_ms(5);
    Lcd_Write4Bits(0x30);
    _delay_us(150);
    Lcd_Write4Bits(0x30);
    Lcd_Write4Bits(0x20);     // 4-bit mode

    Lcd_SendCommand(0x28);    // 4-bit mode, 2 lines, 5x8 font
    Lcd_SendCommand(0x0C);    // Display on, no cursor
    Lcd_SendCommand(0x06);    // Increment cursor automatically

    Lcd_Clear();
}