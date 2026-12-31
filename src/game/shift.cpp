// The nights: bring the fuses to the reactor, throw the lever, get out alive. And what goes with them: fear, the lamp's battery, gear.
#include "audio/audio.h"
#include "game/game.h"
#include "game/props.h"

using glm::vec3;
static const vec3 X(1, 0, 0), Y(0, 1, 0), Z(0, 0, 1);

const char* const kNightNames[kNights + 1] = {"THE POWER IS OUT", "DON'T LOOK AWAY", "IT KNOWS YOUR NAME", "COUNT US AGAIN", "THE LAST NIGHT", "OVERTIME"};
static const char* const kNightHints[kNights + 1] = {"The Husk is blind. Be quiet.", "The Plush is out. It moves when you do not look.", "They are faster now.", "Nobody is coming.", "Survive this one.", "There is no morning."};
constexpr float kLeverTop = 1.02f, kLeverLow = 0.58f;   // over the floor
static vec3 socket(const Marker& k, int i) { return k.pos + vec3(std::cos(k.yaw), 0, -std::sin(k.yaw)) * (-0.72f + 0.42f * i) + Y * 0.72f; }
static vec3 leverAt(const Marker& k, float pulled) { return k.pos + vec3(std::cos(k.yaw), 0, -std::sin(k.yaw)) * 0.78f + vec3(std::sin(k.yaw), 0, std::cos(k.yaw)) * 0.16f + Y * glm::mix(kLeverTop, kLeverLow, pulled); }
static const char* nightName(int n) { return kNightNames[std::clamp(n, 1, kNights + 1) - 1]; }

void Game::card(const std::string& a, const std::string& b, float seconds, const vec3& col) { card_ = a; cardSub_ = b; cardT_ = cardFor_ = seconds; cardCol_ = col; }

void Game::setNight(int n) {
    save_.night = std::clamp(n, 1, save_.best);
    phase_ = N_REST;
    fuses_ = 0;
    lever_ = 0;
    nightT_ = 0;
    nightDeaths_ = 0;
    difficulty();
    placeFuses();
}
void Game::difficulty() {
    const int n = save_.night - 1;
    husk_.fury = std::min(1.35f, 1 + 0.06f * n);
    husk_.keen = std::min(1.4f, 1 + 0.06f * n);
    stalker_.fury = std::min(1.5f, 1 + 0.08f * std::max(0, n - 1));
    fright_.pace = std::min(2.4f, 1 + 0.25f * n);
    fright_.name = save_.name;
}
void Game::placeFuses() {   // each in a room of its own, the first nights not too far away
    const Map& m = maps_[0];
    std::vector<Item>& l = items_.list;
    for (size_t i = 0; i < l.size();) { const bool gone = l[i].type == L_FUSE; if (gone) { for (int h = 0; h < 2; ++h) { if (hand_[h] == (int)i) hand_[h] = -1; else if (hand_[h] > (int)i) --hand_[h]; } l.erase(l.begin() + (long)i); } else ++i; }
    pack_.erase(std::remove(pack_.begin(), pack_.end(), (int)L_FUSE), pack_.end());
    static const char* const kNear[6] = {"CAFETERIA", "KITCHEN", "OFFICES", "WAREHOUSE", "LOADING DOCK", "SERVER ROOM"};
    static const char* const kFar[8] = {"LABORATORY", "CONTAINMENT", "TOY LINE", "VAULT", "THE NEST", "MEDBAY", "CREW QUARTERS", "WASHROOM"};
    std::vector<int> pool;
    for (const char* n : kNear) if (m.find(n) >= 0) pool.push_back(m.find(n));
    if (save_.night > 1) for (const char* n : kFar) if (m.find(n) >= 0) pool.push_back(m.find(n));
    for (int k = fuses_; k < kFuses && !pool.empty(); ++k) {
        const int at = rng_.i((int)pool.size()), room = pool[(size_t)at];
        pool.erase(pool.begin() + at);
        Item it;
        it.type = L_FUSE;
        vec3 p = m.nav.random(rng_, room);
        for (int t = 0; t < 12 && !m.nav.connected(p, m.marker("husk")->pos); ++t) p = m.nav.random(rng_, room);
        it.pos = p + Y * 0.12f;
        it.spot = -2;
        it.seed = rng_.next() | 1u;
        it.room = room;
        it.rest = false;
        l.push_back(it);
    }
}
std::string Game::objective() const {
    if (phase_ == N_ESCAPE) return "RUN TO THE AIRLOCK";
    if (phase_ == N_REST) return "GO THROUGH THE AIRLOCK";
    if (fuses_ >= kFuses) return "PULL THE LEVER";
    for (int t : pack_) if (t == L_FUSE) return "FUSE TO THE REACTOR";
    for (int h = 0; h < 2; ++h) if (hand_[h] >= 0 && items_.list[hand_[h]].type == L_FUSE) return "FUSE TO THE REACTOR";
    const Item* best = nullptr;
    for (const Item& it : items_.list) if (it.type == L_FUSE && (!best || glm::length(it.pos - in_.head) < glm::length(best->pos - in_.head))) best = &it;
    return best && best->room >= 0 ? "FUSE: " + maps_[0].rooms[best->room].name : std::string("FIND THE FUSES");
}

