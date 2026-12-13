#pragma once

#ifndef _Config_h
    #define _Config_h

#define TASK_WATCHDOG_TIMEOUT 15

#define WIFI_AP_MODE

#ifdef WIFI_AP_MODE
    #define WIFI_SSID "PSA display AP"
    #define WIFI_PASSWORD "99999999"
#else
    #define WIFI_SSID "Your_WiFI_SSID"
    #define WIFI_PASSWORD "your_password"
#endif

// BLE device name (works simultaneously with 5 GHz Wireless CarPlay)
#define BLE_DEVICE_NAME "Peugeot 207 CAN"

#define SERIAL_BAUD 115200

// Test should be only used outside of the car
//#define TEST_MODE

// Board: NodeMCU-32S (ESP-32S, 38 pin), transceiver: KAmod CAN SN65HVD230 (3.3 V)
// GPIO15 -> TX of the CAN module, GPIO18 -> RX of the CAN module (swap if nothing works)
#define HW_VERSION 14

#if HW_VERSION == 11
    #define CAN_RX_PIN 33
    #define CAN_TX_PIN 32
#elif HW_VERSION == 14
    #define CAN_RX_PIN 18
    #define CAN_TX_PIN 15
#endif

#endif
