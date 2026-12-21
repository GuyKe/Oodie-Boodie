#include "ape/game.h"

#include <cmath>
#include <cstdio>

#include <glm/gtc/matrix_transform.hpp>

#include "ape/body.h"
#include "ape/modes.h"

using glm::vec3;

Game::Game() = default;
Game::~Game() = default;

void Game::init(const Progress& p, int day, uint32_t seed) {
    prog_ = p;
    prog_.rollDay(day);
    rng_ = Rng(seed);
    hub_.build(hubMap_);
    modes_[D_BASE] = makeBaseMode();
    modes_[D_MONSTER] = makeMonsterMode();
    modes_[D_HUNT] = makeHuntMode();
    modes_[D_SPLASH] = makeSplashMode();
    modes_[D_GAMES] = makeGamesMode();
    modes_[D_RIVALRY] = makeRivalryMode();
    modes_[D_BACKROOMS] = makeBackroomsMode();
    modes_[D_ROAD] = makeRoadMode();
    for (auto& m : modes_) m->buildMap();
    zoneMaps_[Z_HUB] = &hubMap_;
    for (auto& m : modes_) if (!zoneMaps_[m->zone()]) zoneMaps_[m->zone()] = &m->map();
    state_ = S_HUB;
    mode_ = nullptr;
    staticDirty_ = extraDirty_ = true;
    items_.setPackSlots(prog_.packSlots());
    ui_.clear();
    hub_.refreshPanels(ui_, prog_, techPage_);
    spawnArmory();
    ev_.push_back([] { GameEvent e; e.type = GameEvent::Music; e.id = MUS_HUB; return e; }());
}

void Game::setWorld(const CollisionWorld* w) {
    world_ = w;
    gore_.setWorld(w);
    items_.setWorld(w);
}

int Game::zone() const { return mode_ && state_ != S_HUB ? mode_->zone() : (int)Z_HUB; }

void Game::buildStatic(std::vector<DecorMesh>& zones) {
    zones.assign(Z_COUNT, DecorMesh());
    for (int z = 0; z < Z_COUNT; ++z)
        if (zoneMaps_[z]) zones[z] = zoneMaps_[z]->mesh;
}

bool Game::takeStaticCollision(std::vector<vec3>& pos, std::vector<uint32_t>& idx) {
    if (!staticDirty_) return false;
    staticDirty_ = false;
    const MapData& m = *zoneMaps_[zone()];
    // a mode owns the collision of its own map (two modes can share one mesh)
    const MapData& use = (state_ != S_HUB && mode_) ? mode_->map() : m;
    pos = use.colPos;
    idx = use.colIdx;
    return true;
}

bool Game::takeExtraCollision(std::vector<vec3>& pos, std::vector<uint32_t>& idx) {
    if (state_ != S_HUB && mode_ && mode_->takeCollision(pos, idx)) { extraDirty_ = false; return true; }
    if (extraDirty_) {
        extraDirty_ = false;
        pos.clear();
        idx.clear();
        return true;
    }
    return false;
}

ModeCtx Game::makeCtx(const Input& in) {
    ModeCtx c;
    c.dt = in.dt;
    c.time = time_;
    c.head = in.head;
    c.fwd = in.headFwd;
    for (int h = 0; h < 2; ++h) {
        c.hands[h] = in.hands[h];
        if (havePrev_ && in.dt > 1e-4f) c.hands[h].vel = (in.hands[h].pos - prevHand_[h]) / in.dt;
        if (glm::length(c.hands[h].vel) > 25.0f) c.hands[h].vel = vec3(0);
        prevHand_[h] = in.hands[h].pos;
    }
    havePrev_ = true;
    c.world = world_;
    c.gore = &gore_;
    c.items = &items_;
    c.prog = &prog_;
    c.rng = &rng_;
    c.ev = &ev_;
    return c;
}

void Game::startMode(int door) {
    door_ = std::clamp(door, 0, (int)D_COUNT - 1);
    state_ = S_ENTER;
    enterT_ = 0;
    ui_.remove(HubMap::P_RESULT);
    ui_.remove(HubMap::P_LOBBY);
    lobbyT_ = -1; lobbyIn_ = 0;
    ev_.push_back([] { GameEvent e; e.type = GameEvent::Sfx; e.id = SND_ELEVATOR; e.gain = 0.7f; return e; }());
}

