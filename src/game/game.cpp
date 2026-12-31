#include "game/game.h"

#include <glm/gtc/matrix_transform.hpp>

#include "audio/audio.h"
#include "game/props.h"

using glm::vec3;
static const vec3 X(1, 0, 0), Y(0, 1, 0), Z(0, 0, 1);

void Game::init(const Save& s, uint32_t seed, int startZone) {
    save_ = s;
    save_.clean();
    rng_ = Rng(seed);
    static Map* shared = nullptr;   // built once: they only differ in how far the doors are open
    if (!shared) {
        shared = new Map[Z_COUNT];
        facility::build(shared[Z_FACILITY]);
        btm::buildLobby(shared[Z_LOBBY]);
        btm::buildSandbox(shared[Z_SANDBOX]);
        hub::build(shared[Z_HUB]);
        monk::build(shared[Z_MONK]);
        rift::buildNexus(shared[Z_NEXUS]);
        rift::buildStage(shared[Z_STAGE]);
        for (int k = 0; k < rift::kLooks; ++k) rift::buildWorld(shared[Z_WORLD0 + k], k);
        rift::buildCity(shared[Z_CITY]);
        rift::buildOrbit(shared[Z_ORBIT]);
        rift::buildHorizon(shared[Z_HORIZON]);
        for (int k = 0; k < btm::kMaps; ++k) btm::buildArena(shared[Z_ARENA0 + k], k);
    }
    maps_ = shared;
    for (int z = 0; z < Z_COUNT; ++z) for (Door& d : maps_[z].doors) d.open = d.kind == DOOR_OPEN ? 1.0f : 0.0f;
    items_.fill(maps_[0], rng_);
    husk_.reset(maps_[0], rng_, maps_[0].marker("spawn")->pos);
    ambient_.build(maps_[0], rng_.next());
    fright_.reset(rng_.next());
    placeNotes();
    placeHeart();
    setNight(save_.night);
    fade_ = 1;
    hobs_ = Hobs();
    zone_ = startZone;
    if (zone_ != Z_FACILITY) {   // the facility's loot and dead are not here; both come back on the way in
        items_.clear();
        ambient_.build(maps_[zone_], rng_.next());
    }
    if (riftZone(zone_)) riftEnter();
    const vec3 at = maps_[zone_].marker("spawn")->pos;
    ev_.push_back({GameEvent::Teleport, 0, at, 1});
    pet_.place(at + Y * 0.3f);
}

bool Game::takeStatic(std::vector<vec3>& p, std::vector<uint32_t>& i) {
    if (!staticDirty_) return false;
    staticDirty_ = false;
    p = maps_[zone_].b.cpos;
    i = maps_[zone_].b.cidx;
    return true;
}
bool Game::takeDoors(std::vector<vec3>& p, std::vector<uint32_t>& idx) {
    if (!doorsDirty_) return false;
    doorsDirty_ = false;
    MeshData none;
    Builder b(&none);
    for (const Door& d : maps_[zone_].doors) drawDoor(b, d, true);
    p.clear();
    idx.clear();
    static const int f[6][4] = {{0, 1, 3, 2}, {4, 6, 7, 5}, {0, 4, 5, 1}, {2, 3, 7, 6}, {0, 2, 6, 4}, {1, 5, 7, 3}};
    for (const OrientedBox& o : b.cboxes) {
        const uint32_t s = (uint32_t)p.size();
        for (int k = 0; k < 8; ++k) p.push_back(o.c + o.rot * (o.h * vec3(k & 1 ? 1 : -1, k & 2 ? 1 : -1, k & 4 ? 1 : -1)));
        for (const auto& q : f) for (int k : {0, 1, 2, 0, 2, 3}) idx.push_back(s + (uint32_t)q[k]);
    }
    return true;
}
bool Game::held(vec3& h) const {
    if (husk_.state == Husk::SCARE && husk_.holding) { h = husk_.hold; return true; }
    if (stalker_.scare) { h = stalker_.hold; return true; }
    if (match_.active && match_.holding) { h = match_.hold; return true; }
    return false;
}
float Game::restHeight() const {
    if (zone_ == Z_FACILITY) return room_ >= 0 && maps_[0].rooms[room_].safe ? 0.5f : 0.35f;
    return zone_ == Z_LOBBY || zone_ == Z_SANDBOX || zone_ == Z_HUB || zone_ == Z_MONK || riftZone(zone_) ? 0.5f : 0.35f;
}
void Game::travel(int z) { if (travel_ < 0) { travel_ = z; ev_.push_back({GameEvent::Sfx, SND_ELEVATOR}); } }
void Game::placeNotes() {   // one to a room, each in its own corner
    const Map& m = maps_[0];
    std::vector<int> out;
    for (size_t i = 0; i < m.rooms.size(); ++i) if (!m.rooms[i].safe && m.rooms[i].r.w() > 7 && m.rooms[i].r.d() > 7) out.push_back((int)i);
    for (int k = 0; k < kNoteCount; ++k) {
        const Room& r = m.rooms[out[(size_t)k * out.size() / kNoteCount]];
        noteAt_[k] = m.nav.nearest({k & 1 ? r.r.x1 - 1.6f : r.r.x0 + 1.6f, 0, k & 2 ? r.r.z1 - 1.6f : r.r.z0 + 1.6f});
    }
}
bool Game::readNote(const vec3& hand) {
    if (zone_ != Z_FACILITY) return false;
    for (int k = 0; k < kNoteCount; ++k) {
        if (glm::length(hand - (noteAt_[k] + Y * 0.05f)) > 0.3f) continue;
        note_ = k;
        noteT_ = 9;
        sfx(ev_, SND_PICKUP, hand, 0.5f, 0.6f);
        if (save_.notes >> k & 1) return true;
        save_.notes |= 1 << k;
        const bool all = save_.notes == (1 << kNoteCount) - 1;
        save_.coins += all ? 325 : 25;
        saveWanted_ = true;
        sfx(ev_, all ? SND_LEVELUP : SND_COIN, hand, 0.7f);
        say(all ? "EVERY PAGE FOUND   +325" : "TORN PAGE   +25", 3);
        return true;
    }
    return false;
}
void Game::drawNotes(Builder& b, const std::vector<uint8_t>& vis, float t) {
    const Map& m = maps_[0];
    if (zone_ != Z_FACILITY) return;
    for (int k = 0; k < kNoteCount; ++k) {
        const vec3 p = noteAt_[k];
        const int room = m.roomAt(p + Y * 0.5f);
        if (glm::length(p - in_.head) > 18 || (room >= 0 && room < (int)vis.size() && !vis[room])) continue;
        const bool read = save_.notes >> k & 1;
        { auto q = b.at(p + Y * 0.012f, k * 1.7f);
          b.box({0, 0, 0}, {0.21f, 0.004f, 0.28f}, Mat(M_PLAIN, {0.85f, 0.8f, 0.64f}, 0, 0.9f, read ? 0.05f : 0.3f), 0);
          for (int i = 0; i < 6; ++i) b.box({-0.005f * (i & 1), 0.004f, -0.1f + i * 0.04f}, {0.16f - 0.02f * (i % 3), 0.001f, 0.009f}, Mat(M_PLAIN, vec3(0.08f)), 0); }
        if (!read) b.decal(p + Y * 0.02f, Y, Z, 0.8f, 0.8f, D_SOFT, {1.0f, 0.8f, 0.4f}, 0.35f + 0.15f * std::sin(t * 2.5f), 1);
    }
    if (noteT_ > 0) {
        const vec3 f = flatDir(vec3(0), in_.look * Z), r(-f.z, 0, f.x), c = in_.head + f * 0.9f + Y * 0.08f;
        { auto q = b.at(c + f * 0.02f, yawOf(-f)); b.box({0, 0, 0}, {1.0f, 0.46f, 0.01f}, Mat(M_PLAIN, {0.07f, 0.055f, 0.04f}), 0.01f); }
        for (int i = 0; i < kNoteLines; ++i) if (*kNotes[note_][i]) b.text(kNotes[note_][i], c + Y * (0.14f - i * 0.095f), r, Y, i ? 0.038f : 0.055f, i ? vec3(0.95f, 0.9f, 0.75f) : vec3(1.0f, 0.55f, 0.3f), 1.6f);
    }
}
void Game::placeHeart() {   // the best thing in the building lies where nobody wants to go
    for (int i = 0; i < 3; ++i) {   // glow sticks by the airlock
        Item g;
        g.type = L_GLOW;
        g.pos = {47.2f + i * 0.3f, 0.07f, 54.8f};
        g.spot = -2;
        g.seed = rng_.next() | 1u;
        g.room = maps_[0].roomAt(g.pos + Y * 0.3f);
        g.rest = false;
        items_.list.push_back(g);
    }
    const Marker* k = maps_[0].marker("heart");
    if (!k) return;
    Item it;
    it.type = L_HEART;
    it.pos = k->pos + Y * (kLoot[L_HEART].radius + 0.01f);
    it.spot = -2;
    it.room = maps_[0].roomAt(it.pos);
    items_.list.push_back(it);
}
void Game::feedNoise(const vec3& p, float loud) {
    ambient_.scare(p, loud);
    noise_ = std::max(noise_, std::min(1.0f, loud / 22));
    if (zone_ == Z_FACILITY) { if (huskOn_ && !caught()) husk_.hear(maps_[0], p, save_.gear & GEAR_GLOVES && glm::length(p - in_.head) < 1.2f ? loud * 0.66f : loud); } else match_.noise(p, loud * 0.8f);
}

