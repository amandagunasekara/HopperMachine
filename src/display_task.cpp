/**
 * @file display_task.cpp
 * @brief FreeRTOS task – Core 0 (Priority 3). OLED Display, Joystick Input, Local Order Placement & Quantity Control.
 *
 * ┌────────────────────────────────────────────────────────────────────┐
 * │  SCREEN MODES                                                      │
 * │                                                                    │
 * │  PRE-HEATING screen: pan temps, MIN TARGET, CHECKING PAN: n,       │
 * │                      PREHEAT TIME: m:ss (active, pauses excluded)  │
 * │                                                                    │
 * │  SCREEN_STATUS  (default, ~20 Hz refresh)                          │
 * │  ─────────────────────────────────────────────────────────────     │
 * │  Line 0   STATE: <name>                                            │
 * │  Line 1   TEMP: xx.xC  (pan object temp)  or  TEMP: ERR            │
 * │  Line 2   STA: <pos>    SPR: <pos>                                 │
 * │  Line 3   U<id> PROG: xx% (delivered/target)                       │
 * │           or COOK: xxs xx% (delivered/target)                      │
 * │  Line 4   CYCLE: xxs / xxs  (cycle window countdown)  or  CYCLE: --│
 * │  Line 5   ● SEN1: OK / EMPTY                                       │
 * │  Line 6   ● SEN2: OK / EMPTY                                       │
 * │  Line 7   [!! REFILL BATTER !!] / ** ORDER COMPLETE ** / [RUNNING] │
 * │  Line 8   ** FAULT: <msg> **      (if fault)                       │
 * │  Bottom   UP=RUN/RESUME  DOWN=PAUSE  RIGHT=MAINT  LEFT=CLEAN         │
 * │                                                                    │
 * │  SCREEN_MENU  (parameter editor)                                   │
 * │  ─────────────────────────────────────────────────────────────     │
 * │  > NOZZLE_ACCEL: xxxx                                              │
 * │    PLUNGER_PWM:  xxx                                               │
 * │    COOK_TIME:    xxxxx                                             │
 * │    PREHEAT BYPASS: ON / OFF                                        │
 * │    CCW PWM DROP: xxx                                               │
 * │    [SET & SAVE]                                                    │
 * │                                                                    │
 * │  Joy Y  = navigate rows (browse mode)                              │
 * │  Joy SW = toggle edit / navigate;  on [SET&SAVE] saves + exits     │
 * │  Joy X  = increment/decrement value (edit mode)                    │
 * └────────────────────────────────────────────────────────────────────┘
 *
 * TASK RESPONSIBILITIES:
 * ───────────────────────
 * 1. UI Rendering: Draws the live STATUS dashboard (~20 Hz) and the MENU editor page.
 * 2. Input Handling & Local Order Dispatch:
 *    - STATUS Screen: UP starts/resumes; DOWN pauses; RIGHT starts maintenance; LEFT starts cleaning.
 *    - MENU Screen: Joystick UP/DOWN=Navigate Rows (0..8), RIGHT=Increase/ON, LEFT=Decrease/OFF.
 * 3. EEPROM Persistence: Saves parameter changes to flash upon user selection.
 *
 * TASK RESPONSIBILITIES:
 * ───────────────────────
 * 1. UI Rendering: Draws live STATUS dashboard (~20 Hz) and MENU editor page[cite: 8].
 * 2. Input Handling & Local Order Dispatch:
 *    - STATUS Screen: UP starts/resumes; DOWN pauses; RIGHT starts maintenance; LEFT starts cleaning.
 *    - MENU Screen: Joystick UP/DOWN=Navigate Rows (0..8), RIGHT=Increase/ON, LEFT=Decrease/OFF[cite: 8].
 * 3. EEPROM Persistence: Saves parameter changes to flash upon user selection[cite: 8].
 */

#include "display_task.h"
#include "temp_sensor.h"
#include "pause_control.h"
#include "oil_feed_control.h"
#include "preheat_bypass_control.h"
#include "configuration_menu.h"
#include "cycle_countdown.h"
#include "preheat_control.h"
#include <Adafruit_GFX.h>
#include <Adafruit_SH110X.h>
#include <EEPROM.h>

// SH1107 128x128 OLED Hardware Driver Instance
static Adafruit_SH1107 display(OLED_WIDTH, OLED_HEIGHT, &Wire);

enum class ScreenMode : uint8_t {
    STATUS = 0,
    MENU
};

