#pragma region Includes

#include <Arduino.h>
#include <esp_task_wdt.h>
#include <WiFi.h>
#include <DNSServer.h>
#include <ESPAsyncWebServer.h>
#include <ArduinoJson.h>
#include <AsyncJson.h>
#include "driver/twai.h"

#include "Config.h"
#include "src/SerialPort/AbstractSerial.h"
#include "src/SerialPort/HardwareSerialAbs.h"
#include "src/Can/ICanMessageSender.h"
#include "src/Can/CanMessageSenderEsp32Idf.h"
#include "src/Can/CanVehicleState.h"
#include "src/Can/Structs/CanMenuStructs.h"
#include "src/Can/Structs/CanRadioTextSender.h"
#include "src/Can/Structs/CanRadioRemoteStructs.h"
#include "src/Helpers/DisplayTextStorage.h"
#include "src/Helpers/CanBleServer.h"
#include "src/Helpers/CaptiveRequestHandler.h"
#include "src/Helpers/index_html.h"

#pragma endregion

TaskHandle_t CANIgnitionDataTask;
TaskHandle_t CANReadTask;

ICanMessageSender* CANInterface = nullptr;
AbsSer* serialPort = nullptr;
CanVehicleState* vehicleState = nullptr;
CanRadioButtonPacketSender* radioButtonPacketSender = nullptr;
CanRadioTextSender* radioTextSender = nullptr;
CanBleServer* bleServer = nullptr;
DisplayTextStorage displayTextStorage;

DNSServer dnsServer;
AsyncWebServer* webServer = nullptr;

IPAddress apIP(192, 168, 1, 1);

SemaphoreHandle_t canActionMutex = nullptr;
uint8_t pendingButtonCode = 0;
uint8_t buttonPressFramesLeft = 0;
uint8_t buttonReleaseFramesLeft = 0;
volatile bool onDemand3E5Cached = true;

uint8_t activeTripReset = 0;
uint8_t tripResetHoldTicks = 0;
uint8_t tripResetReleaseTicks = 0;

bool wifiApRunning = false;
bool webServerStarted = false;
volatile unsigned long lastWifiActivityMs = 0;
volatile uint16_t wifiAutoOffMinutesCached = 3;
volatile bool wifiOnBootCached = false;
volatile bool wifiToggleFromStalkPending = false;
volatile bool wifiManualSleepPending = false;
unsigned long wifiManualSleepRequestMs = 0;
bool everSawCanBusTraffic = false;
bool canBusWasAsleepLong = false;

#ifdef BENCH_SELFTEST
volatile uint32_t benchTxOkCount = 0;
volatile uint32_t benchTxFailCount = 0;
volatile uint32_t benchRxOkCount = 0;
unsigned long lastBenchReportMs = 0;
int benchRxIdlePulldown = 0;
int benchRxIdlePullup = 0;

void CheckBenchCanPinsBeforeInit()
{
    pinMode(CAN_RX_PIN, INPUT_PULLDOWN);
    delay(5);
    benchRxIdlePulldown = digitalRead(CAN_RX_PIN);

    pinMode(CAN_RX_PIN, INPUT_PULLUP);
    delay(5);
    benchRxIdlePullup = digitalRead(CAN_RX_PIN);

    pinMode(CAN_RX_PIN, INPUT);

    serialPort->println("");
    serialPort->println("[BENCH] Start diagnostyki obwodow po USB");
    serialPort->print("[BENCH] Piny CAN: TX=GPIO");
    serialPort->print(CAN_TX_PIN, DEC);
    serialPort->print(", RX=GPIO");
    serialPort->println(CAN_RX_PIN, DEC);
    serialPort->print("[BENCH] Test pasywny RX (GPIO18): pulldown=");
    serialPort->print(benchRxIdlePulldown, DEC);
    serialPort->print(", pullup=");
    serialPort->println(benchRxIdlePullup, DEC);

    if (benchRxIdlePulldown == 1 && benchRxIdlePullup == 1)
    {
        serialPort->println("[BENCH] Linia RX aktywnie trzyma stan wysoki 3.3V (poprawny stan spoczynkowy transceivera)");
    }
    else if (benchRxIdlePulldown == 0 && benchRxIdlePullup == 1)
    {
        serialPort->println("[BENCH] UWAGA: Pin RX wisi w powietrzu (brak polaczenia GPIO18 <-> KAmod RX lub brak 3V3/GND na KAmodzie)");
    }
    else
    {
        serialPort->println("[BENCH] UWAGA: Pin RX trzyma stan niski (zwarcie do masy lub magistrala w stanie dominant)");
    }
}

void RunBenchCanLoopbackTest()
{
    int passed = 0;
    const int total = 5;

    for (uint8_t i = 0; i < total; i++)
    {
        uint8_t txPayload[6] = { 0x40, 0x00, 0x00, 0xAA, 0x55, i };
        uint8_t sendRes = CANInterface->SendMessage(CAN_ID_MENU_BUTTONS, 0, 6, txPayload);

        uint16_t rxId = 0;
        uint8_t rxLen = 0;
        uint8_t rxBuf[20] = { 0 };

        unsigned long startMs = millis();
        while (millis() - startMs < 50)
        {
            CANInterface->ReadMessage(&rxId, &rxLen, rxBuf);
            if (rxId > 0)
            {
                break;
            }
        }

        if (sendRes == 0 && rxId == CAN_ID_MENU_BUTTONS && rxLen == 6 && memcmp(txPayload, rxBuf, 6) == 0)
        {
            passed++;
        }
    }

    twai_status_info_t status = {};
    twai_get_status_info(&status);

    serialPort->print("[BENCH] Petla zwrotna CAN 125 kbps przez SN65HVD230: ");
    serialPort->print(passed, DEC);
    serialPort->print("/");
    serialPort->println(total, DEC);

    serialPort->print("[BENCH] Liczniki TWAI: tx_err=");
    serialPort->print((int)status.tx_error_counter, DEC);
    serialPort->print(", rx_err=");
    serialPort->print((int)status.rx_error_counter, DEC);
    serialPort->print(", bus_err=");
    serialPort->print((int)status.bus_error_count, DEC);
    serialPort->print(", state=");
    serialPort->println((int)status.state, DEC);

    if (passed == total && status.bus_error_count == 0)
    {
        serialPort->println("[BENCH] WYNIK CAN: OK! Polaczenia 3V3, GND, GPIO15->TX, GPIO18->RX oraz uklad KAmod CAN dzialaja prawidlowo.");
    }
    else
    {
        serialPort->println("[BENCH] WYNIK CAN: BLAD! Ramki nie wracaja przez KAmod CAN.");
        serialPort->println("[BENCH] Sprawdz: 1) czy TX i RX nie sa zamienione 2) 3V3 i GND na KAmodzie 3) zworke 120 Ohm na czas testu na biurku.");
    }
}
#endif

