#include "orbit_handler.h"

OrbitHandler* g_instance = nullptr;

OrbitHandler::OrbitHandler() {
    DCHECK(!g_instance);
    g_instance = this;
}

OrbitHandler *OrbitHandler::GetInstance() {
    return g_instance;
}

void OrbitHandler::GetViewRect(CefRefPtr<CefBrowser> browser, CefRect &rect) {
    // TODO: Handle the rect size properly
    rect.Set(0,0, 1,1);
}

void OrbitHandler::OnAcceleratedPaint(CefRefPtr<CefBrowser> browser, PaintElementType type, const RectList &dirtyRects, const CefAcceleratedPaintInfo &info) {

}

void OrbitHandler::OnPaint(CefRefPtr<CefBrowser> browser, PaintElementType type, const RectList &dirtyRects, const void *buffer, int width, int height) {

}