void Game::arrive() {   // the fade is black: swap maps
    const int from = zone_;
    zone_ = travel_;
    travel_ = -1;
    hobsClose();
    staticDirty_ = true;
    doorsDirty_ = true;
    lastDoorKey_ = -1;
    if (from != zone_) { gore_.clear(); ambient_.build(maps_[zone_], rng_.next()); }   // what is left of you stays where it is
    lens_.clear();
    bloody_[0] = bloody_[1] = 0;
    hand_[0] = hand_[1] = -1;
    for (Item& it : items_.list) it.held = -1;
    GameEvent tp{GameEvent::Teleport};
    tp.amount = 1;
    if (zone_ == Z_FACILITY) {
        match_.leave();
        tp.pos = maps_[0].marker("spawn")->pos;
        if (from != Z_FACILITY && from != Z_HUB && from != Z_MONK && !riftZone(from)) if (const Marker* k = maps_[0].marker("btm")) tp.pos = flat(k->pos) + vec3(-2.2f, 0, 2.6f);
        husk_.reset(maps_[0], rng_, tp.pos);
        items_.fill(maps_[0], rng_);
        placeHeart();
        stalker_.reset();
        phase_ = N_REST;   // a tripped breaker: the fuses that are in stay in
        lever_ = 0;
        placeFuses();
        difficulty();
        fear_ = 0;
        charge_ = 1;
        cardT_ = 0;
        saveWanted_ = true;
    } else if (zone_ == Z_HUB) {
        match_.leave();
        items_.clear();
        tp.pos = maps_[Z_HUB].marker("spawn")->pos;
        saveWanted_ = true;
    } else if (zone_ == Z_MONK) {
        match_.leave();
        items_.clear();
        tp.pos = maps_[Z_MONK].marker("spawn")->pos;
        monk::Ctx c = monkCtx(0);
        hall_.enter(c, maps_[Z_MONK]);
        monkApply(c);
        saveWanted_ = true;
    } else if (riftZone(zone_)) {
        match_.leave();
        items_.clear();
        tp.pos = maps_[zone_].marker("spawn")->pos;
        riftEnter();
        saveWanted_ = true;
    } else {
        vec3 p{0};
        float yaw = 0;
        if (zone_ == Z_SANDBOX) { items_.clear(); match_.startSandbox(maps_[Z_SANDBOX], match_.sandPick, gore_, rng_); p = maps_[Z_SANDBOX].marker("spawn")->pos; }
        else if (zone_ == Z_LOBBY) { items_.clear(); match_.enter(maps_[Z_LOBBY], save_, rng_); p = maps_[Z_LOBBY].marker("spawn")->pos; }
        else match_.arrive(maps_[zone_], rng_, p, yaw);
        tp.pos = p;
        if (zone_ == Z_SANDBOX) say("Every monster is free here. Pick one at the panel.", 6);
        else if (zone_ != Z_LOBBY) say(match_.monster == 0 ? match_.beast == MODEL_NEEDLE ? "YOU ARE THE NEEDLE. Stab with your right hand." : "YOU ARE THE MONSTER. Grip a victim and pull." : match_.apes[match_.monster].name + " is " + (match_.beast == MODEL_NEEDLE ? "THE NEEDLE" : match_.beast == MODEL_HUSK ? "THE HUSK" : "THE PLUSH") + ". Hide.", 6);
        else saveWanted_ = true;
    }
    music_ = -2;
    first_ = true;
    meInit_ = false;
    room_ = std::max(0, maps_[zone_].roomAt(tp.pos + Y * 0.5f));
    pet_.place(tp.pos + Y * 0.3f);
    ev_.push_back(tp);
}
void Game::ownBody(const vec3& at, const vec3& n) {
    const Rig& rig = Rig::get(MODEL_PLAYER);
    RigInput in;   // an ape as it stands; the fall does the rest
    in.eye = at + n * 0.35f;
    in.yaw = yawOf(glm::length(flat(n)) > 0.1f ? n : Z);
    const vec3 f(std::sin(in.yaw), 0, std::cos(in.yaw)), l(std::cos(in.yaw), 0, -std::sin(in.yaw));
    in.headRot = lookRot(f - Y * 0.5f);
    for (int h = 0; h < 2; ++h) { in.hand[h] = in.eye + l * (h ? -0.35f : 0.35f) + f * 0.2f - Y * 0.5f; in.handBasis[h] = basisFT(f - Y, h ? l : -l, h); }
    Piece p;
    p.skin = save_.fur;
    p.hat = save_.hat;
    p.limbs = in;
    rig.pose(in, p.pose);
    const int arm = rng_.chance(0.5f) ? PART_ARM_L : PART_ARM_R;
    p.keep = PART_ALL & ~arm;
    p.limp = true;
    p.origin = p.pos = rig.point(p.pose, rig.chest());
    p.wound = rig.wound(p.pose, arm);
    p.radius = 0.17f;
    p.vel = n * 0.8f;
    p.spin = l * 1.5f;
    p.life = 900;
    p.blood = 0.8f;
    Piece q = p;
    gore_.add(p);
    q.keep = arm;
    q.limp = false;
    q.radius = 0.055f;
    q.origin = q.pos = glm::mix(p.wound, rig.point(p.pose, rig.hand(arm == PART_ARM_L ? 0 : 1)), 0.55f);
    q.vel = n * 2.2f + Y * 1.5f + rng_.unit();
    q.spin = rng_.unit() * 6.0f;
    gore_.add(q);
    gore_.pool(in.eye, maps_[zone_].bakeWorld, 2.1f, rng_);
}
void Game::die(vec3 at, vec3 n, const char* who) {   // one of them is finished with you
    int lost = packValue();
    std::vector<int> left = pack_;
    for (int h = 0; h < 2; ++h) if (hand_[h] >= 0) { lost += kLoot[items_.list[hand_[h]].type].value; left.push_back(items_.list[hand_[h]].type); items_.list[hand_[h]].held = -1; items_.list[hand_[h]].rest = false; hand_[h] = -1; }
    pack_.clear();
    ++save_.deaths;
    ++nightDeaths_;
    saveWanted_ = true;
    travel_ = Z_FACILITY;
    arrive();
    for (int t : left) if (t == L_FUSE) for (size_t i = 0; i < items_.list.size(); ++i) if (items_.list[i].type == L_FUSE && items_.list[i].spot == -2) { items_.list.erase(items_.list.begin() + (long)i); break; }   // that one lies by the body
    fade_ = 1;
    ownBody({at.x, std::clamp(at.y, 0.7f, 1.6f), at.z}, n);
    for (int t : left) if (t != L_HEART) {   // it spills out of the pack, next to the body
        Item it;
        it.type = t;
        it.pos = vec3(at.x, 0.5f, at.z) + n * rng_.range(0.4f, 0.8f) + flat(rng_.unit()) * 0.2f;
        it.vel = n * rng_.range(0.2f, 1.2f) + flat(rng_.unit()) * 0.5f;
        it.rest = false;
        it.seed = rng_.next() | 1u;
        it.room = maps_[0].roomAt(it.pos);
        items_.list.push_back(it);
    }
    const int r = maps_[0].roomAt(vec3(at.x, 0.5f, at.z) + n * 0.4f);
    say(lost > 0 && r >= 0 ? std::string("Loot worth ") + std::to_string(lost) + " lies by your body: " + maps_[0].rooms[r].name : std::string("The night starts again. The fuses you put in are still there."), 9);
    card(std::string(who) + " GOT YOU", "NIGHT " + std::to_string(save_.night) + " IS NOT OVER", 5, {1.0f, 0.15f, 0.1f});
}

// ---------------------------------------------------------------------------------------------- hands
void Game::sell(int type, const vec3& p) {
    const int v = kLoot[type].value;
    save_.coins += v;
    save_.soldValue += v;
    coinFx_ = 1.6f;
    coinPos_ = p + vec3(0, 0.35f, 0);
    coinText_ = "+" + std::to_string(v);
    sfx(ev_, SND_COIN, p, 0.8f, 0.9f + 0.1f * rng_.f() + std::min(0.4f, v / 400.0f));
    saveWanted_ = true;
    const Contract& c = kContract[save_.contract];
    if (type == c.loot && ++save_.progress >= c.count) {
        save_.coins += c.reward;
        ++save_.contracts;
        save_.progress = 0;
        save_.contract = (save_.contract + 1) % kContracts;
        sfx(ev_, SND_LEVELUP, p, 0.9f);
        say("CONTRACT DONE   +" + std::to_string(c.reward) + " SPACECOINS", 4);
    }
}
int Game::sellPack() {
    const int v = packValue();
    if (pack_.empty()) return 0;
    for (int t : pack_) if (t != L_FUSE) sell(t, maps_[0].marker("sell")->pos);
    save_.bestHaul = std::max(save_.bestHaul, v);
    pack_.erase(std::remove_if(pack_.begin(), pack_.end(), [](int t) { return t != L_FUSE; }), pack_.end());
    coinText_ = "+" + std::to_string(v);
    return v;
}
void Game::hands(float dt) {
    const Marker* bowl = zone_ == Z_FACILITY ? maps_[0].marker("sell") : nullptr;
    const vec3 f(std::sin(meYaw_), 0, std::cos(meYaw_));
    const bool free = !caught() && !match_.playerMonster() && match_.playerAlive();
    for (int h = 0; h < 2; ++h) {
        HandIn& in = in_.hands[h];
        const bool grip = in.gripping();
        const vec3 rel = in.pos - in_.head;
        const bool shoulder = glm::dot(rel, f) < -0.02f && rel.y > -0.32f && rel.y < 0.3f && glm::length(rel) < 0.55f;
        // slaps are loud: how fast was the hand when it landed
        if (in_.touch[h] && !wasTouch_[h]) {
            const float v = glm::length(lastVel_[h]);
            if (v > 0.5f) sfx(ev_, SND_SLAP, in.pos, std::clamp(v * 0.16f, 0.08f, 0.7f), rng_.range(0.85f, 1.15f));
            const float loud = std::min(24.0f, (v - 0.9f) * 6.5f);
            if (loud > 1 && !caught()) feedNoise(in.pos, loud);
        }
        wasTouch_[h] = in_.touch[h];
        lastVel_[h] = in.vel;
        if (grip && !wasGrip_[h] && hand_[h] < 0 && free && !(petOut() && pet_.held == h)) {
            const int k = items_.nearest(in.pos, 0.17f);
            if (k < 0 && petOut() && pet_.grab(h, in)) {
                sfx(ev_, SND_SQUEAK, in.pos, 0.35f, 1.4f);
                ev_.push_back({GameEvent::Haptic, h, {}, 0.3f});
            } else if (k < 0 && readNote(in.pos)) {
            } else if (k >= 0) {
                hand_[h] = k;
                Item& it = items_.list[k];
                it.held = h;
                it.spot = -1;
                holdRot_[h] = glm::inverse(in.rot) * it.rot;
                sfx(ev_, SND_PICKUP, in.pos, 0.5f, it.type == L_ROCK ? 0.8f : 1.1f);
                ev_.push_back({GameEvent::Haptic, h, {}, 0.4f});
                if (danger()) say(it.type == L_FUSE ? std::string("A FUSE   take it to the REACTOR") : it.type == L_BATTERY ? std::string("BATTERY   14   trigger fills your lamp") : it.type == L_GLOW ? std::string("GLOW STICK   trigger cracks it") : it.type == L_ALARM ? std::string("ALARM CLOCK   trigger winds it up") : it.type == L_HEART ? std::string("BEATING HEART   300   it will not be quiet") : std::string(kLoot[it.type].name) + "   " + std::to_string(kLoot[it.type].value), it.type >= L_ALARM ? 3.0f : 1.6f);
                if (it.type == L_HEART) { bloody_[h] = 1; gore_.burst(it.pos, Y, 12, 1.0f, rng_); sfx(ev_, SND_SQUELCH, it.pos, 0.8f); }
            } else if (shoulder && !pack_.empty()) {   // out of the pack
                Item it;
                it.type = pack_.back();
                pack_.pop_back();
                it.pos = in.pos;
                it.held = h;
                it.seed = rng_.next() | 1u;
                hand_[h] = (int)items_.list.size();
                holdRot_[h] = glm::quat(1, 0, 0, 0);
                items_.list.push_back(it);
                sfx(ev_, SND_PICKUP, in.pos, 0.5f);
                ev_.push_back({GameEvent::Haptic, h, {}, 0.4f});
            }
        }
        if (hand_[h] >= 0) {
            const int k = hand_[h];
            Item& it = items_.list[k];
            if (it.type == L_GLOW && !it.spent && in.shooting()) {
                it.spent = true;
                sfx(ev_, SND_CRACK, in.pos, 0.6f, 1.6f);
                ev_.push_back({GameEvent::Haptic, h, {}, 0.5f});
            }
            if (it.type == L_BATTERY && in.shooting() && charge_ < 0.95f) {   // into the lamp with it
                charge_ = std::min(1.0f, charge_ + 0.5f);
                sfx(ev_, SND_CRANK, in.pos, 0.5f, 1.7f);
                ev_.push_back({GameEvent::Haptic, h, {}, 0.6f});
                say("LAMP " + std::to_string((int)std::lround(charge_ * 100)) + "%", 2);
                items_.list.erase(items_.list.begin() + k);
                hand_[h] = -1;
                if (hand_[1 - h] > k) --hand_[1 - h];
                wasGrip_[h] = grip;
                continue;
            }
            if (it.type == L_ALARM && !it.spent && in.shooting()) {   // the trigger winds it up
                it.spent = true;
                it.ring = kRing + kFuse;
                sfx(ev_, SND_CRANK, in.pos, 0.6f, 1.5f);
                ev_.push_back({GameEvent::Haptic, h, {}, 0.6f});
                say("It is ticking. THROW IT.", 2.5f);
            }
            it.pos = in.pos + in.rot * vec3(0, -0.03f, -0.07f);
            it.rot = in.rot * holdRot_[h];
            it.room = room_;
            if (!grip || !free) {
                it.held = -1;
                hand_[h] = -1;
                it.rest = false;
                it.vel = in.vel * 1.15f / std::sqrt(std::max(0.7f, kLoot[it.type].weight));
                it.thrown = true;
                it.spin = rng_.unit() * std::min(12.0f, glm::length(in.vel) * 3);
                auto erase = [&] { items_.list.erase(items_.list.begin() + k); for (int o = 0; o < 2; ++o) if (hand_[o] > k) --hand_[o]; };
                if (bowl && it.type != L_FUSE && glm::length(it.pos - bowl->pos) < 0.62f) { sell(it.type, it.pos); erase(); }
                else if (shoulder && free && it.ring <= 0) {
                    if ((int)pack_.size() < kPack) { pack_.push_back(it.type); sfx(ev_, SND_DROP, in.pos, 0.5f, 1.3f); ev_.push_back({GameEvent::Haptic, h, {}, 0.5f}); say("PACK " + std::to_string(pack_.size()) + " / " + std::to_string(kPack) + "   worth " + std::to_string(packValue()), 1.8f); erase(); }
                    else say("Your pack is full", 1.5f);
                }
            }
        }
        wasGrip_[h] = grip;
    }
    // things that were thrown into the bowl count too
    if (bowl) for (size_t i = 0; i < items_.list.size(); ++i) { const Item& it = items_.list[i]; if (it.held < 0 && it.type != L_FUSE && it.spot < 0 && std::hypot(it.pos.x - bowl->pos.x, it.pos.z - bowl->pos.z) < 0.5f && it.pos.y > bowl->pos.y - 0.12f && it.pos.y < bowl->pos.y + 0.25f) { sell(it.type, it.pos); items_.list.erase(items_.list.begin() + (long)i); for (int o = 0; o < 2; ++o) if (hand_[o] > (int)i) --hand_[o]; break; } }
    (void)dt;
}