void Game::shift(float dt) {
    cardT_ = std::max(0.0f, cardT_ - dt);
    if (titleT_ > 0 && zone_ == Z_FACILITY) {   // it waits for the first time in the building
        const float was = titleT_;
        titleT_ -= dt;
        if (titleT_ > 1.5f && titleT_ < kTitleTime - 2 && xzDist(in_.head, maps_[0].marker("spawn")->pos) > 4.5f) titleT_ = 1.51f;   // nobody has to wait for it
        if (was >= kTitleTime) { ev_.push_back({GameEvent::Sfx, SND_RUMBLE, {}, 0.9f, 0.9f}); ev_.push_back({GameEvent::Sfx, SND_SWELL, {}, 1.6f, 0.5f}); }
        if (was > 1.5f && titleT_ <= 1.5f) ev_.push_back({GameEvent::Sfx, SND_BREAKER, {}, 0.9f, 0.9f});
    }
    const bool out = danger();
    gloom_ = approach(gloom_, zone_ == Z_FACILITY && !out ? 0.0f : 1.0f, dt * 1.2f);
    // the lamp
    if (!out) charge_ = std::min(1.0f, charge_ + dt * 0.25f);
    else if (lamp_ && !caught()) {
        const float was = charge_;
        charge_ = std::max(0.0f, charge_ - dt / (save_.gear & GEAR_BATTERY ? 540.0f : 270.0f));
        if (was > 0.2f && charge_ <= 0.2f) { say("The lamp is running low. Find a BATTERY.", 4); ev_.push_back({GameEvent::Sfx, SND_BUZZ, {}, 0.7f, 0.4f}); }
        if (was > 0 && charge_ <= 0) { say("The lamp is dead.", 4); ev_.push_back({GameEvent::Sfx, SND_EMPTY, {}, 0.8f, 1.0f}); }
    }
    if (zone_ != Z_FACILITY) { fear_ = approach(fear_, 0, dt * 0.2f); return; }
    if (out && titleT_ > 0) titleT_ = 0;

    // ---- fear
    if (!out) fear_ = approach(fear_, 0, dt * 0.14f);
    else if (!caught()) {
        const vec3 l = maps_[0].lightAt(in_.head);
        const bool dark = (l.x + l.y + l.z) * mainsLevel() < 0.35f && !(lamp_ && charge_ > 0);
        const float hd = huskOn_ ? xzDist(husk_.walk.pos, in_.head) : 99, sd = stalker_.here ? xzDist(stalker_.walk.pos, in_.head) : 99;
        float up = dark ? 0.035f : 0;
        if (hd < 14) up += 0.055f * (1 - hd / 14) * (husk_.state == Husk::HUNT ? 2.4f : 1.0f);
        if (stalker_.seen && sd < 18) up += 0.05f;
        if (sd < 5) up += 0.05f;
        if (fright_.watching()) up += 0.03f;
        if (fright_.blackout() || fright_.closing().w > 0) up += 0.03f;
        if (phase_ == N_ESCAPE) up += 0.02f;
        for (const Item& it : items_.list) if (it.type == L_GLOW && it.spent && glm::length(it.pos - in_.head) < 5) up -= 0.03f;
        if (petOut() && glm::length(pet_.pos - in_.head) < 3) up -= 0.012f;   // it helps to have somebody small to look after
        fear_ = up > 0.004f ? std::min(1.0f, fear_ + up * dt) : fear_ > 0.12f ? std::max(0.12f, fear_ - dt * 0.022f) : std::min(0.12f, fear_ + dt * 0.01f);
        const float j = fright_.takeJolt();
        if (j > 0) { fear_ = std::min(1.0f, fear_ + j); shake_ = std::max(shake_, j * 2.4f); }
        if (fear_ > 0.55f && (breathT_ -= dt) <= 0) {   // you hear yourself. so does it.
            breathT_ = 3.4f - 1.4f * fear_;
            ev_.push_back({GameEvent::Sfx, SND_BREATH, {}, 1.25f + 0.25f * fear_, 0.35f + 0.4f * fear_});
            if (fear_ > 0.85f) { feedNoise(in_.head, 8); if (!panicSaid_) { panicSaid_ = true; say("You are breathing too loud. Get to some light.", 4); } }
        }
        if (fear_ < 0.5f) panicSaid_ = false;
        if (fear_ > 0.4f && (hd > 16 || !huskOn_) && (beat_ -= dt) < 0) { beat_ = 1.05f - 0.5f * fear_; ev_.push_back({GameEvent::Sfx, SND_HEARTBEAT, {}, 1, 0.75f * fear_}); ev_.push_back({GameEvent::Haptic, -1, {}, 0.10f * fear_}); }
        // the plushie knows before you do
        if (petOut() && pet_.held < 0 && std::min(hd, sd) < 9 && (warnT_ -= dt) <= 0) { warnT_ = 2.4f; sfx(ev_, SND_SQUEAK, pet_.pos, 0.6f, 0.8f); pet_.vel += Y * 1.6f; }
    }
    fright_.fear = fear_;

    // ---- the night
    nightT_ += phase_ == N_FIND || phase_ == N_ESCAPE ? dt : 0;
    if (phase_ == N_REST && out) {
        phase_ = N_FIND;
        card("NIGHT " + std::to_string(save_.night), nightName(save_.night), 5.5f, {1.0f, 0.2f, 0.14f});
        ev_.push_back({GameEvent::Sfx, SND_BREAKER, {}, 0.6f, 1.0f});
        ev_.push_back({GameEvent::Sfx, SND_RUMBLE, {}, 0.8f, 1.0f});
        say(kNightHints[std::clamp(save_.night, 1, kNights + 1) - 1], 8);
    }
    const Marker* k = maps_[0].marker("power");
    if (phase_ == N_FIND && k) {
        if ((hum_ -= dt) <= 0) {   // the fuses can be heard
            hum_ = 2.3f;
            for (const Item& it : items_.list) if (it.type == L_FUSE && glm::length(it.pos - in_.head) < 15) sfx(ev_, SND_HUM, it.pos, 0.55f, 1.6f);
        }
        for (int h = 0; h < 2 && fuses_ < kFuses; ++h) {
            if (hand_[h] < 0 || items_.list[hand_[h]].type != L_FUSE || glm::length(in_.hands[h].pos - socket(*k, fuses_)) > 0.42f) continue;
            items_.list.erase(items_.list.begin() + hand_[h]);
            for (int o = 0; o < 2; ++o) if (o != h && hand_[o] > hand_[h]) --hand_[o];
            hand_[h] = -1;
            sfx(ev_, SND_FUSE, socket(*k, fuses_), 1.0f);
            sfx(ev_, SND_CLANG, socket(*k, fuses_), 0.5f, 1.3f);
            ev_.push_back({GameEvent::Haptic, h, {}, 0.8f});
            ++fuses_;
            feedNoise(k->pos + Y, 14);
            say(fuses_ < kFuses ? "FUSE " + std::to_string(fuses_) + " OF " + std::to_string(kFuses) : "That was the last one. PULL THE LEVER, THEN RUN.", 4);
        }
        bool on = false;
        for (int h = 0; h < 2; ++h) {
            const HandIn& in = in_.hands[h];
            if (!in.gripping() || hand_[h] >= 0 || glm::length(in.pos - leverAt(*k, lever_)) > 0.34f) continue;
            on = true;
            const float want = std::clamp((k->pos.y + kLeverTop - in.pos.y) / (kLeverTop - kLeverLow), 0.0f, 1.0f);
            if (fuses_ < kFuses) { if (want > 0.15f && leverSaid_ <= 0) { leverSaid_ = 3; sfx(ev_, SND_BUZZ, k->pos + Y, 0.7f, 0.6f); say("No power. It needs " + std::to_string(kFuses - fuses_) + " more.", 3); } lever_ = std::min(want, 0.15f); }
            else {
                if (std::floor(want * 5) > std::floor(lever_ * 5)) { sfx(ev_, SND_CLICK, in.pos, 0.8f, 0.6f); ev_.push_back({GameEvent::Haptic, h, {}, 0.5f}); }
                lever_ = std::max(lever_, want);
                if (lever_ > 0.92f) powerOn();
            }
        }
        if (!on && phase_ == N_FIND) lever_ = approach(lever_, 0, dt * 1.5f);
        leverSaid_ -= dt;
    } else if (phase_ == N_ESCAPE) {
        if ((siren_ -= dt) <= 0) { siren_ = 3.9f; ev_.push_back({GameEvent::Sfx, SND_SIREN, {}, 1.0f, 0.30f}); }
        if (out && !caught() && (tell_ -= dt) <= 0) { tell_ = 7.5f; if (huskOn_) husk_.hear(maps_[0], in_.head, 60); }   // the light shows it the way
        if (!out && !caught() && travel_ < 0) survive();
    }
}
void Game::powerOn() {
    phase_ = N_ESCAPE;
    lever_ = 1;
    siren_ = 1.2f;
    tell_ = 2.5f;
    shake_ = 1.2f;
    for (const int s : {SND_BREAKER, SND_GEN, SND_RUMBLE}) ev_.push_back({GameEvent::Sfx, s, {}, 0.8f, 1.0f});
    ev_.push_back({GameEvent::Haptic, -1, {}, 1.0f});
    card("POWER ON", "EVERYTHING HEARD THAT.  RUN.", 4.5f, {1.0f, 0.25f, 0.15f});
    say("Back to the airlock. Do not stop.", 6);
    if (huskOn_ && xzDist(husk_.walk.pos, in_.head) < 22) husk_.reset(maps_[0], rng_, in_.head);   // never right on top of the player
    fear_ = std::max(fear_, 0.45f);
}
void Game::survive() {
    const int n = save_.night;
    const bool first = n >= save_.best;
    const int pay = (100 + 60 * std::min(n, 10)) / (first ? 1 : 2) + (nightDeaths_ == 0 ? 50 : 0);
    save_.coins += pay;
    const int s = (int)nightT_;
    char tm[16];
    std::snprintf(tm, sizeof tm, "%d:%02d", s / 60, s % 60);
    std::string sub = "+" + std::to_string(pay) + " SPACECOINS     TIME " + tm + "     " + (nightDeaths_ == 0 ? std::string("NOT A SCRATCH") : "DIED " + std::to_string(nightDeaths_) + (nightDeaths_ == 1 ? " TIME" : " TIMES"));
    card("NIGHT " + std::to_string(n) + " SURVIVED", sub, 8, {0.45f, 1.0f, 0.6f});
    if (first) save_.best = std::min(99, n + 1);
    if (first && n == kNights) { save_.hats |= 1u << kMaskHat; save_.hat = kMaskHat; say("You lived through the last night. The BONE MASK is yours. There is always overtime.", 9); }
    else say(first ? "NIGHT " + std::to_string(n + 1) + " is waiting behind the airlock." : "Pick another night at the board.", 8);
    ev_.push_back({GameEvent::Sfx, SND_LEVELUP, {}, 0.8f, 0.9f});
    saveWanted_ = true;
    setNight(n + 1);
    husk_.reset(maps_[0], rng_, in_.head);
}
float Game::mainsLevel() const {
    if (zone_ == Z_MONK) return hall_.lights;
    if (zone_ != Z_FACILITY) return zone_ >= Z_ARENA0 && zone_ <= Z_ARENA2 ? 0.45f : 1.0f;   // the arenas run on the emergency circuit
    const float out = phase_ == N_ESCAPE ? 0.62f + 0.30f * std::sin(time_ * 4.2f)   : 0.50f;
    const float wake = titleT_ > 0 ? 0.25f + 0.75f * (1 - smooth01(titleT_ / 1.5f)) : 1.0f;   // the lamps come on when the title goes
    return glm::mix(0.8f * wake, out, gloom_);
}
bool Game::charmSaves(const vec3& from) {
    if (save_.charms <= 0) return false;
    --save_.charms;
    saveWanted_ = true;
    shake_ = 1;
    fear_ = std::min(1.0f, fear_ + 0.4f);
    for (const int s : {SND_GLASS, SND_SHRIEK, SND_STINGER}) ev_.push_back({GameEvent::Sfx, s, {}, 1.1f, 0.8f});
    ev_.push_back({GameEvent::Haptic, -1, {}, 1.0f});
    gore_.burst(glm::mix(from + Y, in_.head, 0.5f), Y, 30, 2.5f, rng_);
    say("YOUR CHARM BROKE.  RUN.", 4);
    return true;
}