void TouchWifiActivity()
{
    lastWifiActivityMs = millis();
}

void QueueButtonPress(uint8_t buttonId)
{
    if (canActionMutex != nullptr && xSemaphoreTake(canActionMutex, pdMS_TO_TICKS(20)) == pdTRUE)
    {
        pendingButtonCode = buttonId;
        buttonPressFramesLeft = 5;
        buttonReleaseFramesLeft = 6;
        xSemaphoreGive(canActionMutex);
    }
}

void QueueTripReset(uint8_t tripNumber)
{
    if (tripNumber != 1 && tripNumber != 2)
    {
        return;
    }
    if (canActionMutex != nullptr && xSemaphoreTake(canActionMutex, pdMS_TO_TICKS(20)) == pdTRUE)
    {
        activeTripReset = tripNumber;
        tripResetHoldTicks = 22;
        tripResetReleaseTicks = 10;
        xSemaphoreGive(canActionMutex);
    }
}

void StartWifiNetwork()
{
#ifdef WIFI_AP_MODE
    if (!wifiApRunning)
    {
        WiFi.mode(WIFI_AP);
        WiFi.softAP(WIFI_SSID, WIFI_PASSWORD);
        delay(120);
        WiFi.softAPConfig(apIP, apIP, IPAddress(255, 255, 255, 0));
        dnsServer.start(53, "*", apIP);
        if (!webServerStarted && webServer != nullptr)
        {
            webServer->begin();
            webServerStarted = true;
        }
        wifiApRunning = true;
        serialPort->print("WiFi AP started, IP: ");
        serialPort->println(WiFi.softAPIP());
    }
    TouchWifiActivity();
#else
    if (WiFi.status() != WL_CONNECTED)
    {
        WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
        while (WiFi.status() != WL_CONNECTED)
        {
            delay(500);
            serialPort->println("Connecting to WiFi...");
        }
    }
    if (!webServerStarted && webServer != nullptr)
    {
        webServer->begin();
        webServerStarted = true;
    }
    wifiApRunning = true;
    TouchWifiActivity();
#endif
}

void StopWifiNetwork()
{
#ifdef WIFI_AP_MODE
    if (wifiApRunning)
    {
        dnsServer.stop();
        WiFi.softAPdisconnect(true);
        WiFi.mode(WIFI_OFF);
        wifiApRunning = false;
        serialPort->println("WiFi AP stopped (BLE active, CarPlay friendly)");
    }
#endif
}

void PrintArrayToSerial(const uint8_t dataArray[], uint8_t dataArrayLength)
{
    char tmp[3];
    for (uint8_t i = 0; i < dataArrayLength; i++)
    {
        snprintf(tmp, 3, "%02X", dataArray[i]);
        if (i != dataArrayLength - 1)
        {
            serialPort->print(tmp);
            serialPort->print(" ");
        }
        else
        {
            serialPort->println(tmp);
        }
    }
}

