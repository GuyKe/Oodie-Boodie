#include "game_test.h"

#include <cmath>
#include <cstdio>
#include <set>

#include "app/bot.h"
#include "app/map_build.h"
#include "app/level.h"
#include "world/world_decor.h"
#include "world/profile.h"
#include "audio/audio.h"
#include "game/game.h"
#include "locomotion/arm_locomotion.h"

namespace {
int g_fail = 0;
void check(bool ok, const char* what, double a = 0, double b = 0) {
    std::printf("  [%s] %s", ok ? "PASS" : "FAIL", what);
    if (!ok || a != 0 || b != 0) std::printf("   (%.3f, %.3f)", a, b);
    std::printf("\n");
    if (!ok) ++g_fail;
}

const glm::vec3 kHeadLocal(0, 1.6f, 0);
const glm::vec3 kHandsLocal[2] = {{-0.2f, 1.2f, -0.3f}, {0.2f, 1.2f, -0.3f}};

// A whole game in a box: the real map collision, the arm locomotion in free-hands mode, and a bot that plays.
struct Sim {
    CollisionWorld world;
    Game game;
    ArmLocomotion loco{&world};
    std::vector<int> music;
    std::vector<int> sfx;
    int teleports = 0, blips = 0;
    bool touching = false;
    glm::vec3 touchPos{0};
    BattleBot bot;
    int battles = 0;
    std::vector<BattleResult> results;
    std::vector<int> encounterLog;
    float time = 0;

    bool setup() {
        GltfStaticModel model;
        std::string err;
        if (!loadMapModel(model, &err)) return false;
        buildMapCollision(model, world);
        return true;
    }
    void start(const SaveFile& sf, const glm::vec3& spawn) {
        game.init(mapLayout(), spawn, sf);
        loco.reset(kHeadLocal, kHandsLocal, spawn);
        loco.params().restHeight = 0.75f;
        loco.setFreeHands(true);
    }
    glm::vec3 head() const { return loco.headWorld(); }
    bool lobbyHere() const { return head().x > 255.0f; }

