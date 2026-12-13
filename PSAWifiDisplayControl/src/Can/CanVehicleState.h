#pragma once

#ifndef _CanVehicleState_h
#define _CanVehicleState_h

#include <Arduino.h>
#include <Preferences.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

static const size_t MAX_ALERT_LOG_ENTRIES = 16;
static const size_t MAX_SNIFFER_ENTRIES = 48;

enum AlertSourceType : uint8_t
{
    ALERT_SOURCE_POPUP_1A1 = 1,
    ALERT_SOURCE_FAULT_168 = 2
};

struct StoredAlertEntry
{
    uint8_t source;
    uint8_t category;
    uint8_t code;
    uint8_t reserved;
    uint32_t mileageTenthsKm;
    uint16_t count;
    uint16_t pad;
};

struct TripMeterData
{
    bool valid;
    uint8_t meanSpeedKmh;
    bool meanSpeedValid;
    uint16_t distanceKm;
    bool distanceValid;
    float meanConsumptionL100;
    bool meanConsumptionValid;
};

struct VehicleTelemetrySnapshot
{
    bool hasFastBsi0B6;
    bool hasSlowBsi0F6;
    bool hasGauges161;
    bool hasTripGen221;

    uint16_t rpm;
    bool rpmValid;
    float speedKmh;
    bool speedValid;

    int16_t coolantTempC;
    bool coolantValid;
    int16_t oilTempC;
    bool oilTempValid;
    float externalTempC;
    bool externalTempValid;

    uint32_t mileageTenthsKm;
    bool mileageValid;

    uint8_t fuelLevelPct;
    bool fuelValid;
    uint8_t oilLevelPct;
    bool oilLevelValid;

    bool ignitionOn;
    bool engineRunning;
    bool alternatorCharging;
    bool reverseEngaged;
    bool economyMode;
    bool nightLighting;
    bool darkModeActive;
    uint8_t openDoorsMask;

    float instantConsumptionL100;
    bool instantConsumptionValid;
    uint16_t rangeKm;
    bool rangeValid;

    TripMeterData trip1;
    TripMeterData trip2;

    uint32_t activeFaultMask168;
    uint8_t lastEmf167[8];
    bool hasEmf167;
    unsigned long lastCanRxMs;
};

struct CanSnifferEntry
{
    uint16_t canId;
    uint8_t dlc;
    uint8_t data[8];
    uint32_t count;
    uint16_t periodMs;
    unsigned long lastSeenMs;
    bool used;
};

class CanVehicleState
{
    static constexpr const char* ALERTS_NVS_NS = "psaalerts";

    SemaphoreHandle_t _mutex;
    VehicleTelemetrySnapshot _telemetry;

    StoredAlertEntry _alerts[MAX_ALERT_LOG_ENTRIES];
    size_t _alertCount;
    bool _alertsDirtyNvs;
    unsigned long _lastNvsFlushMs;

    uint8_t _lastPopupCat;
    uint8_t _lastPopupCode;
    bool _popupCurrentlyShown;
    uint32_t _prevFaultMask168;

    CanSnifferEntry _sniffer[MAX_SNIFFER_ENTRIES];
    uint32_t _totalRxFrames;

    void LoadAlertsFromNvs()
    {
        _alertCount = 0;
        memset(_alerts, 0, sizeof(_alerts));

        Preferences prefs;
        if (prefs.begin(ALERTS_NVS_NS, true))
        {
            uint8_t count = prefs.getUChar("cnt", 0);
            if (count > 0 && count <= MAX_ALERT_LOG_ENTRIES)
            {
                size_t expectedBytes = (size_t)count * sizeof(StoredAlertEntry);
                if (prefs.getBytesLength("items") == expectedBytes)
                {
                    prefs.getBytes("items", _alerts, expectedBytes);
                    _alertCount = count;
                }
            }
            prefs.end();
        }
    }

    void SaveAlertsToNvs(const StoredAlertEntry* snapshot, size_t count)
    {
        Preferences prefs;
        if (prefs.begin(ALERTS_NVS_NS, false))
        {
            prefs.putUChar("cnt", (uint8_t)count);
            if (count > 0)
            {
                prefs.putBytes("items", snapshot, count * sizeof(StoredAlertEntry));
            }
            else
            {
                prefs.remove("items");
            }
            prefs.end();
        }
    }

