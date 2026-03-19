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
    // https://github.com/NVIDIA/open-GPU-kernel-modules/discussions/243
    // https://github.com/chromiumembedded/cef/issues/3953#issuecomment-3014720213
    // https://github.com/CCBlueX/LiquidBounce/issues/7106
    // https://github.com/chromiumembedded/cef/issues/3687
    // https://gitlab.com/blaztinn/dma-buf-texture-sharing/-/tree/master?ref_type=heads

    static int fds[4];
    for (int i = 0; i < info.plane_count; i++) {
        fds[i] = info.planes[i].fd;
        std::cout << "fds[" << i << "] = " << fds[i] << std::endl;
    }
    static cef_paint paint_info{};
    paint_info.format = info.format;
    paint_info.modifier = info.modifier;
    paint_info.plane_count = info.plane_count;
    for (int i = 0; i < info.plane_count; i++) {
        paint_info.planes[i].offset = info.planes[i].offset;
        paint_info.planes[i].size = info.planes[i].size;
        paint_info.planes[i].stride = info.planes[i].stride;
    }

    if (!write_fds(sock, info.plane_count, fds, sizeof(paint_info), &paint_info)) {
        std::cerr << "Failed to send paint info " << sock << " " << errno << std::endl;
    }
}

void OrbitHandler::OnPaint(CefRefPtr<CefBrowser> browser, PaintElementType type, const RectList &dirtyRects, const void *buffer, int width, int height) {
    std::cerr << "OnPaint was called, is GPU acceleration available?!?" << std::endl;
}