// ---------------------------------------------------------------------------------------------- panels
void Game::shiftPanels(Builder& b) {
    const Map& m = maps_[zone_];
    const vec3 amber(1.0f, 0.7f, 0.25f), red(1.0f, 0.25f, 0.18f), green(0.35f, 1.0f, 0.5f), blue(0.35f, 0.75f, 1.0f), grey(0.7f, 0.75f, 0.8f);
    if (zone_ != Z_FACILITY) return;
    if (const Marker* k = m.marker("mission")) if (glm::length(k->pos - in_.head) < 11) {
        ui_.begin(b, k->pos, k->yaw, 1.9f, 1.35f, "TONIGHT", red);
        ui_.text(0, 0.40f, 0.12f, "NIGHT " + std::to_string(save_.night), red, 0, 2.2f);
        ui_.text(0, 0.27f, 0.05f, nightName(save_.night), vec3(0.95f), 0, 1.2f);
        const bool done[4] = {phase_ != N_REST, fuses_ >= kFuses || phase_ == N_ESCAPE, phase_ == N_ESCAPE, false};
        const std::string step[4] = {"1  Go out through the airlock", "2  Find the fuses   " + std::to_string(fuses_) + " / " + std::to_string(kFuses), "3  Put them in at the REACTOR, pull the lever", "4  Come back alive"};
        for (int i = 0; i < 4; ++i) ui_.text(-0.82f, 0.15f - i * 0.085f, 0.042f, step[i], done[i] ? green : vec3(0.9f), 1, done[i] ? 1.2f : 0.6f);
        const bool first = save_.night >= save_.best;
        ui_.text(0, -0.24f, 0.05f, "PAYS  " + std::to_string((100 + 60 * std::min(save_.night, 10)) / (first ? 1 : 2)) + "  +50 IF YOU DO NOT DIE", amber, 0, 1.3f);
        const bool rest = phase_ == N_REST;
        if (ui_.button(-0.55f, -0.43f, 0.6f, 0.15f, "< EARLIER", blue, rest && save_.night > 1)) { setNight(save_.night - 1); saveWanted_ = true; sfx(ev_, SND_CONFIRM, k->pos, 0.6f, 0.9f); }
        if (ui_.button(0.55f, -0.43f, 0.6f, 0.15f, "LATER >", blue, rest && save_.night < save_.best)) { setNight(save_.night + 1); saveWanted_ = true; sfx(ev_, SND_CONFIRM, k->pos, 0.6f, 1.1f); }
        ui_.text(0, -0.58f, 0.033f, "furthest night reached: " + std::to_string(save_.best), grey);
        ui_.end();
        auto s = b.at(flat(k->pos), k->yaw);
        for (int i = -1; i <= 1; i += 2) b.box({i * 0.7f, 0.4f, -0.08f}, {0.04f, 0.4f, 0.04f}, prop::Dark, 0.01f);
        b.box({0, 0.02f, -0.06f}, {0.85f, 0.02f, 0.2f}, prop::Dark, 0.01f);
    }
    if (const Marker* k = m.marker("gear")) if (glm::length(k->pos - in_.head) < 9) {
        ui_.begin(b, k->pos, k->yaw, 1.8f, 1.45f, "GEAR", blue);
        ui_.text(0, 0.50f, 0.05f, std::to_string(save_.coins) + " SPACECOINS", amber, 0, 1.2f);
        for (int i = 0; i < 4; ++i) {
            const float y = 0.34f - i * 0.25f;
            const bool charm = i == 3, own = !charm && (save_.gear >> i & 1);
            const std::string label = std::string(kGearShop[i].name) + (own ? "   OWNED" : charm ? "   " + std::to_string(kGearShop[i].cost) + "     YOU HAVE " + std::to_string(save_.charms) : "   " + std::to_string(kGearShop[i].cost));
            if (ui_.button(0, y, 1.5f, 0.14f, label, own ? green : charm ? red : blue, !own, own)) {
                if (charm && save_.charms >= kMaxCharms) { sfx(ev_, SND_BUZZ, k->pos, 0.8f); say("You cannot carry more than three", 2); }
                else if (save_.coins < kGearShop[i].cost) { sfx(ev_, SND_BUZZ, k->pos, 0.8f); say("You need " + std::to_string(kGearShop[i].cost - save_.coins) + " more spacecoins", 2); }
                else { save_.coins -= kGearShop[i].cost; if (charm) ++save_.charms; else save_.gear |= 1 << i; saveWanted_ = true; sfx(ev_, SND_LEVELUP, k->pos, 0.8f); }
            }
            ui_.text(0, y - 0.105f, 0.033f, kGearShop[i].text, grey);
        }
        ui_.end();
    }
}

