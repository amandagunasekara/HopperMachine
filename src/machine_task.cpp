/**
 * @file machine_task.cpp
 * @brief FreeRTOS task – Core 1.  Cooking machine state machine.
 *
 * ┌─────────────────────────────────────────────────────────────────────┐
 * │  STATE MACHINE FLOW                                                 │
 * │                                                                     │
 * │  IDLE ──(START cmd)──► STATION_MOVING                              │
 * │                              │                                      │
 * │             (1st valid sensor hit → HARD STOP)                     │
 * │             (triggers < 3000 steps silently ignored)               │
 * │                              │                                      │
 * │                        STATION_STOPPED                              │
 * │                              │                                      │
 * │                         TEMP_CHECK  (shared reading, up to 4 tries) │
 * │                              │                                      │
 * │                    ┌─ LEVEL CHECK ─┐                               │
 * │                    │ SEN1+SEN2 off → FAULT "No Batter – STOP"      │
 * │                    │ SEN1 off only → warning on display, continue  │
 * │                    └───────────────┘                               │
 * │                              │                                      │
 * │                       RELAY_SEQUENCE                                │
 * │                        clean→feed→release                           │
 * │                              │                                      │
 * │                        SPREAD_MOVING                                │
 * │                         (stepper + plunger PWM)                    │
 * │                              │                                      │
 * │                        SPREAD_STOPPED  (position reset)            │
 * │                              │                                      │
 * │                        COOKING_WAIT  (dwell timer)                 │
 * │                              │                                      │
 * │                  ◄──(next cycle)──┘  → STATION_MOVING             │
 * │                                                                     │
 * │  Active state ──(joystick DOWN) ──► PAUSED ──(UP)──► resume       │
 * │  ANY state ──(emergency stop) ──► STOPPING ──► IDLE               │
 * │  ANY state ──(fault)    ──► FAULT  (operator clears, → IDLE)      │
 * └─────────────────────────────────────────────────────────────────────┘
 *
 * CHANGE LOG vs v1 superloop
 * ──────────────────────────
 *  [Fix 1]  Station stops on the FIRST valid sensor detection (was 2nd).
 *
 *  [Fix 2]  Startup false-positive mask: any station trigger within the
 *           first STATION_STARTUP_MASK_STEPS (3000) steps from position 0
 *           is silently discarded.  After that window the first real edge
 *           causes an instantaneous HARD STOP via
 *           stepper.setCurrentPosition(current) — no deceleration ramp.
 *
 *  [Fix 3]  Two batter level sensors (GPIO 11 = SEN1, GPIO 46 = SEN2):
 *             SEN1 not triggered (HIGH)        → warning "Refill Batter"
 *             SEN1 AND SEN2 not triggered      → FAULT, machine stops
 *           Sensors are polled in IDLE, between cycles, and during
 *           COOKING_WAIT so the display always shows current status.
 *
 * TASK OVERVIEW & RESPONSIBILITIES:
 * ─────────────────────────────────
 * 1. Motion & Actuator Control:
 *    - Controls Station Carousel Stepper, Spread Motor Stepper, and Lid Stepper[cite: 9].
 *    - Manages Pneumatic Feed, Clean Air, and Release Relays alongside Plunger DC Motor PWM[cite: 9].
 *
 * 2. Temperature Monitoring & Air Cooling:
 *    - Consumes the validated pan temperature published by TempSensorTask (Core 0),
 *      which is the sole owner of the MLX90614 / Wire1 bus (see temp_sensor.cpp).
 *    - Evaluates the MIN_PAN_TEMP_C - MAX_PAN_TEMP_C window, retrying invalid / too-cold readings[cite: 9].
 *    - Activates forced airflow cooling (PIN_RELAY_CLEAN) above MAX_PAN_TEMP_C, bounded by the cycle window[cite: 9].
 *
 * 3. Sensor Debounce & Safety:
 *    - Evaluates Inductive Notch Sensors with startup step masks to prevent false triggers[cite: 9].
 *    - Monitors Upper (SEN1) and Lower (SEN2) batter level sensors[cite: 9].
 *
 * 4. Inter-Task Synchronization & UART Telemetry:
 *    - Receives order/mode commands from g_cmdQueue and joystick pause/resume requests via event bits.
 *    - Transmits telemetry JSON packets over UART to Raspberry Pi strictly upon station arrival[cite: 9].
 */

/**
 * @file machine_task.cpp
 * @brief FreeRTOS task – Core 1 (Priority 5). Cooking machine state machine & forced cooling logic[cite: 9].
 */

#include "machine_task.h"
#include "pause_control.h"
#include "pan_temp_limits.h"
#include "preheat_control.h"
#include "maintenance_control.h"
#include "oil_feed_control.h"
#include "cooldown_budget.h"
#include "quick_reorder.h"
#include <AccelStepper.h>
#include "temp_sensor.h"
#include <EEPROM.h>
#include "driver/uart.h"

// Hardware Stepper Motor Drivers
static AccelStepper stepper(AccelStepper::DRIVER, PIN_STATION_PUL, PIN_STATION_DIR);
static AccelStepper stepperSpread(AccelStepper::DRIVER, PIN_SPREAD_PUL, PIN_SPREAD_DIR);
static AccelStepper stepperLid(AccelStepper::DRIVER, PIN_LID_STEPPER_PUL, PIN_LID_STEPPER_DIR);

// Lid Stepper Position Constants
static const long POS_LIMIT_SWITCH = 0;      // Physical limit switch home (Top)
static const long LID_OPEN         = -8000;  // Standby clearance height
static const long LID_CLOSED       = -10550; // Sealed position on pan

// Pan Temperature Window (MIN_PAN_TEMP_C / MAX_PAN_TEMP_C in pan_temp_limits.h) & TEMP_CHECK Retry Policy
static const int      TEMP_CHECK_ATTEMPTS = 4;       // First attempt + 3 retries
static const uint32_t TEMP_CHECK_RETRY_MS = 1000;    // Spacing between attempt starts
static const uint32_t TEMP_FRESH_WAIT_MS  = 1000;    // Max wait for a new valid sample
static const uint32_t TEMP_POLL_MS        = 50;      // Stop-request / snapshot poll period
static const uint32_t COOLDOWN_POLL_MS    = 250;     // Cooldown sensor-loss detection period
static const float    POUR_MIN_DROP_C     = 15.0f;   // Required temperature drop for a verified pour
static const uint32_t POUR_BEFORE_MAX_AGE_MS = 500;  // Max age of the pre-pour reading

// Local Parameter Cache (Refreshed from EEPROM g_params)
static int  localNozzleAccel      = 1800;
static int  localPlungerPWM       = 120;
static int  localCcwPwmDrop       = plunger_control::DEFAULT_CCW_PWM_DROP;
static int  localCookTime        = 10000;
static bool localBypassLevel      = false;
static bool localEnableTempCheck  = true; 
static bool localBypassPiDisplay  = false; // Local cache for Pi Display bypass toggle
static int  localOilFeedDuration  = 500;

// Forward Declarations
static void sendTelemetryToPi();
static void updateTelemetry();
static bool handlePreheatingSequence(bool resume);
static bool showPreheatingExit();
static void publishPreheatPanTemperatures(const float (&panTemps)[4],
                                          const bool (&panTempKnown)[4],
                                          int activePan);
static void runPlungerCleaningLoop();
static void runMaintenanceLoop();
static void handleStopping();   
static int  checkLevelSensors();
static bool handleStationMoving(uint8_t stopAtNotch = 1, bool resetOrigin = true);
static bool handleStationStopped();
static bool findFreshStationNotch();
static bool pauseCheckpoint();
static bool waitWithStopCheck(uint32_t ms);
static uint32_t activeElapsedSince(uint32_t startMs, uint32_t pauseTotalAtStart);

static uint32_t plungerPwmDuty = 0;
static uint32_t pausedAccumulatedMs = 0;
static uint32_t stationNotchMs = 0;                 // millis() when Step 1 stopped at the notch
static uint32_t pauseTotalAtStationNotch = 0;       // pausedAccumulatedMs at that moment
static bool auxiliaryModeActive = false;
static bool auxiliaryModeExitRequested = false;
static bool auxiliaryModeHasPausedProduction = false;
static bool restartAfterAuxiliaryModeRequested = false;
static bool productionRestartRequested = false;
static bool productionIsPreheating = false;
static bool productionEnded = false;                // A production run has ended since boot
static uint32_t productionEndMs = 0;                // millis() when it last ended
static bool maintenanceSafetyPending = false;
static maintenance_control::SpreadReference spreadReference;

// One order's preheat state; kept across overrides so preheating resumes in place.
struct PreheatSession {
    bool referenced = false;            // P0 validated at a fresh Station 1 notch
    float panTemps[preheat_control::PAN_COUNT] = {};
    bool panTempKnown[preheat_control::PAN_COUNT] = {};
    uint8_t panRouteStations[preheat_control::PAN_COUNT] = {};
    int currentPan = 0;                 // Pan at Station 1 at the last stopped notch
    uint32_t preheatIndex = 0;
    bool coldPanRoutingActive = false;
    bool routesAdvanced = false;        // Routes stepped for an advance that has not completed
    uint32_t maintenanceNotches = 0;    // Notches stopped at by maintenance since the pause
    uint32_t activeStartMs = 0;         // Session clock: active (unpaused) ms since this
    uint32_t pauseBaseline = 0;         //   start, via activeElapsedSince()
    uint32_t readAtMs[preheat_control::PAN_COUNT] = {};   // Session time of last settled visit
    float visitTemp[preheat_control::PAN_COUNT] = {};     // Reading at that visit
    bool visitKnown[preheat_control::PAN_COUNT] = {};
    float rateCps[preheat_control::PAN_COUNT] = {
        preheat_control::DEFAULT_RATE_CPS, preheat_control::DEFAULT_RATE_CPS,
        preheat_control::DEFAULT_RATE_CPS, preheat_control::DEFAULT_RATE_CPS};
    uint32_t lastMoveMs = preheat_control::DEFAULT_MOVE_MS;  // Active time of the last advance
    uint32_t holdCount = 0;
};
static PreheatSession preheatSession;

static void writePlungerPwm(uint32_t duty) {
    plungerPwmDuty = duty;
    ledcWrite(LEDC_CHANNEL, duty);
}

// Ends the OLED cycle countdown; the row shows "--" until the next window.
static void clearCycleWindow() {
    if (xSemaphoreTake(g_sharedMutex, pdMS_TO_TICKS(10)) != pdTRUE) return;
    g_shared.cycleWindowMs = 0;
    g_shared.cyclePaused   = false;
    xSemaphoreGive(g_sharedMutex);
}

static uint32_t activeElapsedSince(uint32_t startMs, uint32_t pauseTotalAtStart) {
    uint32_t wallElapsed = millis() - startMs;
    uint32_t pausedElapsed = pausedAccumulatedMs - pauseTotalAtStart;
    return wallElapsed > pausedElapsed ? wallElapsed - pausedElapsed : 0;
}

/**
 * @brief Transmits state-change JSON telemetry over UART to the Raspberry Pi
 *        Dispatches live telemetry during cycle changes, pour confirmations, and heartbeats
 */
static void sendTelemetryToPi() {
    // Skip UART telemetry transmission if local display bypass is active
    if (localBypassPiDisplay) {
        return;
    }

    SharedData snap;
    if (xSemaphoreTake(g_sharedMutex, 0) == pdTRUE) {
        snap = g_shared;
        xSemaphoreGive(g_sharedMutex);

        if (snap.targetHoppers <= 0 || snap.userId <= 0) {
            return;
        }

        const int progressPct = order_progress::progressPercent(
            snap.completedHoppers, snap.targetHoppers, snap.stationQueue);

        static unsigned long lastTxTime    = 0;
        static int           lastProgress  = -1;
        static int           lastCompleted = -1;
        static MachineState  lastState     = MachineState::IDLE;

        unsigned long now = millis();

        bool progressChanged = (progressPct != lastProgress ||
                                snap.completedHoppers != lastCompleted ||
                                snap.state != lastState);

        bool heartbeatDue    = (now - lastTxTime >= 3000); 

        if (!progressChanged && !heartbeatDue) {
            return;
        }

        lastTxTime    = now;
        lastProgress  = progressPct;
        lastCompleted = snap.completedHoppers;
        lastState     = snap.state;

        // Stay PROCESSING while the last counted hoppers are still cooking.
        const char* statusStr =
            order_progress::isOrderComplete(snap.completedHoppers, snap.targetHoppers,
                                            snap.stationQueue)
                ? "Completed" : "PROCESSING";

        char message[256];
        int message_length = snprintf(
            message,
            sizeof(message),
            "{\"type\":\"telemetry\",\"order_id\":%d,\"status\":\"%s\",\"completed\":%d,\"target\":%d,\"percentage\":%d,\"temp\":%.1f}\n",
            snap.userId,
            statusStr,
            snap.completedHoppers,
            snap.targetHoppers,
            progressPct,
            snap.panTempC);

        if (message_length > 0) {
            uart_write_bytes(UART_PORT, message, static_cast<size_t>(message_length));
            Serial.printf("[TX -> Pi Live Progress] %s", message);
        }
    }
}

/**
 * @brief Updates local motor step positions in thread-safe RAM for OLED rendering[cite: 9].
 *        (Pan temperature is published by TempSensorTask, not here.)
 */
static void updateTelemetry() {
    if (xSemaphoreTake(g_sharedMutex, 0) == pdTRUE) {
        g_shared.stationPos = stepper.currentPosition();
        g_shared.spreadPos  = stepperSpread.currentPosition();
        xSemaphoreGive(g_sharedMutex);
    }
}

/**
 * @brief Sets current MachineState thread-safely and logs transition to Serial monitor[cite: 9].
 */
