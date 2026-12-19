#include "game.h"

#include <algorithm>
#include <cmath>

#include <glm/gtc/matrix_transform.hpp>

#include "audio/audio.h"

namespace {
constexpr float kFadeOut = 0.7f, kFadeMid = 0.4f;
}

void Game::emit(StoryEvent::Type t, int id, glm::vec3 pos, float amount, float gain) {
    StoryEvent e;
    e.type = t;
    e.id = id;
    e.pos = pos;
    if (t == StoryEvent::Sfx && gain > 0) e.pos.x = gain;
    e.amount = amount;
    events_.push_back(e);
}

void Game::collect(std::vector<StoryEvent> src) { events_.insert(events_.end(), src.begin(), src.end()); }

void Game::init(const MapLayout& layout, const glm::vec3& spawnFloor, const SaveFile& save) {
    L_ = layout;
    spawn_ = spawnFloor;
    save_ = save;
    story_.init(L_);
    ruins_.init(L_);
    deep_.init(L_);
    lobby_.init(lobbyLayout());
    menu_.setSave(&save_);
    state_ = G_MENU;
    needOpen_ = true;
    inLobby_ = true;
    firstOpen_ = true;
    mode_ = M_STORY;
    storyPosValid_ = false;
    slot_ = save_.lastSlot;
    events_.clear();
    cur_ = checkpoint_ = SaveSlot{};
}

bool Game::freeMode() const { return menu_.isOpen() || inLobby_ || state_ == G_BATTLE || state_ == G_FADE_TO_BATTLE || state_ == G_FADE_FROM_BATTLE || story_.inArena(); }

bool Game::blackout() const {
    switch (state_) {
    case G_FADE_TO_BATTLE: return stateT_ > kFadeMid * 0.5f;
    case G_FADE_FROM_BATTLE: return stateT_ < kFadeOut + 0.2f && stateT_ > 0.1f;
    case G_GAMEOVER: return true;
    default: return story_.blackout();
    }
}

glm::vec3 Game::respawnPoint() const {
    if (checkpoint_.used && checkpoint_.star >= 0) return deep_.respawnPos(checkpoint_.star);
    return {L_.ruinMin[0].x + 1.2f, L_.ruinMin[0].y, 0.5f * (L_.ruinMin[0].z + L_.ruinMax[0].z)};
}

SaveSlot Game::snapshot() const {
    SaveSlot s = cur_;
    s.tutorialDone = story_.done();
    s.switches = ruins_.switchesSolved();
    s.gems = ruins_.gemsSolved();
    s.chime = deep_.chimeSolved();
    s.doneMask = deep_.doneMask();
    s.ending = deep_.ending();
    s.hp = hp_;
    return s;
}

void Game::applyProgress(const SaveSlot& s) {
    cur_ = s;
    ruins_.init(L_);
    deep_.init(L_);
    ruins_.restore(s.switches, s.gems);
    deep_.restore(s.doneMask, s.chime);
    hp_ = std::max(1, s.hp);
}

void Game::startSlot(int slot) {
    slot_ = std::clamp(slot, 0, kSaveSlots - 1);
    save_.lastSlot = slot_;
    menu_.close();
    const SaveSlot& s = save_.slots[slot_];
    state_ = G_PLAY;
    stateT_ = 0;
    lastRoom_ = -2;
    endingMusic_ = false;
    inLobby_ = true;
    mode_ = M_STORY;
    storyPosValid_ = false;
    if (s.used) {
        story_.skipToDone();
        applyProgress(s);
        checkpoint_ = s;
    } else {
        SaveSlot fresh;
        fresh.name = save_.settings.name;
        story_.init(L_);
        applyProgress(fresh);
        checkpoint_ = SaveSlot{};
        cur_.name = save_.settings.name;
    }
    lobby_.setCosmetic(save_.settings.cosmetic);
    lobby_.setPadsLocked(2.0f);
    // you are already in the lobby (the title floats over its centre): the menu closes and you drop to the floor
    if (!lobby_.inside(head_)) emit(StoryEvent::Teleport, 0, lobby_.spawn(), 1.0f);
    emit(StoryEvent::Music, MUS_MENU);
}

