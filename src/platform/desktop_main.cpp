#include <cstdlib>
#include <cstring>

#include "app/app.h"
#include "app/game_test.h"
#include "app/loco_test.h"
#include "app/render_test.h"
#include "common/log.h"

int main(int argc, char** argv) {
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--loco-test") == 0) return runLocoTest();
        if (std::strcmp(argv[i], "--game-test") == 0) return runGameTest(i + 1 < argc ? argv[i + 1] : "");
        if (std::strcmp(argv[i], "--render-scene") == 0) return runRenderScene(argc - i - 1, argv + i + 1);
        if (std::strcmp(argv[i], "--bake-light") == 0) return runBake(argc - i - 1, argv + i + 1);
        if (std::strcmp(argv[i], "--render-map") == 0) return runRenderMap(argc - i - 1, argv + i + 1);
    }
    App app;
    PlatformInfo platform;
    platform.dataPath = std::getenv("OODIE_DATA");
    if (!app.init(platform)) {
        LOGE("Startup failed. Is an OpenXR runtime active (SteamVR, Monado, Oculus)?");
        app.shutdown();
        return 1;
    }
    while (!app.exitRequested()) app.tick();
    app.shutdown();
    return 0;
}
