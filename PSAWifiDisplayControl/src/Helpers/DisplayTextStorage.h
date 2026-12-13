#pragma once

#ifndef _DisplayTextStorage_h
#define _DisplayTextStorage_h

#include <Arduino.h>
#include <Preferences.h>
#include "../../Config.h"

static const size_t DISPLAY_TEXT_MAX_LEN = 64;

enum DisplayTextMode : uint8_t
{
    DISPLAY_TEXT_MODE_RDS_CLEAN = 0,
    DISPLAY_TEXT_MODE_RDS_FM1   = 1,
    DISPLAY_TEXT_MODE_RADIOTEXT = 2
};

enum DisplayContentSource : uint8_t
{
    DISPLAY_SOURCE_CUSTOM_TEXT  = 0,
    DISPLAY_SOURCE_WARMUP_AUTO  = 1,
    DISPLAY_SOURCE_COOLANT_TEMP = 2,
    DISPLAY_SOURCE_FUEL_LITERS  = 3,
    DISPLAY_SOURCE_RPM          = 4,
    DISPLAY_SOURCE_SPEED_KMH    = 5,
    DISPLAY_SOURCE_OIL_TEMP     = 6
};

struct DisplayTextSettings
{
    bool enabled;
    bool scroll;
    uint8_t mode;
    uint8_t contentSource;
    uint8_t warmupTargetC;
    uint8_t tankCapacityL;
    uint16_t scrollIntervalMs;
    uint16_t wifiAutoOffMin;
    bool wifiOnBoot;
    bool onDemand3E5;
    char text[DISPLAY_TEXT_MAX_LEN + 1];
};

class DisplayTextStorage
{
    static constexpr const char* NVS_NAMESPACE = "psatext";

public:
    static DisplayTextSettings MakeDefaults()
    {
        DisplayTextSettings cfg = {};
        cfg.enabled = false;
        cfg.scroll = true;
        cfg.mode = DISPLAY_TEXT_MODE_RDS_FM1;
        cfg.contentSource = DISPLAY_SOURCE_CUSTOM_TEXT;
        cfg.warmupTargetC = 80;
        cfg.tankCapacityL = 50;
        cfg.scrollIntervalMs = 400;
        cfg.wifiAutoOffMin = 3;
        cfg.wifiOnBoot = false;
        cfg.onDemand3E5 = true;
        strncpy(cfg.text, "PEUGEOT 207", DISPLAY_TEXT_MAX_LEN);
        cfg.text[DISPLAY_TEXT_MAX_LEN] = '\0';
        return cfg;
    }

    static void Sanitize(DisplayTextSettings& cfg)
    {
        if (cfg.mode > DISPLAY_TEXT_MODE_RADIOTEXT)
        {
            cfg.mode = DISPLAY_TEXT_MODE_RDS_FM1;
        }
        if (cfg.contentSource > DISPLAY_SOURCE_OIL_TEMP)
        {
            cfg.contentSource = DISPLAY_SOURCE_CUSTOM_TEXT;
        }
        if (cfg.warmupTargetC < 60)
        {
            cfg.warmupTargetC = 60;
        }
        else if (cfg.warmupTargetC > 95)
        {
            cfg.warmupTargetC = 95;
        }
        if (cfg.tankCapacityL < 30)
        {
            cfg.tankCapacityL = 30;
        }
        else if (cfg.tankCapacityL > 90)
        {
            cfg.tankCapacityL = 90;
        }
        if (cfg.scrollIntervalMs < 150)
        {
            cfg.scrollIntervalMs = 150;
        }
        else if (cfg.scrollIntervalMs > 2000)
        {
            cfg.scrollIntervalMs = 2000;
        }
        if (cfg.wifiAutoOffMin > 60)
        {
            cfg.wifiAutoOffMin = 60;
        }
        cfg.text[DISPLAY_TEXT_MAX_LEN] = '\0';
    }

    DisplayTextSettings Load()
    {
        DisplayTextSettings cfg = MakeDefaults();
        Preferences prefs;
        if (prefs.begin(NVS_NAMESPACE, true))
        {
            cfg.enabled = prefs.getBool("enabled", cfg.enabled);
            cfg.scroll = prefs.getBool("scroll", cfg.scroll);
            cfg.mode = prefs.getUChar("mode", cfg.mode);
            cfg.contentSource = prefs.getUChar("src", cfg.contentSource);
            cfg.warmupTargetC = prefs.getUChar("warmup", cfg.warmupTargetC);
            cfg.tankCapacityL = prefs.getUChar("tank", cfg.tankCapacityL);
            cfg.scrollIntervalMs = prefs.getUShort("speed", cfg.scrollIntervalMs);
            cfg.wifiAutoOffMin = prefs.getUShort("wifimin", cfg.wifiAutoOffMin);
            cfg.wifiOnBoot = prefs.getBool("wifiboot", cfg.wifiOnBoot);
            cfg.onDemand3E5 = prefs.getBool("ondem3e5", cfg.onDemand3E5);

            String savedText = prefs.getString("text", cfg.text);
            strncpy(cfg.text, savedText.c_str(), DISPLAY_TEXT_MAX_LEN);
            cfg.text[DISPLAY_TEXT_MAX_LEN] = '\0';

            prefs.end();
        }
        Sanitize(cfg);
        return cfg;
    }

    bool Save(DisplayTextSettings cfg)
    {
        Sanitize(cfg);
        Preferences prefs;
        if (!prefs.begin(NVS_NAMESPACE, false))
        {
            return false;
        }

        prefs.putBool("enabled", cfg.enabled);
        prefs.putBool("scroll", cfg.scroll);
        prefs.putUChar("mode", cfg.mode);
        prefs.putUChar("src", cfg.contentSource);
        prefs.putUChar("warmup", cfg.warmupTargetC);
        prefs.putUChar("tank", cfg.tankCapacityL);
        prefs.putUShort("speed", cfg.scrollIntervalMs);
        prefs.putUShort("wifimin", cfg.wifiAutoOffMin);
        prefs.putBool("wifiboot", cfg.wifiOnBoot);
        prefs.putBool("ondem3e5", cfg.onDemand3E5);
        prefs.putString("text", cfg.text);
        prefs.end();
        return true;
    }
};

#endif
