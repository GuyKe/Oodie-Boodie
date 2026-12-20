#pragma once
#include "ape/geo.h"
#include "ape/mode.h"
#include "ape/progress.h"
#include "ape/ui.h"
#include "render/renderer.h"

// The Annex: a ten-sided bunker lobby. Seven walls hold the doors to the modes; the rest hold the wardrobe mirror, the tech terminal,
// the quest board, the loadout rack and the settings terminal.
class HubMap {
public:
    enum PanelId { P_TECH = 1, P_QUESTS, P_WARDROBE, P_SETTINGS, P_LOADOUT, P_STATS, P_RESULT, P_PAUSE, P_INFO };
    enum Button {
        B_BUY0 = 100,          // + unlock index
        B_CLAIM = 200, B_FUR0 = 210, B_WRAP0 = 230, B_GADGET0 = 250, B_MUSIC_DN = 300, B_MUSIC_UP, B_SFX_DN, B_SFX_UP, B_COMFORT, B_CONTINUE = 320, B_RESUME, B_QUIT,
        B_TECH_PREV, B_TECH_NEXT
    };
    static constexpr int kSegments = 10;
    static constexpr float kRadius = 14.0f;

    void build(MapData& out);
    static glm::vec3 spawn() { return {0.0f, 0.0f, 0.0f}; }
    // the spot inside a door's alcove you stand on to go through
    static glm::vec3 portalSpot(int door);
    static float segmentYaw(int segment);
    static glm::vec3 segmentCenter(int segment, float inward = 0.0f);   // on the floor, at the wall (inward = metres toward the middle)
    static glm::vec3 returnPoint(int door);                               // where you land after a mode

    void refreshPanels(Ui& ui, const Progress& p, int techPage) const;
    void draw(DecorBuilder& b, const glm::vec3& eye, float time, uint32_t beaten, int dwellDoor, float dwell) const;
    MirrorSetup mirror(const glm::vec3& eye) const;
    // cosmetic of the hub: a lamp group the game can dim for a mood
    glm::vec3 wardrobeSpot() const { return segmentCenter(7, 2.0f); }
    int doorColor(int door) const;
    static int techPages();
    static constexpr int kTechPerPage = 6;
    static float R_PANEL();
};
