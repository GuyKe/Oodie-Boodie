// H.O.B.S., the Helpful Oodie Boodie Services: a watch on the left wrist, and a curved screen of light that it throws up.
#include <algorithm>
#include <cmath>
#include <cstdio>

#include "audio/audio.h"
#include "game/game.h"

using glm::vec2;
using glm::vec3;
static const vec3 Y(0, 1, 0);
namespace {
struct Listing { int zone, thumb; const char* name; const char* line1; const char* line2; const char* about[8]; };
#define MORE(k) Z_MORE0 + k, D_MORE0 + k
const Listing kGames[] = {
    {Z_FACILITY, D_THUMB, "SECTOR 9: THE FACILITY", "SECTOR 9", "THE FACILITY",
     {"The power is out in an abandoned", "research station, and something", "blind is listening for your hands.", "", "Find three fuses, power the reactor", "and run. Sell what you dig up.", "Dress your ape. Or be the monster.", "5 nights  -  1 player  -  scary"}},
    {Z_PLANETS, D_THUMB2, "PLANETS COLLIDE", "PLANETS", "COLLIDE",
     {"You are a hero who can fly, and", "worlds are falling into each other.", "Push one away, or smash it.", "", "Spend rewards on speed and strength.", "Borrow powers from other heroes.", "The deeper you go, the bigger they get.", "6 missions  -  1 player  -  flying"}},
    {Z_SCRIBBLE, D_THUMB7, "SCRIBBLE BEAST", "SCRIBBLE", "BEAST",
     {"Draw a monster on the paper.", "Then it climbs off the page and", "comes after you.", "", "The colours you pick decide what", "it can do. Run through the notebook,", "find the rubbers and rub it out!", "1 player  -  drawing  -  chase"}},
    {Z_BONGO, D_THUMB8, "BONGO BATTLE", "BONGO", "BATTLE",
     {"Three rivals, three songs and four", "drums hanging right in front of you.", "They play a tune. You play it back.", "", "Slap each drum as the fruit lands.", "Keep the crowd on your side.", "Beat one to meet the next.", "1 player  -  music  -  3 songs"}},
    {Z_CANOPY, D_THUMB9, "CANOPY DEFENSE", "CANOPY", "DEFENSE",
     {"Beetles are marching on the banana", "stash. Pick up little monkeys and", "stand them along the trail.", "", "Drop two of a kind together and", "they become a stronger one.", "You can slap the bugs yourself.", "10 waves  -  1 player  -  strategy"}},
    {Z_TOWER, D_THUMB3, "VINE TOWER", "VINE", "TOWER",
     {"A giant tree, and a golden banana", "at the very top of it.", "Climb round and round with your hands.", "", "Mind the thorns, the swinging vines", "and the falling coconuts.", "Banana flags save your place.", "1 player  -  climbing  -  beat your time"}},
    {Z_HEIST, D_THUMB4, "BANANA HEIST", "BANANA", "HEIST",
     {"Buy banana idols off the belt and", "stand them in your den: they earn.", "Rob the neighbours. Slap a thief.", "", "Lock your den when they get close.", "Rarer idols earn far more.", "First monkey to 10000 wins.", "1 player vs 3 bots  -  sneaky"}},
    {Z_JUNGLE, D_THUMB5, "JUNGLE NIGHTS", "JUNGLE", "NIGHTS",
     {"Keep the campfire fed, and stay in", "its light when the sun goes down.", "Something is walking out there.", "", "Find the two lost babies.", "Eat fruit to get your hearts back.", "Last five nights.", "1 player  -  survival  -  scary"}},
    {Z_BANDIT, D_THUMB6, "BANANA BANDIT", "BANANA", "BANDIT",
     {"Eight monkeys. One of them is the", "bandit, splatting the others.", "One ranger has a coconut sling.", "", "You could be any of them.", "Collect bananas, watch your back,", "and never sling the wrong monkey.", "1 player vs 7 bots  -  mystery"}},
    {MORE(0), "BANANA GAMBIT", "BANANA", "GAMBIT",
     {"Chess against Professor Kong, who", "has never lost and never shuts up.", "Pick the pieces up with your hands.", "", "Easy, medium or hard.", "All the real rules are there.", "Take the banana king!", "1 player  -  board game  -  clever"}},
    {MORE(1), "BANANA AIRWAYS", "BANANA", "AIRWAYS",
     {"The world's worst airline. Floppy", "passengers, and a door that opens.", "Grab them and throw them out!", "", "They have parachutes. Mostly.", "Pull the levers: gravity off,", "bumps on. Do not fall out yourself.", "1 player  -  ragdolls  -  silly"}},
    {MORE(2), "PORTAL PEEL", "PORTAL", "PEEL",
     {"Three-eyed jellies are pouring out", "of rifts to eat your moon base.", "Right hand: blaster.", "", "Left hand: portals. Put one in", "their way and one over the pit,", "or jump through yourself.", "8 waves  -  1 player  -  shooting"}},
    {MORE(3), "CURSED KNUCKLES", "CURSED", "KNUCKLES",
     {"Fight the three masters of a temple", "in the clouds with bare hands", "and cursed energy.", "", "Slap, throw sparks, press your palms", "together for the great blast.", "Fill the bar: open your own world.", "1 player  -  fighting  -  powers"}},
    {MORE(4), "GLITCH APE", "GLITCH", "APE",
     {"A dressing room with a loose wire.", "Rocket hands, wings, a mini me,", "ghosts, rainbows and glitches.", "", "Three judges call out what they", "want to see. Switch it on and", "strike the pose in time.", "5 rounds  -  1 player  -  dressing up"}},
    {MORE(5), "SLICE TO FIT", "SLICE", "TO FIT",
     {"These jellies are the wrong shape", "for the tray. You have a knife.", "They are not happy about it.", "", "Swipe to slice, grip to move.", "Fill the tray exactly, with", "as few cuts as you can.", "12 levels  -  1 player  -  puzzle"}},
    {MORE(6), "HUSH", "HUSH", "",
     {"Mister Hush cannot see you in the", "dark, but he can hear your hands.", "Move slowly. Put them down softly.", "", "Find the five music box keys,", "wind the box and slip out.", "Throw a tin to fool him.", "1 player  -  scary  -  very quiet"}},
    {MORE(7), "SPIRIT APES", "SPIRIT", "APES",
     {"Break an idol and an ape made of", "light steps out and fights for you.", "Which one? That is luck.", "", "A drummer, a clock that stops time,", "a bomb and a magnet. Five rivals", "have spirits too.", "First to 10  -  vs 5 bots  -  fighting"}},
    {MORE(8), "LAST BATTERY", "LAST", "BATTERY",
     {"You run on batteries, and yours is", "nearly flat. Explore four lands", "and bring back what you find.", "", "Feed the lighthouse to win,", "or yourself to stay awake.", "The best ones lie far away.", "1 player  -  exploring  -  collecting"}},
    {MORE(9), "SIX SHINY STONES", "SIX SHINY", "STONES",
     {"Six stones on a floating island,", "each with its own stone guard.", "Each gives your glove a power.", "", "Fire, ice, wind, thunder, time", "and growing. When you have all six,", "snap your fingers.", "1 player  -  powers  -  one big snap"}},
    {MORE(10), "UNDERROOT", "UNDERROOT", "",
     {"You fell down a hole under the old", "tree. Everyone down here wants", "to fight. Do you?", "", "Hold your heart in your hand and", "dodge. Hit them, or find out what", "they need and let them go.", "5 fights  -  2 endings  -  story"}},
    {MORE(11), "GRANDPA GRUMBLE", "GRANDPA", "GRUMBLE",
     {"You are locked in Grandpa Grumble's", "house, and he has a rolling pin.", "He sees very well.", "", "Find the keys, open the chests,", "undo four locks on the front door.", "Do not get caught three times.", "1 player  -  escape  -  scary"}},
    {MORE(12), "SPLAT SQUAD", "SPLAT", "SQUAD",
     {"Red against blue, four on each side,", "and everyone has a paint blaster.", "", "", "Hide, aim, splat. Your blaster gets", "better with every three splats.", "First team to 25.", "1 player + 3 vs 4 bots  -  shooting"}},
    {MORE(13), "FRUIT ISLES", "FRUIT", "ISLES",
     {"Eat a strange fruit and get a", "strange power. Then sail for", "treasure: three islands, each with", "a gang and a captain.", "", "Level up as you go. Something with", "three heads lives on the last one.", "1 player  -  adventure  -  bosses"}},
    {MORE(14), "PORCH LIGHT", "PORCH", "LIGHT",
     {"A night alone in a cabin. The", "pizza is late. The phone rings.", "Somebody is on the porch.", "", "A story you play. What you do", "decides how it ends.", "Do not open the door. Or do.", "3 endings  -  1 player  -  scary story"}},
    {MORE(15), "POP AND PLOP", "POP AND", "PLOP",
     {"Red boxes are bad. Pop them.", "The little green ape must stay", "on his feet.", "", "Point and pull the trigger, or", "slap them. Mind what falls.", "", "12 levels  -  1 player  -  puzzle"}},
};
#undef MORE
constexpr int kRow = 5, kPage = 9, kGameCount = (int)(sizeof kGames / sizeof kGames[0]);
int gameOfZone(int z) { for (int i = 0; i < kGameCount; ++i) if (kGames[i].zone == z) return i; return 0; }
}  // namespace
static constexpr float kR = 1.25f, kHalfW = 1.0f, kHalfH = 0.56f;   // radius, half the arc length and half the height
static const vec3 cyan(0.3f, 0.85f, 1.0f), violet(0.65f, 0.45f, 1.0f), green(0.35f, 1.0f, 0.55f), amber(1.0f, 0.72f, 0.28f), red(1.0f, 0.3f, 0.25f), grey(0.62f, 0.72f, 0.8f), white(0.94f, 0.98f, 1.0f);

