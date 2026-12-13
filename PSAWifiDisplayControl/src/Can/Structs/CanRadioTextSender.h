#pragma once

#ifndef _CanRadioTextSender_h
#define _CanRadioTextSender_h

#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include "../ICanMessageSender.h"
#include "../CanVehicleState.h"
#include "../../Helpers/DisplayTextStorage.h"

// PSA AEE2004 Comfort CAN radio and display text identifiers
static const uint16_t CAN_ID_RADIO_STATUS    = 0x165;
static const uint16_t CAN_ID_RADIO_TUNER     = 0x225;
static const uint16_t CAN_ID_RADIO_RDS_INFO  = 0x265;
static const uint16_t CAN_ID_RADIO_RDS_NAME  = 0x2A5;
static const uint16_t CAN_ID_RADIO_TEXT_DATA = 0x0A4;
static const uint16_t CAN_ID_RADIO_TEXT_FC   = 0x09F;

class CanRadioTextSender
{
    ICanMessageSender* _canSender;
    CanVehicleState* _vehicleState;
    SemaphoreHandle_t _mutex;

    DisplayTextSettings _settings;
    char _normalized[DISPLAY_TEXT_MAX_LEN + 1];
    size_t _normalizedLen;

    char _scrollLoop[DISPLAY_TEXT_MAX_LEN + 4];
    size_t _scrollLoopLen;
    size_t _scrollOffset;
    uint8_t _startHoldTicks;

    bool _warmupCompleted;
    bool _wasRadioActive;
    bool _busWasSilent;
    char _lastLiveRendered[9];

    bool _overlayActive;
    char _overlayText8[9];
    unsigned long _overlayEndMs;

    bool _dirty;
    uint8_t _disableBurstRemaining;

    unsigned long _lastStatus165Ms;
    unsigned long _lastRdsRefreshMs;
    unsigned long _lastScrollStepMs;
    unsigned long _lastLiveSampleMs;
    unsigned long _lastRadioTextTriggerMs;

    // ISO-TP 0x0A4 -> 0x09F state
    uint8_t _isoTpAppPayload[68];
    bool _isoTpWaitFc;
    bool _isoTpSendingCf;
    uint8_t _isoTpNextSeq;
    uint8_t _isoTpStMinMs;
    unsigned long _isoTpLastFrameMs;

    static char FoldAsciiChar(char c)
    {
        if (c >= 'a' && c <= 'z')
        {
            return (char)(c - 'a' + 'A');
        }
        if (c >= 0x20 && c <= 0x5F)
        {
            return c;
        }
        if (c == '|' || c == '~')
        {
            return '-';
        }
        return ' ';
    }

    static size_t NormalizeTextForEmf(const char* src, char* dst, size_t maxChars)
    {
        size_t outIdx = 0;
        const uint8_t* p = reinterpret_cast<const uint8_t*>(src);

        while (*p != 0 && outIdx < maxChars)
        {
            uint8_t b0 = *p;
            if (b0 < 0x80)
            {
                if (b0 != '\r' && b0 != '\n')
                {
                    dst[outIdx++] = FoldAsciiChar((char)b0);
                }
                p++;
            }
            else if ((b0 == 0xC3 || b0 == 0xC4 || b0 == 0xC5) && p[1] != 0)
            {
                uint8_t b1 = p[1];
                char mapped = ' ';

                if (b0 == 0xC3 && (b1 == 0x93 || b1 == 0xB3))
                {
                    mapped = 'O';
                }
                else if (b0 == 0xC4)
                {
                    if (b1 == 0x84 || b1 == 0x85) mapped = 'A';
                    else if (b1 == 0x86 || b1 == 0x87) mapped = 'C';
                    else if (b1 == 0x98 || b1 == 0x99) mapped = 'E';
                }
                else if (b0 == 0xC5)
                {
                    if (b1 == 0x81 || b1 == 0x82) mapped = 'L';
                    else if (b1 == 0x83 || b1 == 0x84) mapped = 'N';
                    else if (b1 == 0x9A || b1 == 0x9B) mapped = 'S';
                    else if (b1 == 0xB9 || b1 == 0xBA) mapped = 'Z';
                    else if (b1 == 0xBB || b1 == 0xBC) mapped = 'Z';
                }

                dst[outIdx++] = mapped;
                p += 2;
            }
            else if (b0 == 0xE2 && p[1] == 0x80 && (p[2] == 0x93 || p[2] == 0x94))
            {
                dst[outIdx++] = '-';
                p += 3;
            }
            else
            {
                p++;
                while ((*p & 0xC0) == 0x80)
                {
                    p++;
                }
                dst[outIdx++] = ' ';
            }
        }

        dst[outIdx] = '\0';
        return outIdx;
    }