void Game::returnToTitle() {
    story_.init(L_);
    ruins_.init(L_);
    deep_.init(L_);
    lobby_.init(lobbyLayout());
    state_ = G_MENU;
    needOpen_ = true;
    inLobby_ = true;
    mode_ = M_STORY;
    storyPosValid_ = false;
    emit(StoryEvent::Teleport, 0, lobby_.spawn(), 1.0f);
    emit(StoryEvent::Music, MUS_MENU);
}

void Game::openPause(const glm::vec3& head, const glm::vec3& fwd) {
    if (state_ != G_PLAY || menu_.isOpen()) return;
    menu_.setLobbyButton(!inLobby_ && mode_ == M_STORY && story_.done());
    menu_.open(Menu::SC_PAUSE, head, fwd);
}

void Game::saveAtStar(int star) {
    hp_ = cur_.maxHp;
    SaveSlot s = snapshot();
    s.used = true;
    s.star = star;
    s.hp = hp_;
    s.seconds = (int)playClock_;
    s.name = cur_.name.empty() ? save_.settings.name : cur_.name;
    cur_ = s;
    checkpoint_ = s;
    save_.slots[slot_] = s;
    save_.lastSlot = slot_;
    saveRequested_ = true;
    emit(StoryEvent::Sfx, SND_SAVE);
    emit(StoryEvent::Haptic, -1, glm::vec3(0), 0.6f);
    if (star == 0) ruins_.showSaved();
    else deep_.showSaved(star);
}

BattleOptions Game::battleOptions() const {
    BattleOptions o;
    o.playerHp = mode_ == M_STORY ? hp_ : modeHp_;
    o.playerMaxHp = cur_.maxHp;
    o.difficulty = save_.settings.gentle ? 0.7f : 1.0f;
    o.textSpeed = save_.settings.textSpeed;
    o.seed = (uint32_t)(playClock_ * 1000.0f) + (uint32_t)enc_ * 7919u + 1u;
    return o;
}

void Game::beginEncounter(int idx, const glm::vec3& head) {
    const int room = Deep::encounter(idx).room;
    beginBattle(Deep::encounter(idx).enemy, idx, {head.x, L_.ruinMin[room].y, 0.5f * (L_.ruinMin[room].z + L_.ruinMax[room].z)});
}

void Game::beginBattle(int enemy, int enc, const glm::vec3& returnTo) {
    enc_ = enc;
    battleEnemy_ = enemy;
    returnPoint_ = returnTo;
    state_ = G_FADE_TO_BATTLE;
    stateT_ = 0;
    stateTeleported_ = false;
    emit(StoryEvent::Sfx, SND_ENCOUNTER);
    emit(StoryEvent::Haptic, -1, glm::vec3(0), 0.8f);
    emit(StoryEvent::Music, MUS_NONE);
}

void Game::finishBattle() {
    const BattleResult r = battle_.result();
    const EnemyDef& d = battle_.def();
    state_ = G_FADE_FROM_BATTLE;
    stateT_ = 0;
    stateTeleported_ = false;
    if (r == BR_DIED) {
        state_ = G_GAMEOVER;
        emit(StoryEvent::Music, MUS_NONE);
        return;
    }
    if (mode_ != M_STORY) {
        finishModeBattle();
        return;
    }
    deep_.markDone(enc_);
    cur_.seen |= 1u << d.id;
    if (r == BR_WON_SPARE) {
        ++cur_.spared;
        cur_.sparedMask |= 1u << d.id;
        hp_ = std::min(cur_.maxHp, battle_.playerHp() + 4);
    } else if (r == BR_WON_KILL) {
        ++cur_.killed;
        cur_.killedMask |= 1u << d.id;
        hp_ = std::min(cur_.maxHp, battle_.playerHp() + 2);
    } else {
        hp_ = battle_.playerHp();
    }
    if (r != BR_FLED) cur_.embers += d.reward;
}

