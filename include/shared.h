/**
 * @file shared.h
 * @brief Thread-safe structures, definitions, and FreeRTOS handles for ESP32-S3 Firmware.
 *        HEADER DECLARATIONS ONLY — Single Source of Truth for hardware mapping.
 *
 * This header is the SINGLE SOURCE OF TRUTH for:
 *   - Hardware pin assignments & UART configuration constants
 *   - The Parameters struct (EEPROM-backed settings)
 *   - MachineState enum (finite state machine states)
 *   - SharedData struct (thread-safe telemetry passed between tasks)
 *   - All FreeRTOS primitives (mutexes, queue, event group, task handles)
 *
 * Single Source of Truth for:
 *   - Pin definitions and motion constants
 *   - EEPROM Parameters struct (including enableTempCheck toggle)
 *   - SharedData telemetry struct
 *   - FreeRTOS handles
 *
 * TASK OVERVIEW & RESPONSIBILITIES:
 * ─────────────────────────────────
 * 1. UI Rendering:
 *    - STATUS Screen (~20 Hz refresh): Live state, temperature, step positions, 
 *      order progress percentage, sensor states, and system notifications.
 *    - MENU Screen: Parameter editor for nozzle acceleration, plunger PWM, cook time, 
 *      batter-level, temperature-check, Raspberry Pi display, oil-feed, and preheat-bypass settings.
 *
 * 2. Direct Joystick Direction Control:
 *    - UP / DOWN: Navigate settings and the [SET & SAVE] and BACK menu actions.
 *    - RIGHT: Increase numerical values / Turn toggles ON.
 *    - LEFT: Decrease numerical values / Turn toggles OFF.
 *    - SW BUTTON: Select [SET & SAVE] or toggle edit mode.
 */



#pragma once

#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/semphr.h>
#include <freertos/queue.h>
#include <freertos/event_groups.h>
#include "driver/uart.h"
#include "preheat_bypass_control.h"
#include "plunger_control.h"
#include "order_progress.h"

// ===============================================================================
//  HARDWARE PIN ASSIGNMENTS & UART CONSTANTS
// ===============================================================================

static const uart_port_t UART_PORT           = UART_NUM_1;
static const gpio_num_t  UART_TX_PIN         = GPIO_NUM_17; // ESP32 TX -> Pi RX
static const gpio_num_t  UART_RX_PIN         = GPIO_NUM_18; // ESP32 RX -> Pi TX
static const int         UART_BAUD_RATE      = 115200;
static const int         UART_RX_BUFFER_SIZE = 1024;

// Stepper Motor Drivers & Limit Sensors
static const int PIN_STATION_ENA  = 37;
static const int PIN_STATION_DIR  = 5;
static const int PIN_STATION_PUL  = 35;
static const int PIN_STATION_SENS = 12;   // Inductive Sensor - Carousel Notch

static const int PIN_SPREAD_ENA   = 4;
static const int PIN_SPREAD_DIR   = 5;    // Shared direction GPIO with Station Stepper
static const int PIN_SPREAD_PUL   = 6;
static const int PIN_SPREAD_SENS  = 11;   // Inductive Sensor - Spread Limits

static const int PIN_LID_STEPPER_ENA = 3;   
static const int PIN_LID_STEPPER_DIR = 7;   
static const int PIN_LID_STEPPER_PUL = 21;  
static const int PIN_LID_SENS_UP    = 10;  // NC Limit Switch - Lid Homing

// Actuators, Relays & Sensors
static const int PIN_PLUNGER_PWM   = 16;  // DC Plunger PWM Output
static const int LEDC_CHANNEL      = 0;
static const int LEDC_FREQ_HZ      = 5000;
static const int LEDC_RESOLUTION   = 8;    // Duty Resolution: 0-255

static const int PIN_RELAY_CLEAN   = 40;  // Forced Airflow & Cleaning Relay
static const int PIN_RELAY_FEED    = 42;  // Pneumatic Batter Feed Relay
static const int PIN_RELAY_RELEASE = 41;  // Pressure Release Relay

