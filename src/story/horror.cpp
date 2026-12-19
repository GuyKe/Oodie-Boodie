#include "horror.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <queue>

#include <glm/gtc/matrix_transform.hpp>

#include "audio/audio.h"
#include "horror_internal.h"

using namespace hz;
using glm::vec3;

namespace {
float xz(const vec3& a, const vec3& b) { return std::hypot(a.x - b.x, a.z - b.z); }
vec3 flat(vec3 v) { v.y = 0; return v; }
glm::mat4 yawM(const vec3& p, float yaw) { return at(p) * glm::rotate(glm::mat4(1.0f), yaw, vec3(0, 1, 0)); }

// ---- creatures (drawn each frame; they are built from the same boxes as everything else) ----
// a long, thin, wrong-looking person; `grin` draws the glowing smile
void person(DecorBuilder& b, const vec3& p, float yaw, float time, int body, int skin, float height, bool grin, bool faceless) {
    const glm::mat4 m = yawM(p, yaw);
    const float k = height / 2.0f;   // 2 m is the reference
    const float sway = std::sin(time * 1.7f) * 0.04f;
    b.boxM(m * at({-0.13f * k, 0.45f * k, 0}), {0.07f * k, 0.45f * k, 0.07f * k}, body);
    b.boxM(m * at({0.13f * k, 0.45f * k, 0}), {0.07f * k, 0.45f * k, 0.07f * k}, body);
    b.boxM(m * at({0, 1.25f * k, 0}), {0.2f * k, 0.4f * k, 0.1f * k}, body);
    b.boxM(m * at({-0.3f * k, 1.0f * k + sway, 0}), {0.04f * k, 0.55f * k, 0.04f * k}, skin);
    b.boxM(m * at({0.3f * k, 1.0f * k - sway, 0}), {0.04f * k, 0.55f * k, 0.04f * k}, skin);
    b.boxM(m * at({0, 1.85f * k, 0}), {0.14f * k, 0.17f * k, 0.13f * k}, skin);
    if (faceless) return;
    b.boxM(m * at({-0.06f * k, 1.9f * k, 0.135f * k}), {0.025f * k, 0.03f * k, 0.01f}, DC_BLACK, true);
    b.boxM(m * at({0.06f * k, 1.9f * k, 0.135f * k}), {0.025f * k, 0.03f * k, 0.01f}, DC_BLACK, true);
    if (grin)
        for (int i = -3; i <= 3; ++i)
            b.boxM(m * at({0.022f * k * i, (1.78f + 0.004f * i * i) * k, 0.135f * k}), {0.011f * k, 0.01f * k, 0.01f}, DC_WHITE, true);
}
// the Smiler: black body, two white eyes, a wide white grin
void smiler(DecorBuilder& b, const vec3& p, float yaw, float time) {
    const glm::mat4 m = yawM(p, yaw);
    const float sway = std::sin(time * 2.3f) * 0.05f;
    b.boxM(m * at({-0.12f, 0.55f, 0}), {0.07f, 0.55f, 0.07f}, DC_BLACK);
    b.boxM(m * at({0.12f, 0.55f, 0}), {0.07f, 0.55f, 0.07f}, DC_BLACK);
    b.boxM(m * at({0, 1.4f, 0}), {0.22f, 0.4f, 0.11f}, DC_BLACK);
    b.boxM(m * at({-0.34f, 1.05f + sway, 0.04f}), {0.04f, 0.6f, 0.04f}, DC_BLACK);
    b.boxM(m * at({0.34f, 1.05f - sway, 0.04f}), {0.04f, 0.6f, 0.04f}, DC_BLACK);
    b.boxM(m * at({0, 2.0f, 0}), {0.2f, 0.2f, 0.12f}, DC_BLACK);
    b.boxM(m * at({-0.08f, 2.08f, 0.125f}), {0.035f, 0.05f, 0.01f}, DC_WHITE, true);
    b.boxM(m * at({0.08f, 2.08f, 0.125f}), {0.035f, 0.05f, 0.01f}, DC_WHITE, true);
    for (int i = -5; i <= 5; ++i) b.boxM(m * at({0.026f * i, 1.93f - 0.0025f * (5 - std::abs(i)) * 0 + 0.0028f * i * i, 0.125f}), {0.012f, 0.012f, 0.01f}, DC_WHITE, true);
}
// a security-office robot: round-eared, with a hollow stare. kind 0: bunny, 1: duck
void robot(DecorBuilder& b, const vec3& p, float yaw, int kind, bool lit, float time) {
    const glm::mat4 m = yawM(p, yaw);
    const int body = kind ? DC_AMBER : DC_LAVENDER, dark = kind ? DC_ORANGE : DC_DEEP_PURPLE;
    if (lit) {
        b.boxM(m * at({-0.17f, 0.4f, 0}), {0.1f, 0.4f, 0.1f}, dark);
        b.boxM(m * at({0.17f, 0.4f, 0}), {0.1f, 0.4f, 0.1f}, dark);
        b.boxM(m * at({0, 1.1f, 0}), {0.3f, 0.35f, 0.18f}, body);
        b.boxM(m * at({-0.42f, 1.0f, 0}), {0.07f, 0.4f, 0.07f}, body);
        b.boxM(m * at({0.42f, 1.0f, 0}), {0.07f, 0.4f, 0.07f}, body);
        b.boxM(m * at({0, 1.62f + 0.02f * std::sin(time * 3.0f), 0}), {0.22f, 0.2f, 0.2f}, body);
        if (kind == 0) {
            b.boxM(m * at({-0.11f, 2.0f, 0}), {0.05f, 0.25f, 0.04f}, body);
            b.boxM(m * at({0.11f, 2.0f, 0}), {0.05f, 0.25f, 0.04f}, body);
        } else {
            b.boxM(m * at({0, 1.6f, 0.26f}), {0.1f, 0.04f, 0.1f}, DC_ORANGE);
        }
        b.boxM(m * at({0, 1.18f, 0.19f}), {0.18f, 0.05f, 0.01f}, DC_RED, true);   // a bow tie
    }
    b.boxM(m * at({-0.09f, 1.68f, 0.205f}), {0.05f, 0.06f, 0.012f}, DC_WHITE, true);
    b.boxM(m * at({0.09f, 1.68f, 0.205f}), {0.05f, 0.06f, 0.012f}, DC_WHITE, true);
    b.boxM(m * at({-0.09f, 1.68f, 0.218f}), {0.012f, 0.012f, 0.01f}, DC_BLACK, true);
    b.boxM(m * at({0.09f, 1.68f, 0.218f}), {0.012f, 0.012f, 0.01f}, DC_BLACK, true);
}
// the Keeper: bent, heavy, with a lantern
void keeper(DecorBuilder& b, const vec3& p, float yaw, float time) {
    const glm::mat4 m = yawM(p, yaw);
    const float bob = std::sin(time * 4.0f) * 0.03f;
    b.boxM(m * at({-0.17f, 0.5f, 0}), {0.1f, 0.5f, 0.1f}, DC_BROWN);
    b.boxM(m * at({0.17f, 0.5f, 0}), {0.1f, 0.5f, 0.1f}, DC_BROWN);
    b.boxM(m * at({0, 1.3f + bob, 0.05f}), {0.3f, 0.4f, 0.17f}, DC_IRON);
    b.boxM(m * at({-0.42f, 0.95f, 0.1f}), {0.08f, 0.5f, 0.08f}, DC_BONE);
    b.boxM(m * at({0.42f, 0.95f, 0.1f}), {0.08f, 0.5f, 0.08f}, DC_BONE);
    b.boxM(m * at({0, 1.85f + bob, 0.1f}), {0.2f, 0.22f, 0.2f}, DC_BONE);
    b.boxM(m * at({-0.08f, 1.9f + bob, 0.305f}), {0.05f, 0.03f, 0.01f}, DC_RED, true);
    b.boxM(m * at({0.08f, 1.9f + bob, 0.305f}), {0.05f, 0.03f, 0.01f}, DC_RED, true);
    b.boxM(m * at({0, 1.75f + bob, 0.305f}), {0.1f, 0.02f, 0.01f}, DC_BLACK);
    b.boxM(m * at({0.55f, 0.6f, 0.2f}), {0.06f, 0.08f, 0.06f}, DC_AMBER, true);   // the lantern
}
// the thing in the corridor: a low, wide mass of arms and teeth that fills the passage
void maw(DecorBuilder& b, const vec3& p, float time) {
    const glm::mat4 m = at(p);
    b.boxM(m * at({0, 1.4f, 0}), {1.3f, 1.4f, 1.1f}, DC_BLACK);
    for (int i = 0; i < 6; ++i) {
        const float a = (float)i * 1.05f + time * 9.0f;
        b.boxM(m * at({std::sin(a) * 1.5f, 0.5f + 0.5f * std::fabs(std::cos(a * 0.7f)), -1.2f - 0.5f * std::fabs(std::sin(a))}) , {0.1f, 0.1f, 0.7f}, DC_BLACK);
    }
    b.boxM(m * at({-0.5f, 2.0f, -1.12f}), {0.18f, 0.18f, 0.02f}, DC_RED, true);
    b.boxM(m * at({0.5f, 2.0f, -1.12f}), {0.18f, 0.18f, 0.02f}, DC_RED, true);
    for (int i = -6; i <= 6; ++i) b.boxM(m * at({0.17f * i, 1.2f + 0.08f * ((i + 6) % 2), -1.12f}), {0.06f, 0.12f, 0.02f}, DC_BONE, true);
}
// the jumpscare: a huge face right in front of the eyes
void scare(DecorBuilder& b, const vec3& eye, const vec3& fwdH, float t, int mode) {
    const vec3 f = glm::normalize(vec3(fwdH.x, 0, fwdH.z));
    const float grow = std::min(1.0f, t * 6.0f);
    const float sh = std::sin(t * 90.0f) * 0.03f;
    const vec3 c = eye + f * (1.05f - 0.55f * grow) + vec3(sh, -0.05f + sh, 0);
    const float yaw = std::atan2(-f.x, -f.z);
    const glm::mat4 m = yawM(c, yaw);
    const int skin = mode == Horror::H_NIGHT ? DC_LAVENDER : mode == Horror::H_WOODS ? DC_BONE : mode == Horror::H_BACKROOMS ? DC_BLACK : DC_IRON;
    b.boxM(m * at({0, 0, 0}), {0.55f * (0.6f + 0.4f * grow), 0.6f * (0.6f + 0.4f * grow), 0.1f}, skin);
    b.boxM(m * at({-0.2f, 0.18f, 0.11f}), {0.1f, 0.09f, 0.01f}, DC_RED, true);
    b.boxM(m * at({0.2f, 0.18f, 0.11f}), {0.1f, 0.09f, 0.01f}, DC_RED, true);
    b.boxM(m * at({0, -0.22f, 0.11f}), {0.34f, 0.15f, 0.01f}, DC_BLACK, true);
    for (int i = -5; i <= 5; ++i) b.boxM(m * at({0.06f * i, -0.15f + 0.04f * (i % 2), 0.12f}), {0.02f, 0.05f, 0.01f}, DC_WHITE, true);
    for (int i = -5; i <= 5; ++i) b.boxM(m * at({0.06f * i, -0.3f - 0.04f * (i % 2), 0.12f}), {0.02f, 0.05f, 0.01f}, DC_WHITE, true);
}
}  // namespace