void Game::bloodyHands(float dt) {   // hands that touched blood leave prints
    const CollisionWorld& w = maps_[zone_].bakeWorld;
    for (int h = 0; h < 2; ++h) {
        const HandIn& in = in_.hands[h];
        if (!in.active) continue;
        for (const Piece& q : gore_.pieces) if (q.heldBy == h) bloody_[h] = 1;
        bloody_[h] = std::max(0.0f, bloody_[h] - dt * 0.02f);
        if (!in_.touch[h] || wasTouch_[h]) continue;
        const float wet = gore_.wetAt(in.pos);
        const glm::mat3 hb = basisFromGrip(in.rot, h);
        if (wet > 0.1f) { if (bloody_[h] < 0.5f) sfx(ev_, SND_SPLAT, in.pos, 0.35f, 1.3f); bloody_[h] = std::max(bloody_[h], wet); }
        if (bloody_[h] < 0.12f) continue;
        CastHit best;
        best.distance = 0.3f;
        bool hit = false;
        for (const vec3& d : {vec3(-hb[1]), -Y, glm::normalize(in.pos - in_.head + vec3(0, 1e-3f, 0))}) { CastHit c; if (w.raycast(in.pos - d * 0.06f, d, best.distance, c)) { best = c; hit = true; } }
        if (!hit) continue;
        gore_.mark(best.point, best.normal, hb[2], h ? 0.22f : -0.22f, 0.24f, D_HAND, std::min(0.95f, bloody_[h]));
        bloody_[h] -= 0.09f;
    }
}
void Game::lens(float k) {
    if (save_.comfort) k *= 0.4f;
    for (int i = 0; i < (int)(k * 9) && lens_.size() < 26; ++i) { const float a = rng_.range(0, 6.28f), q = rng_.range(0.38f, 0.85f);   // mostly at the edge of what you see
        lens_.push_back({std::cos(a) * q, std::sin(a) * q * 0.8f, rng_.range(0.04f, 0.15f) * (0.6f + 0.4f * k), 0, rng_.chance(0.5f) ? (int)D_SPECK : rng_.chance(0.3f) ? (int)D_DRIP : (int)D_BLOOD}); }
}
void Game::doors(float dt) {
    Map& m = maps_[zone_];
    int key = 0, n = 0;
    float blast = 0;
    for (const Door& d : m.doors) if (d.kind == DOOR_BLAST) blast += d.open > 0.02f;
    for (Door& d : m.doors) {
        if (d.kind == DOOR_OPEN) continue;
        ++n;
        const float near = xzDist(in_.head, d.pos);
        bool want = near < (d.kind == DOOR_BLAST ? 2.6f : 3.0f) && !d.locked;
        if (d.kind == DOOR_BLAST) {
            if (want && d.open <= 0.02f && blast > 0) want = false;       // only one side of the airlock at a time
            if (want && d.open <= 0.02f) blast += 1;
        }
        const float was = d.open;
        d.open = approach(d.open, want ? 1.0f : 0.0f, dt * (d.kind == DOOR_BLAST ? 1.3f : 2.6f));
        if (was <= 0 && d.open > 0) { sfx(ev_, d.kind == DOOR_BLAST ? SND_ALARM : SND_DOOR, d.pos + Y, 0.45f); if (d.kind == DOOR_BLAST) sfx(ev_, SND_DOOR, d.pos + Y, 0.9f, 0.6f); }
        if (was >= 1 && d.open < 1) sfx(ev_, SND_DOOR, d.pos + Y, d.kind == DOOR_BLAST ? 0.9f : 0.5f, d.kind == DOOR_BLAST ? 0.55f : 0.9f);
        if (d.open < 0.85f) key |= 1 << (n % 30);
    }
    if (key != lastDoorKey_) { lastDoorKey_ = key; doorsDirty_ = true; }
}

bool Game::wearingMonster() const {
    if (match_.playerMonster()) return true;
    if (zone_ != Z_LOBBY) return false;
    const int room = maps_[Z_LOBBY].roomAt({in_.head.x, 0.5f, in_.head.z});
    return room >= 0 && maps_[Z_LOBBY].rooms[room].name == btm::kDenNames[save_.monster / 3];
}
// ---------------------------------------------------------------------------------------------- the player's own body
void Game::body() {
    const vec3 look = in_.look * Z;
    const float want = glm::length(flat(look)) > 0.25f ? yawOf(look) : meYaw_;
    if (!meInit_) { meYaw_ = want; meInit_ = true; }
    const float d = std::remainder(want - meYaw_, 6.2831853f), slack = 0.6f;
    if (std::fabs(d) > slack) meYaw_ += d - std::copysign(slack, d);
    meYaw_ += std::remainder(want - meYaw_, 6.2831853f) * std::min(1.0f, in_.dt * 1.5f);
    const bool mon = wearingMonster();
    int fur = 0;
    const int model = mon ? monsterModel(myMonster()) : myModel(fur);
    const float S = mon ? Match::kPlushScale : 1.0f;
    RigInput r;
    r.scale = S;
    r.yaw = meYaw_;
    r.eye = in_.head;
    r.headRot = in_.look;
    const float floorY = std::max(0.0f, in_.head.y > 3.0f ? in_.head.y - 0.8f : 0.0f);
    r.lean = std::acos(std::clamp((in_.head.y - floorY - 0.24f * S) / (0.48f * S), 0.12f, 1.0f));   // low head: the back goes flat instead of through the floor
    for (int h = 0; h < 2; ++h) {
        const HandIn& in = in_.hands[h];
        const vec3 l(std::cos(meYaw_), 0, -std::sin(meYaw_));
        if (in.active) { r.hand[h] = in.pos + in.rot * vec3(0, 0.0f, 0.045f); r.handBasis[h] = basisFromGrip(in.rot, h); r.curl[h] = std::clamp(0.1f + 0.9f * std::max(in.squeeze, in.trigger * 0.6f), 0.0f, 1.0f); }
        else { r.hand[h] = in_.head + l * (h ? -0.3f : 0.3f) + vec3(0, -0.5f, 0); r.handBasis[h] = basisFT({std::sin(meYaw_), -0.5f, std::cos(meYaw_)}, h ? l : -l, h); }
    }
    r.jaw = std::max(in_.hands[0].trigger, in_.hands[1].trigger);
    r.tail = -lastVel_[0] * 0.05f;
    meIn_ = r;
    Rig::get(model).pose(r, me_);
}

