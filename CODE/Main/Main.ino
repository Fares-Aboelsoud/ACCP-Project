#ifndef F_CPU
#define F_CPU 16000000UL
#endif

#include <avr/io.h>
#include <avr/wdt.h>
#include <avr/eeprom.h>
#include <util/delay.h>
#include "ADC.h"
#include "LCD.h"
#include "IO.h"
#include "motor.h"

/* Internal ATmega328P EEPROM memory mapping (1 KB, retains data even when powered down) */
#define EEPROM_TARGET_TEMP_ADDR  0x0010 /* set-point, 16..32 °C         */
#define EEPROM_MAGIC_ADDR        0x0011 /* 0xA5 = EEPROM initialized     */
#define EEPROM_POWER_ADDR        0x0012 /* 1 = ON, 0 = OFF              */
#define EEPROM_MAGIC_VAL         0xA5

/* Set-point boundaries */
#define TARGET_MIN       16
#define TARGET_MAX       32
#define TARGET_DEFAULT   24

/* Reasonable range of cabin temperature in tenths of degree Celsius. Anything
 * beyond this range will be considered an error in temperature sensor readings
 * (for instance, LM35 cable disconnected). */
#define SENSOR_MIN_X10   20 /*  2.0 °C */
#define SENSOR_MAX_X10   600 /* 60.0 °C */

/* Fan control tuning */
#define HYST_ON_X10      5       /* trigger COOL/HEAT when within 0.5°C of the target temperature */
#define MIN_DUTY         102     /* 40% - minimum duty cycle when in operation, but after kick-start */
#define MAX_DUTY         255     /* 100%                                            */
#define DUTY_BASE        64      /* duty cycle = 64 + 38 per °C of error           */
#define DUTY_PER_DEG     38      /* => duty 100% at 5°C difference,                  */
#define KICK_PASSES      4       /* ~400 ms at full speed when starting the fan for */
                                /* overcoming static resistance                       */
#define MIN_OFF_PASSES   20     /* ~2 seconds of non-operation before restarting fan*/

#define DEBOUNCE_MS      180
#define LOOP_DELAY_MS    100

/* Fan direction and its current speed, both of which are updated by FanControl_Update() at each pass of the main loop*/
static FanDirection_t fan_dir   = FAN_STOP;
static uint8_t        fan_speed = 0;
static uint8_t        off_passes = MIN_OFF_PASSES;   /* allows a quick fan start after power-on    */
static uint8_t        kick_passes = 0;               /* full-speed starts still remaining         */

/*
 * Automatic two-way PWM fan control. 
 * IDLE <--(err <= +0.5 °C)--> COOL <--(err >= 0)--> IDLE 
 * IDLE <--(err <= -0.5 °C)--> HEAT <--(err >= 0)--> IDLE

 * temp_x10: cabin temperature in 0.1 °C, target_c: set-point in °C,
 * enabled: 0 if system is OFF or no temperature available. */
static void FanControl_Update(int16_t temp_x10, int16_t target_c, uint8_t enabled) {
    int16_t err_x10 = temp_x10 - (int16_t)(target_c * 10);  /* > 0 if cabin too warm */

    if (!enabled) {
        fan_dir = FAN_STOP;
    } else if (fan_dir == FAN_COOL) {
        if (err_x10 <= 0) fan_dir = FAN_STOP;          /* set-point reached */
    } else if (fan_dir == FAN_HEAT) {
        if (err_x10 >= 0) fan_dir = FAN_STOP;          /* set-point reached */
    } else if (off_passes >= MIN_OFF_PASSES) {         /* IDLE and rested long enough */
        if (err_x10 >= HYST_ON_X10) {
            fan_dir = FAN_COOL;
            kick_passes = KICK_PASSES;               /* starting: kick first */
        } else if (err_x10 <= -HYST_ON_X10) {
            fan_dir = FAN_HEAT;
            kick_passes = KICK_PASSES;               /* starting: kick first */
        }
    }

    if (fan_dir == FAN_STOP) {
        fan_speed = 0;
        kick_passes = 0;
        if (off_passes < 255) off_passes++;
    } else if (kick_passes > 0) {
        off_passes = 0;
        kick_passes--;
        fan_speed = MAX_DUTY;                        /* kick-start at 100 % */
    } else {
        off_passes = 0;
        int16_t mag = (err_x10 < 0) ? (int16_t)(-err_x10) : err_x10;
        int16_t s = DUTY_BASE + (int16_t)((DUTY_PER_DEG * mag) / 10);
        if (mag >= 50) s = MAX_DUTY;                 /* 5 °C or more: full speed */
        if (s < MIN_DUTY) s = MIN_DUTY;
        if (s > MAX_DUTY) s = MAX_DUTY;
        fan_speed = (uint8_t)s;
    }
}

// Internal EEPROM access (avr-libc). Function eeprom_update_byte() does not do writing
// unless the value is different from the current one, so this saves the EEPROM writes.
static uint8_t EEPROM_Read(uint16_t addr) {
    return eeprom_read_byte((const uint8_t *)addr);
}

static void EEPROM_Write(uint16_t addr, uint8_t value) {
    eeprom_update_byte((uint8_t *)addr, value);
}

