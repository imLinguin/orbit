#include <iostream>

#include "orbit_handler.h"
#include "common/ipc.h"

OrbitHandler* g_instance = nullptr;

OrbitHandler::OrbitHandler() {
    DCHECK(!g_instance);
    sock = create_socket("/tmp/orbit_cef.sock");
    connect_socket(sock, "/tmp/orbit_vulkan_layer.sock");
    g_instance = this;
}

OrbitHandler::~OrbitHandler() {
    close_socket(sock);
}

OrbitHandler *OrbitHandler::GetInstance() {
    return g_instance;
}

void OrbitHandler::GetViewRect(CefRefPtr<CefBrowser> browser, CefRect &rect) {
    // TODO: Handle the rect size properly
    rect.Set(0,0, 2048,2048);
}

void OrbitHandler::OnAcceleratedPaint(CefRefPtr<CefBrowser> browser, PaintElementType type, const RectList &dirtyRects, const CefAcceleratedPaintInfo &info) {
    // TODO: Send planes to overlay
    // https://github.com/NVIDIA/open-GPU-kernel-modules/discussions/243
    // https://github.com/chromiumembedded/cef/issues/3953#issuecomment-3014720213
    // https://github.com/CCBlueX/LiquidBounce/issues/7106
    // https://github.com/chromiumembedded/cef/issues/3687
    // https://gitlab.com/blaztinn/dma-buf-texture-sharing/-/tree/master?ref_type=heads

}

void OrbitHandler::OnPaint(CefRefPtr<CefBrowser> browser, PaintElementType type, const RectList &dirtyRects, const void *buffer, int width, int height) {

}