void Game::returnToHub() {
    state_ = S_HUB;
    mode_ = nullptr;
    paused_ = false;
    staticDirty_ = extraDirty_ = true;
    gore_.clear();
    items_.clear();
    spawnArmory();
    ui_.remove(HubMap::P_PAUSE);
    GameEvent t; t.type = GameEvent::Teleport; t.pos = HubMap::returnPoint(door_); t.amount = 1; ev_.push_back(t);
    GameEvent m; m.type = GameEvent::Music; m.id = MUS_HUB; ev_.push_back(m);
    fade_ = 1.0f;
}

void Game::gadgets(const Input& in, ModeCtx& cx) {
    gadgetCd_ = std::max(0.0f, gadgetCd_ - in.dt);
    const HandIn& h = cx.hands[0];
    const bool fire = h.shooting();
    if (fire && !prevFire_ && gadgetCd_ <= 0 && prog_.hasGadget(prog_.gadget) && mode_) {
        const vec3 o = h.pos, d = glm::normalize(h.forward());
        if (prog_.gadget == GD_GRAPPLE && world_) {
            CastHit hit;
            if (world_->sphereCast(o, 0.0f, d, 28.0f, hit)) {
                const float dist = glm::length(hit.point - o);
                vec3 v = d * std::min(15.0f, 5.0f + dist * 0.7f) + vec3(0, 1.5f, 0);
                cx.launch(v);
                cx.sfx(SND_GRAPPLE, hit.point, 0.8f);
                cx.haptic(0, 0.8f);
                gadgetCd_ = 1.3f;
            } else {
                cx.sfxUi(SND_EMPTY, 0.5f);
                gadgetCd_ = 0.4f;
            }
        } else if (prog_.gadget == GD_STUN) {
            mode_->stun(cx, o, d);
            cx.sfx(SND_STUN, o, 0.9f);
            cx.haptic(0, 0.6f);
            gadgetCd_ = 2.5f;
        } else if (prog_.gadget == GD_FLARE) {
            const int id = items_.spawn(I_FLARE, o + d * 0.2f, d * 7.0f);
            if (Item* it = items_.find(id)) { it->lit = true; it->timer = 40.0f; }
            cx.sfx(SND_CLICK, o, 0.7f);
            gadgetCd_ = 1.0f;
        }
    }
    prevFire_ = fire;
}

void Game::update(const Input& in) {
    time_ += in.dt;
    lastHead_ = in.head;
    lastFwd_ = in.headFwd;
    for (int h = 0; h < 2; ++h) lastHands_[h] = in.hands[h];
    fade_ = std::max(0.0f, fade_ - in.dt * 1.6f);
    bannerT_ = std::max(0.0f, bannerT_ - in.dt);
    ModeCtx cx = makeCtx(in);
    trackMotion(in);

    if (state_ == S_ENTER) {
        enterT_ += in.dt;
        fade_ = std::max(fade_, smooth01(enterT_ / 0.45f));
        if (enterT_ >= 0.5f) {
            mode_ = modes_[door_].get();
            state_ = S_RUN;
            staticDirty_ = extraDirty_ = true;
            gore_.clear();
            items_.clear();
            items_.setPackSlots(prog_.packSlots());
            paused_ = false;
            mode_->setParty(party_);
            mode_->begin(cx);
            ev_.push_back([&] { GameEvent e; e.type = GameEvent::Music; e.id = mode_->musicId(); return e; }());
            fade_ = 1.0f;
            ui_.remove(HubMap::P_RESULT);
        }
        return;
    }

    if (state_ == S_HUB) {
        hubUpdate(in, cx);
        return;
    }

    // ---- a run ----
    const bool pauseEdge = in.pauseDown && !prevPause_;
    prevPause_ = in.pauseDown;
    if (pauseEdge && mode_->phase() == Mode::P_PLAY) {
        paused_ = !paused_;
        ui_.remove(HubMap::P_PAUSE);
        if (paused_) {
            UiPanel& p = ui_.panel(HubMap::P_PAUSE);
            p.faceHead(in.head, in.headFwd, 1.6f);
            p.hw = 0.6f; p.hh = 0.4f; p.title = "PAUSED"; p.accent = DC_YELLOW;
            p.add(HubMap::B_RESUME, "RESUME", 0, 0.12f, 0.45f, 0.09f, DC_GREEN);
            p.add(HubMap::B_QUIT, "LEAVE THE RUN", 0, -0.12f, 0.45f, 0.09f, DC_RED);
        }
    }
    if (paused_) {
        ui_.update(in.dt, in.head, cx.hands, ev_);
        for (const UiClick& c : ui_.takeClicks()) handleClick(c, cx);
        return;
    }
    mode_->update(cx);
    gadgets(in, cx);
    items_.update(in.dt, in.head, in.headFwd, cx.hands, ev_);
    gore_.update(in.dt);
    pushEvents(mode_->takeEvents());
    if (mode_->finished()) finishRun(cx);
}