static void setState(MachineState s) {
    if (xSemaphoreTake(g_sharedMutex, pdMS_TO_TICKS(10)) == pdTRUE) {
        g_shared.state     = s;
        g_shared.isRunning = (s != MachineState::IDLE   &&
                              s != MachineState::FAULT  &&
                              s != MachineState::STOPPING);
        xSemaphoreGive(g_sharedMutex);
    }
    Serial.printf("[SM State Transition] -> %s\n", stateName(s));
}

/**
 * @brief Latches emergency system FAULT state, halts all stepper motors instantly, and turns off all relays/PWM[cite: 9].
 */
static void setFault(const char* msg) {
    Serial.printf("[FAULT TRIGGERED] %s -> Emergency stop executed!\n", msg);
    stepper.setCurrentPosition(stepper.currentPosition());     
    stepperSpread.setCurrentPosition(stepperSpread.currentPosition()); 
    stepperLid.setCurrentPosition(stepperLid.currentPosition());

    writePlungerPwm(0);
    digitalWrite(PIN_RELAY_CLEAN,   LOW);
    digitalWrite(PIN_RELAY_FEED,    LOW);
    digitalWrite(PIN_RELAY_RELEASE, LOW);

    if (xSemaphoreTake(g_sharedMutex, pdMS_TO_TICKS(20)) == pdTRUE) {
        g_shared.state     = MachineState::FAULT;
        g_shared.isRunning = false;
        snprintf(g_shared.faultMsg, sizeof(g_shared.faultMsg), "%s", msg);
        xSemaphoreGive(g_sharedMutex);
    }

    xEventGroupSetBits(g_machineEventGroup, EVT_MACHINE_FAULT);
}

/**
 * @brief Copies working configuration settings from EEPROM-backed g_params into local task cache[cite: 9].
 */
static void refreshParams() {
    if (xSemaphoreTake(g_paramsMutex, pdMS_TO_TICKS(20)) == pdTRUE) {
        localNozzleAccel     = g_params.nozzleAccel;
        localPlungerPWM      = g_params.plungerPWM;
        localCcwPwmDrop      = plunger_control::dropValue(g_params.ccwPwmDropSetting);
        localCookTime        = g_params.cookTime;
        localBypassLevel     = g_params.bypassLevel;
        localEnableTempCheck = g_params.enableTempCheck; 
        localBypassPiDisplay = g_params.bypassPiDisplay; 
        localOilFeedDuration =
            oil_feed_control::clampDurationMs(g_params.oilFeedDelay);
        xSemaphoreGive(g_paramsMutex);
    }
    stepperSpread.setMaxSpeed(static_cast<float>(localNozzleAccel));
    stepperSpread.setAcceleration(SPREAD_ACCEL);

    Serial.printf("[Params Refreshed] Accel=%d | PWM=%d | CcwDrop=%d | CookTime=%dms | OilFeed=%dms | BypassLevel=%s | TempCheck=%s | BypassPiDisp=%s\n",
                  localNozzleAccel, localPlungerPWM, localCcwPwmDrop, localCookTime, localOilFeedDuration,
                  localBypassLevel ? "ON" : "OFF",
                  localEnableTempCheck ? "ON" : "OFF",
                  localBypassPiDisplay ? "ON" : "OFF");
}

/**
 * @brief Services a latched pause request, stopping and restoring active work around the pause.
 */
static bool pauseCheckpoint() {
    EventBits_t bits = xEventGroupGetBits(g_machineEventGroup);
    if ((bits & EVT_PAUSE_PENDING) == 0) return true;

    if (auxiliaryModeActive) {
        digitalWrite(PIN_RELAY_CLEAN, LOW);
        digitalWrite(PIN_RELAY_FEED, LOW);
        digitalWrite(PIN_RELAY_RELEASE, LOW);
        digitalWrite(PIN_BUZZER, HIGH);
        writePlungerPwm(0);

        stepper.stop();
        stepperSpread.stop();
        stepperLid.stop();
        while (stepper.isRunning() || stepperSpread.isRunning() || stepperLid.isRunning()) {
            stepper.run();
            stepperSpread.run();
            stepperLid.run();
            taskYIELD();
        }

        xEventGroupClearBits(g_machineEventGroup, EVT_PAUSE_PENDING | EVT_RESUME_REQUEST);
        auxiliaryModeExitRequested = true;
        Serial.println("[Override] DOWN -> override outputs off, axes stopped; returning to production pause.");
        return false;
    }

    xSemaphoreTake(g_sharedMutex, portMAX_DELAY);
    MachineState previousState = g_shared.state;
    xSemaphoreGive(g_sharedMutex);

    const bool stationMoving = stepper.distanceToGo() != 0;
    const bool spreadMoving  = stepperSpread.distanceToGo() != 0;
    const bool lidMoving     = stepperLid.distanceToGo() != 0;
    const long stationTarget = stepper.currentPosition() + stepper.distanceToGo();
    const long spreadTarget  = stepperSpread.currentPosition() + stepperSpread.distanceToGo();
    const long lidTarget     = stepperLid.currentPosition() + stepperLid.distanceToGo();
    const bool cleanRelay    = digitalRead(PIN_RELAY_CLEAN) == HIGH;
    const bool feedRelay     = digitalRead(PIN_RELAY_FEED) == HIGH;
    const bool releaseRelay  = digitalRead(PIN_RELAY_RELEASE) == HIGH;
    const bool buzzerOn      = digitalRead(PIN_BUZZER) == LOW;
    const uint32_t resumePwm = plungerPwmDuty;
    const uint32_t pauseStartMs = millis();

    // Freeze the OLED cycle countdown and preheat timer while paused.
    if (xSemaphoreTake(g_sharedMutex, pdMS_TO_TICKS(10)) == pdTRUE) {
        g_shared.pauseActive  = true;
        g_shared.pauseStartMs = pauseStartMs;
        if (g_shared.cycleWindowMs > 0) {
            g_shared.cyclePaused       = true;
            g_shared.cyclePauseStartMs = pauseStartMs;
        }
        xSemaphoreGive(g_sharedMutex);
    }

    uint32_t requestAtMs = g_pauseRequestAtMs;
    digitalWrite(PIN_RELAY_CLEAN, LOW);
    digitalWrite(PIN_RELAY_FEED, LOW);
    digitalWrite(PIN_RELAY_RELEASE, LOW);
    digitalWrite(PIN_BUZZER, HIGH);
    writePlungerPwm(0);

    if (stationMoving) stepper.stop();
    if (spreadMoving) stepperSpread.stop();
    if (lidMoving) stepperLid.stop();
    Serial.printf("[SM] Pause response began %lu ms after joystick sample; outputs off and axis stopping started.\n",
                  static_cast<unsigned long>(millis() - requestAtMs));

    while ((stationMoving && stepper.isRunning()) ||
           (spreadMoving && stepperSpread.isRunning()) ||
           (lidMoving && stepperLid.isRunning())) {
        if (stationMoving) stepper.run();
        if (spreadMoving) stepperSpread.run();
        if (lidMoving) stepperLid.run();
        taskYIELD();
    }

    setState(MachineState::PAUSED);
    xEventGroupSetBits(g_machineEventGroup, EVT_MACHINE_PAUSED);
    xEventGroupClearBits(g_machineEventGroup, EVT_PAUSE_PENDING);
    Serial.println("[SM] Machine PAUSED - waiting for joystick UP.");

    while (true) {
        EventBits_t pausedBits = xEventGroupGetBits(g_machineEventGroup);
        if (maintenanceSafetyPending && (pausedBits & EVT_RESUME_REQUEST) != 0) {
            xEventGroupClearBits(g_machineEventGroup, EVT_RESUME_REQUEST);
            Serial.println("[Override] Resume blocked: maintenance lid/nozzle safety setup must succeed before production can restart.");
            pausedBits = xEventGroupGetBits(g_machineEventGroup);
        }
        if ((pausedBits & EVT_RESUME_REQUEST) != 0) break;

        UiCommand cmd;
        if (xQueuePeek(g_cmdQueue, &cmd, 0) == pdTRUE &&
            cmd == UiCommand::EMERGENCY_STOP) {
            xQueueReceive(g_cmdQueue, &cmd, 0);
            Serial.println("[SM] Emergency-stop command received while paused.");
            handleStopping();
            return false;
        }

        if (xQueuePeek(g_cmdQueue, &cmd, 0) == pdTRUE &&
            (cmd == UiCommand::CLEAN_START || cmd == UiCommand::MAINTENANCE_START)) {
            xQueueReceive(g_cmdQueue, &cmd, 0);
            auxiliaryModeHasPausedProduction = true;
            auxiliaryModeExitRequested = false;
            xEventGroupClearBits(g_machineEventGroup, EVT_MACHINE_PAUSED | EVT_RESUME_REQUEST);
            auxiliaryModeActive = true;
            if (cmd == UiCommand::CLEAN_START) {
                Serial.println("[Override] Starting cleaning over the suspended production operation.");
                runPlungerCleaningLoop();
            } else {
                Serial.println("[Override] Starting maintenance over the suspended production operation.");
                runMaintenanceLoop();
            }
            auxiliaryModeActive = false;

            if (!auxiliaryModeExitRequested) {
                auxiliaryModeHasPausedProduction = false;
                return false;
            }

            auxiliaryModeExitRequested = false;
            auxiliaryModeHasPausedProduction = false;
            restartAfterAuxiliaryModeRequested = true;
            setState(MachineState::PAUSED);
            xEventGroupSetBits(g_machineEventGroup, EVT_MACHINE_PAUSED);
            Serial.println("[Override] Exited. Production remains PAUSED; press UP to restart its current phase.");
            continue;
        }

        checkLevelSensors();
        vTaskDelay(pdMS_TO_TICKS(20));
    }

    const uint32_t pausedForMs = millis() - pauseStartMs;
    pausedAccumulatedMs += pausedForMs;
    if (xSemaphoreTake(g_sharedMutex, pdMS_TO_TICKS(10)) == pdTRUE) {
        g_shared.pausedTotalMs = pausedAccumulatedMs;
        g_shared.pauseActive   = false;
        if (g_shared.cyclePaused) {
            g_shared.cyclePausedMs += pausedForMs;
            g_shared.cyclePaused    = false;
        }
        xSemaphoreGive(g_sharedMutex);
    }
    xEventGroupClearBits(g_machineEventGroup,
                         EVT_PAUSE_PENDING | EVT_MACHINE_PAUSED | EVT_RESUME_REQUEST);

    if (restartAfterAuxiliaryModeRequested) {
        restartAfterAuxiliaryModeRequested = false;
        productionRestartRequested = true;
        digitalWrite(PIN_RELAY_CLEAN, LOW);
        digitalWrite(PIN_RELAY_FEED, LOW);
        digitalWrite(PIN_RELAY_RELEASE, LOW);
        digitalWrite(PIN_BUZZER, HIGH);
        writePlungerPwm(0);
        setState(productionIsPreheating ? MachineState::PREHEATING
                                        : MachineState::STATION_MOVING);
        Serial.printf("[Override] UP -> %s; no saved motion target will be restored.\n",
                      productionIsPreheating
                          ? "resuming preheating in place after a fresh notch"
                          : "restarting hopper-making at station moving");
        return false;
    }

    if (stationMoving) stepper.moveTo(stationTarget);
    if (spreadMoving) stepperSpread.moveTo(spreadTarget);
    if (lidMoving) stepperLid.moveTo(lidTarget);
    if (cleanRelay) digitalWrite(PIN_RELAY_CLEAN, HIGH);
    if (feedRelay) digitalWrite(PIN_RELAY_FEED, HIGH);
    if (releaseRelay) digitalWrite(PIN_RELAY_RELEASE, HIGH);
    if (buzzerOn) digitalWrite(PIN_BUZZER, LOW);
    writePlungerPwm(resumePwm);

    setState(previousState);
    Serial.println("[SM] Resuming interrupted operation.");
    return true;
}

/**
 * @brief Non-blocking check: Peeks command queue to verify if user requested STOP or mode change[cite: 9].
 */
static bool stopRequested() {
    if (!pauseCheckpoint()) return true;

    UiCommand cmd;
    if (xQueuePeek(g_cmdQueue, &cmd, 0) == pdTRUE) {
        if (cmd == UiCommand::STOP) {
            xQueueReceive(g_cmdQueue, &cmd, 0);
            Serial.println("[SM] Legacy STOP command received; entering pause checkpoint.");
            g_pauseRequestAtMs = millis();
            xEventGroupSetBits(g_machineEventGroup, EVT_PAUSE_PENDING);
            if (!pauseCheckpoint()) {
                Serial.println("[SM] Pause checkpoint aborted while handling queued STOP.");
                return true;
            }
            return false;
        } 
        else if (cmd == UiCommand::EMERGENCY_STOP) {
            Serial.println("[SM] Emergency-stop command intercepted during active operation.");
            return true;
        } else if (cmd == UiCommand::CLEAN_START) {
            xQueueReceive(g_cmdQueue, &cmd, 0);
            Serial.println("[SM] Cleaning request rejected during active operation; pause with DOWN first.");
            return false;
        } else if (cmd == UiCommand::MAINTENANCE_START) {
            xQueueReceive(g_cmdQueue, &cmd, 0);
            Serial.println("[SM] Maintenance request rejected during active operation; pause with DOWN first.");
            return false;
        }
    }
    return false;
}

/**
 * @brief Sounds piezo audio buzzer on GPIO 0 upon order completion[cite: 9].
 */
static void triggerOrderCompleteBeep() {
    Serial.println("[BUZZER] Order complete! Last hopper at the removal station; sounding three long beeps.");
    // Three 400 ms beeps: distinct from the preheat-ready alert (three short 150 ms beeps).
    for (uint8_t beep = 0; beep < 3; ++beep) {
        digitalWrite(PIN_BUZZER, LOW);
        const bool completed = waitWithStopCheck(400);
        digitalWrite(PIN_BUZZER, HIGH);
        if (!completed) return;
        if (beep < 2 && !waitWithStopCheck(200)) return;
    }
}

