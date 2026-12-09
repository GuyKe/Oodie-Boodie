#include <cstring>

#include "app/app.h"
#include "app/avatar_test.h"
#include "app/loco_test.h"
#include "app/render_test.h"
#include "common/log.h"

int main(int argc, char** argv) {
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--loco-test") == 0) return runLocoTest();
        if (std::strcmp(argv[i], "--avatar-test") == 0) return runAvatarTest();
        if (std::strcmp(argv[i], "--render-test") == 0) return runRenderTest(i + 1 < argc ? argv[i + 1] : "render_test.ppm");
        if (std::strcmp(argv[i], "--render-test-3p") == 0) return runRenderTest(i + 1 < argc ? argv[i + 1] : "render_test_3p.ppm", true);
    }
    App app;
    if (!app.init(PlatformInfo{})) {
        LOGE("Startup failed. Is an OpenXR runtime active (SteamVR, Monado, Oculus)?");
        app.shutdown();
        return 1;
    }
    while (!app.exitRequested()) app.tick();
    app.shutdown();
    return 0;
}