void Game::finishModeBattle() {
    const BattleResult r = battle_.result();
    const EnemyDef& d = battle_.def();
    cur_.seen |= 1u << d.id;
    modeHp_ = std::min(cur_.maxHp, battle_.playerHp() + (r == BR_WON_SPARE ? 6 : 3));
    static const int kRush[3] = {EN_MORTAR, EN_LANTERNMOTHER, EN_ECHOKING};
    if (mode_ == M_RUSH && rushIndex_ + 1 < 3) {   // straight on to the next boss, after a short breath
        ++rushIndex_;
        beginBattle(kRush[rushIndex_], -1, returnPoint_);
        return;
    }
    std::vector<std::string> banner;
    if (mode_ == M_RUSH) {
        cur_.embers += 25;
        if (save_.slots[slot_].used) { save_.slots[slot_].embers = cur_.embers; saveRequested_ = true; }
        banner = {"BOSS RUSH CLEARED!", "+25 EMBERS", "HP LEFT " + std::to_string(modeHp_) + "/" + std::to_string(cur_.maxHp)};
    } else {
        banner = {"REMATCH OVER", r == BR_WON_SPARE ? "YOU SHOWED MERCY." : r == BR_WON_KILL ? "YOU WON." : "YOU LEFT."};
    }
    state_ = G_FADE_FROM_BATTLE;
    stateT_ = 0;
    stateTeleported_ = false;
    lobby_.showBanner(banner);
}

void Game::backToLobby(int pad, const std::vector<std::string>& banner) {
    (void)banner;
    inLobby_ = true;
    mode_ = M_STORY;
    lastRoom_ = -2;
    lobby_.setPadsLocked(2.5f);
    emit(StoryEvent::Teleport, 0, lobby_.returnPoint(pad), 1.0f);
    emit(StoryEvent::Music, MUS_MENU);
}

glm::vec3 Game::storyReturnPoint() const {
    const int room = deep_.roomOf(head_);
    if (room >= 0) return {head_.x, L_.ruinMin[room].y, 0.5f * (L_.ruinMin[room].z + L_.ruinMax[room].z)};
    return respawnPoint();
}

MirrorSetup Game::lobbyMirror(const glm::vec3& eye) const {
    MirrorSetup m = lobby_.mirror();
    m.enabled = inLobby_ && eye.x > 255.0f && eye.x < lobbyLayout().min[0].x + 1.0f;
    return m;
}

void Game::enterPad(int pad) {
    if (!inLobby_) return;
    modePad_ = pad;
    switch (pad) {
    case Lobby::PAD_STORY:
        mode_ = M_STORY;
        inLobby_ = false;
        if (!story_.done() && checkpoint_.used) story_.skipToDone();   // a file that was only replaying the tutorial
        if (storyPosValid_ && story_.done()) {
            emit(StoryEvent::Teleport, 0, storyPos_, 1.0f);
            lastRoom_ = -2;
            zoneMusic(storyPos_ + glm::vec3(0, 1, 0));
        } else if (story_.done()) {
            const glm::vec3 p = respawnPoint();
            emit(StoryEvent::Teleport, 0, p, 1.0f);
            lastRoom_ = -2;
            zoneMusic(p + glm::vec3(0, 1, 0));
        } else {
            story_.init(L_);
            emit(StoryEvent::Teleport, 0, spawn_, -1.0f);   // the caves: the normal crawl height
            emit(StoryEvent::Music, MUS_OPENING);
        }
        break;
    case Lobby::PAD_TRAINING:
        mode_ = M_STORY;
        inLobby_ = false;
        storyPosValid_ = false;
        story_.init(L_);
        emit(StoryEvent::Teleport, 0, spawn_, -1.0f);
        emit(StoryEvent::Music, MUS_OPENING);
        break;
    case Lobby::PAD_RUSH:
        mode_ = M_RUSH;
        inLobby_ = false;
        rushIndex_ = 0;
        modeHp_ = cur_.maxHp;
        beginBattle(EN_MORTAR, -1, lobby_.returnPoint(Lobby::PAD_RUSH));
        break;
    case Lobby::PAD_REMATCH:
        menu_.setSeen(cur_.seen);
        menu_.open(Menu::SC_REMATCH, head_, fwd_);
        break;
    default: break;
    }
}