void Game::pushEvents(std::vector<GameEvent>&& e) {
    for (GameEvent& x : e) ev_.push_back(x);
}

void Game::finishRun(ModeCtx& cx) {
    (void)cx;
    lastReport_ = mode_->report();
    const RunReport& r = lastReport_;
    const int lv0 = prog_.level;
    lastReport_.xp = (int)std::lround(r.xp * prog_.xpMul());
    lastReport_.scraps = (int)std::lround(r.scraps * (r.scraps > 0 ? prog_.scrapMul() : 1.0f));
    prog_.addXp(lastReport_.xp);
    prog_.addScraps(lastReport_.scraps);
    prog_.research += r.research;
    prog_.stat(Progress::S_RUNS);
    if (r.won) prog_.beaten |= 1u << door_;
    if (!r.won) prog_.stat(Progress::S_DEATHS);
    save_ = true;
    const int door = door_;
    returnToHub();
    // the results float where you land
    UiPanel& p = ui_.panel(HubMap::P_RESULT);
    p.center = HubMap::segmentCenter(door, 5.0f) + vec3(0, 1.7f, 0);
    if (door >= D_ROAD) { p.center = vec3(0, 1.7f, -8.0f); p.faceYaw(3.14159f); }       // back from the road: in front of the green zone
    else p.faceYaw(yawOf(-flatDir(vec3(0), p.center)));
    p.hw = 1.0f; p.hh = 0.8f;
    p.title = r.title.empty() ? (r.won ? "SUCCESS" : "RUN OVER") : r.title;
    p.accent = r.won ? DC_GREEN : DC_RED;
    p.clearContent();
    float y = 0.55f;
    for (const std::string& l : r.lines) { p.text(l, 0, y, 0.0095f, DC_WHITE); y -= 0.15f; }
    char buf[96];
    std::snprintf(buf, sizeof buf, "+%d XP   +%d SCRAPS   +%d RESEARCH", r.xp, r.scraps, r.research);
    p.text(buf, 0, y - 0.05f, 0.009f, DC_YELLOW);
    if (prog_.level > lv0) { std::snprintf(buf, sizeof buf, "LEVEL UP!  LEVEL %d", prog_.level); p.text(buf, 0, y - 0.22f, 0.012f, DC_ORANGE); }
    p.add(HubMap::B_CONTINUE, "CONTINUE", 0, -0.66f, 0.5f, 0.09f, DC_GREEN);
    hub_.refreshPanels(ui_, prog_, techPage_);
}

