#pragma once
#include <memory>
#include <string>
#include <vector>

#include "ape/hub.h"
#include "ape/mode.h"
#include "ape/ui.h"

// Everything that happens in the game, as pure logic: the hub, the eight modes, the progression, the menus. The app feeds it the
// tracked poses and reads back what to draw, play and where to move the player.
class Game {
public:
    struct Input {
        float dt = 1.0f / 72.0f;
        glm::vec3 head{0}, headFwd{0, 0, -1};
        HandIn hands[2];
        bool pauseDown = false;      // the menu button (held)
        float stickX = 0;            // spare
    };
    enum State { S_HUB, S_ENTER, S_RUN, S_RESULT };

    Game();
    ~Game();
    void init(const Progress& p, int dayNumber, uint32_t seed = 1);
    void setWorld(const CollisionWorld* w);

    // one static decor mesh per zone, in Zone order (the app uploads them once)
    void buildStatic(std::vector<DecorMesh>& zones);
    // what to collide with right now: the static zone mesh, and a small extra mesh for things that move (doors, sinking platforms)
    bool takeStaticCollision(std::vector<glm::vec3>& pos, std::vector<uint32_t>& idx);
    bool takeExtraCollision(std::vector<glm::vec3>& pos, std::vector<uint32_t>& idx);

    void update(const Input& in);
    // everything that moves: false when nothing is drawn (then the previous dynamic mesh may stay hidden)
    bool buildDynamic(DecorMesh& out, const glm::vec3& eye, float time);
    void applyLighting(const glm::vec3& eye, float time, SceneFrame& s) const;
    MirrorSetup mirror(const glm::vec3& eye) const;

    std::vector<GameEvent> takeEvents() { std::vector<GameEvent> e; e.swap(ev_); return e; }
    bool takeSaveRequest() { const bool s = save_; save_ = false; return s; }

    State state() const { return state_; }
    bool inHub() const { return state_ == S_HUB; }
    int zone() const;
    Mode* mode() { return mode_; }
    const Mode* mode() const { return mode_; }
    Mode* modeFor(int door) { return modes_[door].get(); }
    Progress& progress() { return prog_; }
    const Progress& progress() const { return prog_; }
    HubMap& hub() { return hub_; }
    Ui& ui() { return ui_; }
    Gore& gore() { return gore_; }
    ItemSystem& items() { return items_; }
    bool playerVisible() const;
    glm::vec4 avatarFur() const;
    glm::vec3 floorPoint() const { return lastHead_; }
    float blackout() const;
    float vignette() const { return vignette_; }   // 0..1 how far the comfort tunnel has closed in
    int rangeHits() const { return rangeHits_; }
    float shake() const;
    float hurt() const;
    bool paused() const { return paused_; }
    bool resultShown() const { return state_ == S_RESULT; }
    // tests / tools: jump straight into a mode
    void startMode(int door);
    float lobbyCountdown() const { return lobbyT_; }
    int party() const { return party_; }
    void returnToHub();
    const RunReport& lastReport() const { return lastReport_; }

private:
    ModeCtx makeCtx(const Input& in);
    void hubUpdate(const Input& in, ModeCtx& c);
    void handleClick(const UiClick& c, ModeCtx& cx);
    void finishRun(ModeCtx& cx);
    void spawnArmory();
    void rangeFire(ModeCtx& cx);
    void trackMotion(const Input& in);
    void gadgets(const Input& in, ModeCtx& cx);
    void pushEvents(std::vector<GameEvent>&& e);

    Progress prog_;
    HubMap hub_;
    MapData hubMap_;
    std::unique_ptr<Mode> modes_[D_COUNT];
    Mode* mode_ = nullptr;
    int door_ = 0;
    Ui ui_;
    int party_ = 1;
    glm::vec3 lobbyPos_{0, 2.3f, -12.0f};
    float lobbyYaw_ = 0;
    float lobbyIn_ = 0, lobbyT_ = -1;   // time inside the green box / departure countdown (-1 = no menu)
    Gore gore_;
    ItemSystem items_;
    Rng rng_{99};
    const CollisionWorld* world_ = nullptr;
    State state_ = S_HUB;
    std::vector<GameEvent> ev_;
    bool save_ = false, staticDirty_ = true, extraDirty_ = true;
    float time_ = 0, enterT_ = 0, dwell_ = 0, gadgetCd_ = 0, hint_ = 0, fade_ = 0;
    bool prevFire_ = false;
    float tgtFlash_[HubMap::kTargets] = {}, headSpeed_ = 0;
    bool prevTrigHub_[2] = {false, false};
    float gunCd_[2] = {0, 0};
    glm::vec3 prevHeadPos_{0};
    int rangeHits_ = 0;
    int dwellDoor_ = -1, techPage_ = 0;
    bool paused_ = false, prevPause_ = false;
    glm::vec3 prevHand_[2] = {{0, 0, 0}, {0, 0, 0}};
    bool havePrev_ = false;
    glm::vec3 lastHead_{0}, lastFwd_{0, 0, -1};
    float vignette_ = 0;
    HandIn lastHands_[2];
    RunReport lastReport_;
    std::string bannerLine_, bannerSub_;
    float bannerT_ = 0;
    const MapData* zoneMaps_[Z_COUNT] = {};
    bool flashOn_ = false;
};
