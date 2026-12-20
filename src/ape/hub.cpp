#include "ape/hub.h"

#include <cmath>
#include <cstdio>

#include <glm/gtc/matrix_transform.hpp>

#include "ape/body.h"
#include "ape/monsters.h"

using glm::vec3;

namespace {
constexpr float kPi = 3.14159265f;
constexpr float kWallH = 5.2f;
constexpr float kDoorW = 3.6f, kAlcove = 3.4f;
vec3 dirOf(int seg) { const float a = seg * (2 * kPi / HubMap::kSegments); return {std::sin(a), 0, -std::cos(a)}; }
vec3 rightOf(const vec3& n) { return glm::normalize(glm::cross(vec3(0, 1, 0), n)); }
}  // namespace

vec3 HubMap::segmentCenter(int seg, float inward) { return dirOf(seg) * (kRadius - inward); }
float HubMap::segmentYaw(int seg) { return yawOf(-dirOf(seg)); }
vec3 HubMap::portalSpot(int door) { return segmentCenter(door, -kAlcove * 0.55f); }
vec3 HubMap::returnPoint(int door) { return segmentCenter(door, 2.6f); }

int HubMap::doorColor(int door) const {
    static const int c[D_COUNT] = {DC_ORANGE, DC_NEON_RED, DC_RED, DC_CYAN, DC_YELLOW, DC_GREEN, DC_WALL_YEL};
    return c[std::clamp(door, 0, (int)D_COUNT - 1)];
}

int HubMap::techPages() { return ((int)unlockTable().size() + kTechPerPage - 1) / kTechPerPage; }

