\*\*\* Settings \*\*\*
Documentation     Automotive AC Control Panel Test Suite (ATmega328P)
...               Validates target temperature bounds, SELECT ON/OFF toggle,
...               LM35 sensor range checking, hysteresis, kick-start, and PWM fan drive.
Library           Collections
Library           String

\*\*\* Variables \*\*\*
${TARGET_MIN}${16}
${TARGET_MAX}${32}
${SENSOR_MIN_X10}${20}
${SENSOR_MAX_X10}${600}
${HYST_ON_X10}${5}
${MIN_DUTY}${102}
${MAX_DUTY}${255}
${DUTY_BASE}${64}
${DUTY_PER_DEG}${38}
${KICK_PASSES}${4}
${MIN_OFF_PASSES}${20}

\${TARGET_TEMP}        ${24}${SYSTEM_ON}          ${1}${SENSOR_OK}          ${1}${FAN_DIR}            FAN_STOP
${FAN_SPEED}${0}
${OFF_PASSES}${20}
${KICK_REMAINING}${0}

\*\*\* Keywords \*\*\*
Reset AC Controller State
Set Suite Variable    ${TARGET_TEMP}${24}
Set Suite Variable    ${SYSTEM_ON}${1}
Set Suite Variable    ${SENSOR_OK}${1}
Set Suite Variable    \${FAN_DIR}            FAN_STOP
Set Suite Variable    ${FAN_SPEED}${0}
Set Suite Variable    ${OFF_PASSES}${20}
Set Suite Variable    ${KICK_REMAINING}${0}

Press Keypad Button
\[Arguments\]    ${button}${repeat}=0
IF    '\${button}' == 'UP'
IF    ${TARGET_TEMP} <${TARGET_MAX}
${next}=    Evaluate${TARGET_TEMP} + 1
Set Suite Variable    ${TARGET_TEMP}${next}
END
ELSE IF    '\${button}' == 'DOWN'
IF    ${TARGET_TEMP} >${TARGET_MIN}
${next}=    Evaluate${TARGET_TEMP} - 1
Set Suite Variable    ${TARGET_TEMP}${next}
END
ELSE IF    '${button}' == 'SELECT' and${repeat} == 0
${toggled}=    Evaluate    1 if${SYSTEM_ON} == 0 else 0
Set Suite Variable    ${SYSTEM_ON}${toggled}
END

Step Fan Control
\[Arguments\]    \${temp_x10}
IF    ${temp_x10} <${SENSOR_MIN_X10} or ${temp_x10} >${SENSOR_MAX_X10}
Set Suite Variable    ${SENSOR_OK}${0}
ELSE
Set Suite Variable    ${SENSOR_OK}${1}
END

```
${enabled}=    Evaluate    1 if (${SYSTEM_ON} == 1 and ${SENSOR_OK} == 1) else 0${target_x10}=    Evaluate    ${TARGET_TEMP} * 10${err_x10}=    Evaluate    ${temp_x10} -${target_x10}

${next_dir}=    Set Variable${FAN_DIR}
${next_off}=    Set Variable${OFF_PASSES}
${next_kick}=   Set Variable${KICK_REMAINING}

IF    ${enabled} == 0${next_dir}=    Set Variable    FAN_STOP
ELSE IF    '${FAN_DIR}' == 'FAN_COOL' and ${err_x10} <= 0${next_dir}=    Set Variable    FAN_STOP
ELSE IF    '${FAN_DIR}' == 'FAN_HEAT' and ${err_x10} >= 0${next_dir}=    Set Variable    FAN_STOP
ELSE IF    '${FAN_DIR}' == 'FAN_STOP' and ${OFF_PASSES} >=${MIN_OFF_PASSES}
    IF    ${err_x10} >= ${HYST_ON_X10}${next_dir}=    Set Variable    FAN_COOL
        ${next_kick}=   Set Variable${KICK_PASSES}
    ELSE IF    ${err_x10} <= -${HYST_ON_X10}${next_dir}=    Set Variable    FAN_HEAT
        ${next_kick}=   Set Variable${KICK_PASSES}
    END
END

IF    '${next_dir}' == 'FAN_STOP'
    ${next_speed}=    Set Variable${0}
    ${next_kick}=     Set Variable${0}
    ${inc_off}=       Evaluate    min(255,${OFF_PASSES} + 1)
    ${next_off}=      Set Variable${inc_off}
ELSE IF    ${next_kick} > 0
    ${next_off}=      Set Variable${0}
    ${next_kick}=     Evaluate${next_kick} - 1
    ${next_speed}=    Set Variable${MAX_DUTY}
ELSE
    ${next_off}=      Set Variable${0}
    ${mag}=           Evaluate    abs(${err_x10})
    ${calc}=          Evaluate${DUTY_BASE} + int((${DUTY_PER_DEG} *${mag}) / 10)
    IF    ${mag} >= 50
        ${calc}=      Set Variable${MAX_DUTY}
    END
    ${calc}=          Evaluate    max(${MIN_DUTY}, min(${MAX_DUTY},${calc}))
    ${next_speed}=    Set Variable${calc}
END

Set Suite Variable    ${FAN_DIR}${next_dir}
Set Suite Variable    ${FAN_SPEED}${next_speed}
Set Suite Variable    ${OFF_PASSES}${next_off}
Set Suite Variable    ${KICK_REMAINING}${next_kick}

```