    void UpdateIsoTpPayloadLocked(const char* asciiStr, size_t len)
    {
        memset(_isoTpAppPayload, ' ', sizeof(_isoTpAppPayload));
        _isoTpAppPayload[0] = 0x10; // RADIO_TEXT_TYPE = 1 (RadioText)
        _isoTpAppPayload[1] = (uint8_t)((len > 64) ? 64 : len);
        _isoTpAppPayload[2] = 0x00;
        _isoTpAppPayload[3] = 0x00;
        for (size_t i = 0; i < len && i < 64; i++)
        {
            _isoTpAppPayload[4 + i] = (uint8_t)asciiStr[i];
        }
    }

    void RebuildBuffersLocked()
    {
        _normalizedLen = NormalizeTextForEmf(_settings.text, _normalized, DISPLAY_TEXT_MAX_LEN);

        memcpy(_scrollLoop, _normalized, _normalizedLen);
        _scrollLoopLen = _normalizedLen;
        if (_normalizedLen > 8)
        {
            _scrollLoop[_scrollLoopLen++] = ' ';
            _scrollLoop[_scrollLoopLen++] = ' ';
            _scrollLoop[_scrollLoopLen++] = ' ';
        }
        _scrollLoop[_scrollLoopLen] = '\0';

        _scrollOffset = 0;
        _startHoldTicks = 1;

        UpdateIsoTpPayloadLocked(_normalized, _normalizedLen);
        _isoTpWaitFc = false;
        _isoTpSendingCf = false;
    }

    static void PadTo8Chars(const char* src, char out8[9])
    {
        memset(out8, ' ', 8);
        out8[8] = '\0';
        for (size_t i = 0; i < 8 && src[i] != '\0'; i++)
        {
            out8[i] = src[i];
        }
    }

    bool EvaluateLiveContentLocked(const VehicleTelemetrySnapshot& tel, char out8[9])
    {
        char buf[16] = { 0 };

        switch (_settings.contentSource)
        {
            case DISPLAY_SOURCE_WARMUP_AUTO:
            {
                if (tel.coolantValid)
                {
                    if (!_warmupCompleted && tel.coolantTempC >= (int16_t)_settings.warmupTargetC)
                    {
                        _warmupCompleted = true;
                    }
                    else if (_warmupCompleted && tel.coolantTempC <= (int16_t)_settings.warmupTargetC - 4)
                    {
                        _warmupCompleted = false;
                    }

                    if (_warmupCompleted)
                    {
                        return false; // Release EMF-A back to trip computer once engine is warm
                    }
                    snprintf(buf, sizeof(buf), "WODA%3dC", (int)tel.coolantTempC);
                }
                else
                {
                    snprintf(buf, sizeof(buf), "WODA --C");
                }
                PadTo8Chars(buf, out8);
                return true;
            }
            case DISPLAY_SOURCE_COOLANT_TEMP:
            {
                if (tel.coolantValid)
                {
                    snprintf(buf, sizeof(buf), "WODA%3dC", (int)tel.coolantTempC);
                }
                else
                {
                    snprintf(buf, sizeof(buf), "WODA --C");
                }
                PadTo8Chars(buf, out8);
                return true;
            }
            case DISPLAY_SOURCE_FUEL_LITERS:
            {
                if (tel.fuelValid)
                {
                    float liters = (float)tel.fuelLevelPct * (float)_settings.tankCapacityL / 100.0f;
                    snprintf(buf, sizeof(buf), "BAK%4.1fL", liters);
                }
                else
                {
                    snprintf(buf, sizeof(buf), "BAK --L");
                }
                PadTo8Chars(buf, out8);
                return true;
            }
            case DISPLAY_SOURCE_RPM:
            {
                if (tel.rpmValid)
                {
                    snprintf(buf, sizeof(buf), "%4u RPM", (unsigned int)tel.rpm);
                }
                else
                {
                    snprintf(buf, sizeof(buf), " -- RPM");
                }
                PadTo8Chars(buf, out8);
                return true;
            }
            case DISPLAY_SOURCE_SPEED_KMH:
            {
                if (tel.speedValid)
                {
                    int spd = (int)(tel.speedKmh + 0.5f);
                    snprintf(buf, sizeof(buf), "%3d KM/H", spd);
                }
                else
                {
                    snprintf(buf, sizeof(buf), " -- KM/H");
                }
                PadTo8Chars(buf, out8);
                return true;
            }
            case DISPLAY_SOURCE_OIL_TEMP:
            {
                if (tel.oilTempValid)
                {
                    snprintf(buf, sizeof(buf), "OLEJ%3dC", (int)tel.oilTempC);
                }
                else
                {
                    snprintf(buf, sizeof(buf), "OLEJ --C");
                }
                PadTo8Chars(buf, out8);
                return true;
            }
            default:
                return true;
        }
    }