vec3 Game::watchPos() const {
    const glm::mat3 h = basisFromGrip(in_.hands[0].rot, 0);
    return in_.hands[0].pos - h[2] * 0.028f + h[1] * 0.108f;   // where the wrist is thinnest, clear of the fur
}
vec3 Game::hobsPoint(float u, float v, float lift) const {
    const float a = u / kR, r = kR - lift;
    const vec3 f(std::sin(hobs_.yaw), 0, std::cos(hobs_.yaw)), right(-f.z, 0, f.x);
    return hobs_.axis + (f * std::cos(a) + right * std::sin(a)) * r + Y * v;
}
void Game::hobsOpenNow() {
    hobs_.open = true;
    hobs_.everOpened = true;
    hobs_.t = 0;
    hobs_.boot = hobs_.booted ? 0.7f : 3.0f;   // the long greeting once, then just a blink
    hobs_.page = HOBS_GAMES;
    hobs_.game = gameOfZone(zone_);
    hobs_.leaf = hobs_.game / kPage;
    const vec3 look = in_.look * vec3(0, 0, 1);
    hobs_.yaw = glm::length(flat(look)) > 0.2f ? yawOf(look) : meYaw_;
    hobs_.axis = {in_.head.x, std::max(in_.head.y + 0.08f, kHalfH + 0.06f), in_.head.z};
    if (zone_ == Z_HUB) {   // never through a wall
        const float m = kR + 0.3f;
        hobs_.axis.x = std::clamp(hobs_.axis.x, m, hub::kSize - m);
        hobs_.axis.z = std::clamp(hobs_.axis.z, m, hub::kSize - m);
    }
    for (int k = 0; k < 2; ++k) { hobs_.hover[k] = hobs_.last[k] = -1; hobs_.depth[k] = 0; hobs_.was[k] = true; }
    sfx(ev_, SND_SWELL, watchPos(), 0.25f, 2.4f);
    sfx(ev_, SND_SELECT, watchPos(), 0.7f, 1.4f);
}
void Game::hobsClose() {
    if (!hobs_.open) return;
    hobs_.open = false;
    sfx(ev_, SND_BACK, hobs_.axis, 0.6f, 1.3f);
}
void Game::hobsUpdate(float dt, HandIn ui[2]) {
    hobs_.hintT += dt;
    // a finger of the right hand on the watch
    const HandIn &l = in_.hands[0], &r = in_.hands[1];
    float d = 9;
    if (l.active && r.active) {
        const vec3 w = watchPos(), tip = r.pos + glm::normalize(r.rot * vec3(0, -0.35f, -1)) * 0.10f;
        d = std::min(glm::length(tip - w), glm::length(r.pos - w));
    }
    if (d > 0.13f) hobs_.armed = true;
    if (d < 0.075f && hobs_.armed && watchUsable() && travel_ < 0) {
        hobs_.armed = false;
        ev_.push_back({GameEvent::Haptic, -1, {}, 0.5f});
        if (hobs_.open) hobsClose(); else hobsOpenNow();
    }
    if (!hobs_.open) return;
    if (!watchUsable() || travel_ >= 0 || xzDist(in_.head, hobs_.axis) > 2.4f) { hobsClose(); return; }
    const bool wasBooting = hobs_.t < hobs_.boot;
    hobs_.t += dt;
    if (wasBooting && hobs_.t >= hobs_.boot) { hobs_.booted = true; sfx(ev_, SND_CONFIRM, hobsPoint(0, 0), 0.7f, 1.3f); }
    // where the hands point, on the inside of the cylinder
    const vec3 f(std::sin(hobs_.yaw), 0, std::cos(hobs_.yaw)), right(-f.z, 0, f.x);
    for (int k = 0; k < 2; ++k) {
        const HandIn& h = in_.hands[k];
        const bool down = h.shooting();
        hobs_.click[k] = down && !hobs_.was[k];
        hobs_.was[k] = down;
        hobs_.last[k] = hobs_.hover[k];
        hobs_.hover[k] = -1;
        hobs_.hit[k] = false;
        if (!h.active) continue;
        const vec3 dir = glm::normalize(h.rot * vec3(0, -0.35f, -1));
        hobs_.tip[k] = h.pos + dir * 0.10f;
        const vec3 o = hobs_.tip[k] - hobs_.axis;
        const vec2 p(o.x, o.z), q(dir.x, dir.z);
        const float depth = glm::length(p), was = hobs_.depth[k];
        const bool poke = was > 0.5f && was < kR - 0.02f && depth >= kR - 0.02f;   // the fingertip went through the light
        hobs_.depth[k] = depth;
        vec3 at = o;
        if (depth < kR - 0.02f) {
            const float a = glm::dot(q, q), b = glm::dot(p, q), c = glm::dot(p, p) - kR * kR;
            if (a < 1e-4f) continue;
            at = o + dir * ((-b + std::sqrt(std::max(0.0f, b * b - a * c))) / a);
        } else if (depth > kR + 0.08f) continue;
        hobs_.u[k] = kR * std::atan2(glm::dot(at, right), glm::dot(at, f));
        hobs_.v[k] = at.y;
        hobs_.hit[k] = std::fabs(hobs_.u[k]) < hobsHalfWidth() && std::fabs(hobs_.v[k]) < kHalfH;
        if (poke && hobs_.hit[k]) hobs_.click[k] = true;
        if (hobs_.hit[k]) ui[k].trigger = 0;   // whatever hangs behind the screen is not being pressed
    }
}