static int  joyCenter_X = 2048;
static int  joyCenter_Y = 2048;
static bool joyLastSW   = HIGH;
static int8_t joyYDirection = 0;
static int8_t joyXDirection = 0;

static const int JOY_DEAD_ZONE  = 900;  //600
static const int JOY_MOVE_DELAY = 350; //250

static unsigned long joyLastMove   = 0;
static Parameters    paramSnapshot = {};
static Parameters    menuEntrySnapshot = {};

/**
 * @brief Reads raw analog ADC values directly from joystick X and Y GPIO pins[cite: 8].
 * @param outX Reference variable receiving raw X-axis ADC reading[cite: 8].
 * @param outY Reference variable receiving raw Y-axis ADC reading[cite: 8].
 */
static void readJoystick(int& outX, int& outY) {
    outX = analogRead(PIN_JOY_X);
    outY = analogRead(PIN_JOY_Y);
}

static bool readMachineState(MachineState& state) {
    if (xSemaphoreTake(g_sharedMutex, pdMS_TO_TICKS(20)) != pdTRUE) {
        return false;
    }
    state = g_shared.state;
    xSemaphoreGive(g_sharedMutex);
    return true;
}

/**
 * @brief Calibrates resting joystick center position by averaging 50 initial readings on boot[cite: 8].
 */
static void calibrateJoystick() {
    Serial.println("[Joystick Task] Calibrating resting center position...");
    long sumX = 0, sumY = 0;
    for (int i = 0; i < 50; i++) {
        int x, y;
        readJoystick(x, y);
        sumX += x; 
        sumY += y;
        vTaskDelay(pdMS_TO_TICKS(10));
    }
    joyCenter_X = static_cast<int>(sumX / 50);
    joyCenter_Y = static_cast<int>(sumY / 50);
    Serial.printf("[Joystick Task] Resting center calibrated -> X=%d | Y=%d\n", joyCenter_X, joyCenter_Y);
}

/**
 * @brief Thread-safely compares g_params against snapshot and saves to EEPROM flash if modified[cite: 8].
 */
static bool saveParamsIfChanged() {
    bool changed = false;

    xSemaphoreTake(g_paramsMutex, portMAX_DELAY);
    changed = (memcmp(&paramSnapshot, &g_params, sizeof(Parameters)) != 0);
    if (changed) {
        g_params.signature = EEPROM_SIGNATURE;
        EEPROM.put(0, g_params);
        if (!EEPROM.commit()) {
            Serial.println("[EEPROM Task] ERROR: Failed to commit parameters to flash.");
            xSemaphoreGive(g_paramsMutex);
            return false;
        }
        paramSnapshot = g_params;
        Serial.println("[EEPROM Task] Parameters committed to flash successfully!");
    } else {
        Serial.println("[EEPROM Task] No changes detected – skipping flash write.");
    }
    xSemaphoreGive(g_paramsMutex);

    if (changed) {
        UiCommand cmd = UiCommand::PARAMS_UPDATED;
        xQueueSend(g_cmdQueue, &cmd, pdMS_TO_TICKS(50));
        xEventGroupClearBits(g_machineEventGroup, EVT_PARAMS_DIRTY);
        Serial.println("[UI Task -> MachineTask] Dispatched PARAMS_UPDATED notification.");
    }
    return true;
}

/**
 * @brief RIGHT JOYSTICK TURN: Increments selected parameter value or turns toggle ON.
 * @param index Active setting row (0 to 9).
 */