    void BuildCurrent8CharWindowLocked(uint8_t outRds[8]) const
    {
        if (_overlayActive)
        {
            memcpy(outRds, _overlayText8, 8);
            return;
        }

        if (_settings.contentSource != DISPLAY_SOURCE_CUSTOM_TEXT)
        {
            memcpy(outRds, _lastLiveRendered, 8);
            return;
        }

        memset(outRds, ' ', 8);
        if (_normalizedLen == 0)
        {
            return;
        }

        if (!_settings.scroll || _normalizedLen <= 8)
        {
            size_t count = (_normalizedLen < 8) ? _normalizedLen : 8;
            memcpy(outRds, _normalized, count);
            return;
        }

        for (size_t i = 0; i < 8; i++)
        {
            size_t idx = (_scrollOffset + i) % _scrollLoopLen;
            outRds[i] = (uint8_t)_scrollLoop[idx];
        }
    }

    void SendStatus165(bool radioOn)
    {
        uint8_t payload[4] = { 0x00, 0x00, 0x00, 0x00 };
        if (radioOn)
        {
            payload[0] = 0x80; // POWER = 1
            payload[1] = 0x80; // TUN_SRC = 1
            payload[2] = 0x10; // SRC_SEL = 1 (Tuner)
            payload[3] = 0x00;
        }
        _canSender->SendMessage(CAN_ID_RADIO_STATUS, 0, 4, payload);
    }

    void SendTunerAndRdsInfo(uint8_t mode)
    {
        uint8_t bandByte = (mode == DISPLAY_TEXT_MODE_RDS_CLEAN) ? 0x00 : 0x10;
        uint8_t tunerPayload[5] = { 0x00, 0x00, bandByte, 0x03, 0xE8 };
        _canSender->SendMessage(CAN_ID_RADIO_TUNER, 0, 5, tunerPayload);

        uint8_t rdsInfoPayload[4] = { 0xA0, 0x00, 0x00, 0x00 };
        _canSender->SendMessage(CAN_ID_RADIO_RDS_INFO, 0, 4, rdsInfoPayload);
    }