// ---------------------------------------------------------------------------------------------------------------------
const char* Horror::name(int m) {
    static const char* n[H_COUNT] = {"THE BACKROOMS", "THE WOODS", "NIGHT SHIFT", "THE BASEMENT", "DONT LOOK BACK"};
    return n[std::clamp(m, 0, (int)H_COUNT - 1)];
}
const char* Horror::tagline(int m) {
    static const char* n[H_COUNT] = {"FIND THE EXIT", "6 PAGES", "SURVIVE TILL 6 AM", "3 FUSES", "JUST RUN"};
    return n[std::clamp(m, 0, (int)H_COUNT - 1)];
}
const char* Horror::hint(int m) {
    static const char* n[H_COUNT] = {"FIND THE GREEN EXIT. SOMETHING SMILES.", "FIND 6 PAGES. DONT LOOK AWAY... OR DO.", "SHUT DOORS, FLASH LIGHTS. WATCH THE POWER.", "FUSES, THEN EXIT. WALK SLOWLY.", "RUN TO THE EXIT. DONT LOOK BACK."};
    return n[std::clamp(m, 0, (int)H_COUNT - 1)];
}

// ---- waypoint graphs ----
int Horror::Graph::nearest(const vec3& p) const {
    int best = 0;
    float bd = 1e9f;
    for (size_t i = 0; i < n.size(); ++i) {
        const float d = xz(n[i], p) + 0.0f;
        if (d < bd) { bd = d; best = (int)i; }
    }
    return best;
}
std::vector<int> Horror::Graph::path(int from, int to) const {
    if (from == to) return {from};
    std::vector<int> prev(n.size(), -1);
    std::queue<int> q;
    q.push(from);
    prev[from] = from;
    while (!q.empty()) {
        const int c = q.front();
        q.pop();
        if (c == to) break;
        for (int nb : adj[c])
            if (prev[nb] < 0) { prev[nb] = c; q.push(nb); }
    }
    if (prev[to] < 0) return {};
    std::vector<int> out;
    for (int c = to; c != from; c = prev[c]) out.push_back(c);
    out.push_back(from);
    std::reverse(out.begin(), out.end());
    return out;
}