\*\*\* Test Cases \*\*\*
Test Case 1: Cooling Mode Triggers With Kick-Start At +0.5 C Hysteresis
\[Documentation\]    Verify cabin >= target + 0.5 C starts FAN_COOL at 100% kick-start duty.
\# Arrange
Reset AC Controller State
\# Act
Step Fan Control    245
\# Assert
Should Be Equal As Strings    \${FAN_DIR}      FAN_COOL
Should Be Equal As Integers   \${FAN_SPEED}    255

Test Case 2: Heating Mode Triggers With Kick-Start At -0.5 C Hysteresis
\[Documentation\]    Verify cabin <= target - 0.5 C starts FAN_HEAT at 100% kick-start duty.
\# Arrange
Reset AC Controller State
\# Act
Step Fan Control    235
\# Assert
Should Be Equal As Strings    \${FAN_DIR}      FAN_HEAT
Should Be Equal As Integers   \${FAN_SPEED}    255

Test Case 3: Proportional PWM Scaling After Kick-Start Passes
\[Documentation\]    Verify duty cycle steps down to proportional PWM after KICK_PASSES finish.
\# Arrange
Reset AC Controller State
FOR    ${i}    IN RANGE${KICK_PASSES}
Step Fan Control    260
END
# Act (2.0 C error -> 64 + 38\*2 = 140)
Step Fan Control    260
# Assert
Should Be Equal As Strings    \${FAN_DIR}      FAN_COOL
Should Be Equal As Integers   \${FAN_SPEED}    140

Test Case 4: Target Setpoint Clamp At Upper And Lower Bounds
\[Documentation\]    Verify UP clamps at 32 C and DOWN clamps at 16 C.
\# Arrange
Reset AC Controller State
\# Act
FOR    \${i}    IN RANGE    20
Press Keypad Button    UP
END
Should Be Equal As Integers   \${TARGET_TEMP}    32
FOR    \${i}    IN RANGE    30
Press Keypad Button    DOWN
END
\# Assert
Should Be Equal As Integers   \${TARGET_TEMP}    16

Test Case 5: SELECT Toggles System Power Once Without Auto-Repeat
\[Documentation\]    Verify SELECT turns system OFF and ignores repeated press while held.
\# Arrange
Reset AC Controller State
\# Act
Press Keypad Button    SELECT    repeat=0
Press Keypad Button    SELECT    repeat=1
Step Fan Control       300
\# Assert
Should Be Equal As Integers   \${SYSTEM_ON}    0
Should Be Equal As Strings  \${FAN_DIR}      FAN_STOP
Should Be Equal As Integers \${FAN_SPEED}    0

Test Case 6: Corner Case - Out-Of-Range Sensor Flags Error And Stops Fan
\[Documentation\]    Verify disconnected/faulty LM35 (<2.0 C or >60.0 C) sets SENSOR_OK=0 and stops fan.
\# Arrange
Reset AC Controller State
Step Fan Control    300
\# Act
Step Fan Control    15
\# Assert
Should Be Equal As Integers   \${SENSOR_OK}    0
Should Be Equal As Strings  \${FAN_DIR}      FAN_STOP
Should Be Equal As Integers \${FAN_SPEED}    0

Test Case 7: Corner Case - Minimum Off Rest Prevents Immediate Restart
\[Documentation\]    Verify fan stays stopped before MIN_OFF_PASSES elapse.
\# Arrange
Reset AC Controller State
Step Fan Control    250
Step Fan Control    240
Should Be Equal As Strings  \${FAN_DIR}      FAN_STOP
\# Act (only 5 passes elapsed out of 20)
FOR    \${i}    IN RANGE    5
Step Fan Control    260
END
\# Assert
Should Be Equal As Strings  \${FAN_DIR}      FAN_STOP
Should Be Equal As Integers \${FAN_SPEED}    0