// ---------------------------------------------------------------------------------------------- one frame
void Game::update(const Input& in) {
    const float dt = in.dt;
    time_ += dt;
    in_ = in;
    for (int h = 0; h < 2; ++h) {
        in_.hands[h].vel = first_ ? vec3(0) : glm::clamp((in.hands[h].pos - prevHand_[h]) / std::max(dt, 1e-4f), vec3(-14), vec3(14));
        prevHand_[h] = in.hands[h].pos;
        if (handMissing(h)) in_.hands[h] = HandIn();
    }
    first_ = false;
    Map& m = maps_[zone_];
    const int rm = m.roomAt(in.head);
    if (rm >= 0) room_ = rm;
    if (in.lamp && !wasLamp_) { lamp_ = !lamp_; ev_.push_back({GameEvent::Sfx, SND_CLICK, {}, 1.4f, 0.5f}); }
    wasLamp_ = in.lamp;
    noise_ = std::max(0.0f, noise_ - dt * 0.8f);
    shake_ = std::max(0.0f, shake_ - dt * 1.6f);
    sayT_ = std::max(0.0f, sayT_ - dt);
    coinFx_ = std::max(0.0f, coinFx_ - dt);
    noteT_ = std::max(0.0f, noteT_ - dt);
    fade_ = approach(fade_, travel_ >= 0 ? 1.0f : 0.0f, dt * 2.4f);
    if (travel_ >= 0 && fade_ >= 1) arrive();

    uiMesh_ = MeshData();
    HandIn uiHands[2] = {in_.hands[0], in_.hands[1]};
    hobsUpdate(dt, uiHands);
    ui_.frame(uiHands, &ev_);
    riftUpdate(dt);
    body();
    doors(dt);
    bloodyHands(dt);
    hands(dt);
    if (petOut()) pet_.update(dt, maps_[zone_].bakeWorld, in_.head, in_.hands, caught(), ev_);
    std::vector<Bang> bangs;
    CollisionWorld& w = maps_[zone_].bakeWorld;
    items_.update(dt, w, maps_[zone_], bangs, &ev_);
    for (const Bang& b : bangs) { if (!b.ring) sfx(ev_, SND_CLANG, b.pos, std::min(0.9f, b.loud * 0.045f), 0.8f + 0.4f * rng_.f()); feedNoise(b.pos, b.loud); }
    // a heart that is carried beats, and it beats loudly
    bool heart = false;
    for (int t : pack_) heart |= t == L_HEART;
    for (int h = 0; h < 2; ++h) heart |= hand_[h] >= 0 && items_.list[hand_[h]].type == L_HEART;
    vec3 heartAt = in_.head - Y * 0.3f;
    if (!heart && zone_ == Z_FACILITY) for (const Item& it : items_.list) if (it.type == L_HEART && glm::length(it.pos - in_.head) < 14) heartAt = it.pos;
    if ((heart || heartAt != in_.head - Y * 0.3f) && (pulse_ -= dt) < 0) {
        pulse_ = heart ? 0.8f : 0.95f;
        sfx(ev_, SND_HEARTBEAT, heartAt, heart ? 0.9f : 0.5f, 1.15f);
        if (heart) { if (danger()) feedNoise(in_.head, 7.5f); ev_.push_back({GameEvent::Haptic, -1, {}, 0.25f}); }
    }
    ambient_.update(dt, maps_[zone_], in_.head, zone_ == Z_LOBBY || zone_ == Z_SANDBOX || zone_ == Z_MONK || riftZone(zone_) || (zone_ == Z_FACILITY && !danger()) || caught(), ev_);
    for (size_t i = 0; i < lens_.size();) { Splat& q = lens_[i]; q.age += dt; q.y -= dt * 0.02f * q.size * 8; if (q.age > 5) { q = lens_.back(); lens_.pop_back(); } else ++i; }
    gore_.update(dt, w, rng_, &ev_);
    for (const Piece& p : gore_.pieces) if (p.heldBy == 20) bloody_[1] = 1;
    for (Piece& p : gore_.pieces) if (p.heldBy == 0 || p.heldBy == 1) {
        const HandIn& h = in_.hands[p.heldBy];
        if (!p.gripSet) { p.gripSet = true; p.grip = glm::inverse(h.rot) * p.rot; }
        p.pos = glm::mix(p.pos, h.pos, std::min(1.0f, dt * 30));
        p.rot = h.rot * p.grip;
        p.rest = false;
        p.vel = h.vel;
    }
    shift(dt);
    tracker(dt);
    if (travel_ < 0) panels();

    flicker_ = 1;
    int music = MUS_HUB;
    if (zone_ == Z_FACILITY) {
        const bool out = danger();
        if (stalker_.scare) {
            stalker_.updateScare(dt, ev_);
            if (stalker_.impact) { stalker_.impact = false; shake_ = 1.5f; lens(1); gore_.burst(in_.head + in_.look * Z * 0.35f - Y * 0.1f, -(in_.look * Z), 120, 2.6f, rng_); }
            if (stalker_.scareDone) { stalker_.scare = false; const vec3 q = stalker_.hold, n = -stalker_.face; die(q, -n, "THE PLUSH"); return; }
        } else if (huskOn_ && save_.night >= 2) {
            Stalker::View v;
            v.head = in_.head;
            v.look = in_.look * Z;
            v.lamp = lamp_ && charge_ > 0;
            v.on = out && !caught() && travel_ < 0 && phase_ != N_REST;
            v.comfort = save_.comfort;
            v.power = mainsLevel() * fright_.light();
            if (stalker_.update(dt, maps_[0], rng_, v, ev_)) {
                if (charmSaves(stalker_.walk.pos)) stalker_.leave(30);
                else { stalker_.startScare(maps_[0], in_.head, in_.look * Z, ev_); music_ = MUS_NONE; }
            }
        }
        if (huskOn_ && !stalker_.scare) {
            if (caught()) {
                husk_.updateScare(dt, maps_[0], rng_, in_.look * Z, save_.comfort, ev_);
                if (husk_.impact) {
                    husk_.impact = false;
                    shake_ = 1.5f;
                    const vec3 q = husk_.wallPoint, n = husk_.wallNormal;
                    gore_.splash(q, n, 2.1f, w, rng_);
                    gore_.burst(q + n * 0.12f, n, 190, 3.6f, rng_);
                    gore_.chunks(q + n * 0.12f, n, 26, 2.8f, rng_);
                    gore_.pool(q + n * 0.5f, w, 1.6f, rng_);
                    sfx(ev_, SND_CRUNCH, q, 1, 0.8f);
                    sfx(ev_, SND_SPLAT, q, 1, 0.7f);
                    lens(1);
                }
                if (husk_.scareDone) { die(husk_.wallPoint, husk_.wallNormal, "THE HUSK"); return; }
            } else {
                if (husk_.update(dt, maps_[0], rng_, out && travel_ < 0 ? &in_.head : nullptr, ev_)) {
                    if (charmSaves(husk_.walk.pos)) husk_.reset(maps_[0], rng_, in_.head);
                    else {
                        husk_.startScare(maps_[0], in_.head, in_.look * Z, ev_);
                        shake_ = 0.8f;
                        music_ = MUS_NONE;
                    }
                }
                const float d = glm::length(husk_.walk.pos - flat(in_.head));
                if (out && d < 16) {   // the lamps do not like it either
                    const float k = (1 - d / 16) * (husk_.state == Husk::HUNT ? 1.0f : 0.45f), n = std::sin(time_ * 31) * std::sin(time_ * 47.3f) + 0.5f * std::sin(time_ * 13.1f);
                    if (n > 0.55f - 0.3f * k) flicker_ = 1 - 0.75f * k;
                    if ((beat_ -= dt) < 0) { beat_ = 0.45f + 0.05f * d; ev_.push_back({GameEvent::Sfx, SND_HEARTBEAT, {}, 1, 0.9f * (1 - d / 16)}); ev_.push_back({GameEvent::Haptic, -1, {}, 0.12f * (1 - d / 16)}); }
                }
            }
        }
        fright_.update(dt, maps_[0], in_.head, in_.look * Z, out && !caught() && huskOn_ && travel_ < 0, ev_);
        flicker_ *= fright_.light();
        music = caught() ? MUS_NONE : !out ? MUS_HUB : husk_.state == Husk::HUNT || phase_ == N_ESCAPE ? MUS_CHASE : MUS_BASE;
        // the store rooms fill up again while nobody is looking
        if ((refill_ += dt) > 4 && !maps_[0].loot.empty()) {
            refill_ = 0;
            const int k = rng_.i((int)maps_[0].loot.size());
            const LootSpot& sp = maps_[0].loot[k];
            bool used = maps_[0].roomAt(sp.pos) == room_;
            for (const Item& it : items_.list) used |= it.spot == k;
            if (!used && items_.list.size() < maps_[0].loot.size()) { Item it; it.type = rollLoot(sp.tier, rng_); it.pos = sp.pos + vec3(0, kLoot[it.type].radius + 0.02f, 0); it.spot = k; it.seed = rng_.next() | 1u; it.room = maps_[0].roomAt(it.pos); it.rest = false; items_.list.push_back(it); }
        }
        if (music != music_) { music_ = music; ev_.push_back({GameEvent::Music, music}); }
    } else if (zone_ == Z_HUB) {
        if (music_ != MUS_HUB) { music_ = MUS_HUB; ev_.push_back({GameEvent::Music, MUS_HUB}); ev_.push_back({GameEvent::Sfx, SND_SWELL, {}, 0.8f, 1.5f}); }
    } else if (riftZone(zone_)) {
        const int want = zone_ == Z_NEXUS || zone_ == Z_STAGE ? MUS_NEXUS : zone_ == Z_CITY ? MUS_RIFT : zone_ == Z_HORIZON ? MUS_HORIZON : MUS_INCURSION;   // the song goes on through the end, and round again
        if (music_ != want) { music_ = want; ev_.push_back({GameEvent::Music, want}); }
    } else if (zone_ == Z_MONK) {
        monkUpdate(dt);
        if (music_ != MUS_MONK) { music_ = MUS_MONK; ev_.push_back({GameEvent::Music, MUS_MONK}); }
    } else {
        PlayerView pv{in_.head, in_.look, in_.hands, &me_, &meIn_};
        const float red0 = match_.red;
        const int before = save_.coins;
        if (travel_ < 0 && match_.update(dt, maps_[zone_], gore_, rng_, pv, save_, ev_)) travel(match_.wantZone());
        if (save_.coins != before) saveWanted_ = true;
        const int kills = match_.active && match_.monster == 0 && !match_.apes.empty() ? match_.apes[0].kills : 0;
        if (kills > kills_) { bloody_[0] = bloody_[1] = 1; lens(match_.red > red0 ? 1.0f : 0.45f); }
        else if (match_.red > red0 + 0.3f) lens(1);
        kills_ = kills;
        if (music_ == -2) { music_ = 0; ev_.push_back({GameEvent::Music, match_.sandbox || match_.state == Match::LOBBY || match_.state == Match::PICK ? MUS_GAMES : MUS_BASE}); }
        if (match_.red > 0.9f) shake_ = std::max(shake_, 1.0f);
        if (match_.monster > 0 && match_.state == Match::ROUND && match_.playerAlive()) { const float d = glm::length(match_.apes[match_.monster].eye - in_.head); if (d < 15 && (beat_ -= dt) < 0) { beat_ = 0.45f + 0.05f * d; ev_.push_back({GameEvent::Sfx, SND_HEARTBEAT, {}, 1, 0.9f * (1 - d / 15)}); } if (d < 9) flicker_ = 1 - 0.4f * std::max(0.0f, std::sin(time_ * 37) * std::sin(time_ * 23)); }
    }
}

