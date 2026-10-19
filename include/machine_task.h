/**
 * @file machine_task.h
 * @brief Public interface for the FreeRTOS machine task (Core 1).
 *
 * The machine task owns all actuator hardware:
 *   - Station stepper  (AccelStepper)
 *   - Spread stepper   (AccelStepper)
 *   - Plunger DC motor (LEDC PWM)
 *   - Relays: clean / feed / release
 *   - Sensors: station inductive, spread inductive
 *   - Temperature: MLX90614 IR sensor
 */

#pragma once
#include "shared.h"

/**
 * @brief FreeRTOS task function – pin to Core 1.
 *
 * Usage in main.cpp:
 * @code
 *   xTaskCreatePinnedToCore(machineTask, "MachineTask",
 *                           8192, nullptr, 5,
 *                           &g_machineTaskHandle, 1);
 * @endcode
 *
 * @param pvParameters  Unused (pass nullptr).
 */
void machineTask(void* pvParameters);