void Game::startRematch(int enemy) {
    menu_.close();
    mode_ = M_REMATCH;
    inLobby_ = false;
    modeHp_ = cur_.maxHp;
    beginBattle(enemy, -1, lobby_.returnPoint(Lobby::PAD_REMATCH));
}

void Game::zoneMusic(const glm::vec3& head) {
    const int room = deep_.roomOf(head);
    if (room == lastRoom_) return;
    lastRoom_ = room;
    switch (room) {
    case 0: case 1: case 2: case 3: emit(StoryEvent::Music, MUS_RUINS); break;
    case 4: case 5: case 7: emit(StoryEvent::Music, MUS_GLOW); break;
    case 6: case 8: emit(StoryEvent::Music, MUS_FINALE); break;
    default: break;
    }
}

bool Game::takeCollision(std::vector<glm::vec3>& pos, std::vector<uint32_t>& idx) {
    std::vector<glm::vec3> p;
    std::vector<uint32_t> i;
    bool any = false;
    // each part returns its whole mesh only when it changed; keep the latest of all three
    if (ruins_.takeCollision(p, i)) { ruinsPos_ = p; ruinsIdx_ = i; any = true; }
    if (deep_.takeCollision(p, i)) { deepPos_ = p; deepIdx_ = i; any = true; }
    if (lobby_.takeCollision(p, i)) { lobbyPos_ = p; lobbyIdx_ = i; any = true; }
    if (!any) return false;
    pos.clear();
    idx.clear();
    auto add = [&](const std::vector<glm::vec3>& ps, const std::vector<uint32_t>& is) {
        const uint32_t base = (uint32_t)pos.size();
        pos.insert(pos.end(), ps.begin(), ps.end());
        for (uint32_t k : is) idx.push_back(base + k);
    };
    add(ruinsPos_, ruinsIdx_);
    add(deepPos_, deepIdx_);
    add(lobbyPos_, lobbyIdx_);
    return true;
}

void Game::buildStatic(DecorMesh& out) {
    ruins_.buildStatic(out);
    DecorMesh d;
    deep_.buildStatic(d);
    appendDecor(out, d);
    DecorMesh l;
    lobby_.buildStatic(l);
    appendDecor(out, l);
}