float Game::hobsHalfWidth() const { return hobs_.page == HOBS_GAMES && hobs_.t >= hobs_.boot ? 1.22f : kHalfW; }

// ---------------------------------------------------------------------------------------------- drawing on the curve
void Game::hobsRect(Builder& b, float u, float v, float w, float h, int layer, const vec3& col, float alpha, float lift, float glow, glm::vec4 uv, int flags) const {
    const int n = std::max(1, (int)std::ceil(w / 0.09f));
    for (int i = 0; i < n; ++i) {
        const float a = (float)i / n, c = (float)(i + 1) / n, u0 = u - w / 2 + w * a, u1 = u - w / 2 + w * c;
        const vec3 p[4] = {hobsPoint(u0, v - h / 2, lift), hobsPoint(u1, v - h / 2, lift), hobsPoint(u1, v + h / 2, lift), hobsPoint(u0, v + h / 2, lift)};
        b.decalQuad(p, layer, col, alpha, flags, glow, {glm::mix(uv.x, uv.z, a), uv.y, glm::mix(uv.x, uv.z, c), uv.w});
    }
}
void Game::hobsText(Builder& b, float u, float v, float h, const std::string& s, const vec3& col, int align, float glow, float lift) const {
    const float R = kR - lift, k = R / kR, wide = Builder::textWidth(s, h) / k;   // measured along the screen itself
    float pen = align == 0 ? u - wide / 2 : u;
    const vec3 f(std::sin(hobs_.yaw), 0, std::cos(hobs_.yaw)), right(-f.z, 0, f.x);
    for (const char ch : s) {
        const std::string one(1, ch);
        const float w = Builder::textWidth(one, h) / k, mid = pen + w / 2, a = mid / kR;
        if (ch != ' ') b.text(one, hobsPoint(mid, v, lift), right * std::cos(a) - f * std::sin(a), Y, h, col, glow, 0);
        pen += w;
    }
}
bool Game::hobsButton(Builder& b, float u, float v, float w, float h, const std::string& label, const vec3& col, bool enabled, bool lit) {
    const int id = ++hobs_.id;
    bool over = false, hit = false;
    for (int k = 0; k < 2; ++k) {
        if (!hobs_.hit[k] || std::fabs(hobs_.u[k] - u) > w / 2 || std::fabs(hobs_.v[k] - v) > h / 2) continue;
        over = true;
        hobs_.hover[k] = id;
        if (enabled && hobs_.last[k] != id) ev_.push_back({GameEvent::Haptic, k, {}, 0.12f});
        if (hobs_.click[k]) { hit = true; hobs_.click[k] = false; ev_.push_back({GameEvent::Haptic, k, {}, 0.6f}); }
    }
    const vec3 c = enabled ? col : vec3(0.25f, 0.28f, 0.32f);
    hobsRect(b, u, v, w, h, D_PANE, c, lit ? 0.75f : over ? 0.62f : 0.34f, 0.004f, over || lit ? 0.5f : 0.1f);
    for (int e = -1; e <= 1; e += 2) hobsRect(b, u, v + e * (h / 2 - 0.004f), w, 0.008f, D_PANE, c, 1, 0.006f, 1.2f);
    float th = std::min(h * 0.42f, 0.055f);
    const float tw = Builder::textWidth(label, th);
    if (tw > w * 0.92f) th *= w * 0.92f / tw;
    if (!label.empty()) hobsText(b, u, v, th, label, enabled ? white : grey * 0.7f);
    if (hit) sfx(ev_, enabled ? SND_SELECT : SND_BUZZ, hobsPoint(u, v), 0.6f, 1.2f);
    return hit && enabled;
}