static void handleRightTurn(int index) {
    xSemaphoreTake(g_paramsMutex, portMAX_DELAY);
    switch (index) {
        case 0: 
            g_params.nozzleAccel = min(4000, g_params.nozzleAccel + 10); 
            Serial.printf("[Menu RIGHT] Nozzle Accel -> %d\n", g_params.nozzleAccel);
            break;
        case 1: 
            g_params.plungerPWM = min(255, g_params.plungerPWM + 1); 
            Serial.printf("[Menu RIGHT] Plunger PWM -> %d\n", g_params.plungerPWM);
            break;
        case 2: 
            g_params.cookTime = min(60000, g_params.cookTime + 1000); 
            Serial.printf("[Menu RIGHT] Cook Time -> %d ms\n", g_params.cookTime);
            break;
        case 3: 
            g_params.bypassLevel = true; 
            Serial.println("[Menu RIGHT] Bypass Level -> ON");
            break;
        case 4: 
            g_params.enableTempCheck = true; 
            Serial.println("[Menu RIGHT] Temperature Check -> ON");
            break;
        case 5: 
            g_params.bypassPiDisplay = true; 
            Serial.println("[Menu RIGHT] Bypass Pi Display -> ON");
            break;
        case 6: 
            g_params.localHopperOrder = min(50, g_params.localHopperOrder + 1); 
            Serial.printf("[Menu RIGHT] Local Hopper Order Count -> %d\n", g_params.localHopperOrder);
            break;
        case 7:
            g_params.oilFeedDelay =
                oil_feed_control::increaseDurationMs(g_params.oilFeedDelay);
            Serial.printf("[Menu RIGHT] Oil Feed Time -> %d ms\n", g_params.oilFeedDelay);
            break;
        case 8:
            g_params.preheatBypassTag =
                preheat_bypass_control::tagFor(true);
            Serial.println("[Menu RIGHT] Preheat Bypass -> ON");
            break;
        case 9:
            g_params.ccwPwmDropSetting =
                plunger_control::increaseDrop(g_params.ccwPwmDropSetting);
            Serial.printf("[Menu RIGHT] CCW PWM Drop -> %d\n",
                          plunger_control::dropValue(g_params.ccwPwmDropSetting));
            break;
    }
    xSemaphoreGive(g_paramsMutex);
    xEventGroupSetBits(g_machineEventGroup, EVT_PARAMS_DIRTY);
}

/**
 * @brief LEFT JOYSTICK TURN: Decrements selected parameter value or sets toggle OFF[cite: 8].
 * @param index Active setting row (0 to 9).
 */
static void handleLeftTurn(int index) {
    xSemaphoreTake(g_paramsMutex, portMAX_DELAY);
    switch (index) {
        case 0: 
            g_params.nozzleAccel = max(1500, g_params.nozzleAccel - 10); 
            Serial.printf("[Menu LEFT] Nozzle Accel -> %d\n", g_params.nozzleAccel);
            break;
        case 1: 
            g_params.plungerPWM = max(0, g_params.plungerPWM - 1); 
            Serial.printf("[Menu LEFT] Plunger PWM -> %d\n", g_params.plungerPWM);
            break;
        case 2: 
            g_params.cookTime = max(10000, g_params.cookTime - 1000); 
            Serial.printf("[Menu LEFT] Cook Time -> %d ms\n", g_params.cookTime);
            break;
        case 3: 
            g_params.bypassLevel = false; 
            Serial.println("[Menu LEFT] Bypass Level -> OFF");
            break;
        case 4: 
            g_params.enableTempCheck = false; 
            Serial.println("[Menu LEFT] Temperature Check -> OFF");
            break;
        case 5: 
            g_params.bypassPiDisplay = false; 
            Serial.println("[Menu LEFT] Bypass Pi Display -> OFF");
            break;
        case 6: 
            g_params.localHopperOrder = max(1, g_params.localHopperOrder - 1); 
            Serial.printf("[Menu LEFT] Local Hopper Order Count -> %d\n", g_params.localHopperOrder);
            break;
        case 7:
            g_params.oilFeedDelay =
                oil_feed_control::decreaseDurationMs(g_params.oilFeedDelay);
            Serial.printf("[Menu LEFT] Oil Feed Time -> %d ms\n", g_params.oilFeedDelay);
            break;
        case 8:
            g_params.preheatBypassTag =
                preheat_bypass_control::tagFor(false);
            Serial.println("[Menu LEFT] Preheat Bypass -> OFF");
            break;
        case 9:
            g_params.ccwPwmDropSetting =
                plunger_control::decreaseDrop(g_params.ccwPwmDropSetting);
            Serial.printf("[Menu LEFT] CCW PWM Drop -> %d\n",
                          plunger_control::dropValue(g_params.ccwPwmDropSetting));
            break;
    }
    xSemaphoreGive(g_paramsMutex);
    xEventGroupSetBits(g_machineEventGroup, EVT_PARAMS_DIRTY);
}


 /**
 * @file display_task.cpp
 * @brief Renders the live STATUS dashboard screen on the SH1107 OLED display.
 */