vec3 Horror::mazeCell(int i, int j) const { return origin(H_BACKROOMS) + vec3((i - kMazeN / 2) * kCell, 0, (j - kMazeN / 2) * kCell); }
vec3 Horror::pagePos(int i) const { const glm::vec2 p = woodsPage(i); return origin(H_WOODS) + vec3(p.x, kPageY, p.y); }
vec3 Horror::fusePos(int i) const {
    static const float x[3] = {roomCenterX(0), roomCenterX(1), roomCenterX(2)};
    static const float z[3] = {-8.4f, 8.4f, -8.4f};
    return origin(H_BASEMENT) + vec3(x[i], 1.1f, z[i]);
}
vec3 Horror::fuseBoxPos() const { return origin(H_BASEMENT) + vec3(17.0f, 1.35f, -kCorrHalf + 0.1f); }
vec3 Horror::buttonPos(int side, int kind) const { return origin(H_NIGHT) + vec3((side ? 1.0f : -1.0f) * 3.82f, kind == 0 ? 1.45f : 1.0f, 1.6f); }
vec3 Horror::exitPos(int mode) const {
    switch (mode) {
    case H_BACKROOMS: return origin(mode) + vec3(12.0f, 0, kMazeN * kCell * 0.5f - 1.1f);
    case H_BASEMENT: return origin(mode) + vec3(kBaseHalfX - 0.8f, 0, 0);
    case H_CHASE: return origin(mode) + vec3(0, 0, kChaseExitZ);
    default: return origin(mode);
    }
}
vec3 Horror::spawn(int mode) const {
    switch (mode) {
    case H_BACKROOMS: return mazeCell(0, 0);
    case H_WOODS: return origin(mode) + vec3(0, 0, 24.0f);
    case H_NIGHT: return origin(mode) + vec3(0, 0, 1.0f);
    case H_BASEMENT: return origin(mode) + vec3(-17.5f, 0, 0);
    default: return origin(mode);
    }
}
int Horror::hour() const { if (t_ >= 240.0f) return 6; const int h = (int)(t_ / 40.0f); return h == 0 ? 12 : h; }

std::vector<vec3> Horror::mazePath(const vec3& from, const vec3& to) const {
    std::vector<vec3> out;
    for (int i : maze_.path(maze_.nearest(from), maze_.nearest(to))) out.push_back(maze_.n[i]);
    out.push_back(to);
    return out;
}
std::vector<vec3> Horror::basementPath(const vec3& from, const vec3& to) const {
    std::vector<vec3> out;
    for (int i : base_.path(base_.nearest(from), base_.nearest(to))) out.push_back(base_.n[i]);
    out.push_back(to);
    return out;
}

void Horror::init() {
    // ---- the maze: depth-first carving, then a dozen extra openings so it has loops ----
    Rng r{1337};
    bool seen[kMazeN][kMazeN] = {};
    for (auto& a : openE_) for (bool& v : a) v = false;
    for (auto& a : openS_) for (bool& v : a) v = false;
    std::vector<glm::ivec2> stack{{0, 0}};
    seen[0][0] = true;
    while (!stack.empty()) {
        const glm::ivec2 c = stack.back();
        glm::ivec2 nb[4];
        int n = 0;
        const glm::ivec2 d[4] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
        for (const glm::ivec2& dd : d) {
            const glm::ivec2 q = c + dd;
            if (q.x >= 0 && q.y >= 0 && q.x < kMazeN && q.y < kMazeN && !seen[q.x][q.y]) nb[n++] = q;
        }
        if (!n) { stack.pop_back(); continue; }
        const glm::ivec2 q = nb[std::min(n - 1, (int)(r.next() * n))];
        if (q.x > c.x) openE_[c.x][c.y] = true;
        else if (q.x < c.x) openE_[q.x][q.y] = true;
        else if (q.y > c.y) openS_[c.x][c.y] = true;
        else openS_[q.x][q.y] = true;
        seen[q.x][q.y] = true;
        stack.push_back(q);
    }
    for (int k = 0; k < 14; ++k) {
        const int i = std::min(kMazeN - 2, (int)(r.next() * (kMazeN - 1))), j = std::min(kMazeN - 2, (int)(r.next() * (kMazeN - 1)));
        if (k % 2) openE_[i][j] = true;
        else openS_[i][j] = true;
    }
    maze_ = Graph{};
    for (int i = 0; i < kMazeN; ++i)
        for (int j = 0; j < kMazeN; ++j) maze_.add(mazeCell(i, j));
    for (int i = 0; i < kMazeN; ++i)
        for (int j = 0; j < kMazeN; ++j) {
            if (i < kMazeN - 1 && openE_[i][j]) maze_.link(i * kMazeN + j, (i + 1) * kMazeN + j);
            if (j < kMazeN - 1 && openS_[i][j]) maze_.link(i * kMazeN + j, i * kMazeN + j + 1);
        }
    // ---- the basement: the corridor every 3 m, and each room hangs off it through its doorway ----
    base_ = Graph{};
    const vec3 O = origin(H_BASEMENT);
    std::vector<int> corr;
    for (int k = 0; k < 13; ++k) corr.push_back(base_.add(O + vec3(-18.0f + 3.0f * k, 0, 0)));
    for (int k = 0; k + 1 < (int)corr.size(); ++k) base_.link(corr[k], corr[k + 1]);
    for (int side = 0; side < 2; ++side)
        for (int k = 0; k < 3; ++k) {
            const float sz = side ? 1.0f : -1.0f, dc = roomCenterX(k);
            int nearestCorr = 0;
            float bd = 1e9f;
            for (int c = 0; c < (int)corr.size(); ++c) {
                const float d = std::fabs(base_.n[corr[c]].x - O.x - dc);
                if (d < bd) { bd = d; nearestCorr = corr[c]; }
            }
            const int door = base_.add(O + vec3(dc, 0, sz * 1.9f));
            const int mid = base_.add(O + vec3(dc, 0, sz * 5.0f));
            const int left = base_.add(O + vec3(dc - 3.0f, 0, sz * 6.5f)), right = base_.add(O + vec3(dc + 3.0f, 0, sz * 6.5f));
            base_.link(nearestCorr, door);
            base_.link(door, mid);
            base_.link(mid, left);
            base_.link(mid, right);
        }
    events_.clear();
    mode_ = -1;
    result_ = R_PLAYING;
}

