/**
 * @file main.cpp
 * @brief Firmware entry point for the ESP32-S3 cooking machine.
 *
 * Responsibilities:
 *   1. Initialise shared hardware that both tasks depend on (I²C bus, Serial,
 *      ADC resolution, EEPROM, LEDC PWM channel).
 *   2. Create all FreeRTOS synchronisation objects (mutex, queue, event group).
 *   3. Load Parameters from EEPROM into the global g_params.
 *   4. Launch machineTask on Core 1 and displayTask on Core 0.
 *   5. Delete the Arduino main-task (loop() is intentionally empty).
 *
 * NOTE: Arduino's setup() runs on Core 1.  Both tasks are launched here, and
 *       the idle FreeRTOS task on each core handles background bookkeeping. 
 *
 * TASK OVERVIEW & CORE PINNING:
 * -----------------------------
 * 1. setup() [Core 1]:
 *    Initializes global hardware (Serial, I2C Wire/Wire1, ADC, LEDC PWM, EEPROM),
 *    creates FreeRTOS mutexes, queue, and event group[cite: 10].
 *
 * 2. uartReceiveTask [Core 0, Priority 2]:
 *    Listens for incoming JSON order commands over UART from the Raspberry Pi[cite: 10].
 *    Parses "PLACE_ORDER" packets[cite: 10].
 *
 * 3. displayTask [Core 0, Priority 3]:
 *    Drives 128x128 SH1107 OLED UI, calibrates joystick, handles menu editing,
 *    and enables direct local order placement[cite: 10].
 *
 * 4. machineTask [Core 1, Priority 5]:
 *    Main finite state machine controlling steppers, relays and plunger motor[cite: 10].
 *    Consumes pan temperature from the shared telemetry (never touches Wire1).
 *
 * 5. tempSensorTask [Core 0, Priority 4]:
 *    Sole owner of Wire1 / MLX90614. Samples every 250 ms, validates reads,
 *    recovers a stuck bus and prints a [TEMP] status line once per second.
 */

#include <Arduino.h>
#include <Wire.h>
#include <EEPROM.h>
#include "oil_feed_control.h"
#include <ArduinoJson.h>
#include "shared.h"
#include "machine_task.h"
#include "display_task.h"
#include "temp_sensor.h"
#include "driver/uart.h"

// Global Synchronization Handles
SemaphoreHandle_t  g_paramsMutex       = nullptr;
SemaphoreHandle_t  g_sharedMutex       = nullptr;
QueueHandle_t      g_cmdQueue          = nullptr;
EventGroupHandle_t g_machineEventGroup = nullptr;

Parameters  g_params = {};
SharedData  g_shared = {};

bool g_uartDriverReady = false;
volatile uint32_t g_pauseRequestAtMs = 0;

// Task Handles
TaskHandle_t g_machineTaskHandle = nullptr;
TaskHandle_t g_displayTaskHandle = nullptr;
TaskHandle_t g_uartTaskHandle    = nullptr;
TaskHandle_t g_tempTaskHandle    = nullptr;

/**
 * @brief Reads configuration parameters from EEPROM. If uninitialized, writes factory defaults[cite: 10].
 */
static void loadParamsFromEEPROM() {
    EEPROM.get(0, g_params);

    if (g_params.signature != EEPROM_SIGNATURE) {
        Serial.println("[EEPROM] Signature mismatch -> Initializing factory defaults...");
        g_params.signature        = EEPROM_SIGNATURE;
        g_params.nozzleAccel      = 1800;   
        g_params.plungerPWM       = 120;    
        g_params.cookTime         = 20000; 
        g_params.bypassLevel      = false; 
        g_params.enableTempCheck  = true;  // Default ON
        g_params.bypassPiDisplay  = false; // Bypass Pi Display default OFF
        g_params.localHopperOrder = 1;     // Default 1 Hopper local order
        g_params.oilFeedDelay     = 500;   // Default 500 ms oil feed delay
        g_params.localOrderCounter = 1;    //Default starting Order ID
        g_params.preheatBypassTag = preheat_bypass_control::defaultTag();
        g_params.ccwPwmDropSetting = plunger_control::defaultSetting();
        EEPROM.put(0, g_params);
        if (!EEPROM.commit()) {
            Serial.println("[EEPROM] ERROR: Failed to persist factory parameters.");
        } else {
            Serial.println("[EEPROM] Factory parameters committed to EEPROM flash.");
        }
    } else {
        Serial.println("[EEPROM] Valid configuration signature verified.");
        bool paramsNeedCommit = false;
        const uint64_t normalizedPreheatBypassTag =
            preheat_bypass_control::normalizeTag(g_params.preheatBypassTag);
        if (normalizedPreheatBypassTag != g_params.preheatBypassTag) {
            Serial.println("[EEPROM] Missing or invalid preheat-bypass setting; defaulting to OFF.");
            g_params.preheatBypassTag = normalizedPreheatBypassTag;
            paramsNeedCommit = true;
        }

        if (!plunger_control::isValidSetting(g_params.ccwPwmDropSetting)) {
            Serial.printf("[EEPROM] Missing or invalid CCW PWM drop; defaulting to %d.\n",
                          plunger_control::DEFAULT_CCW_PWM_DROP);
            g_params.ccwPwmDropSetting = plunger_control::defaultSetting();
            paramsNeedCommit = true;
        }

        const int boundedOilFeedDuration =
            oil_feed_control::clampDurationMs(g_params.oilFeedDelay);
        if (boundedOilFeedDuration != g_params.oilFeedDelay) {
            Serial.printf("[EEPROM] Oil-feed duration %d ms is out of range; correcting to %d ms.\n",
                          g_params.oilFeedDelay, boundedOilFeedDuration);
            g_params.oilFeedDelay = boundedOilFeedDuration;
            paramsNeedCommit = true;
        }
        if (paramsNeedCommit) {
            EEPROM.put(0, g_params);
            if (!EEPROM.commit()) {
                Serial.println("[EEPROM] ERROR: Failed to persist corrected configuration.");
            }
        }
    }
}