static void drawStatusScreen() {
    SharedData snap;
    if (xSemaphoreTake(g_sharedMutex, pdMS_TO_TICKS(10)) != pdTRUE) {
        return;
    }
    snap = g_shared;
    xSemaphoreGive(g_sharedMutex);

    display.clearDisplay();
    display.setTextSize(1);
    display.setTextColor(SH110X_WHITE);

    if (snap.state == MachineState::PREHEATING_EXIT) {
        display.setCursor(0, 0);
        display.print("Exiting PRE-HEATING");
        display.display();
        return;
    }

    // ── 1. PRE-HEATING DASHBOARD (Persists as long as MachineState is PREHEATING) ──────────────

    if (snap.state == MachineState::PREHEATING) {
        // Serial log confirmation for UI debugging
        static unsigned long lastOledLog = 0;
        if (millis() - lastOledLog > 2000) {
            lastOledLog = millis();
            Serial.printf("[OLED UI] Rendering PRE-HEATING Screen | Active Pan: P%d | Temps: P0=%.0fC, P1=%.0fC, P2=%.0fC, P3=%.0fC\n",
                          snap.activePanIndex, 
                          snap.panArrayTempC[0], snap.panArrayTempC[1], 
                          snap.panArrayTempC[2], snap.panArrayTempC[3]);
        }

        // Header Line
        display.setCursor(0, 0);
        display.print("Pre-Heating Mode");
        
        if (snap.activePanIndex < 0) {
            display.setCursor(0, 22);
            display.print("FINDING STATION 1 NOTCH");
        } else {
            // Pan 0 & Pan 1 Readouts
            display.setCursor(0, 16);
            display.printf("P0:%.0fC  P1:%.0fC", snap.panArrayTempC[0], snap.panArrayTempC[1]);
            
            // Pan 2 & Pan 3 Readouts
            display.setCursor(0, 30);
            display.printf("P2:%.0fC  P3:%.0fC", snap.panArrayTempC[2], snap.panArrayTempC[3]);
        }
        
        // Target Minimum Temperature
        display.setCursor(0, 46);
        display.printf("MIN TARGET: %.0fC", preheat_control::TARGET_TEMP_C);

        // Currently Polling Pan
        display.setCursor(0, 60);
        if (snap.activePanIndex >= 0) {
            display.printf("CHECKING PAN: %d", snap.activePanIndex);
        }

        // Preheat elapsed time (active, pauses excluded) for burner adjustment
        const uint32_t preheatS = cycle_countdown::activeElapsedMs(
            static_cast<uint32_t>(millis()), snap.preheatStartMs,
            snap.pausedTotalMs - snap.preheatPauseBaseMs, snap.pauseActive,
            snap.pauseStartMs) / 1000;
        display.setCursor(0, 70);
        display.printf("PREHEAT TIME: %lu:%02lu",
                       static_cast<unsigned long>(preheatS / 60),
                       static_cast<unsigned long>(preheatS % 60));

        if (snap.turnOffThirdBurnerReminder) {
            display.setCursor(0, 82);
            display.print("TURN OFF THIRD BURNER");
        }

        // Navigation Footer
        display.setCursor(0, 108);
        display.print("SW=MENU UP=RUN/RES");

        display.setCursor(0, 118);
        display.print("DN=PAUSE L=CLN R=MTN");

        display.display();
        return;  // Prevents falling back to the main status dashboard
    }

    // ── 2. MAIN STATUS DASHBOARD (Active after pre-heating completes) ──────────

    // Row 0: Machine State
    display.setCursor(0, 0);
    display.print("STATE: ");
    display.print(stateName(snap.state));

    // Row 1: Pan Object Temperature (ambient & health counters are Serial-log only)
    TempSnapshot temp = tempSnapshotFrom(snap, millis());
    display.setCursor(0, 12);
    if (temp.valid) {
        display.printf("TEMP: %.1fC", temp.objC);
    } else {
        display.print("TEMP: ERR");
    }

    // Row 2: Motor Step Positions
    display.setCursor(0, 22);
    display.printf("STA:%ld SPR:%ld", 
                   snap.stationPos, snap.spreadPos);

    // Row 3: Order Progress & Timer
    display.setCursor(0, 34);

    const int pct = order_progress::progressPercent(
        snap.completedHoppers, snap.targetHoppers, snap.stationQueue);

    if (snap.state == MachineState::COOKING_WAIT && snap.cookTimerMs > 0) {
        display.printf("COOK:%2lus %d%% (%d/%d)",
                       snap.cookTimerMs / 1000,
                       pct,
                       snap.completedHoppers,
                       snap.targetHoppers);
    } else {
        display.printf("U%d PROG: %d%% (%d/%d)",
                       snap.userId,
                       pct,
                       snap.completedHoppers,
                       snap.targetHoppers);
    }

    // Row 4: Cycle Window Countdown (frozen while paused)
    display.setCursor(0, 45);
    if (snap.cycleWindowMs > 0) {
        uint32_t remaining = cycle_countdown::remainingMs(
            static_cast<uint32_t>(millis()), snap.cycleWindowStartMs, snap.cycleWindowMs,
            snap.cyclePausedMs, snap.cyclePaused, snap.cyclePauseStartMs);
        display.printf("CYCLE: %lus / %lus",
                       static_cast<unsigned long>(cycle_countdown::displaySeconds(remaining)),
                       static_cast<unsigned long>(cycle_countdown::displaySeconds(snap.cycleWindowMs)));
    } else {
        display.print("CYCLE: --");
    }

    // Rows 5 & 6: Sensor States
    display.setCursor(0, 56);
    display.print(snap.sen1Triggered ?
        "SEN1: OK  (upper)" : "SEN1: EMPTY !");

    display.setCursor(0, 66);
    display.print(snap.sen2Triggered ?
        "SEN2: OK  (lower)" : "SEN2: EMPTY !");

    // Row 7: Operating Banners
    display.setCursor(0, 77);

    bool orderFinished = order_progress::isOrderComplete(snap.completedHoppers,
                                                         snap.targetHoppers,
                                                         snap.stationQueue);

    if (orderFinished) {
        static uint8_t blinkComplete = 0;
        display.print((++blinkComplete & 1) ? 
        "** ORDER COMPLETE **" : "                    ");
    } 
    else if (snap.batterWarning) {
        static uint8_t blinkBatter = 0;
        display.print((++blinkBatter & 1) ? 
        "!! REFILL BATTER !!" : "                   ");
    } 
    else if (snap.isRunning) {
        display.print("[  RUNNING  ]");
    } else {
        display.print("[   IDLE    ]");
    }

    // Row 8: Fault Message Display
    if (snap.state == MachineState::FAULT) {
        display.setCursor(0, 87);
        display.print("FAULT:");
        display.setCursor(0, 97);
        display.print(snap.faultMsg);
    }

    // Bottom Navigation Hints
    display.setCursor(0, 108);
    display.print("SW=MENU UP=RUN/RES");

    display.setCursor(0, 118);
    display.print("DN=PAUSE L=CLN R=MTN");

    display.display();
}