// ---------------------------------------------------------------------------------------------- panels
void Game::buy(uint32_t& owned, int& worn, int k, const ShopItem& it, const vec3& p) {
    if (owned >> k & 1u) { worn = k; sfx(ev_, SND_CONFIRM, p, 0.7f); saveWanted_ = true; return; }
    if (save_.coins < it.cost) { sfx(ev_, SND_BUZZ, p, 0.8f); say("You need " + std::to_string(it.cost - save_.coins) + " more spacecoins", 2); return; }
    save_.coins -= it.cost;
    owned |= 1u << k;
    worn = k;
    saveWanted_ = true;
    sfx(ev_, SND_LEVELUP, p, 0.8f);
    say(std::string(it.name) + " is yours", 2.5f);
}
void Game::panels() {
    Builder b(&uiMesh_);
    const Map& m = maps_[zone_];
    auto near = [&](const char* n, float d) -> const Marker* { const Marker* k = m.marker(n); return k && glm::length(k->pos - in_.head) < d ? k : nullptr; };
    const vec3 amber(1.0f, 0.7f, 0.25f), red(1.0f, 0.25f, 0.18f), green(0.35f, 1.0f, 0.5f), blue(0.35f, 0.75f, 1.0f), grey(0.7f, 0.75f, 0.8f);
    auto price = [&](uint32_t owned, int worn, int k, const ShopItem& it) { return worn == k ? std::string("WORN") : owned >> k & 1u ? std::string("WEAR") : std::to_string(it.cost) + " SPACECOINS"; };
    auto coins = [&](float x, float y) { ui_.text(x, y, 0.05f, std::to_string(save_.coins) + " SPACECOINS", amber, 0, 1.2f); };
    shiftPanels(b);
    hobsPanels(b);
    if (const Marker* k = near("wardrobe", 9)) {
        ui_.begin(b, k->pos, k->yaw, 2.7f, 2.2f, "WARDROBE", amber);
        coins(1.0f, 1.02f);
        for (int i = 0; i < kHats; ++i) {
            const float x = -1.10f + (i % 6) * 0.44f, y = 0.42f - (i / 6) * 0.34f;
            const bool mask = i == kMaskHat && save_.best <= kNights, locked = (i == kEarlyHat && !save_.early) || mask;
            if (ui_.button(x, y, 0.41f, 0.15f, kHatShop[i].name, save_.hat == i ? green : save_.hats >> i & 1u ? blue : amber, true, save_.hat == i)) {
                if (locked) { sfx(ev_, SND_BUZZ, k->pos, 0.8f); say(mask ? "Survive night 5 to earn it" : "It comes in the early access pack, below", 2.5f); }
                else buy(save_.hats, save_.hat, i, kHatShop[i], k->pos);
            }
            ui_.text(x, y - 0.12f, 0.035f, mask ? std::string("NIGHT 5") : locked ? std::string("IN THE PACK") : price(save_.hats, save_.hat, i, kHatShop[i]), grey);
        }
        ui_.text(0, -0.27f, 0.05f, "FUR", amber);
        for (int i = 0; i < kFurs; ++i) {
            const float x = -0.8f + i * 0.8f;
            if (ui_.button(x, -0.43f, 0.7f, 0.17f, kFurShop[i].name, save_.fur == i ? green : save_.furs >> i & 1u ? blue : amber, true, save_.fur == i)) buy(save_.furs, save_.fur, i, kFurShop[i], k->pos);
            ui_.text(x, -0.57f, 0.035f, price(save_.furs, save_.fur, i, kFurShop[i]), grey);
        }
        const std::string label = !save_.buddy ? "MONSTER PLUSHIE   " + std::to_string(kPlushieCost) + " SPACECOINS" : save_.buddyOn ? std::string("PLUSHIE: FOLLOWING YOU") : std::string("PLUSHIE: CALL IT");
        if (ui_.button(save_.buddy ? -0.45f : 0.0f, -0.73f, 1.5f, 0.17f, label, save_.buddyOn ? green : save_.buddy ? blue : amber, true, save_.buddyOn != 0)) {
            if (!save_.buddy) {
                if (save_.coins < kPlushieCost) { sfx(ev_, SND_BUZZ, k->pos, 0.8f); say("You need " + std::to_string(kPlushieCost - save_.coins) + " more spacecoins", 2); }
                else { save_.coins -= kPlushieCost; save_.buddy = save_.buddyOn = 1; saveWanted_ = true; pet_.place(in_.head); sfx(ev_, SND_LEVELUP, k->pos, 0.8f); say("The monster plushie is yours", 2.5f); }
            } else {
                save_.buddyOn = !save_.buddyOn;
                if (save_.buddyOn) pet_.place(in_.head);
                pet_.held = -1;
                saveWanted_ = true;
                sfx(ev_, SND_CONFIRM, k->pos, 0.7f);
            }
        }
        if (save_.buddy && ui_.button(0.85f, -0.73f, 0.8f, 0.17f, std::string("COLOUR: ") + kPlushieNames[save_.buddySkin], blue)) { save_.buddySkin = (save_.buddySkin + 1) % kPlushieSkins; saveWanted_ = true; sfx(ev_, SND_CONFIRM, k->pos, 0.6f, 1.2f); }
        if (ui_.button(0, -0.93f, 2.2f, 0.17f, !save_.early ? "EARLY ACCESS PACK:  BADGE + CAP + PLUSHIE   FREE" : save_.badge ? std::string("EARLY ACCESS BADGE: ON") : std::string("EARLY ACCESS BADGE: OFF"), !save_.early ? amber : save_.badge ? green : grey, true, !save_.early)) {
            if (!save_.early) {
                save_.early = save_.badge = save_.buddy = save_.buddyOn = 1;
                save_.hats |= 1u << kEarlyHat;
                save_.hat = kEarlyHat;
                pet_.place(in_.head);
                sfx(ev_, SND_LEVELUP, k->pos, 0.9f);
                say("Welcome, early one. Badge, cap and plushie are yours", 4);
            } else { save_.badge = !save_.badge; sfx(ev_, SND_CONFIRM, k->pos, 0.7f); }
            saveWanted_ = true;
        }
        ui_.text(0, -1.06f, 0.033f, "the mirror is behind you", grey);
        ui_.end();
    }
    if (const Marker* k = near("monsters", 9)) {
        ui_.begin(b, k->pos, k->yaw, 2.4f, 1.4f, "YOUR MONSTER", red);
        coins(0, 0.50f);
        for (int i = 0; i < kMonsters; ++i) {
            const float x = (i / 3 - 1) * 0.77f, y = 0.28f - (i % 3) * 0.32f;
            if (ui_.button(x, y, 0.74f, 0.17f, kMonsterShop[i].name, save_.monster == i ? green : save_.monsters >> i & 1u ? blue : red, true, save_.monster == i)) buy(save_.monsters, save_.monster, i, kMonsterShop[i], k->pos);
            ui_.text(x, y - 0.125f, 0.035f, price(save_.monsters, save_.monster, i, kMonsterShop[i]), grey);
        }
        ui_.text(0, -0.62f, 0.035f, "worn when you are picked in BE THE MONSTER", grey);
        ui_.end();
    }
    if (const Marker* k = near("sellboard", 10)) {
        ui_.begin(b, k->pos, k->yaw, 2.3f, 1.7f, "WE BUY", green);
        for (int i = 0; i < L_FUSE; ++i) {
            const float x = i < 8 ? -1.05f : 0.08f, y = 0.63f - (i % 8) * 0.095f;
            ui_.text(x, y, 0.045f, kLoot[i].name, vec3(0.95f), 1);
            ui_.text(x + 0.72f, y, 0.045f, std::to_string(kLoot[i].value), amber, 1, 1.2f);
        }
        ui_.text(0, -0.20f, 0.05f, "PACK  " + std::to_string(pack_.size()) + " / " + std::to_string(kPack) + "     WORTH  " + std::to_string(packValue()), grey);
        if (ui_.button(0, -0.40f, 1.3f, 0.2f, pack_.empty() ? "YOUR PACK IS EMPTY" : "SELL EVERYTHING IN THE PACK", green, !pack_.empty())) sellPack();
        ui_.text(0, -0.60f, 0.035f, "or let go of a thing above the bowl on the counter", grey);
        coins(0, -0.74f);
        ui_.end();
    }
    if (const Marker* k = near("contracts", 9)) {
        const Contract& c = kContract[save_.contract];
        const Contract& n = kContract[(save_.contract + 1) % kContracts];
        ui_.begin(b, k->pos, k->yaw, 1.7f, 1.25f, "CONTRACT", amber);
        ui_.text(0, 0.32f, 0.075f, std::to_string(c.count) + " x " + kLoot[c.loot].name, vec3(1), 0, 1.3f);
        ui_.text(0, 0.21f, 0.036f, c.text, grey);
        ui_.bar(0, 0.09f, 1.3f, 0.08f, save_.progress / (float)c.count, green);
        ui_.text(0, -0.02f, 0.045f, std::to_string(save_.progress) + " / " + std::to_string(c.count) + "  DELIVERED", vec3(0.95f));
        ui_.text(0, -0.14f, 0.06f, "BONUS  " + std::to_string(c.reward) + " SPACECOINS", amber, 0, 1.3f);
        ui_.text(0, -0.26f, 0.034f, std::string("next: ") + std::to_string(n.count) + " x " + kLoot[n.loot].name + "      finished: " + std::to_string(save_.contracts), grey);
        if (ui_.button(0, -0.43f, 0.9f, 0.15f, "SKIP  (10 SPACECOINS)", red, save_.coins >= 10)) { save_.coins -= 10; save_.progress = 0; save_.contract = (save_.contract + 1) % kContracts; saveWanted_ = true; }
        ui_.end();
    }
    if (const Marker* k = near("computer", 9)) {
        ui_.begin(b, k->pos + vec3(0.02f, 0, 0), k->yaw, 2.7f, 1.45f, "SECTOR 9 COMPUTER", blue);
        static const char* tabs[4] = {"FEEDS", "NAME", "SETTINGS", "RECORDS"};
        for (int i = 0; i < 4; ++i) if (ui_.button(-0.99f + i * 0.66f, 0.50f, 0.6f, 0.13f, tabs[i], blue, true, tab_ == i)) tab_ = i;
        if (tab_ == 0) {   // the plan of the building, with a guess where it is
            for (const Room& R : m.rooms) {
                const float sx = 0.0195f, sy = 0.0128f, x = (R.r.mid().x - 52) * sx, y = -(R.r.mid().z - 45) * sy - 0.12f;
                const bool here = room_ >= 0 && &m.rooms[room_] == &R, it = huskOn_ && m.roomAt(husk_.walk.pos + Y * 0.5f) == (int)(&R - &m.rooms[0]);
                auto s = b.at(k->pos + vec3(0.02f, 0, 0) + vec3(std::cos(k->yaw), 0, -std::sin(k->yaw)) * x + Y * y, k->yaw);
                b.box({0, 0, 0.004f}, {R.r.w() * sx * 0.47f, R.r.d() * sy * 0.45f, 0.004f}, Mat(M_PLAIN, here ? green : it ? red : R.safe ? amber * 0.6f : vec3(0.1f, 0.28f, 0.38f), 0, 1, here || it ? 1.2f : 0.5f), 0);
                if (R.r.w() > 11) b.text(R.name, {0, 0, 0.012f}, X, Y, 0.022f, vec3(0.95f), 0.6f);
            }
            ui_.text(-0.6f, -0.69f, 0.03f, "GREEN  you", green);
            ui_.text(0.6f, -0.69f, 0.03f, "RED  the last camera that saw it", red);
        } else if (tab_ == 1) {
            ui_.text(0, 0.32f, 0.09f, save_.name + "_", vec3(1), 0, 1.2f);
            static const char* rows[3] = {"QWERTYUIOP", "ASDFGHJKL", "ZXCVBNM"};
            for (int r = 0; r < 3; ++r) for (int i = 0; rows[r][i]; ++i) {
                const float x = -1.0f + r * 0.1f + i * 0.215f;
                if (ui_.button(x, 0.10f - r * 0.21f, 0.18f, 0.17f, std::string(1, rows[r][i]), blue) && save_.name.size() < 10) { save_.name = save_.name == "APE" ? std::string(1, rows[r][i]) : save_.name + rows[r][i]; saveWanted_ = true; }
            }
            if (ui_.button(0.85f, -0.32f, 0.5f, 0.17f, "DELETE", red) && !save_.name.empty()) { save_.name.pop_back(); saveWanted_ = true; }
            for (int i = 0; i < 10; ++i) if (ui_.button(-1.0f + i * 0.215f, -0.55f, 0.18f, 0.15f, std::string(1, (char)('0' + i)), blue) && save_.name.size() < 10) { save_.name += (char)('0' + i); saveWanted_ = true; }
        } else if (tab_ == 2) {
            auto row = [&](float y, const char* n, float& v) {
                ui_.text(-1.15f, y, 0.055f, n, vec3(0.95f), 1);
                ui_.bar(0.18f, y, 0.9f, 0.07f, v, blue);
                if (ui_.button(-0.42f, y, 0.16f, 0.14f, "-", blue)) { v = std::max(0.0f, v - 0.1f); saveWanted_ = true; }
                if (ui_.button(0.80f, y, 0.16f, 0.14f, "+", blue)) { v = std::min(1.0f, v + 0.1f); saveWanted_ = true; }
            };
            row(0.25f, "MUSIC", save_.music);
            row(0.02f, "SOUNDS", save_.sfx);
            if (ui_.button(0, -0.25f, 1.5f, 0.17f, save_.comfort ? "COMFORT: ON (no shaking)" : "COMFORT: OFF", save_.comfort ? green : grey)) { save_.comfort = !save_.comfort; saveWanted_ = true; }
            if (ui_.button(0, -0.50f, 1.5f, 0.17f, lamp_ ? "HEAD LAMP: ON" : "HEAD LAMP: OFF", lamp_ ? green : grey)) lamp_ = !lamp_;
        } else {
            const std::pair<const char*, int> rows[8] = {{"FURTHEST NIGHT", save_.best}, {"BEST HAUL", save_.bestHaul}, {"KILLED OUT THERE", save_.deaths}, {"BE THE MONSTER ROUNDS", save_.rounds}, {"ROUNDS WON", save_.wins}, {"APES TORN APART", save_.kills}, {"CONTRACTS FINISHED", save_.contracts}, {"TORN PAGES (OF 10)", (int)__builtin_popcount((unsigned)save_.notes)}};
            for (int i = 0; i < 8; ++i) { ui_.text(-1.1f, 0.34f - i * 0.13f, 0.055f, rows[i].first, vec3(0.95f), 1); ui_.text(0.7f, 0.34f - i * 0.13f, 0.055f, std::to_string(rows[i].second), amber, 1, 1.2f); }
        }
        ui_.end();
    }
    if (const Marker* k = near("btm", 9)) {
        ui_.begin(b, k->pos, k->yaw, 1.4f, 1.25f, "BE THE MONSTER", red);
        ui_.text(0, 0.28f, 0.042f, "One is picked. The rest hide.", vec3(0.95f));
        ui_.text(0, 0.19f, 0.042f, "Your monster: " + std::string(kMonsterShop[save_.monster].name), amber);
        if (ui_.button(0, -0.08f, 1.0f, 0.3f, "PLAY", red, true, true)) travel(Z_LOBBY);
        if (ui_.button(0, -0.37f, 1.0f, 0.18f, "SANDBOX", amber)) travel(Z_SANDBOX);
        ui_.text(0, -0.52f, 0.033f, "sandbox: free monsters and dummies", grey);
        ui_.end();
        auto s = b.at(flat(k->pos), k->yaw);
        b.box({0, 0.4f, -0.08f}, {0.05f, 0.4f, 0.04f}, prop::Dark, 0.01f);
        b.box({0, 0.02f, -0.06f}, {0.3f, 0.02f, 0.2f}, prop::Dark, 0.01f);
    }
    if (const Marker* k = near("homepanel", 10)) {
        ui_.begin(b, k->pos, k->yaw, 1.3f, 1.0f, "REGULAR", green);
        ui_.text(0, 0.22f, 0.042f, "Back to the facility and The Husk", vec3(0.95f));
        if (ui_.button(0, -0.08f, 0.95f, 0.28f, "PLAY", green, true, true)) travel(Z_FACILITY);
        ui_.end();
        auto s = b.at(flat(k->pos), k->yaw);
        b.box({0, 0.4f, -0.08f}, {0.05f, 0.4f, 0.04f}, prop::Dark, 0.01f);
        b.box({0, 0.02f, -0.06f}, {0.3f, 0.02f, 0.2f}, prop::Dark, 0.01f);
    }
    for (int i = 0; zone_ == Z_LOBBY && i < btm::kDens; ++i) {   // each monster's room: pick a colour, or grab the statue
        const int base = i * 3;
        if (const Marker* k = m.marker("beast", i))
            if (glm::length(k->pos - in_.head) < 3) for (int h = 0; h < 2; ++h) {
                const bool g = in_.hands[h].gripping() && glm::length(in_.hands[h].pos - k->pos - Y * 0.7f) < 0.9f;
                if (g && !denGrip_[h] && save_.monster / 3 != i) {
                    int own = -1;
                    for (int j = 2; j >= 0; --j) if (save_.monsters >> (base + j) & 1u) own = base + j;
                    if (own >= 0) buy(save_.monsters, save_.monster, own, kMonsterShop[own], k->pos);
                    else { sfx(ev_, SND_BUZZ, k->pos, 0.8f); say(std::string(kMonsterShop[base].name) + " costs " + std::to_string(kMonsterShop[base].cost) + " spacecoins: buy it at the panel", 3); }
                }
                denGrip_[h] = g;
            }
        const Marker* k = m.marker("beastpanel", i);
        if (!k || glm::length(k->pos - in_.head) > 5) continue;
        ui_.begin(b, k->pos, k->yaw, 1.7f, 1.45f, btm::kDenNames[i], red);
        coins(0, 0.52f);
        for (int j = 0; j < 3; ++j) {
            const int n = base + j;
            const float y = 0.30f - j * 0.27f;
            if (ui_.button(0, y, 1.1f, 0.16f, kMonsterShop[n].name, save_.monster == n ? green : save_.monsters >> n & 1u ? blue : red, true, save_.monster == n)) buy(save_.monsters, save_.monster, n, kMonsterShop[n], k->pos);
            ui_.text(0, y - 0.12f, 0.035f, price(save_.monsters, save_.monster, n, kMonsterShop[n]), grey);
        }
        static const char* how[btm::kDens] = {"grip a victim and pull", "heavy hands: grip and pull", "stab with the right hand"};
        ui_.text(0, -0.55f, 0.04f, how[i], vec3(0.95f));
        ui_.text(0, -0.64f, 0.033f, "wear it in here to try it on", grey);
        ui_.end();
    }
    if (const Marker* k = near("sandpanel", 7)) {
        ui_.begin(b, k->pos, k->yaw, 2.4f, 1.6f, "EVERY MONSTER, FREE", amber);
        for (int i = 0; i < kMonsters; ++i) {
            const float x = (i / 3 - 1) * 0.77f, y = 0.42f - (i % 3) * 0.25f;
            if (ui_.button(x, y, 0.72f, 0.18f, kMonsterShop[i].name, match_.sandPick == i ? green : blue, true, match_.sandPick == i)) { match_.wear(i, gore_); sfx(ev_, SND_CONFIRM, k->pos, 0.7f); }
        }
        if (ui_.button(-0.55f, -0.40f, 1.0f, 0.18f, match_.dummiesWalk ? "DUMMIES: WALKING" : "DUMMIES: STILL", match_.dummiesWalk ? green : grey)) match_.dummiesWalk = !match_.dummiesWalk;
        if (ui_.button(0.55f, -0.40f, 1.0f, 0.18f, "RESET AND CLEAN", red)) { match_.startSandbox(m, match_.sandPick, gore_, rng_); gore_.clear(); sfx(ev_, SND_CONFIRM, k->pos, 0.8f, 0.8f); }
        ui_.text(0, -0.62f, 0.04f, "grip and pull  -  the needle stabs with the right hand", grey);
        ui_.end();
    }
    // the hats on their stands can simply be touched
    for (int i = 0; zone_ == Z_FACILITY && i < 6; ++i) {
        const Marker* k = m.marker("hat", i);
        if (!k || glm::length(k->pos - in_.head) > 3) continue;
        for (int h = 0; h < 2; ++h) {
            const bool g = in_.hands[h].gripping() && glm::length(in_.hands[h].pos - k->pos - Y * 0.1f) < 0.22f && hand_[h] < 0;
            static bool was[2] = {};
            if (g && !was[h]) { static const int show[6] = {1, 5, 6, 7, 8, 9}; buy(save_.hats, save_.hat, show[i], kHatShop[show[i]], k->pos); was[h] = true; }
            if (!in_.hands[h].gripping()) was[h] = false;
        }
    }
}

