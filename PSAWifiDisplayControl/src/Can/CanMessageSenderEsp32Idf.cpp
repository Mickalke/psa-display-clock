#include "CanMessageSenderEsp32Idf.h"
#include "driver/gpio.h"
#include "driver/twai.h"

void CanMessageSenderEsp32Idf::PrintToSerial(uint16_t canId, uint8_t ext, uint8_t sizeOfByteArray, uint8_t *byteArray)
{
    return;
    //
    /*
    if (!(canId == 0x760 || canId == 0x660))
    {
        return;
    }
    //*/
    char tmp[3];

    _serialPort->print(canId, HEX);
    _serialPort->print(",1,");
    _serialPort->print(sizeOfByteArray, DEC);
    _serialPort->print(",");

    for (size_t i = 0; i < sizeOfByteArray; i++)
    {
        snprintf(tmp, 3, "%02X", byteArray[i]);
        if (i != sizeOfByteArray - 1)
        {
            _serialPort->print(tmp);
            _serialPort->print("");
        }
    }
    _serialPort->println(tmp);
}

CanMessageSenderEsp32Idf::CanMessageSenderEsp32Idf(uint8_t rxPin, uint8_t txPin, bool enableThrottling, AbsSer *serialPort)
{
    _serialPort = serialPort;
    _enableThrottling = enableThrottling;
    _prevCanId = 0;

    // TWAI = current name of the ESP32 CAN controller driver (driver/can.h was removed in ESP-IDF 5)
    twai_general_config_t g_config = TWAI_GENERAL_CONFIG_DEFAULT((gpio_num_t)txPin, (gpio_num_t)rxPin, TWAI_MODE_NORMAL);
    g_config.tx_queue_len = 10;
    g_config.rx_queue_len = 10;
    g_config.alerts_enabled = TWAI_ALERT_NONE;
    g_config.intr_flags = ESP_INTR_FLAG_LEVEL1;

    // PSA comfort CAN (CAN2004, radio connector) runs at 125 kbit/s
    twai_timing_config_t t_config = TWAI_TIMING_CONFIG_125KBITS();
    twai_filter_config_t f_config = TWAI_FILTER_CONFIG_ACCEPT_ALL();

    esp_err_t result = twai_driver_install(&g_config, &t_config, &f_config);
    if (result != ESP_OK)
    {
        _serialPort->println("TWAI driver install failed");
    }

    canSemaphore = xSemaphoreCreateMutex();
}

void CanMessageSenderEsp32Idf::Init()
{
    esp_err_t result = twai_start();
    if (result != ESP_OK)
    {
        _serialPort->println("TWAI start failed");
    }
}

uint8_t CanMessageSenderEsp32Idf::SendMessage(uint16_t canId, uint8_t ext, uint8_t sizeOfByteArray, uint8_t *byteArray)
{
    PrintToSerial(canId, ext, sizeOfByteArray, byteArray);

    twai_message_t message = {};
    message.identifier = canId;
    message.flags = TWAI_MSG_FLAG_NONE;
    message.data_length_code = sizeOfByteArray;
    for (int i = 0; i < sizeOfByteArray; i++) {
        message.data[i] = byteArray[i];
    }

    //workaround to avoid weird errors on screen
    if (_enableThrottling)
    {
        unsigned long currentTime = millis();
        if (_prevCanId != canId)
        {
            unsigned long delayFromLastTransmission = currentTime - _prevCanIdTime;
            if (delayFromLastTransmission < 15)
            {
                delay(15 - delayFromLastTransmission);
            }
            _prevCanIdTime = currentTime;
            _prevCanId = canId;
        }
    }

    uint8_t result = -1;

    if (xSemaphoreTake(canSemaphore, portMAX_DELAY) == pdTRUE)
    {
        if (twai_transmit(&message, pdMS_TO_TICKS(10)) == ESP_OK) {
            //_serialPort->println("Message queued for transmission");
            result = 0;
        } else {
            //_serialPort->println("Failed to queue message for transmission");
            //return -1;
            result = -1;
        }
        xSemaphoreGive(canSemaphore);
    }
    return result;
}

void CanMessageSenderEsp32Idf::ReadMessage(uint16_t *canId, uint8_t *len, uint8_t *buf)
{
    twai_message_t message;
    if (twai_receive(&message, pdMS_TO_TICKS(10)) == ESP_OK) {
        if (message.flags == TWAI_MSG_FLAG_NONE || message.flags == TWAI_MSG_FLAG_SS)
        {
            *canId = message.identifier;
            *len = message.data_length_code;
            for (int i = 0; i < message.data_length_code; i++)
            {
                buf[i] = message.data[i];
            }
            PrintToSerial(*canId, 0, *len, buf);
        }
    } else {
        //printf("Failed to receive message\n");
        return;
    }
}
