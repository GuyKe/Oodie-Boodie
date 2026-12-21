#pragma once
#include "ape/geo.h"
#include "ape/mode.h"
#include "ape/progress.h"
#include "ape/ui.h"
#include "render/renderer.h"

// The Dustline: a walled desert outpost. You start on the sand with the update log and quest board behind you, the workshop (research,
// loadout, wardrobe mirror) to your left, the class shop and settings to your right, three train-trucks inside a green zone ahead and
// the seven mode gates in an arc beyond them. A tall barrier rings the whole place.
class HubMap {
public:
    enum PanelId { P_TECH = 1, P_QUESTS, P_WARDROBE, P_SETTINGS, P_LOADOUT, P_STATS, P_RESULT, P_PAUSE, P_INFO, P_CLASSES, P_LOBBY, P_BENCH };
    enum Button {
        B_BUY0 = 100,          // + unlock index
        B_CLAIM = 200, B_FUR0 = 210, B_WRAP0 = 230, B_GADGET0 = 250, B_MUSIC_DN = 300, B_MUSIC_UP, B_SFX_DN, B_SFX_UP, B_COMFORT, B_VIGNETTE, B_CONTINUE = 320, B_RESUME, B_QUIT,
        B_TECH_PREV, B_TECH_NEXT,
        B_BENCH0 = 360,       // + 0 tank, 1 engine, 2 armour, 3 ammo
        B_CLASS0 = 400,       // + class id
        B_PARTY0 = 500        // + players - 1
    };
    static constexpr float kGateRadius = 62.0f;      // the mode gates stand on this circle
    static constexpr float kBarrierRadius = 110.0f;  // the outer wall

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
    // the armory: free guns on the rack, a shooting range and the truck bench
    static constexpr int kTargets = 5;
    static glm::vec3 targetPos(int i);
    static glm::vec3 rackSpot(int i);   // where the three free guns lie
    static int benchCost(int level) { return level == 0 ? 40 : 90; }
    void drawTargets(DecorBuilder& b, const float flash[kTargets], float time) const;
    static int techPages();
    static constexpr int kTechPerPage = 6;
    static float R_PANEL();
};