static const int PIN_LEVEL_SEN1    = 46;  // Upper Batter Level Sensor
static const int PIN_LEVEL_SEN2    = 13;  // Lower Batter Level Sensor

// Peripherals & Buses
static const int PIN_I2C_SDA      = 8;   // OLED Dedicated SDA
static const int PIN_I2C_SCL      = 9;   // OLED Dedicated SCL
static const int PIN_SENSOR_SDA   = 1;   // MLX90614 Dedicated SDA (Wire1)
static const int PIN_SENSOR_SCL   = 2;   // MLX90614 Dedicated SCL (Wire1)

static const int PIN_JOY_X        = 14;  // Analog Joystick X-Axis
static const int PIN_JOY_Y        = 15;  // Analog Joystick Y-Axis
static const int PIN_JOY_SW       = 38;  // Joystick Push Button Switch

static const uint8_t OLED_I2C_ADDR = 0x3C;
static const int     OLED_WIDTH    = 128;
static const int     OLED_HEIGHT   = 128;
static const int     PIN_BUZZER    = 0;   // Audio Alarm Output

// Motion Mechanics Constants
static const long  STATION_STEPS_PER_REV = 76850;
static const long  SPREAD_STEPS_PER_REV  = 22800;

static const float STATION_MAX_SPEED = 5200.0f;
static const float STATION_ACCEL     = 2200.0f;
static const float SPREAD_ACCEL      = 2500.0f;

static const long  STATION_STARTUP_MASK_STEPS = 3000;
static const long  SPREAD_CW_STOP_STEPS       = 20;   // Extra CW steps after the pour-pass sensor trigger
static const long  SPREAD_CCW_STOP_STEPS      = 100;  // Extra CCW steps after the return-pass trigger (initial position)
static const unsigned long SPREAD_SENSOR_LOCKOUT_MS = 300;

// EEPROM Storage Configuration
static const int      EEPROM_SIZE      = 64;
static const uint16_t EEPROM_SIGNATURE = 0xBEEF;

// EEPROM Backed Parameter Structure
struct Parameters {
    uint16_t signature;
    int      nozzleAccel;
    int      plungerPWM;
    int      cookTime;
    bool     bypassLevel;
    bool     enableTempCheck; // Toggle pan temperature checking ON/OFF
    bool     bypassPiDisplay; // Bypass Raspberry Pi Display requirement ON/OFF
    int      localHopperOrder;// Custom local hopper order count (1-20)
    int      oilFeedDelay;    // Oil-feed relay ON-duration (ms); retained for EEPROM compatibility
    int      localOrderCounter; // Persistent local order counter
    uint64_t preheatBypassTag; // Tagged ON/OFF setting; invalid legacy bytes map to OFF.
    uint32_t ccwPwmDropSetting; // Tagged CCW plunger PWM drop; invalid legacy bytes map to 40.
};

static_assert(sizeof(Parameters) <= EEPROM_SIZE,
              "EEPROM-backed Parameters must fit in EEPROM_SIZE");

// Machine State Machine Enumeration
enum class MachineState : uint8_t {
    IDLE = 0,
    HOMING,
    PREHEATING,
    STATION_MOVING,
    STATION_STOPPED,
    TEMP_CHECK,
    RELAY_SEQUENCE,
    SPREAD_MOVING,
    SPREAD_STOPPED,
    COOKING_WAIT,
    CLEANING,
    MAINTENANCE,
    STOPPING,
    PAUSED,
    FAULT,
    PREHEATING_EXIT
};

inline const char* stateName(MachineState s) {
    switch (s) {
        case MachineState::IDLE:            return "IDLE";
        case MachineState::HOMING:          return "HOMING";
        case MachineState::PREHEATING:      return "PREHEATING";
        case MachineState::STATION_MOVING:  return "STATION MVG";
        case MachineState::STATION_STOPPED: return "STATION STP";
        case MachineState::TEMP_CHECK:      return "TEMP CHECK";
        case MachineState::RELAY_SEQUENCE:  return "RELAY SEQ";
        case MachineState::SPREAD_MOVING:   return "SPREAD MVG";
        case MachineState::SPREAD_STOPPED:  return "SPREAD STP";
        case MachineState::COOKING_WAIT:    return "COOKING";
        case MachineState::CLEANING:        return "CLEANING";
        case MachineState::MAINTENANCE:     return "MAINTENANCE";
        case MachineState::STOPPING:        return "STOPPING";
        case MachineState::PAUSED:          return "PAUSED";
        case MachineState::FAULT:           return "** FAULT **";
        case MachineState::PREHEATING_EXIT: return "PREHEAT EXIT";
        default:                            return "UNKNOWN";
    }
}

