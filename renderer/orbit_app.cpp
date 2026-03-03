#include <string>
#include "orbit_app.h"
#include "orbit_handler.h"

#include "include/cef_browser.h"
#include "include/wrapper/cef_helpers.h"


OrbitApp::OrbitApp() = default;

void OrbitApp::OnContextInitialized() {
    CEF_REQUIRE_UI_THREAD();

    CefRefPtr<OrbitHandler> handler(new OrbitHandler);

    std::string url = "https://google.com";
    CefBrowserSettings browserSettings;
    CefWindowInfo windowInfo;
    windowInfo.shared_texture_enabled = 1;
    windowInfo.windowless_rendering_enabled = 1;
    windowInfo.SetAsWindowless(0);

    CefBrowserHost::CreateBrowser(windowInfo, handler, url, browserSettings,
                                  nullptr, nullptr);
}

CefRefPtr<CefClient> OrbitApp::GetDefaultClient() {
    return OrbitHandler::GetInstance();
}