/**
 * @brief Debounced digital read of upper limit switch for lid homing[cite: 9].
 */
static bool isLimitSwitchTriggered() {
    if (digitalRead(PIN_LID_SENS_UP) == LOW) {
        delayMicroseconds(500); 
        return (digitalRead(PIN_LID_SENS_UP) == LOW);
    }
    return false;
}

/**
 * @brief Synchronously moves upper lid stepper motor to target step position[cite: 9].
 */
static bool moveLidTo(long targetPosition) {
    stepperLid.setMaxSpeed(3000.0f);
    stepperLid.setAcceleration(1500.0f);
    Serial.printf("[Lid] Moving to absolute position: %ld steps\n", targetPosition);
    stepperLid.moveTo(targetPosition);

    while (stepperLid.distanceToGo() != 0) {
        stepperLid.run();

        if (targetPosition == LID_OPEN && isLimitSwitchTriggered()) {
            stepperLid.stop();
            while (stepperLid.isRunning()) {
                stepperLid.run();
                if (stopRequested()) return false;
            }
            stepperLid.setCurrentPosition(POS_LIMIT_SWITCH);
            Serial.println("[Lid] Safety Stop: Upper limit switch triggered!");
            break;
        }
        if (stopRequested()) return false;
    }
    Serial.printf("[Lid] Position arrived: %ld\n", stepperLid.currentPosition());
    return true;
}

static bool ensureLidOpen() {
    if (!stepperLid.isRunning() &&
        stepperLid.distanceToGo() == 0 &&
        stepperLid.currentPosition() >= LID_OPEN) {
        Serial.printf("[Maintenance Setup] Lid verified open at step %ld.\n",
                      stepperLid.currentPosition());
        return true;
    }

    Serial.println("[Maintenance Setup] Lid is not at its open position; raising it before nozzle movement.");
    return moveLidTo(LID_OPEN);
}

static bool referenceSpreadNozzle() {
    if (spreadReference.isValid() &&
        !stepperSpread.isRunning() &&
        stepperSpread.distanceToGo() == 0) {
        Serial.printf("[Maintenance Setup] Spread nozzle reference verified at step %ld.\n",
                      stepperSpread.currentPosition());
        return true;
    }

    spreadReference.invalidate();
    stepperSpread.setMaxSpeed(static_cast<float>(localNozzleAccel));
    stepperSpread.setAcceleration(SPREAD_ACCEL);

    const long startPosition = stepperSpread.currentPosition();
    const long searchTarget = startPosition - SPREAD_STEPS_PER_REV;
    const bool sensorActiveAtStart = digitalRead(PIN_SPREAD_SENS) == LOW;
    maintenance_control::FreshSpreadSeek seek(sensorActiveAtStart,
                                               SPREAD_STEPS_PER_REV);

    Serial.printf("[Maintenance Setup] Seeking fresh CCW spread reference%s.\n",
                  sensorActiveAtStart ? " after clearing active sensor" : "");
    stepperSpread.moveTo(searchTarget);

    long sensorPosition = 0;
    bool foundSensor = false;
    while (stepperSpread.distanceToGo() != 0) {
        stepperSpread.run();

        const long traveled = startPosition - stepperSpread.currentPosition();
        const bool sensorActive = digitalRead(PIN_SPREAD_SENS) == LOW;
        const maintenance_control::SpreadSeekResult result =
            seek.observe(sensorActive, traveled, stopRequested());

        if (result == maintenance_control::SpreadSeekResult::FOUND) {
            sensorPosition = stepperSpread.currentPosition();
            foundSensor = true;
            break;
        }
        if (result == maintenance_control::SpreadSeekResult::FAILED) break;
        taskYIELD();
    }

    if (!foundSensor) {
        stepperSpread.stop();
        while (stepperSpread.isRunning()) {
            stepperSpread.run();
            taskYIELD();
        }
        Serial.println("[Maintenance Setup] Spread reference failed or was interrupted; carousel motion is inhibited.");
        return false;
    }

    const long referenceTarget = sensorPosition - SPREAD_CCW_STOP_STEPS;
    stepperSpread.moveTo(referenceTarget);
    while (stepperSpread.distanceToGo() != 0) {
        stepperSpread.run();
        if (stopRequested()) {
            stepperSpread.stop();
            while (stepperSpread.isRunning()) {
                stepperSpread.run();
                taskYIELD();
            }
            Serial.println("[Maintenance Setup] Spread reference offset was interrupted; carousel motion is inhibited.");
            return false;
        }
        taskYIELD();
    }

    spreadReference.establish();
    Serial.printf("[Maintenance Setup] Spread nozzle referenced at step %ld (sensor %ld, CCW offset %ld).\n",
                  stepperSpread.currentPosition(), sensorPosition,
                  SPREAD_CCW_STOP_STEPS);
    return true;
}

/**
 * @brief Executes startup homing for upper lid mechanism searching for physical home switch[cite: 9].
 */
static bool performHomingAndStandby() {
    Serial.println("[Lid Homing] Starting dual-stage homing sequence...");
    setState(MachineState::HOMING);
    stepperLid.setMaxSpeed(1000.0f);
    stepperLid.setAcceleration(1500.0f);

    if (isLimitSwitchTriggered()) {
        Serial.println("[Lid Homing] Switch engaged -> Backing down 1200 steps...");
        stepperLid.move(-1200);
        while (stepperLid.distanceToGo() != 0) {
            stepperLid.run();
            if (stopRequested()) return false;
        }
        if (!waitWithStopCheck(200)) return false; 
    }

    Serial.println("[Lid Homing] Driving UP slowly to locate home switch...");
    stepperLid.moveTo(130000); 

    uint32_t startTime = millis();
    uint32_t pauseTotalAtStart = pausedAccumulatedMs;
    while (!isLimitSwitchTriggered()) {
        stepperLid.run();

        if (activeElapsedSince(startTime, pauseTotalAtStart) > 12000) { 
            setFault("Lid Homing Timeout");
            return false;
        }

        if (stopRequested()) {
            stepperLid.setCurrentPosition(stepperLid.currentPosition());
            return false;
        }
    }

    stepperLid.stop();
    while (stepperLid.isRunning()) {
        stepperLid.run();
        if (stopRequested()) return false;
    }

    stepperLid.setCurrentPosition(0);
    Serial.println("[Lid Homing] Successfully homed to Position 0.");

    if (!waitWithStopCheck(200)) return false;
    if (!moveLidTo(LID_OPEN)) return false;
    return true;
}

/**
 * @brief Polls upper (SEN1) and lower (SEN2) batter level sensors and updates shared telemetry[cite: 9].
 */
static int checkLevelSensors() {
    bool sen1 = (digitalRead(PIN_LEVEL_SEN1) == HIGH);  
    bool sen2 = (digitalRead(PIN_LEVEL_SEN2) == HIGH);

    if (xSemaphoreTake(g_sharedMutex, pdMS_TO_TICKS(5)) == pdTRUE) {
        g_shared.sen1Triggered  = sen1;
        g_shared.sen2Triggered  = sen2;
        g_shared.batterWarning  = (!sen1 && sen2 && !localBypassLevel);
        xSemaphoreGive(g_sharedMutex);
    }

    if (localBypassLevel) return 0;

    if (!sen1 && !sen2) return 2; 
    if (!sen1)          return 1; 

    return 0; 
}

/**
 * @brief Evaluates station inductive notch sensor with a 3000-step startup mask to ignore false hits[cite: 9].
 */
static bool checkStationSensor(bool recordStationCount = true) {
    static bool          lastState    = HIGH;
    static unsigned long lastDebounce = 0;

    bool current = digitalRead(PIN_STATION_SENS);

    if (current != lastState) {
        if ((millis() - lastDebounce) > 50) {
            lastDebounce = millis();

            if (current == LOW) {                       
                long absPos = abs(stepper.currentPosition());

                if (absPos < STATION_STARTUP_MASK_STEPS) {
                    lastState = current;
                    return false;
                }

                if (recordStationCount) {
                    xSemaphoreTake(g_sharedMutex, pdMS_TO_TICKS(5));
                    g_shared.stationCount++;
                    int cnt = g_shared.stationCount;
                    xSemaphoreGive(g_sharedMutex);
                    Serial.printf("[Sensor] Station Notch #%d detected at pos %ld\n",
                                  cnt, stepper.currentPosition());
                } else {
                    Serial.printf("[Sensor] Station notch reacquired at pos %ld\n",
                                  stepper.currentPosition());
                }
                lastState = current;
                return true;
            }
        }
    }
    lastState = current;
    return false;
}

static bool findFreshStationNotch() {
    const long startPosition = stepper.currentPosition();
    const long searchTarget = startPosition - STATION_STEPS_PER_REV;
    stepper.moveTo(searchTarget);

    preheat_control::FreshNotchValidator notchValidator;

    Serial.printf("[PRE-HEAT] Seeking a fresh station notch from carousel position %ld.\n",
                  startPosition);

    while (stepper.distanceToGo() != 0) {
        stepper.run();
        const uint32_t now = millis();
        const bool sensorActive = digitalRead(PIN_STATION_SENS) == LOW;
        const preheat_control::FreshNotchAction action =
            notchValidator.observe(sensorActive, now);

        if (action == preheat_control::FreshNotchAction::CLEAR_CONFIRMED) {
            Serial.println("[PRE-HEAT] Existing notch signal cleared; waiting for a new notch activation.");
        } else if (action == preheat_control::FreshNotchAction::STOP_AT_NOTCH) {
            const long notchEdgePosition = stepper.currentPosition();
            stepper.setCurrentPosition(notchEdgePosition);
            Serial.printf("[PRE-HEAT] Fresh notch edge detected at position %ld; stopped for stationary sensor validation.\n",
                          notchEdgePosition);

            while (true) {
                const preheat_control::FreshNotchAction validation =
                    notchValidator.observe(digitalRead(PIN_STATION_SENS) == LOW,
                                           millis());
                if (validation == preheat_control::FreshNotchAction::VALIDATED) {
                    stepper.setCurrentPosition(0);
                    Serial.printf("[PRE-HEAT] Fresh notch remained active while stationary at edge position %ld; P0 reference established.\n",
                                  notchEdgePosition);
                    return true;
                }
                if (validation == preheat_control::FreshNotchAction::REJECTED) {
                    Serial.println("[PRE-HEAT] Notch signal did not remain active for 50 ms while stationary; continuing bounded search.");
                    stepper.moveTo(searchTarget);
                    break;
                }
                if (stopRequested()) return false;
                vTaskDelay(pdMS_TO_TICKS(1));
            }
        }

        if (stopRequested()) {
            stepper.stop();
            while (stepper.isRunning()) stepper.run();
            return false;
        }
        taskYIELD();
    }

    setFault("Preheat restart: fresh station notch not found within one revolution");
    return false;
}

/**
 * @brief Evaluates spread mechanism inductive limit sensor with lockout timing[cite: 9].
 */
static bool checkSpreadSensor() {
    static bool          lastState       = HIGH;
    static unsigned long lastTriggerTime = 0;

    bool current = digitalRead(PIN_SPREAD_SENS);

    if (lastState == HIGH && current == LOW) { 
        unsigned long now = millis();
        long          pos = stepperSpread.currentPosition();

        bool pastStartupMask = abs(pos) > 3000; 
        bool timeOk          = (now - lastTriggerTime) > SPREAD_SENSOR_LOCKOUT_MS;

        if (pastStartupMask && timeOk) {
            lastTriggerTime = now;

            xSemaphoreTake(g_sharedMutex, pdMS_TO_TICKS(5));
            g_shared.spreadCount++;
            int cnt = g_shared.spreadCount;
            xSemaphoreGive(g_sharedMutex);

            Serial.printf("[Sensor] Spread Trigger #%d detected at pos %ld\n", cnt, pos);
            lastState = current;
            return true;
        }
    }
    lastState = current;
    return false;
}

static void publishPreheatPanTemperatures(const float (&panTemps)[4],
                                          const bool (&panTempKnown)[4],
                                          int activePan) {
    if (xSemaphoreTake(g_sharedMutex, pdMS_TO_TICKS(10)) != pdTRUE) {
        Serial.println("[PRE-HEAT] Could not publish pan temperatures to shared display data.");
        return;
    }
    for (int pan = 0; pan < preheat_control::PAN_COUNT; ++pan) {
        if (panTempKnown[pan]) g_shared.panArrayTempC[pan] = panTemps[pan];
    }
    g_shared.activePanIndex = activePan;
    g_shared.state = MachineState::PREHEATING;
    if (!g_shared.turnOffThirdBurnerReminder &&
        preheat_control::shouldRemindTurnOffThirdBurner(
            panTemps, panTempKnown)) {
        g_shared.turnOffThirdBurnerReminder = true;
        Serial.println("[PRE-HEAT Warning] At least three pans exceed 130C. TURN OFF THIRD BURNER.");
    }
    xSemaphoreGive(g_sharedMutex);
}

static bool signalPreheatingComplete() {
    Serial.println("[BUZZER] Preheat complete. Sounding three-beep ready alert before production.");
    for (uint8_t beep = 0; beep < 3; ++beep) {
        digitalWrite(PIN_BUZZER, LOW);
        if (!waitWithStopCheck(150)) {
            digitalWrite(PIN_BUZZER, HIGH);
            return false;
        }
        digitalWrite(PIN_BUZZER, HIGH);
        if (beep < 2 && !waitWithStopCheck(120)) return false;
    }
    return true;
}

static void completePreheating() {
    Serial.printf("[PRE-HEAT Complete] All four pans have valid Station 1 readings >= %.0fC; continuing to production.\n",
                  preheat_control::TARGET_TEMP_C);
}