void Game::update(const Input& in) {
    const float dt = in.dt;
    head_ = in.head;
    fwd_ = in.headFwd;
    hands_[0] = in.hands[0];
    hands_[1] = in.hands[1];
    const bool pauseEdge = in.pauseDown && !prevPause_;
    prevPause_ = in.pauseDown;
    stateT_ += dt;

    if (!menu_.isOpen()) menuAge_ = 0;
    if (needOpen_) {
        needOpen_ = false;
        if (firstOpen_) {   // the game starts in the lobby, not in the caves
            firstOpen_ = false;
            if (!lobby_.inside(head_)) emit(StoryEvent::Teleport, 0, lobby_.spawn(), 1.0f);
        }
        menu_.open(Menu::SC_TITLE, head_, fwd_);
        emit(StoryEvent::Music, MUS_MENU);
    }

    if (menu_.isOpen()) {
        // the body settles to standing height just after the menu opens: keep the panel at eye level until then
        menuAge_ += dt;
        if (menuAge_ < 0.9f) menu_.recenter(head_, fwd_);
        menu_.setHands(hands_);
        menu_.update(dt, in.pauseDown);
        collect(menu_.takeEvents());
        const Menu::Action a = menu_.takeAction();
        switch (a.type) {
        case Menu::Action::PLAY_SLOT: startSlot(a.slot); break;
        case Menu::Action::RESUME: menu_.close(); break;
        case Menu::Action::QUIT_TO_TITLE: menu_.close(); returnToTitle(); menu_.open(Menu::SC_TITLE, head_, fwd_); needOpen_ = false; break;
        case Menu::Action::SETTINGS_CHANGED: saveRequested_ = true; break;
        case Menu::Action::SAVE_CHANGED: saveRequested_ = true; break;
        case Menu::Action::TO_LOBBY:
            menu_.close();
            if (story_.done()) {
                storyPos_ = storyReturnPoint();
                storyPosValid_ = true;
            }
            backToLobby(Lobby::PAD_STORY, {});
            break;
        case Menu::Action::REMATCH: startRematch(a.slot); break;
        default: break;
        }
        if (state_ == G_PLAY && pauseEdge && menu_.isOpen() && menu_.screen() == Menu::SC_PAUSE) menu_.close();
        return;
    }

    switch (state_) {
    case G_MENU: break;
    case G_PLAY: {
        playClock_ += dt;
        if (pauseEdge && !story_.inArena() && !story_.blackout()) {
            openPause(head_, fwd_);
            break;
        }
        if (inLobby_) {   // the Core: pads, pedestals and the jukebox; nothing of the story runs here
            lobby_.setCosmetic(save_.settings.cosmetic);
            lobby_.setStoryLabel(checkpoint_.used || story_.done() ? "CONTINUE" : "NEW GAME");
            lobby_.update(dt, hands_, head_);
            collect(lobby_.takeEvents());
            const int c = lobby_.takeCosmetic();
            if (c >= 0 && c != save_.settings.cosmetic) {
                save_.settings.cosmetic = c;
                saveRequested_ = true;
            }
            const int pad = lobby_.takePad();
            if (pad >= 0) enterPad(pad);
            break;
        }
        // Snappy's tutorial first, then the ruins
        if (!story_.done()) {
            story_.setHands(hands_);
            story_.update(dt, head_, fwd_, in.skip);
            collect(story_.takeEvents());
        }
        ruins_.update(dt, hands_);
        collect(ruins_.takeEvents());
        deep_.update(dt, hands_, head_);
        collect(deep_.takeEvents());
        if (ruins_.takeSaveTouch()) saveAtStar(0);
        const int star = deep_.takeStarTouch();
        if (star > 0) saveAtStar(star);
        if (deep_.ending() && !endingMusic_) {
            endingMusic_ = true;
            cur_.ending = true;
            emit(StoryEvent::Music, MUS_MENU);
        }
        if (story_.done()) {
            zoneMusic(head_);
            const int e = deep_.pendingEncounter(head_);
            if (e >= 0 && !story_.blackout()) beginEncounter(e, head_);
        }
        break;
    }
    case G_FADE_TO_BATTLE:
        if (!stateTeleported_ && stateT_ >= kFadeMid * 0.5f + 0.15f) {
            stateTeleported_ = true;
            battle_ = Battle();
            battle_.start(&enemyDef(battleEnemy_), L_, battleOptions());
            emit(StoryEvent::Teleport, 0, battle_.arenaStart(), 1.0f);
            collect(battle_.takeEvents());  // the music and the encounter sting
            cur_.seen |= 1u << battle_.def().id;
        }
        if (stateT_ >= kFadeMid + 0.3f) {
            state_ = G_BATTLE;
            stateT_ = 0;
        }
        break;
    case G_BATTLE:
        battle_.setHands(hands_);
        battle_.update(dt, head_, fwd_, in.skip);
        collect(battle_.takeEvents());
        if (battle_.finished()) finishBattle();
        break;
    case G_FADE_FROM_BATTLE:
        if (!stateTeleported_ && stateT_ >= 0.4f) {
            stateTeleported_ = true;
            if (mode_ != M_STORY) {
                backToLobby(modePad_, {});
            } else {
                emit(StoryEvent::Teleport, 0, returnPoint_, 1.0f);
                lastRoom_ = -2;
                zoneMusic(returnPoint_ + glm::vec3(0, 1, 0));
            }
        }
        if (stateT_ >= kFadeOut + 0.4f) {
            state_ = G_PLAY;
            stateT_ = 0;
        }
        break;
    case G_GAMEOVER:
        if (!stateTeleported_ && stateT_ >= 3.2f && mode_ != M_STORY) {   // a lost rush or rematch: you wake in the lobby
            stateTeleported_ = true;
            lobby_.showBanner({mode_ == M_RUSH ? "THE RUSH ENDED AT BOSS " + std::to_string(rushIndex_ + 1) + " OF 3" : "YOU FELL.", "* BUT YOU GET UP."});
            backToLobby(modePad_, {});
            state_ = G_FADE_FROM_BATTLE;
            stateT_ = 0.6f;
            break;
        }
        if (!stateTeleported_ && stateT_ >= 3.2f) {
            stateTeleported_ = true;
            // back to the last star: everything after it is undone
            SaveSlot back = checkpoint_.used ? checkpoint_ : SaveSlot{};
            if (!checkpoint_.used) {
                back.tutorialDone = true;
                back.name = cur_.name;
                back.maxHp = cur_.maxHp;
                back.hp = cur_.maxHp;
                back.spared = cur_.spared; back.killed = cur_.killed; back.embers = cur_.embers; back.seen = cur_.seen;
                back.sparedMask = cur_.sparedMask; back.killedMask = cur_.killedMask;
            }
            back.hp = back.maxHp;
            applyProgress(back);
            emit(StoryEvent::Teleport, 0, respawnPoint(), 1.0f);
            lastRoom_ = -2;
            zoneMusic(respawnPoint() + glm::vec3(0, 1, 0));
            state_ = G_FADE_FROM_BATTLE;
            stateT_ = 0.6f;
            stateTeleported_ = true;
        }
        break;
    }
}