void CANSendTaskFunction(void* parameter)
{
    unsigned long lastButtonStepMs = 0;
    unsigned long lastPeriodic3E5Ms = 0;
    unsigned long lastTripResetStepMs = 0;

    for (;;)
    {
        unsigned long nowMs = millis();

        if (CANInterface->CheckAndRecover() && radioTextSender != nullptr)
        {
            radioTextSender->NotifyBusRecovered();
        }

        #ifdef TEST_MODE
        if (nowMs - lastPeriodic3E5Ms >= 65)
        {
            uint8_t data1[] = { 0x0E, 0x00, 0x05, 0x2F, 0x21, 0x80, 0x00, 0xA0 };
            uint8_t data2[] = { 0x08, 0x32, 0x00, 0x1F, 0x00, 0x0D, 0x40, 0x01 };
            CANInterface->SendMessage(0x036, 0, 8, data1);
            CANInterface->SendMessage(0x0F6, 0, 8, data2);
        }
        #endif

        if (nowMs - lastButtonStepMs >= 45)
        {
            uint8_t btnToSend = 0;
            bool doSendActive = false;
            bool doSendIdle = false;

            if (canActionMutex != nullptr && xSemaphoreTake(canActionMutex, pdMS_TO_TICKS(5)) == pdTRUE)
            {
                if (buttonPressFramesLeft > 0)
                {
                    btnToSend = pendingButtonCode;
                    buttonPressFramesLeft--;
                    doSendActive = true;
                }
                else if (buttonReleaseFramesLeft > 0)
                {
                    buttonReleaseFramesLeft--;
                    doSendIdle = true;
                }
                xSemaphoreGive(canActionMutex);
            }

            if (doSendActive)
            {
                lastButtonStepMs = nowMs;
                lastPeriodic3E5Ms = nowMs;
                radioButtonPacketSender->SendButtonCode(btnToSend);
            }
            else if (doSendIdle)
            {
                lastButtonStepMs = nowMs;
                lastPeriodic3E5Ms = nowMs;
                radioButtonPacketSender->SendIdleCode();
            }
            else
            {
                #ifdef BENCH_SELFTEST
                bool sendPeriodicIdle = true;
                #else
                bool sendPeriodicIdle = !onDemand3E5Cached;
                #endif

                if (sendPeriodicIdle && (nowMs - lastPeriodic3E5Ms >= 65))
                {
                    lastPeriodic3E5Ms = nowMs;
                    uint8_t sendRes = radioButtonPacketSender->SendIdleCode();
                    #ifdef BENCH_SELFTEST
                    if (sendRes == 0)
                    {
                        benchTxOkCount++;
                    }
                    else
                    {
                        benchTxFailCount++;
                    }
                    #else
                    (void)sendRes;
                    #endif
                }
            }
        }

        if (nowMs - lastTripResetStepMs >= 100)
        {
            uint8_t tripTarget = 0;
            bool holdPhase = false;
            bool releasePhase = false;

            if (canActionMutex != nullptr && xSemaphoreTake(canActionMutex, pdMS_TO_TICKS(5)) == pdTRUE)
            {
                if (activeTripReset != 0)
                {
                    tripTarget = activeTripReset;
                    if (tripResetHoldTicks > 0)
                    {
                        tripResetHoldTicks--;
                        holdPhase = true;
                    }
                    else if (tripResetReleaseTicks > 0)
                    {
                        tripResetReleaseTicks--;
                        releasePhase = true;
                        if (tripResetReleaseTicks == 0)
                        {
                            activeTripReset = 0;
                        }
                    }
                    else
                    {
                        activeTripReset = 0;
                    }
                }
                xSemaphoreGive(canActionMutex);
            }

            if (holdPhase || releasePhase)
            {
                lastTripResetStepMs = nowMs;
                uint8_t tripPayload[8] = { 0x00, 0x00, 0xFF, 0xFF, 0x00, 0x00, 0x00, 0x00 };
                if (vehicleState != nullptr)
                {
                    VehicleTelemetrySnapshot tel = vehicleState->GetTelemetrySnapshot();
                    if (tel.hasEmf167)
                    {
                        memcpy(tripPayload, tel.lastEmf167, 8);
                    }
                }

                if (holdPhase)
                {
                    tripPayload[0] = (tripTarget == 1) ? 0x82 : 0x44;
                }
                else
                {
                    tripPayload[0] = (tripTarget == 1) ? 0x02 : 0x04;
                }
                CANInterface->SendMessage(0x167, 0, 8, tripPayload);
            }
        }

        if (radioTextSender != nullptr)
        {
            radioTextSender->Process(nowMs);
        }

        vTaskDelay(15 / portTICK_PERIOD_MS);
        esp_task_wdt_reset();
    }
}

void CANReadTaskFunction(void* parameter)
{
    uint8_t canReadMessage[20] = { 0 };
    uint8_t canReadMessageLength = 0;
    uint16_t canId = 0;

    bool stalkBothPressed = false;
    bool stalkLongTriggered = false;
    unsigned long stalkPressStartMs = 0;

    for (;;)
    {
        unsigned long nowMs = millis();

        for (uint8_t burst = 0; burst < 25; burst++)
        {
            canId = 0;
            canReadMessageLength = 0;
            CANInterface->ReadMessage(&canId, &canReadMessageLength, canReadMessage);
            if (canId == 0)
            {
                break;
            }

            nowMs = millis();

            #ifdef BENCH_SELFTEST
            benchRxOkCount++;
            if (canId == CAN_ID_MENU_BUTTONS)
            {
                bool anyButtonBit = false;
                for (uint8_t i = 0; i < canReadMessageLength; i++)
                {
                    if (canReadMessage[i] != 0)
                    {
                        anyButtonBit = true;
                        break;
                    }
                }
                if (anyButtonBit)
                {
                    serialPort->print("[BENCH] Odebrano z petli CAN ramke przycisku 0x3E5: ");
                    PrintArrayToSerial(canReadMessage, canReadMessageLength);
                }
            }
            #endif

            if (vehicleState != nullptr)
            {
                vehicleState->ProcessFrame(canId, canReadMessageLength, canReadMessage, nowMs);
            }

            if (canId == CAN_ID_RADIO_REMOTE && canReadMessageLength >= 1)
            {
                const CanRadioRemotePacket packet = DeSerialize<CanRadioRemotePacket>(canReadMessage);
                bool bothSeek = (packet.data.RemoteButton.SeekDownPressed == 1 &&
                                 packet.data.RemoteButton.Seek_UpPressed == 1);

                if (bothSeek)
                {
                    if (!stalkBothPressed)
                    {
                        stalkBothPressed = true;
                        stalkLongTriggered = false;
                        stalkPressStartMs = nowMs;
                    }
                    else if (!stalkLongTriggered && (nowMs - stalkPressStartMs >= 2000))
                    {
                        stalkLongTriggered = true;
                        wifiToggleFromStalkPending = true;
                    }
                }
                else if (stalkBothPressed)
                {
                    if (!stalkLongTriggered && (nowMs - stalkPressStartMs >= 30))
                    {
                        QueueButtonPress(CONST_MODE_BUTTON);
                    }
                    stalkBothPressed = false;
                }
            }
            else if (canId == CAN_ID_RADIO_TEXT_FC && radioTextSender != nullptr)
            {
                radioTextSender->HandleCanFrame(canId, canReadMessageLength, canReadMessage);
            }
        }

        if (stalkBothPressed && !stalkLongTriggered && (millis() - stalkPressStartMs >= 2000))
        {
            stalkLongTriggered = true;
            wifiToggleFromStalkPending = true;
        }

        vTaskDelay(5 / portTICK_PERIOD_MS);
        esp_task_wdt_reset();
    }
}

