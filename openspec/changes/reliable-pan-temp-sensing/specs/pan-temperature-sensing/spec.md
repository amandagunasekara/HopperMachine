# Spec Delta

## Purpose

Provides a continuously sampled, validated pan surface temperature from the MLX90614 IR sensor, together with an explicit sensor-health status. The cooking cycle, the operator display and the diagnostic log all depend on these, and none of them may treat a sensor failure as a real temperature.

## ADDED Requirements

### Requirement: Continuous background sampling
The firmware SHALL sample the pan object temperature and the sensor ambient temperature at least 4 times per second while powered. This SHALL hold in every machine state, including IDLE, homing, carousel motion, pouring, cooking, cleaning, maintenance and FAULT. Sampling SHALL NOT delay or interrupt stepper motion.

#### Scenario: Temperature updates while the carousel is rotating
- **WHEN** the machine is in STATION_MOVING and the sensor is healthy
- **THEN** the published pan temperature is updated at least every 250 ms throughout the rotation

#### Scenario: Temperature updates in FAULT
- **WHEN** the machine is latched in FAULT
- **THEN** the published pan temperature continues to update

### Requirement: Reading validation
The firmware SHALL accept a temperature reading only when all of the following hold:
- the I2C transaction completed with an acknowledge;
- the SMBus packet error code (PEC) matches the received data;
- the sensor's error flag bit is clear;
- the converted value lies within the sensor's specified object range of -70 °C to 380 °C.

A reading that fails any check SHALL be discarded and counted as a failure. It SHALL NOT be published as a temperature.

#### Scenario: Corrupted packet rejected
- **WHEN** a reading is received whose PEC byte does not match the data
- **THEN** the reading is discarded, the consecutive-failure count increments and the published temperature is not changed

#### Scenario: No acknowledge from sensor
- **WHEN** the sensor does not acknowledge its address
- **THEN** the reading is counted as a failure and no temperature value of 0 °C (or any other substitute) is published

### Requirement: Sensor health status
The firmware SHALL publish, alongside the last valid pan temperature:
- whether the sensor is currently valid;
- the time elapsed since the last valid reading;
- the number of consecutive failed readings;
- the cumulative number of bus recoveries.

The sensor SHALL be reported invalid when 3 or more consecutive readings have failed, or when no valid reading has been received for more than 1 second, including the period after boot before the first valid reading. It SHALL be reported valid again as soon as a valid reading is received.

#### Scenario: Sensor never detected at boot
- **WHEN** the machine boots and the sensor never answers
- **THEN** the sensor is reported invalid and no valid pan temperature is ever reported

#### Scenario: Transient glitch
- **WHEN** one reading fails and the next reading is valid
- **THEN** the sensor remains reported valid and the temperature updates from the next reading

#### Scenario: Recovery after outage
- **WHEN** the sensor has been invalid and a valid reading is then received
- **THEN** the sensor is reported valid and the new temperature is published immediately

### Requirement: Bus recovery
When consecutive failures reach 5, the firmware SHALL attempt to recover the sensor I2C bus. Recovery SHALL clock out any slave holding the data line low, then reinitialise the bus at its configured pins and speed. Recovery attempts SHALL be at least 2 seconds apart, and each attempt SHALL increment the recovery count. Failure to recover SHALL NOT halt the firmware or any other task.

#### Scenario: Stuck bus is recovered
- **WHEN** a slave holds SDA low so every reading fails, and recovery releases it
- **THEN** sampling resumes, valid readings are published and the recovery count has increased by at least 1

#### Scenario: Sensor disconnected permanently
- **WHEN** the sensor is unplugged
- **THEN** recovery is attempted no more often than every 2 seconds, and the display, joystick, UART and machine cycle keep operating

### Requirement: Periodic temperature log
The firmware SHALL print one temperature status line to the debug Serial port every 1 second (±100 ms), in every machine state. The line SHALL use the `[TEMP]` prefix and include:
- the pan object temperature, or a placeholder when invalid;
- the ambient temperature, or a placeholder when invalid;
- the validity status (`OK` or `ERR`);
- the consecutive-failure count;
- the recovery count;
- when invalid, the age of the last valid reading.

#### Scenario: Healthy sensor log line
- **WHEN** the sensor is valid
- **THEN** a line such as `[TEMP] obj=152.3C amb=31.2C OK fails=0 recov=0` is printed once per second

#### Scenario: Failing sensor log line
- **WHEN** the sensor is invalid
- **THEN** a line such as `[TEMP] obj=--.- amb=--.- ERR fails=14 recov=2 last_ok=3.5s ago` is printed once per second, and no line shows a substituted temperature

### Requirement: Operator display of temperature
The OLED STATUS screen SHALL show only the pan object temperature, to one decimal place, when the sensor is valid. It SHALL NOT show the ambient temperature or sensor-health counters. When the sensor is invalid it SHALL show `ERR` in place of the value, and SHALL NOT show `0.0C` or any other substituted number.