static void drawMenuEntry(int index, int selectedIndex, const Parameters& params) {
    display.print(index == selectedIndex ? "> " : "  ");
    switch (index) {
        case 0:
            display.printf("NOZZLE_ACCEL: %d", params.nozzleAccel);
            break;
        case 1:
            display.printf("PLUNGER_PWM: %d", params.plungerPWM);
            break;
        case 2:
            display.printf("CYCLE TIME: %2ds", params.cookTime / 1000);
            break;
        case 3:
            display.printf("BYPASS B.LEVEL: %s", params.bypassLevel ? "ON" : "OFF");
            break;
        case 4:
            display.printf("TEMP CHECK: %s", params.enableTempCheck ? "ON" : "OFF");
            break;
        case 5:
            display.printf("BYPASS PI DISP: %s", params.bypassPiDisplay ? "ON" : "OFF");
            break;
        case 6:
            display.printf("HOPPER ORDER: %d", params.localHopperOrder);
            break;
        case 7: {
            char oilFeedDuration[8];
            display.print("OIL FEED TIME:");
            if (oil_feed_control::formatDuration(
                    oilFeedDuration, sizeof(oilFeedDuration), params.oilFeedDelay)) {
                display.print(oilFeedDuration);
            } else {
                display.print("ERR");
            }
            break;
        }
        case 8:
            display.printf("PREHEAT BYPASS: %s",
                           preheat_bypass_control::isEnabled(params.preheatBypassTag)
                               ? "ON" : "OFF");
            break;
        case 9:
            display.printf("CCW PWM DROP: %d",
                           plunger_control::dropValue(params.ccwPwmDropSetting));
            break;
        case configuration_menu::SAVE_INDEX:
            display.print("[SET & SAVE]");
            break;
        case configuration_menu::BACK_INDEX:
            display.print("BACK");
            break;
    }
    display.println();
}

/**
 * @brief Renders the selected portion of the configuration menu.
 */