// Round a value that is expressed in tenths to a whole unit value.
static int16_t RoundTenths(int16_t x10) {
    return (x10 >= 0) ? (int16_t)((x10 + 5) / 10) : (int16_t)((x10 - 5) / 10);
}
int main(void) {
    int16_t target_temp = TARGET_DEFAULT;  // Set-point temperature (°C)      
    int16_t temp_x10   = 0;                // Temperature used (0.1 °C)
    uint8_t system_on  = 1;                // SELECT button toggles ON/OFF     
    uint8_t save_pending = 0;              // Set-point changed, but not saved 
    Button_t last_btn   = BTN_NONE;        // Edge detection for SELECT button 

    // A watchdog reset keeps the watchdog timer active; disable first   
    MCUSR = 0;
    wdt_disable();

    // Initializations of hardware peripherals
    Adc_Init();
    Io_Init();
    Lcd_Init();
    Motor_Init();

/*Restore previously saved settings from the built-in EEPROM */
    if (EEPROM_Read(EEPROM_MAGIC_ADDR) == EEPROM_MAGIC_VAL) {
        uint8_t saved = EEPROM_Read(EEPROM_TARGET_TEMP_ADDR);
        if (saved >= TARGET_MIN && saved <= TARGET_MAX) {
            target_temp = (int16_t)saved;
        }
        uint8_t power = EEPROM_Read(EEPROM_POWER_ADDR);
        if (power <= 1) {
            system_on = power;
        }
    } else {

/*
First power on: save defaults first, magic byte LAST, so that if reset occurs between
the writes, everything will follow the first power on path anyway
*/
        EEPROM_Write(EEPROM_TARGET_TEMP_ADDR, (uint8_t)target_temp);
        EEPROM_Write(EEPROM_POWER_ADDR, system_on);
        EEPROM_Write(EEPROM_MAGIC_ADDR, EEPROM_MAGIC_VAL);
    }

/*Watchdog: if anything ever hangs up for 1 second, reset the MCU*/
    wdt_enable(WDTO_1S);

    while (1) {
        wdt_reset();

/* Step 1: Get temperature reading from LM35 connected to A1.
* If reading is not possible, then it's a faulty sensor:
* Fan doesn't run and display shows ERR. */

        uint8_t sensor_ok = 1;
        int16_t lm35_x10 = Io_ReadTempTenths();

        if (lm35_x10 >= SENSOR_MIN_X10 && lm35_x10 <= SENSOR_MAX_X10) {
            temp_x10 = lm35_x10;
        } else {
            sensor_ok = 0;
        }

/* Step 2: Reading the LCD keypad shield on port A0 to set the target temperature between 16°C - 32°C */
        Button_t btn = Io_ReadButton();
        if (btn != BTN_NONE) {
            if (btn == BTN_UP && target_temp < TARGET_MAX) {
                target_temp++;
                save_pending = 1;
            } else if (btn == BTN_DOWN && target_temp > TARGET_MIN) {
                target_temp--;
                save_pending = 1;
            } else if (btn == BTN_SELECT && last_btn != BTN_SELECT) {
                /* The SELECT button only operates once (no auto-repeating) to turn ON/OFF the system */
                system_on = !system_on;
                EEPROM_Write(EEPROM_POWER_ADDR, system_on);
            }
            _delay_ms(DEBOUNCE_MS);      /* Debounce and auto-repeat delay for UP/DOWN */
        } else if (save_pending) {
            /* When key is released, save the set-point in one operation only (fewer EEPROM operations) */
            EEPROM_Write(EEPROM_TARGET_TEMP_ADDR, (uint8_t)target_temp);
            save_pending = 0;
        }
        last_btn = btn;

/* Step 3: Automatic bidirectional PWM fan control */
	FanControl_Update(temp_x10, target_temp, (uint8_t)(system_on && sensor_ok));
	Motor_SetFan(fan_dir, fan_speed);

	/* Step 4: Display 16x2 LCD
	 * Line 0: "In:26C  Set:24C "
	 * Line 1: "COOL  Fan:76%   "   (COOL / HEAT / IDLE / OFF / ERR)
	 */
     
        Lcd_SetCursor(0, 0);
        Lcd_SendString("In:");
        if (sensor_ok) {
            Lcd_PrintNumber(RoundTenths(temp_x10));
        } else {
            Lcd_SendString("--");
        }
        Lcd_SendString("C  ");

        Lcd_SetCursor(0, 8);
        Lcd_SendString("Set:");
        Lcd_PrintNumber(target_temp);
        Lcd_SendString("C  ");

        Lcd_SetCursor(1, 0);
        if (!sensor_ok) {
            Lcd_SendString("ERR  ");
        } else if (!system_on) {
            Lcd_SendString("OFF  ");
        } else if (fan_dir == FAN_COOL) {
            Lcd_SendString("COOL ");
        } else if (fan_dir == FAN_HEAT) {
            Lcd_SendString("HEAT ");
        } else {
            Lcd_SendString("IDLE ");
        }

        uint8_t duty_pct = (uint8_t)(((uint16_t)fan_speed * 100U) / 255U);
        Lcd_SetCursor(1, 6);
        Lcd_SendString("Fan:");
        Lcd_PrintNumber(duty_pct);
        Lcd_SendString("%   ");

        _delay_ms(LOOP_DELAY_MS);
    }

    return 0;
}