static bool showPreheatingExit() {
    setState(MachineState::PREHEATING_EXIT);
    Serial.println("[PRE-HEAT] Displaying exit message before production.");
    if (xEventGroupGetBits(g_machineEventGroup) & EVT_MACHINE_FAULT) {
        Serial.println("[PRE-HEAT] Fault is pending; production will not begin.");
        return false;
    }
    if (!waitWithStopCheck(1000)) {
        Serial.println("[PRE-HEAT] Exit message interrupted by a control request.");
        return false;
    }
    if (xEventGroupGetBits(g_machineEventGroup) & EVT_MACHINE_FAULT) {
        Serial.println("[PRE-HEAT] Fault is pending; production will not begin.");
        return false;
    }
    return true;
}

static bool resumePreheatingSession() {
    PreheatSession &session = preheatSession;
    Serial.printf("[PRE-HEAT Resume] Resuming the order's preheat session; P%d was at Station 1 and maintenance stopped at %lu notch(es).\n",
                  session.currentPan,
                  static_cast<unsigned long>(session.maintenanceNotches));
    if (!findFreshStationNotch()) {
        Serial.println("[PRE-HEAT Resume] Could not validate a fresh station notch; pan identities are unchanged until it is found.");
        return false;
    }

    const uint32_t notches = session.maintenanceNotches + 1;
    const uint32_t routeSteps = notches - (session.routesAdvanced ? 1 : 0);
    const int previousPan = session.currentPan;
    session.currentPan = preheat_control::panAfterNotches(
        static_cast<uint8_t>(previousPan), notches);
    for (uint8_t pan = 0; pan < preheat_control::PAN_COUNT; ++pan) {
        session.panRouteStations[pan] =
            preheat_control::advanceRoute(session.panRouteStations[pan], routeSteps);
    }
    ++session.preheatIndex;
    session.routesAdvanced = false;
    session.maintenanceNotches = 0;

    setState(MachineState::PREHEATING);
    publishPreheatPanTemperatures(session.panTemps, session.panTempKnown,
                                  session.currentPan);
    Serial.printf("[PRE-HEAT Resume] Fresh notch validated: P%d + %lu notch(es) -> P%d is at Station 1; readings and index count %lu retained.\n",
                  previousPan, static_cast<unsigned long>(notches), session.currentPan,
                  static_cast<unsigned long>(session.preheatIndex));
    return true;
}

static bool startPreheatingSession() {
    preheatSession = PreheatSession();
    preheatSession.activeStartMs = millis();
    preheatSession.pauseBaseline = pausedAccumulatedMs;
    Serial.println("[PRE-HEAT] Finding a station notch before assigning P0. Position physical P0 at Station 1 before starting.");

    if (xSemaphoreTake(g_sharedMutex, pdMS_TO_TICKS(10)) != pdTRUE) {
        Serial.println("[PRE-HEAT] Could not reset pan temperature snapshot.");
        return false;
    }
    for (int pan = 0; pan < preheat_control::PAN_COUNT; ++pan) {
        g_shared.panArrayTempC[pan] = 0.0f;
    }
    g_shared.preheatStartMs     = preheatSession.activeStartMs;   // OLED preheat timer
    g_shared.preheatPauseBaseMs = preheatSession.pauseBaseline;
    g_shared.pausedTotalMs      = pausedAccumulatedMs;
    g_shared.pauseActive        = false;  // An override may have ended the last pause early
    g_shared.activePanIndex = -1;
    g_shared.turnOffThirdBurnerReminder = false;
    xSemaphoreGive(g_sharedMutex);

    Serial.println("[PRE-HEAT] All starts require a fresh, stationary-validated notch before assigning P0.");
    const bool stationNotchFound = findFreshStationNotch();

    if (!stationNotchFound) {
        Serial.println("[PRE-HEAT] Could not find a station notch; pan identities are unverified.");
        return false;
    }
    setState(MachineState::PREHEATING);
    if (xSemaphoreTake(g_sharedMutex, pdMS_TO_TICKS(10)) != pdTRUE) {
        Serial.println("[PRE-HEAT] Station notch found, but could not publish the P0 reference.");
        return false;
    }
    g_shared.activePanIndex = 0;
    xSemaphoreGive(g_sharedMutex);
    preheatSession.referenced = true;
    Serial.println("[PRE-HEAT] Station 1 notch detected. Pan reference established: P0 is at Station 1.");
    return true;
}

static bool handlePreheatingSequence(bool resume) {
    setState(MachineState::PREHEATING);
    if (resume && preheatSession.referenced) {
        if (!resumePreheatingSession()) return false;
    } else {
        if (resume) {
            Serial.println("[PRE-HEAT] Override occurred before P0 was validated; starting preheating from its beginning.");
        }
        if (!startPreheatingSession()) return false;
    }
    const bool adaptiveHolds = preheat_control::HOLD_MODE == preheat_control::HoldMode::ADAPTIVE;
    if (adaptiveHolds) {
        Serial.printf("[PRE-HEAT] Adaptive holds: 1s survey holds until every pan is measured, then 1s measure holds, extended (max 8s) only when that lets every cold pan reach %.0fC+%.0fC at its next reading this lap. Preheat ends when all four pans read %.0fC. Forced-air cooling runs above 140C within the hold only.\n",
                      preheat_control::TARGET_TEMP_C, preheat_control::TARGET_MARGIN_C,
                      preheat_control::TARGET_TEMP_C);
    } else {
        Serial.printf("[PRE-HEAT] Fixed holds by coldest pan: 8s while any pan is below 80C (or unmeasured), 5s while all are 80C+ and any is below 115C, 3s once all are 115C+. Preheat ends when all four pans read %.0fC. Forced-air cooling runs above 140C within the hold only.\n",
                      preheat_control::TARGET_TEMP_C);
    }

    pinMode(PIN_RELAY_CLEAN, OUTPUT);
    PreheatSession &session = preheatSession;
    float (&panTemps)[preheat_control::PAN_COUNT] = preheatSession.panTemps;
    bool (&panTempKnown)[preheat_control::PAN_COUNT] = preheatSession.panTempKnown;
    uint8_t (&panRouteStations)[preheat_control::PAN_COUNT] =
        preheatSession.panRouteStations;
    int &currentPan = preheatSession.currentPan;
    uint32_t &preheatIndex = preheatSession.preheatIndex;
    bool &coldPanRoutingActive = preheatSession.coldPanRoutingActive;
    while (!preheat_control::allPansAtTarget(panTemps, panTempKnown)) {
        setState(MachineState::PREHEATING);
        uint32_t dwellMs;
        const char *dwellStage;
        if (adaptiveHolds) {
            bool allMeasured = true;
            for (uint8_t pan = 0; pan < preheat_control::PAN_COUNT; ++pan) {
                if (!panTempKnown[pan]) allMeasured = false;
            }
            int decidingPan = -1;
            dwellMs = preheat_control::adaptiveHoldMs(
                panTemps, panTempKnown, session.readAtMs, session.rateCps,
                static_cast<uint8_t>(currentPan),
                activeElapsedSince(session.activeStartMs, session.pauseBaseline),
                session.lastMoveMs, &decidingPan);
            dwellStage = !allMeasured ? "survey"
                       : dwellMs > preheat_control::MEASURE_DWELL_MS ? "adaptive"
                                                                    : "measure";
            if (decidingPan >= 0) {
                Serial.printf("[PRE-HEAT Adaptive] Hold extended to %.1fs so P%d (%.1fC at %.2fC/s, %u stop(s) from Station 1) reaches %.0fC+%.0fC at its next reading.\n",
                              dwellMs / 1000.0f, decidingPan, panTemps[decidingPan],
                              session.rateCps[decidingPan],
                              preheat_control::stopsUntilStationOne(
                                  static_cast<uint8_t>(decidingPan),
                                  static_cast<uint8_t>(currentPan)),
                              preheat_control::TARGET_TEMP_C,
                              preheat_control::TARGET_MARGIN_C);
            }
        } else {
            const preheat_control::DwellStage stage =
                preheat_control::selectDwellStage(panTemps, panTempKnown);
            dwellMs = preheat_control::dwellMsFor(stage);
            dwellStage = preheat_control::dwellStageName(stage);
        }
        const float dwellSec = static_cast<float>(dwellMs) / 1000.0f;
        float coldestC = 0.0f;
        if (preheat_control::coldestReading(panTemps, panTempKnown, coldestC)) {
            Serial.printf("[PRE-HEAT] Index %lu: %.1fs %s dwell at Station 1 for pan P%d (coldest pan %.1fC).\n",
                          static_cast<unsigned long>(preheatIndex), dwellSec, dwellStage,
                          currentPan, coldestC);
        } else {
            Serial.printf("[PRE-HEAT] Index %lu: %.1fs %s dwell at Station 1 for pan P%d (not all pans measured yet).\n",
                          static_cast<unsigned long>(preheatIndex), dwellSec, dwellStage,
                          currentPan);
        }
        for (uint8_t pan = 0; pan < preheat_control::PAN_COUNT; ++pan) {
            if (panRouteStations[pan] == preheat_control::STATION_2) {
                Serial.printf("[PRE-HEAT Target] P%d routed to Station 2/Burner 1; %.1fs %s burner dwell is active.\n", pan, dwellSec, dwellStage);
            } else if (panRouteStations[pan] == preheat_control::STATION_3) {
                Serial.printf("[PRE-HEAT Target] P%d routed to Station 3/Burner 2; %.1fs %s burner dwell is active.\n", pan, dwellSec, dwellStage);
            } else if (panRouteStations[pan] == preheat_control::STATION_4) {
                Serial.printf("[PRE-HEAT Target] P%d has completed both burner dwells and is passing Station 4; %.1fs %s station dwell is active.\n", pan, dwellSec, dwellStage);
            }
        }

        bool airRelayActive = false;
        TempSnapshot startSnapshot;
        uint32_t lastSampleSeq = tempSensorGet(startSnapshot) ? startSnapshot.seq : 0;
        const uint32_t startDwell = millis();
        const uint32_t pauseTotalAtStart = pausedAccumulatedMs;
        bool settledReading = false;
        while (!preheat_control::holdComplete(activeElapsedSince(startDwell, pauseTotalAtStart),
                                              dwellMs, settledReading)) {
            TempSnapshot snap;
            if (tempSensorGet(snap) && snap.valid && snap.seq != lastSampleSeq) {
                lastSampleSeq = snap.seq;
            } else {
                snap.valid = false;
            }
            // Only a sample taken after the carousel has settled counts as the Station 1 reading.
            const uint32_t heldMs = activeElapsedSince(startDwell, pauseTotalAtStart);
            if (snap.valid && snap.ageMs <= heldMs &&
                heldMs - snap.ageMs >= preheat_control::SETTLE_MS) {
                settledReading = true;
                panTemps[currentPan] = snap.objC;
                panTempKnown[currentPan] = true;
                publishPreheatPanTemperatures(panTemps, panTempKnown, currentPan);
                if (panTemps[currentPan] < preheat_control::TARGET_TEMP_C) {
                    if (!coldPanRoutingActive) {
                        coldPanRoutingActive = true;
                        Serial.printf("[PRE-HEAT Target] Cold-pan burner routing enabled; any pan below %.0fC is tracked through both burner stations.\n",
                                      preheat_control::TARGET_TEMP_C);
                    }
                    panRouteStations[currentPan] = preheat_control::STATION_1;
                } else if (panRouteStations[currentPan] == preheat_control::STATION_1) {
                    panRouteStations[currentPan] = preheat_control::NO_STATION;
                    Serial.printf("[PRE-HEAT Target] P%d returned from both burner stations at %.1fC; its targeted burner route is complete.\n",
                                  currentPan, panTemps[currentPan]);
                }
            }

            // Preheat cooling runs only inside the dwell and never extends it.
            const bool shouldCool = settledReading &&
                                    panTemps[currentPan] > preheat_control::PREHEAT_COOL_TEMP_C;
            if (shouldCool && !airRelayActive) {
                digitalWrite(PIN_RELAY_CLEAN, HIGH);
                airRelayActive = true;
                Serial.printf("[PRE-HEAT Cooling] Pan P%d temp %.1fC exceeds %.1fC -> Forced Air Cooling ON\n",
                              currentPan, panTemps[currentPan],
                              preheat_control::PREHEAT_COOL_TEMP_C);
            } else if (!shouldCool && airRelayActive) {
                digitalWrite(PIN_RELAY_CLEAN, LOW);
                airRelayActive = false;
                Serial.printf("[PRE-HEAT Cooling] Pan P%d at or below %.1fC -> Forced Air Cooling OFF\n",
                              currentPan, preheat_control::PREHEAT_COOL_TEMP_C);
            }

            const uint32_t elapsed = activeElapsedSince(startDwell, pauseTotalAtStart);
            const uint32_t remaining = elapsed < dwellMs ? dwellMs - elapsed : 100;
            const uint32_t slice = remaining == 0 ? 1 : (remaining < 100 ? remaining : 100);
            if (!waitWithStopCheck(slice)) {
                digitalWrite(PIN_RELAY_CLEAN, LOW);
                Serial.printf("[PRE-HEAT] Dwell for pan P%d aborted by a control request.\n",
                              currentPan);
                return false;
            }
        }
        if (airRelayActive) {
            Serial.printf("[PRE-HEAT Cooling] Dwell ended with pan P%d still above %.1fC -> Forced Air Cooling OFF\n",
                          currentPan, preheat_control::PREHEAT_COOL_TEMP_C);
        }
        digitalWrite(PIN_RELAY_CLEAN, LOW);
        ++session.holdCount;
        Serial.printf("[PRE-HEAT Dwell] Station position held for %lu active ms.\n",
                      static_cast<unsigned long>(
                          activeElapsedSince(startDwell, pauseTotalAtStart)));

        if (settledReading) {
            // Learn this pan's heating rate from its previous visit, then record this visit.
            const uint32_t nowMs = activeElapsedSince(session.activeStartMs, session.pauseBaseline);
            if (session.visitKnown[currentPan]) {
                session.rateCps[currentPan] = preheat_control::learnedRate(
                    session.visitTemp[currentPan], session.readAtMs[currentPan],
                    panTemps[currentPan], nowMs);
            }
            session.visitTemp[currentPan] = panTemps[currentPan];
            session.readAtMs[currentPan] = nowMs;
            session.visitKnown[currentPan] = true;
        }

        if (panTempKnown[currentPan]) {
            Serial.printf("[PRE-HEAT Measure] Pan P%d after Station 1 dwell = %.1fC%s.\n",
                          currentPan,
                          panTemps[currentPan],
                          panTemps[currentPan] >= preheat_control::TARGET_TEMP_C
                              ? " (target reached)"
                              : " (below target)");
        } else {
            Serial.printf("[PRE-HEAT Measure] No valid sensor sample for P%d; keeping preheat active and retrying after rotation.\n",
                          currentPan);
        }

        if (preheat_control::allPansAtTarget(panTemps, panTempKnown)) break;

        if (coldPanRoutingActive && panTempKnown[currentPan] &&
            panTemps[currentPan] < preheat_control::TARGET_TEMP_C) {
            Serial.printf("[PRE-HEAT Target] P%d completed its %.1fs %s Station 1 dwell at %.1fC; next index sends it to Station 2/Burner 1, then Station 3/Burner 2, with the staged dwell at each.\n",
                          currentPan, dwellSec, dwellStage, panTemps[currentPan]);
        }

        for (uint8_t pan = 0; pan < preheat_control::PAN_COUNT; ++pan) {
            panRouteStations[pan] =
                preheat_control::nextRouteStation(panRouteStations[pan]);
        }
        preheatSession.routesAdvanced = true;
        const uint32_t moveStart = millis();
        const uint32_t pauseTotalAtMoveStart = pausedAccumulatedMs;
        if (!handleStationMoving(1)) {
            Serial.printf("[PRE-HEAT] Advance after pan P%d dwell failed.\n", currentPan);
            return false;
        }
        const uint32_t moveMs = activeElapsedSince(moveStart, pauseTotalAtMoveStart);
        if (moveMs >= 1000 && moveMs <= 20000) session.lastMoveMs = moveMs;
        preheatSession.routesAdvanced = false;
        ++preheatIndex;
        currentPan = (currentPan + 1) % preheat_control::PAN_COUNT;
    }

    digitalWrite(PIN_RELAY_CLEAN, LOW);
    Serial.printf("[PRE-HEAT Summary] mode=%s active=%.1fs holds=%lu P0=%.1fC@%.2f P1=%.1fC@%.2f P2=%.1fC@%.2f P3=%.1fC@%.2f (C/s)\n",
                  adaptiveHolds ? "adaptive" : "fixed",
                  activeElapsedSince(session.activeStartMs, session.pauseBaseline) / 1000.0f,
                  static_cast<unsigned long>(session.holdCount),
                  panTemps[0], session.rateCps[0], panTemps[1], session.rateCps[1],
                  panTemps[2], session.rateCps[2], panTemps[3], session.rateCps[3]);
    if (!signalPreheatingComplete()) {
        Serial.println("[PRE-HEAT] Ready alert interrupted by a control request.");
        return false;
    }
    completePreheating();
    return true;
}

