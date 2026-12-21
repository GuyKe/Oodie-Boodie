#include "ape/items.h"

#include "audio/audio.h"

#include <glm/gtc/matrix_transform.hpp>

using glm::vec3;

namespace {
struct Info { const char* name; int value; float radius; };
const Info kInfo[I_COUNT] = {
    {"BOLT", 12, 0.22f},      {"SCRAP", 20, 0.26f},      {"GOLD BAR", 90, 0.26f},   {"DIAMOND", 150, 0.22f}, {"ORE", 45, 0.26f},
    {"FUSE", 0, 0.24f},       {"RED KEYCARD", 0, 0.24f}, {"BLUE KEYCARD", 0, 0.24f}, {"PICKAXE", 0, 0.3f},   {"FLARE", 0, 0.24f},
    {"PISTOL", 0, 0.26f},     {"SHOTGUN", 0, 0.3f},      {"ALMOND WATER", 30, 0.24f}, {"BATTERY", 25, 0.22f},
    {"RIFLE", 0, 0.32f},      {"FUEL CAN", 0, 0.3f},     {"REPAIR KIT", 0, 0.28f},
};
}  // namespace

const char* itemName(int k) { return kInfo[std::clamp(k, 0, (int)I_COUNT - 1)].name; }
int itemValue(int k) { return kInfo[std::clamp(k, 0, (int)I_COUNT - 1)].value; }
bool itemSellable(int k) { return itemValue(k) > 0; }
float itemRadius(int k) { return kInfo[std::clamp(k, 0, (int)I_COUNT - 1)].radius; }