#### Scenario: Valid temperature shown
- **WHEN** the sensor is valid and reads 142.3 °C
- **THEN** the STATUS screen temperature row shows `TEMP: 142.3C` and no ambient value appears on the screen

#### Scenario: Sensor error shown
- **WHEN** the sensor is invalid
- **THEN** the STATUS screen temperature row shows `TEMP: ERR`

### Requirement: Pan temperature window
When the temperature check is enabled, the firmware SHALL allow a pour only when a valid pan temperature lies between 130 °C and 145 °C inclusive. A valid reading above 145 °C SHALL start forced-air cooldown. A valid reading below 130 °C SHALL be treated as too cold.

#### Scenario: Pan within window
- **WHEN** the temperature check is enabled and a valid reading is 140 °C
- **THEN** the pour proceeds

#### Scenario: Pan above window
- **WHEN** the temperature check is enabled and a valid reading is 150 °C
- **THEN** the forced-air relay switches ON and cooldown begins

#### Scenario: Window boundaries
- **WHEN** the temperature check is enabled and a valid reading is exactly 130.0 °C or exactly 145.0 °C
- **THEN** the pour proceeds without cooldown

### Requirement: Temperature check retries
During the cycle's temperature-check step, with the temperature check enabled, the firmware SHALL make up to 4 attempts (the first plus 3 retries) to obtain a usable reading:
- The first attempt SHALL wait up to 1 second for a valid reading taken after the step began.
- An attempt is not usable when no valid reading is available, or the valid reading is below 130 °C.
- Each retry SHALL begin 1 second after the previous attempt and SHALL use a reading taken after that attempt.
- Stop requests SHALL be honoured while waiting.

As soon as an attempt yields a valid reading of at least 130 °C, the firmware SHALL proceed: to the pour, or to cooldown when above 145 °C. If all 4 attempts fail, the firmware SHALL:
- skip the pour for that pass;
- log the reason from the last attempt, distinguishing "temperature sensor unavailable" from "pan below minimum temperature";
- continue the cycle without entering FAULT.

When the temperature check is disabled, the firmware SHALL NOT wait or retry, and the sensor's validity SHALL NOT affect the cycle.

#### Scenario: Invalid first reading recovers
- **WHEN** the temperature check is enabled, the sensor is invalid on attempt 1 and reads 140 °C on attempt 2
- **THEN** the pour proceeds

#### Scenario: Pan heats up during retries
- **WHEN** the temperature check is enabled, the pan reads 131 °C on attempt 1 and 136 °C on attempt 3
- **THEN** the pour proceeds

#### Scenario: Sensor unavailable on every attempt
- **WHEN** the temperature check is enabled and the sensor is invalid on all 4 attempts
- **THEN** the pour is skipped, the log states that the temperature sensor is unavailable, and the carousel continues to the next pass

#### Scenario: Pan stays cold on every attempt
- **WHEN** the temperature check is enabled and every valid reading across all 4 attempts is below 130 °C
- **THEN** the pour is skipped and the log states the pan is below the minimum temperature

#### Scenario: Temp check OFF
- **WHEN** the temperature check is disabled and the sensor is invalid
- **THEN** the pour proceeds immediately, with no retry delay

### Requirement: Cooldown terminates on sensor loss
While forced-air cooling is active because the pan exceeded 145 °C, the firmware SHALL track the temperature using valid readings only, and SHALL switch the air relay OFF once a valid reading is at or below 145 °C. If the sensor becomes invalid during cooldown, the firmware SHALL switch the air relay OFF, log the sensor fault, skip the pour for that pass and continue the cycle.

#### Scenario: Cooldown completes
- **WHEN** the air relay is ON for cooldown and a valid reading drops to 145 °C or below
- **THEN** the air relay is switched OFF

#### Scenario: Sensor fails mid-cooldown
- **WHEN** the air relay is ON for cooldown and the sensor becomes invalid
- **THEN** the air relay is switched OFF within 1 second, the pour is skipped and the cycle continues

### Requirement: Pour verification with unavailable sensor
When the temperature check is enabled, the firmware SHALL verify a pour by requiring a drop of at least 15 °C between valid readings taken before and after the pour. If either reading is unavailable, the firmware SHALL treat the pour as valid and log it as unverified. This preserves the existing outcome and makes it visible.

#### Scenario: Verified pour
- **WHEN** valid readings are 142 °C before and 122 °C after the pour
- **THEN** the pour is recorded as valid with a 20 °C drop

#### Scenario: Unverifiable pour
- **WHEN** the sensor is invalid before or after the pour
- **THEN** the pour is recorded as valid and the log marks it as unverified due to sensor unavailability
