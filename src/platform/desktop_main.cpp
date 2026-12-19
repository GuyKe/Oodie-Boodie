#include <cstdlib>
#include <cstring>

#include "app/app.h"
#include "app/avatar_test.h"
#include "app/loco_test.h"
#include "app/map_test.h"
#include "app/story_test.h"
#include "app/battle_test.h"
#include "app/game_test.h"
#include "app/horror_test.h"
#include "app/render_test.h"
#include "common/log.h"

static PlatformInfo desktopPlatform() {
    PlatformInfo p;
    p.dataPath = std::getenv("OODIE_DATA");
    return p;
}

int main(int argc, char** argv) {
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--loco-test") == 0) return runLocoTest();
        if (std::strcmp(argv[i], "--avatar-test") == 0) return runAvatarTest();
        if (std::strcmp(argv[i], "--map-test") == 0) return runMapTest();
        if (std::strcmp(argv[i], "--story-test") == 0) return runStoryTest();
        if (std::strcmp(argv[i], "--battle-test") == 0) return runBattleTest();
        if (std::strcmp(argv[i], "--game-test") == 0) return runGameTest();
        if (std::strcmp(argv[i], "--horror-test") == 0) return runHorrorTest();
        if (std::strcmp(argv[i], "--audio-test") == 0) return runAudioTest();
        if (std::strcmp(argv[i], "--map-plan") == 0) return runMapPlan();
        if (std::strcmp(argv[i], "--render-test") == 0) return runRenderTest(i + 1 < argc ? argv[i + 1] : "render_test.ppm");
        if (std::strcmp(argv[i], "--render-map") == 0) return runRenderTest(i + 1 < argc ? argv[i + 1] : "render_map.ppm", true, true);
        if (std::strcmp(argv[i], "--render-map-1p") == 0) return runRenderTest(i + 1 < argc ? argv[i + 1] : "render_map_1p.ppm", false, true);
        if (std::strcmp(argv[i], "--render-test-3p") == 0) return runRenderTest(i + 1 < argc ? argv[i + 1] : "render_test_3p.ppm", true);
    }
    App app;
    if (!app.init(desktopPlatform())) {
        LOGE("Startup failed. Is an OpenXR runtime active (SteamVR, Monado, Oculus)?");
        app.shutdown();
        return 1;
    }
    while (!app.exitRequested()) app.tick();
    app.shutdown();
    return 0;
}