/**
 * @brief IDLE STATE: Machine standby mode. Polls sensors and awaits order commands[cite: 9].
 */
static void handleIdle() {
    setState(MachineState::IDLE);
    xEventGroupClearBits(g_machineEventGroup, EVT_MACHINE_RUNNING | EVT_MACHINE_FAULT);

    Serial.println("[SM State 0: IDLE] Waiting for start or maintenance command...");

    UiCommand cmd;
    while (true) {
        checkLevelSensors();   

        updateTelemetry();   // Step positions for the OLED; temperature comes from TempSensorTask

        if (xQueueReceive(g_cmdQueue, &cmd, pdMS_TO_TICKS(50)) == pdTRUE) {
            if (cmd == UiCommand::START) {
                Serial.println("[SM State 0: IDLE] START command received -> Exiting IDLE state.");
                pausedAccumulatedMs = 0;
                xEventGroupClearBits(g_machineEventGroup,
                                     EVT_PAUSE_PENDING | EVT_MACHINE_PAUSED | EVT_RESUME_REQUEST);
                setState(MachineState::HOMING);
                return; 
            } 
            else if (cmd == UiCommand::CLEAN_START) {
                Serial.println("[SM State 0: IDLE] CLEAN_START command received.");
                auxiliaryModeHasPausedProduction = false;
                auxiliaryModeExitRequested = false;
                auxiliaryModeActive = true;
                runPlungerCleaningLoop();
                auxiliaryModeActive = false;
                if (auxiliaryModeExitRequested) {
                    xEventGroupClearBits(g_machineEventGroup,
                                         EVT_PAUSE_PENDING | EVT_MACHINE_PAUSED | EVT_RESUME_REQUEST);
                    auxiliaryModeExitRequested = false;
                }
                auxiliaryModeHasPausedProduction = false;
                setState(MachineState::IDLE);
            } 
            else if (cmd == UiCommand::MAINTENANCE_START) {
                Serial.println("[SM State 0: IDLE] MAINTENANCE_START command received.");
                auxiliaryModeHasPausedProduction = false;
                auxiliaryModeExitRequested = false;
                auxiliaryModeActive = true;
                runMaintenanceLoop();
                auxiliaryModeActive = false;
                if (auxiliaryModeExitRequested) {
                    xEventGroupClearBits(g_machineEventGroup,
                                         EVT_PAUSE_PENDING | EVT_MACHINE_PAUSED | EVT_RESUME_REQUEST);
                    auxiliaryModeExitRequested = false;
                }
                auxiliaryModeHasPausedProduction = false;
                setState(MachineState::IDLE);
            }
        }
    }
}

/**
 * @brief STEP 1: Rotates station carousel stepper until inductive notch sensor triggers hard stop[cite: 9].
 */
static bool handleStationMoving(uint8_t stopAtNotch, bool resetOrigin) {
    if (!auxiliaryModeActive) setState(MachineState::STATION_MOVING);
    Serial.println("[SM Step 1: STATION_MOVING] Rotating carousel stepper...");

    if (!auxiliaryModeHasPausedProduction) {
        xSemaphoreTake(g_sharedMutex, portMAX_DELAY);
        g_shared.stationCount = 0;
        xSemaphoreGive(g_sharedMutex);
    }

    if (resetOrigin) stepper.setCurrentPosition(0);
    stepper.moveTo(stepper.currentPosition() - STATION_STEPS_PER_REV);

    uint8_t detectedNotches = 0;
    while (stepper.distanceToGo() != 0) {
        stepper.run();   

        if (stopRequested()) {
            stepper.stop();
            while (stepper.isRunning()) {
                stepper.run();
                if (stopRequested()) return false;
            }
            return false;
        }

        if (checkStationSensor(!auxiliaryModeHasPausedProduction)) {
            ++detectedNotches;
            if (detectedNotches >= stopAtNotch) {
                stationNotchMs = millis();   // Production cycle window starts here
                pauseTotalAtStationNotch = pausedAccumulatedMs;
                stepper.setCurrentPosition(stepper.currentPosition());
                Serial.printf("[SM Step 1: STATION_MOVING] Stopped at notch %u/%u! Pos = %ld\n",
                              detectedNotches, stopAtNotch, stepper.currentPosition());
                return true;
            }
            Serial.printf("[SM Step 1: STATION_MOVING] Passing intermediate notch %u/%u.\n",
                          detectedNotches, stopAtNotch);
        }
    }

    setFault("Station: no sensor trigger in full revolution");
    return false;
}

/**
 * @brief STEP 2: Carousel Settled at Notch
 *        Shifts internal station queue (S1->S2->S3) and increments delivered counts when a hopper arrives at Removal Station.
 *        Transmits telemetry JSON update over UART to Pi!
 */
static bool handleStationStopped() {
    setState(MachineState::STATION_STOPPED);
    Serial.println("[SM Step 2: STATION_STOPPED] Settling carousel at notch...");

    while (stepper.isRunning()) {
        stepper.run();
        if (stopRequested()) return false;
        taskYIELD();
    }

    xSemaphoreTake(g_sharedMutex, pdMS_TO_TICKS(10));
    
    int arrivingAtStation4 = g_shared.stationQueue[2]; 
    g_shared.stationQueue[2] = g_shared.stationQueue[1]; 
    g_shared.stationQueue[1] = g_shared.stationQueue[0]; 
    g_shared.stationQueue[0] = 0;                         

    Serial.printf("[CAROUSEL QUEUE SHIFT] S1:%d | S2:%d | S3:%d | Exiting S3 to S4:%d\n",
                  g_shared.stationQueue[0], g_shared.stationQueue[1], 
                  g_shared.stationQueue[2], arrivingAtStation4);

    // Hoppers are counted at the pour; arrival at removal is logged only.
    if (arrivingAtStation4 == 1) {
        g_shared.deliveredHoppers++;
        Serial.printf("[STATION 4 REMOVAL] 🟢 Cooked Hopper Arrived at Removal Station! Removed: %d | Counted: %d / %d\n",
                      g_shared.deliveredHoppers, g_shared.completedHoppers,
                      g_shared.targetHoppers);
    }
    xSemaphoreGive(g_sharedMutex);

    sendTelemetryToPi();
    return true;
}

/**
 * @brief Waits for active time while servicing pause, emergency-stop, and mode commands.
 * @return false if the cycle must abort.
 */
static bool waitWithStopCheck(uint32_t ms) {
    uint32_t remaining = ms;
    while (remaining > 0) {
        if (stopRequested()) return false;
        uint32_t slice = remaining < 25 ? remaining : 25;
        uint32_t sliceStart = millis();
        vTaskDelay(pdMS_TO_TICKS(slice));
        uint32_t elapsed = millis() - sliceStart;
        remaining = pause_control::remainingAfterElapsed(remaining, elapsed);
    }
    return true;
}

/**
 * @brief Current valid-sample counter, used to wait for a reading taken after "now".
 */
static uint32_t currentTempSeq() {
    TempSnapshot snap;
    for (int i = 0; i < 5; i++) {
        if (tempSensorGet(snap)) return snap.seq;
    }
    return g_shared.tempSampleSeq;   // Aligned 32-bit read is atomic; mutex was contended
}

enum class FreshTemp : uint8_t { OK, TIMEOUT, ABORT };

/**
 * @brief Waits up to timeoutMs of active time for a VALID sample newer than seqAfter.
 *        On TIMEOUT, snap holds the latest (invalid or stale) view for logging.
 */
static FreshTemp waitFreshTemp(uint32_t seqAfter, uint32_t timeoutMs, TempSnapshot& snap) {
    uint32_t remaining = timeoutMs;
    while (true) {
        if (tempSensorGet(snap) && snap.valid && snap.seq != seqAfter) return FreshTemp::OK;
        if (remaining == 0) return FreshTemp::TIMEOUT;
        if (stopRequested()) return FreshTemp::ABORT;
        uint32_t slice = remaining < TEMP_POLL_MS ? remaining : TEMP_POLL_MS;
        uint32_t sliceStart = millis();
        vTaskDelay(pdMS_TO_TICKS(slice));
        uint32_t elapsed = millis() - sliceStart;
        remaining = pause_control::remainingAfterElapsed(remaining, elapsed);
    }
}

/**
 * @brief Human-readable reason for an unusable sensor snapshot.
 */
static const char* tempFailReason(const TempSnapshot& snap) {
    return (snap.lastErr == TempErr::OK) ? "STALE" : tempErrName(snap.lastErr);
}

/**
 * @brief STEP 4: Measures pan surface temperature and evaluates the MIN_PAN_TEMP_C - MAX_PAN_TEMP_C window
 *        Up to TEMP_CHECK_ATTEMPTS attempts (1 s apart) are made when the reading is invalid
 *        or below MIN_PAN_TEMP_C; the pour is skipped only if every attempt fails.
 *        If pan exceeds MAX_PAN_TEMP_C, turns ON cleaning relay (PIN_RELAY_CLEAN) for forced cooling
 *        until it drops to <= MAX_PAN_TEMP_C or the cooldown budget runs out (pour anyway), or until
 *        the sensor is lost (relay OFF, pour skipped). The budget is the cycle window minus the time
 *        already used and cooldown_budget::POUR_RESERVE_MS, so cooldown never stretches the cycle.
 */