void notFound(AsyncWebServerRequest* request)
{
    request->send(404, "text/plain", "Not found");
}

void PopulateTextSettingsJson(JsonDocument& doc, const DisplayTextSettings& cfg, const String& previewAscii, bool warmupDone)
{
    doc["enabled"] = cfg.enabled;
    doc["text"] = cfg.text;
    doc["preview"] = previewAscii;
    doc["scroll"] = cfg.scroll;
    doc["mode"] = cfg.mode;
    doc["src"] = cfg.contentSource;
    doc["warmup"] = cfg.warmupTargetC;
    doc["warmupDone"] = warmupDone;
    doc["tank"] = cfg.tankCapacityL;
    doc["speed"] = cfg.scrollIntervalMs;
    doc["wifiMin"] = cfg.wifiAutoOffMin;
    doc["wifiOnBoot"] = cfg.wifiOnBoot;
    doc["wifiAp"] = wifiApRunning;
    doc["onDemand3E5"] = cfg.onDemand3E5;
}

bool ApplyTextSettingsFromJson(JsonVariantConst json, DisplayTextSettings& outApplied, String& outPreview, bool& outWarmupDone)
{
    DisplayTextSettings cfg = radioTextSender->GetSettingsSnapshot();

    if (json.containsKey("enabled")) cfg.enabled = json["enabled"].as<bool>();
    if (json.containsKey("scroll")) cfg.scroll = json["scroll"].as<bool>();
    if (json.containsKey("mode")) cfg.mode = (uint8_t)json["mode"].as<unsigned int>();
    if (json.containsKey("src")) cfg.contentSource = (uint8_t)json["src"].as<unsigned int>();
    if (json.containsKey("warmup")) cfg.warmupTargetC = (uint8_t)json["warmup"].as<unsigned int>();
    if (json.containsKey("tank")) cfg.tankCapacityL = (uint8_t)json["tank"].as<unsigned int>();
    if (json.containsKey("speed")) cfg.scrollIntervalMs = (uint16_t)json["speed"].as<unsigned int>();
    if (json.containsKey("wifiMin")) cfg.wifiAutoOffMin = (uint16_t)json["wifiMin"].as<unsigned int>();
    if (json.containsKey("wifiOnBoot")) cfg.wifiOnBoot = json["wifiOnBoot"].as<bool>();
    if (json.containsKey("onDemand3E5")) cfg.onDemand3E5 = json["onDemand3E5"].as<bool>();

    if (json.containsKey("text"))
    {
        const char* newText = json["text"] | "";
        strncpy(cfg.text, newText, DISPLAY_TEXT_MAX_LEN);
        cfg.text[DISPLAY_TEXT_MAX_LEN] = '\0';
    }

    DisplayTextStorage::Sanitize(cfg);
    onDemand3E5Cached = cfg.onDemand3E5;
    wifiAutoOffMinutesCached = cfg.wifiAutoOffMin;
    wifiOnBootCached = cfg.wifiOnBoot;

    radioTextSender->ApplySettings(cfg);
    bool savedOk = displayTextStorage.Save(cfg);
    outApplied = radioTextSender->GetSettingsSnapshot(&outPreview, &outWarmupDone);
    return savedOk;
}

void PopulateTelemetryJson(JsonDocument& doc)
{
    uint32_t totalRx = 0;
    VehicleTelemetrySnapshot tel = vehicleState->GetTelemetrySnapshot(&totalRx);
    DisplayTextSettings cfg = radioTextSender->GetSettingsSnapshot();

    unsigned long nowMs = millis();
    long wifiRemSec = -1;
    if (cfg.wifiAutoOffMin > 0 && wifiApRunning)
    {
        unsigned long limitMs = (unsigned long)cfg.wifiAutoOffMin * 60000UL;
        unsigned long elapsed = nowMs - lastWifiActivityMs;
        wifiRemSec = (elapsed < limitMs) ? (long)((limitMs - elapsed) / 1000UL) : 0;
    }

    doc["canActive"] = (tel.lastCanRxMs > 0 && (nowMs - tel.lastCanRxMs < 3000));
    doc["totalRx"] = totalRx;
    doc["uptimeSec"] = nowMs / 1000UL;
    doc["wifiRemSec"] = wifiRemSec;
    doc["wifiMin"] = cfg.wifiAutoOffMin;
    doc["wifiAp"] = wifiApRunning;
    doc["bleConn"] = (bleServer != nullptr && bleServer->IsConnected());
    doc["tankCap"] = cfg.tankCapacityL;

    if (tel.rpmValid) doc["rpm"] = tel.rpm;
    if (tel.speedValid) doc["speed"] = serialized(String(tel.speedKmh, 1));
    if (tel.coolantValid) doc["coolant"] = tel.coolantTempC;
    if (tel.oilTempValid) doc["oilTemp"] = tel.oilTempC;
    if (tel.externalTempValid) doc["extTemp"] = serialized(String(tel.externalTempC, 1));
    if (tel.mileageValid) doc["mileage"] = serialized(String((float)tel.mileageTenthsKm * 0.1f, 1));
    if (tel.fuelValid)
    {
        doc["fuelPct"] = tel.fuelLevelPct;
        float liters = (float)tel.fuelLevelPct * (float)cfg.tankCapacityL / 100.0f;
        doc["fuelL"] = serialized(String(liters, 1));
    }
    if (tel.oilLevelValid) doc["oilPct"] = tel.oilLevelPct;
    if (tel.instantConsumptionValid) doc["instCons"] = serialized(String(tel.instantConsumptionL100, 1));
    if (tel.rangeValid) doc["range"] = tel.rangeKm;

    doc["ign"] = tel.ignitionOn;
    doc["eng"] = tel.engineRunning;
    doc["chg"] = tel.alternatorCharging;
    doc["rev"] = tel.reverseEngaged;
    doc["eco"] = tel.economyMode;
    doc["dark"] = tel.darkModeActive;
    doc["doors"] = tel.openDoorsMask;
    doc["faultMask"] = tel.activeFaultMask168;

    JsonObject t1 = doc.createNestedObject("trip1");
    t1["valid"] = tel.trip1.valid;
    if (tel.trip1.distanceValid) t1["dist"] = tel.trip1.distanceKm;
    if (tel.trip1.meanConsumptionValid) t1["cons"] = serialized(String(tel.trip1.meanConsumptionL100, 1));
    if (tel.trip1.meanSpeedValid) t1["spd"] = tel.trip1.meanSpeedKmh;

    JsonObject t2 = doc.createNestedObject("trip2");
    t2["valid"] = tel.trip2.valid;
    if (tel.trip2.distanceValid) t2["dist"] = tel.trip2.distanceKm;
    if (tel.trip2.meanConsumptionValid) t2["cons"] = serialized(String(tel.trip2.meanConsumptionL100, 1));
    if (tel.trip2.meanSpeedValid) t2["spd"] = tel.trip2.meanSpeedKmh;
}