bool Game::hobsCard(Builder& b, float u, float v, int game) {
    const Listing& g = kGames[game];
    const bool here = zone_ == g.zone;
    const bool hit = hobsButton(b, u, v, 0.455f, 0.375f, "", here ? green : cyan);
    hobsRect(b, u, v + 0.052f, 0.43f, 0.243f, g.thumb, vec3(1), 1, 0.010f, 0.1f);
    const std::string name = std::string(g.line1) + (*g.line2 ? " " : "") + g.line2;
    hobsText(b, u, v - 0.105f, std::min(0.036f, 0.036f * 0.43f / Builder::textWidth(name, 0.036f)), name, white, 0, 0.9f, 0.016f);
    if (here) hobsText(b, u, v - 0.155f, 0.024f, "you are here", green, 0, 0.9f, 0.016f);
    return hit;
}
void Game::hobsPanels(Builder& b) {
    if (!hobs_.open) return;
    hobs_.id = 0;
    const float grow = smooth01(hobs_.t / 0.28f);   // it unfolds from a line
    if (grow < 1) { hobsRect(b, 0, 0, 2 * kHalfW * grow, 0.02f + 2 * kHalfH * grow * grow, D_PANE, cyan, 0.5f, 0, 0.6f); return; }
    const float wide = hobsHalfWidth();
    for (int i = 0; i < 2; ++i) hobsRect(b, 0, 0, 2 * wide, 2 * kHalfH, D_PANE, vec3(0.03f, 0.11f, 0.20f), 0.90f, -0.001f * i);   // twice: nearly solid
    for (int e = -1; e <= 1; e += 2) {
        hobsRect(b, 0, e * kHalfH, 2 * wide, 0.012f, D_PANE, e > 0 ? cyan : violet, 1, 0.004f, 1.6f);
        hobsRect(b, e * wide, 0, 0.012f, 2 * kHalfH, D_PANE, cyan, 1, 0.004f, 1.6f);
    }
    if (hobs_.t < hobs_.boot) {   // starting up
        const float k = std::clamp((hobs_.t - 0.28f) / std::max(0.1f, hobs_.boot - 0.45f), 0.0f, 1.0f);
        const float blink = 0.75f + 0.25f * std::sin(time_ * 9);
        hobsText(b, 0, 0.16f, 0.105f, "LAUNCHING H.O.B.S", cyan * blink, 0, 1.3f);
        hobsText(b, 0, 0.02f, 0.045f, "helpful oodie boodie services", white);
        hobsRect(b, 0, -0.16f, 1.2f, 0.035f, D_PANE, cyan, 0.2f, 0.004f);
        hobsRect(b, -0.6f + 0.6f * k, -0.16f, std::max(0.01f, 1.2f * k), 0.035f, D_PANE, cyan, 0.95f, 0.007f, 1.4f);
        hobsText(b, 0, -0.26f, 0.032f, k < 0.34f ? "waking the watch" : k < 0.67f ? "finding your ape" : "stocking the games", grey);
        return;
    }
    hobsText(b, -kHalfW + 0.06f, kHalfH - 0.08f, 0.055f, "H.O.B.S.", cyan, 1, 1.4f);
    hobsText(b, -kHalfW + 0.46f, kHalfH - 0.085f, 0.030f, "hello, " + save_.name, grey, 1);
    hobsText(b, kHalfW - 0.42f, kHalfH - 0.08f, 0.042f, std::to_string(save_.coins) + " COINS", amber, 0, 1.0f);
    if (hobsButton(b, kHalfW - 0.09f, kHalfH - 0.08f, 0.09f, 0.08f, "X", red)) { hobsClose(); return; }
    static const char* tabs[4] = {"GAMES", "AVATAR", "SETTINGS", "STATS"};
    static const int page[4] = {HOBS_GAMES, HOBS_AVATAR, HOBS_SETTINGS, HOBS_STATS};
    for (int i = 0; i < 4; ++i)
        if (hobsButton(b, -0.60f + i * 0.40f, 0.34f, 0.37f, 0.085f, tabs[i], cyan, true, hobs_.page == page[i] || (i == 0 && hobs_.page == HOBS_GAME))) hobs_.page = page[i];

    if (hobs_.page == HOBS_GAMES) {
        const int pages = (kGameCount + kPage - 1) / kPage, shown = std::clamp(hobs_.leaf, 0, pages - 1), first = shown * kPage, here = std::min(kPage, kGameCount - first);
        for (int i = 0; i < here; ++i) {   // five above, the rest below
            const int row = i / kRow, n = std::min(kRow, here - row * kRow);
            if (hobsCard(b, (i % kRow - (n - 1) / 2.0f) * 0.47f, row ? -0.295f : 0.095f, first + i)) { hobs_.game = first + i; hobs_.page = HOBS_GAME; }
        }
        if (hobsButton(b, -1.08f, -0.295f, 0.22f, 0.22f, "<", violet)) hobs_.leaf = (shown + pages - 1) % pages;
        if (hobsButton(b, 1.08f, -0.295f, 0.22f, 0.22f, ">", violet, true, !hobs_.turned)) { hobs_.leaf = (shown + 1) % pages; hobs_.turned = true; }
        hobsText(b, 0, -0.522f, 0.028f, "pick a game   -   page " + std::to_string(shown + 1) + " of " + std::to_string(pages), grey * 0.8f);
    } else if (hobs_.page == HOBS_GAME) {
        const Listing& g = kGames[std::clamp(hobs_.game, 0, kGameCount - 1)];
        hobsRect(b, -0.43f, -0.04f, 0.94f, 0.53f, g.thumb, vec3(1), 1, 0.006f, 0.1f);
        hobsText(b, 0.09f, 0.20f, 0.046f, g.name, cyan, 1, 1.2f);
        for (int i = 0; i < 8; ++i) if (*g.about[i]) hobsText(b, 0.09f, 0.11f - i * 0.052f, 0.030f, g.about[i], i == 7 ? amber : white, 1);
        if (zone_ != g.zone) {
            if (hobsButton(b, 0.54f, -0.405f, 0.80f, 0.14f, "PLAY", green, true, true)) { sfx(ev_, SND_LEVELUP, hobsPoint(0.5f, -0.4f), 0.6f); hobsClose(); travel(g.zone); return; }
        } else if (arcadeZone(zone_)) {
            if (hobsButton(b, 0.54f, -0.405f, 0.80f, 0.14f, "START AGAIN", amber, true, true)) {
                hobsClose();
                arcade::Ctx a = arcadeCtx(0);
                a.teleport(maps_[zone_].marker("spawn")->pos);
                mini(zone_)->enter(a, maps_[zone_]);
                arcadeApply(a);
                return;
            }
        } else hobsButton(b, 0.54f, -0.405f, 0.80f, 0.14f, "YOU ARE IN THIS GAME", green, false);
        if (hobsButton(b, -0.70f, -0.405f, 0.40f, 0.11f, "BACK", cyan)) hobs_.page = HOBS_GAMES;
        if (zone_ != Z_HUB && hobsButton(b, -0.19f, -0.405f, 0.54f, 0.11f, "LEAVE TO LOBBY", red)) { hobsClose(); travel(Z_HUB); return; }
    } else if (hobs_.page == HOBS_AVATAR) {
        const vec3 at = hobsPoint(0, 0);
        for (int i = 0; i < kHats; ++i) {   // hats
            const float u = -0.30f + (i % 4) * 0.335f, v = 0.215f - (i / 4) * 0.092f;
            const bool mask = i == kMaskHat && save_.best <= kNights, locked = (i == kEarlyHat && !save_.early) || mask, own = save_.hats >> i & 1u;
            const std::string label = own ? std::string(kHatShop[i].name) : mask ? std::string("NIGHT 5 MASK") : locked ? std::string("EARLY PACK") : std::string(kHatShop[i].name) + " " + std::to_string(kHatShop[i].cost);
            if (hobsButton(b, u, v, 0.32f, 0.08f, label, save_.hat == i ? green : own ? cyan : amber, true, save_.hat == i)) {
                if (locked) { sfx(ev_, SND_BUZZ, at, 0.8f); say(mask ? "Survive night 5 to earn it" : "It comes in the early access pack", 2.5f); }
                else buy(save_.hats, save_.hat, i, kHatShop[i], at);
            }
        }
        for (int i = 0; i < kFurs; ++i) {   // fur
            const bool own = save_.furs >> i & 1u;
            if (hobsButton(b, -0.25f + i * 0.44f, -0.085f, 0.42f, 0.08f, own ? std::string(kFurShop[i].name) : std::string(kFurShop[i].name) + " " + std::to_string(kFurShop[i].cost), save_.fur == i ? green : own ? cyan : amber, true, save_.fur == i)) buy(save_.furs, save_.fur, i, kFurShop[i], at);
        }
        {   // the monster you are in Be the Monster
            static int shown = -1;
            if (hobs_.t < hobs_.boot + 0.05f || shown < 0) shown = save_.monster;
            const bool own = save_.monsters >> shown & 1u;
            if (hobsButton(b, -0.38f, -0.19f, 0.10f, 0.085f, "<", cyan)) shown = (shown + kMonsters - 1) % kMonsters;
            if (hobsButton(b, 0.84f, -0.19f, 0.10f, 0.085f, ">", cyan)) shown = (shown + 1) % kMonsters;
            const std::string label = std::string("MONSTER: ") + kMonsterShop[shown].name + (save_.monster == shown ? "  (WORN)" : own ? "  (WEAR)" : "  " + std::to_string(kMonsterShop[shown].cost) + " COINS");
            if (hobsButton(b, 0.23f, -0.19f, 1.06f, 0.085f, label, save_.monster == shown ? green : own ? cyan : red, true, save_.monster == shown)) buy(save_.monsters, save_.monster, shown, kMonsterShop[shown], at);
        }
        const std::string plush = !save_.buddy ? "PLUSHIE " + std::to_string(kPlushieCost) : save_.buddyOn ? std::string("PLUSHIE: ON") : std::string("PLUSHIE: OFF");
        if (hobsButton(b, -0.22f, -0.295f, 0.43f, 0.085f, plush, save_.buddyOn ? green : save_.buddy ? cyan : amber, true, save_.buddyOn != 0)) {
            if (!save_.buddy) {
                if (save_.coins < kPlushieCost) { sfx(ev_, SND_BUZZ, at, 0.8f); say("You need " + std::to_string(kPlushieCost - save_.coins) + " more coins", 2); }
                else { save_.coins -= kPlushieCost; save_.buddy = save_.buddyOn = 1; saveWanted_ = true; sfx(ev_, SND_LEVELUP, at, 0.8f); }
            } else { save_.buddyOn = !save_.buddyOn; saveWanted_ = true; pet_.held = -1; }
        }
        if (save_.buddy && hobsButton(b, 0.23f, -0.295f, 0.43f, 0.085f, std::string("COLOUR: ") + kPlushieNames[save_.buddySkin], cyan)) { save_.buddySkin = (save_.buddySkin + 1) % kPlushieSkins; saveWanted_ = true; }
        if (hobsButton(b, 0.68f, -0.295f, 0.43f, 0.085f, !save_.early ? "FREE EARLY PACK" : save_.badge ? "BADGE: ON" : "BADGE: OFF", !save_.early ? amber : save_.badge ? green : grey)) {
            if (!save_.early) { save_.early = save_.badge = save_.buddy = save_.buddyOn = 1; save_.hats |= 1u << kEarlyHat; save_.hat = kEarlyHat; sfx(ev_, SND_LEVELUP, at, 0.9f); say("Welcome, early one. Badge, cap and plushie are yours", 4); }
            else save_.badge = !save_.badge;
            saveWanted_ = true;
        }
        hobsText(b, 0.23f, -0.41f, 0.030f, "everything here is the same as in the facility's wardrobe", grey);
    } else if (hobs_.page == HOBS_SETTINGS) {
        auto row = [&](float v, const char* n, float& x) {
            hobsText(b, -0.80f, v, 0.045f, n, white, 1);
            if (hobsButton(b, -0.30f, v, 0.11f, 0.09f, "-", cyan)) { x = std::max(0.0f, x - 0.1f); saveWanted_ = true; }
            hobsRect(b, 0.22f, v, 0.80f, 0.045f, D_PANE, cyan, 0.2f, 0.004f);
            if (x > 0.01f) hobsRect(b, -0.18f + 0.40f * x, v, 0.80f * x, 0.045f, D_PANE, cyan, 0.95f, 0.007f, 1.0f);
            if (hobsButton(b, 0.74f, v, 0.11f, 0.09f, "+", cyan)) { x = std::min(1.0f, x + 0.1f); saveWanted_ = true; }
        };
        row(0.17f, "MUSIC", save_.music);
        row(0.03f, "SOUNDS", save_.sfx);
        if (hobsButton(b, 0, -0.13f, 1.1f, 0.11f, save_.comfort ? "COMFORT: ON  (no shaking)" : "COMFORT: OFF", save_.comfort ? green : grey, true, save_.comfort != 0)) { save_.comfort = !save_.comfort; saveWanted_ = true; }
        hobsText(b, 0, -0.30f, 0.034f, "the computer in the facility has your name and head lamp", grey);
    } else {
        const std::pair<const char*, int> rows[8] = {{"FURTHEST NIGHT", save_.best}, {"BEST HAUL", save_.bestHaul}, {"KILLED OUT THERE", save_.deaths}, {"BE THE MONSTER ROUNDS", save_.rounds}, {"ROUNDS WON", save_.wins}, {"APES TORN APART", save_.kills}, {"CONTRACTS FINISHED", save_.contracts}, {"TORN PAGES (OF 10)", (int)__builtin_popcount((unsigned)save_.notes)}};
        for (int i = 0; i < 8; ++i) { hobsText(b, -0.62f, 0.21f - i * 0.087f, 0.038f, rows[i].first, white, 1); hobsText(b, 0.55f, 0.21f - i * 0.087f, 0.038f, std::to_string(rows[i].second), amber); }
    }
    // the beams from the hands
    for (int k = 0; k < 2; ++k) {
        if (!hobs_.hit[k] || hobs_.depth[k] >= kR - 0.02f) continue;
        const vec3 p = hobsPoint(hobs_.u[k], hobs_.v[k], 0.02f);
        b.cyl(hobs_.tip[k], p, 0.0022f, 0.0012f, 5, Glow(glm::mix(cyan, vec3(1), 0.4f), 2.5f), false);
        b.sphere(p, vec3(0.008f), Glow(cyan, 4), 4, 6);
    }
}