    static bool ShouldIgnorePopupForLog(uint8_t category, uint8_t code)
    {
        if (code == 0xFF)
        {
            return true;
        }
        if (category == 0x80)
        {
            // Ignore routine status / non-fault check messages
            if (code == 0x00 || code == 0x61 || code == 0x62 || code == 0xD2 ||
                code == 0xD3 || code == 0xF0 || code == 0xF1 || code == 0xF7 ||
                code == 0xF8 || code == 0xF9)
            {
                return true;
            }
        }
        else if (category == 0x81)
        {
            // Ignore routine auto-wiper / auto-lights / auto-lock toggles
            if (code >= 0x2F && code <= 0x38)
            {
                return true;
            }
        }
        return false;
    }

    void RecordAlertLocked(uint8_t source, uint8_t category, uint8_t code)
    {
        uint32_t currentMileage = _telemetry.mileageValid ? _telemetry.mileageTenthsKm : 0xFFFFFFFFUL;

        // If newest entry is identical, bump counter and mileage instead of duplicating
        if (_alertCount > 0 &&
            _alerts[0].source == source &&
            _alerts[0].category == category &&
            _alerts[0].code == code)
        {
            if (_alerts[0].count < 65535)
            {
                _alerts[0].count++;
            }
            if (currentMileage != 0xFFFFFFFFUL)
            {
                _alerts[0].mileageTenthsKm = currentMileage;
            }
            _alertsDirtyNvs = true;
            return;
        }

        // Shift entries down (index 0 is newest)
        size_t newCount = (_alertCount < MAX_ALERT_LOG_ENTRIES) ? (_alertCount + 1) : MAX_ALERT_LOG_ENTRIES;
        for (size_t i = newCount - 1; i > 0; i--)
        {
            _alerts[i] = _alerts[i - 1];
        }

        _alerts[0].source = source;
        _alerts[0].category = category;
        _alerts[0].code = code;
        _alerts[0].reserved = 0;
        _alerts[0].mileageTenthsKm = currentMileage;
        _alerts[0].count = 1;
        _alerts[0].pad = 0;

        _alertCount = newCount;
        _alertsDirtyNvs = true;
    }

    void UpdateSnifferLocked(uint16_t canId, uint8_t len, const uint8_t* buf, unsigned long nowMs)
    {
        uint8_t copyLen = (len > 8) ? 8 : len;
        int freeSlot = -1;
        int oldestSlot = 0;
        unsigned long oldestMs = ULONG_MAX;

        for (size_t i = 0; i < MAX_SNIFFER_ENTRIES; i++)
        {
            if (_sniffer[i].used)
            {
                if (_sniffer[i].canId == canId)
                {
                    unsigned long delta = nowMs - _sniffer[i].lastSeenMs;
                    if (delta > 0 && delta < 60000UL)
                    {
                        _sniffer[i].periodMs = (uint16_t)delta;
                    }
                    _sniffer[i].dlc = copyLen;
                    memcpy(_sniffer[i].data, buf, copyLen);
                    _sniffer[i].count++;
                    _sniffer[i].lastSeenMs = nowMs;
                    return;
                }
                if (_sniffer[i].lastSeenMs < oldestMs)
                {
                    oldestMs = _sniffer[i].lastSeenMs;
                    oldestSlot = (int)i;
                }
            }
            else if (freeSlot < 0)
            {
                freeSlot = (int)i;
            }
        }

        int slot = (freeSlot >= 0) ? freeSlot : oldestSlot;
        _sniffer[slot].used = true;
        _sniffer[slot].canId = canId;
        _sniffer[slot].dlc = copyLen;
        memset(_sniffer[slot].data, 0, 8);
        memcpy(_sniffer[slot].data, buf, copyLen);
        _sniffer[slot].count = 1;
        _sniffer[slot].periodMs = 0;
        _sniffer[slot].lastSeenMs = nowMs;
    }

    static void DecodeTripMeterFrame(const uint8_t* buf, uint8_t len, TripMeterData& out)
    {
        if (len < 5)
        {
            return;
        }
        out.valid = true;

        if (buf[0] != 0xFF)
        {
            out.meanSpeedKmh = buf[0];
            out.meanSpeedValid = true;
        }
        else
        {
            out.meanSpeedValid = false;
        }

        uint16_t rawDist = ((uint16_t)buf[1] << 8) | buf[2];
        if (rawDist != 0xFFFF)
        {
            out.distanceKm = rawDist;
            out.distanceValid = true;
        }
        else
        {
            out.distanceValid = false;
        }

        uint16_t rawCons = ((uint16_t)buf[3] << 8) | buf[4];
        if (rawCons != 0xFFFF)
        {
            out.meanConsumptionL100 = (float)rawCons * 0.1f;
            out.meanConsumptionValid = true;
        }
        else
        {
            out.meanConsumptionValid = false;
        }
    }