void Horror::emit(StoryEvent::Type t, int id, float amount, float gain) {
    StoryEvent e;
    e.type = t;
    e.id = id;
    e.amount = amount;
    if (t == StoryEvent::Sfx && gain > 0) e.pos.x = gain;
    events_.push_back(e);
}

void Horror::begin(int mode) {
    mode_ = std::clamp(mode, 0, (int)H_COUNT - 1);
    result_ = R_PLAYING;
    t_ = lostT_ = 0;
    rng_ = 12345u + 77u * (uint32_t)mode_;
    monsterOn_ = false;
    monsterNext_ = -1;
    stepClock_ = 0;
    noise_ = speed_ = alarm_ = 0;
    prevHead_ = head_ = spawn(mode_);
    for (bool& b : pageTaken_) b = false;
    pages_ = 0;
    seen_ = false;
    power_ = 100.0f;
    for (int s = 0; s < 2; ++s) {
        doorClosed_[s] = false;
        lightOn_[s] = 0;
        stage_[s] = 0;
        aiClock_[s] = 1.5f * s;
        doorWait_[s] = 0;
        doorAnim_[s] = 0;
        for (int k = 0; k < 2; ++k) { pressCool_[s][k] = 0; near_[s][k] = false; }
    }
    blackout_ = 0;
    bell_ = false;
    for (bool& f : fuseTaken_) f = false;
    fuses_ = placed_ = 0;
    generator_ = exitOpen_ = false;
    keeper_ = B_PATROL;
    patrolTarget_ = 0;
    pause_ = chaseLost_ = 0;
    chaseSpeed_ = 0;
    switch (mode_) {
    case H_WOODS: monster_ = origin(mode_) + vec3(0, 0, -24.0f); break;
    case H_BASEMENT:
        monsterNode_ = base_.nearest(origin(mode_) + vec3(roomCenterX(2), 0, 5.0f));
        monster_ = base_.n[monsterNode_];
        monsterOn_ = true;
        patrolTarget_ = monsterNode_;
        break;
    case H_CHASE: monster_ = origin(mode_) + vec3(0, 0, kChaseStart); break;
    case H_BACKROOMS: monster_ = mazeCell(kMazeN - 1, 0); monsterNode_ = (kMazeN - 1) * kMazeN; break;
    default: break;
    }
    emit(StoryEvent::Music, -1);
}

void Horror::caught() {
    if (result_ != R_PLAYING) return;
    result_ = R_LOST;
    lostT_ = 0;
    sfx(SND_EVIL1, 0.6f, 1.0f);
    sfx(SND_EVIL2, 0.5f, 1.0f);
    emit(StoryEvent::Haptic, -1, 1.0f);
}
void Horror::win() {
    if (result_ != R_PLAYING) return;
    result_ = R_WON;
    lostT_ = 0;
    sfx(SND_CONFIRM, 1.0f, 1.0f);
    sfx(SND_BELL, 1.0f, 0.8f);
    emit(StoryEvent::Haptic, -1, 0.6f);
}

void Horror::moveAlong(const Graph& g, vec3& pos, int& node, int& next, const vec3& target, float speed, float dt) {
    float remaining = speed * dt;
    for (int guard = 0; guard < 8 && remaining > 1e-5f; ++guard) {
        vec3 goal;
        bool isNode = false;
        if (next < 0) {
            const int tn = g.nearest(target);
            if (tn == node) goal = flat(target);
            else {
                const std::vector<int> p = g.path(node, tn);
                if (p.size() < 2) goal = flat(target);
                else { next = p[1]; goal = g.n[next]; isNode = true; }
            }
        } else {
            goal = g.n[next];
            isNode = true;
        }
        vec3 d = flat(goal) - flat(pos);
        const float len = glm::length(d);
        if (len <= remaining) {
            pos.x = goal.x;
            pos.z = goal.z;
            remaining -= len;
            if (isNode) { node = next; next = -1; }
            else break;
        } else {
            d /= len;
            pos += d * remaining;
            monsterYaw_ = std::atan2(d.x, d.z);
            remaining = 0;
        }
        if (len > 1e-4f) monsterYaw_ = std::atan2(d.x, d.z);
    }
}

// ---------------------------------------------------------------------------------------------------------------------
void Horror::update(float dt, const vec3& head, const vec3& fwd, const HandIn hands[2]) {
    head_ = head;
    fwd_ = fwd;
    const float inst = dt > 1e-5f ? xz(head, prevHead_) / dt : 0.0f;
    prevHead_ = head;
    speed_ += (std::min(inst, 12.0f) - speed_) * (1.0f - std::exp(-dt * 6.0f));
    noise_ = speed_;
    if (mode_ < 0) return;
    if (result_ != R_PLAYING) { lostT_ += dt; return; }
    t_ += dt;
    switch (mode_) {
    case H_BACKROOMS: updateBackrooms(dt, head, fwd); break;
    case H_WOODS: updateWoods(dt, head, fwd, hands); break;
    case H_NIGHT: updateNight(dt, head, hands); break;
    case H_BASEMENT: updateBasement(dt, head, hands); break;
    case H_CHASE: updateChase(dt, head); break;
    default: break;
    }
}