void PopulateAlertsJson(JsonDocument& doc)
{
    StoredAlertEntry items[MAX_ALERT_LOG_ENTRIES];
    size_t count = vehicleState->GetAlertLogSnapshot(items);
    JsonArray arr = doc.createNestedArray("alerts");

    for (size_t i = 0; i < count; i++)
    {
        JsonObject obj = arr.createNestedObject();
        obj["src"] = items[i].source;
        char codeHex[12];
        if (items[i].source == ALERT_SOURCE_POPUP_1A1)
        {
            snprintf(codeHex, sizeof(codeHex), "%02X/%02X", items[i].category, items[i].code);
        }
        else
        {
            snprintf(codeHex, sizeof(codeHex), "168#%u", (unsigned int)items[i].code);
        }
        obj["code"] = codeHex;

        const char* desc = CanVehicleState::GetPolishAlertDescription(items[i].source, items[i].category, items[i].code);
        if (desc != nullptr)
        {
            obj["desc"] = desc;
        }
        else
        {
            char fallback[40];
            snprintf(fallback, sizeof(fallback), "Komunikat BSI (0x%02X / 0x%02X)", items[i].category, items[i].code);
            obj["desc"] = fallback;
        }

        obj["count"] = items[i].count;
        if (items[i].mileageTenthsKm != 0xFFFFFFFFUL)
        {
            obj["km"] = serialized(String((float)items[i].mileageTenthsKm * 0.1f, 1));
        }
    }
}

void PopulateSniffJson(JsonDocument& doc)
{
    twai_status_info_t twaiStat = {};
    twai_get_status_info(&twaiStat);

    uint32_t totalRx = 0;
    vehicleState->GetTelemetrySnapshot(&totalRx);

    CanSnifferEntry entries[MAX_SNIFFER_ENTRIES];
    size_t count = vehicleState->GetSnifferSnapshot(entries);
    unsigned long nowMs = millis();

    doc["state"] = (int)twaiStat.state;
    doc["txErr"] = twaiStat.tx_error_counter;
    doc["rxErr"] = twaiStat.rx_error_counter;
    doc["busErr"] = twaiStat.bus_error_count;
    doc["rxMissed"] = twaiStat.rx_missed_count;
    doc["recov"] = CANInterface->GetRecoveryCount();
    doc["totalRx"] = totalRx;

    JsonArray frames = doc.createNestedArray("frames");
    char hexId[6];
    char hexData[25];

    for (size_t i = 0; i < count; i++)
    {
        JsonObject f = frames.createNestedObject();
        snprintf(hexId, sizeof(hexId), "0x%03X", entries[i].canId);
        f["id"] = hexId;
        f["dlc"] = entries[i].dlc;

        size_t pos = 0;
        hexData[0] = '\0';
        for (uint8_t b = 0; b < entries[i].dlc && b < 8; b++)
        {
            pos += snprintf(&hexData[pos], sizeof(hexData) - pos, (b == 0) ? "%02X" : " %02X", entries[i].data[b]);
        }
        f["data"] = hexData;
        f["cnt"] = entries[i].count;
        f["per"] = entries[i].periodMs;
        f["age"] = (uint32_t)(nowMs - entries[i].lastSeenMs);
    }
}

void SendBleJson(const JsonDocument& doc)
{
    if (bleServer == nullptr || !bleServer->IsConnected())
    {
        return;
    }
    String out;
    serializeJson(doc, out);
    bleServer->SendLine(out);
}