    uint32_t ExtractFaultMask168(const uint8_t* buf, uint8_t len) const
    {
        if (len < 7)
        {
            return 0;
        }
        uint32_t mask = 0;
        if (buf[0] & 0x80) mask |= (1UL << 0);  // Coolant temp alert
        if (buf[0] & 0x40) mask |= (1UL << 1);  // Oil temp alert
        if (buf[0] & 0x20) mask |= (1UL << 2);  // Coolant level alert
        if (buf[0] & 0x10) mask |= (1UL << 3);  // Oil level alert
        if (buf[0] & 0x08) mask |= (1UL << 4);  // Oil pressure alert
        if (buf[0] & 0x04) mask |= (1UL << 5);  // Brake fluid alert
        if (buf[1] & 0x10) mask |= (1UL << 6);  // Particle filter fault
        if (buf[3] & 0x20) mask |= (1UL << 7);  // ABS fault
        if (buf[3] & 0x10) mask |= (1UL << 8);  // ESP/ASR fault
        if (buf[3] & 0x08) mask |= (1UL << 9);  // Gearbox fault
        if (buf[3] & 0x04) mask |= (1UL << 10); // Brakes fault
        if (buf[3] & 0x02) mask |= (1UL << 11); // EOBD fault
        if (buf[3] & 0x01) mask |= (1UL << 12); // Water in diesel filter
        if (buf[4] & 0x20) mask |= (1UL << 13); // Airbag / seatbelt fault
        if (buf[4] & 0x10) mask |= (1UL << 14); // Pollution / engine fault
        if (buf[4] & 0x04) mask |= (1UL << 15); // Battery charge fault
        if (buf[4] & 0x02) mask |= (1UL << 16); // Alternator fault
        if (buf[5] & 0x04) mask |= (1UL << 17); // Turn indicator bulb fault
        if (buf[5] & 0x01) mask |= (1UL << 18); // Engine fault
        if (buf[6] & 0x20) mask |= (1UL << 19); // Power steering fault
        return mask;
    }

public:
    CanVehicleState()
        : _alertCount(0),
          _alertsDirtyNvs(false),
          _lastNvsFlushMs(0),
          _lastPopupCat(0),
          _lastPopupCode(0xFF),
          _popupCurrentlyShown(false),
          _prevFaultMask168(0),
          _totalRxFrames(0)
    {
        _mutex = xSemaphoreCreateMutex();
        memset(&_telemetry, 0, sizeof(_telemetry));
        memset(_sniffer, 0, sizeof(_sniffer));
        LoadAlertsFromNvs();
    }