void Horror::updateBackrooms(float dt, const vec3& head, const vec3&) {
    if (!monsterOn_ && t_ >= 8.0f) {   // it arrives at the cell farthest from you
        const int me = maze_.nearest(head);
        int best = 0, bl = -1;
        for (int i = 0; i < (int)maze_.n.size(); ++i) {
            const int l = (int)maze_.path(me, i).size();
            if (l > bl) { bl = l; best = i; }
        }
        monsterNode_ = best;
        monster_ = maze_.n[best];
        monsterNext_ = -1;
        monsterOn_ = true;
        sfx(SND_EVIL2, 0.4f, 0.7f);
    }
    if (monsterOn_) {
        const float speed = std::min(3.0f, 1.5f + 0.012f * (t_ - 8.0f));
        moveAlong(maze_, monster_, monsterNode_, monsterNext_, head, speed, dt);
        const float d = xz(monster_, head);
        stepClock_ += speed * dt;
        if (stepClock_ > 2.2f) {
            stepClock_ = 0;
            const float g = std::clamp(1.0f - d / 22.0f, 0.0f, 1.0f);
            if (g > 0.02f) sfx(SND_THUMP, 0.7f, 0.9f * g);
        }
        if (d < 0.85f) { caught(); return; }
    }
    if (xz(head, exitPos(H_BACKROOMS)) < 1.5f) win();
}

void Horror::updateWoods(float dt, const vec3& head, const vec3& fwd, const HandIn hands[2]) {
    if (!monsterOn_ && t_ >= 6.0f) { monsterOn_ = true; sfx(SND_EVIL2, 0.5f, 0.5f); }
    if (monsterOn_) {
        const vec3 to = vec3(monster_.x, head.y - 0.3f, monster_.z) - head;
        const float d = glm::length(to);
        const vec3 f = glm::normalize(fwd);
        const bool was = seen_;
        seen_ = d < 17.0f && glm::dot(to / std::max(d, 1e-4f), f) > 0.62f;
        if (seen_ && !was) { sfx(SND_BUZZ, 1.6f, 0.6f); emit(StoryEvent::Haptic, -1, 0.4f); }
        if (seen_ && d < 9.0f) seenFlash_ += dt;
        if (!seen_) {
            const float speed = 1.5f + 0.55f * pages_ + std::min(0.6f, 0.01f * t_);
            vec3 dir = flat(head) - flat(monster_);
            const float l = glm::length(dir);
            if (l > 1e-3f) {
                dir /= l;
                monster_ += dir * (speed * dt);
                monsterYaw_ = std::atan2(dir.x, dir.z);
            }
            stepClock_ += speed * dt;
            if (stepClock_ > 1.6f) {
                stepClock_ = 0;
                const float g = std::clamp(1.0f - xz(monster_, head) / 16.0f, 0.0f, 1.0f);
                if (g > 0.02f) sfx(SND_THUMP, 0.6f, g);
            }
        }
        if (xz(monster_, head) < 1.0f) { caught(); return; }
    }
    // pages: touch one with a hand (or walk right up to it)
    for (int i = 0; i < kPages; ++i) {
        if (pageTaken_[i]) continue;
        const vec3 p = pagePos(i);
        bool got = glm::distance(vec3(head.x, p.y, head.z), p) < 0.7f && head.y > 0.8f;
        for (int h = 0; h < 2; ++h) got |= hands[h].active && glm::distance(hands[h].pos, p) < 0.45f;
        if (!got) continue;
        pageTaken_[i] = true;
        ++pages_;
        sfx(SND_SAVE, 1.0f, 1.0f);
        emit(StoryEvent::Haptic, -1, 0.7f);
        if (pages_ >= kPages) { win(); return; }
        // every page the Tall Man gets closer: he appears behind you
        const vec3 f = glm::normalize(flat(fwd) + vec3(1e-4f, 0, 0));
        const vec3 behind = flat(head) - f * 13.0f;
        const float lim = kWoodsHalf - 2.0f;
        const vec3 O = origin(H_WOODS);
        monster_ = vec3(std::clamp(behind.x, O.x - lim, O.x + lim), 0, std::clamp(behind.z, O.z - lim, O.z + lim));
        sfx(SND_EVIL1, 0.5f, 0.5f);
    }
}

void Horror::updateNight(float dt, const vec3& head, const HandIn hands[2]) {
    const vec3 O = origin(H_NIGHT);
    for (int s = 0; s < 2; ++s) {
        doorAnim_[s] += ((doorClosed_[s] ? 1.0f : 0.0f) - doorAnim_[s]) * std::min(1.0f, dt * 7.0f);
        lightOn_[s] = std::max(0.0f, lightOn_[s] - dt);
        for (int k = 0; k < 2; ++k) pressCool_[s][k] = std::max(0.0f, pressCool_[s][k] - dt);
    }
    // the buttons
    for (int s = 0; s < 2; ++s)
        for (int k = 0; k < 2; ++k) {
            bool in = false;
            for (int h = 0; h < 2; ++h) in |= hands[h].active && glm::distance(hands[h].pos, buttonPos(s, k)) < 0.22f;
            const bool fresh = in && !near_[s][k] && pressCool_[s][k] <= 0;
            near_[s][k] = in;
            if (!fresh) continue;
            pressCool_[s][k] = 0.45f;
            emit(StoryEvent::Haptic, -1, 0.5f);
            if (power_ <= 0) { sfx(SND_BACK, 0.7f, 0.7f); continue; }
            if (k == 0) { doorClosed_[s] = !doorClosed_[s]; sfx(SND_STONE, doorClosed_[s] ? 0.7f : 1.0f, 0.9f); }
            else { lightOn_[s] = 2.6f; sfx(SND_SELECT, 1.4f, 0.8f); }
        }
    // the power
    if (power_ > 0) {
        float rate = 0.17f;
        for (int s = 0; s < 2; ++s) rate += (doorClosed_[s] ? 0.22f : 0.0f) + (lightOn_[s] > 0 ? 0.22f : 0.0f);
        power_ = std::max(0.0f, power_ - rate * dt);
        if (power_ <= 0) {
            doorClosed_[0] = doorClosed_[1] = false;
            lightOn_[0] = lightOn_[1] = 0;
            sfx(SND_DEATH, 0.6f, 0.8f);
        }
    } else {
        blackout_ += dt;
        if (blackout_ > 9.0f) {
            stage_[0] = 4;
            monster_ = O + vec3(-3.2f, 0, 0);
            monsterOn_ = true;
            caught();
            return;
        }
    }
    // the robots
    for (int s = 0; s < 2; ++s) {
        const float sx = s ? 1.0f : -1.0f;
        aiClock_[s] += dt;
        const float interval = 5.5f - 0.012f * t_ - 0.4f * s;
        if (stage_[s] < 4 && aiClock_[s] >= interval) {
            aiClock_[s] = 0;
            if (rand01() < 0.45f + 0.0012f * t_) {
                ++stage_[s];
                sfx(SND_THUMP, 0.5f + 0.15f * stage_[s], 0.25f * stage_[s]);
                if (stage_[s] == 4) doorWait_[s] = 0;
            }
        }
        if (stage_[s] == 4) {
            doorWait_[s] += dt;
            if (doorClosed_[s]) {
                if (doorWait_[s] > 3.0f) {
                    stage_[s] = 1;
                    doorWait_[s] = 0;
                    sfx(SND_THUMP, 0.4f, 1.0f);   // the door is hammered, then it goes away
                }
            } else if (doorWait_[s] > 1.7f) {
                monster_ = O + vec3(sx * 3.0f, 0, 0);
                monsterYaw_ = s ? -kPi * 0.5f : kPi * 0.5f;
                monsterOn_ = true;
                caught();
                return;
            }
        }
    }
    (void)head;
    if (t_ >= 240.0f) { win(); }
}