// Yourself, small, floating beside the choices.
void Game::hobsPicture(SceneFrame& s, Builder& b) {
    if (!hobs_.open || hobs_.page != HOBS_AVATAR || hobs_.t < hobs_.boot) return;
    const float S = 0.42f, yaw = hobs_.yaw + 3.14159f + std::sin(time_ * 0.6f) * 0.9f;
    const vec3 f(std::sin(yaw), 0, std::cos(yaw)), l(std::cos(yaw), 0, -std::sin(yaw)), at = hobsPoint(-0.68f, -0.30f, 0.16f);
    const Rig& rig = Rig::get(MODEL_PLAYER);
    RigInput r;
    r.scale = S;
    r.yaw = yaw;
    r.lean = 0.1f;
    r.eye = at + f * (0.2f * S) + Y * (rig.eyeHeight() * S);
    r.headRot = lookRot(f);
    for (int h = 0; h < 2; ++h) { r.hand[h] = at + l * ((h ? -0.34f : 0.34f) * S) + f * (0.25f * S) + Y * (0.11f * S); r.handBasis[h] = basisFT(f, l * (h ? 1.0f : -1.0f), h); }
    RigPose p;
    rig.pose(r, p);
    CharDraw c;
    rig.skin(p, c, PART_ALL);
    c.skin = save_.fur;
    c.glow = 1;
    c.room = -1;
    c.inMirror = false;
    s.chars.push_back(c);
    if (save_.hat) { auto q = b.with(rig.hatFrame(p)); drawHat(b, save_.hat, time_); }
    if (save_.badge) { auto q = b.with(rig.badgeFrame(p)); drawBadge(b); }
    b.torus(at + Y * 0.005f, Y, 0.17f, 0.006f, 30, 5, Glow(cyan, 2.5f));
}