void HandlePlainTextBleCommand(const String& rawCmd)
{
    String trimmed = rawCmd;
    trimmed.trim();
    if (trimmed.length() == 0)
    {
        return;
    }

    String upper = trimmed;
    upper.toUpperCase();

    if (upper.startsWith("TEXT "))
    {
        String msg = trimmed.substring(5);
        DisplayTextSettings cfg = radioTextSender->GetSettingsSnapshot();
        cfg.enabled = true;
        cfg.contentSource = DISPLAY_SOURCE_CUSTOM_TEXT;
        strncpy(cfg.text, msg.c_str(), DISPLAY_TEXT_MAX_LEN);
        cfg.text[DISPLAY_TEXT_MAX_LEN] = '\0';
        radioTextSender->ApplySettings(cfg);
        displayTextStorage.Save(cfg);
        bleServer->SendLine("OK TEXT: " + msg);
    }
    else if (upper == "OFF")
    {
        DisplayTextSettings cfg = radioTextSender->GetSettingsSnapshot();
        cfg.enabled = false;
        radioTextSender->ApplySettings(cfg);
        displayTextStorage.Save(cfg);
        bleServer->SendLine("OK OFF");
    }
    else if (upper.startsWith("WARMUP"))
    {
        int target = 80;
        if (upper.length() > 7)
        {
            target = upper.substring(7).toInt();
        }
        DisplayTextSettings cfg = radioTextSender->GetSettingsSnapshot();
        cfg.enabled = true;
        cfg.contentSource = DISPLAY_SOURCE_WARMUP_AUTO;
        cfg.warmupTargetC = (uint8_t)target;
        DisplayTextStorage::Sanitize(cfg);
        radioTextSender->ApplySettings(cfg);
        displayTextStorage.Save(cfg);
        bleServer->SendLine("OK WARMUP " + String(cfg.warmupTargetC) + "C");
    }
    else if (upper.startsWith("BTN "))
    {
        String arg = upper.substring(4);
        arg.trim();
        int btn = 0;
        if (arg == "MENU") btn = CONST_MENU_BUTTON;
        else if (arg == "OK") btn = CONST_OK_BUTTON;
        else if (arg == "ESC") btn = CONST_ESC_BUTTON;
        else if (arg == "MODE") btn = CONST_MODE_BUTTON;
        else if (arg == "DARK") btn = CONST_DARK_BUTTON;
        else if (arg == "TRIP") btn = CONST_TRIP_BUTTON;
        else if (arg == "UP") btn = CONST_UP_ARROW;
        else if (arg == "DOWN") btn = CONST_DOWN_ARROW;
        else if (arg == "LEFT") btn = CONST_LEFT_ARROW;
        else if (arg == "RIGHT") btn = CONST_RIGHT_ARROW;
        else btn = arg.toInt();

        if (btn > 0)
        {
            QueueButtonPress((uint8_t)btn);
            bleServer->SendLine("OK BTN " + String(btn));
        }
    }
    else if (upper == "WIFI ON")
    {
        StartWifiNetwork();
        radioTextSender->ShowTemporaryMessage("WIFI ON", 4000);
        bleServer->SendLine("OK WIFI ON");
    }
    else if (upper == "WIFI OFF")
    {
        StopWifiNetwork();
        radioTextSender->ShowTemporaryMessage("WIFI OFF", 3000);
        bleServer->SendLine("OK WIFI OFF");
    }
}

void ProcessBleCommands()
{
    if (bleServer == nullptr)
    {
        return;
    }

    String cmdLine;
    while (bleServer->PopCommand(cmdLine))
    {
        cmdLine.trim();
        if (cmdLine.length() == 0)
        {
            continue;
        }

        if (cmdLine[0] != '{')
        {
            HandlePlainTextBleCommand(cmdLine);
            continue;
        }

        DynamicJsonDocument req(1024);
        DeserializationError err = deserializeJson(req, cmdLine);
        if (err)
        {
            continue;
        }

        const char* cmd = req["cmd"] | "";

        if (strcmp(cmd, "get_text") == 0)
        {
            String preview;
            bool warmupDone = false;
            DisplayTextSettings cfg = radioTextSender->GetSettingsSnapshot(&preview, &warmupDone);
            DynamicJsonDocument resp(1024);
            resp["type"] = "text";
            PopulateTextSettingsJson(resp, cfg, preview, warmupDone);
            SendBleJson(resp);
        }
        else if (strcmp(cmd, "set_text") == 0)
        {
            DisplayTextSettings applied;
            String preview;
            bool warmupDone = false;
            bool savedOk = ApplyTextSettingsFromJson(req.as<JsonVariantConst>(), applied, preview, warmupDone);
            DynamicJsonDocument resp(1024);
            resp["type"] = "text";
            resp["saved"] = savedOk;
            PopulateTextSettingsJson(resp, applied, preview, warmupDone);
            SendBleJson(resp);
        }
        else if (strcmp(cmd, "btn") == 0)
        {
            int btnId = req["button"] | 0;
            if (btnId > 0)
            {
                QueueButtonPress((uint8_t)btnId);
            }
            DynamicJsonDocument resp(128);
            resp["type"] = "ack";
            resp["ok"] = true;
            SendBleJson(resp);
        }
        else if (strcmp(cmd, "telemetry") == 0)
        {
            DynamicJsonDocument resp(1536);
            resp["type"] = "telemetry";
            PopulateTelemetryJson(resp);
            SendBleJson(resp);
        }
        else if (strcmp(cmd, "trip_reset") == 0)
        {
            int tripNum = req["trip"] | 0;
            QueueTripReset((uint8_t)tripNum);
            DynamicJsonDocument resp(128);
            resp["type"] = "ack";
            resp["ok"] = true;
            resp["trip"] = tripNum;
            SendBleJson(resp);
        }
        else if (strcmp(cmd, "alerts") == 0)
        {
            DynamicJsonDocument resp(3072);
            resp["type"] = "alerts";
            PopulateAlertsJson(resp);
            SendBleJson(resp);
        }
        else if (strcmp(cmd, "alerts_clear") == 0)
        {
            vehicleState->ClearAlerts();
            DynamicJsonDocument resp(256);
            resp["type"] = "alerts";
            resp.createNestedArray("alerts");
            SendBleJson(resp);
        }
        else if (strcmp(cmd, "sniff") == 0)
        {
            DynamicJsonDocument resp(6144);
            resp["type"] = "sniff";
            PopulateSniffJson(resp);
            SendBleJson(resp);
        }
        else if (strcmp(cmd, "sniff_clear") == 0)
        {
            vehicleState->ClearSniffer();
            DynamicJsonDocument resp(128);
            resp["type"] = "ack";
            resp["ok"] = true;
            SendBleJson(resp);
        }
        else if (strcmp(cmd, "wifi_ap") == 0)
        {
            bool wantOn = req["on"] | false;
            if (wantOn)
            {
                StartWifiNetwork();
                radioTextSender->ShowTemporaryMessage("WIFI ON", 3000);
            }
            else
            {
                StopWifiNetwork();
                radioTextSender->ShowTemporaryMessage("WIFI OFF", 3000);
            }
            DynamicJsonDocument resp(192);
            resp["type"] = "ack";
            resp["ok"] = true;
            resp["wifiAp"] = wifiApRunning;
            SendBleJson(resp);
        }
    }
}