bool Game::buildDynamic(DecorMesh& out, const glm::vec3& eye, float time) {
    out.clear();
    bool any = false;
    if (menu_.isOpen()) {
        menu_.buildDecor(eye, time, out);
        any = true;
    }
    const bool battling = state_ == G_BATTLE || (state_ == G_FADE_TO_BATTLE && stateTeleported_) || (state_ == G_FADE_FROM_BATTLE && !stateTeleported_);
    if (battling && battle_.def().maxHp > 0) {
        DecorMesh bd;
        buildBattleDecor(battle_, eye, time, bd);
        appendDecor(out, bd);
        any = true;
    }
    if (state_ != G_MENU && !story_.done()) {
        const bool storyAny = story_.boxVisible() || story_.blackout() || !story_.pellets().empty() || story_.battleOn() || !story_.buttons().empty();
        if (storyAny) {
            DecorMesh sd;
            buildStoryDecor(story_, eye, time, sd);
            appendDecor(out, sd);
            any = true;
        }
    }
    if (lobby_.inside(eye)) {
        DecorMesh ld;
        lobby_.buildDynamic(ld, eye, time, state_ == G_MENU ? save_.slots[save_.lastSlot].seen : cur_.seen);
        appendDecor(out, ld);
        any = true;
    }
    // the ruins and the Deep (rooms along z ~ -6): the arenas lie at z >= 30 and the lobby far to the east
    if (state_ != G_MENU && !lobby_.inside(eye) && eye.z < 15.0f && eye.x > L_.tunnel3Start.x - 3.0f) {
        DecorMesh rd;
        ruins_.buildDynamic(rd, eye, time);
        appendDecor(out, rd);
        DecorMesh dd;
        deep_.buildDynamic(dd, eye, time);
        appendDecor(out, dd);
        any = true;
    }
    if (blackout() && state_ != G_MENU && story_.done()) {
        DecorBuilder b(&out);
        b.box(eye, glm::vec3(0.4f), 0.0f, DC_BLACK, false);
        if (state_ == G_GAMEOVER) {
            const glm::vec3 f = glm::normalize(glm::vec3(fwd_.x, 0.0f, fwd_.z) + glm::vec3(1e-4f));
            const glm::vec3 right(-f.z, 0, f.x);
            const glm::vec3 c = eye + f * 0.3f;
            const float k = std::min(1.0f, stateT_ / 1.2f);
            if (k > 0.5f) {
                b.textCentered("YOU CANNOT GIVE UP", c + glm::vec3(0, 0.03f, 0), right, glm::vec3(0, 1, 0), 0.0034f, DC_WHITE, true);
                b.textCentered("JUST YET...", c - glm::vec3(0, 0.03f, 0), right, glm::vec3(0, 1, 0), 0.0034f, DC_WHITE, true);
            }
        }
        any = true;
    }
    shownLast_ = any;
    return any;
}