// ---------------------------------------------------------------------------------------------- the picture
static CharDraw character(int model, int skin, const RigPose& p, int parts, float glow, int room) {
    CharDraw c;
    Rig::get(model).skin(p, c, parts);
    c.skin = skin;
    c.glow = glow;
    c.room = room;
    return c;
}
void Game::statues(std::vector<CharDraw>& out, Builder& b, float t) {
    const Map& m = maps_[zone_];
    auto stand = [&](const Marker& k, int model, int skin, int hat, float S, bool scary) {
        const float yaw = k.yaw;
        const vec3 f(std::sin(yaw), 0, std::cos(yaw)), l(std::cos(yaw), 0, -std::sin(yaw));
        RigInput r;
        r.scale = S;
        r.yaw = yaw;
        r.lean = scary ? 0.25f : 0.1f;
        const Rig& rig = Rig::get(model);
        r.eye = k.pos + f * (0.2f * S) + vec3(0, rig.eyeHeight() * S - (scary ? 0.30f * S : 0.0f) + 0.012f * std::sin(t * 1.5f + k.pos.x), 0);
        r.headRot = lookRot(f + l * (0.25f * std::sin(t * 0.5f + k.pos.z)) + vec3(0, -0.05f, 0));
        if (scary && zone_ == Z_FACILITY && save_.best > 1) { const vec3 d = glm::normalize(in_.head - r.eye); if (glm::dot(d, f) > 0.1f) r.headRot = lookRot(d); }   // it has started to look back
        for (int h = 0; h < 2; ++h) {
            const float s = h ? -1.0f : 1.0f;
            if (scary) { r.hand[h] = k.pos + l * (s * 0.62f * S) + f * (0.55f * S) + vec3(0, (0.78f + 0.08f * std::sin(t * 1.2f + h)) * S, 0); r.handBasis[h] = basisFT(f + vec3(0, 0.7f, 0), -l * s, h); r.curl[h] = 0.35f; }
            else { r.hand[h] = k.pos + l * (s * 0.34f * S) + f * (0.25f * S) + vec3(0, 0.11f * S, 0); r.handBasis[h] = basisFT(f, -l * s, h); }
        }
        r.jaw = scary ? 0.75f + 0.2f * std::sin(t * 2) : 0;
        RigPose p;
        rig.pose(r, p);
        out.push_back(character(model, skin, p, PART_ALL, 1, m.roomAt(k.pos + Y * 0.5f)));
        if (hat) { auto s = b.with(rig.hatFrame(p)); drawHat(b, hat, t); }
        if (model == MODEL_PLAYER && save_.badge && zone_ != Z_FACILITY) { auto s = b.with(rig.badgeFrame(p)); drawBadge(b); }
    };
    if (zone_ == Z_FACILITY) {
        if (const Marker* k = m.marker("plush")) stand(*k, monsterModel(save_.monster), monsterSkin(save_.monster), 0, 1.45f, true);
        if (room_ == m.find("WARDROBE") || xzDist(m.marker("fur")->pos, in_.head) < 16) for (int i = 0; i < m.markerCount("fur"); ++i) stand(*m.marker("fur", i), MODEL_PLAYER, i, 0, 1.0f, false);
        static const int show[6] = {1, 5, 6, 7, 8, 9};
        for (int i = 0; i < 6; ++i) if (const Marker* k = m.marker("hat", i)) if (xzDist(k->pos, in_.head) < 15) { auto s = b.at(k->pos + Y * (0.10f + 0.01f * std::sin(t * 1.4f + i)), t * 0.5f + i); drawHat(b, show[i], t); }
    } else if (zone_ == Z_LOBBY || zone_ == Z_SANDBOX) {
        if (const Marker* k = m.marker("home")) stand(*k, MODEL_PLAYER, save_.fur, save_.hat, 1.25f, false);
        static const int kind[btm::kDens] = {MODEL_PLUSH, MODEL_HUSK, MODEL_NEEDLE};
        for (int i = 0; i < btm::kDens; ++i) if (const Marker* k = m.marker("beast", i)) if (xzDist(k->pos, in_.head) < 16) {
            const bool mine = save_.monster / 3 == i;
            stand(*k, kind[i], mine ? save_.monster % 3 : 0, 0, 1.3f, true);
            if (mine) b.torus(k->pos + Y * 0.02f, Y, 0.86f, 0.03f, 34, 5, Glow({0.35f, 1.0f, 0.5f}, 4));
        }
    }
}
void Game::hud(Builder& b, float t) {
    const vec3 look = in_.look * Z;
    const vec3 amber(1.0f, 0.75f, 0.3f), red(1, 0.3f, 0.2f);
    vec3 f = flat(look);
    f = glm::length(f) > 0.1f ? glm::normalize(f) : vec3(0, 0, 1);
    const vec3 r(-f.z, 0, f.x);
    if (sayT_ > 0 && !caught()) {   // long ones in two or three lines; it closes up at the end
        const int rows = say_.size() > 104 ? 3 : say_.size() > 52 ? 2 : 1;
        std::string line[3];
        size_t from = 0;
        for (int i = 0; i < rows; ++i) {
            size_t to = say_.size();
            if (i + 1 < rows) { const size_t want = from + (say_.size() - from) / (rows - i), a = say_.rfind(' ', want), z = say_.find(' ', want); to = a != std::string::npos && a > from && (z == std::string::npos || want - a <= z - want) ? a : z == std::string::npos ? say_.size() : z; }
            line[i] = say_.substr(from, to - from);
            from = std::min(say_.size(), to + 1);
        }
        float h = 0.046f;
        for (const std::string& q : line) h = std::min(h, 1.5f / std::max(1.0f, Builder::textWidth(q, 1.0f)));
        const float open = std::min(1.0f, sayT_ * 5);
        for (int i = 0; i < rows; ++i) if (!line[i].empty()) b.text(line[i], in_.head + f * 1.5f - Y * (0.24f + 1.5f * h * i), r, Y * std::max(0.02f, open), h, vec3(1, 0.93f, 0.8f), 0.8f);
    }
    if (coinFx_ > 0) { const vec3 d = flatDir(in_.head, coinPos_); b.text(coinText_, coinPos_ + Y * (0.35f * (1.6f - coinFx_)), vec3(-d.z, 0, d.x), Y, 0.13f, amber, 2.5f); }
    // a small display on the back of the left wrist
    if (zone_ == Z_HUB) watch(b);
    else if (riftZone(zone_)) {}   // no watch out here: portals and signs say it all
    else if (zone_ == Z_MONK) {   // the watch, and beside it who you are
        watch(b);
        if (in_.hands[0].active) {
            std::string big, small;
            hall_.wrist(save_, big, small);
            const vec3 p = watchPos() + Y * 0.085f, to = flatDir(in_.head, p), side(-to.z, 0, to.x);
            b.text(big, p + Y * 0.012f, side, Y, 0.022f, amber, 1.8f);
            b.text(small, p - Y * 0.016f, side, Y, 0.0115f, vec3(0.95f), 1.2f);
        }
    }
    else if (!handMissing(0) && in_.hands[0].active && match_.playerAlive()) {
        const glm::mat3 h = basisFromGrip(in_.hands[0].rot, 0);
        const vec3 up = h[2], n = h[1], rt = glm::cross(up, n), p = watchPos();
        const vec3 toEye = glm::normalize(in_.head - p);
        if (glm::dot(n, toEye) > 0.25f) {
            const glm::mat4 fr(glm::vec4(rt, 0), glm::vec4(up, 0), glm::vec4(n, 0), glm::vec4(p, 1));
            auto s = b.with(fr);
            b.box({0, 0, -0.006f}, {0.062f, 0.04f, 0.007f}, Mat(M_PLAIN, vec3(0.05f), 0.3f), 0.004f);
            std::string a, c;
            vec3 col = amber;
            if (match_.sandbox) { a = "SANDBOX"; c = std::to_string(match_.apes[0].kills) + " KILLED"; col = red; }
            else if (match_.active) {
                const int s2 = std::max(0, (int)std::ceil(match_.timer));
                char z[16];
                std::snprintf(z, sizeof z, "%d:%02d", s2 / 60, s2 % 60);
                a = z;
                c = match_.state == Match::ROUND || match_.state == Match::HIDE ? std::to_string(match_.alive()) + " ALIVE" : std::to_string(save_.coins) + " SPACECOINS";
                if (match_.playerMonster()) col = red;
            } else { a = std::to_string(save_.coins); c = "PACK " + std::to_string(pack_.size()) + "/" + std::to_string(kPack) + "  " + std::to_string(packValue()); }
            b.text(a, {0, 0.012f, 0.0025f}, X, Y, 0.024f, col, 1.6f);
            b.text(c, {0, -0.013f, 0.0025f}, X, Y, 0.0105f, vec3(0.9f), 1);
            b.box({-0.05f + 0.05f * noise_, -0.031f, 0.002f}, {0.05f * noise_ + 0.0005f, 0.003f, 0.001f}, Glow(noise_ > 0.5f ? red : vec3(0.4f, 1.0f, 0.5f), 2), 0);
        }
    }
    if (zone_ == Z_LOBBY && match_.active) {
        const Map& m = maps_[Z_LOBBY];
        if (const Marker* k = m.marker("timer")) {
            const int s = std::max(0, (int)std::ceil(match_.timer));
            const bool pick = match_.state == Match::PICK;
            b.box(k->pos, {pick ? 2.6f : 1.5f, 0.38f, 0.04f}, Mat(M_PLAIN, vec3(0.03f)), 0.02f);
            b.text(pick ? match_.apes[match_.spin].name + (match_.timer < 1.6f ? (match_.spin == 0 ? " - THAT IS YOU" : " IS THE MONSTER") : "") : "VOTE  0:" + std::string(s < 10 ? "0" : "") + std::to_string(s), k->pos + vec3(0, 0, 0.05f), X, Y, pick ? 0.24f : 0.3f, pick ? red : amber, 3);
            if (!pick) {
                b.box(k->pos + vec3(0, -0.56f, 0.20f), {1.75f, 0.14f, 0.02f}, Mat(M_PLAIN, vec3(0.03f)), 0.02f);
                b.text("YOUR CHANCE TO BE THE MONSTER  " + std::to_string((int)std::lround(match_.chance() * 100)) + "%", k->pos + vec3(0, -0.56f, 0.23f), X, Y, 0.15f, vec3(1.0f, 0.5f, 0.4f), 2.2f);
            }
        }
        for (int k = 0; k < btm::kMaps; ++k) { const Marker* v = m.marker("vote", k); const int n = match_.votes(k); b.text(std::to_string(n) + (n == 1 ? " VOTE" : " VOTES"), {v->pos.x + 0.75f, 2.0f, kWall + 0.24f}, X, Y, 0.16f, vec3(1), 1.8f); }
    }
    if (match_.active && match_.state == Match::RESULT) {
        const vec3 p = in_.head + f * 2.0f + Y * 0.25f;
        b.text(match_.result, p, r, Y, 0.12f, match_.monster == 0 ? red : amber, 2);
        b.text("+" + std::to_string(match_.earned) + " SPACECOINS", p - Y * 0.18f, r, Y, 0.08f, amber, 1.5f);
    }
    if (match_.active && match_.state == Match::HIDE && match_.monster == 0) { const vec3 p = in_.head + f * 1.6f; b.text("THEY ARE HIDING", p, r, Y, 0.09f, red, 3); b.text(std::to_string(std::max(0, (int)std::ceil(match_.timer))), p - Y * 0.22f, r, Y, 0.16f, red, 3); }
    // names over the other players
    if (match_.active && !match_.sandbox) for (int i = 1; i < (int)match_.apes.size(); ++i) {
        const Ape& a = match_.apes[i];
        const float d = glm::length(a.eye - in_.head);
        if (!a.alive || d > 9 || a.monster || maps_[zone_].bakeWorld.blocked(in_.head, a.eye)) continue;
        const vec3 q = flatDir(in_.head, a.eye);
        b.text(a.name, a.eye + Y * 0.42f, vec3(-q.z, 0, q.x), Y, 0.055f, vec3(0.95f), 1);
    }
    (void)t;
}
void Game::picture(SceneFrame& s, MeshData& dyn) {
    const Map& m = maps_[zone_];
    const float t = time_;
    dyn = uiMesh_;
    Builder b(&dyn);
    s.zone = zone_;
    s.time = t;
    s.fog = m.fog;
    s.power = flicker_;
    float ex = m.exposure * (1 - fade_), red = 0, black = 0;
    if (caught()) { black = stalker_.scare ? stalker_.black : husk_.black; red = stalker_.scare ? stalker_.red : husk_.red; }
    if (match_.active) { black = std::max(black, match_.black); red = std::max(red, match_.red); }
    s.exposure = ex * (1 - black);
    s.mirror = m.mirror;
    s.mirror.enabled = m.mirror.enabled && zone_ == Z_FACILITY && xzDist(in_.head, m.mirror.center) < 13 && in_.head.x > m.mirror.center.x;
    m.visible(s.eye[0], s.viewProj, s.roomVisible);
    if (zone_ == Z_HORIZON) rift_.horizon.hideTorn(s.roomVisible);   // no walls out there: everything the hole has not eaten
    // the player: a head only in the mirror
    const bool mon = wearingMonster(), alive = match_.playerAlive();
    int skin = 0;
    const int model = mon ? monsterModel(myMonster()) : myModel(skin);
    if (mon) skin = monsterSkin(myMonster());
    if (alive) {
        CharDraw me = character(model, skin, me_, match_.playerParts() & ~PART_HEAD, 0, -1);
        me.inMirror = false;
        if (riftZone(zone_)) me.fuzz = 0;
        if (riftZone(zone_) && model == MODEL_ROBOT && save_.regentShirt) { auto sc = b.with(me_.world[Rig::get(model).chest()]); rift::drawRegentShirt(b); }
        if (mon) me.blood = std::min(0.6f, match_.apes[0].kills * 0.12f);
        { const int h = bloody_[1] > bloody_[0]; if (bloody_[h] > 0.1f) me.wound = glm::vec4(in_.hands[h].pos, 0.05f + 0.13f * bloody_[h]); }
        if (!mon && match_.playerParts() != PART_ALL) me.blood = 0.35f;
        s.chars.push_back(me);
        if (model == MODEL_PLAYER && save_.badge) { auto sc = b.with(Rig::get(model).badgeFrame(me_)); drawBadge(b); }
        if (s.mirror.enabled) {
            CharDraw r = character(model, skin, me_, PART_ALL, 1, -1);
            r.inWorld = false;
            s.chars.push_back(r);
            if (save_.hat) { auto sc = b.with(Rig::get(model).hatFrame(me_)); drawHat(b, save_.hat, t); }
        }
    }
    if (zone_ == Z_FACILITY && huskOn_) { CharDraw c = character(MODEL_HUSK, 0, husk_.pose, PART_ALL, 1, husk_.state == Husk::SCARE ? -1 : m.roomAt(husk_.walk.pos + Y * 0.5f)); c.radius = 2.6f; c.wet = 0.35f; s.chars.push_back(c); }
    if (zone_ == Z_FACILITY && fright_.figure()) {   // somebody else is standing there
        CharDraw c = character(MODEL_HUSK, 0, fright_.watcher(), PART_ALL, 1, m.roomAt(fright_.watcherPos() + Y * 0.5f));
        c.radius = 2.6f;
        s.chars.push_back(c);
        const vec3 eye = Rig::get(MODEL_HUSK).point(fright_.watcher(), Rig::get(MODEL_HUSK).chest()) + Y * 0.55f * Husk::kScale;
        const vec3 to = glm::normalize(in_.head - eye), side = glm::normalize(glm::cross(Y, to));
        if (fright_.watching()) for (int i = -1; i <= 1; i += 2) b.decal(eye + to * 0.3f + side * (0.075f * i), to, Y, 0.07f, 0.07f, D_SOFT, {1.0f, 0.95f, 0.85f}, 0.9f, 3, 2);
    }
    if (match_.active) for (int i = 1; i < (int)match_.apes.size(); ++i) {
        const Ape& a = match_.apes[i];
        if (!a.alive) continue;
        const int room = m.roomAt({a.eye.x, 0.5f, a.eye.z});
        CharDraw c = a.monster ? character(match_.beast, match_.beastSkin, a.pose, PART_ALL, 1.4f, room) : character(MODEL_PLAYER, a.fur, a.pose, a.parts, 1, room);
        c.radius = 2.2f;
        c.blood = a.monster ? std::min(0.6f, 0.2f + a.kills * 0.09f) : a.parts != PART_ALL ? 0.46f : 0;
        const Rig& pr = Rig::get(MODEL_PLAYER);
        if (a.monster && a.kills) c.wound = glm::vec4(a.eye - Y * 0.2f, 0.25f);   // it eats like a child
        else if (!a.monster && a.parts != PART_ALL) c.wound = glm::vec4(pr.wound(a.pose, a.parts & PART_ARM_L ? PART_ARM_R : PART_ARM_L), 0.24f);
        s.chars.push_back(c);
        if (!a.monster && a.hat && (room < 0 || room >= (int)s.roomVisible.size() || s.roomVisible[room])) { auto q = b.with(Rig::get(MODEL_PLAYER).hatFrame(a.pose)); drawHat(b, a.hat, t); }
        for (int k = 0; k < 2 && !a.monster; ++k) { const int part = k ? PART_ARM_R : PART_ARM_L; if (!(a.parts & part)) { const vec3 w = Rig::get(MODEL_PLAYER).wound(a.pose, part), d = w - Rig::get(MODEL_PLAYER).point(a.pose, 2); Gore::stump(b, w, glm::length(d) > 0.02f ? d : Y, 0.95f, part, t); } }
    }
    for (int k = 0; alive && k < 2; ++k) if (handMissing(k)) { const vec3 w = Rig::get(model).wound(me_, k ? PART_ARM_R : PART_ARM_L); Gore::stump(b, w, w - Rig::get(model).point(me_, 2) + Y * 0.02f, 0.95f, PART_ARM_L, t); }
    if (petOut()) {
        CharDraw p = pet_.draw(save_.buddySkin);
        p.room = m.roomAt({pet_.pos.x, 0.5f, pet_.pos.z});
        s.chars.push_back(p);
    }
    if (zone_ == Z_FACILITY) if (const Marker* k = m.marker("wardrobe")) if (xzDist(k->pos, in_.head) < 12) {   // the one on show, beside the hats' panel
        const vec3 q = k->pos + vec3(-1.75f, -0.62f, -0.12f);
        CharDraw p = plushieAt(q + Y * 0.02f, k->yaw + std::sin(t * 0.8f) * 0.7f, save_.buddySkin, 0.5f);
        p.room = m.roomAt({q.x, 0.5f, q.z - 0.4f});
        s.chars.push_back(p);
        b.box(q - Y * 0.015f, {0.5f, 0.03f, 0.34f}, Mat(M_PANEL, vec3(0.85f), 0.1f, 1), 0.01f);
        b.text("MONSTER PLUSHIE", q + Y * 0.62f + vec3(0, 0, -0.02f), -X, Y, 0.055f, vec3(1.0f, 0.7f, 0.25f), 1.8f);
    }
    gore_.addChars(s.chars, m, in_.head);
    ambient_.addChars(s.chars, s.roomVisible, in_.head);
    gore_.draw(b, in_.head);
    ambient_.draw(b, s.roomVisible, in_.head, in_.look * Z, t, lamp_ && charge_ > 0 && (danger() || (zone_ >= Z_ARENA0 && zone_ <= Z_ARENA2)), m.bakeWorld);
    ambient_.flash(s.lights[3]);
    statues(s.chars, b, t);
    items_.draw(b, s.roomVisible, in_.head, t);
    drawNotes(b, s.roomVisible, t);
    for (const Door& d : m.doors) { const bool va = d.a < 0 || d.a >= (int)s.roomVisible.size() || s.roomVisible[d.a], vb = d.b < 0 || d.b >= (int)s.roomVisible.size() || s.roomVisible[d.b]; if (va || vb) drawDoor(b, d, false); }
    shiftPicture(s, b);
    hobsPicture(s, b);
    hubPicture(s, b);
    if (zone_ == Z_MONK) hall_.draw(monkCtx(0), maps_[Z_MONK], s, b);
    if (riftZone(zone_)) {
        const rift::Ctx c = riftCtx(0);
        if (zone_ == Z_NEXUS) rift_.nexus.draw(c, m, s, b);
        else if (zone_ == Z_STAGE) rift_.stage.draw(c, m, s, b);
        else if (zone_ == Z_CITY) rift_.siege.draw(c, m, s, b);
        else if (zone_ == Z_ORBIT) rift_.orbit.draw(c, m, s, b);
        else if (zone_ == Z_HORIZON) rift_.horizon.draw(c, m, s, b);
        else rift_.war.draw(c, m, s, b);
        if (save_.petHoleOn) {   // the smallest black hole there is goes round and round you
            const float a = t * 0.9f;
            rift::drawHole(b, c.head, c.head + vec3(std::cos(a) * 0.62f, -0.10f + 0.07f * std::sin(t * 1.7f), std::sin(a) * 0.62f), 0.045f, t, glm::normalize(vec3(0.35f, 1, 0.2f)), 1, 0);
        }
    }
    hud(b, t);
    shiftHud(b);
    if ((int)s.chars.size() > kMaxChars) s.chars.resize(kMaxChars);
    // the head lamp, and the red alarm in the airlock
    const vec3 f = in_.look * Z;
    if (lamp_ && charge_ > 0 && ((zone_ == Z_FACILITY && danger()) || (zone_ >= Z_ARENA0 && zone_ <= Z_ARENA2))) { DynLight& l = s.lights[0]; l.pos = in_.head + Y * 0.08f; l.dir = glm::normalize(f - Y * 0.08f); l.cosHalf = 0.80f; l.radius = 15; l.color = mon ? vec3(1.0f, 0.45f, 0.35f) : vec3(1.0f, 0.93f, 0.8f); l.intensity = 1.9f * (flicker_ < 0.9f ? 0.55f : 1.0f) * (charge_ < 0.2f ? 0.35f + 2.5f * charge_ + (std::sin(t * 27) * std::sin(t * 11) > 0.6f ? -0.25f : 0.0f) : 1.0f); }
    if (husk_.state == Husk::SCARE && husk_.scareT < Husk::kThrow) { DynLight& l = s.lights[1]; l.pos = husk_.hold + Y * 0.25f; l.dir = glm::normalize(husk_.walk.pos + Y * (husk_.hold.y - 0.1f) - husk_.hold); l.cosHalf = 0; l.radius = 5; l.color = {1.0f, 0.82f, 0.68f}; l.intensity = 0.9f; }
    if (match_.active && match_.holding && match_.state == Match::ROUND) { DynLight& l = s.lights[1]; l.pos = in_.head + Y * 0.2f; l.dir = f; l.cosHalf = 0; l.radius = 5; l.color = {1.0f, 0.8f, 0.65f}; l.intensity = 0.8f; }
    if (zone_ == Z_FACILITY) for (const Door& d : m.doors) if (d.kind == DOOR_BLAST && d.open > 0.01f && d.open < 0.99f) { DynLight& l = s.lights[2]; l.pos = {50, 3.2f, 59}; l.dir = glm::normalize(vec3(std::sin(t * 7), -0.4f, std::cos(t * 7))); l.cosHalf = 0.4f; l.radius = 12; l.color = {1.0f, 0.4f, 0.1f}; l.intensity = 3; }
    if (zone_ == Z_FACILITY && !(match_.active && match_.holding)) {   // lit glow sticks: the nearest one lights its corner
        const Item* lit = nullptr;
        for (const Item& it : items_.list) if (it.type == L_GLOW && it.spent && (!lit || glm::length(it.pos - in_.head) < glm::length(lit->pos - in_.head))) lit = &it;
        bool airlock = false;
        for (const Door& d : m.doors) airlock |= d.kind == DOOR_BLAST && d.open > 0.01f && d.open < 0.99f;
        if (lit && !airlock && glm::length(lit->pos - in_.head) < 22) { DynLight& l = s.lights[2]; l.pos = lit->pos + Y * 0.35f; l.dir = -Y; l.cosHalf = -1; l.radius = 8; l.color = {0.35f, 1.0f, 0.45f}; l.intensity = 1.6f; }
    }
    shiftLights(s);
    if (danger() && !caught()) {   // the view closes in when it is near
        const float near = glm::clamp(1 - xzDist(husk_.walk.pos, in_.head) / 11.0f, 0.0f, 1.0f);
        if (huskOn_ && near > 0.02f) { const vec3 q = in_.head + f * 0.19f, u = in_.look * Y; for (int i = -1; i <= 1; i += 2) b.decal(q, -f, u * (float)i, 0.85f, 0.85f, D_EDGE, vec3(0.0f), near * 0.9f, 2); }
    }
    if (red > 0.01f) {   // blood in the eyes
        const vec3 q = in_.head + f * 0.20f, u = in_.look * Y;
        b.decal(q, -f, u, 0.9f, 0.9f, D_EDGE, {0.7f, 0.0f, 0.0f}, red * 0.7f, 2);
        b.decal(q, -f, -u, 0.9f, 0.9f, D_EDGE, {0.7f, 0.0f, 0.0f}, red * 0.7f, 2);
    }
    if (!lens_.empty()) {   // drops that sit on the eye, run down and fade
        const vec3 u = in_.look * Y, rt = glm::cross(u, f) * -1.0f;
        const float D = 0.24f;
        for (size_t i = 0; i < lens_.size(); ++i) {
            const Splat& q = lens_[i];
            const float a = 0.88f * smooth01((5 - q.age) / 2.2f);
            const float w = q.layer == D_DRIP ? 0.0f : (float)(i * 2.4f + q.size * 40);
            b.decal(in_.head + f * (D + 0.0006f * i) + (rt * q.x + u * q.y) * D, -f, u * std::cos(w) + rt * std::sin(w), q.size * D * 2, q.size * D * (q.layer == D_DRIP ? 3.0f + q.age * 0.5f : 2.0f), q.layer, vec3(1.15f, 0.8f, 0.8f), a, 2);
        }
    }
}