    void BuildIsoTpFirstFrameLocked(unsigned long nowMs, uint8_t firstFrame[8])
    {
        firstFrame[0] = 0x10;
        firstFrame[1] = 0x44;
        firstFrame[2] = _isoTpAppPayload[0];
        firstFrame[3] = _isoTpAppPayload[1];
        firstFrame[4] = _isoTpAppPayload[2];
        firstFrame[5] = _isoTpAppPayload[3];
        firstFrame[6] = _isoTpAppPayload[4];
        firstFrame[7] = _isoTpAppPayload[5];
        _isoTpWaitFc = true;
        _isoTpSendingCf = false;
        _isoTpNextSeq = 1;
        _isoTpLastFrameMs = nowMs;
    }

public:
    CanRadioTextSender(ICanMessageSender* canSender, CanVehicleState* vehicleState, const DisplayTextSettings& initialSettings)
        : _canSender(canSender),
          _vehicleState(vehicleState),
          _normalizedLen(0),
          _scrollLoopLen(0),
          _scrollOffset(0),
          _startHoldTicks(1),
          _warmupCompleted(false),
          _wasRadioActive(false),
          _busWasSilent(true),
          _overlayActive(false),
          _overlayEndMs(0),
          _dirty(initialSettings.enabled),
          _disableBurstRemaining(0),
          _lastStatus165Ms(0),
          _lastRdsRefreshMs(0),
          _lastScrollStepMs(0),
          _lastLiveSampleMs(0),
          _lastRadioTextTriggerMs(0),
          _isoTpWaitFc(false),
          _isoTpSendingCf(false),
          _isoTpNextSeq(1),
          _isoTpStMinMs(15),
          _isoTpLastFrameMs(0)
    {
        _mutex = xSemaphoreCreateMutex();
        memset(_lastLiveRendered, ' ', 8);
        _lastLiveRendered[8] = '\0';
        memset(_overlayText8, ' ', 8);
        _overlayText8[8] = '\0';

        _settings = initialSettings;
        DisplayTextStorage::Sanitize(_settings);
        RebuildBuffersLocked();
    }

    void ApplySettings(const DisplayTextSettings& newSettings)
    {
        if (xSemaphoreTake(_mutex, portMAX_DELAY) == pdTRUE)
        {
            _settings = newSettings;
            DisplayTextStorage::Sanitize(_settings);
            _warmupCompleted = false;
            RebuildBuffersLocked();

            if (_settings.enabled)
            {
                _disableBurstRemaining = 0;
                _dirty = true;
            }
            else if (_wasRadioActive && !_overlayActive)
            {
                _disableBurstRemaining = 6;
                _dirty = false;
            }

            xSemaphoreGive(_mutex);
        }
    }

    void ShowTemporaryMessage(const char* asciiMsg, uint16_t durationMs = 4000)
    {
        char normalizedTmp[9] = { 0 };
        NormalizeTextForEmf(asciiMsg, normalizedTmp, 8);

        if (xSemaphoreTake(_mutex, portMAX_DELAY) == pdTRUE)
        {
            PadTo8Chars(normalizedTmp, _overlayText8);
            _overlayActive = true;
            _overlayEndMs = millis() + durationMs;
            _disableBurstRemaining = 0;
            _dirty = true;
            xSemaphoreGive(_mutex);
        }
    }

    void NotifyBusRecovered()
    {
        if (xSemaphoreTake(_mutex, pdMS_TO_TICKS(10)) == pdTRUE)
        {
            if (_settings.enabled || _overlayActive)
            {
                _dirty = true;
            }
            xSemaphoreGive(_mutex);
        }
    }

    DisplayTextSettings GetSettingsSnapshot(String* outPreviewAscii = nullptr, bool* outWarmupDone = nullptr)
    {
        DisplayTextSettings copy = {};
        if (xSemaphoreTake(_mutex, portMAX_DELAY) == pdTRUE)
        {
            copy = _settings;
            if (outPreviewAscii != nullptr)
            {
                if (_overlayActive)
                {
                    *outPreviewAscii = String(_overlayText8);
                }
                else if (_settings.contentSource != DISPLAY_SOURCE_CUSTOM_TEXT)
                {
                    *outPreviewAscii = String(_lastLiveRendered);
                }
                else
                {
                    *outPreviewAscii = String(_normalized);
                }
            }
            if (outWarmupDone != nullptr)
            {
                *outWarmupDone = _warmupCompleted;
            }
            xSemaphoreGive(_mutex);
        }
        return copy;
    }