void setup()
{
    serialPort = new HwSerAbs(Serial);
    serialPort->begin(SERIAL_BAUD);

    canActionMutex = xSemaphoreCreateMutex();

#ifdef BENCH_SELFTEST
    delay(400);
    CheckBenchCanPinsBeforeInit();
#endif

    CANInterface = new CanMessageSenderEsp32Idf(CAN_RX_PIN, CAN_TX_PIN, false, serialPort);
    CANInterface->Init();

#ifdef BENCH_SELFTEST
    RunBenchCanLoopbackTest();
#endif

    vehicleState = new CanVehicleState();
    radioButtonPacketSender = new CanRadioButtonPacketSender(CANInterface);

    DisplayTextSettings initialTextCfg = displayTextStorage.Load();
    onDemand3E5Cached = initialTextCfg.onDemand3E5;
    wifiAutoOffMinutesCached = initialTextCfg.wifiAutoOffMin;
    wifiOnBootCached = initialTextCfg.wifiOnBoot;

    radioTextSender = new CanRadioTextSender(CANInterface, vehicleState, initialTextCfg);
    if (initialTextCfg.enabled)
    {
        serialPort->print("Loaded saved display config from NVS, src=");
        serialPort->println(initialTextCfg.contentSource, DEC);
    }

    bleServer = new CanBleServer();
    bleServer->Begin(BLE_DEVICE_NAME);
    serialPort->print("BLE started as: ");
    serialPort->println(BLE_DEVICE_NAME);

    webServer = new AsyncWebServer(80);

    AsyncCallbackJsonWebHandler* controlButtonHandler = new AsyncCallbackJsonWebHandler("/rest/button", [](AsyncWebServerRequest* request, JsonVariant& json) {
        TouchWifiActivity();
        int buttonId = json["button"] | 0;
        if (buttonId > 0)
        {
            QueueButtonPress((uint8_t)buttonId);
        }

        AsyncResponseStream* response = request->beginResponseStream("application/json");
        DynamicJsonDocument doc(128);
        doc["success"] = "OK";
        serializeJson(doc, *response);
        request->send(response);
    }, 512);
    webServer->addHandler(controlButtonHandler);

    webServer->on("/rest/text", HTTP_GET, [](AsyncWebServerRequest* request) {
        if (!request->hasParam("bg"))
        {
            TouchWifiActivity();
        }
        String previewAscii;
        bool warmupDone = false;
        DisplayTextSettings cfg = radioTextSender->GetSettingsSnapshot(&previewAscii, &warmupDone);

        AsyncResponseStream* response = request->beginResponseStream("application/json");
        DynamicJsonDocument doc(1024);
        PopulateTextSettingsJson(doc, cfg, previewAscii, warmupDone);
        serializeJson(doc, *response);
        request->send(response);
    });

    AsyncCallbackJsonWebHandler* textPostHandler = new AsyncCallbackJsonWebHandler("/rest/text", [](AsyncWebServerRequest* request, JsonVariant& json) {
        TouchWifiActivity();
        DisplayTextSettings applied;
        String previewAscii;
        bool warmupDone = false;
        bool savedOk = ApplyTextSettingsFromJson(json, applied, previewAscii, warmupDone);

        AsyncResponseStream* response = request->beginResponseStream("application/json");
        DynamicJsonDocument doc(1024);
        doc["success"] = "OK";
        doc["saved"] = savedOk;
        PopulateTextSettingsJson(doc, applied, previewAscii, warmupDone);
        serializeJson(doc, *response);
        request->send(response);
    }, 1024);
    webServer->addHandler(textPostHandler);

    webServer->on("/rest/telemetry", HTTP_GET, [](AsyncWebServerRequest* request) {
        if (!request->hasParam("bg"))
        {
            TouchWifiActivity();
        }
        AsyncResponseStream* response = request->beginResponseStream("application/json");
        DynamicJsonDocument doc(1536);
        PopulateTelemetryJson(doc);
        serializeJson(doc, *response);
        request->send(response);
    });

    AsyncCallbackJsonWebHandler* tripResetHandler = new AsyncCallbackJsonWebHandler("/rest/trip/reset", [](AsyncWebServerRequest* request, JsonVariant& json) {
        TouchWifiActivity();
        int tripNum = json["trip"] | 0;
        QueueTripReset((uint8_t)tripNum);

        AsyncResponseStream* response = request->beginResponseStream("application/json");
        DynamicJsonDocument doc(128);
        doc["success"] = "OK";
        doc["trip"] = tripNum;
        serializeJson(doc, *response);
        request->send(response);
    }, 256);
    webServer->addHandler(tripResetHandler);

    webServer->on("/rest/alerts", HTTP_GET, [](AsyncWebServerRequest* request) {
        TouchWifiActivity();
        AsyncResponseStream* response = request->beginResponseStream("application/json");
        DynamicJsonDocument doc(3072);
        PopulateAlertsJson(doc);
        serializeJson(doc, *response);
        request->send(response);
    });

    webServer->on("/rest/alerts/clear", HTTP_POST, [](AsyncWebServerRequest* request) {
        TouchWifiActivity();
        vehicleState->ClearAlerts();

        AsyncResponseStream* response = request->beginResponseStream("application/json");
        DynamicJsonDocument doc(128);
        doc["success"] = "OK";
        serializeJson(doc, *response);
        request->send(response);
    });

    webServer->on("/rest/can/sniff", HTTP_GET, [](AsyncWebServerRequest* request) {
        if (!request->hasParam("bg"))
        {
            TouchWifiActivity();
        }
        AsyncResponseStream* response = request->beginResponseStream("application/json");
        DynamicJsonDocument doc(6144);
        PopulateSniffJson(doc);
        serializeJson(doc, *response);
        request->send(response);
    });

    webServer->on("/rest/can/sniff/clear", HTTP_POST, [](AsyncWebServerRequest* request) {
        TouchWifiActivity();
        vehicleState->ClearSniffer();

        AsyncResponseStream* response = request->beginResponseStream("application/json");
        DynamicJsonDocument doc(128);
        doc["success"] = "OK";
        serializeJson(doc, *response);
        request->send(response);
    });

    webServer->on("/rest/wifi/sleep", HTTP_POST, [](AsyncWebServerRequest* request) {
        wifiManualSleepRequestMs = millis();
        wifiManualSleepPending = true;

        AsyncResponseStream* response = request->beginResponseStream("application/json");
        DynamicJsonDocument doc(128);
        doc["success"] = "OK";
        serializeJson(doc, *response);
        request->send(response);
    });

    webServer->onNotFound(notFound);
    webServer->on("/index.html", HTTP_GET, [](AsyncWebServerRequest* request) {
        TouchWifiActivity();
        request->send(200, "text/html", index_html);
    });
    webServer->on("/", HTTP_GET, [](AsyncWebServerRequest* request) {
        TouchWifiActivity();
        request->send(200, "text/html", index_html);
    });
    webServer->addHandler(new CaptiveRequestHandler()).setFilter(ON_AP_FILTER);

#ifdef BENCH_SELFTEST
    StartWifiNetwork();
#else
    if (initialTextCfg.wifiOnBoot)
    {
        StartWifiNetwork();
    }
    else
    {
        WiFi.mode(WIFI_OFF);
        serialPort->println("WiFi AP idle on boot (use BLE or hold Seek+ & Seek- 2s for WiFi)");
    }
#endif

    xTaskCreatePinnedToCore(
        CANReadTaskFunction,
        "CANReadTask",
        10000,
        NULL,
        0,
        &CANReadTask,
        1);

    xTaskCreatePinnedToCore(
        CANSendTaskFunction,
        "CANSendTask",
        10000,
        NULL,
        1,
        &CANIgnitionDataTask,
        1);

    esp_task_wdt_init(TASK_WATCHDOG_TIMEOUT, true);
}

