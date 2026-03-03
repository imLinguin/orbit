#pragma once

#include "include/cef_client.h"

class OrbitHandler : public CefClient, public CefDisplayHandler, public CefLifeSpanHandler, public CefRenderHandler {

    int sock = -1;

public:
    OrbitHandler();
    ~OrbitHandler();
    static OrbitHandler *GetInstance();

    CefRefPtr<CefDisplayHandler> GetDisplayHandler() override { return this; }
    CefRefPtr<CefLifeSpanHandler> GetLifeSpanHandler() override { return this; }
    CefRefPtr<CefRenderHandler> GetRenderHandler() override { return this; }


    void GetViewRect(CefRefPtr<CefBrowser> browser, CefRect &rect) override;


    void OnPaint(CefRefPtr<CefBrowser> browser,
                 PaintElementType type,
                 const RectList &dirtyRects,
                 const void *buffer,
                 int width,
                 int height) override;


    void OnAcceleratedPaint(CefRefPtr<CefBrowser> browser,
                            PaintElementType type,
                            const RectList &dirtyRects,
                            const CefAcceleratedPaintInfo &info) override;


    IMPLEMENT_REFCOUNTING(OrbitHandler);
};