// Inter-Task Command Enumeration
enum class UiCommand : uint8_t {
    NONE = 0,
    START,
    STOP,
    EMERGENCY_STOP,
    CLEAN_START,
    MAINTENANCE_START,
    PARAMS_UPDATED
};

// Thread-Safe Shared Telemetry Structure
struct SharedData {
    MachineState state;
    bool         isPreheating;
    float        panTempC;        // Last VALID pan object temperature (written only by TempSensorTask)
    float        panArrayTempC[4]; // Physical-pan temperatures; P0 is the Station 1 start reference during preheat.
    int          activePanIndex;   // Currently active pan index at Station 1 (0..3)
    bool         turnOffThirdBurnerReminder; // Latched when a measured pan exceeds the preheat temperature limit.
    float        ambientTempC;    // Last VALID sensor ambient temperature
    uint32_t     tempLastOkMs;    // millis() of last valid sample; 0 = never
    uint32_t     tempSampleSeq;   // Incremented on every valid sample
    uint16_t     tempFailCount;   // Consecutive failed reads
    uint16_t     tempRecoveries;  // Cumulative I2C bus recoveries
    uint8_t      tempLastErr;     // TempErr class of the last failed read
    int          stationCount;
    int          spreadCount;
    long         stationPos;
    long         spreadPos;
    unsigned long cookTimerMs;
    uint32_t     cycleWindowStartMs; // millis() when the active cycle window began (lid closed)
    uint32_t     cycleWindowMs;      // Active cycle window length; 0 = no active window
    uint32_t     cyclePausedMs;      // Completed pause time inside the active window
    uint32_t     cyclePauseStartMs;  // millis() when the ongoing pause began
    bool         cyclePaused;        // A pause is ongoing inside the active window
    uint32_t     preheatStartMs;     // millis() when the current preheat session began
    uint32_t     preheatPauseBaseMs; // pausedTotalMs at that moment
    uint32_t     pausedTotalMs;      // Completed pause time since boot (mirror of machine task)
    uint32_t     pauseStartMs;       // millis() when the ongoing pause began
    bool         pauseActive;        // A pause is ongoing
    bool         isRunning;

    int          userId;
    int          completedHoppers;  // Accepted pours at Station 1; shown on OLED/Pi and drives order completion
    int          deliveredHoppers;  // Hoppers that reached Station 4 removal; logged only
    int          targetHoppers;
    
    int          stationQueue[3];
    
    bool         sen1Triggered;
    bool         sen2Triggered;
    bool         batterWarning;
    
    char         faultMsg[48];
};

// Global FreeRTOS Handles Declaration
extern SemaphoreHandle_t  g_paramsMutex;
extern SemaphoreHandle_t  g_sharedMutex;
extern QueueHandle_t      g_cmdQueue;
extern EventGroupHandle_t g_machineEventGroup;

static const EventBits_t EVT_MACHINE_RUNNING = BIT0;
static const EventBits_t EVT_MACHINE_FAULT   = BIT1;
static const EventBits_t EVT_PARAMS_DIRTY    = BIT2;
static const EventBits_t EVT_PAUSE_PENDING   = BIT3;
static const EventBits_t EVT_MACHINE_PAUSED  = BIT4;
static const EventBits_t EVT_RESUME_REQUEST  = BIT5;

extern Parameters  g_params;
extern SharedData  g_shared;
extern bool        g_uartDriverReady;
extern volatile uint32_t g_pauseRequestAtMs;

extern TaskHandle_t g_machineTaskHandle;
extern TaskHandle_t g_displayTaskHandle;
extern TaskHandle_t g_uartTaskHandle;
extern TaskHandle_t g_tempTaskHandle;