void Game::handleClick(const UiClick& c, ModeCtx& cx) {
    (void)cx;
    const int b = c.button;
    if (b >= HubMap::B_PARTY0 && b < HubMap::B_PARTY0 + 4) {
        party_ = b - HubMap::B_PARTY0 + 1;
        GameEvent e; e.type = GameEvent::Sfx; e.id = SND_CONFIRM; e.gain = 0.6f; ev_.push_back(e);
        return;
    }
    auto ok = [&] { GameEvent e; e.type = GameEvent::Sfx; e.id = SND_CONFIRM; e.gain = 0.7f; ev_.push_back(e); save_ = true; };
    auto bad = [&] { GameEvent e; e.type = GameEvent::Sfx; e.id = SND_BUZZ; e.gain = 0.5f; ev_.push_back(e); };
    if (b >= HubMap::B_BUY0 && b < HubMap::B_BUY0 + 64) {
        if (prog_.buy(b - HubMap::B_BUY0)) {
            const Unlock& u = unlockTable()[b - HubMap::B_BUY0];
            if (u.kind == Unlock::K_PACK) items_.setPackSlots(prog_.packSlots());
            ok();
        } else bad();
    } else if (b >= HubMap::B_CLASS0 && b < HubMap::B_CLASS0 + CL_COUNT) {
        const int cl = b - HubMap::B_CLASS0;
        if (prog_.cls == cl) { prog_.cls = CL_NONE; ok(); }                       // click the equipped class again to take it off
        else if (prog_.ownsClass(cl)) { prog_.cls = cl; ok(); }
        else if (prog_.buyClass(cl)) ok();
        else bad();
        items_.setPackSlots(prog_.packSlots());
    } else if (b == HubMap::B_CLAIM) {
        const int n = prog_.claimQuests();
        if (n > 0) { ok(); ev_.push_back([] { GameEvent e; e.type = GameEvent::Sfx; e.id = SND_COIN; return e; }()); } else bad();
    } else if (b >= HubMap::B_FUR0 && b < HubMap::B_FUR0 + kFurCount) {
        if (prog_.furOwned(b - HubMap::B_FUR0)) { prog_.fur = b - HubMap::B_FUR0; ok(); } else bad();
    } else if (b >= HubMap::B_WRAP0 && b < HubMap::B_WRAP0 + kWrapCount) {
        if (prog_.wrapOwned(b - HubMap::B_WRAP0)) { prog_.wrap = b - HubMap::B_WRAP0; ok(); } else bad();
    } else if (b >= HubMap::B_GADGET0 && b < HubMap::B_GADGET0 + GD_COUNT) {
        if (prog_.hasGadget(b - HubMap::B_GADGET0)) { prog_.gadget = b - HubMap::B_GADGET0; ok(); } else bad();
    } else if (b == HubMap::B_MUSIC_DN) { prog_.settings.music = std::max(0.0f, prog_.settings.music - 0.1f); ok(); }
    else if (b == HubMap::B_MUSIC_UP) { prog_.settings.music = std::min(1.0f, prog_.settings.music + 0.1f); ok(); }
    else if (b == HubMap::B_SFX_DN) { prog_.settings.sfx = std::max(0.0f, prog_.settings.sfx - 0.1f); ok(); }
    else if (b == HubMap::B_SFX_UP) { prog_.settings.sfx = std::min(1.0f, prog_.settings.sfx + 0.1f); ok(); }
    else if (b == HubMap::B_COMFORT) { prog_.settings.comfort = !prog_.settings.comfort; ok(); }
    else if (b == HubMap::B_VIGNETTE) { prog_.settings.vignette = !prog_.settings.vignette; ok(); }
    else if (b >= HubMap::B_BENCH0 && b < HubMap::B_BENCH0 + 4) {
        int* lv[4] = {&prog_.benchTank, &prog_.benchEngine, &prog_.benchArmor, &prog_.benchAmmo};
        int& l = *lv[b - HubMap::B_BENCH0];
        const int cost = HubMap::benchCost(l);
        if (l < 2 && prog_.scraps >= cost) { prog_.scraps -= cost; ++l; ok(); } else bad();
    }
    else if (b == HubMap::B_TECH_PREV) { techPage_ = std::max(0, techPage_ - 1); ok(); }
    else if (b == HubMap::B_TECH_NEXT) { techPage_ = std::min(HubMap::techPages() - 1, techPage_ + 1); ok(); }
    else if (b == HubMap::B_CONTINUE) { ui_.remove(HubMap::P_RESULT); ok(); }
    else if (b == HubMap::B_RESUME) { paused_ = false; ui_.remove(HubMap::P_PAUSE); }
    else if (b == HubMap::B_QUIT) {
        paused_ = false;
        ui_.remove(HubMap::P_PAUSE);
        returnToHub();
        hub_.refreshPanels(ui_, prog_, techPage_);
    }
    if (state_ == S_HUB) hub_.refreshPanels(ui_, prog_, techPage_);
}

void Game::spawnArmory() {
    static const int kinds[3] = {I_PISTOL, I_RIFLE, I_SHOTGUN};
    for (int i = 0; i < 3; ++i) items_.spawn(kinds[i], HubMap::rackSpot(i));
}

