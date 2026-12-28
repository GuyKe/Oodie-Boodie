// Quest / Android entry point (NativeActivity + android_native_app_glue).
// NOTE: written without access to the NDK; not yet compiled. See README "Status".
#include <android_native_app_glue.h>

#include "app/app.h"
#include "common/log.h"

struct AndroidState {
    bool resumed = false;
};

static void onCmd(android_app* app, int32_t cmd) {
    auto* st = (AndroidState*)app->userData;
    switch (cmd) {
        case APP_CMD_RESUME: st->resumed = true; break;
        case APP_CMD_PAUSE: st->resumed = false; break;
        default: break;
    }
}

void android_main(android_app* app) {
    AndroidState st;
    app->userData = &st;
    app->onAppCmd = onCmd;

    PlatformInfo platform;
    platform.javaVM = app->activity->vm;
    platform.activity = app->activity->clazz;
    platform.dataPath = app->activity->internalDataPath;

    App game;
    if (!game.init(platform)) {
        LOGE("Startup failed");
        ANativeActivity_finish(app->activity);
        while (!app->destroyRequested) { int events; android_poll_source* source; if (ALooper_pollOnce(-1, nullptr, &events, (void**)&source) >= 0 && source) source->process(app, source); }
        game.shutdown();
        return;
    }

    bool finishing = false;
    while (!app->destroyRequested) {
        // Block for events while idle; poll without waiting once the XR session is running.
        for (;;) {
            int events;
            android_poll_source* source;
            const int timeout = (st.resumed || game.sessionRunning()) ? 0 : -1;
            if (ALooper_pollOnce(timeout, nullptr, &events, (void**)&source) < 0) break;
            if (source) source->process(app, source);
        }
        if (game.exitRequested() && !finishing) { finishing = true; ANativeActivity_finish(app->activity); }
        game.tick();
    }
    game.shutdown();
}
