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
    menu_.setSave(&save_);
    state_ = G_MENU;
    needOpen_ = true;
    slot_ = save_.lastSlot;
    events_.clear();
    cur_ = checkpoint_ = SaveSlot{};
}

bool Game::freeMode() const { return menu_.isOpen() || state_ == G_BATTLE || state_ == G_FADE_TO_BATTLE || state_ == G_FADE_FROM_BATTLE || story_.inArena(); }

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
    if (s.used) {
        story_.skipToDone();
        applyProgress(s);
        checkpoint_ = s;
        const glm::vec3 p = s.star >= 0 ? deep_.respawnPos(s.star) : respawnPoint();
        emit(StoryEvent::Teleport, 0, p, 1.0f);
        zoneMusic(p + glm::vec3(0, 1, 0));
    } else {
        SaveSlot fresh;
        fresh.name = save_.settings.name;
        story_.init(L_);
        applyProgress(fresh);
        checkpoint_ = SaveSlot{};
        cur_.name = save_.settings.name;
        emit(StoryEvent::Teleport, 0, spawn_ + glm::vec3(0, 3.0f, 0), -2.0f);  // -2: drop in from the menu's height, crawl height, the caves
        emit(StoryEvent::Music, MUS_OPENING);
    }
}

void Game::returnToTitle() {
    story_.init(L_);
    ruins_.init(L_);
    deep_.init(L_);
    state_ = G_MENU;
    needOpen_ = true;
    emit(StoryEvent::Teleport, 0, spawn_, -1.0f);
    emit(StoryEvent::Music, MUS_MENU);
}

void Game::openPause(const glm::vec3& head, const glm::vec3& fwd) {
    if (state_ != G_PLAY || menu_.isOpen()) return;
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
    o.playerHp = hp_;
    o.playerMaxHp = cur_.maxHp;
    o.difficulty = save_.settings.gentle ? 0.7f : 1.0f;
    o.textSpeed = save_.settings.textSpeed;
    o.seed = (uint32_t)(playClock_ * 1000.0f) + (uint32_t)enc_ * 7919u + 1u;
    return o;
}

void Game::beginEncounter(int idx, const glm::vec3& head) {
    enc_ = idx;
    const int room = Deep::encounter(idx).room;
    returnPoint_ = {head.x, L_.ruinMin[room].y, 0.5f * (L_.ruinMin[room].z + L_.ruinMax[room].z)};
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
    std::vector<glm::vec3> p1, p2;
    std::vector<uint32_t> i1, i2;
    const bool a = ruins_.takeCollision(p1, i1);
    const bool b = deep_.takeCollision(p2, i2);
    if (!a && !b) return false;
    // each call returns its own whole mesh only when changed; keep the latest of both
    if (a) { ruinsPos_ = p1; ruinsIdx_ = i1; }
    if (b) { deepPos_ = p2; deepIdx_ = i2; }
    pos = ruinsPos_;
    idx = ruinsIdx_;
    const uint32_t base = (uint32_t)pos.size();
    pos.insert(pos.end(), deepPos_.begin(), deepPos_.end());
    for (uint32_t i : deepIdx_) idx.push_back(base + i);
    return true;
}

void Game::buildStatic(DecorMesh& out) {
    ruins_.buildStatic(out);
    DecorMesh d;
    deep_.buildStatic(d);
    appendDecor(out, d);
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
            battle_.start(&enemyDef(Deep::encounter(enc_).enemy), L_, battleOptions());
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
            emit(StoryEvent::Teleport, 0, returnPoint_, 1.0f);
            lastRoom_ = -2;
            zoneMusic(returnPoint_ + glm::vec3(0, 1, 0));
        }
        if (stateT_ >= kFadeOut + 0.4f) {
            state_ = G_PLAY;
            stateT_ = 0;
        }
        break;
    case G_GAMEOVER:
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
    if (state_ != G_MENU && eye.x > L_.tunnel3Start.x - 3.0f && eye.x < L_.arenaCenter.x - 20.0f) {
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