void HubMap::build(MapData& out) {
    out = MapData();
    Geo g(&out.mesh);
    const float R = kRadius, side = 2 * R * std::tan(kPi / kSegments);
    // floor, ceiling and the wall around
    g.floorSlab(-R - 8, -R - 8, R + 8, R + 8, 0, DC_TILE_DK);
    g.ceilingSlab(-R - 1, -R - 1, R + 1, R + 1, kWallH, DC_CONCRETE_DK);
    // tiled rings in the floor
    for (int i = 0; i < 3; ++i) {
        const float r = 3.0f + i * 3.5f;
        for (int k = 0; k < 48; ++k) {
            const float a = k * 2 * kPi / 48;
            g.deco(vec3(std::sin(a) * r, 0.005f, std::cos(a) * r), {0.18f, 0.004f, 0.18f}, i == 1 ? DC_TILE : DC_CONCRETE, -a, false);
        }
    }
    for (int s = 0; s < kSegments; ++s) {
        const vec3 d = dirOf(s), r = rightOf(d);
        const vec3 mid = d * R;
        const vec3 a = mid - r * (side * 0.5f), e = mid + r * (side * 0.5f);
        const bool door = s < D_COUNT;
        std::vector<Geo::Gap> gaps;
        if (door) gaps.push_back({0.5f - kDoorW * 0.5f / side, 0.5f + kDoorW * 0.5f / side, 3.4f});
        g.wall(a, e, kWallH, 0.4f, DC_CONCRETE, gaps, DC_METAL_DK);
        // corner pillars
        g.pillar(a, kWallH, 0.28f, DC_CONCRETE_DK, DC_METAL);
        // ceiling lamp over every segment
        g.fluorescent(vec3(d.x * (R - 2.2f), kWallH - 0.35f, d.z * (R - 2.2f)), 2.2f, yawOf(r), 7.5f, 0.55f, 0, 0);
        const float yaw = yawOf(d);
        if (door) {
            const int col = doorColor(s);
            // alcove: side walls, back wall, roof, floor stripes
            for (int sd = -1; sd <= 1; sd += 2) g.solid(mid + d * (kAlcove * 0.5f) + r * (sd * (kDoorW * 0.5f + 0.2f)), {0.2f, 1.9f, kAlcove * 0.5f + 0.2f}, DC_CONCRETE_DK, yaw);
            g.solid(mid + d * (kAlcove + 0.2f) + vec3(0, 1.9f, 0), {kDoorW * 0.5f + 0.4f, 1.9f, 0.2f}, DC_CONCRETE_DK, yaw);
            g.solid(mid + d * (kAlcove * 0.5f) + vec3(0, 3.55f, 0), {kDoorW * 0.5f + 0.4f, 0.2f, kAlcove * 0.5f + 0.2f}, DC_METAL_DK, yaw);
            // portal frame
            g.deco(mid + vec3(0, 3.5f, 0) - d * 0.0f, {kDoorW * 0.5f + 0.15f, 0.12f, 0.28f}, col, yaw, true);
            for (int sd = -1; sd <= 1; sd += 2) g.deco(mid + r * (sd * (kDoorW * 0.5f + 0.05f)) + vec3(0, 1.75f, 0), {0.1f, 1.75f, 0.26f}, col, yaw, true);
            g.hazardStripe(mid - d * 1.2f - r * (kDoorW * 0.5f), mid - d * 1.2f + r * (kDoorW * 0.5f), 0.3f);
            // the sign above and the tagline
            const vec3 n = -d, rr = glm::normalize(glm::cross(vec3(0, 1, 0), n));
            g.sign(mid + n * 0.25f + vec3(0, 4.25f, 0), rr, doorName(s), 0.045f, DC_BLACK, col, true);
            g.b.textCentered(doorTagline(s), mid + n * 0.24f + vec3(0, 3.85f, 0), rr, vec3(0, 1, 0), 0.016f, DC_WHITE, true);
            g.lamp(mid + d * 1.6f + vec3(0, 2.8f, 0), 5.0f, vec3(0.5f, 0.5f, 0.5f) + 0.5f * vec3(col == DC_RED, col == DC_GREEN || col == DC_CYAN, col == DC_CYAN), 1.0f);
            // the floor of the alcove glows faintly
            g.deco(mid + d * (kAlcove * 0.55f) + vec3(0, 0.012f, 0), {1.0f, 0.006f, 1.0f}, col, yaw, true);
        }
    }
    // wardrobe corner (segment 7): frame around a tall mirror, the pedestals
    {
        const vec3 d = dirOf(7), n = -d, rr = rightOf(n);
        const vec3 m = d * (R - 0.35f);
        g.deco(m + vec3(0, 2.0f, 0), {1.9f, 1.7f, 0.04f}, DC_METAL, yawOf(d));
        g.deco(m + n * 0.03f + vec3(0, 2.0f, 0), {1.65f, 1.45f, 0.02f}, DC_GLASS_TEAL, yawOf(d), false);
        g.sign(m + n * 0.1f + vec3(0, 4.2f, 0), rr, "WARDROBE", 0.04f, DC_BLACK, DC_PINK, true);
        g.lamp(m + n * 2.0f + vec3(0, 3.4f, 0), 6.0f, {1.0f, 0.85f, 0.9f}, 1.0f);
    }
    // tech terminal + quest board (segment 8), loadout + settings (segment 9)
    for (int s = 8; s <= 9; ++s) {
        const vec3 d = dirOf(s), n = -d, rr = rightOf(n);
        g.sign(d * (R - 0.3f) + vec3(0, 4.3f, 0), rr, s == 8 ? "RESEARCH & QUESTS" : "LOADOUT & SETTINGS", 0.035f, DC_BLACK, s == 8 ? DC_CYAN : DC_YELLOW, true);
        for (int k = -1; k <= 1; k += 2) {
            const vec3 pos = d * (R - 1.3f) + rr * (k * 1.7f);
            g.deco(pos + vec3(0, 0.6f, 0), {0.35f, 0.6f, 0.3f}, DC_METAL_DK, yawOf(n));
            g.deco(pos + vec3(0, 1.22f, 0), {0.42f, 0.03f, 0.36f}, s == 8 ? DC_CYAN : DC_YELLOW, yawOf(n), true);
        }
        g.lamp(d * (R - 2.0f) + vec3(0, 3.2f, 0), 7.0f, s == 8 ? vec3(0.6f, 0.9f, 1.0f) : vec3(1.0f, 0.9f, 0.6f), 1.0f);
    }
    // central pedestal with the title
    g.solid({0, 0.25f, 0}, {1.2f, 0.25f, 1.2f}, DC_CONCRETE, 0);
    g.deco({0, 0.52f, 0}, {1.0f, 0.03f, 1.0f}, DC_BLOOD, 0, false);
    for (int q = 0; q < 4; ++q) {
        const float a = q * kPi / 2 + kPi / 4;
        g.pillar({std::sin(a) * 4.8f, 0, std::cos(a) * 4.8f}, kWallH, 0.35f, DC_CONCRETE, DC_METAL);
    }
    g.lamp({0, 4.4f, 0}, 16.0f, {1.0f, 0.95f, 0.9f}, 1.0f);
    out.lights = g.lights;
    out.take(g);
}