    void HandleCanFrame(uint16_t canId, uint8_t len, const uint8_t* buf)
    {
        if (canId != CAN_ID_RADIO_TEXT_FC || len < 3)
        {
            return;
        }

        if ((buf[0] & 0xF0) == 0x30 && (buf[0] & 0x0F) == 0x00)
        {
            if (xSemaphoreTake(_mutex, pdMS_TO_TICKS(5)) == pdTRUE)
            {
                if (_isoTpWaitFc && (_settings.enabled || _overlayActive))
                {
                    uint8_t stMin = buf[2];
                    if (stMin > 127)
                    {
                        stMin = 15;
                    }
                    _isoTpStMinMs = (stMin < 12) ? 12 : stMin;
                    _isoTpWaitFc = false;
                    _isoTpSendingCf = true;
                    _isoTpNextSeq = 1;
                    _isoTpLastFrameMs = millis();
                }
                xSemaphoreGive(_mutex);
            }
        }
    }

    void Process(unsigned long nowMs)
    {
        VehicleTelemetrySnapshot tel = {};
        if (_vehicleState != nullptr)
        {
            tel = _vehicleState->GetTelemetrySnapshot();
        }

        #if !defined(TEST_MODE) && !defined(BENCH_SELFTEST)
        bool busAwake = (tel.lastCanRxMs > 0 && (nowMs - tel.lastCanRxMs < 2500));
        #else
        bool busAwake = true;
        #endif

        bool sendOffFrame = false;
        bool send165 = false;
        bool sendTunerInfo = false;
        bool send2A5 = false;
        uint8_t mode = DISPLAY_TEXT_MODE_RDS_FM1;
        uint8_t rdsBytes[8] = { ' ', ' ', ' ', ' ', ' ', ' ', ' ', ' ' };

        bool sendIsoTpCf = false;
        uint8_t cfFrame[8] = { 0 };
        uint8_t cfLen = 8;
        bool triggerIsoTpFf = false;
        uint8_t ffFrame[8] = { 0 };

        if (xSemaphoreTake(_mutex, pdMS_TO_TICKS(10)) != pdTRUE)
        {
            return;
        }

        if (!busAwake)
        {
            _busWasSilent = true;
            _isoTpWaitFc = false;
            _isoTpSendingCf = false;
            xSemaphoreGive(_mutex);
            return;
        }

        if (_busWasSilent)
        {
            _busWasSilent = false;
            if (_settings.enabled || _overlayActive)
            {
                _dirty = true;
            }
        }

        // Expire temporary notification if finished
        if (_overlayActive && (long)(nowMs - _overlayEndMs) >= 0)
        {
            _overlayActive = false;
            _dirty = true;
        }

        bool shouldTransmitRadio = false;
        if (_overlayActive)
        {
            shouldTransmitRadio = true;
        }
        else if (_settings.enabled)
        {
            if (_settings.contentSource == DISPLAY_SOURCE_CUSTOM_TEXT)
            {
                shouldTransmitRadio = true;
            }
            else
            {
                char liveBuf[9];
                shouldTransmitRadio = EvaluateLiveContentLocked(tel, liveBuf);
                if (shouldTransmitRadio && memcmp(liveBuf, _lastLiveRendered, 8) != 0)
                {
                    memcpy(_lastLiveRendered, liveBuf, 9);
                    UpdateIsoTpPayloadLocked(_lastLiveRendered, 8);
                    if (nowMs - _lastLiveSampleMs >= 250)
                    {
                        _lastLiveSampleMs = nowMs;
                        send2A5 = true;
                    }
                }
            }
        }

        if (!shouldTransmitRadio)
        {
            if (_wasRadioActive)
            {
                _wasRadioActive = false;
                _disableBurstRemaining = 6;
            }

            if (_disableBurstRemaining > 0 && (nowMs - _lastStatus165Ms >= 95))
            {
                _lastStatus165Ms = nowMs;
                _disableBurstRemaining--;
                sendOffFrame = true;
            }
            xSemaphoreGive(_mutex);

            if (sendOffFrame)
            {
                SendStatus165(false);
            }
            return;
        }

        _wasRadioActive = true;
        _disableBurstRemaining = 0;
        mode = _settings.mode;

        if (_dirty)
        {
            _dirty = false;
            _lastStatus165Ms = nowMs;
            _lastRdsRefreshMs = nowMs;
            _lastScrollStepMs = nowMs;
            _lastRadioTextTriggerMs = nowMs;

            send165 = true;
            sendTunerInfo = true;
            send2A5 = true;
            BuildCurrent8CharWindowLocked(rdsBytes);

            if (mode == DISPLAY_TEXT_MODE_RADIOTEXT)
            {
                if (_overlayActive)
                {
                    UpdateIsoTpPayloadLocked(_overlayText8, 8);
                }
                else if (_settings.contentSource == DISPLAY_SOURCE_CUSTOM_TEXT)
                {
                    UpdateIsoTpPayloadLocked(_normalized, _normalizedLen);
                }
                triggerIsoTpFf = true;
            }
        }
        else
        {
            if (nowMs - _lastStatus165Ms >= 95)
            {
                _lastStatus165Ms = nowMs;
                send165 = true;
            }

            if (!_overlayActive &&
                _settings.contentSource == DISPLAY_SOURCE_CUSTOM_TEXT &&
                _settings.scroll &&
                _normalizedLen > 8 &&
                (nowMs - _lastScrollStepMs >= _settings.scrollIntervalMs))
            {
                _lastScrollStepMs = nowMs;
                if (_startHoldTicks > 0)
                {
                    _startHoldTicks--;
                }
                else
                {
                    _scrollOffset = (_scrollOffset + 1) % _scrollLoopLen;
                    if (_scrollOffset == 0)
                    {
                        _startHoldTicks = 1;
                    }
                }
                send2A5 = true;
                BuildCurrent8CharWindowLocked(rdsBytes);
            }

            if (nowMs - _lastRdsRefreshMs >= 450)
            {
                _lastRdsRefreshMs = nowMs;
                sendTunerInfo = true;
                send2A5 = true;
                BuildCurrent8CharWindowLocked(rdsBytes);
            }
            else if (send2A5)
            {
                BuildCurrent8CharWindowLocked(rdsBytes);
            }

            if (_isoTpWaitFc && (nowMs - _isoTpLastFrameMs > 500))
            {
                _isoTpWaitFc = false;
            }

            if (_isoTpSendingCf && (nowMs - _isoTpLastFrameMs >= _isoTpStMinMs))
            {
                _isoTpLastFrameMs = nowMs;
                size_t offset = 2 + (size_t)(_isoTpNextSeq - 1) * 7;
                size_t appOffset = 4 + offset;

                cfFrame[0] = (uint8_t)(0x20 | (_isoTpNextSeq & 0x0F));
                memset(&cfFrame[1], ' ', 7);

                size_t remaining = (appOffset < sizeof(_isoTpAppPayload)) ? (sizeof(_isoTpAppPayload) - appOffset) : 0;
                size_t copyCount = (remaining < 7) ? remaining : 7;
                if (copyCount > 0)
                {
                    memcpy(&cfFrame[1], &_isoTpAppPayload[appOffset], copyCount);
                }

                cfLen = (_isoTpNextSeq == 9) ? 7 : 8;
                sendIsoTpCf = true;

                _isoTpNextSeq++;
                if (_isoTpNextSeq > 9)
                {
                    _isoTpSendingCf = false;
                }
            }
            else if (mode == DISPLAY_TEXT_MODE_RADIOTEXT && !_isoTpWaitFc && !_isoTpSendingCf && (nowMs - _lastRadioTextTriggerMs >= 4000))
            {
                _lastRadioTextTriggerMs = nowMs;
                triggerIsoTpFf = true;
            }
        }

        if (triggerIsoTpFf)
        {
            BuildIsoTpFirstFrameLocked(nowMs, ffFrame);
        }

        xSemaphoreGive(_mutex);

        if (send165)
        {
            SendStatus165(true);
        }
        if (sendTunerInfo)
        {
            SendTunerAndRdsInfo(mode);
        }
        if (send2A5)
        {
            _canSender->SendMessage(CAN_ID_RADIO_RDS_NAME, 0, 8, rdsBytes);
        }
        if (triggerIsoTpFf)
        {
            _canSender->SendMessage(CAN_ID_RADIO_TEXT_DATA, 0, 8, ffFrame);
        }
        if (sendIsoTpCf)
        {
            _canSender->SendMessage(CAN_ID_RADIO_TEXT_DATA, 0, cfLen, cfFrame);
        }
    }
};

#endif
