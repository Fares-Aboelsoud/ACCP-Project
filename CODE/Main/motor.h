#ifndef MOTOR_H
#define MOTOR_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    FAN_STOP = 0,
    FAN_COOL,     /* Direction forward: IN1=HIGH, IN2=LOW, PWM on ENA */
    FAN_HEAT      /* Direction reverse: IN1=LOW, IN2=HIGH, PWM on ENA */
} FanDirection_t;

/* Initializes the Timer2 PWM on PD3 pin (ENA/D3) and direction control pins */
void Motor_Init(void);

/* Sets direction of the fan and its speed (PWM). Caller guarantees that
 * the fan is off when changing the direction. */
void Motor_SetFan(FanDirection_t dir, uint8_t speed);

#ifdef __cplusplus
}
#endif

#endif