static void drawMenuScreen(int menuIndex, bool editing) {
    Parameters snap;
    xSemaphoreTake(g_paramsMutex, portMAX_DELAY);
    snap = g_params;
    xSemaphoreGive(g_paramsMutex);

    const bool dirty =
        (xEventGroupGetBits(g_machineEventGroup) & EVT_PARAMS_DIRTY) != 0;
    const int firstVisible = configuration_menu::firstVisibleIndex(menuIndex);

    display.clearDisplay();
    display.setTextSize(1);
    display.setTextColor(SH110X_WHITE);
    display.setCursor(0, 0);
    display.print("CONFIGURATION");

    for (int row = 0; row < configuration_menu::VISIBLE_ROW_COUNT; ++row) {
        const int index = firstVisible + row;
        if (index >= configuration_menu::ENTRY_COUNT) break;
        display.setCursor(0, 12 + row * 12);
        drawMenuEntry(index, menuIndex, snap);
    }

    display.setCursor(0, 100);
    display.print(editing ? "EDIT=> L/R  SW=> EXIT" : "SW=>EDIT/SAVE/BACK");
    display.setCursor(0, 110);
    if (dirty) display.print("* NOT SAVED *");
    display.setCursor(0, 120);
    display.print("UP/DN=> SELECT");
    display.display();
}

/**
 * @brief Handles joystick input on the STATUS screen.
 *        UP starts a local order while idle or resumes a paused order; DOWN pauses an active order.
 */