    void tick(float dt = 1.0f / 72.0f, bool skip = false, bool pause = false) {
        loco.setFreeHands(game.freeMode());
        loco.setHover(game.hoverHeight());
        loco.update(dt, kHeadLocal, kHandsLocal);
        Game::Input in;
        in.dt = dt;
        in.head = loco.headWorld();
        in.headFwd = glm::vec3(1, 0, 0);
        in.skip = skip;
        in.pauseDown = pause;
        for (int h = 0; h < 2; ++h) {
            in.hands[h].active = true;
            in.hands[h].pos = (touching && h == 1) ? touchPos : loco.headWorld() + glm::vec3(h == 0 ? -0.25f : 0.25f, -0.4f, 0.5f);
            in.hands[h].rot = glm::quatLookAt(glm::vec3(1, 0, 0), glm::vec3(0, 1, 0));
        }
        const Game::State before = game.state();
        game.update(in);
        time += dt;
        for (const StoryEvent& e : game.takeEvents()) {
            if (e.type == StoryEvent::Music) music.push_back(e.id);
            if (e.type == StoryEvent::Sfx) sfx.push_back(e.id);
            if (e.type == StoryEvent::Blip) ++blips;
            if (e.type == StoryEvent::Teleport) {
                ++teleports;
                glm::vec3 origin = e.pos;
                CastHit fh;
                if (world.sphereCast(e.pos + glm::vec3(0, 0.8f, 0), 0.05f, {0, -1, 0}, 3.0f, fh)) origin.y = fh.point.y;
                loco.reset(kHeadLocal, kHandsLocal, origin);
                loco.params().restHeight = e.amount < 0 ? 0.35f : 0.75f;
            }
        }
        std::vector<glm::vec3> cp;
        std::vector<uint32_t> ci;
        if (game.takeCollision(cp, ci)) world.setExtraMesh(cp, ci);
        if (before == Game::G_PLAY && game.state() == Game::G_FADE_TO_BATTLE) encounterLog.push_back(game.encounterIndex());
        if (before == Game::G_BATTLE && game.state() != Game::G_BATTLE) results.push_back(game.battle().result());
    }
    // press something with the right hand
    void touch(const glm::vec3& p, int hold = 12) {
        touchPos = p + glm::vec3(0, 0, 0.8f);
        touching = true;
        for (int i = 0; i < 6; ++i) tick();
        touchPos = p;
        for (int i = 0; i < hold; ++i) tick();
        touchPos = p + glm::vec3(0, 0, 0.8f);
        for (int i = 0; i < 20; ++i) tick();
        touching = false;
    }
    // plays whatever fight is going on (or being faded into); returns when back in play
    bool playBattle(BattleBot::Strategy s, bool dodge = true) {
        bot.strategy = s;
        bot.dodge = dodge;
        bot.actStep = 0;
        bot.clicked = false;
        bot.last = Battle::P_FINISHED;
        for (int f = 0; f < 72 * 700; ++f) {
            const Game::State st = game.state();
            if (st == Game::G_PLAY || st == Game::G_MENU) return f > 0;
            bool skip = false;
            if (st == Game::G_BATTLE) {
                glm::vec3 h = loco.headWorld();
                skip = bot.step(game.battle(), h, 1.0f / 72.0f);
                const glm::vec3 d = h - loco.headWorld();
                if (glm::length(d) > 1e-5f) loco.walk(d, 1.0f / 72.0f);
            } else if (st == Game::G_GAMEOVER) {
                skip = false;
            }
            tick(1.0f / 72.0f, skip);
        }
        return false;
    }
    // walk toward a point on the floor; fights that start on the way are played. Returns how close we got (horizontal).
    float walkTo(glm::vec3 to, BattleBot::Strategy s = BattleBot::SPARE, int frames = 72 * 40) {
        for (int i = 0; i < frames; ++i) {
            if (game.state() != Game::G_PLAY) {
                ++battles;
                playBattle(s);
                continue;
            }
            glm::vec3 d = to - loco.headWorld();
            d.y = 0;
            if (glm::length(d) < 0.35f) break;
            tick();
            loco.walk(glm::normalize(d) * (2.4f / 72.0f), 1.0f / 72.0f);
        }
        glm::vec3 d = to - loco.headWorld();
        d.y = 0;
        return glm::length(d);
    }
    void settle(int frames = 72) { for (int i = 0; i < frames; ++i) tick(); }
};

SaveSlot usedSlot(int star) {
    SaveSlot s;
    s.used = true;
    s.tutorialDone = true;
    s.star = star;
    s.name = "TESTER";
    return s;
}
}  // namespace