    void ProcessFrame(uint16_t canId, uint8_t len, const uint8_t* buf, unsigned long nowMs)
    {
        if (xSemaphoreTake(_mutex, pdMS_TO_TICKS(5)) != pdTRUE)
        {
            return;
        }

        _totalRxFrames++;
        _telemetry.lastCanRxMs = nowMs;
        UpdateSnifferLocked(canId, len, buf, nowMs);

        switch (canId)
        {
            case 0x036:
            {
                if (len >= 4)
                {
                    _telemetry.economyMode = (buf[2] & 0x80) != 0;
                    _telemetry.nightLighting = (buf[3] & 0x20) != 0;
                    _telemetry.darkModeActive = (buf[3] & 0x10) != 0;
                }
                break;
            }
            case 0x0B6:
            {
                if (len >= 4)
                {
                    _telemetry.hasFastBsi0B6 = true;
                    uint16_t rawRpm = ((uint16_t)buf[0] << 8) | buf[1];
                    if (rawRpm != 0xFFFF)
                    {
                        _telemetry.rpm = rawRpm / 8;
                        _telemetry.rpmValid = true;
                    }
                    else
                    {
                        _telemetry.rpmValid = false;
                    }

                    uint16_t rawSpeed = ((uint16_t)buf[2] << 8) | buf[3];
                    if (rawSpeed != 0xFFFF)
                    {
                        _telemetry.speedKmh = (float)rawSpeed * 0.01f;
                        _telemetry.speedValid = true;
                    }
                    else
                    {
                        _telemetry.speedValid = false;
                    }
                }
                break;
            }
            case 0x0F6:
            {
                if (len >= 8)
                {
                    _telemetry.hasSlowBsi0F6 = true;
                    uint8_t mainStat = (buf[0] >> 3) & 0x03;
                    uint8_t ptStat = buf[0] & 0x03;

                    _telemetry.ignitionOn = (mainStat == 1 || mainStat == 2);
                    _telemetry.alternatorCharging = (buf[0] & 0x04) != 0;
                    _telemetry.engineRunning = (ptStat == 2);

                    if (buf[1] != 0xFF)
                    {
                        _telemetry.coolantTempC = (int16_t)buf[1] - 40;
                        _telemetry.coolantValid = true;
                    }
                    else
                    {
                        _telemetry.coolantValid = false;
                    }

                    uint32_t rawMileage = ((uint32_t)buf[2] << 16) | ((uint32_t)buf[3] << 8) | buf[4];
                    if (rawMileage != 0xFFFFFFUL)
                    {
                        _telemetry.mileageTenthsKm = rawMileage;
                        _telemetry.mileageValid = true;
                    }
                    else
                    {
                        _telemetry.mileageValid = false;
                    }

                    if (buf[5] != 0xFF)
                    {
                        _telemetry.externalTempC = (float)buf[5] * 0.5f - 40.0f;
                        _telemetry.externalTempValid = true;
                    }
                    else
                    {
                        _telemetry.externalTempValid = false;
                    }

                    _telemetry.reverseEngaged = (buf[7] & 0x80) != 0;
                }
                break;
            }
            case 0x161:
            {
                if (len >= 7)
                {
                    _telemetry.hasGauges161 = true;
                    if (buf[2] != 0xFF)
                    {
                        _telemetry.oilTempC = (int16_t)buf[2] - 40;
                        _telemetry.oilTempValid = true;
                    }
                    else
                    {
                        _telemetry.oilTempValid = false;
                    }

                    if (buf[3] <= 100)
                    {
                        _telemetry.fuelLevelPct = buf[3];
                        _telemetry.fuelValid = true;
                    }
                    else
                    {
                        _telemetry.fuelValid = false;
                    }

                    if (buf[6] <= 100)
                    {
                        _telemetry.oilLevelPct = buf[6];
                        _telemetry.oilLevelValid = true;
                    }
                    else
                    {
                        _telemetry.oilLevelValid = false;
                    }
                }
                break;
            }
            case 0x167:
            {
                if (len >= 8)
                {
                    memcpy(_telemetry.lastEmf167, buf, 8);
                    _telemetry.hasEmf167 = true;
                }
                break;
            }
            case 0x168:
            {
                uint32_t mask = ExtractFaultMask168(buf, len);
                uint32_t newlySet = mask & (~_prevFaultMask168);
                _prevFaultMask168 = mask;
                _telemetry.activeFaultMask168 = mask;

                if (newlySet != 0)
                {
                    for (uint8_t bit = 0; bit < 20; bit++)
                    {
                        if (newlySet & (1UL << bit))
                        {
                            RecordAlertLocked(ALERT_SOURCE_FAULT_168, 0, bit);
                        }
                    }
                }
                break;
            }
            case 0x1A1:
            {
                if (len >= 2)
                {
                    bool show = (buf[0] & 0x80) != 0;
                    uint8_t cat = buf[0];
                    uint8_t msgId = buf[1];

                    if (show)
                    {
                        if (!_popupCurrentlyShown || _lastPopupCat != cat || _lastPopupCode != msgId)
                        {
                            _popupCurrentlyShown = true;
                            _lastPopupCat = cat;
                            _lastPopupCode = msgId;
                            if (!ShouldIgnorePopupForLog(cat, msgId))
                            {
                                RecordAlertLocked(ALERT_SOURCE_POPUP_1A1, cat, msgId);
                            }
                        }
                    }
                    else
                    {
                        _popupCurrentlyShown = false;
                    }
                }
                break;
            }
            case 0x220:
            {
                if (len >= 1)
                {
                    _telemetry.openDoorsMask = buf[0] & 0xFC;
                }
                break;
            }
            case 0x221:
            {
                if (len >= 5)
                {
                    _telemetry.hasTripGen221 = true;
                    uint16_t rawInst = ((uint16_t)buf[1] << 8) | buf[2];
                    if (rawInst != 0xFFFF)
                    {
                        _telemetry.instantConsumptionL100 = (float)rawInst * 0.1f;
                        _telemetry.instantConsumptionValid = true;
                    }
                    else
                    {
                        _telemetry.instantConsumptionValid = false;
                    }

                    uint16_t rawRange = ((uint16_t)buf[3] << 8) | buf[4];
                    if (rawRange != 0xFFFF)
                    {
                        _telemetry.rangeKm = rawRange;
                        _telemetry.rangeValid = true;
                    }
                    else
                    {
                        _telemetry.rangeValid = false;
                    }
                }
                break;
            }
            case 0x2A1:
            {
                DecodeTripMeterFrame(buf, len, _telemetry.trip1);
                break;
            }
            case 0x261:
            {
                DecodeTripMeterFrame(buf, len, _telemetry.trip2);
                break;
            }
            default:
                break;
        }

        xSemaphoreGive(_mutex);
    }