static bool handleTempCheck(bool &skipPouring, uint32_t windowStartMs,
                            uint32_t pauseTotalAtWindowStart, uint32_t windowMs) {
    setState(MachineState::TEMP_CHECK);
    skipPouring = false;
    updateTelemetry();

    // IF TEMP CHECK IS DISABLED: No waiting, no retries - proceed directly
    if (!localEnableTempCheck) {
        TempSnapshot snap;
        if (tempSensorGet(snap) && snap.valid) {
            Serial.printf("[SM Step 4: TEMP_CHECK] Temperature Check DISABLED (Live Temp: %.1f C) -> Proceeding directly to pour pass!\n", snap.objC);
        } else {
            Serial.println("[SM Step 4: TEMP_CHECK] Temperature Check DISABLED (Live Temp: ERR) -> Proceeding directly to pour pass!");
        }
        if (stopRequested()) return false;
        return true;
    }

    Serial.printf("[SM Step 4: TEMP_CHECK] Temperature Check ENABLED (Min: %.0f C | Max: %.0f C)\n",
                  MIN_PAN_TEMP_C, MAX_PAN_TEMP_C);

    // ── ATTEMPTS: first reading + retries while invalid or too cold ─────────────
    TempSnapshot snap;
    bool usable        = false;
    bool lastWasSensor = true;   // Reason of the last failed attempt: sensor vs. cold pan

    for (int attempt = 1; attempt <= TEMP_CHECK_ATTEMPTS; attempt++) {
        uint32_t  attemptStart = millis();
        FreshTemp result       = waitFreshTemp(currentTempSeq(), TEMP_FRESH_WAIT_MS, snap);

        if (result == FreshTemp::ABORT) return false;

        if (result == FreshTemp::OK && snap.objC >= MIN_PAN_TEMP_C) {
            Serial.printf("[SM Step 4: TEMP_CHECK] Attempt %d/%d: Live Temp = %.1f C\n",
                          attempt, TEMP_CHECK_ATTEMPTS, snap.objC);
            usable = true;
            break;
        }

        lastWasSensor = (result != FreshTemp::OK);
        const char* next = (attempt < TEMP_CHECK_ATTEMPTS) ? " -> retrying in 1 s" : "";
        if (lastWasSensor) {
            Serial.printf("[SM Step 4: TEMP_CHECK] Attempt %d/%d not usable (SENSOR, %s)%s\n",
                          attempt, TEMP_CHECK_ATTEMPTS, tempFailReason(snap), next);
        } else {
            Serial.printf("[SM Step 4: TEMP_CHECK] Attempt %d/%d not usable (COLD, %.1f C < %.0f C)%s\n",
                          attempt, TEMP_CHECK_ATTEMPTS, snap.objC, MIN_PAN_TEMP_C, next);
        }

        if (attempt < TEMP_CHECK_ATTEMPTS) {
            uint32_t elapsed = millis() - attemptStart;
            if (elapsed < TEMP_CHECK_RETRY_MS && !waitWithStopCheck(TEMP_CHECK_RETRY_MS - elapsed)) {
                return false;
            }
        }
    }

    if (!usable) {
        if (lastWasSensor) {
            Serial.printf("[SM Step 4: TEMP_CHECK] Temp sensor unavailable (%s) -> skipping pour\n",
                          tempFailReason(snap));
        } else {
            Serial.printf("[SM Step 4: TEMP_CHECK] Pan below minimum (%.1f C < %.0f C) -> skipping pour\n",
                          snap.objC, MIN_PAN_TEMP_C);
        }
        skipPouring = true;
        return true;
    }

    float panTemp = snap.objC;

    // ── CASE 1: PAN IS TOO HOT (> MAX_PAN_TEMP_C) ──────────────────────────────
    if (panTemp > MAX_PAN_TEMP_C) {
        // Cooldown may only use the window time left after reserving the relay sequence + pour
        const uint32_t budgetMs = cooldown_budget::budgetMs(
            windowMs, activeElapsedSince(windowStartMs, pauseTotalAtWindowStart));
        if (budgetMs == 0) {
            Serial.printf("[SM Step 4: TEMP_CHECK] Cooldown BUDGET_ZERO: pan %.1f C > %.0f C but no window time is left -> pouring now\n",
                          panTemp, MAX_PAN_TEMP_C);
            return true;
        }

        Serial.printf("[SM Step 4: TEMP_CHECK] Pan temp (%.1f C) > %.0f C -> Starting forced air cooling (budget %lu ms)...\n",
                      panTemp, MAX_PAN_TEMP_C, static_cast<unsigned long>(budgetMs));

        // Explicitly configure pin direction and drive Relay HIGH (ON)
        pinMode(PIN_RELAY_CLEAN, OUTPUT);
        digitalWrite(PIN_RELAY_CLEAN, HIGH);

        const uint32_t cooldownStart = millis();
        const uint32_t pauseTotalAtCooldownStart = pausedAccumulatedMs;
        uint8_t loopCount = 0;
        while (panTemp > MAX_PAN_TEMP_C &&
               !cooldown_budget::expired(activeElapsedSince(cooldownStart, pauseTotalAtCooldownStart),
                                         budgetMs)) {
            // Re-assert HIGH to prevent pin state floating
            digitalWrite(PIN_RELAY_CLEAN, HIGH);

            if (!waitWithStopCheck(COOLDOWN_POLL_MS)) {
                digitalWrite(PIN_RELAY_CLEAN, LOW);
                Serial.println("[SM Step 4: TEMP_CHECK] Cycle aborted during cooldown wait!");
                return false;
            }

            TempSnapshot live;
            if (!tempSensorGet(live)) continue;   // Mutex busy: re-check next poll

            if (!live.valid) {
                digitalWrite(PIN_RELAY_CLEAN, LOW);
                Serial.printf("[SM Step 4: TEMP_CHECK] Temp sensor lost during cooldown (%s) -> Air Relay OFF, skipping pour\n",
                              tempFailReason(live));
                skipPouring = true;
                return true;
            }

            panTemp = live.objC;
            if (++loopCount % 2 == 0) {   // Log every 500 ms
                Serial.printf("[SM Step 4: TEMP_CHECK] Air Relay ACTIVE (GPIO %d = HIGH) | Live Temp = %.1f C (Target <= %.0f C)\n",
                              PIN_RELAY_CLEAN, panTemp, MAX_PAN_TEMP_C);
            }
        }

        // Turn OFF air relay once pan reaches <= MAX_PAN_TEMP_C or the budget runs out
        digitalWrite(PIN_RELAY_CLEAN, LOW);
        const unsigned long cooledMs = activeElapsedSince(cooldownStart, pauseTotalAtCooldownStart);
        if (panTemp <= MAX_PAN_TEMP_C) {
            Serial.printf("[SM Step 4: TEMP_CHECK] 🟢 Cooldown TARGET: temp reached %.1f C <= %.0f C after %lu ms -> Air Relay turned OFF.\n",
                          panTemp, MAX_PAN_TEMP_C, cooledMs);
        } else {
            Serial.printf("[SM Step 4: TEMP_CHECK] Cooldown BUDGET: %lu ms used, pan still %.1f C > %.0f C -> Air Relay OFF, pouring to hold cycle time.\n",
                          cooledMs, panTemp, MAX_PAN_TEMP_C);
            return true;
        }
    }

    // ── CASE 2: PAN IS TOO COLD (< MIN_PAN_TEMP_C) after cooldown overshoot ───
    if (panTemp < MIN_PAN_TEMP_C) {
        Serial.printf("[SM Step 4: TEMP_CHECK] Pan temp (%.1f C) < Min limit (%.0f C) -> Skipping batter pour!\n", panTemp, MIN_PAN_TEMP_C);
        skipPouring = true;
        return true;
    }

    skipPouring = false;
    return true;
}

/**
 * @brief Checks batter level sensors prior to firing relays. Triggers fault if empty.
 */
static bool handleLevelCheck() {
    int result = checkLevelSensors();
    if (result == 2) {
        setFault("No batter: SEN1+SEN2 empty");
        return false;
    }
    return true;
}

/**
 * @brief STEP 5A: Fires pneumatic cleaning air pulse, batter feed relay, and pressure release relay in sequence[cite: 9].
 */
static bool runRelayPhase(int pin, uint32_t durationMs) {
    digitalWrite(pin, HIGH);
    bool completed = waitWithStopCheck(durationMs);
    digitalWrite(pin, LOW);
    return completed;
}

static bool handleRelaySequence() {
    setState(MachineState::RELAY_SEQUENCE);
    Serial.println("[SM Step 5A: RELAY_SEQUENCE] Firing cleaning air, batter feed, and release relays...");

    if (!runRelayPhase(PIN_RELAY_CLEAN, 3000) ||
        !waitWithStopCheck(2000) ||
        !runRelayPhase(PIN_RELAY_FEED, static_cast<uint32_t>(localOilFeedDuration)) ||
        !runRelayPhase(PIN_RELAY_RELEASE, 1000)) {
        digitalWrite(PIN_RELAY_CLEAN, LOW);
        digitalWrite(PIN_RELAY_FEED, LOW);
        digitalWrite(PIN_RELAY_RELEASE, LOW);
        return false;
    }
    Serial.println("[SM Step 5A: RELAY_SEQUENCE] Relays sequence finished.");
    return true;
}

/**
 * @brief STEP 5B: Executes 1 Clockwise (CW) pour pass and 1 Counter-Clockwise (CCW) return pass.
 *        Detects spread sensor exactly ONCE per sweep direction.
 */
static bool handleSpreadMoving() {
    setState(MachineState::SPREAD_MOVING);
    spreadReference.invalidate();

    // Pre-pour reference: must be valid and recent (sampled by TempSensorTask)
    TempSnapshot beforeSnap;
    bool  beforeOk = tempSensorGet(beforeSnap) && beforeSnap.valid &&
                     beforeSnap.ageMs <= POUR_BEFORE_MAX_AGE_MS;
    float tempBeforePour = beforeSnap.objC;

    if (beforeOk) {
        Serial.printf("[SM Step 5B: SPREAD_MOVING] Starting 1 CW + 1 CCW sweep. Temp before pour = %.1f C\n", tempBeforePour);
    } else {
        Serial.println("[SM Step 5B: SPREAD_MOVING] Starting 1 CW + 1 CCW sweep. Temp before pour = ERR (sensor unavailable)");
    }
    // Both passes use the settings in effect when this pour starts.
    const int cwPlungerPwm = localPlungerPWM;
    const int ccwPlungerPwm = plunger_control::ccwPwm(cwPlungerPwm, localCcwPwmDrop);
    writePlungerPwm(static_cast<uint32_t>(cwPlungerPwm));

    xSemaphoreTake(g_sharedMutex, portMAX_DELAY);
    g_shared.spreadCount = 0;
    xSemaphoreGive(g_sharedMutex);

    // CYCLE 1: Clockwise (CW) - Single sensor hit detection
    Serial.println("[Spread Cycle 1] Running Clockwise (CW) pour pass...");
    stepperSpread.setCurrentPosition(0);
    stepperSpread.moveTo(SPREAD_STEPS_PER_REV);

    while (stepperSpread.distanceToGo() != 0) {
        stepperSpread.run();

        if (stopRequested()) {
            stepperSpread.setCurrentPosition(stepperSpread.currentPosition());
            writePlungerPwm(0);
            return false;
        }

        if (checkSpreadSensor()) {
            long pos = stepperSpread.currentPosition();
            long target = pos + SPREAD_CW_STOP_STEPS;
            stepperSpread.moveTo(target);
            while (stepperSpread.distanceToGo() != 0) {
                stepperSpread.run();
                if (stopRequested()) {
                    writePlungerPwm(0);
                    return false;
                }
            }
            Serial.printf("[Spread Cycle 1] CW Sensor Detected at step %ld -> Sweep 1 complete!\n", pos);
            break;
        }
    }

    writePlungerPwm(0);
    if (!waitWithStopCheck(100)) return false;

    xSemaphoreTake(g_sharedMutex, portMAX_DELAY);
    g_shared.spreadCount = 0;
    xSemaphoreGive(g_sharedMutex); 

    // CYCLE 2: Counter-Clockwise (CCW) - Single sensor hit detection
    Serial.println("[Spread Cycle 2] Running Counter-Clockwise (CCW) return pass...");
    stepperSpread.setCurrentPosition(0);
    stepperSpread.moveTo(-SPREAD_STEPS_PER_REV);
    Serial.printf("[Spread Cycle 2] CCW plunger PWM = %d (CW %d - drop %d)\n",
                  ccwPlungerPwm, cwPlungerPwm, localCcwPwmDrop);
    writePlungerPwm(static_cast<uint32_t>(ccwPlungerPwm));

    while (stepperSpread.distanceToGo() != 0) {
        stepperSpread.run();

        if (stopRequested()) {
            stepperSpread.setCurrentPosition(stepperSpread.currentPosition());
            writePlungerPwm(0);
            return false;
        }

        if (checkSpreadSensor()) {
            long pos = stepperSpread.currentPosition();
            long target = pos - SPREAD_CCW_STOP_STEPS;
            stepperSpread.moveTo(target);
            while (stepperSpread.distanceToGo() != 0) {
                stepperSpread.run();
                if (stopRequested()) {
                    spreadReference.invalidate();
                    writePlungerPwm(0);
                    return false;
                }
            }
            spreadReference.establish();
            Serial.printf("[Spread Cycle 2] CCW Sensor Detected at step %ld -> Sweep 2 complete!\n", pos);
            break;
        }
    }

    writePlungerPwm(0);

    // Post-pour reading: a NEW valid sample taken after the plunger stopped.
    // Only waited for when the temperature check is enabled (it must not delay the cycle otherwise).
    bool  verified      = false;
    float tempAfterPour = 0.0f;
    float tempDrop      = 0.0f;

    if (localEnableTempCheck && beforeOk) {
        TempSnapshot afterSnap;
        FreshTemp after = waitFreshTemp(currentTempSeq(), TEMP_FRESH_WAIT_MS, afterSnap);
        if (after == FreshTemp::ABORT) return false;
        if (after == FreshTemp::OK) {
            tempAfterPour = afterSnap.objC;
            tempDrop      = tempBeforePour - tempAfterPour;
            verified      = true;
        }
    }

    // Temp check OFF, or sensor unavailable before/after: pour is accepted (unverified).
    // Otherwise require >= POUR_MIN_DROP_C drop.
    bool validBatterPoured = verified ? (tempDrop >= POUR_MIN_DROP_C) : true;

    xSemaphoreTake(g_sharedMutex, pdMS_TO_TICKS(10));
    if (validBatterPoured) {
        // A hopper counts toward the order as soon as its pour is accepted.
        g_shared.completedHoppers = order_progress::countAfterAcceptedPour(
            g_shared.completedHoppers, g_shared.targetHoppers);
        Serial.printf("[POUR COUNT] %d / %d\n",
                      g_shared.completedHoppers, g_shared.targetHoppers);
    }
    if (validBatterPoured && !verified) {
        g_shared.stationQueue[0] = 1;
        if (localEnableTempCheck) {
            Serial.println("[POUR RESULT] ⚠️ Pour UNVERIFIED (temp sensor unavailable) -> accepted | Queue [1, 0, 0]");
        } else {
            Serial.println("[POUR RESULT] 🟢 Temperature Check DISABLED -> pour accepted | Queue [1, 0, 0]");
        }
    } else if (validBatterPoured) {
        g_shared.stationQueue[0] = 1; 
        Serial.printf("[POUR RESULT] 🟢 Valid Batter Poured at Station 1! Temp Drop = %.1f C (%.1f -> %.1f C) | Queue [1, 0, 0]\n",
                      tempDrop, tempBeforePour, tempAfterPour);
    } else {
        g_shared.stationQueue[0] = 0; 
        Serial.printf("[POUR RESULT] ⚠️ Temperature drop not met (%.1f C < %.1f C) | Queue [0, 0, 0]\n",
                      tempDrop, POUR_MIN_DROP_C);
    }
    xSemaphoreGive(g_sharedMutex);

    // Dispatch live telemetry right after pour evaluation
    sendTelemetryToPi();

    return true;
}