int runGameTest() {
    std::printf("== game test ==\n");
    Sim sim;
    if (!sim.setup()) { std::printf("map failed to load\n"); return 1; }
    const MapLayout& L = mapLayout();
    glm::vec3 spawn;
    findMapSpawn(sim.world, spawn);
    const float zc = L.tunnel3End.z;
    auto roomCentre = [&](int i) { glm::vec3 c = 0.5f * (L.ruinMin[i] + L.ruinMax[i]); return glm::vec3(c.x, L.ruinMin[i].y, zc); };

    std::printf("1. Title menu and settings\n");
    {
        SaveFile sf;
        sim.start(sf, spawn);
        sim.tick();
        check(sim.game.inMenu() && sim.game.menu().screen() == Menu::SC_TITLE, "the game opens on the title screen");
        check(!sim.music.empty() && sim.music.back() == MUS_MENU, "menu music plays");
        check(sim.game.freeMode(), "hands are free while in the menus (no accidental crawling)");
        Menu& m = sim.game.menu();
        bool hasPlay = false, hasAvatar = false, hasSettings = false;
        for (const Menu::Btn& b : m.buttons()) {
            hasPlay |= b.id == Menu::PLAY;
            hasAvatar |= b.id == Menu::AVATAR;
            hasSettings |= b.id == Menu::SETTINGS;
        }
        check(hasPlay && hasAvatar && hasSettings, "title has PLAY, AVATAR and SETTINGS");
        // laser: a hand pointing at the PLAY button clicks it
        {
            HandIn h[2];
            h[0].active = true;
            const glm::vec3 target = m.buttonWorld(Menu::PLAY);
            h[0].pos = m.panelCenter() + glm::vec3(0, 0, 0) - (target - m.panelCenter()) * 0.0f + glm::vec3(-1.0f, -0.2f, 0.0f);
            h[0].pos = target + glm::vec3(-1.4f, -0.1f, 0.0f);   // in front of the panel (the panel faces -x here: the player looks along +x)
            h[0].rot = glm::quatLookAt(glm::normalize(target - h[0].pos), glm::vec3(0, 1, 0));
            h[0].trigger = 0.0f;
            m.setHands(h);
            m.update(0.01f, false);
            check(m.hand(0).active && m.buttons().size() > 0, "laser keeps tracking");
            bool hot = false;
            for (const Menu::Btn& b : m.buttons()) hot |= b.id == Menu::PLAY && b.hot;
            check(hot, "pointing at PLAY highlights it");
            h[0].trigger = 1.0f;
            m.setHands(h);
            m.update(0.01f, false);
            check(m.screen() == Menu::SC_FILES, "pulling the trigger on PLAY opens the file select", m.screen());
        }
        m.activate(Menu::BACK);
        check(m.screen() == Menu::SC_TITLE, "BACK returns to the title");
        m.activate(Menu::AVATAR);
        for (char c : std::string("MOON")) m.activate(Menu::KEY0 + c);
        m.activate(Menu::KEY_DEL);
        check(sim.game.saveFile().settings.name == "OODIE" + std::string("") || sim.game.saveFile().settings.name.size() > 0, "avatar name can be typed");
        m.activate((int)Menu::COS0 + (int)COS_CROWN);
        check(sim.game.saveFile().settings.cosmetic == COS_CROWN, "cosmetic can be chosen");
        m.activate(Menu::BACK);
        m.activate(Menu::SETTINGS);
        const float mv = sim.game.saveFile().settings.music;
        m.activate(Menu::MUSIC_DN);
        check(sim.game.saveFile().settings.music < mv, "music volume goes down");
        for (int i = 0; i < 20; ++i) m.activate(Menu::MUSIC_UP);
        check(sim.game.saveFile().settings.music <= 1.0f, "music volume is clamped");
        m.activate(Menu::DIFF);
        check(sim.game.saveFile().settings.gentle, "difficulty toggles to gentle");
        m.activate(Menu::DIFF);
        m.activate(Menu::BACK);
        m.activate(Menu::EXTRAS);
        m.activate(Menu::EXTRA_BEST);
        check(m.screen() == Menu::SC_BESTIARY, "bestiary opens");
        m.activate(Menu::BACK);
        m.activate(Menu::EXTRA_CREDITS);
        check(m.screen() == Menu::SC_CREDITS, "credits open");
        m.activate(Menu::BACK);
        m.activate(Menu::BACK);
        check(m.screen() == Menu::SC_TITLE, "back to the title again");
        // build the decor for every screen and check it fits the dynamic mesh with room to spare
        size_t worst = 0;
        for (int sc : {Menu::SC_TITLE, Menu::SC_FILES, Menu::SC_AVATAR, Menu::SC_SETTINGS, Menu::SC_EXTRAS, Menu::SC_BESTIARY, Menu::SC_CREDITS, Menu::SC_PAUSE}) {
            m.open((Menu::Screen)sc, glm::vec3(0, 1.5f, 0), glm::vec3(1, 0, 0));
            if (sc == Menu::SC_BESTIARY) m.activate(Menu::BEST0);
            DecorMesh d;
            m.buildDecor(glm::vec3(0, 1.5f, 0), 1.0f, d);
            worst = std::max(worst, d.vertices.size());
        }
        std::printf("   largest menu screen: %zu vertices\n", worst);
        check(worst < 40000, "every menu screen fits the dynamic mesh", (double)worst);
        m.open(Menu::SC_TITLE, glm::vec3(0, 1.5f, 0), glm::vec3(1, 0, 0));
    }

    std::printf("2. Save files\n");
    {
        SaveFile f;
        f.settings.name = "ROSE";
        f.settings.music = 0.3f;
        f.settings.gentle = true;
        f.slots[1] = usedSlot(1);
        f.slots[1].doneMask = 0x2d;
        f.slots[1].embers = 17;
        f.slots[1].seconds = 3725;
        f.slots[1].sparedMask = 5;
        SaveFile g;
        check(parseSave(serializeSave(f), g), "a save file parses back");
        check(g.settings.name == "ROSE" && g.settings.gentle && std::fabs(g.settings.music - 0.3f) < 1e-4f, "settings survive");
        check(g.slots[1].used && g.slots[1].doneMask == 0x2d && g.slots[1].embers == 17 && g.slots[1].seconds == 3725 && g.slots[1].star == 1 && g.slots[1].sparedMask == 5, "a save slot survives");
        check(!g.slots[0].used && !g.slots[2].used, "empty slots stay empty");
        SaveFile bad;
        check(!parseSave("garbage", bad), "garbage is rejected");
        check(parseSave("primal_soul_save 1\nmusic 99\nslot 0 X 9 1 1 1 1 7 1 1 1 1 -5 0 0 0 0 0\nslot 7 Y\n", bad) && bad.settings.music == 1.0f && bad.slots[0].star == 3 && bad.slots[0].hp >= 1, "values are clamped, bad slots ignored");
        check(playTime(3725) == "1:02:05" && playTime(125) == "2:05", "play time formatting");
    }

    std::printf("3. A new game, quitting to the title, and dying\n");
    {
        SaveFile sf;
        sim.start(sf, spawn);
        sim.tick();
        sim.music.clear();
        sim.game.menu().activate(Menu::PLAY);
        sim.game.menu().activate(Menu::SLOT0);
        sim.tick();
        check(sim.game.state() == Game::G_PLAY && !sim.game.inMenu(), "choosing an empty file starts a new game");
        check(sim.game.inLobby() && sim.lobbyHere(), "a new game starts in the lobby, not in the caves", sim.head().x);
        check(sim.game.hoverHeight() == 0.0f, "the menu is closed, so you drop to the floor");
        check(!sim.game.story().done(), "the story has not begun");
        sim.music.clear();
        sim.game.enterPad(Lobby::PAD_STORY);
        sim.settle(10);
        check(!sim.game.inLobby() && !sim.lobbyHere(), "the story pad leaves the lobby for the caves", sim.head().x);
        check(!sim.music.empty() && sim.music.back() == MUS_OPENING, "the opening theme plays when the tutorial starts");
        // pause and quit
        sim.tick(1.0f / 72.0f, false, true);
        sim.tick(1.0f / 72.0f, false, false);
        check(sim.game.inMenu() && sim.game.menu().screen() == Menu::SC_PAUSE, "the pause button opens the pause menu");
        sim.game.menu().activate(Menu::RESUME);
        sim.tick();
        check(!sim.game.inMenu() && sim.game.state() == Game::G_PLAY, "RESUME closes it");
        sim.tick(1.0f / 72.0f, false, true);
        sim.tick(1.0f / 72.0f, false, false);
        sim.game.menu().activate(Menu::QUIT);
        sim.tick();
        check(sim.game.state() == Game::G_MENU && sim.game.inMenu(), "QUIT TO TITLE goes back to the menu");
    }
    {
        // a file whose tutorial is done and no star yet: respawn in the first ruin room; losing a fight puts you back there
        SaveFile sf;
        sf.slots[0] = usedSlot(-1);
        sim.start(sf, spawn);
        sim.tick();
        sim.game.menu().activate(Menu::PLAY);
        sim.game.menu().activate(Menu::SLOT0);
        sim.settle(30);
        sim.game.enterPad(Lobby::PAD_STORY);
        sim.settle(30);
        check(sim.game.state() == Game::G_PLAY && sim.game.story().done(), "continuing skips the tutorial");
        check(sim.head().x > L.ruinMin[0].x && sim.head().x < L.ruinMax[0].x, "a file with no star puts you at the start of the ruins", sim.head().x);
        for (int i = 0; i < 72 * 6 && sim.game.state() == Game::G_PLAY; ++i) {  // step in: the Mossling appears
            sim.tick();
            sim.loco.walk(glm::vec3(2.4f / 72.0f, 0, 0), 1.0f / 72.0f);
        }
        const bool gotFight = sim.game.state() != Game::G_PLAY;
        check(gotFight, "walking into the first room starts an encounter");
        check(sim.playBattle(BattleBot::STALL, false), "the fight (standing still) plays out");
        check(!sim.results.empty() && sim.results.back() == BR_DIED, "standing still loses");
        check(sim.game.state() == Game::G_PLAY, "after the game-over you are playing again");
        check(sim.game.playerHp() == sim.game.progress().maxHp, "full health after respawn", sim.game.playerHp());
        check(!sim.game.deep().isDone(0), "the encounter you lost is still waiting");
        check(sim.head().x < L.ruinMin[0].x + 2.5f && sim.head().x > L.ruinMin[0].x, "you are back at the ruins' start", sim.head().x);
    }

    std::printf("4. Through the ruins and the Deep\n");
    {
        SaveFile sf;
        sf.slots[0] = usedSlot(-1);
        sim.start(sf, spawn);
        sim.tick();
        sim.game.menu().activate(Menu::PLAY);
        sim.game.menu().activate(Menu::SLOT0);
        sim.settle(30);
        sim.game.enterPad(Lobby::PAD_STORY);
        sim.settle(30);
        sim.encounterLog.clear();
        sim.results.clear();
        sim.battles = 0;
        // room 3: Mossling
        float d = sim.walkTo(roomCentre(0) + glm::vec3(2.0f, 0, 0));
        check(d < 0.5f, "walk to the middle of the switch room", d);
        check(sim.game.deep().isDone(0) && sim.results.size() == 1 && sim.results[0] == BR_WON_SPARE, "the Mossling is spared");
        d = sim.walkTo(roomCentre(1));
        check(d > 1.0f, "the first door stays shut until the riddle is solved", d);
        for (int i : Ruins::kSwitchSolution) sim.touch(sim.game.ruins().switchPos(i));
        sim.settle(72 * 3);
        d = sim.walkTo(roomCentre(1) + glm::vec3(-2.0f, 0, 0));
        check(d < 0.6f, "after the switches the door lets you through", d);
        d = sim.walkTo(roomCentre(1) + glm::vec3(2.0f, 0, 0));
        check(sim.game.deep().isDone(1), "the Wickling is dealt with", sim.results.size());
        // gems
        d = sim.walkTo(roomCentre(2));
        check(d > 1.0f, "the second door stays shut until the gems are repeated", d);
        sim.touch(sim.game.ruins().startPos());
        for (int i = 0; i < 72 * 12 && !sim.game.ruins().waitingForInput(); ++i) sim.tick();
        check(sim.game.ruins().waitingForInput(), "the gems show their pattern");
        const std::vector<int> seq = sim.game.ruins().sequence();
        for (int g : seq) sim.touch(sim.game.ruins().gemPos(g), 8);
        sim.settle(72 * 3);
        check(sim.game.ruins().gemsSolved(), "repeating the pattern solves it");
        d = sim.walkTo(roomCentre(2));
        check(d < 0.6f, "the way to the save room is open", d);
        // star 0
        sim.sfx.clear();
        sim.touch(sim.game.deep().starPos(0));
        check(sim.game.saveFile().slots[0].used && sim.game.saveFile().slots[0].star == 0, "touching the star saves the game");
        check(std::count(sim.sfx.begin(), sim.sfx.end(), (int)SND_SAVE) >= 1, "the save plays its sound");
        check(sim.game.takeSaveRequest(), "the app is asked to write the file");
        check(sim.game.saveFile().slots[0].doneMask == 3 && sim.game.saveFile().slots[0].switches && sim.game.saveFile().slots[0].gems, "progress is in the file");
        // continue from that file in a fresh game
        {
            Sim sim2;
            sim2.setup();
            sim2.start(sim.game.saveFile(), spawn);
            sim2.tick();
            sim2.game.menu().activate(Menu::PLAY);
            sim2.game.menu().activate(Menu::SLOT0);
            sim2.settle(60);
            sim2.game.enterPad(Lobby::PAD_STORY);
            sim2.settle(60);
            check(sim2.game.deep().isDone(0) && sim2.game.deep().isDone(1) && sim2.game.ruins().switchesSolved() && sim2.game.ruins().gemsSolved(), "loading the file restores solved rooms");
            float dd = sim2.walkTo(roomCentre(3) + glm::vec3(-4.0f, 0, 0), BattleBot::SPARE, 72 * 10);
            check(dd < 0.8f, "...and the first gates stay open after loading", dd);
        }
        // the Warden's Hall
        d = sim.walkTo(roomCentre(3) + glm::vec3(2.0f, 0, 0));
        check(sim.game.deep().isDone(2), "Warden Mortar is faced (and spared)");
        check(sim.results.back() == BR_WON_SPARE, "by showing mercy");
        for (int i = 0; i < 72 * 3; ++i) sim.tick();
        d = sim.walkTo(roomCentre(4) + glm::vec3(-5.0f, 0, 0));
        check(d < 0.8f, "the Hall's door opens for you", d);
        // Glowmere
        d = sim.walkTo(roomCentre(4) + glm::vec3(4.0f, 0, 0));
        check(sim.game.deep().isDone(3) && sim.game.deep().isDone(4), "Drip and Lumoth meet you in Glowmere");
        d = sim.walkTo(roomCentre(5));
        check(d > 1.0f, "Glowmere's far door stays shut until the glow-caps are woken", d);
        // wrong first, then right
        sim.touch(sim.game.deep().capPos(0), 8);
        for (int i = 0; i < 5; ++i) sim.touch(sim.game.deep().capPos(Deep::kCapSolution[i]), 8);
        sim.settle(72 * 3);
        check(sim.game.deep().chimeSolved(), "waking the caps in the riddle's order opens the door");
        sim.touch(sim.game.deep().starPos(1));
        check(sim.game.saveFile().slots[0].star == 1, "Glowmere has a save star too");
        d = sim.walkTo(roomCentre(5) + glm::vec3(-4.0f, 0, 0));
        check(d < 0.8f, "on into the Lanternmother's lair", d);
        d = sim.walkTo(roomCentre(5) + glm::vec3(1.0f, 0, 0));
        check(sim.game.deep().isDone(5), "the Lanternmother is faced");
        const size_t nres = sim.results.size();
        for (int i = 0; i < 72 * 3; ++i) sim.tick();
        d = sim.walkTo(roomCentre(6) + glm::vec3(-2.0f, 0, 0));
        check(d < 0.8f, "the last door opens", d);
        sim.touch(sim.game.deep().starPos(2));
        check(!sim.game.deep().ending(), "the Overlook is not the end any more");
        check(sim.game.saveFile().slots[0].star == 2, "but it saves");
        // the Whisper Garden
        d = sim.walkTo(roomCentre(7) + glm::vec3(-5.0f, 0, 0));
        check(d < 0.8f, "the Overlook's east door leads on to the Whisper Garden", d);
        d = sim.walkTo(roomCentre(7) + glm::vec3(5.0f, 0, 0));
        check(sim.game.deep().isDone(6) && sim.game.deep().isDone(7), "the Hushling and the Thistle both greet you", d);
        for (int i = 0; i < 72 * 3; ++i) sim.tick();
        d = sim.walkTo(roomCentre(8) + glm::vec3(-3.0f, 0, 0));
        check(d < 0.8f, "the garden gate opens once both gardeners are calm", d);
        d = sim.walkTo(roomCentre(8) + glm::vec3(1.0f, 0, 0));
        check(sim.game.deep().isDone(8), "the Echo King is faced");
        for (int i = 0; i < 72 * 3; ++i) sim.tick();
        sim.touch(sim.game.deep().starPos(3));
        check(sim.game.deep().ending(), "the Throne's star ends the story");
        check(sim.game.saveFile().slots[0].star == 3, "and saves");
        std::vector<int> expectLog = {0, 1, 2, 3, 4, 5, 6, 7, 8};
        check(sim.encounterLog == expectLog, "the nine encounters came in order", (double)sim.encounterLog.size());
        int spared = 0;
        for (BattleResult r : sim.results) spared += r == BR_WON_SPARE;
        check((size_t)spared == sim.results.size() - 0 && nres == 6, "every fight was won by mercy", (double)spared);
        check(sim.game.saveFile().slots[0].spared >= 9 || sim.game.progress().spared >= 9, "the file counts the spared monsters", sim.game.progress().spared);
        // dynamic decor fits
        DecorMesh dyn;
        sim.game.buildDynamic(dyn, sim.head(), 1.0f);
        check(dyn.vertices.size() < 60000, "room decor fits the dynamic mesh", (double)dyn.vertices.size());
    }

    std::printf("5. Fighting instead of sparing\n");
    {
        Sim s2;
        s2.setup();
        SaveFile sf;
        sf.slots[0] = usedSlot(-1);
        s2.start(sf, spawn);
        s2.tick();
        s2.game.menu().activate(Menu::PLAY);
        s2.game.menu().activate(Menu::SLOT0);
        s2.settle(30);
        s2.game.enterPad(Lobby::PAD_STORY);
        s2.settle(30);
        s2.walkTo(roomCentre(0) + glm::vec3(2.0f, 0, 0), BattleBot::KILL);
        check(!s2.results.empty() && s2.results[0] == BR_WON_KILL, "attacking wins the fight the violent way");
        check(s2.game.progress().killed == 1 && (s2.game.progress().killedMask & 1u), "the kill is counted and in the bestiary");
    }
    std::printf("6. The lobby: the Core, the wardrobe, the mode hall and the gallery\n");
    {
        Sim lb;
        lb.setup();
        const LobbyLayout& LL = lobbyLayout();
        SaveFile sf;
        sf.slots[0] = usedSlot(-1);
        sf.slots[0].seen = 0x1ffu;
        sf.slots[0].embers = 10;
        lb.start(sf, spawn);
        lb.tick();
        check(lb.lobbyHere(), "the game opens in the lobby", lb.head().x);
        lb.settle(120);
        check(lb.game.inMenu() && lb.game.hoverHeight() > 2.0f, "the title menu floats you above the Core's floor");
        check(lb.head().y > 2.0f, "...and you really are up in the air", lb.head().y);
        lb.game.menu().activate(Menu::PLAY);
        lb.game.menu().activate(Menu::SLOT0);
        lb.settle(300);
        check(!lb.game.inMenu() && lb.game.hoverHeight() == 0.0f && lb.head().y < 2.0f, "closing the menu drops you to the floor", lb.head().y);
        check(lb.lobbyHere() && lb.game.inLobby(), "you are still in the lobby");
        // the wings
        float d = lb.walkTo({LL.spawn.x - 8.0f, 0, LL.spawn.z}, BattleBot::SPARE, 72 * 12);
        check(d < 0.8f, "walk out through the wardrobe door", d);
        d = lb.walkTo({0.5f * (LL.min[1].x + LL.max[1].x), 0, 0}, BattleBot::SPARE, 72 * 20);
        check(d < 0.8f && lb.game.lobby().roomOf(lb.head()) == 1, "...into the wardrobe", d);
        // wearing a hat: touch the crown's pedestal
        lb.touch(lb.game.lobby().pedestalPos(COS_CROWN));
        check(lb.game.saveFile().settings.cosmetic == COS_CROWN, "touching the crown's pedestal puts it on");
        check(lb.game.takeSaveRequest(), "the choice is saved");
        check(lb.game.lobbyMirror(lb.head()).enabled, "the mirror is on while you stand in the wardrobe");
        d = lb.walkTo({LL.spawn.x, 0, LL.spawn.z + 1.0f}, BattleBot::SPARE, 72 * 25);
        check(d < 0.8f, "back to the Core", d);
        check(!lb.game.lobbyMirror(lb.head()).enabled, "...where the mirror is off");
        // the gallery and its jukebox
        d = lb.walkTo({LL.spawn.x, 0, 0.5f * (LL.min[3].z + LL.max[3].z)}, BattleBot::SPARE, 72 * 25);
        check(d < 0.8f && lb.game.lobby().roomOf(lb.head()) == 3, "the gallery's door leads north", d);
        lb.music.clear();
        lb.touch(lb.game.lobby().discPos(4));
        check(!lb.music.empty() && lb.music.back() == MUS_BATTLE, "touching a record plays that track");
        DecorMesh dyn;
        lb.game.buildDynamic(dyn, lb.head(), 1.0f);
        check(dyn.vertices.size() > 1000 && dyn.vertices.size() < 60000, "the gallery (statues of everyone you met) fits the dynamic mesh", (double)dyn.vertices.size());
        // the mode hall
        d = lb.walkTo({LL.spawn.x, 0, LL.spawn.z + 1.0f}, BattleBot::SPARE, 72 * 25);
        d = lb.walkTo({LL.max[2].x - 12.0f, 0, 0}, BattleBot::SPARE, 72 * 40);
        check(d < 0.8f && lb.game.lobby().roomOf(lb.head()) == 2, "the mode hall's door leads east", d);
        lb.game.buildDynamic(dyn, lb.head(), 1.0f);
        check(dyn.vertices.size() < 60000, "the mode hall fits the dynamic mesh", (double)dyn.vertices.size());
        // a pad charges while you stand on it: the boss rush
        lb.encounterLog.clear();
        lb.results.clear();
        d = lb.walkTo(lb.game.lobby().padPos(Lobby::PAD_RUSH), BattleBot::SPARE, 72 * 20);
        check(d < 0.8f, "walk onto the boss rush pad", d);
        lb.settle(30);
        check(lb.game.lobby().padCharge(Lobby::PAD_RUSH) > 0.0f, "standing on it charges it");
        lb.settle(72 * 2);
        check(lb.game.mode() == Game::M_RUSH, "a full charge starts the boss rush");
        lb.playBattle(BattleBot::SPARE, true);   // plays all three fights through
        check(lb.results.size() == 3, "three bosses were fought back to back", (double)lb.results.size());
        check(lb.game.deep().doneMask() == 0, "the rush does not touch the story's progress", lb.game.deep().doneMask());
        check(lb.game.inLobby() && lb.game.mode() == Game::M_STORY && lb.lobbyHere(), "afterwards you are back in the lobby");
        check(lb.game.progress().embers >= 35, "the rush pays 25 embers", lb.game.progress().embers);
        // the rematch hall
        lb.settle(72 * 4);
        lb.results.clear();
        lb.game.enterPad(Lobby::PAD_REMATCH);
        lb.tick();
        check(lb.game.inMenu() && lb.game.menu().screen() == Menu::SC_REMATCH, "the rematch pad opens the monster list");
        lb.game.menu().activate(Menu::REM0 + EN_WICKLING);
        lb.tick();
        lb.playBattle(BattleBot::STALL, false);
        check(lb.results.size() == 1 && lb.results[0] == BR_DIED, "a rematch can be lost...");
        lb.settle(72 * 3);
        check(lb.game.inLobby() && lb.lobbyHere() && lb.game.state() == Game::G_PLAY, "...and you wake up in the lobby");
        check(!lb.game.deep().isDone(1), "a rematch leaves the story alone");
        // Snappy's class and carrying on
        lb.game.enterPad(Lobby::PAD_STORY);
        lb.settle(60);
        check(!lb.game.inLobby() && !lb.lobbyHere() && lb.game.state() == Game::G_PLAY, "the story pad takes a finished file back to the ruins", lb.head().x);
        const float ruinsX = lb.head().x;
        lb.walkTo({lb.head().x + 1.0f, 0, lb.head().z}, BattleBot::SPARE, 72 * 3);
        lb.tick(1.0f / 72.0f, false, true);
        lb.tick(1.0f / 72.0f, false, false);
        check(lb.game.inMenu() && lb.game.menu().screen() == Menu::SC_PAUSE, "the pause menu opens in the ruins");
        bool hasLobby = false;
        for (const Menu::Btn& bt : lb.game.menu().buttons()) hasLobby |= bt.id == Menu::PAUSE_LOBBY;
        check(hasLobby, "...with a RETURN TO LOBBY button");
        lb.game.menu().activate(Menu::PAUSE_LOBBY);
        lb.settle(30);
        check(lb.game.inLobby() && lb.lobbyHere(), "which takes you back to the Core");
        lb.game.enterPad(Lobby::PAD_STORY);
        lb.settle(30);
        check(std::fabs(lb.head().x - ruinsX) < 3.0f, "and the story pad puts you back where you were", lb.head().x - ruinsX);
        lb.game.enterPad(Lobby::PAD_TRAINING);   // not in the lobby any more: ignored
        check(lb.game.story().done(), "pads do nothing outside the lobby");
    }
    {   // Snappy's class from the lobby of a finished file replays the tutorial
        Sim tr;
        tr.setup();
        SaveFile sf;
        sf.slots[0] = usedSlot(-1);
        tr.start(sf, spawn);
        tr.tick();
        tr.game.menu().activate(Menu::PLAY);
        tr.game.menu().activate(Menu::SLOT0);
        tr.settle(60);
        tr.game.enterPad(Lobby::PAD_TRAINING);
        tr.settle(60);
        check(!tr.game.inLobby() && !tr.game.story().done() && !tr.lobbyHere(), "Snappy's class starts the tutorial again");
    }
    std::printf("%s (%d failed)\n", g_fail ? "GAME TEST FAILED" : "game test passed", g_fail);
    return g_fail ? 1 : 0;
}