    // Flushes pending alert log changes to NVS at most once every 3 seconds from main loop
    void FlushPendingNvsIfNeeded(unsigned long nowMs)
    {
        if (nowMs - _lastNvsFlushMs < 3000)
        {
            return;
        }

        StoredAlertEntry snapshot[MAX_ALERT_LOG_ENTRIES];
        size_t count = 0;
        bool shouldSave = false;

        if (xSemaphoreTake(_mutex, pdMS_TO_TICKS(10)) == pdTRUE)
        {
            if (_alertsDirtyNvs)
            {
                count = _alertCount;
                memcpy(snapshot, _alerts, count * sizeof(StoredAlertEntry));
                _alertsDirtyNvs = false;
                _lastNvsFlushMs = nowMs;
                shouldSave = true;
            }
            xSemaphoreGive(_mutex);
        }

        if (shouldSave)
        {
            SaveAlertsToNvs(snapshot, count);
        }
    }

    VehicleTelemetrySnapshot GetTelemetrySnapshot(uint32_t* outTotalRxFrames = nullptr)
    {
        VehicleTelemetrySnapshot copy = {};
        if (xSemaphoreTake(_mutex, portMAX_DELAY) == pdTRUE)
        {
            copy = _telemetry;
            if (outTotalRxFrames != nullptr)
            {
                *outTotalRxFrames = _totalRxFrames;
            }
            xSemaphoreGive(_mutex);
        }
        return copy;
    }

    size_t GetAlertLogSnapshot(StoredAlertEntry outEntries[MAX_ALERT_LOG_ENTRIES])
    {
        size_t count = 0;
        if (xSemaphoreTake(_mutex, portMAX_DELAY) == pdTRUE)
        {
            count = _alertCount;
            memcpy(outEntries, _alerts, count * sizeof(StoredAlertEntry));
            xSemaphoreGive(_mutex);
        }
        return count;
    }

    void ClearAlerts()
    {
        if (xSemaphoreTake(_mutex, portMAX_DELAY) == pdTRUE)
        {
            _alertCount = 0;
            memset(_alerts, 0, sizeof(_alerts));
            _alertsDirtyNvs = false;
            xSemaphoreGive(_mutex);
        }
        SaveAlertsToNvs(nullptr, 0);
    }

    size_t GetSnifferSnapshot(CanSnifferEntry outEntries[MAX_SNIFFER_ENTRIES])
    {
        size_t count = 0;
        if (xSemaphoreTake(_mutex, portMAX_DELAY) == pdTRUE)
        {
            for (size_t i = 0; i < MAX_SNIFFER_ENTRIES; i++)
            {
                if (_sniffer[i].used)
                {
                    outEntries[count++] = _sniffer[i];
                }
            }
            xSemaphoreGive(_mutex);
        }

        // Sort ascending by CAN ID for clean display
        for (size_t i = 0; i < count; i++)
        {
            for (size_t j = i + 1; j < count; j++)
            {
                if (outEntries[j].canId < outEntries[i].canId)
                {
                    CanSnifferEntry tmp = outEntries[i];
                    outEntries[i] = outEntries[j];
                    outEntries[j] = tmp;
                }
            }
        }
        return count;
    }

    void ClearSniffer()
    {
        if (xSemaphoreTake(_mutex, portMAX_DELAY) == pdTRUE)
        {
            memset(_sniffer, 0, sizeof(_sniffer));
            xSemaphoreGive(_mutex);
        }
    }