void Horror::updateBasement(float dt, const vec3& head, const HandIn hands[2]) {
    alarm_ = std::max(0.0f, alarm_ - dt);
    for (int i = 0; i < 3; ++i) {
        if (fuseTaken_[i]) continue;
        bool got = false;
        for (int h = 0; h < 2; ++h) got |= hands[h].active && glm::distance(hands[h].pos, fusePos(i)) < 0.4f;
        if (!got) continue;
        fuseTaken_[i] = true;
        ++fuses_;
        sfx(SND_SAVE, 1.1f, 1.0f);
        emit(StoryEvent::Haptic, -1, 0.5f);
    }
    if (fuses_ > placed_) {
        bool at = false;
        for (int h = 0; h < 2; ++h) at |= hands[h].active && glm::distance(hands[h].pos, fuseBoxPos()) < 0.5f;
        if (at) {
            placed_ = fuses_;
            sfx(SND_SELECT, 1.2f, 1.0f);
            if (placed_ >= 3) {
                generator_ = exitOpen_ = true;
                alarm_ = 5.0f;   // the generator is LOUD
                heard_ = fuseBoxPos();
                sfx(SND_OPEN, 1.0f, 1.0f);
                sfx(SND_BUZZ, 0.6f, 1.0f);
            }
        }
    }
    if (exitOpen_ && xz(head, exitPos(H_BASEMENT)) < 1.4f) { win(); return; }

    // the Keeper
    const float d = xz(monster_, head);
    float hear = noise_ * 5.0f;
    if (alarm_ > 0) hear = 60.0f;
    if (d < 3.2f && keeper_ != B_CHASE) { keeper_ = B_CHASE; sfx(SND_EVIL1, 0.7f, 0.8f); }
    else if (keeper_ == B_PATROL && hear > d) { keeper_ = B_INVESTIGATE; heard_ = head; sfx(SND_EVIL2, 0.7f, 0.5f); }
    switch (keeper_) {
    case B_PATROL: {
        if (pause_ > 0) { pause_ -= dt; break; }
        if (xz(monster_, base_.n[patrolTarget_]) < 0.3f) {
            pause_ = 1.2f;
            std::vector<int> pick;
            for (int i = 13; i < (int)base_.n.size(); ++i) pick.push_back(i);
            patrolTarget_ = pick[std::min((int)pick.size() - 1, (int)(rand01() * pick.size()))];
            break;
        }
        moveAlong(base_, monster_, monsterNode_, monsterNext_, base_.n[patrolTarget_], 1.25f, dt);
        break;
    }
    case B_INVESTIGATE: {
        if (hear > d) heard_ = head;
        moveAlong(base_, monster_, monsterNode_, monsterNext_, heard_, 2.3f, dt);
        if (xz(monster_, heard_) < 1.2f && !(hear > d)) { keeper_ = B_PATROL; pause_ = 1.5f; patrolTarget_ = monsterNode_; }
        else if (d < 6.0f && hear > d) keeper_ = B_CHASE;
        break;
    }
    case B_CHASE: {
        moveAlong(base_, monster_, monsterNode_, monsterNext_, head, 3.3f, dt);
        if (d > 16.0f) chaseLost_ += dt; else chaseLost_ = 0;
        if (chaseLost_ > 4.5f) { keeper_ = B_PATROL; chaseLost_ = 0; patrolTarget_ = monsterNode_; }
        break;
    }
    }
    stepClock_ += dt * (keeper_ == B_CHASE ? 3.3f : keeper_ == B_INVESTIGATE ? 2.3f : 1.25f);
    if (stepClock_ > 1.8f) {
        stepClock_ = 0;
        const float g = std::clamp(1.0f - xz(monster_, head) / 20.0f, 0.0f, 1.0f);
        if (g > 0.02f) sfx(SND_THUMP, 0.5f, g);
    }
    if (xz(monster_, head) < 0.85f) caught();
}