// ---------------------------------------------------------------------------------------------- Monk Games (monk.cpp)
monk::Ctx Game::monkCtx(float dt) {
    monk::Ctx c;
    c.dt = dt;
    c.time = time_;
    c.head = in_.head;
    c.look = in_.look;
    for (int h = 0; h < 2; ++h) c.hands[h] = in_.hands[h];
    c.rng = &rng_;
    c.save = &save_;
    c.ev = &ev_;
    return c;
}
void Game::monkApply(monk::Ctx& c) {
    if (!c.say.empty()) say(c.say, c.sayFor);
    if (!c.card.empty()) card(c.card, c.cardSub, c.cardFor, c.cardCol);
    saveWanted_ |= c.saveWanted;
}
void Game::monkUpdate(float dt) {
    monk::Ctx c = monkCtx(dt);
    for (int h = 0; h < 2; ++h) {
        const bool grip = in_.hands[h].gripping();
        c.grab[h] = grip && !monkGrip_[h];
        monkGrip_[h] = grip;
    }
    if (travel_ < 0) hall_.update(c, maps_[Z_MONK]);
    monkApply(c);
    if (c.leave) travel(Z_HUB);
}

// ---------------------------------------------------------------------------------------------- Nexus Station, Incursion, Last Stand (rift*.cpp)
int Game::myModel(int& skin) const {
    skin = save_.fur;
    if (!riftZone(zone_)) return MODEL_PLAYER;
    const int kind = worldZone(zone_) && rift_.war.hero ? rift_.war.kind : zone_ == Z_ORBIT && rift_.orbit.hero ? rift_.orbit.hero - 1 : -1;
    if (kind == rift::War::POLARITY) { skin = save_.polarSkin; return MODEL_POLARITY; }
    if (kind == rift::War::REGENT) { skin = save_.regentSkin; return MODEL_REGENT; }
    if (kind == rift::War::ARMOUR) { skin = save_.suit; return MODEL_HERO; }
    skin = save_.paint;
    return MODEL_ROBOT;
}
rift::Ctx Game::riftCtx(float dt) {
    rift::Ctx c;
    c.dt = dt;
    c.time = time_;
    c.head = in_.head;
    c.look = in_.look;
    for (int h = 0; h < 2; ++h) c.hands[h] = in_.hands[h];
    c.uiBusy = hobs_.open;
    c.rng = &rng_;
    c.save = &save_;
    c.ui = &ui_;
    c.ev = &ev_;
    return c;
}
void Game::riftApply(rift::Ctx& c) {
    if (c.sayFor < 0) sayT_ = 0;
    else if (!c.say.empty()) say(c.say, c.sayFor);
    if (!c.card.empty()) card(c.card, c.cardSub, c.cardFor, c.cardCol);
    saveWanted_ |= c.saveWanted;
    shake_ = std::max(shake_, c.shake);
}
void Game::riftEnter() {
    rift::Ctx c = riftCtx(0);
    const Map& m = maps_[zone_];
    if (zone_ == Z_NEXUS) rift_.nexus.enter(c, m);
    else if (zone_ == Z_STAGE) rift_.stage.enter(c, m);
    else if (zone_ == Z_CITY) rift_.siege.enter(c, m);
    else if (zone_ == Z_ORBIT) rift_.orbit.enter(c, m);
    else if (zone_ == Z_HORIZON) rift_.horizon.enter(c, m);
    else {
        rift_.war.home = zone_ - Z_WORLD0;
        rift_.war.enter(c, m);
    }
    if (zone_ == Z_NEXUS && rift_.reward) {
        rift_.reward = false;
        c.banner("TWO NEW THINGS", "Regent joins your heroes  -  three new things are in the wardrobe", 9, {1.0f, 0.82f, 0.40f});
    }
    riftApply(c);
}
void Game::riftUpdate(float dt) {
    if (!riftZone(zone_)) return;
    rift::Ctx c = riftCtx(dt);
    const Map& m = maps_[zone_];
    for (int h = 0; h < 2; ++h) {
        const bool grip = in_.hands[h].gripping(), pull = in_.hands[h].shooting();
        c.grab[h] = grip && !riftGrip_[h];
        c.pull[h] = pull && !riftPull_[h];
        riftGrip_[h] = grip;
        riftPull_[h] = pull;
    }
    c.a = in_.a && !riftA_;
    c.b = in_.lamp && !riftB_;
    riftA_ = in_.a;
    riftB_ = in_.lamp;
    rift_.war.fly.delta = rift_.orbit.fly.delta = rift_.horizon.fly.delta = vec3(0);
    if (travel_ >= 0) return;
    Builder panel(&uiMesh_);
    c.panel = &panel;
    if (zone_ == Z_NEXUS) rift_.nexus.update(c, m);
    else if (zone_ == Z_STAGE) rift_.stage.update(c, m);
    else if (zone_ == Z_CITY) rift_.siege.update(c, m);
    else {
        if (zone_ == Z_ORBIT) rift_.orbit.update(c, m); else if (zone_ == Z_HORIZON) rift_.horizon.update(c, m); else rift_.war.update(c, m);
        const vec3 d = c.head - in_.head;   // flying: head and hands have moved
        in_.head += d;
        for (int h = 0; h < 2; ++h) { in_.hands[h].pos += d; prevHand_[h] += d; }
    }
    if (c.back.x > 1e8f && !flying() && in_.head.y < -9) {   // over the edge: space gives you back
        c.back = m.marker("spawn")->pos;
        c.sound(SND_SPARKLE, 0.9f, 1.2f);
        c.tell("Caught by the tractor beam", 2.5f);
    }
    if (c.back.x < 1e8f) { GameEvent tp{GameEvent::Teleport}; tp.pos = c.back; tp.amount = 1; ev_.push_back(tp); first_ = true; meInit_ = false; }
    riftApply(c);
    if (c.go < 0) return;
    if (zone_ == Z_ORBIT && c.go == Z_NEXUS && rift_.orbit.forge == 3) rift_.reward = true;
    if (c.go == Z_WORLD0) {   // the vote is over: which of the two worlds is yours?
        const int pair = std::max(0, rift_.stage.chosen);
        int foe = 0;
        const int home = rift_.fieldFor(rng_, pair, foe);
        rift_.war.begin(pair, home, foe);
        travel(Z_WORLD0 + home);
    } else {
        if (c.go == Z_ORBIT) { const rift::War& w = rift_.war; if (worldZone(zone_)) rift_.orbit.lost(w.how, w.home, w.foe, w.earned); else rift_.orbit = rift::Orbit(); }   // a lost match ends out there
        travel(c.go);
    }
}