void drawItem(DecorBuilder& b, const Item& it, float time) {
    b.setTransform(glm::translate(glm::mat4(1.0f), it.pos) * glm::mat4_cast(it.rot));
    switch (it.kind) {
    case I_BOLT:
        b.cylinder(glm::mat4(1.0f), 0.04f, 0.05f, 6, DC_METAL);
        b.cylinder(glm::translate(glm::mat4(1.0f), vec3(0, -0.09f, 0)), 0.02f, 0.06f, 6, DC_METAL_DK);
        break;
    case I_SCRAP:
        b.box({0, 0, 0}, {0.1f, 0.012f, 0.07f}, 0.3f, DC_RUST);
        b.box({0.02f, 0.02f, 0}, {0.06f, 0.012f, 0.1f}, -0.4f, DC_METAL);
        b.box({-0.03f, 0.04f, 0.02f}, {0.03f, 0.03f, 0.03f}, 0.8f, DC_METAL_DK);
        break;
    case I_GOLD:
        b.box({0, 0, 0}, {0.1f, 0.04f, 0.05f}, 0, DC_GOLD);
        b.box({0, 0.03f, 0}, {0.075f, 0.014f, 0.032f}, 0, DC_YELLOW);
        b.box({0.03f, 0.044f, 0.0f}, {0.03f, 0.004f, 0.012f}, 0, DC_WHITE, true);
        break;
    case I_DIAMOND:
        b.gem(glm::scale(glm::mat4(1.0f), vec3(1, 1.4f, 1)), 0.07f, DC_DIAMOND, true);
        break;
    case I_ORE:
        b.sphereM(glm::scale(glm::mat4(1.0f), vec3(0.1f, 0.075f, 0.09f)), DC_CONCRETE_DK, false, 4, 8);
        b.sphereM(glm::translate(glm::mat4(1.0f), vec3(0.05f, 0.03f, 0.02f)) * glm::scale(glm::mat4(1.0f), vec3(0.04f)), DC_RUST, false, 3, 6);
        b.sphereM(glm::translate(glm::mat4(1.0f), vec3(-0.03f, 0.04f, 0.04f)) * glm::scale(glm::mat4(1.0f), vec3(0.03f)), DC_GOLD, false, 3, 6);
        break;
    case I_FUSE:
        b.cylinder(glm::rotate(glm::mat4(1.0f), 1.5708f, vec3(0, 0, 1)), 0.026f, 0.06f, 8, DC_GLASS_TEAL);
        for (float s : {-1.0f, 1.0f}) b.cylinder(glm::translate(glm::rotate(glm::mat4(1.0f), 1.5708f, vec3(0, 0, 1)), vec3(0, 0, 0)) * glm::translate(glm::mat4(1.0f), vec3(0, 0.075f * s, 0)), 0.03f, 0.018f, 8, DC_METAL);
        b.box({0, 0, 0}, {0.04f, 0.004f, 0.004f}, 0, DC_AMBER, true);
        break;
    case I_KEY_RED:
    case I_KEY_BLUE:
        b.box({0, 0, 0}, {0.055f, 0.004f, 0.035f}, 0, DC_WHITE);
        b.box({0, 0.005f, 0.012f}, {0.055f, 0.002f, 0.01f}, 0, it.kind == I_KEY_RED ? DC_RED : DC_NEON_BLUE, true);
        b.box({-0.03f, 0.005f, -0.008f}, {0.012f, 0.002f, 0.012f}, 0, DC_GOLD);
        break;
    case I_PICKAXE:
        b.taper({0, -0.3f, 0}, {0, 0.3f, 0}, 0.016f, 0.014f, 6, DC_WOOD);
        b.box({0, 0.3f, 0}, {0.17f, 0.018f, 0.018f}, 0, DC_METAL);
        b.pyramid(glm::translate(glm::mat4(1.0f), vec3(0.17f, 0.3f, 0)) * glm::rotate(glm::mat4(1.0f), -1.5708f, vec3(0, 0, 1)), {0.018f, 0.018f}, 0.1f, DC_METAL);
        b.pyramid(glm::translate(glm::mat4(1.0f), vec3(-0.17f, 0.3f, 0)) * glm::rotate(glm::mat4(1.0f), 1.5708f, vec3(0, 0, 1)), {0.018f, 0.018f}, 0.1f, DC_METAL);
        break;
    case I_FLARE:
        b.taper({0, -0.1f, 0}, {0, 0.1f, 0}, 0.022f, 0.022f, 8, DC_RED);
        b.cylinder(glm::translate(glm::mat4(1.0f), vec3(0, 0.1f, 0)), 0.018f, 0.012f, 8, DC_METAL_DK);
        if (it.lit) {
            const float f = 0.8f + 0.2f * std::sin(time * 40.0f);
            b.sphereM(glm::translate(glm::mat4(1.0f), vec3(0, 0.15f, 0)) * glm::scale(glm::mat4(1.0f), vec3(0.04f * f, 0.06f * f, 0.04f * f)), DC_NEON_RED, true, 3, 6);
            b.sphereM(glm::translate(glm::mat4(1.0f), vec3(0, 0.14f, 0)) * glm::scale(glm::mat4(1.0f), vec3(0.02f, 0.035f, 0.02f)), DC_YELLOW, true, 3, 6);
        }
        break;
    case I_PISTOL:
        b.box({0, 0.02f, 0}, {0.02f, 0.03f, 0.1f}, 0, DC_METAL_DK);
        b.box({0, -0.04f, -0.05f}, {0.018f, 0.06f, 0.025f}, 0.0f, DC_BLACK);
        b.box({0, 0.0f, 0.12f}, {0.012f, 0.012f, 0.04f}, 0, DC_METAL);
        break;
    case I_SHOTGUN:
        b.box({0, 0.02f, 0.08f}, {0.025f, 0.025f, 0.28f}, 0, DC_METAL_DK);
        b.box({0, -0.01f, 0.06f}, {0.03f, 0.02f, 0.1f}, 0, DC_WOOD);
        b.box({0, -0.02f, -0.24f}, {0.025f, 0.05f, 0.1f}, 0.0f, DC_WOOD_DARK);
        break;
    case I_RIFLE:
        b.box({0, 0.02f, 0.14f}, {0.022f, 0.026f, 0.42f}, 0, DC_METAL_DK);
        b.box({0, 0.0f, 0.62f}, {0.012f, 0.012f, 0.14f}, 0, DC_METAL);
        b.box({0, -0.02f, -0.2f}, {0.026f, 0.05f, 0.12f}, 0, DC_WOOD_DARK);
        b.box({0, -0.07f, 0.06f}, {0.016f, 0.06f, 0.02f}, 0, DC_BLACK);
        b.box({0, 0.065f, 0.12f}, {0.012f, 0.02f, 0.1f}, 0, DC_METAL);
        b.box({0, 0.036f, 0.5f}, {0.006f, 0.012f, 0.006f}, 0, DC_NEON_RED, true);
        break;
    case I_FUELCAN:
        b.box({0, 0, 0}, {0.1f, 0.14f, 0.05f}, 0, DC_RED);
        b.box({0, 0.0f, 0.051f}, {0.06f, 0.03f, 0.002f}, 0, DC_YELLOW);
        b.box({0.05f, 0.16f, 0}, {0.03f, 0.025f, 0.03f}, 0, DC_METAL_DK);
        b.box({-0.03f, 0.165f, 0}, {0.05f, 0.012f, 0.012f}, 0, DC_METAL);
        break;
    case I_REPAIR:
        b.box({0, 0, 0}, {0.13f, 0.07f, 0.08f}, 0, DC_GREEN);
        b.box({0, 0.0f, 0.081f}, {0.04f, 0.012f, 0.002f}, 0, DC_WHITE);
        b.box({0, 0.0f, 0.081f}, {0.012f, 0.04f, 0.002f}, 0, DC_WHITE);
        b.box({0, 0.08f, 0}, {0.05f, 0.012f, 0.012f}, 0, DC_METAL);
        break;
    case I_BOTTLE:
        b.taper({0, -0.08f, 0}, {0, 0.05f, 0}, 0.04f, 0.04f, 8, DC_GLASS_TEAL);
        b.taper({0, 0.05f, 0}, {0, 0.11f, 0}, 0.04f, 0.014f, 8, DC_GLASS_TEAL);
        b.box({0, -0.015f, 0}, {0.041f, 0.03f, 0.041f}, 0, DC_SKY);
        break;
    case I_BATTERY:
        b.box({0, 0, 0}, {0.04f, 0.07f, 0.04f}, 0, DC_METAL_DK);
        b.box({0, 0.075f, 0}, {0.015f, 0.01f, 0.015f}, 0, DC_METAL);
        b.box({0, 0.02f, 0.041f}, {0.03f, 0.02f, 0.002f}, 0, DC_GREEN, true);
        break;
    }
    b.setTransform(glm::mat4(1.0f));
}