// ---------------------------------------------------------------------------------------------- the picture
void Game::shiftPicture(SceneFrame& s, Builder& b) {
    const vec3 f = in_.look * Z;
    const bool horror = zone_ == Z_FACILITY || (zone_ >= Z_ARENA0 && zone_ <= Z_ARENA2);
    const float g = horror ? gloom_ : 0;
    s.look = f;
    s.fear = std::clamp(zone_ == Z_FACILITY ? fear_ : match_.active && match_.state == Match::ROUND && match_.monster != 0 ? 0.35f : 0.0f, 0.0f, 1.0f);
    s.mood = {glm::mix(0.35f, 1.0f, g), 0.55f * g, 0.45f, save_.comfort ? 0.0f : glm::mix(0.010f, 0.030f + 0.025f * s.fear, g)};
    if (zone_ == Z_MONK) s.mood = {0.12f, 0, 0.45f, 0};   // clean, cold and bright
    if (riftZone(zone_)) s.mood = {0.10f, 0, 0.45f, 0};
    s.power *= mainsLevel();
    if (zone_ == Z_FACILITY) {
        s.dark = fright_.closing();
        s.fog = glm::mix(s.fog, glm::vec4(0.0035f, 0.0050f, 0.0055f, 0.045f), g);
        if (phase_ == N_ESCAPE) { const float k = 0.5f + 0.5f * std::sin(time_ * 4.2f); s.fog = glm::mix(s.fog, glm::vec4(0.035f * k + 0.004f, 0.002f, 0.001f, 0.05f), g); }
        if (stalker_.blink > 0) { s.power = 0; s.fog *= glm::vec4(0.1f, 0.1f, 0.1f, 1); }
        if (stalker_.here || stalker_.scare) {
            CharDraw c;
            Rig::get(MODEL_PLUSH).skin(stalker_.pose, c, PART_ALL);
            c.glow = stalker_.scare ? 1.6f : 1.0f;
            c.blood = 0.45f;
            c.wet = 0.25f;
            c.radius = 2.4f;
            c.room = stalker_.scare ? -1 : maps_[0].roomAt(stalker_.walk.pos + Y * 0.5f);
            s.chars.push_back(c);
        }
        fright_.draw(b, in_.head);
    }
    if (const Marker* k = zone_ == Z_FACILITY ? maps_[0].marker("power") : nullptr) if (glm::length(k->pos - in_.head) < 26) {
        for (int i = 0; i < kFuses; ++i) {
            const bool in = i < fuses_;
            const vec3 p = socket(*k, i);
            auto q = b.at(p, k->yaw, 0, 1.5707963f);
            if (in) drawLoot(b, L_FUSE, time_, 1); else b.cyl({-0.12f, 0, -0.02f}, {0.12f, 0, -0.02f}, 0.012f, 0.012f, 6, Glow({1.0f, 0.12f, 0.08f}, 1.0f + 0.8f * std::sin(time_ * 4 + i)));
        }
        const vec3 l = leverAt(*k, lever_), r(std::cos(k->yaw), 0, -std::sin(k->yaw)), n(std::sin(k->yaw), 0, std::cos(k->yaw));
        const vec3 piv = k->pos + r * 0.78f + Y * ((kLeverTop + kLeverLow) / 2);
        b.cyl(piv, l, 0.02f, 0.02f, 8, prop::Steel);
        b.cyl(l - r * 0.1f, l + r * 0.1f, 0.03f, 0.03f, 10, Mat(M_PLAIN, {0.85f, 0.08f, 0.05f}, 0, 1, fuses_ >= kFuses && phase_ == N_FIND ? 1.0f + 0.8f * std::sin(time_ * 7) : 0.1f));
        (void)n;
        b.text(phase_ == N_ESCAPE ? "ONLINE" : fuses_ < kFuses ? std::to_string(fuses_) + " / " + std::to_string(kFuses) : "PULL", k->pos + r * -0.3f + n * 0.012f + Y * 1.13f, r, Y, 0.10f, phase_ == N_ESCAPE ? vec3(0.3f, 1.0f, 0.45f) : vec3(1.0f, 0.35f, 0.15f), 2.5f);
    }
    // the fuses can be seen from the door
    if (zone_ == Z_FACILITY) for (const Item& it : items_.list) if (it.type == L_FUSE && it.held < 0 && glm::length(it.pos - in_.head) < 22 && (it.room < 0 || it.room >= (int)s.roomVisible.size() || s.roomVisible[it.room])) b.billboard(it.pos + Y * 0.05f, in_.head, 1.3f, D_SOFT, {1.0f, 0.45f, 0.1f}, 0.28f + 0.10f * std::sin(time_ * 5), 1);
}
void Game::shiftLights(SceneFrame& s) {
    if (stalker_.scare) {
        DynLight& l = s.lights[1];
        l.pos = stalker_.hold + Y * 0.25f;
        l.dir = -stalker_.face;
        l.cosHalf = 0;
        l.radius = 4;
        l.color = {1.0f, 0.75f, 0.6f};
        l.intensity = stalker_.scareT > Stalker::kDark ? 1.0f + 0.5f * std::sin(stalker_.scareT * 90) : 0;
    }
    if (stalker_.blink > 0) for (DynLight& l : s.lights) l.intensity = 0;
    if (zone_ == Z_FACILITY && phase_ == N_ESCAPE && danger() && s.lights[2].intensity <= 0) {   // the alarm
        DynLight& l = s.lights[2];
        l.pos = in_.head + vec3(0, 1.6f, 0) + in_.look * Z * 1.5f;
        l.dir = glm::normalize(vec3(std::sin(time_ * 4.2f), -0.5f, std::cos(time_ * 4.2f)));
        l.cosHalf = 0.35f;
        l.radius = 14;
        l.color = {1.0f, 0.08f, 0.04f};
        l.intensity = 2.6f;
    }
}
void Game::shiftHud(Builder& b) {
    vec3 f = flat(in_.look * Z);
    f = glm::length(f) > 0.1f ? glm::normalize(f) : vec3(0, 0, 1);
    const vec3 r(-f.z, 0, f.x);
    if (titleT_ > 0 && zone_ == Z_FACILITY) {   // the name of the game, hanging in front of the airlock
        const Marker* k = maps_[0].marker("spawn");
        const float a = smooth01(titleT_ / 1.5f) * smooth01((kTitleTime - titleT_) / 1.2f), fl = std::sin(time_ * 23) * std::sin(time_ * 7.7f) > 0.72f ? 0.35f : 1.0f;
        const vec3 q = k->pos + vec3(0, 1.12f, -3.4f);
        b.decal(q - Z * 0.02f, Z, Y, 7.5f, 3.4f, D_SOFT, vec3(0.0f), a, 2);
        b.decal(q - Z * 0.01f, Z, Y, 6.0f, 2.4f, D_SOFT, vec3(0.0f), a, 2);
        b.text("OODIE BOODIE", q + Y * 0.12f, X, Y, 0.33f, vec3(1.0f, 0.06f, 0.04f) * (a * fl), 0.7f);
        b.text("S E C T O R   9", q - Y * 0.27f, X, Y, 0.11f, vec3(0.95f, 0.88f, 0.75f) * a, 1.0f);
        b.text("night " + std::to_string(save_.night) + "   -   " + nightName(save_.night), q - Y * 0.50f, X, Y, 0.075f, vec3(1.0f, 0.55f, 0.25f) * a, 1.0f);
    }
    if (cardT_ > 0 && !caught()) {
        const float age = cardFor_ - cardT_, a = smooth01(cardT_ / 0.8f) * smooth01(age / 0.25f), fl = age < 0.9f && std::sin(age * 60) > 0.3f ? 0.3f : 1.0f;
        const vec3 q = in_.head + f * 1.9f + Y * 0.22f;
        const float h = std::min(0.17f, 1.7f / std::max(1.0f, Builder::textWidth(card_, 1.0f))), h2 = std::min(0.055f, 1.7f / std::max(1.0f, Builder::textWidth(cardSub_, 1.0f)));
        b.text(card_, q, r, Y, h * (1.0f + 0.03f * age / cardFor_), cardCol_ * (a * fl), 0.8f);
        b.text(cardSub_, q - Y * 0.17f, r, Y, h2, vec3(0.95f, 0.9f, 0.8f) * a, 1.2f);
    }
    // the wrist: what to do next, the lamp, the heart, and the tracker
    if (zone_ != Z_FACILITY || handMissing(0) || !in_.hands[0].active) return;
    const glm::mat3 h = basisFromGrip(in_.hands[0].rot, 0);
    const vec3 up = h[2], n = h[1], rt = glm::cross(up, n), p = in_.hands[0].pos - up * 0.10f + n * 0.052f;
    if (glm::dot(n, glm::normalize(in_.head - p)) < 0.25f) return;
    const glm::mat4 fr(glm::vec4(rt, 0), glm::vec4(up, 0), glm::vec4(n, 0), glm::vec4(p, 1));
    auto sc = b.with(fr);
    const vec3 red(1, 0.25f, 0.18f), green(0.4f, 1.0f, 0.5f);
    b.box({0, 0.062f, -0.006f}, {0.062f, 0.020f, 0.007f}, Mat(M_PLAIN, vec3(0.05f), 0.3f), 0.004f);
    const std::string o = objective();
    b.text(o, {0, 0.069f, 0.0025f}, X, Y, std::min(0.0095f, 0.114f / std::max(1.0f, Builder::textWidth(o, 1.0f))), phase_ == N_ESCAPE ? red : vec3(1.0f, 0.6f, 0.3f), 1.8f);
    const int bpm = 68 + (int)(98 * fear_);
    b.text(std::to_string(bpm), {0.045f, 0.052f, 0.0025f}, X, Y, 0.009f, fear_ > 0.6f ? red : green, 1.5f);
    for (int i = 0; i < 26; ++i) {   // the trace of the heart
        const float x = i / 25.0f, u = std::fmod(x * 2.2f - time_ * bpm / 60.0f * 0.5f + 100, 1.0f), v = u < 0.10f ? std::sin(u * 62.8f) * 0.0065f : u > 0.25f && u < 0.36f ? std::sin((u - 0.25f) * 28.5f) * 0.002f : 0.0f;
        b.box({-0.055f + 0.085f * x, 0.051f + v, 0.002f}, {0.0019f, 0.0007f + std::fabs(v) * 0.15f, 0.0006f}, Glow(fear_ > 0.6f ? red : green, 2), 0);
    }
    b.box({0, -0.0365f, 0.002f}, {0.05f, 0.0018f, 0.0008f}, Mat(M_PLAIN, vec3(0.12f)), 0);
    b.box({-0.05f + 0.05f * charge_, -0.0365f, 0.0024f}, {0.05f * charge_ + 0.0004f, 0.0018f, 0.0008f}, Glow(charge_ < 0.2f ? red : vec3(1.0f, 0.9f, 0.6f), charge_ < 0.2f && std::sin(time_ * 9) > 0 ? 0.4f : 2), 0);
    if (save_.charms) b.text("CHARM x" + std::to_string(save_.charms), {-0.032f, 0.0285f, 0.0025f}, X, Y, 0.0075f, red, 1.5f);
    if (!(save_.gear & GEAR_SCANNER)) return;
    const vec3 c(0, 0.112f, -0.006f);   // the tracker: a little screen on the back of the hand, ahead is up
    b.cyl(c - Z * 0.012f, c - Z * 0.001f, 0.045f, 0.045f, 22, Mat(M_PLAIN, vec3(0.05f), 0.3f));
    b.cyl(c - Z * 0.001f, c + Z * 0.0004f, 0.040f, 0.040f, 22, Mat(M_PLAIN, {0.01f, 0.09f, 0.04f}, 0, 1, 0.8f));
    const float sweep = std::fmod(time_, 1.6f) / 1.6f;
    b.torus(c + Z * 0.001f, Z, 0.040f * std::max(0.05f, sweep), 0.0006f, 22, 4, Glow(green, 1.6f * (1 - sweep)));
    b.gem(c + Z * 0.001f, 0.0022f, 0.002f, 4, Glow(vec3(1), 2));
    for (int i = 0; i < blips_; ++i) { const vec3 d = blip_[i] - in_.head; const float dist = std::hypot(d.x, d.z); const vec3 q = c + vec3(glm::dot(d, r), glm::dot(d, f), 0) * (0.040f / 20.0f) + Z * 0.0015f; if (dist < 19.5f) b.sphere(q, vec3(0.0032f, 0.0032f, 0.001f), Glow(red, 4.5f * (1 - blipT_ / 1.6f) + 0.5f), 4, 8); }
}
void Game::tracker(float dt) {   // sweeps every 1.6 s, and only shows what moves
    if (!(save_.gear & GEAR_SCANNER) || !danger() || caught()) { blips_ = 0; return; }
    if ((blipT_ += dt) < 1.6f) return;
    blipT_ = 0;
    blips_ = 0;
    auto add = [&](const vec3& p) { if (blips_ < 4 && xzDist(p, in_.head) < 20) blip_[blips_++] = p; };
    if (huskOn_) add(husk_.walk.pos);
    if (stalker_.here && !stalker_.seen) add(stalker_.walk.pos);
    if (fright_.figure() && fright_.kind() == Fright::RUN) add(fright_.watcherPos());
    if (fear_ > 0.7f && rng_.chance(0.3f)) { const float a = rng_.range(0, 6.28f), d = rng_.range(2, 9); add(in_.head + vec3(std::sin(a) * d, 0, std::cos(a) * d)); }   // it is afraid as well
    float best = 99;
    for (int i = 0; i < blips_; ++i) best = std::min(best, xzDist(blip_[i], in_.head));
    ev_.push_back({GameEvent::Sfx, SND_BEEP, {}, blips_ ? 1.9f - best * 0.05f : 0.5f, blips_ ? 0.34f : 0.07f});
}