static void handleStatusInput(ScreenMode& mode) {
    int x, y;
    readJoystick(x, y);
    bool sw = (digitalRead(PIN_JOY_SW) == LOW);
    unsigned long now = millis();

    if (now < 2000) return; // Boot guard

    const int8_t direction =
        pause_control::analogDirection(y, joyCenter_Y, JOY_DEAD_ZONE);
    bool newDirection = pause_control::isNewDirectionGesture(direction, joyYDirection);
    joyYDirection = direction;

    const int8_t xDirection =
        pause_control::analogDirection(x, joyCenter_X, JOY_DEAD_ZONE);
    bool newXDirection = pause_control::isNewDirectionGesture(xDirection, joyXDirection);
    joyXDirection = xDirection;

    if (newDirection) {
        if (direction < 0) {
            MachineState state;
            if (!readMachineState(state)) {
                Serial.println("[Joystick Input] Could not read machine state; UP ignored.");
                return;
            }
            if (state == MachineState::CLEANING || state == MachineState::MAINTENANCE) {
                Serial.println("[Joystick Input] UP ignored while an override is active; press DOWN to exit it first.");
            } else {
                EventBits_t controlBits = xEventGroupGetBits(g_machineEventGroup);
                if (pause_control::shouldRequestResume(
                        (controlBits & EVT_PAUSE_PENDING) != 0,
                        (controlBits & EVT_MACHINE_PAUSED) != 0,
                        (controlBits & EVT_RESUME_REQUEST) != 0)) {
                    xEventGroupSetBits(g_machineEventGroup, EVT_RESUME_REQUEST);
                    joyLastMove = now;
                    Serial.println("[Joystick Input] UP -> Resume requested.");
                } else if (state == MachineState::PAUSED) {
                    xEventGroupSetBits(g_machineEventGroup, EVT_RESUME_REQUEST);
                    joyLastMove = now;
                    Serial.println("[Joystick Input] UP -> Resume requested.");
                } else if (state == MachineState::IDLE) {
                    int orderQty = 1;
                    int currentOrderId = 1;

                    // Thread-safely increment and persist the local order counter.
                    xSemaphoreTake(g_paramsMutex, portMAX_DELAY);
                    orderQty = g_params.localHopperOrder;
                    currentOrderId = g_params.localOrderCounter++;
                    EEPROM.put(0, g_params);
                    EEPROM.commit();
                    xSemaphoreGive(g_paramsMutex);
            
                    if (xSemaphoreTake(g_sharedMutex, pdMS_TO_TICKS(10)) != pdTRUE) {
                        Serial.println("[Joystick Input] Could not update shared order state.");
                        return;
                    }
                    g_shared.userId           = currentOrderId;
                    g_shared.targetHoppers    = orderQty;
                    g_shared.completedHoppers = 0;
                    g_shared.deliveredHoppers = 0;
                    g_shared.stationQueue[0]  = 0;
                    g_shared.stationQueue[1]  = 0;
                    g_shared.stationQueue[2]  = 0;
                    xSemaphoreGive(g_sharedMutex);

                    // Transmit initial 0% telemetry JSON frame to Raspberry Pi over UART.
                    if (g_uartDriverReady) {
                        char initBuffer[256];
                        int initLen = snprintf(initBuffer, sizeof(initBuffer),
                            "{\"type\":\"telemetry\",\"order_id\":%d,\"status\":\"PROCESSING\",\"completed\":0,\"target\":%d,\"percentage\":0,\"temp\":%.1f}\n",
                            currentOrderId, orderQty, g_shared.panTempC);
                
                        uart_write_bytes(UART_PORT, initBuffer, static_cast<size_t>(initLen));
                        Serial.printf("[TX -> Pi Local Order Start] %s", initBuffer);
                    }
                    xEventGroupClearBits(g_machineEventGroup,
                                         EVT_PAUSE_PENDING | EVT_MACHINE_PAUSED | EVT_RESUME_REQUEST);
                    UiCommand cmd = UiCommand::START;
                    if (xQueueSend(g_cmdQueue, &cmd, pdMS_TO_TICKS(50)) == pdTRUE) {
                        joyLastMove = now;
                        Serial.printf("[OLED Direct Order] Local order #%d placed for %d hoppers & START command sent!\n",
                                      currentOrderId, orderQty);
                    } else {
                        Serial.println("[Joystick Input] START command queue full; local order was not started.");
                    }
                }
            }
        } else if (direction > 0) {
            MachineState state;
            if (!readMachineState(state)) {
                Serial.println("[Joystick Input] Could not read machine state; DOWN ignored.");
                return;
            }
            EventBits_t controlBits = xEventGroupGetBits(g_machineEventGroup);
            if (state != MachineState::IDLE && state != MachineState::FAULT &&
                pause_control::shouldRequestPause(
                    (controlBits & EVT_PAUSE_PENDING) != 0,
                    (controlBits & EVT_MACHINE_PAUSED) != 0)) {
                g_pauseRequestAtMs = static_cast<uint32_t>(now);
                xEventGroupSetBits(g_machineEventGroup, EVT_PAUSE_PENDING);
                joyLastMove = now;
                Serial.printf("[Joystick Input] DOWN sampled at %lu ms -> Pause requested.\n",
                              static_cast<unsigned long>(g_pauseRequestAtMs));
            }
        }
    }

    if (newXDirection) {
        // The board's X-axis is inverted relative to screen direction: X below center is RIGHT.
        MachineState state;
        if (!readMachineState(state)) {
            Serial.println("[Joystick Input] Could not read machine state; horizontal request ignored.");
            return;
        }
        EventBits_t controlBits = xEventGroupGetBits(g_machineEventGroup);
        const bool pausedForProduction =
            state == MachineState::PAUSED &&
            (controlBits & EVT_MACHINE_PAUSED) != 0 &&
            (controlBits & EVT_PAUSE_PENDING) == 0;
        if (state != MachineState::IDLE && !pausedForProduction) {
            Serial.printf("[Joystick Input] %s ignored; pause production with DOWN before starting an override.\n",
                          xDirection < 0 ? "RIGHT" : "LEFT");
            return;
        }

        UiCommand cmd = xDirection < 0
            ? UiCommand::MAINTENANCE_START
            : UiCommand::CLEAN_START;
        if (xQueueSend(g_cmdQueue, &cmd, 0) == pdTRUE) {
            joyLastMove = now;
            Serial.printf("[Joystick Input] %s -> %s Command Sent (X=%d, center=%d).\n",
                          xDirection < 0 ? "RIGHT" : "LEFT",
                          xDirection < 0 ? "MAINTENANCE_START" : "CLEAN_START",
                          x, joyCenter_X);
        } else {
            Serial.printf("[Joystick Input] %s command queue full; request was not accepted.\n",
                          xDirection < 0 ? "RIGHT" : "LEFT");
        }
    }

    if (sw && !joyLastSW) {
        if (xSemaphoreTake(g_paramsMutex, pdMS_TO_TICKS(20)) == pdTRUE) {
            menuEntrySnapshot = g_params;
            xSemaphoreGive(g_paramsMutex);
            mode = ScreenMode::MENU;
            joyLastMove = now;
            Serial.println("[Joystick Input] Switch Pressed -> Entering Configuration MENU.");
        } else {
            Serial.println("[Joystick Input] Could not snapshot configuration; MENU entry ignored.");
        }
    }
    joyLastSW = sw;
}

/**
 * @brief Processes joystick inputs while viewing the configuration menu.
 */