void ItemSystem::clear() {
    items_.clear();
    pack_.clear();
    nextId_ = 1;
    prevGrip_[0] = prevGrip_[1] = false;
}

int ItemSystem::spawn(int kind, const vec3& pos, const vec3& vel) {
    Item it;
    it.kind = kind;
    it.pos = pos;
    it.vel = vel;
    it.id = nextId_++;
    it.rot = glm::angleAxis((float)(it.id * 1.7f), vec3(0, 1, 0));
    if (kind == I_PISTOL) it.ammo = 12;
    if (kind == I_SHOTGUN) it.ammo = 6;
    if (kind == I_RIFLE) it.ammo = 24;
    it.resting = glm::length(vel) < 1e-4f && world_ == nullptr;
    items_.push_back(it);
    return it.id;
}

Item* ItemSystem::held(int h) {
    for (Item& it : items_) if (!it.gone && it.heldBy == h) return &it;
    return nullptr;
}
const Item* ItemSystem::held(int h) const {
    for (const Item& it : items_) if (!it.gone && it.heldBy == h) return &it;
    return nullptr;
}
Item* ItemSystem::find(int id) {
    for (Item& it : items_) if (it.id == id && !it.gone) return &it;
    return nullptr;
}

vec3 ItemSystem::packCenter(const vec3& head, const vec3& fwd) const {
    vec3 f = flat(fwd);
    f = glm::length(f) > 1e-3f ? glm::normalize(f) : vec3(0, 0, -1);
    return head - f * 0.3f + vec3(0, -0.32f, 0);
}

void ItemSystem::physics(Item& it, float dt) {
    if (it.heldBy >= 0 || it.resting) return;
    it.vel.y -= 9.8f * dt;
    const float len = glm::length(it.vel) * dt;
    const float r = 0.06f;
    CastHit h;
    if (world_ && len > 1e-6f && world_->sphereCast(it.pos, r, glm::normalize(it.vel), len + 0.002f, h)) {
        it.pos += glm::normalize(it.vel) * std::max(0.0f, h.distance - 0.002f);
        const float vn = glm::dot(it.vel, h.normal);
        it.vel -= 1.3f * vn * h.normal;
        it.vel *= h.normal.y > 0.6f ? 0.6f : 0.75f;
        it.spin *= 0.5f;
        if (h.normal.y > 0.6f && glm::length(it.vel) < 0.6f) { it.resting = true; it.vel = vec3(0); it.spin = vec3(0); }
    } else {
        it.pos += it.vel * dt;
    }
    const float sp = glm::length(it.spin);
    if (sp > 1e-4f) it.rot = glm::normalize(glm::angleAxis(sp * dt, it.spin / sp) * it.rot);
    if (!world_ && it.pos.y < -50) it.gone = true;
}