// The watch: the only thing on your wrist in the H.O.B.S. room, and how you call the screen up anywhere it is safe.
void Game::watch(Builder& b) {
    if (!in_.hands[0].active) return;
    const glm::mat3 h = basisFromGrip(in_.hands[0].rot, 0);
    const vec3 up = h[2], n = h[1], rt = glm::cross(up, n), p = watchPos();
    const float pulse = 0.5f + 0.5f * std::sin(time_ * 4);
    {
        const glm::mat4 fr(glm::vec4(rt, 0), glm::vec4(up, 0), glm::vec4(n, 0), glm::vec4(p, 1));
        auto s = b.with(fr);
        b.cyl({0, 0, -0.016f}, {0, 0, 0.000f}, 0.040f, 0.037f, 24, Mat(M_METAL, vec3(0.5f, 0.55f, 0.65f), 0.9f, 1));
        b.box({0, 0, -0.018f}, {0.052f, 0.017f, 0.004f}, Mat(M_RUBBER, vec3(0.08f), 0, 1), 0.003f);
        b.torus({0, 0, 0.001f}, {0, 0, 1}, 0.033f, 0.0028f, 32, 5, Glow(cyan, hobs_.everOpened ? 2.0f : 1.5f + 3.0f * pulse));
        char now[8];
        std::snprintf(now, sizeof now, "%02d:%02d", (int)(time_ / 60) % 100, (int)time_ % 60);
        b.text(now, {0, 0.004f, 0.003f}, {1, 0, 0}, {0, 1, 0}, 0.014f, white, 1.2f);
        b.text("H.O.B.S", {0, -0.015f, 0.003f}, {1, 0, 0}, {0, 1, 0}, 0.0065f, cyan, 1.4f);
    }
    if (!hobs_.everOpened && hobs_.hintT > 1.5f && zone_ == Z_HUB) {   // somebody new: show them
        const vec3 q = p + Y * 0.075f, to = flatDir(in_.head, q);
        b.text("TAP ME", q, vec3(-to.z, 0, to.x), Y, 0.012f, cyan * (0.6f + 0.4f * pulse), 1.6f);
    }
}