/**
 * @brief Configures ESP-IDF UART 1 driver on GPIO 17 (TX) and GPIO 18 (RX)[cite: 10].
 */
void initialise_uart() {
    Serial.println("[UART Init] Initializing ESP-IDF UART Driver on Port 1...");
    uart_driver_delete(UART_PORT);

    uart_config_t uart_configuration = {};
    uart_configuration.baud_rate           = UART_BAUD_RATE;
    uart_configuration.data_bits           = UART_DATA_8_BITS;
    uart_configuration.parity              = UART_PARITY_DISABLE;
    uart_configuration.stop_bits           = UART_STOP_BITS_1;
    uart_configuration.flow_ctrl           = UART_HW_FLOWCTRL_DISABLE;
    uart_configuration.rx_flow_ctrl_thresh = 0;
    uart_configuration.source_clk          = UART_SCLK_APB;

    if (uart_param_config(UART_PORT, &uart_configuration) == ESP_OK &&
        uart_set_pin(UART_PORT, UART_TX_PIN, UART_RX_PIN, 
            UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE) == ESP_OK &&
        uart_driver_install(UART_PORT, UART_RX_BUFFER_SIZE, 0, 0, 
            nullptr, 0) == ESP_OK) {
        
        g_uartDriverReady = true;
        Serial.println("[UART Init] UART Driver initialized successfully on GPIO 17/18.");
    } else {
        Serial.println("[UART Init] ERROR: Driver setup failed!");
    }
}

/**
 * @brief FREERTOS TASK: uartReceiveTask (Core 0, Priority 2)[cite: 10]
 *        Continuous listener loop reading incoming UART JSON bytes from Raspberry Pi[cite: 10].
 */
void uartReceiveTask(void* parameter) {
    (void)parameter;
    uint8_t rxBuffer[UART_RX_BUFFER_SIZE];
    Serial.println("[uartReceiveTask] Listener started on Core 0 at Priority 2.");

    while (true) {
        if (!g_uartDriverReady) {
            vTaskDelay(pdMS_TO_TICKS(100));
            continue;
        }

        int length = uart_read_bytes(UART_PORT, rxBuffer, UART_RX_BUFFER_SIZE - 1, 
            pdMS_TO_TICKS(20));

        if (length > 0) {
            rxBuffer[length] = '\0';
            Serial.printf("[UART RX RAW] %s\n", (char*)rxBuffer);

            StaticJsonDocument<512> doc;
            DeserializationError error = deserializeJson(doc, rxBuffer);

            if (!error) {
                const char* command = doc["command"];

                if (command && strcmp(command, "PLACE_ORDER") == 0) {
                    int orderId = doc["order_id"] | 0;
                    int target  = doc["target"] | doc["quantity"] | 1;

                    Serial.printf("[UART RX] PLACE_ORDER Accepted! Order ID: %d | Quantity: %d\n", 
                                  orderId, target);

                    xSemaphoreTake(g_sharedMutex, portMAX_DELAY);
                    g_shared.userId           = orderId;
                    g_shared.targetHoppers    = target;
                    g_shared.completedHoppers = 0;
                    g_shared.deliveredHoppers = 0;
                    g_shared.stationQueue[0]  = 0;
                    g_shared.stationQueue[1]  = 0;
                    g_shared.stationQueue[2]  = 0;
                    xSemaphoreGive(g_sharedMutex);

                    char telBuf[256];
                    int telLen = snprintf(telBuf, sizeof(telBuf),
                        "{\"type\":\"telemetry\",\"order_id\":%d,\"status\":\"PROCESSING\",\"completed\":0,\"target\":%d,\"percentage\":0,\"temp\":0.0}\n",
                        orderId, target);
                    uart_write_bytes(UART_PORT, telBuf, static_cast<size_t>(telLen));

                    UiCommand cmd = UiCommand::START;
                    xQueueSend(g_cmdQueue, &cmd, 0);
                }
            } else {
                Serial.printf("[UART RX Error] JSON Parse Error: %s\n", error.c_str());
            }
        }
        vTaskDelay(pdMS_TO_TICKS(20));
    }
}