void HubMap::refreshPanels(Ui& ui, const Progress& p, int techPage) const {
    // --- research terminal (segment 8, left) ---
    {
        const vec3 d = dirOf(8), n = -d, rr = rightOf(n);
        UiPanel& t = ui.panel(P_TECH);
        t.center = d * (R_PANEL()) + rr * -1.7f + vec3(0, 1.75f, 0) + n * 0.0f;
        t.right = rr; t.up = vec3(0, 1, 0);
        t.hw = 1.15f; t.hh = 0.78f;
        t.title = "TECH TREE";
        t.accent = DC_CYAN;
        t.clearContent();
        char buf[96];
        std::snprintf(buf, sizeof buf, "RESEARCH %d   SCRAPS %d   LEVEL %d", p.research, p.scraps, p.level);
        t.text(buf, 0, 0.55f, 0.011f, DC_CYAN);
        const auto& tab = unlockTable();
        for (int k = 0; k < kTechPerPage; ++k) {
            const int i = techPage * kTechPerPage + k;
            if (i >= (int)tab.size()) break;
            const Unlock& u = tab[i];
            const float y = 0.34f - k * 0.17f;
            char lab[96];
            if (p.owns(i)) std::snprintf(lab, sizeof lab, "%s  - OWNED", u.name);
            else std::snprintf(lab, sizeof lab, "%s  %d %s  LV%d", u.name, u.cost, u.research ? "RP" : "SC", u.level);
            t.add(B_BUY0 + i, lab, 0, y, 1.05f, 0.07f, p.owns(i) ? DC_GREEN : (p.canBuy(i) ? DC_WHITE : DC_STONE), !p.owns(i) && p.canBuy(i));
        }
        t.add(B_TECH_PREV, "<", -0.9f, -0.7f, 0.18f, 0.07f, DC_WHITE, techPage > 0);
        t.add(B_TECH_NEXT, ">", 0.9f, -0.7f, 0.18f, 0.07f, DC_WHITE, techPage + 1 < techPages());
        std::snprintf(buf, sizeof buf, "PAGE %d/%d", techPage + 1, techPages());
        t.text(buf, 0, -0.7f, 0.009f, DC_STONE);
    }
    // --- daily quests (segment 8, right) ---
    {
        const vec3 d = dirOf(8), n = -d, rr = rightOf(n);
        UiPanel& t = ui.panel(P_QUESTS);
        t.center = d * (R_PANEL()) + rr * 1.7f + vec3(0, 1.75f, 0);
        t.right = rr; t.up = vec3(0, 1, 0);
        t.hw = 1.15f; t.hh = 0.78f;
        t.title = "DAILY QUESTS";
        t.accent = DC_YELLOW;
        t.clearContent();
        for (int k = 0; k < 3; ++k) {
            const Quest& q = p.quests[k];
            char buf[128];
            std::snprintf(buf, sizeof buf, "%s", questTitle(q.type));
            t.text(buf, -1.05f, 0.45f - k * 0.34f, 0.010f, q.done() ? DC_GREEN : DC_WHITE, false);
            std::snprintf(buf, sizeof buf, "%d/%d   +%d SCRAPS  +%d XP%s", std::min(q.progress, q.target), q.target, q.rewardScraps, q.rewardXp, q.claimed ? "  CLAIMED" : "");
            t.text(buf, -1.05f, 0.34f - k * 0.34f, 0.008f, q.claimed ? DC_STONE : DC_YELLOW, false);
        }
        bool any = false;
        for (const Quest& q : p.quests) any |= q.done() && !q.claimed;
        t.add(B_CLAIM, any ? "CLAIM REWARDS" : "NOTHING TO CLAIM", 0, -0.62f, 0.7f, 0.08f, any ? DC_GREEN : DC_STONE, any);
    }
    // --- wardrobe (segment 7) ---
    {
        const vec3 d = dirOf(7), n = -d, rr = rightOf(n);
        UiPanel& t = ui.panel(P_WARDROBE);
        t.center = d * (R_PANEL()) + rr * 3.1f + vec3(0, 1.7f, 0);
        t.right = rr; t.up = vec3(0, 1, 0);
        t.hw = 0.95f; t.hh = 0.85f;
        t.title = "APE STYLE";
        t.accent = DC_PINK;
        t.clearContent();
        t.text("FUR", 0, 0.58f, 0.010f, DC_PINK);
        for (int i = 0; i < kFurCount; ++i) {
            const bool own = p.furOwned(i);
            t.add(B_FUR0 + i, own ? furName(i) : "LOCKED", -0.66f + (i % 4) * 0.44f, 0.42f - (i / 4) * 0.17f, 0.2f, 0.07f, own ? furColor(i) : DC_STONE, own);
            if (UiButton* b = t.button(B_FUR0 + i)) b->selected = p.fur == i;
        }
        t.text("WRAP", 0, 0.05f, 0.010f, DC_PINK);
        for (int i = 0; i < kWrapCount; ++i) {
            const bool own = p.wrapOwned(i);
            t.add(B_WRAP0 + i, own ? wrapName(i) : "LOCKED", -0.68f + (i % 3) * 0.68f, -0.1f - (i / 3) * 0.17f, 0.3f, 0.07f, own ? (wrapColor(i) < 0 ? DC_WHITE : wrapColor(i)) : DC_STONE, own);
            if (UiButton* b = t.button(B_WRAP0 + i)) b->selected = p.wrap == i;
        }
    }
    // --- loadout (segment 9, left) ---
    {
        const vec3 d = dirOf(9), n = -d, rr = rightOf(n);
        UiPanel& t = ui.panel(P_LOADOUT);
        t.center = d * (R_PANEL()) + rr * -1.7f + vec3(0, 1.75f, 0);
        t.right = rr; t.up = vec3(0, 1, 0);
        t.hw = 0.95f; t.hh = 0.7f;
        t.title = "LOADOUT";
        t.accent = DC_YELLOW;
        t.clearContent();
        char buf[96];
        std::snprintf(buf, sizeof buf, "BACKPACK SLOTS %d", p.packSlots());
        t.text(buf, 0, 0.45f, 0.010f, DC_WHITE);
        t.text("GADGET IN YOUR LEFT HAND", 0, 0.30f, 0.008f, DC_STONE);
        for (int g = 0; g < GD_COUNT; ++g) {
            const bool has = p.hasGadget(g);
            t.add(B_GADGET0 + g, g == GD_NONE ? "NONE" : (has ? gadgetName(g) : "LOCKED"), 0, 0.14f - g * 0.17f, 0.6f, 0.07f, has ? DC_WHITE : DC_STONE, has);
            if (UiButton* b = t.button(B_GADGET0 + g)) b->selected = p.gadget == g;
        }
    }
    // --- settings + stats (segment 9, right) ---
    {
        const vec3 d = dirOf(9), n = -d, rr = rightOf(n);
        UiPanel& t = ui.panel(P_SETTINGS);
        t.center = d * (R_PANEL()) + rr * 1.7f + vec3(0, 1.75f, 0);
        t.right = rr; t.up = vec3(0, 1, 0);
        t.hw = 0.95f; t.hh = 0.7f;
        t.title = "SETTINGS";
        t.accent = DC_STONE;
        t.clearContent();
        char buf[96];
        std::snprintf(buf, sizeof buf, "MUSIC %d%%", (int)std::lround(p.settings.music * 100));
        t.text(buf, 0, 0.45f, 0.010f);
        t.add(B_MUSIC_DN, "-", -0.5f, 0.28f, 0.2f, 0.07f); t.add(B_MUSIC_UP, "+", 0.5f, 0.28f, 0.2f, 0.07f);
        std::snprintf(buf, sizeof buf, "EFFECTS %d%%", (int)std::lround(p.settings.sfx * 100));
        t.text(buf, 0, 0.06f, 0.010f);
        t.add(B_SFX_DN, "-", -0.5f, -0.11f, 0.2f, 0.07f); t.add(B_SFX_UP, "+", 0.5f, -0.11f, 0.2f, 0.07f);
        t.add(B_COMFORT, p.settings.comfort ? "COMFORT: ON" : "COMFORT: OFF", 0, -0.35f, 0.6f, 0.07f, p.settings.comfort ? DC_GREEN : DC_RED);
        std::snprintf(buf, sizeof buf, "RUNS %d  KILLS %d  DEATHS %d", p.stats[Progress::S_RUNS], p.stats[Progress::S_KILLS], p.stats[Progress::S_DEATHS]);
        t.text(buf, 0, -0.55f, 0.007f, DC_STONE);
    }
    // --- level readout above the centre ---
    {
        UiPanel& t = ui.panel(P_STATS);
        t.center = vec3(0, 2.35f, -1.9f);
        t.right = vec3(1, 0, 0); t.up = vec3(0, 1, 0);
        t.hw = 1.0f; t.hh = 0.35f;
        t.title = "";
        t.accent = DC_ORANGE;
        t.clearContent();
        char buf[96];
        std::snprintf(buf, sizeof buf, "LEVEL %d", p.level);
        t.text(buf, 0, 0.12f, 0.02f, DC_ORANGE);
        std::snprintf(buf, sizeof buf, "XP %d / %d    SCRAPS %d    RESEARCH %d", p.xp, Progress::xpForLevel(p.level), p.scraps, p.research);
        t.text(buf, 0, -0.14f, 0.008f, DC_WHITE);
        t.maxDistance = 9.0f;
    }
}

