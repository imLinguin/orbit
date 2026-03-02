#pragma once

#include "include/cef_app.h"


class OrbitApp : public CefApp, public CefBrowserProcessHandler {
public:
    OrbitApp();

    CefRefPtr<CefBrowserProcessHandler> GetBrowserProcessHandler() override {
        return this;
    }

    void OnContextInitialized() override;
    CefRefPtr<CefClient> GetDefaultClient() override;


IMPLEMENT_REFCOUNTING(OrbitApp);
};