// Free guns in the armory: unlimited ammo, and the range targets flash when hit.
void Game::rangeFire(ModeCtx& cx) {
    for (float& f : tgtFlash_) f = std::max(0.0f, f - cx.dt);
    for (int h = 0; h < 2; ++h) {
        Item* it = items_.held(h);
        const bool trig = cx.hands[h].shooting();
        const bool edge = trig && !prevTrigHub_[h];
        prevTrigHub_[h] = trig;
        if (!it || (it->kind != I_PISTOL && it->kind != I_SHOTGUN && it->kind != I_RIFLE)) continue;
        it->ammo = it->kind == I_PISTOL ? 12 : it->kind == I_RIFLE ? 24 : 6;
        if (!(edge || (it->kind == I_RIFLE && trig)) || gunCd_[h] > 0) continue;
        gunCd_[h] = it->kind == I_RIFLE ? 0.1f : it->kind == I_SHOTGUN ? 0.7f : 0.2f;
        const vec3 d = glm::normalize(cx.hands[h].forward()), o = cx.hands[h].pos + d * 0.25f;
        GameEvent e; e.type = GameEvent::Sfx; e.id = it->kind == I_SHOTGUN ? SND_SHOTGUN : SND_SHOT; e.pos = o; e.positional = true; e.gain = 0.9f; ev_.push_back(e);
        GameEvent hp; hp.type = GameEvent::Haptic; hp.id = h; hp.amount = 0.7f; ev_.push_back(hp);
        const vec3 n = vec3(-1, 0, 0);   // the lane faces -x
        const int pellets = it->kind == I_SHOTGUN ? 7 : 1;
        for (int p = 0; p < pellets; ++p) {
            vec3 dd = d;
            if (pellets > 1) dd = glm::normalize(d + vec3(rng_.range(-1, 1), rng_.range(-1, 1), rng_.range(-1, 1)) * 0.05f);
            const float den = glm::dot(dd, n);
            if (std::fabs(den) < 1e-3f) continue;
            for (int i = 0; i < HubMap::kTargets; ++i) {
                const vec3 tp = HubMap::targetPos(i);
                const float t = glm::dot(tp - o, n) / den;
                if (t < 0 || t > 40) continue;
                if (glm::length(o + dd * t - tp) < 0.36f) {
                    if (tgtFlash_[i] <= 0) ++rangeHits_;
                    tgtFlash_[i] = 0.35f;
                    GameEvent hm; hm.type = GameEvent::Sfx; hm.id = SND_HITMARK; hm.gain = 0.5f; ev_.push_back(hm);
                }
            }
        }
    }
    for (float& c : gunCd_) c = std::max(0.0f, c - cx.dt);
}

// Smoothed head speed for the comfort vignette (jumps from teleports are ignored).
void Game::trackMotion(const Input& in) {
    const float d = glm::length(in.head - prevHeadPos_);
    const float v = in.dt > 0 ? d / in.dt : 0;
    if (d < 1.5f) headSpeed_ += (v - headSpeed_) * std::min(1.0f, in.dt * 3.0f);
    prevHeadPos_ = in.head;
    float want = std::clamp((headSpeed_ - 2.5f) / 7.0f, 0.0f, 1.0f);
    if (state_ == S_RUN && mode_) want = std::max(want, mode_->moveIntensity());
    if (!prog_.settings.vignette) want = 0;
    vignette_ += (want - vignette_) * std::min(1.0f, in.dt * (want > vignette_ ? 4.0f : 1.5f));
}

