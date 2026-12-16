#include <avr/io.h>
#include "motor.h"

/*
Wiring connections:
ENA --> D3   (PD3 / OC2B - Hardware PWM for speed)
IN1 --> D11  (PB3 - Direction control pin A)
IN2 --> D2   (PD2 - Direction control pin B)
*/

void Motor_Init(void){
    /*
    Setup PD3 (ENA), PB3 (IN1), PD2 (IN2) pins as outputs
    */
    DDRD |= (1 << PD3) | (1 << PD2);
    DDRB |= (1 << PB3);

    /*
    Ensure motor is turned OFF
    */
    PORTD &= ~((1 << PD3) | (1 << PD2));
    PORTB &= ~(1 << PB3);

    /*
    Timer2 Fast PWM mode (mode 3, TOP=0xFF), prescaler 64 (976.6 Hz).
    OC2B starts disconnected (COM2B1=0), so that ENA remains clean LOW
    until fan is instructed to run.
    */
    TCCR2A = (1 << WGM21) | (1 << WGM20);
    TCCR2B = (1 << CS22);
    OCR2B = 0;
}

void Motor_SetFan(FanDirection_t dir, uint8_t speed){
    if (dir == FAN_STOP || speed == 0){
        /*
        Disable OC2B and set ENA LOW: pure 0% (in Fast PWM with
        OCR2B=0, there will be still 1/256 spikes per period).
        */
        TCCR2A &= ~(1 << COM2B1);
        PORTD &= ~(1 << PD3);
        OCR2B = 0;
        PORTB &= ~(1 << PB3);   // IN1=LOW
        PORTD &= ~(1 << PD2);   // IN2=LOW
    }
    else if (dir == FAN_COOL){
        PORTB |= (1 << PB3);    // IN1=HIGH
        PORTD &= ~(1 << PD2);   // IN2=LOW
        OCR2B = speed;          // PWM duty cycle on ENA (D3)
        TCCR2A |= (1 << COM2B1); // connect OC2B: non-inverting PWM
    }
    else if (dir == FAN_HEAT){
        PORTB &= ~(1 << PB3);   // IN1=LOW
        PORTD |= (1 << PD2);    // IN2=HIGH
        OCR2B = speed;          // PWM duty cycle on ENA (D3)
        TCCR2A |= (1 << COM2B1); // connect OC2B: non-inverting PWM
    }
}