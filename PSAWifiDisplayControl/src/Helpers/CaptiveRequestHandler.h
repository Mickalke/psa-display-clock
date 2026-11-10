//CaptiveRequestHandler.h
#pragma once

#ifndef _CaptiveRequestHandler_h
    #define _CaptiveRequestHandler_h

#include <ESPAsyncWebServer.h>

class CaptiveRequestHandler : public AsyncWebHandler {
public:
    CaptiveRequestHandler() {}
    virtual ~CaptiveRequestHandler() {}

    // const is required by ESPAsyncWebServer 3.x (ESP32Async); without it this override is silently ignored
    bool canHandle(AsyncWebServerRequest* request) const override {
        //request->addInterestingHeader("ANY");
        return true;
    }

    void handleRequest(AsyncWebServerRequest* request) override {
        request->redirect("/index.html");
    }
};
#endif