void ItemSystem::update(float dt, const vec3& head, const vec3& fwd, const HandIn hands[2], std::vector<GameEvent>& ev) {
    auto sfx = [&](int id, const vec3& p, float gain = 1.0f) { GameEvent e; e.type = GameEvent::Sfx; e.id = id; e.pos = p; e.gain = gain; e.positional = true; ev.push_back(e); };
    auto buzz = [&](int h, float s) { GameEvent e; e.type = GameEvent::Haptic; e.id = h; e.amount = s; ev.push_back(e); };
    const vec3 pack = packCenter(head, fwd);
    for (int h = 0; h < 2; ++h) {
        const HandIn& hd = hands[h];
        const bool grip = hd.gripping();
        Item* hi = held(h);
        if (hi) {
            if (!hd.active || !grip) {   // let go: into the backpack, or thrown
                hi->heldBy = -1;
                if (glm::length(hd.pos - pack) < 0.34f && (int)pack_.size() < packSlots_ && hi->kind != I_PICKAXE) {
                    pack_.push_back(hi->kind);
                    hi->gone = true;
                    sfx(SND_PICKUP, hd.pos, 0.7f);
                    buzz(h, 0.3f);
                } else {
                    hi->vel = hd.vel * 1.1f;
                    hi->spin = hd.vel.length() > 0.5f ? glm::cross(vec3(0, 1, 0), hd.vel) * 0.8f : vec3(0);
                    hi->resting = false;
                    sfx(SND_DROP, hd.pos, 0.4f);
                }
            } else {
                hi->pos = hd.pos + hd.rot * vec3(0, 0, -0.05f);
                hi->rot = hd.rot;
                hi->vel = hd.vel;
                if (hi->kind == I_PICKAXE) hi->rot = hd.rot * glm::angleAxis(1.5708f, vec3(1, 0, 0));
                if (hi->kind == I_PISTOL || hi->kind == I_SHOTGUN || hi->kind == I_RIFLE) hi->rot = hd.rot * glm::angleAxis(3.14159f, vec3(0, 1, 0));
            }
        } else if (hd.active && grip && !prevGrip_[h]) {
            // grip pressed with an empty hand: take the nearest item in reach, else pull something out of the backpack
            Item* best = nullptr;
            float bd = 1e9f;
            for (Item& it : items_) {
                if (it.gone || it.heldBy >= 0) continue;
                const float d = glm::length(it.pos - hd.pos);
                if (d < itemRadius(it.kind) && d < bd) { bd = d; best = &it; }
            }
            if (best) {
                best->heldBy = h;
                best->resting = false;
                sfx(SND_PICKUP, hd.pos, 0.7f);
                buzz(h, 0.25f);
            } else if (glm::length(hd.pos - pack) < 0.34f && !pack_.empty()) {
                const int k = pack_.back();
                pack_.pop_back();
                const int id = spawn(k, hd.pos);
                Item* n = find(id);
                n->heldBy = h;
                sfx(SND_PICKUP, hd.pos, 0.7f);
                buzz(h, 0.25f);
            }
        }
        prevGrip_[h] = hd.active && grip;
    }
    for (Item& it : items_) {
        if (it.gone) continue;
        physics(it, dt);
        if (it.kind == I_FLARE && it.lit) {
            it.timer -= dt;
            if (it.timer <= 0) { it.lit = false; }
        }
    }
    items_.erase(std::remove_if(items_.begin(), items_.end(), [](const Item& i) { return i.gone; }), items_.end());
}

void ItemSystem::draw(DecorBuilder& b, float time) const {
    for (const Item& it : items_) if (!it.gone) drawItem(b, it, time);
}

int ItemSystem::packValue() const {
    int v = 0;
    for (int k : pack_) v += itemValue(k);
    return v;
}
int ItemSystem::packCount(int kind) const {
    int n = 0;
    for (int k : pack_) n += k == kind;
    return n;
}
bool ItemSystem::takeFromPack(int kind) {
    for (size_t i = 0; i < pack_.size(); ++i)
        if (pack_[i] == kind) { pack_.erase(pack_.begin() + i); return true; }
    return false;
}
bool ItemSystem::addToPack(int kind) {
    if ((int)pack_.size() >= packSlots_) return false;
    pack_.push_back(kind);
    return true;
}

int ItemSystem::collectInside(const vec3& c, float r, bool* tookAny) {
    int total = 0;
    bool any = false;
    for (Item& it : items_) {
        if (it.gone || it.heldBy >= 0 || !itemSellable(it.kind)) continue;
        if (glm::length(it.pos - c) < r) {
            total += itemValue(it.kind);
            it.gone = true;
            any = true;
        }
    }
    if (tookAny) *tookAny = any;
    return total;
}

bool ItemSystem::consumeNear(int kind, const vec3& p, float r) {
    for (Item& it : items_)
        if (!it.gone && it.kind == kind && it.heldBy < 0 && glm::length(it.pos - p) < r) { it.gone = true; return true; }
    return false;
}

void ItemSystem::dropEverything(const vec3& at) {
    Rng r((uint32_t)(at.x * 100 + at.z * 7));
    for (int k : pack_) spawn(k, at + vec3(0, 0.3f, 0), r.unit() * 1.5f + vec3(0, 2, 0));
    pack_.clear();
    for (Item& it : items_) if (it.heldBy >= 0) { it.heldBy = -1; it.resting = false; }
}

size_t ItemSystem::liveCount() const {
    size_t n = 0;
    for (const Item& it : items_) n += !it.gone;
    return n;
}