/**
 * @brief Resets spread stepper position and counter after sweep completes.
 */
static void handleSpreadStopped() {
    setState(MachineState::SPREAD_STOPPED);
    stepperSpread.setCurrentPosition(0);

    xSemaphoreTake(g_sharedMutex, pdMS_TO_TICKS(10));
    g_shared.spreadCount = 0;
    g_shared.spreadPos   = 0;
    xSemaphoreGive(g_sharedMutex);
}

/**
 * @brief Holds task execution in FAULT state until operator clears error.
 */
static void waitForFaultClear() {
    Serial.println("[Fault Handler] Holding in fault state... Awaiting operator reset.");
    UiCommand cmd;
    while (xQueueReceive(g_cmdQueue, &cmd, pdMS_TO_TICKS(300)) != pdTRUE) {
        checkLevelSensors();
        vTaskDelay(pdMS_TO_TICKS(100));
    }
    xEventGroupClearBits(g_machineEventGroup, EVT_MACHINE_FAULT);
    xSemaphoreTake(g_sharedMutex, pdMS_TO_TICKS(10));
    g_shared.faultMsg[0] = '\0';
    xSemaphoreGive(g_sharedMutex);
    Serial.println("[Fault Handler] Fault cleared!");
}

/**
 * @brief Dedicated override loop: Drives plunger DC motor continuously for cleaning until STOP command is received.
 */
static void runPlungerCleaningLoop() {
    Serial.println("[Clean Mode] Running plunger motor cleaning loop...");
    setState(MachineState::CLEANING);
    stepper.setCurrentPosition(stepper.currentPosition());
    stepperSpread.setCurrentPosition(stepperSpread.currentPosition());
    digitalWrite(PIN_RELAY_CLEAN, LOW);
    digitalWrite(PIN_RELAY_FEED, LOW);
    digitalWrite(PIN_RELAY_RELEASE, LOW);

    refreshParams();
    writePlungerPwm(static_cast<uint32_t>(localPlungerPWM));

    UiCommand cmd;
    while (true) {
        if (!waitWithStopCheck(50)) {
            if (auxiliaryModeExitRequested) break;
            UiCommand pending;
            if (xQueueReceive(g_cmdQueue, &pending, 0) == pdTRUE) {
                if (pending == UiCommand::STOP || pending == UiCommand::EMERGENCY_STOP) {
                    if (auxiliaryModeHasPausedProduction && pending == UiCommand::STOP) {
                        auxiliaryModeExitRequested = true;
                    } else if (pending == UiCommand::EMERGENCY_STOP) {
                        handleStopping();
                    }
                    Serial.println("[Clean Mode] Exiting cleaning mode after stop request.");
                    break;
                }
            }
            continue;
        }
        refreshParams();
        writePlungerPwm(static_cast<uint32_t>(localPlungerPWM));

        if (xQueueReceive(g_cmdQueue, &cmd, 0) == pdTRUE) {
            if (cmd == UiCommand::STOP || cmd == UiCommand::EMERGENCY_STOP) {
                if (auxiliaryModeHasPausedProduction && cmd == UiCommand::STOP) {
                    auxiliaryModeExitRequested = true;
                } else if (cmd == UiCommand::EMERGENCY_STOP) {
                    handleStopping();
                }
                Serial.println("[Clean Mode] Exiting cleaning mode.");
                break;
            }
        }
    }
    writePlungerPwm(0);
    if (!auxiliaryModeHasPausedProduction) setState(MachineState::IDLE);
}

/**
 * @brief Dedicated override loop: Continuously rotates carousel stepper for hardware maintenance testing.
 */
static void runMaintenanceLoop() {
    writePlungerPwm(0);
    digitalWrite(PIN_RELAY_CLEAN, LOW);
    digitalWrite(PIN_RELAY_FEED, LOW);
    digitalWrite(PIN_RELAY_RELEASE, LOW);

    refreshParams();

    UiCommand cmd;
    bool keepCycling = true;
    const bool preserveProduction = auxiliaryModeHasPausedProduction;

    if (preserveProduction) {
        maintenance_control::MaintenanceSetupGate setupGate;
        if (!ensureLidOpen()) {
            Serial.println("[Maintenance Setup] Lid could not be verified open; carousel motion is inhibited.");
        } else {
            setupGate.verifyLidOpen();
            if (!referenceSpreadNozzle()) {
                Serial.println("[Maintenance Setup] Nozzle is not at its initial position; carousel motion is inhibited.");
            } else {
                setupGate.verifySpreadReference();
            }
        }
        if (!setupGate.mayRotateCarousel()) {
            maintenanceSafetyPending = true;
            auxiliaryModeExitRequested = true;
            writePlungerPwm(0);
            digitalWrite(PIN_RELAY_CLEAN, LOW);
            digitalWrite(PIN_RELAY_FEED, LOW);
            digitalWrite(PIN_RELAY_RELEASE, LOW);
            Serial.println("[Maintenance Setup] Setup incomplete; production remains paused and maintenance carousel cycle was not started.");
            return;
        }
        maintenanceSafetyPending = false;
    }

    Serial.println("[Maintenance Mode] Starting carousel test cycle...");
    setState(MachineState::MAINTENANCE);
    while (keepCycling) {
        if (!preserveProduction && !moveLidTo(LID_OPEN)) break;

        if (!handleStationMoving(1, !preserveProduction)) break;

        if (preserveProduction && productionIsPreheating && preheatSession.referenced) {
            ++preheatSession.maintenanceNotches;
            Serial.printf("[Maintenance Mode] Preheat suspended; carousel stopped at notch %lu since the pause.\n",
                          static_cast<unsigned long>(preheatSession.maintenanceNotches));
        }

        if (preserveProduction) {
            while (stepper.isRunning()) {
                stepper.run();
                if (stopRequested()) {
                    stepper.stop();
                    while (stepper.isRunning()) stepper.run();
                    break;
                }
                taskYIELD();
            }
            if (auxiliaryModeExitRequested) break;
        } else if (!handleStationStopped() || !moveLidTo(LID_CLOSED)) {
            break;
        }

        if (stopRequested()) {
            if (xQueueReceive(g_cmdQueue, &cmd, 0) == pdTRUE) {
                if (cmd == UiCommand::STOP || cmd == UiCommand::EMERGENCY_STOP) break;
            }
        }

        if (!waitWithStopCheck(2000)) {
            keepCycling = false;
            break;
        }

        if (xQueueReceive(g_cmdQueue, &cmd, 0) == pdTRUE) {
            if (cmd == UiCommand::STOP || cmd == UiCommand::EMERGENCY_STOP) {
                keepCycling = false;
                break;
            }
        }
    }

    if (auxiliaryModeExitRequested) {
        digitalWrite(PIN_RELAY_CLEAN, LOW);
        digitalWrite(PIN_RELAY_FEED, LOW);
        digitalWrite(PIN_RELAY_RELEASE, LOW);
        writePlungerPwm(0);
        if (preserveProduction) {
            Serial.printf("[Maintenance Mode] Exited to PAUSED at carousel position %ld; no reverse move will be issued.\n",
                          stepper.currentPosition());
        } else {
            setState(MachineState::IDLE);
            Serial.println("[Maintenance Mode] Exited to IDLE.");
        }
        return;
    }

    handleStopping();
    if (!preserveProduction) (void)moveLidTo(LID_OPEN);
    Serial.println("[Maintenance Mode] Exited.");
}

/**
 * @brief Safely shuts down all steppers, DC motor PWM, and relays.
 */
static void handleStopping() {
    setState(MachineState::STOPPING);
    Serial.println("[SM] Emergency stopping all actuators and relays...");

    digitalWrite(PIN_RELAY_CLEAN,   LOW);
    digitalWrite(PIN_RELAY_FEED,    LOW);
    digitalWrite(PIN_RELAY_RELEASE, LOW);
    writePlungerPwm(0);
    xEventGroupClearBits(g_machineEventGroup,
                         EVT_PAUSE_PENDING | EVT_MACHINE_PAUSED | EVT_RESUME_REQUEST);

    stepper.stop();
    stepperSpread.stop();
    stepperLid.stop();

    while (stepper.isRunning() || stepperSpread.isRunning() || stepperLid.isRunning()) {
        stepper.run();
        stepperSpread.run();
        stepperLid.run();
        taskYIELD();
    }

    xEventGroupClearBits(g_machineEventGroup, EVT_MACHINE_RUNNING);
    Serial.println("[SM] Machine safely stopped.");
}

/**
 * @brief Configures GPIO pin modes, steppers, PWM channels, and I2C sensors at task launch.
 * @return True on success, False on fatal hardware initialization error.
 */
static bool initHardware() {
    Serial.println("[HW Init] Configuring GPIO pins, steppers, and sensors...");
    pinMode(PIN_RELAY_CLEAN,   OUTPUT);
    pinMode(PIN_RELAY_FEED,    OUTPUT);
    pinMode(PIN_RELAY_RELEASE, OUTPUT);

    digitalWrite(PIN_RELAY_CLEAN,   LOW);
    digitalWrite(PIN_RELAY_FEED,    LOW);
    digitalWrite(PIN_RELAY_RELEASE, LOW);

    stepper.setMaxSpeed(STATION_MAX_SPEED);
    stepper.setAcceleration(STATION_ACCEL);
    stepper.setCurrentPosition(0);

    stepperSpread.setMaxSpeed(static_cast<float>(localNozzleAccel));
    stepperSpread.setAcceleration(SPREAD_ACCEL);
    stepperSpread.setCurrentPosition(0);

    pinMode(PIN_LID_STEPPER_ENA, OUTPUT);
    digitalWrite(PIN_LID_STEPPER_ENA, LOW);
    pinMode(PIN_LID_SENS_UP, INPUT); 

    stepperLid.setPinsInverted(true, false, false);
    stepperLid.setMaxSpeed(3000.0f);
    stepperLid.setAcceleration(1500.0f);
    
    pinMode(PIN_LEVEL_SEN1, INPUT_PULLUP); 
    pinMode(PIN_LEVEL_SEN2, INPUT_PULLUP); 

    checkLevelSensors();

    // MLX90614 is owned by TempSensorTask (Wire1); its health is logged as [TEMP] lines.

    return true;
}

static bool restartHopperMakingIfRequested() {
    if (!productionRestartRequested) return false;

    productionRestartRequested = false;
    writePlungerPwm(0);
    digitalWrite(PIN_RELAY_CLEAN, LOW);
    digitalWrite(PIN_RELAY_FEED, LOW);
    digitalWrite(PIN_RELAY_RELEASE, LOW);

    if (xSemaphoreTake(g_sharedMutex, pdMS_TO_TICKS(10)) != pdTRUE) {
        Serial.println("[Restart] Could not reset station queue before restarting hopper-making.");
        return false;
    }
    // The carousel position is unknown after an override, so in-flight hoppers
    // stop being tracked and no longer count; replacements will be poured.
    const int countBefore = g_shared.completedHoppers;
    const int inFlight = order_progress::inFlightCount(g_shared.stationQueue);
    g_shared.completedHoppers =
        order_progress::countAfterQueueClear(g_shared.completedHoppers, g_shared.stationQueue);
    const int countAfter = g_shared.completedHoppers;
    const int target = g_shared.targetHoppers;
    g_shared.stationQueue[0] = 0;
    g_shared.stationQueue[1] = 0;
    g_shared.stationQueue[2] = 0;
    g_shared.cookTimerMs = 0;
    xSemaphoreGive(g_sharedMutex);

    if (countAfter != countBefore) {
        Serial.printf("[Restart] %d in-flight hopper(s) un-counted; progress %d -> %d / %d. Remove them by hand.\n",
                      inFlight, countBefore, countAfter, target);
    }
    Serial.println("[Restart] Hopper-making restarts at station moving. In-flight station queue cleared; order identity and target remain unchanged.");
    if (!moveLidTo(LID_OPEN)) {
        handleStopping();
        return false;
    }
    setState(MachineState::STATION_MOVING);
    return true;
}

/**
 * @brief Ends the order once its target is poured and every counted hopper has
 *        reached removal: sends Completed, beeps once, stops, and clears the order.
 * @return true if the order was finished.
 */