    static const char* GetPolishAlertDescription(uint8_t source, uint8_t category, uint8_t code)
    {
        if (source == ALERT_SOURCE_FAULT_168)
        {
            switch (code)
            {
                case 0:  return "Przegrzanie płynu chłodzącego (STOP)";
                case 1:  return "Przegrzanie oleju silnikowego";
                case 2:  return "Niski poziom płynu chłodzącego";
                case 3:  return "Niski poziom oleju silnikowego";
                case 4:  return "Brak ciśnienia oleju silnikowego (STOP)";
                case 5:  return "Niski poziom płynu hamulcowego";
                case 6:  return "Usterka filtra cząstek stałych (FAP)";
                case 7:  return "Usterka układu ABS";
                case 8:  return "Usterka układu ESP / ASR";
                case 9:  return "Usterka skrzyni biegów";
                case 10: return "Usterka układu hamulcowego";
                case 11: return "Błąd sterownika silnika (EOBD)";
                case 12: return "Woda w filtrze paliwa (Diesel)";
                case 13: return "Usterka poduszek powietrznych / napinaczy pasów";
                case 14: return "Usterka układu oczyszczania spalin (Antipollution)";
                case 15: return "Błąd ładowania akumulatora";
                case 16: return "Usterka alternatora";
                case 17: return "Usterka żarówki kierunkowskazu";
                case 18: return "Usterka silnika — wymagana naprawa";
                case 19: return "Usterka wspomagania kierownicy";
                default: return "Flaga błędu BSI (0x168)";
            }
        }

        if (category == 0x80)
        {
            switch (code)
            {
                case 0x01: return "Za wysoka temp. silnika — zatrzymaj pojazd!";
                case 0x02: return "Za wysoka temp. oleju silnikowego";
                case 0x03: return "Uzupełnij poziom płynu chłodzącego";
                case 0x04: return "Uzupełnij poziom oleju silnikowego";
                case 0x05: return "Brak ciśnienia oleju — zatrzymaj pojazd!";
                case 0x08: return "Usterka układu hamulcowego";
                case 0x0B:
                case 0xDE: return "Otwarte drzwi / bagażnik / maska podczas ruchu";
                case 0x0D: return "Przebita opona";
                case 0x0F: return "Ryzyko zapchania filtra FAP";
                case 0x13:
                case 0x6D: return "Usterka wspomagania kierownicy";
                case 0x67: return "Zużyte klocki hamulcowe";
                case 0x68: return "Usterka hamulca postojowego";
                case 0x6A: return "Usterka układu ABS";
                case 0x6B: return "Usterka układu ESP / ASR";
                case 0x6E:
                case 0x7A: return "Usterka skrzyni biegów";
                case 0x6F: return "Usterka tempomatu";
                case 0x73: return "Usterka czujnika zmierzchu";
                case 0x74:
                case 0xA0: return "Przepalona żarówka światła pozycyjnego";
                case 0x78: return "Usterka poduszek powietrznych lub pasów";
                case 0x7D: return "Woda w filtrze paliwa (Diesel)";
                case 0x7E:
                case 0x7F: return "Usterka silnika / Antipollution fault";
                case 0x81: return "Niski poziom dodatku filtra FAP";
                case 0x83: return "Błąd immobilizera elektronicznego";
                case 0x88: return "Usterka czujników parkowania";
                case 0x8A: return "Błąd ładowania akumulatora lub zasilania";
                case 0x8D:
                case 0xE8: return "Zbyt niskie ciśnienie w oponach";
                case 0x9A: return "Przepalona żarówka świateł mijania";
                case 0x9B: return "Przepalona żarówka świateł drogowych";
                case 0x9C: return "Przepalona żarówka światła STOP";
                case 0x9D: return "Przepalona żarówka przeciwmgielna";
                case 0x9E: return "Przepalona żarówka kierunkowskazu";
                case 0x9F: return "Przepalona żarówka światła cofania";
                case 0xD8: return "Ryzyko oblodzenia (Risk of ice)";
                case 0xD9: return "Zaciągnięty hamulec ręczny";
                case 0xDF: return "Niski poziom płynu do spryskiwaczy";
                case 0xE0: return "Rezerwa paliwa";
                case 0xE1: return "Odcięty obwód paliwowy";
                case 0xE3: return "Słaba bateria w pilocie kluczyka";
                default:   return nullptr;
            }
        }
        else if (category == 0x82)
        {
            switch (code)
            {
                case 0x09: return "Układ ESP wyłączony";
                case 0x20: return "Tryb Economy Mode aktywny";
                case 0x2E: return "Usterka silnika — zatrzymaj pojazd!";
                default:   return nullptr;
            }
        }
        return nullptr;
    }
};

#endif