void Horror::updateChase(float dt, const vec3& head) {
    const vec3 O = origin(H_CHASE);
    if (head.z <= O.z + kChaseExitZ + 0.5f) { win(); return; }
    if (!monsterOn_) {
        if (t_ >= 4.5f) { monsterOn_ = true; sfx(SND_EVIL2, 0.4f, 1.0f); emit(StoryEvent::Haptic, -1, 0.6f); }
        return;
    }
    const float speed = std::min(5.4f, 2.8f + 0.032f * (t_ - 4.5f));
    monster_.z -= speed * dt;
    // it squeezes through the gap of the next barricade, otherwise it follows you
    float tx = std::clamp(head.x - O.x, -2.4f, 2.4f);
    for (int k = 0; k < kObstacles; ++k) {
        const float oz = O.z + obstacleZ(k);
        if (oz < monster_.z && monster_.z - oz < 7.0f) { tx = obstacleGapX(k) * 0.9f; break; }
    }
    monster_.x += (O.x + tx - monster_.x) * std::min(1.0f, dt * 5.0f);
    stepClock_ += dt * (1.0f + speed * 0.4f);
    if (stepClock_ > 0.55f) {
        stepClock_ = 0;
        const float g = std::clamp(1.0f - std::fabs(monster_.z - head.z) / 30.0f, 0.1f, 1.0f);
        sfx(SND_THUMP, 0.45f, g);
    }
    if (std::fabs(monster_.z - head.z) < 1.5f && std::fabs(monster_.x - head.x) < 2.2f) { caught(); return; }
    if (monster_.z < head.z - 1.5f) { monster_.z = head.z - 1.5f; }   // it can never pass you without catching you
}

std::string Horror::statusText() const {
    char buf[96];
    switch (mode_) {
    case H_BACKROOMS: return monsterOn_ ? "IT IS HERE. FIND THE EXIT." : "FIND THE EXIT";
    case H_WOODS: std::snprintf(buf, sizeof(buf), "PAGES %d/%d", pages_, kPages); return buf;
    case H_NIGHT:
        std::snprintf(buf, sizeof(buf), "%d AM   POWER %d%%", hour(), (int)std::ceil(power_));
        return buf;
    case H_BASEMENT:
        if (exitOpen_) return "THE EXIT IS OPEN. GO.";
        std::snprintf(buf, sizeof(buf), "FUSES %d/3   BOX %d/3", fuses_, placed_);
        return buf;
    case H_CHASE: {
        const float run = std::clamp((origin(H_CHASE).z - head_.z) / 111.0f, 0.0f, 1.0f);
        std::snprintf(buf, sizeof(buf), "%d%% OF THE WAY", (int)(run * 100.0f));
        return buf;
    }
    default: return "";
    }
}

bool Horror::takeCollision(std::vector<vec3>& pos, std::vector<uint32_t>& idx) {
    bool changed = colDirty_;
    for (int s = 0; s < 2; ++s)
        if (colNightClosed_[s] != doorClosed_[s]) { colNightClosed_[s] = doorClosed_[s]; changed = true; }
    if (!changed || !built_) return false;
    colDirty_ = false;
    pos = colPos_;
    idx = colIdx_;
    nightCollision(pos, idx);
    return true;
}
void Horror::nightCollision(std::vector<vec3>& pos, std::vector<uint32_t>& idx) const {
    for (int s = 0; s < 2; ++s) {
        if (!doorClosed_[s]) continue;
        const float sx = s ? 1.0f : -1.0f;
        const vec3 O = origin(H_NIGHT);
        const vec3 lo = O + vec3(sx * kOfficeX - 0.1f, 0, -kDoorHalf), hi = O + vec3(sx * kOfficeX + 0.1f, kDoorH, kDoorHalf);
        const uint32_t base = (uint32_t)pos.size();
        for (int i = 0; i < 8; ++i) pos.push_back(vec3((i & 1) ? hi.x : lo.x, (i & 2) ? hi.y : lo.y, (i & 4) ? hi.z : lo.z));
        static const uint32_t q[6][4] = {{0, 1, 3, 2}, {4, 6, 7, 5}, {0, 4, 5, 1}, {2, 3, 7, 6}, {0, 2, 6, 4}, {1, 5, 7, 3}};
        for (const auto& f : q) {
            for (uint32_t k : {0u, 1u, 2u, 0u, 2u, 3u}) idx.push_back(base + f[k]);
        }
    }
}

// ---------------------------------------------------------------------------------------------------------------------
void Horror::applyLighting(const vec3& eye, float time, SceneFrame& scene) const {
    const int m = zoneOf(eye);
    if (m < 0) return;
    for (LightSetup& l : scene.lights) l = LightSetup{};
    const vec3 O = origin(m);
    auto light = [&](int slot, const vec3& p, float r, const glm::vec3& col, float k) { scene.lights[slot] = {{p.x, p.y, p.z, r}, {col.x, col.y, col.z, k}}; };
    scene.clear = glm::vec4(0.0f, 0.0f, 0.0f, 1.0f);
    scene.beamColor = glm::vec4(0.0f);
    switch (m) {
    case H_BACKROOMS: {
        const float f = std::sin(time * 31.0f) * std::sin(time * 17.3f) * std::sin(time * 5.1f);
        scene.dark = f > 0.86f ? 0.9f : 0.5f;   // the fluorescent tubes stutter
        light(0, eye + vec3(0, 0.2f, 0), 9.0f, {1.0f, 0.95f, 0.6f}, 0.9f);
        break;
    }
    case H_WOODS:
        scene.dark = 0.93f;
        light(0, eye + vec3(0, 0.1f, 0), 9.0f, {0.85f, 0.9f, 1.0f}, 1.1f);
        light(1, O + vec3(0, 16.0f, 0), 60.0f, {0.3f, 0.4f, 0.75f}, 0.55f);   // a cold moon
        break;
    case H_NIGHT: {
        scene.dark = 0.95f;
        light(0, eye + vec3(0, 0.1f, 0), 3.5f, {1.0f, 0.9f, 0.7f}, 0.4f);
        if (power_ > 0) light(1, O + vec3(0, 2.4f, -1.6f), 6.5f, {1.0f, 0.8f, 0.5f}, 1.0f);
        for (int s = 0; s < 2; ++s)
            if (lightOn_[s] > 0) light(2 + s, O + vec3((s ? 1.0f : -1.0f) * 9.0f, 2.4f, 0), 10.0f, {0.95f, 0.95f, 1.0f}, 1.2f);
        if (power_ <= 0 && std::fmod(time, 1.3f) < 0.15f) light(4, O + vec3(0, 2.4f, 0), 8.0f, {1.0f, 0.2f, 0.2f}, 0.8f);
        break;
    }
    case H_BASEMENT:
        scene.dark = 0.93f;
        light(0, eye + vec3(0, 0.1f, 0), 8.0f, {1.0f, 0.85f, 0.5f}, 1.0f);
        if (monsterOn_) light(1, monster_ + vec3(0, 1.0f, 0), 5.0f, {1.0f, 0.55f, 0.25f}, 0.8f);   // his lantern
        if (generator_) light(2, O + vec3(17.0f, 2.2f, 0), 8.0f, {0.4f, 1.0f, 0.5f}, 0.9f);
        break;
    case H_CHASE:
    default:
        scene.dark = 0.86f;
        light(0, eye + vec3(0, 0.1f, 0), 9.0f, {1.0f, 0.9f, 0.8f}, 1.0f);
        if (monsterOn_) light(1, monster_ + vec3(0, 2.0f, 0), 9.0f, {1.0f, 0.15f, 0.1f}, 1.1f);
        light(2, O + vec3(0, 2.5f, kChaseExitZ + 2.0f), 14.0f, {0.3f, 1.0f, 0.4f}, 0.9f);
        break;
    }
}