void Game::hubUpdate(const Input& in, ModeCtx& cx) {
    rangeFire(cx);
    ui_.update(in.dt, in.head, cx.hands, ev_);
    for (const UiClick& c : ui_.takeClicks()) handleClick(c, cx);
    // the green box: stand inside and a menu asks how many are going, then a 15 second countdown
    {
        const bool inBox = in.head.x > -17.0f && in.head.x < 17.0f && in.head.z > -38.0f && in.head.z < -10.0f && in.head.y < 8.0f;
        if (inBox) lobbyIn_ += in.dt; else { lobbyIn_ = 0; if (lobbyT_ >= 0) { lobbyT_ = -1; ui_.remove(HubMap::P_LOBBY); } }
        if (inBox && lobbyT_ < 0 && lobbyIn_ > 0.6f) {
            lobbyT_ = 15.0f;
            { vec3 f = in.headFwd; f.y = 0; f = glm::length(f) > 0.1f ? glm::normalize(f) : vec3(0, 0, -1); lobbyPos_ = vec3(in.head.x, 2.3f, in.head.z) + f * 2.4f; lobbyYaw_ = std::atan2(f.x, f.z); }
            GameEvent e; e.type = GameEvent::Sfx; e.id = SND_ELEVATOR; e.gain = 0.4f; ev_.push_back(e);
        }
        if (lobbyT_ >= 0) {
            lobbyT_ -= in.dt;
            UiPanel& p = ui_.panel(HubMap::P_LOBBY);
            p.center = lobbyPos_;
            p.faceYaw(lobbyYaw_);
            p.hw = 1.5f; p.hh = 0.9f;
            p.title = "ROAD TO AREA 51";
            p.accent = DC_GREEN;
            p.clearContent();
            p.text("HOW MANY PLAYERS?", 0, 0.55f, 0.011f, DC_WHITE);
            for (int i = 0; i < 4; ++i) {
                char t[8]; std::snprintf(t, sizeof t, "%d", i + 1);
                p.add(HubMap::B_PARTY0 + i, t, -0.9f + 0.6f * i, 0.28f, 0.22f, 0.12f, party_ == i + 1 ? DC_GREEN : DC_WHITE);
            }
            p.text(party_ == 1 ? "SOLO" : ("YOU + " + std::to_string(party_ - 1) + " CREW").c_str(), 0, 0.02f, 0.009f, DC_STONE);
            char buf[64]; std::snprintf(buf, sizeof buf, "DEPARTING IN %d", (int)std::ceil(std::max(0.0f, lobbyT_)));
            p.text(buf, 0, -0.3f, 0.016f, DC_YELLOW);
            p.text("STEP OUT OF THE GREEN BOX TO CANCEL", 0, -0.6f, 0.0075f, DC_STONE);
            if (lobbyT_ <= 0) { startMode(D_ROAD); return; }
        }
    }
    // walk into a glowing doorway and stay for a moment
    int near = -1;
    for (int d = 0; d < D_ROAD; ++d)
        if (xzDist(in.head, HubMap::portalSpot(d)) < 1.1f) near = d;
    if (near >= 0 && near == dwellDoor_) dwell_ += in.dt;
    else dwell_ = 0;
    dwellDoor_ = near;
    if (near >= 0 && dwell_ >= 0.9f) {
        dwell_ = 0;
        startMode(near);
        return;
    }
    if (std::fmod(time_, 1.0f) < in.dt) hub_.refreshPanels(ui_, prog_, techPage_);
    items_.update(in.dt, in.head, in.headFwd, cx.hands, ev_);
}

bool Game::playerVisible() const { return state_ == S_RUN && mode_ ? mode_->playerVisible() : true; }

glm::vec4 Game::avatarFur() const {
    static const glm::vec4 t[8] = {{1.0f, 1.0f, 1.0f, 1}, {0.6f, 0.6f, 0.65f, 1}, {0.3f, 0.3f, 0.3f, 1}, {1.6f, 1.55f, 1.5f, 1}, {1.7f, 1.3f, 0.5f, 1},
                                   {1.7f, 0.55f, 0.5f, 1}, {0.55f, 0.85f, 1.8f, 1}, {0.6f, 1.5f, 0.6f, 1}};
    return t[std::clamp(prog_.fur, 0, 7)];
}

float Game::blackout() const {
    float b = fade_;
    if (state_ == S_RUN && mode_) b = std::max(b, mode_->blackout());
    return std::min(1.0f, b);
}
float Game::shake() const { return state_ == S_RUN && mode_ && prog_.settings.comfort ? mode_->screenShake() * 0.5f : (state_ == S_RUN && mode_ ? mode_->screenShake() : 0.0f); }
float Game::hurt() const { return state_ == S_RUN && mode_ ? mode_->hurtFlash() : 0.0f; }

MirrorSetup Game::mirror(const vec3& eye) const {
    if (state_ == S_HUB) return hub_.mirror(eye);
    return MirrorSetup{};
}

