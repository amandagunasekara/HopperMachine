/**
 * @file display_task.h
 * @brief Public interface for the FreeRTOS display task (Core 0).
 *
 * The display task owns:
 *   - SH1107 OLED via I²C
 *   - Joystick (analog X/Y + digital SW)
 *   - EEPROM parameter editing and saving
 *   - Sending UiCommand messages to the machine task via g_cmdQueue
 */

#pragma once
#include "shared.h"

/**
 * @brief FreeRTOS task function – pin to Core 0.
 *
 * Usage in main.cpp:
 * @code
 *   xTaskCreatePinnedToCore(displayTask, "DisplayTask",
 *                           6144, nullptr, 3,
 *                           &g_displayTaskHandle, 0);
 * @endcode
 *
 * @param pvParameters  Unused (pass nullptr).
 */
void displayTask(void* pvParameters);