float HubMap::R_PANEL() { return kRadius - 0.7f; }

void HubMap::draw(DecorBuilder& b, const vec3& eye, float time, uint32_t beaten, int dwellDoor, float dwell) const {
    for (int s = 0; s < D_COUNT; ++s) {
        const vec3 d = dirOf(s), r = rightOf(d);
        if (glm::dot(eye, d) < -2.0f && glm::length(eye - d * kRadius) > 22.0f) continue;
        const vec3 mid = d * (kRadius + 0.05f);
        const int col = doorColor(s);
        const float gl = 0.7f + 0.3f * std::sin(time * 2.0f + s);
        // a shimmering portal: horizontal bands that slide
        const vec3 bk = d * (kRadius + kAlcove);
        for (int k = 0; k < 9; ++k) {
            const float y = 0.2f + std::fmod(time * 0.5f + k * 0.37f, 3.2f);
            const float w = (kDoorW * 0.5f) * (0.55f + 0.45f * std::sin(y * 3 + time));
            b.box(bk + vec3(0, y, 0), {w, 0.025f * gl, 0.02f}, yawOf(d), col, true);
        }
        b.box(bk + vec3(0, 1.75f, 0), {kDoorW * 0.45f, 1.7f, 0.01f}, yawOf(d), col, true);
        if (beaten & (1u << s)) b.textCentered("CLEARED", mid + vec3(0, 3.6f, 0) + (-d) * 0.28f, -r, vec3(0, 1, 0), 0.02f, DC_GREEN, true);
        if (s == dwellDoor && dwell > 0) b.box(bk + vec3(0, 0.05f, 0) - d * 1.8f, {0.8f * dwell, 0.02f, 0.05f}, yawOf(d), DC_WHITE, true);
    }
    // a looming title over the centre
    {   // the title turns to face whoever looks at it
        const vec3 c(0, 3.6f, 0);
        const vec3 fw = flatDir(c, eye), rt = glm::normalize(glm::cross(vec3(0, 1, 0), fw));
        b.textCentered("HOLLOW APE", c, -rt, vec3(0, 1, 0), 0.06f, DC_BLOOD_BRIGHT, true);
    }
    ApeFigure f;
    (void)f; (void)eye;
}

MirrorSetup HubMap::mirror(const vec3& eye) const {
    MirrorSetup m;
    const vec3 d = dirOf(7), n = -d;
    m.center = d * (kRadius - 0.38f) + vec3(0, 2.0f, 0);
    m.normal = n;
    m.right = rightOf(n);
    m.up = vec3(0, 1, 0);
    m.halfW = 1.65f;
    m.halfH = 1.45f;
    m.enabled = glm::length(flat(eye) - flat(m.center)) < 9.0f;
    return m;
}