static bool finishOrderIfComplete(const char *label) {
    int completedId = 0;
    int totalTarget = 0;
    float panTempC = 0.0f;

    xSemaphoreTake(g_sharedMutex, pdMS_TO_TICKS(10));
    const bool complete = order_progress::isOrderComplete(g_shared.completedHoppers,
                                                          g_shared.targetHoppers,
                                                          g_shared.stationQueue);
    if (complete) {
        completedId = g_shared.userId;
        totalTarget = g_shared.targetHoppers;
        panTempC    = g_shared.panTempC;
    }
    xSemaphoreGive(g_sharedMutex);
    if (!complete) return false;

    Serial.printf("%s Order #%d complete! %d / %d delivered.\n",
                  label, completedId, totalTarget, totalTarget);

    char completeBuffer[256];
    int compLen = snprintf(completeBuffer, sizeof(completeBuffer),
        "{\"type\":\"telemetry\",\"order_id\":%d,\"status\":\"Completed\",\"completed\":%d,\"target\":%d,\"percentage\":100,\"temp\":%.1f}\n",
        completedId, totalTarget, totalTarget, panTempC);
    uart_write_bytes(UART_PORT, completeBuffer, static_cast<size_t>(compLen));

    triggerOrderCompleteBeep();
    handleStopping();

    xSemaphoreTake(g_sharedMutex, pdMS_TO_TICKS(10));
    g_shared.userId           = 0;
    g_shared.targetHoppers    = 0;
    g_shared.completedHoppers = 0;
    g_shared.deliveredHoppers = 0;
    g_shared.stationQueue[0]  = 0;
    g_shared.stationQueue[1]  = 0;
    g_shared.stationQueue[2]  = 0;
    xSemaphoreGive(g_sharedMutex);
    return true;
}

// ===============================================================================
//  TASK ENTRY POINT: machineTask (Pinned to Core 1, Priority 5)
// ===============================================================================

void machineTask(void* pvParameters) {
    (void)pvParameters;
    Serial.println("[MachineTask] FreeRTOS Task started on Core 1 at Priority 5.");

    refreshParams();
    if (!initHardware()) {
        setFault("Hardware init failed");
        vTaskSuspend(nullptr); 
    }
    
    static bool lidIsHomed = false;

    // ═══════════════════════════════════════════════════════════════════════════
    //  OUTER SUPER-LOOP: Main persistent task loop
    // ═══════════════════════════════════════════════════════════════════════════
    while (true) {
        UiCommand cmd;
        if (xQueuePeek(g_cmdQueue, &cmd, 0) == pdTRUE) {
            if (cmd == UiCommand::CLEAN_START) {
                xQueueReceive(g_cmdQueue, &cmd, 0); 
                runPlungerCleaningLoop();
                continue;
            } else if (cmd == UiCommand::MAINTENANCE_START) {
                xQueueReceive(g_cmdQueue, &cmd, 0);
                runMaintenanceLoop();
                continue;
            }
        }

        handleIdle();
        const uint32_t orderStartMs = millis();

        if (!lidIsHomed) {
            if (!performHomingAndStandby()) {
                handleStopping();
                continue;
            }
            lidIsHomed = true; 
        } else {
            if (!moveLidTo(LID_OPEN)) {
                handleStopping();
                continue;
            }
        }

        if (xQueuePeek(g_cmdQueue, &cmd, 0) == pdTRUE) {
            if (cmd == UiCommand::CLEAN_START) {
                xQueueReceive(g_cmdQueue, &cmd, 0);
                runPlungerCleaningLoop();
                continue;
            } else if (cmd == UiCommand::MAINTENANCE_START) {
                xQueueReceive(g_cmdQueue, &cmd, 0);
                runMaintenanceLoop();
                continue;
            }
        }

        uint64_t preheatBypassTag = preheat_bypass_control::defaultTag();
        if (xSemaphoreTake(g_paramsMutex, pdMS_TO_TICKS(20)) != pdTRUE) {
            Serial.println("[PRE-HEAT] ERROR: Could not read saved preheat-bypass setting; order start aborted.");
            handleStopping();
            continue;
        }
        preheatBypassTag = g_params.preheatBypassTag;
        const bool tempCheckEnabled = g_params.enableTempCheck;  // Current, not the cached copy
        xSemaphoreGive(g_paramsMutex);

        const bool preheatingBypassed =
            preheat_bypass_control::isEnabled(preheatBypassTag);
        if (!preheat_bypass_control::isValidTag(preheatBypassTag)) {
            Serial.println("[PRE-HEAT] Invalid bypass setting; safely treating it as OFF.");
        }

        // A quick reorder skips preheat only when Temp Check can catch a cooled pan.
        const bool withinReorderWindow =
            quick_reorder::shouldSkipPreheat(productionEnded, productionEndMs, orderStartMs, true);
        const bool quickReorder = !preheatingBypassed && withinReorderWindow && tempCheckEnabled;
        const unsigned long sinceProductionS =
            static_cast<unsigned long>((orderStartMs - productionEndMs) / 1000UL);

        // Preheat remains independent of per-cycle temperature checks.
        productionIsPreheating = !preheatingBypassed && !quickReorder;
        bool preheatingComplete = false;
        bool retryOuterLoop = false;
        if (preheatingBypassed) {
            Serial.println("[PRE-HEAT] Bypass is ON; skipping the complete four-pan preheat sequence.");
            preheatingComplete = true;
        } else if (quickReorder) {
            Serial.printf("[PRE-HEAT] Quick reorder: %lu s since last production ended and Temp Check is ON; skipping the four-pan preheat sequence.\n",
                          sinceProductionS);
            preheatingComplete = true;
        } else {
            if (withinReorderWindow) {
                Serial.printf("[PRE-HEAT] Quick reorder (%lu s since last production) but Temp Check is OFF; running the preheat sequence so no pan is poured cold.\n",
                              sinceProductionS);
            }
            // A new order always starts a fresh session; an override resumes it in place.
            bool resumePreheat = false;
            while (!preheatingComplete) {
                if (handlePreheatingSequence(resumePreheat)) {
                    preheatingComplete = true;
                    break;
                }

                if (productionRestartRequested) {
                    productionRestartRequested = false;
                    resumePreheat = true;
                    Serial.println("[PRE-HEAT] Resuming the order's preheat session after override.");
                    setState(MachineState::PREHEATING);
                    continue;
                }

                UiCommand pendingCommand = UiCommand::NONE;
                const bool hasPendingCommand =
                    xQueuePeek(g_cmdQueue, &pendingCommand, 0) == pdTRUE;
                const EventBits_t controlBits = xEventGroupGetBits(g_machineEventGroup);
                MachineState preheatState = MachineState::IDLE;
                const bool stateRead =
                    xSemaphoreTake(g_sharedMutex, pdMS_TO_TICKS(10)) == pdTRUE;
                if (stateRead) {
                    preheatState = g_shared.state;
                    xSemaphoreGive(g_sharedMutex);
                }
                Serial.printf("[PRE-HEAT] ABORTED; state=%s%s, pending_command=%u%s, control_bits=0x%08lx\n",
                              stateRead ? stateName(preheatState) : "unavailable",
                              preheatState == MachineState::FAULT ? " (fault)" : "",
                              hasPendingCommand ? static_cast<unsigned int>(pendingCommand) : 0U,
                              hasPendingCommand ? " (queued)" : "",
                              static_cast<unsigned long>(controlBits));
                if (preheatState == MachineState::FAULT) {
                    waitForFaultClear();
                    retryOuterLoop = true;
                    break;
                }
                handleStopping();
                retryOuterLoop = true;
                break;
            }
        }

        if (preheatingComplete && !showPreheatingExit()) {
            if (xEventGroupGetBits(g_machineEventGroup) & EVT_MACHINE_FAULT) {
                waitForFaultClear();
            } else {
                handleStopping();
            }
            retryOuterLoop = true;
        }
        productionIsPreheating = false;
        if (retryOuterLoop || !preheatingComplete) {
            continue;
        }

        refreshParams();
        xEventGroupSetBits(g_machineEventGroup, EVT_MACHINE_RUNNING);

        bool running = true;
        productionIsPreheating = false;

        // ═══════════════════════════════════════════════════════════════════════
        //  INNER ORDER LOOP: Executes 8-step cooking pass per hopper
        // ═══════════════════════════════════════════════════════════════════════
        while (running) {

            // No cycle window until the station notch is detected; also covers restarts.
            clearCycleWindow();

            // STEP 1: Rotate Carousel
            if (!handleStationMoving()) {
                if (restartHopperMakingIfRequested()) continue;
                handleStopping();
                break;
            }

            // The cycle window runs from notch detection; the second nozzle pass must end inside it.
            uint32_t windowStartTime = stationNotchMs;
            uint32_t pauseTotalAtWindowStart = pauseTotalAtStationNotch;
            uint32_t targetWindowMs = static_cast<uint32_t>(localCookTime);

            // Publish the window so the OLED can count down the whole cycle.
            if (xSemaphoreTake(g_sharedMutex, pdMS_TO_TICKS(10)) == pdTRUE) {
                g_shared.cycleWindowStartMs = windowStartTime;
                g_shared.cycleWindowMs      = targetWindowMs;
                g_shared.cyclePausedMs      = pausedAccumulatedMs - pauseTotalAtWindowStart;
                g_shared.cyclePaused        = false;
                xSemaphoreGive(g_sharedMutex);
            }

            // STEP 2: Hard Stop Carousel at Notch & Evaluate Arrival at Station 4 (Removal)
            if (!handleStationStopped()) {
                if (restartHopperMakingIfRequested()) continue;
                handleStopping();
                break;
            }

            // The order ends as soon as the last counted hopper reaches removal.
            if (finishOrderIfComplete("[STEP 2: ORDER FINISHED]")) {
                running = false;
                break;
            }

            // STEP 3: Close Pan Lid
            if (!moveLidTo(LID_CLOSED)) {
                if (restartHopperMakingIfRequested()) continue;
                handleStopping();
                break;
            }

            // Once the target is poured, keep cycling without pouring until the
            // hoppers already on the carousel reach removal.
            bool finishingOrder = false;
            int  inFlightHoppers = 0;
            xSemaphoreTake(g_sharedMutex, pdMS_TO_TICKS(10));
            finishingOrder = g_shared.targetHoppers > 0 &&
                             !order_progress::shouldPour(g_shared.completedHoppers,
                                                         g_shared.targetHoppers);
            inFlightHoppers = order_progress::inFlightCount(g_shared.stationQueue);
            xSemaphoreGive(g_sharedMutex);

            // STEP 4: Measure Pan Temperature & Cooldown (within the window budget) if > MAX_PAN_TEMP_C
            bool skipPouring = false;
            if (finishingOrder) {
                Serial.printf("[ORDER FINISHING] Count reached; cooking %d remaining hopper(s) without pouring.\n",
                              inFlightHoppers);
                skipPouring = true;
            } else if (!handleTempCheck(skipPouring, windowStartTime,
                                        pauseTotalAtWindowStart, targetWindowMs)) {
                if (restartHopperMakingIfRequested()) continue;
                handleStopping();
                break;
            }

            // STEP 5: Station 1 Pour & Spread Operations
            if (!skipPouring) {
                if (!handleLevelCheck()) {
                    if (restartHopperMakingIfRequested()) continue;
                    waitForFaultClear();
                    running = false;
                    break;
                }

                if (!handleRelaySequence()) {
                    if (restartHopperMakingIfRequested()) continue;
                    handleStopping();
                    break;
                }

                if (!handleSpreadMoving()) {
                    if (restartHopperMakingIfRequested()) continue;
                    handleStopping();
                    break;
                }

                handleSpreadStopped();
            }

            // STEP 6: Synchronous Master Cooking Dwell Window
            Serial.printf("[Dwell Step 6] Locking all stations for %lu ms cook window...\n", targetWindowMs);
            bool restartCycle = false;
            while (activeElapsedSince(windowStartTime, pauseTotalAtWindowStart) < targetWindowMs) {
                uint32_t elapsed = activeElapsedSince(windowStartTime, pauseTotalAtWindowStart);
                uint32_t remaining = targetWindowMs - elapsed;

                xSemaphoreTake(g_sharedMutex, pdMS_TO_TICKS(5));
                g_shared.cookTimerMs = remaining;
                xSemaphoreGive(g_sharedMutex);

                checkLevelSensors();

                if (stopRequested()) {
                    if (restartHopperMakingIfRequested()) {
                        restartCycle = true;
                        break;
                    }
                    handleStopping();
                    running = false;
                    break;
                }

                if (!waitWithStopCheck(100)) {
                    if (restartHopperMakingIfRequested()) {
                        restartCycle = true;
                        break;
                    }
                    handleStopping();
                    running = false;
                    break;
                }
            }

            if (restartCycle) continue;
            if (!running) break;

            xSemaphoreTake(g_sharedMutex, pdMS_TO_TICKS(5));
            g_shared.cookTimerMs = 0;
            xSemaphoreGive(g_sharedMutex);
            clearCycleWindow();

            // STEP 7: Raise Pan Lid
            if (!moveLidTo(LID_OPEN)) {
                if (restartHopperMakingIfRequested()) continue;
                handleStopping();
                break;
            }

            // STEP 8: Evaluate Order Completion
            if (finishOrderIfComplete("[STEP 8: ORDER FINISHED]")) {
                running = false;
                break;
            }

            // Between-cycle command evaluation
            UiCommand cycleCmd;
            if (xQueueReceive(g_cmdQueue, &cycleCmd, 0) == pdTRUE) {
                if (cycleCmd == UiCommand::CLEAN_START) {
                    runPlungerCleaningLoop();
                    running = false;
                } else if (cycleCmd == UiCommand::MAINTENANCE_START) {
                    runMaintenanceLoop();
                    running = false;
                } else if (cycleCmd == UiCommand::STOP || cycleCmd == UiCommand::EMERGENCY_STOP) {
                    handleStopping();
                    running = false;
                } else if (cycleCmd == UiCommand::PARAMS_UPDATED) {
                    refreshParams();
                }
            }

            if (xEventGroupGetBits(g_machineEventGroup) & EVT_MACHINE_FAULT) {
                waitForFaultClear();
                running = false;
            }
        } // end INNER ORDER LOOP
        clearCycleWindow();
        // Pans are hot now; a new order within the quick-reorder window may skip preheat.
        productionEnded = true;
        productionEndMs = millis();
    } // end OUTER SUPER-LOOP
}