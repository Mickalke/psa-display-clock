#pragma once

#ifndef _CanBleServer_h
#define _CanBleServer_h

#include <Arduino.h>
#include <NimBLEDevice.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

static constexpr const char* BLE_NUS_SERVICE_UUID = "6E400001-B5A3-F393-E0A9-E50E24DCCA9E";
static constexpr const char* BLE_NUS_RX_CHAR_UUID = "6E400002-B5A3-F393-E0A9-E50E24DCCA9E";
static constexpr const char* BLE_NUS_TX_CHAR_UUID = "6E400003-B5A3-F393-E0A9-E50E24DCCA9E";

static const size_t BLE_CMD_MAX_LEN = 512;
static const size_t BLE_CMD_QUEUE_SIZE = 6;

class CanBleServer : public NimBLEServerCallbacks, public NimBLECharacteristicCallbacks
{
    NimBLEServer* _server;
    NimBLECharacteristic* _txChar;
    NimBLECharacteristic* _rxChar;

    SemaphoreHandle_t _mutex;
    volatile bool _connected;
    volatile uint16_t _peerMtu;

    char _rxAccum[BLE_CMD_MAX_LEN + 1];
    size_t _rxAccumLen;

    char _cmdQueue[BLE_CMD_QUEUE_SIZE][BLE_CMD_MAX_LEN + 1];
    size_t _queueHead;
    size_t _queueTail;
    size_t _queueCount;

    void PushLineLocked(const char* line, size_t len)
    {
        if (len == 0)
        {
            return;
        }
        if (_queueCount >= BLE_CMD_QUEUE_SIZE)
        {
            _queueHead = (_queueHead + 1) % BLE_CMD_QUEUE_SIZE;
            _queueCount--;
        }
        size_t copyLen = (len > BLE_CMD_MAX_LEN) ? BLE_CMD_MAX_LEN : len;
        memcpy(_cmdQueue[_queueTail], line, copyLen);
        _cmdQueue[_queueTail][copyLen] = '\0';
        _queueTail = (_queueTail + 1) % BLE_CMD_QUEUE_SIZE;
        _queueCount++;
    }

public:
    CanBleServer()
        : _server(nullptr),
          _txChar(nullptr),
          _rxChar(nullptr),
          _connected(false),
          _peerMtu(23),
          _rxAccumLen(0),
          _queueHead(0),
          _queueTail(0),
          _queueCount(0)
    {
        _mutex = xSemaphoreCreateMutex();
        memset(_rxAccum, 0, sizeof(_rxAccum));
        memset(_cmdQueue, 0, sizeof(_cmdQueue));
    }

    void Begin(const char* deviceName)
    {
        NimBLEDevice::init(deviceName);
        NimBLEDevice::setMTU(247);
        NimBLEDevice::setPower(ESP_PWR_LVL_P9);

        _server = NimBLEDevice::createServer();
        _server->setCallbacks(this);

        NimBLEService* service = _server->createService(BLE_NUS_SERVICE_UUID);

        _txChar = service->createCharacteristic(
            BLE_NUS_TX_CHAR_UUID,
            NIMBLE_PROPERTY::NOTIFY
        );

        _rxChar = service->createCharacteristic(
            BLE_NUS_RX_CHAR_UUID,
            NIMBLE_PROPERTY::WRITE | NIMBLE_PROPERTY::WRITE_NR
        );
        _rxChar->setCallbacks(this);

        service->start();

        NimBLEAdvertising* adv = NimBLEDevice::getAdvertising();
        adv->addServiceUUID(BLE_NUS_SERVICE_UUID);
        adv->setScanResponse(true);
        adv->start();
    }

    bool IsConnected() const
    {
        return _connected;
    }

    void onConnect(NimBLEServer* pServer, ble_gap_conn_desc* desc) override
    {
        _connected = true;
        _peerMtu = pServer->getPeerMTU(desc->conn_handle);
        if (_peerMtu < 23)
        {
            _peerMtu = 23;
        }
    }

    void onDisconnect(NimBLEServer* pServer) override
    {
        _connected = false;
        _peerMtu = 23;

        if (xSemaphoreTake(_mutex, pdMS_TO_TICKS(10)) == pdTRUE)
        {
            _rxAccumLen = 0;
            _rxAccum[0] = '\0';
            xSemaphoreGive(_mutex);
        }

        NimBLEDevice::startAdvertising();
    }

    void onMTUChange(uint16_t MTU, ble_gap_conn_desc* desc) override
    {
        (void)desc;
        if (MTU >= 23)
        {
            _peerMtu = MTU;
        }
    }

    void onWrite(NimBLECharacteristic* pCharacteristic) override
    {
        std::string val = pCharacteristic->getValue();
        if (val.empty())
        {
            return;
        }

        if (xSemaphoreTake(_mutex, pdMS_TO_TICKS(20)) != pdTRUE)
        {
            return;
        }

        for (size_t i = 0; i < val.size(); i++)
        {
            char c = val[i];
            if (c == '\r')
            {
                continue;
            }
            if (c == '\n')
            {
                _rxAccum[_rxAccumLen] = '\0';
                PushLineLocked(_rxAccum, _rxAccumLen);
                _rxAccumLen = 0;
            }
            else if (_rxAccumLen < BLE_CMD_MAX_LEN)
            {
                _rxAccum[_rxAccumLen++] = c;
            }
        }

        // Also accept complete single-write text commands without trailing newline (e.g. from nRF Connect)
        if (_rxAccumLen > 0 && _rxAccum[0] != '{')
        {
            _rxAccum[_rxAccumLen] = '\0';
            PushLineLocked(_rxAccum, _rxAccumLen);
            _rxAccumLen = 0;
        }

        xSemaphoreGive(_mutex);
    }

    bool PopCommand(String& outCmd)
    {
        bool found = false;
        if (xSemaphoreTake(_mutex, pdMS_TO_TICKS(5)) == pdTRUE)
        {
            if (_queueCount > 0)
            {
                outCmd = String(_cmdQueue[_queueHead]);
                _queueHead = (_queueHead + 1) % BLE_CMD_QUEUE_SIZE;
                _queueCount--;
                found = true;
            }
            xSemaphoreGive(_mutex);
        }
        return found;
    }

    void SendLine(const String& payload)
    {
        if (!_connected || _txChar == nullptr)
        {
            return;
        }

        String framed = payload;
        if (!framed.endsWith("\n"))
        {
            framed += "\n";
        }

        uint16_t mtu = _peerMtu;
        size_t maxChunk = (mtu > 23) ? (size_t)(mtu - 3) : 20;
        if (maxChunk > 180)
        {
            maxChunk = 180;
        }

        const uint8_t* data = reinterpret_cast<const uint8_t*>(framed.c_str());
        size_t total = framed.length();
        size_t offset = 0;

        while (offset < total && _connected)
        {
            size_t len = total - offset;
            if (len > maxChunk)
            {
                len = maxChunk;
            }
            _txChar->setValue(data + offset, len);
            _txChar->notify();
            offset += len;

            if (offset < total)
            {
                vTaskDelay(10 / portTICK_PERIOD_MS);
            }
        }
    }
};

#endif
