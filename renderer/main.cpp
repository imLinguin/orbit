#include "orbit_app.h"


int main(int argc, char** argv) {
    CefMainArgs main_args(argc, argv);

    CefRefPtr<OrbitApp> app(new OrbitApp);

    int exit_code = CefExecuteProcess(main_args, app.get(), nullptr);
    if (exit_code >= 0) {
        return exit_code;
    }

    CefSettings settings;
    CefInitialize(main_args, settings, app.get(), nullptr);

    CefRunMessageLoop();

    CefShutdown();
    return 0;
}