// ---------------------------------------------------------------------------------------------------------------------
void Horror::buildDynamic(DecorMesh& out, const vec3& eye, float time) const {
    if (mode_ < 0) return;
    DecorBuilder b(&out);
    const vec3 O = origin(mode_);
    const vec3 fh = glm::normalize(vec3(fwd_.x, 0, fwd_.z) + vec3(1e-5f, 0, 0));
    // the HUD: small text low in the view, bent to face you
    if (result_ == R_PLAYING) {
        const vec3 p = eye + fh * 1.25f + vec3(0, -0.5f, 0);
        b.textCentered(statusText(), p, glm::cross(vec3(0, 1, 0), -fh), {0, 1, 0}, 0.011f, DC_WHITE, true);
    }
    switch (mode_) {
    case H_BACKROOMS:
        if (monsterOn_) smiler(b, monster_, monsterYaw_, time);
        break;
    case H_WOODS:
        for (int i = 0; i < kPages; ++i) {
            if (pageTaken_[i]) continue;
            const vec3 p = pagePos(i);
            b.box(p, {0.13f, 0.18f, 0.02f}, 0, DC_WHITE, true);
            b.box(p + vec3(0, 0.05f, 0.022f), {0.08f, 0.012f, 0.002f}, 0, DC_BLACK);
            b.box(p + vec3(0, 0.0f, 0.022f), {0.09f, 0.012f, 0.002f}, 0, DC_BLACK);
            b.box(p + vec3(0, -0.06f, 0.022f), {0.05f, 0.012f, 0.002f}, 0, DC_RUBY);
        }
        if (monsterOn_) {
            const vec3 to = eye - monster_;
            person(b, monster_, std::atan2(to.x, to.z), time, DC_BLACK, DC_BONE, 3.0f, false, true);
        }
        break;
    case H_NIGHT: {
        for (int s = 0; s < 2; ++s) {
            const float sx = s ? 1.0f : -1.0f;
            // the door: drops from the ceiling
            if (doorAnim_[s] > 0.02f)
                b.box(O + vec3(sx * kOfficeX, kDoorH - 0.5f * kDoorH * doorAnim_[s], 0), {0.07f, 0.5f * kDoorH * doorAnim_[s], kDoorHalf}, 0, DC_IRON);
            // button LEDs
            b.box(O + vec3(sx * 3.78f, 1.45f, 1.6f), {0.03f, 0.06f, 0.06f}, 0, doorClosed_[s] ? DC_RED : DC_GREEN, true);
            b.box(O + vec3(sx * 3.78f, 1.0f, 1.6f), {0.03f, 0.06f, 0.06f}, 0, lightOn_[s] > 0 ? DC_YELLOW : DC_IRON, lightOn_[s] > 0);
            // the robot: always its eyes, the whole body when the light is on or when it is at the door
            if (stage_[s] > 0) {
                const bool lit = lightOn_[s] > 0 || stage_[s] == 4;
                robot(b, O + vec3(sx * stageX(stage_[s]), 0, 0), s ? -kPi * 0.5f : kPi * 0.5f, s, lit, time);
            }
        }
        const std::string clock = std::to_string(hour()) + " AM";
        wtext(b, clock, O + vec3(2.9f, 2.25f, -kOfficeZ + 0.16f), {0, 0, 1}, 0.07f, DC_RED);
        const std::string pw = "POWER " + std::to_string((int)std::ceil(power_)) + "%";
        wtext(b, pw, O + vec3(-2.7f, 2.3f, -kOfficeZ + 0.16f), {0, 0, 1}, 0.04f, power_ < 25.0f ? DC_RED : DC_GREEN);
        // the desk fan
        b.boxM(at(O + vec3(0.8f, 0.95f, -2.3f)) * glm::rotate(glm::mat4(1.0f), time * 12.0f, vec3(0, 0, 1)), {0.12f, 0.012f, 0.012f}, DC_WHITE);
        b.boxM(at(O + vec3(0.8f, 0.95f, -2.3f)) * glm::rotate(glm::mat4(1.0f), time * 12.0f + 1.57f, vec3(0, 0, 1)), {0.12f, 0.012f, 0.012f}, DC_WHITE);
        break;
    }
    case H_BASEMENT:
        for (int i = 0; i < 3; ++i) {
            if (fuseTaken_[i]) continue;
            const vec3 p = fusePos(i);
            b.cylinder(at(p) * glm::rotate(glm::mat4(1.0f), kPi * 0.5f, vec3(0, 0, 1)), 0.05f, 0.09f, 8, DC_AMBER, true);
            b.box(p + vec3(0, 0.02f * std::sin(time * 3.0f), 0), {0.02f, 0.02f, 0.02f}, 0, DC_WHITE, true);
        }
        for (int i = 0; i < 3; ++i) b.box(fuseBoxPos() + vec3(-0.17f + 0.17f * i, -0.05f, 0.1f), {0.05f, 0.05f, 0.01f}, 0, i < placed_ ? DC_GREEN : DC_RED, true);
        b.box(O + vec3(kBaseHalfX - 0.17f, 0.3f, 0.0f), {0.015f, 0.08f, 0.08f}, 0, exitOpen_ ? DC_GREEN : DC_RED, true);
        if (monsterOn_) keeper(b, monster_, monsterYaw_, time);
        break;
    case H_CHASE:
        if (monsterOn_ || t_ < 4.5f) maw(b, monster_, time);
        break;
    default: break;
    }
    if (result_ == R_LOST && lostT_ < 1.2f) scare(b, eye, fh, lostT_, mode_);
}