void loop()
{
    unsigned long nowMs = millis();

#ifdef WIFI_AP_MODE
    if (wifiApRunning)
    {
        dnsServer.processNextRequest();
    }
#endif

    ProcessBleCommands();

    if (wifiToggleFromStalkPending)
    {
        wifiToggleFromStalkPending = false;
        if (wifiApRunning)
        {
            StopWifiNetwork();
            if (radioTextSender != nullptr)
            {
                radioTextSender->ShowTemporaryMessage("WIFI OFF", 4000);
            }
        }
        else
        {
            StartWifiNetwork();
            if (radioTextSender != nullptr)
            {
                radioTextSender->ShowTemporaryMessage("WIFI ON", 4000);
            }
        }
    }

    if (wifiManualSleepPending && (nowMs - wifiManualSleepRequestMs >= 400))
    {
        wifiManualSleepPending = false;
        StopWifiNetwork();
        if (radioTextSender != nullptr)
        {
            radioTextSender->ShowTemporaryMessage("WIFI OFF", 3000);
        }
    }

#ifdef WIFI_AP_MODE
    uint16_t autoOffMin = wifiAutoOffMinutesCached;
    if (wifiApRunning && autoOffMin > 0)
    {
        unsigned long timeoutMs = (unsigned long)autoOffMin * 60000UL;
        if (nowMs - lastWifiActivityMs >= timeoutMs)
        {
            StopWifiNetwork();
        }
    }
#endif

    if (vehicleState != nullptr)
    {
        VehicleTelemetrySnapshot tel = vehicleState->GetTelemetrySnapshot();
        if (tel.lastCanRxMs > 0)
        {
            bool aliveNow = (nowMs - tel.lastCanRxMs < 1500);
            if (aliveNow)
            {
                if (canBusWasAsleepLong)
                {
                    canBusWasAsleepLong = false;
                    if (wifiOnBootCached)
                    {
                        StartWifiNetwork();
                    }
                }
                everSawCanBusTraffic = true;
            }
            else if (everSawCanBusTraffic && (nowMs - tel.lastCanRxMs >= 15000UL))
            {
                canBusWasAsleepLong = true;
            }
        }
        vehicleState->FlushPendingNvsIfNeeded(nowMs);
    }

#ifdef BENCH_SELFTEST
    if (nowMs - lastBenchReportMs >= 5000)
    {
        lastBenchReportMs = nowMs;
        twai_status_info_t status = {};
        twai_get_status_info(&status);
        serialPort->print("[BENCH] BLE=");
        serialPort->print((bleServer != nullptr && bleServer->IsConnected()) ? 1 : 0, DEC);
        serialPort->print(" WiFiAP=");
        serialPort->print(wifiApRunning ? 1 : 0, DEC);
        serialPort->print(" | CAN TX_OK=");
        serialPort->print((int)benchTxOkCount, DEC);
        serialPort->print(" TX_FAIL=");
        serialPort->print((int)benchTxFailCount, DEC);
        serialPort->print(" RX_OK=");
        serialPort->print((int)benchRxOkCount, DEC);
        serialPort->print(" | bus_err=");
        serialPort->print((int)status.bus_error_count, DEC);
        serialPort->print(" tx_err_cnt=");
        serialPort->println((int)status.tx_error_counter, DEC);
    }
#endif

    vTaskDelay(10 / portTICK_PERIOD_MS);
}