static void handleMenuInput(ScreenMode& mode, int& menuIndex, bool& editing) {
    int x, y;
    readJoystick(x, y);
    bool sw = (digitalRead(PIN_JOY_SW) == LOW);
    unsigned long now = millis();
    const bool switchPressed = sw && !joyLastSW;

    if (!switchPressed && now - joyLastMove > JOY_MOVE_DELAY) {
        if (editing) {
            if (configuration_menu::canAdjust(menuIndex, editing)) {
                if (x < (joyCenter_X - JOY_DEAD_ZONE)) {
                    handleRightTurn(menuIndex);
                    joyLastMove = now;
                } else if (x > (joyCenter_X + JOY_DEAD_ZONE)) {
                    handleLeftTurn(menuIndex);
                    joyLastMove = now;
                }
            }
        } else if (y < (joyCenter_Y - JOY_DEAD_ZONE)) {
            menuIndex = configuration_menu::nextIndex(menuIndex, -1);
            joyLastMove = now;
            Serial.printf("[UI Menu] Navigated UP -> Selected Row %d\n", menuIndex);
        } else if (y > (joyCenter_Y + JOY_DEAD_ZONE)) {
            menuIndex = configuration_menu::nextIndex(menuIndex, 1);
            joyLastMove = now;
            Serial.printf("[UI Menu] Navigated DOWN -> Selected Row %d\n", menuIndex);
        }
    }

    if (switchPressed) {
        vTaskDelay(pdMS_TO_TICKS(50));

        if (configuration_menu::isSettingIndex(menuIndex)) {
            editing = !editing;
            Serial.printf("[UI Menu] %s edit mode for setting row %d.\n",
                          editing ? "Entered" : "Exited", menuIndex);
        } else if (!editing && menuIndex == configuration_menu::SAVE_INDEX) {
            Serial.println("[UI Menu] [SET & SAVE] Selected -> Committing changes...");
            if (saveParamsIfChanged()) {
                mode      = ScreenMode::STATUS;
                editing   = false;
                menuIndex = 0;

                display.clearDisplay();
                display.setCursor(10, 50); display.println("  PARAMS SAVED");
                display.setCursor(10, 65); display.println("  RETURNING...");
                display.display();
                vTaskDelay(pdMS_TO_TICKS(1000));
            } else {
                display.clearDisplay();
                display.setCursor(10, 50); display.println("  SAVE FAILED");
                display.setCursor(10, 65); display.println("  TRY AGAIN");
                display.display();
                vTaskDelay(pdMS_TO_TICKS(1000));
            }
        } else if (!editing && menuIndex == configuration_menu::BACK_INDEX) {
            if (xSemaphoreTake(g_paramsMutex, portMAX_DELAY) == pdTRUE) {
                g_params = menuEntrySnapshot;
                xSemaphoreGive(g_paramsMutex);
                xEventGroupClearBits(g_machineEventGroup, EVT_PARAMS_DIRTY);
                Serial.println("[UI Menu] BACK selected; discarded unsaved configuration changes.");
                mode      = ScreenMode::STATUS;
                editing   = false;
                menuIndex = 0;
            } else {
                Serial.println("[UI Menu] Could not restore saved configuration; remaining in MENU.");
            }
        }
    }
    joyLastSW = sw;
}

// ===============================================================================
//  TASK ENTRY POINT: displayTask (Pinned to Core 0, Priority 3)
// ===============================================================================

void displayTask(void* pvParameters) {
    (void)pvParameters;
    Serial.println("[DisplayTask] Task started on Core 0 at Priority 3.");

    if (!display.begin(OLED_I2C_ADDR, true)) {
        Serial.println("[DisplayTask] ERROR: OLED display initialization failed!");
        vTaskSuspend(nullptr);
    }
    display.setTextSize(1);
    display.setTextColor(SH110X_WHITE);

    display.clearDisplay();
    display.setCursor(10, 50); display.println("  INITIALISING...");
    display.display();

    calibrateJoystick();

    xSemaphoreTake(g_paramsMutex, portMAX_DELAY);
    paramSnapshot = g_params;
    xSemaphoreGive(g_paramsMutex);

    ScreenMode screenMode = ScreenMode::STATUS;
    int        menuIndex  = 0;
    bool       editing    = false;

    Serial.println("[DisplayTask] UI Render Loop active (~20 Hz refresh rate).");

    while (true) {
        switch (screenMode) {
            case ScreenMode::STATUS:
                handleStatusInput(screenMode);
                drawStatusScreen();
                break;

            case ScreenMode::MENU:
                handleMenuInput(screenMode, menuIndex, editing);
                drawMenuScreen(menuIndex, editing);
                break;
        }

        vTaskDelay(pdMS_TO_TICKS(50));  
    }
}