/**
 * @brief Setup function running on Core 1 at startup[cite: 10].
 */
void setup() {
    Serial.begin(115200);
    delay(1000);
    Serial.println("\n\n==================================================");
    Serial.println("=== ESP32-S3 Hopper Cooking Machine Firmware ===");
    Serial.println("==================================================");
    Serial.println("[FW] Build marker: initial-preheat-fresh-notch-v6");

    initialise_uart();

    analogReadResolution(12);          
    analogSetAttenuation(ADC_11db);    

    EEPROM.begin(EEPROM_SIZE);
    loadParamsFromEEPROM();

    Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL);
    Wire.setClock(400000);   

    Wire1.begin(PIN_SENSOR_SDA, PIN_SENSOR_SCL);
    Wire1.setClock(100000);  

    ledcSetup(LEDC_CHANNEL, LEDC_FREQ_HZ, LEDC_RESOLUTION);
    ledcAttachPin(PIN_PLUNGER_PWM, LEDC_CHANNEL);
    ledcWrite(LEDC_CHANNEL, 0);   

    pinMode(PIN_RELAY_CLEAN,   OUTPUT); 
    pinMode(PIN_RELAY_FEED,    OUTPUT);
    pinMode(PIN_RELAY_RELEASE, OUTPUT);
    
    digitalWrite(PIN_RELAY_CLEAN,   LOW);
    digitalWrite(PIN_RELAY_FEED,    LOW); 
    digitalWrite(PIN_RELAY_RELEASE, LOW);

    pinMode(PIN_STATION_SENS, INPUT_PULLUP);
    pinMode(PIN_SPREAD_SENS,  INPUT_PULLUP);
    pinMode(PIN_LID_SENS_UP,  INPUT_PULLUP);

    pinMode(PIN_STATION_ENA, OUTPUT); 
    pinMode(PIN_SPREAD_ENA,  OUTPUT); 
    pinMode(PIN_LID_STEPPER_ENA, OUTPUT);

    digitalWrite(PIN_STATION_ENA, LOW);
    digitalWrite(PIN_SPREAD_ENA,  LOW); 
    digitalWrite(PIN_LID_STEPPER_ENA, LOW);

    pinMode(PIN_JOY_SW, INPUT_PULLUP);
    
    pinMode(PIN_BUZZER, OUTPUT);
    digitalWrite(PIN_BUZZER, HIGH); 

    // Create FreeRTOS synchronization primitives
    g_paramsMutex       = xSemaphoreCreateMutex();
    g_sharedMutex       = xSemaphoreCreateMutex();
    g_cmdQueue          = xQueueCreate(8, sizeof(UiCommand));
    g_machineEventGroup = xEventGroupCreate();

    configASSERT(g_paramsMutex);
    configASSERT(g_sharedMutex);
    configASSERT(g_cmdQueue);
    configASSERT(g_machineEventGroup);

    xSemaphoreTake(g_sharedMutex, portMAX_DELAY);
    g_shared.state             = MachineState::IDLE;
    g_shared.isRunning         = false;
    g_shared.panTempC          = 0.0f;
    g_shared.ambientTempC      = 0.0f;
    g_shared.tempLastOkMs      = 0;
    g_shared.tempSampleSeq     = 0;
    g_shared.tempFailCount     = 0;
    g_shared.tempRecoveries    = 0;
    g_shared.tempLastErr       = 0;
    g_shared.faultMsg[0]       = '\0';
    g_shared.userId            = 0;
    g_shared.targetHoppers     = 0;
    g_shared.completedHoppers  = 0;
    g_shared.deliveredHoppers  = 0;
    g_shared.stationQueue[0]   = 0;
    g_shared.stationQueue[1]   = 0;
    g_shared.stationQueue[2]   = 0;
    xSemaphoreGive(g_sharedMutex);

    Serial.println("[Main] Spawning FreeRTOS tasks across cores...");

    xTaskCreatePinnedToCore(uartReceiveTask, 
        "UartReceiveTask", 8192, nullptr, 
        2, &g_uartTaskHandle, 0);
    xTaskCreatePinnedToCore(machineTask,     
        "MachineTask",     10240, nullptr, 
        5, &g_machineTaskHandle, 1);
    xTaskCreatePinnedToCore(displayTask,     
        "DisplayTask",     6144, nullptr, 
        3, &g_displayTaskHandle, 0);
    xTaskCreatePinnedToCore(tempSensorTask,
        "TempSensorTask",  4096, nullptr,
        4, &g_tempTaskHandle, 0);

    Serial.println("[Main] All tasks launched successfully.");
    vTaskDelete(nullptr);
}

void loop() {
    vTaskDelay(portMAX_DELAY);
}