bool Game::buildDynamic(DecorMesh& out, const vec3& eye, float time) {
    out = DecorMesh();
    DecorBuilder b(&out);
    ui_.draw(b, eye, time);
    if (state_ == S_HUB) {
        hub_.draw(b, eye, time, prog_.beaten, dwellDoor_, std::min(1.0f, dwell_ / 0.9f));
        hub_.drawTargets(b, tgtFlash_, time);
        items_.draw(b, time);
    } else if (state_ == S_RUN && mode_) {
        mode_->draw(b, eye, time);
        items_.draw(b, time);
        gore_.draw(b, eye);
        drawWristHud(b, lastHands_[0].pos, lastHands_[0].rot, eye, mode_->hud(lastHead_));
        if (blackout() > 0.97f) b.box(eye, {0.6f, 0.6f, 0.6f}, 0, DC_BLACK, false);
    }
    if (blackout() > 0.97f && state_ != S_RUN) b.box(eye, {0.6f, 0.6f, 0.6f}, 0, DC_BLACK, false);
    // comfort tunnel: four dark slabs locked to the head close in on the view while moving fast
    if (vignette_ > 0.03f) {
        const vec3 f = glm::normalize(lastFwd_);
        vec3 r = glm::cross(f, vec3(0, 1, 0));
        r = glm::length(r) > 0.05f ? glm::normalize(r) : vec3(1, 0, 0);
        const vec3 u = glm::cross(r, f);
        const float open = 0.5f - 0.26f * vignette_, d = 0.33f, w = 1.2f;
        const glm::mat4 base(glm::vec4(r, 0), glm::vec4(u, 0), glm::vec4(-f, 0), glm::vec4(eye + f * d, 1));
        for (int k = 0; k < 4; ++k) {
            const float sx = k < 2 ? 0.0f : (k == 2 ? -1.0f : 1.0f), sy = k < 2 ? (k == 0 ? 1.0f : -1.0f) : 0.0f;
            const vec3 off = vec3(sx * (open + w * 0.5f), sy * (open + w * 0.5f), 0);
            b.boxM(base * glm::translate(glm::mat4(1.0f), off), {k < 2 ? w * 1.5f : w * 0.5f, k < 2 ? w * 0.5f : w * 1.5f, 0.004f}, DC_BLACK, false);
        }
    }
    // gadget in the left hand
    if (prog_.gadget != GD_NONE && lastHands_[0].active && (state_ == S_RUN)) {
        const vec3 p = lastHands_[0].pos, f = glm::normalize(lastHands_[0].forward());
        const int col = prog_.gadget == GD_GRAPPLE ? DC_CYAN : prog_.gadget == GD_STUN ? DC_YELLOW : DC_ORANGE;
        b.capsule(p + f * 0.02f, p + f * 0.2f, 0.028f, DC_METAL_DK, 6);
        b.box(p + f * 0.22f, {0.02f, 0.02f, 0.02f}, 0, col, true);
    }
    return !out.solid.empty() || !out.glow.empty();
}

void Game::applyLighting(const vec3& eye, float time, SceneFrame& s) const {
    s.drawLevel = true;
    s.zone = zone();
    if (state_ == S_RUN && mode_) {
        mode_->lighting(eye, time, s);
        if (mode_->darkFlashlight()) {   // a head torch in slot 0: the others shift down
            for (int i = kMaxLights - 1; i > 0; --i) s.lights[i] = s.lights[i - 1];
            LightSetup fl;
            vec3 f = lastFwd_;
            fl.posRadius = glm::vec4(eye + f * 0.1f, 15.0f);
            fl.colorIntensity = glm::vec4(1.0f, 0.95f, 0.85f, 1.5f);
            fl.cone = glm::vec4(f, 0.88f);
            s.lights[0] = fl;
        }
    } else {
        s.dark = 0.0f;                                   // bright desert day: no fog, no ambient fade
        s.clear = glm::vec4(0.66f, 0.76f, 0.86f, 1);     // hazy sky
        applyMapLights(hubMap_.lights, eye, time, s);
    }
    const float b = blackout();
    if (b > 0) {
        s.dark = s.dark + (1.0f - s.dark) * b;
        for (auto& l : s.lights) l.colorIntensity.w *= (1.0f - b);
        s.clear *= (1.0f - b);
    }
}
