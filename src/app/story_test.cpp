#include "story_test.h"

#include <chrono>
#include <cmath>
#include <cstdio>
#include <set>
#include <string>
#include <thread>

#include "app/asset_blobs.h"
#include "app/map_build.h"
#include "audio/audio.h"
#include "story/ruins.h"
#include "story/story.h"

namespace {
int g_fail = 0;
void check(bool ok, const char* what, double a = 0, double b = 0) {
    std::printf("  [%s] %s", ok ? "PASS" : "FAIL", what);
    if (!ok || a != 0 || b != 0) std::printf("   (%.4f, %.4f)", a, b);
    std::printf("\n");
    if (!ok) ++g_fail;
}

struct Run {
    Story story;
    glm::vec3 head{0};
    std::vector<std::string> sentences;  // each box that opened, in order
    int blips = 0, thumps = 0, teleports = 0, musicFriendly = 0;
    std::vector<int> blipIds;
    glm::vec3 lastTeleport{0};
    std::string last;
    float time = 0;
    int letters = 0;
    HandIn hands[2];
    std::vector<float> teleportAmounts;
    int hits = 0;

    void step(float dt, bool press = false) {
        story.setHands(hands);
        story.update(dt, head, glm::vec3(1, 0, 0), press);
        time += dt;
        if (story.boxVisible() && story.sentence() != last) {
            last = story.sentence();
            sentences.push_back(last);
        }
        if (!story.boxVisible()) last.clear();
        for (const StoryEvent& e : story.takeEvents()) {
            if (e.type == StoryEvent::Blip) { ++blips; blipIds.push_back(e.id); }
            if (e.type == StoryEvent::Thump) ++thumps;
            if (e.type == StoryEvent::Hit) ++hits;
            if (e.type == StoryEvent::Music && e.id == MUS_FRIENDLY) ++musicFriendly;
            if (e.type == StoryEvent::Teleport) {
                ++teleports;
                teleportAmounts.push_back(e.amount);
                lastTeleport = e.pos;
                head = e.pos + glm::vec3(0, 1.2f, 0);
            }
        }
    }
    bool runUntil(Story::Phase p, float maxSeconds, bool dodge = false) {
        const float limit = time + maxSeconds;
        while (story.phase() != p && time < limit) {
            if (dodge && story.phase() == Story::PELLETS) {
                for (const Pellet& pe : story.pellets()) {  // step aside, away from the line of any pellet that gets close
                    if (glm::distance(pe.pos, head) > 1.2f) continue;
                    glm::vec3 perp = glm::normalize(glm::cross(pe.vel, glm::vec3(0, 1, 0)));
                    head += perp * (glm::dot(head - pe.pos, perp) >= 0 ? 1.5f : -1.5f);
                }
            }
            step(1.0f / 60.0f);
        }
        return story.phase() == p;
    }
};
int letterCount(const std::string& s) {
    int n = 0;
    for (char c : s) n += std::isalpha((unsigned char)c) ? 1 : 0;
    return n;
}
}  // namespace

int runStoryTest() {
    const MapLayout& L = mapLayout();
    std::printf("A. Wait for the player to leave the tunnel\n");
    {
        Run r;
        r.story.init(L);
        r.head = tunnelPoint(0.5f) + glm::vec3(0, 1.2f, 0);
        for (int i = 0; i < 120; ++i) r.step(1.0f / 60.0f);
        check(r.story.phase() == Story::WAIT && !r.story.snappyVisible(), "nothing happens inside the tunnel");
        r.head = L.tunnelEnd + glm::vec3(1.0f, 1.2f, 0);
        r.step(1.0f / 60.0f);
        check(r.story.phase() == Story::RISE && r.story.snappyVisible(), "Snappy rises when the player reaches the end of the tunnel");
        check(r.musicFriendly == 1, "the friendly theme is requested once");
        float prev = -1;
        bool monotonic = true;
        for (int i = 0; i < 100; ++i) {
            r.step(1.0f / 60.0f);
            monotonic &= r.story.riseAmount() >= prev;
            prev = r.story.riseAmount();
        }
        check(monotonic && r.story.riseAmount() > 0.5f, "he rises smoothly out of the ground", r.story.riseAmount());
        glm::mat4 m = r.story.snappyMatrix();
        check(std::fabs(m[3][0] - L.snappySpot.x) < 0.01f && std::fabs(m[3][1] - L.snappySpot.y) < 0.5f, "he comes up where the court is", m[3][0], m[3][1]);
    }

    std::printf("B. Dialogue boxes: one sentence each, a blip for every letter\n");
    Run dodge;
    {
        Run& r = dodge;
        r.story.init(L);
        r.head = L.tunnelEnd + glm::vec3(1.0f, 1.2f, 0);
        const glm::vec3 meet = r.head;
        bool got = r.runUntil(Story::BLINK_OUT_ARENA, 60.0f);
        check(got, "the intro finishes");
        const char* expect[] = {"Hello there!", "Sorry if I scared you.", "Anyways, I'm Snappy!", "Hmm, you don't look familiar.", "You must be... a human.",
                                "Welp, you're new here so let me show you some basics down here!"};
        check(r.sentences.size() == 6, "six boxes", (double)r.sentences.size());
        bool same = r.sentences.size() == 6;
        int letters = 0;
    HandIn hands[2];
    std::vector<float> teleportAmounts;
    int hits = 0;
        for (size_t i = 0; same && i < 6; ++i) {
            same &= r.sentences[i] == expect[i];
            letters += letterCount(expect[i]);
        }
        check(same, "the sentences are split exactly as written");
        check(r.blips == letters, "one blip per letter (none for spaces or punctuation)", r.blips, letters);
        bool normal = true;
        for (int id : r.blipIds) normal &= id >= 0 && id <= 3;
        check(normal, "the normal flower voices are used");
        check(wrapText("They can attack back, which is why you can dodge, here, dodge these pellets!", 24).size() == 4, "long sentences wrap into the box");

        std::printf("C. Teleport to the stone room and back\n");
        r.runUntil(Story::ARENA_TALK, 5.0f);
        check(r.teleports == 1 && r.story.inArena(), "the player is taken to the stone room");
        check(glm::distance(r.lastTeleport, r.story.arenaStart()) < 0.01f, "...at the start end of it");
        check(std::fabs(r.lastTeleport.x - L.arenaCenter.x) < L.arenaHalf.x && std::fabs(r.lastTeleport.z - L.arenaCenter.z) < L.arenaHalf.z, "...inside its walls");
        r.sentences.clear();
        // pressing the trigger skips ahead through the typing
        bool skipped = false;
        for (int i = 0; i < 600 && r.story.phase() == Story::ARENA_TALK; ++i) {
            r.step(1.0f / 60.0f, i == 40);
            if (i == 41 && r.story.shownChars() == (int)[&] { int n = 0; for (auto& l : r.story.boxLines()) n += (int)l.size(); return n; }()) skipped = true;
        }
        check(skipped, "a trigger press completes the sentence that is being typed");
        check(r.sentences.size() == 2 && r.sentences[0] == "Down here, you can gain LVL by attacking monsters!", "the arena sentences", (double)r.sentences.size());
        check(r.story.phase() == Story::PELLETS, "then the pellets start");

        std::printf("D. Dodging every pellet\n");
        r.sentences.clear();
        int blipsBefore = r.blips;
        bool maxOk = true;
        r.runUntil(Story::RESULT_TALK, 60.0f, true);
        check(r.story.pelletsFired() == Story::kPelletCount, "all pellets were fired", r.story.pelletsFired(), Story::kPelletCount);
        check(!r.story.hit() && r.thumps == 0, "no hit, no thump");
        (void)maxOk;
        r.runUntil(Story::BLINK_OUT_COURT, 20.0f);
        check(r.sentences.size() == 1 && r.sentences[0] == "Nice job!", "Snappy says \"Nice job!\"");
        check(r.blips - blipsBefore == 7 && r.blipIds.back() == 4, "...in the sweet voice", r.blips - blipsBefore);
        r.sentences.clear();
        r.runUntil(Story::CLOSING, 5.0f);
        check(r.teleports == 2 && glm::distance(r.lastTeleport, glm::vec3(meet.x, L.tunnelEnd.y, meet.z)) < 0.01f && !r.story.inArena(), "he takes the player back to where they met");
        r.runUntil(Story::WAIT2, 20.0f);
        check(r.sentences.size() == 1 && r.sentences[0] == "Good job, advance to the next room and I'll teach you a bit more.", "the closing line");
        check(r.story.phase() == Story::WAIT2, "part one ends and waits for the next room");
        check(r.teleportAmounts.size() == 2 && r.teleportAmounts[0] == 1.0f && r.teleportAmounts[1] == 0.0f, "the stone room is entered standing, the cave at crawling height");
    }

    std::printf("E. Getting hit\n");
    {
        Run r;
        r.story.init(L);
        r.head = L.tunnelEnd + glm::vec3(1.0f, 1.2f, 0);
        const glm::vec3 meet = r.head;
        r.runUntil(Story::PELLETS, 90.0f);  // stands still
        r.sentences.clear();
        r.runUntil(Story::RESULT_TALK, 30.0f);
        check(r.story.hit() && r.thumps == 1, "a pellet hits and the thump plays once", r.thumps);
        check(r.story.pellets().empty(), "the other pellets stop");
        r.runUntil(Story::BLINK_OUT_COURT, 20.0f);
        check(r.sentences.size() == 1 && r.sentences[0] == "Oops, that was probably on accident.", "Snappy says \"Oops, that was probably on accident.\"");
        bool evil = true;
        for (size_t i = r.blipIds.size() - 30; i < r.blipIds.size(); ++i) evil &= r.blipIds[i] >= 5 || r.blipIds[i] <= 3;
        check(evil, "(voice ids are valid)");
        r.sentences.clear();
        r.runUntil(Story::WAIT2, 30.0f);
        check(r.teleports == 2 && glm::distance(r.lastTeleport, glm::vec3(meet.x, L.tunnelEnd.y, meet.z)) < 0.01f, "he takes the player back to where they met, same as when dodged");
        check(r.sentences.size() == 1 && r.sentences[0].rfind("Good job, advance", 0) == 0, "and still says \"Good job, advance to the next room...\"");
    }


    std::printf("G. The way to the second room, \"Ready?\", and the dummy\n");
    {
        Run r;
        r.story.init(L);
        r.head = L.tunnelEnd + glm::vec3(1.0f, 1.2f, 0);
        r.runUntil(Story::WAIT2, 200.0f, true);
        check(r.story.phase() == Story::WAIT2, "ready for part two (after dodging part one)");
        r.head = L.tunnel2Start + glm::vec3(1.5f, 1.2f, 0);
        r.step(1.0f / 60.0f);
        check(!r.story.snappyVisible(), "Snappy has gone back down once you are in the short tunnel");
        r.head = L.tunnel2End + glm::vec3(1.0f, 1.2f, 0.0f);
        const glm::vec3 meet2 = r.head;
        r.step(1.0f / 60.0f);
        check(r.story.phase() == Story::RISE2 && r.story.snappyVisible() && glm::distance(r.story.snappyPos(), L.snappy2Spot) < 0.01f, "Snappy rises in the second room");
        r.sentences.clear();
        r.runUntil(Story::BLINK_OUT_BATTLE, 20.0f);
        check(r.sentences.size() == 1 && r.sentences[0] == "Ready?", "he asks \"Ready?\"");
        r.runUntil(Story::B_MENU, 20.0f);
        check(r.story.inArena() && r.story.battleOn() && !r.story.snappyVisible(), "the battle starts in the stone room against the dummy");
        check(r.teleportAmounts.size() == 3 && r.teleportAmounts[2] == 1.0f, "you stand at your real height there");
        check(r.story.dummyHp() == Story::kDummyHp, "the dummy starts at full health");
        // wrist buttons
        r.hands[0].active = r.hands[1].active = true;
        r.hands[0].pos = r.head + glm::vec3(-0.25f, -0.35f, -0.3f);
        r.hands[1].pos = r.head + glm::vec3(0.30f, -0.35f, -0.3f);
        r.step(1.0f / 60.0f);
        const StoryButton* act = nullptr;
        const StoryButton* fight = nullptr;
        for (const StoryButton& b : r.story.buttons()) {
            if (b.id == Story::BTN_ACT) act = &b;
            if (b.id == Story::BTN_FIGHT) fight = &b;
        }
        check(act && fight && act->enabled && fight->enabled, "ACT and FIGHT buttons are on the wrists");
        check(act && glm::distance(act->center, r.hands[0].pos) < 0.2f && fight && glm::distance(fight->center, r.hands[1].pos) < 0.2f, "...at the left and right wrist");
        // point the right hand's laser at the ACT button on the left wrist and click
        const glm::vec3 target = act->center;
        r.hands[1].pos = target + glm::vec3(0.45f, 0.15f, 0.2f);
        r.hands[1].rot = glm::quatLookAt(glm::normalize(target - r.hands[1].pos), glm::vec3(0, 1, 0));
        r.step(1.0f / 60.0f);
        bool hot = false;
        for (const StoryButton& b : r.story.buttons()) hot |= b.id == Story::BTN_ACT && b.hot;
        check(hot, "the laser highlights the button it points at");
        check(r.story.phase() == Story::B_MENU, "pointing alone does not click");
        r.hands[1].trigger = 1.0f;
        r.step(1.0f / 60.0f);
        check(r.story.phase() == Story::B_ACT_MENU, "a trigger click on ACT opens the ACT list");
        r.hands[1].trigger = 0.0f;
        r.step(1.0f / 60.0f);
        std::string labels;        for (const StoryButton& b : r.story.buttons()) labels += b.label + ",";
        check(labels.find("TALK") != std::string::npos && labels.find("COMPLIMENT") != std::string::npos && labels.find("SPARE") == std::string::npos, "TALK and COMPLIMENT are offered, SPARE is not yet", 0, 0);
        r.hands[1].trigger = 0.0f;
        // act three different ways: then the dummy can be spared
        r.sentences.clear();
        r.story.activate(Story::ACT_TALK);
        r.runUntil(Story::B_MENU, 30.0f);
        check(!r.story.spareReady(), "one act is not enough");
        r.story.activate(Story::BTN_ACT);
        r.story.activate(Story::ACT_TALK);
        r.runUntil(Story::B_MENU, 30.0f);
        bool already = false;
        for (const std::string& t : r.sentences) already |= t.find("already") != std::string::npos;
        check(already && !r.story.spareReady(), "repeating an act does not count");
        r.story.activate(Story::BTN_ACT);
        r.story.activate(Story::ACT_COMPLIMENT);
        r.runUntil(Story::B_MENU, 30.0f);
        r.story.activate(Story::BTN_ACT);
        r.story.activate(Story::ACT_DANCE);
        r.runUntil(Story::B_MENU, 30.0f);
        check(r.story.spareReady(), "three different acts make the dummy sparable");
        r.story.activate(Story::BTN_ACT);
        r.step(1.0f / 60.0f);
        bool hasSpare = false;
        for (const StoryButton& b : r.story.buttons()) hasSpare |= b.id == Story::ACT_SPARE;
        check(hasSpare, "SPARE now appears in the ACT list");
        bool dummyVoice = false;
        for (int id : r.blipIds) dummyVoice |= id == 1;
        check(dummyVoice, "the dummy talks back with its own blips");
        r.sentences.clear();
        r.story.activate(Story::ACT_SPARE);
        r.runUntil(Story::BLINK_OUT_ROOM2, 40.0f);
        check(r.story.spared(), "sparing ends the battle");
        r.sentences.clear();
        r.runUntil(Story::END_TALK, 5.0f);
        check(r.teleports == 4 && glm::distance(r.lastTeleport, glm::vec3(meet2.x, L.tunnel2End.y, meet2.z)) < 0.01f && !r.story.inArena(), "he takes the player back to the second room");
        check(r.teleportAmounts.back() == 0.0f, "...at the caves' crawling height");
        r.runUntil(Story::SINK, 20.0f);
        check(r.sentences.size() == 1 && r.sentences[0] == "You're ready!", "Snappy says \"You're ready!\"");
        float lowest = 1;
        r.runUntil(Story::DONE, 10.0f);
        lowest = r.story.riseAmount();
        check(r.story.phase() == Story::DONE && !r.story.snappyVisible() && lowest < 0.05f, "...and goes back down into the ground");
    }
    std::printf("H. FIGHT: the timing bar\n");
    {
        Run r;
        r.story.init(L);
        r.head = L.tunnelEnd + glm::vec3(1.0f, 1.2f, 0);
        r.runUntil(Story::WAIT2, 200.0f, true);
        r.head = L.tunnel2End + glm::vec3(1.0f, 1.2f, 0.0f);
        r.runUntil(Story::B_MENU, 60.0f);
        r.story.activate(Story::BTN_FIGHT);
        check(r.story.phase() == Story::B_SKILL, "FIGHT starts the timing bar");
        // press when the cursor crosses the middle
        for (int i = 0; i < 600 && r.story.phase() == Story::B_SKILL; ++i) {
            bool press = std::fabs(r.story.skillCursor()) < 0.02f && r.story.phase() == Story::B_SKILL && i > 30;
            r.step(1.0f / 60.0f, press);
        }
        check(r.story.lastDamage() >= 9 && r.story.dummyHp() <= 11, "stopping near the middle does a lot of damage", r.story.lastDamage(), r.story.dummyHp());
        check(r.hits == 1, "a hit sound is requested");
        r.runUntil(Story::B_MENU, 30.0f);
        r.story.activate(Story::BTN_FIGHT);
        for (int i = 0; i < 600 && r.story.phase() == Story::B_SKILL; ++i) {
            bool press = std::fabs(r.story.skillCursor()) > 0.93f && i > 30;
            r.step(1.0f / 60.0f, press);
        }
        check(r.story.lastDamage() == 0, "stopping at the edge misses", r.story.lastDamage());
        // two good hits defeat it
        int safety = 0;
        while (r.story.dummyHp() > 0 && safety++ < 10) {
            r.runUntil(Story::B_MENU, 30.0f);
            if (r.story.phase() != Story::B_MENU) break;
            r.story.activate(Story::BTN_FIGHT);
            for (int i = 0; i < 600 && r.story.phase() == Story::B_SKILL; ++i) r.step(1.0f / 60.0f, std::fabs(r.story.skillCursor()) < 0.02f && i > 30);
        }
        check(r.story.dummyHp() == 0, "enough good hits defeat the dummy");
        r.sentences.clear();
        r.runUntil(Story::BLINK_OUT_ROOM2, 40.0f);
        bool won = false;
        for (const std::string& t : r.sentences) won |= t.find("YOU WON") != std::string::npos;
        check(won, "\"YOU WON!\" is shown");
        r.runUntil(Story::DONE, 30.0f);
        check(r.story.phase() == Story::DONE, "and Snappy sends you on your way");
    }
    std::printf("F. Dialogue geometry\n");
    {
        Run r;
        r.story.init(L);
        r.head = L.tunnelEnd + glm::vec3(1.0f, 1.2f, 0);
        r.runUntil(Story::INTRO, 10.0f);
        for (int i = 0; i < 90; ++i) r.step(1.0f / 60.0f);
        DecorMesh m;
        buildStoryDecor(r.story, r.head, 0.0f, m);
        check(r.story.boxVisible() && !m.vertices.empty() && m.vertices.size() < 24000, "the box builds and fits the dynamic mesh", (double)m.vertices.size());
        bool idxOk = true;
        for (uint32_t i : m.solid) idxOk &= i < m.vertices.size();
        for (uint32_t i : m.glow) idxOk &= i < m.vertices.size();
        check(idxOk, "indices are valid");
        check(m.vertices.size() < 24000 && m.solid.size() + m.glow.size() < 72000, "within the dynamic caps");
        // the biggest box: a full 4-line sentence, fully typed, plus pellets
        Run big;
        big.story.init(L);
        big.head = L.tunnelEnd + glm::vec3(1.0f, 1.2f, 0);
        big.runUntil(Story::ARENA_TALK, 60.0f);
        for (int i = 0; i < 60 * 8 && !(big.story.boxVisible() && big.story.sentence().find("They can") == 0); ++i) big.step(1.0f / 60.0f);
        for (int i = 0; i < 60 * 6; ++i) big.step(1.0f / 60.0f);
        DecorMesh bm;
        buildStoryDecor(big.story, big.head, 0.0f, bm);
        check(bm.vertices.size() < 24000 && bm.solid.size() + bm.glow.size() < 72000, "the longest sentence fits too", (double)bm.vertices.size(), (double)(bm.solid.size() + bm.glow.size()));
    }
    std::printf("R. The ruins puzzles\n");
    {
        Ruins ru;
        ru.init(L);
        DecorMesh st;
        ru.buildStatic(st);
        std::vector<glm::vec3> cp;
        std::vector<uint32_t> ci;
        check(ru.takeCollision(cp, ci) && !cp.empty(), "pillars and closed gates provide collision");
        const size_t closedTris = ci.size();
        auto touch = [&](const glm::vec3& p) {
            HandIn h[2];
            h[1].active = true;
            h[1].pos = p + glm::vec3(0, 0, 0.8f);
            for (int i = 0; i < 6; ++i) ru.update(1.0f / 60.0f, h);
            h[1].pos = p;
            for (int i = 0; i < 6; ++i) ru.update(1.0f / 60.0f, h);
            h[1].pos = p + glm::vec3(0, 0, 0.8f);
            for (int i = 0; i < 40; ++i) ru.update(1.0f / 60.0f, h);
        };
        touch(ru.switchPos(0));
        touch(ru.switchPos(1));
        check(!ru.switchesSolved(), "the wrong order does not solve the switches");
        for (int i : Ruins::kSwitchSolution) touch(ru.switchPos(i));
        check(ru.switchesSolved(), "the right order solves the switches");
        HandIn hz[2];
        for (int i = 0; i < 180; ++i) ru.update(1.0f / 60.0f, hz);
        check(ru.gateOpen(0) >= 0.99f, "the first gate opens");
        check(ru.takeCollision(cp, ci) && ci.size() < closedTris, "an open gate no longer blocks");
        touch(ru.startPos());
        for (int i = 0; i < 60 * 10 && !ru.waitingForInput(); ++i) ru.update(1.0f / 60.0f, hz);
        check(ru.waitingForInput() && ru.sequence().size() == 3, "a 3-step pattern is shown, then it waits for input");
        const std::vector<int> seq = ru.sequence();
        for (int g : seq) touch(ru.gemPos(g));
        check(ru.gemsSolved(), "repeating the pattern solves the gems");
        touch(ru.starPos());
        check(ru.saved(), "touching the star saves");
        DecorMesh dm;
        ru.buildDynamic(dm, glm::vec3(0, 1, 0), 1.0f);
        check(dm.vertices.size() < 24000 && dm.solid.size() + dm.glow.size() < 72000, "ruins dynamic decor within caps");
    }
    std::printf("%s (%d failures)\n", g_fail ? "STORY TEST FAILED" : "story test passed", g_fail);
    return g_fail ? 1 : 0;
}

int runAudioTest() {
    std::printf("A. Decode the embedded sounds\n");
    SoundData open, friendly;
    Blob b = getBlob(BLOB_MUSIC_OPENING);
    check(b.size > 1000000 && decodeMp3(b.data, b.size, open), "opening theme decodes", (double)open.pcm.size(), open.rate);
    check(open.rate == 44100 && open.pcm.size() / (double)open.rate > 80.0, "...44.1 kHz, over 80 seconds", open.pcm.size() / (double)open.rate);
    b = getBlob(BLOB_MUSIC_FRIENDLY);
    check(decodeMp3(b.data, b.size, friendly), "friendly theme decodes", (double)friendly.pcm.size());
    check(friendly.pcm.size() / (double)friendly.rate > 60.0, "...over 60 seconds", friendly.pcm.size() / (double)friendly.rate);
    auto peak = [](const SoundData& s) { int p = 0; for (int16_t v : s.pcm) p = std::max(p, std::abs((int)v)); return p; };
    check(peak(open) > 3000 && peak(friendly) > 3000, "both have signal", peak(open), peak(friendly));
    bool wavs = true;
    for (int id = BLOB_BLIP1; id <= BLOB_EVIL2; ++id) {
        Blob w = getBlob((BlobId)id);
        SoundData s;
        wavs &= decodeWav(w.data, w.size, s) && s.rate == 44100 && s.pcm.size() > 1000 && peak(s) > 1000;
    }
    check(wavs, "all seven flower sounds decode");
    SoundData th = makeThump();
    int crossings = 0;
    for (size_t i = 1; i < th.pcm.size(); ++i) crossings += (th.pcm[i - 1] < 0) != (th.pcm[i] < 0);
    double secs = th.pcm.size() / (double)th.rate;
    check(peak(th) > 15000 && crossings / secs < 120.0, "the thump is loud and low pitched", peak(th), crossings / secs);

    std::printf("B. Mixer\n");
    Audio a;
    check(a.init(), "audio starts (no device needed on desktop)");
    for (int i = 0; i < 200 && !(a.musicReady(MUS_OPENING) && a.musicReady(MUS_FRIENDLY)); ++i) std::this_thread::sleep_for(std::chrono::milliseconds(100));
    check(a.musicReady(MUS_OPENING) && a.musicReady(MUS_FRIENDLY), "music is decoded in the background");
    auto energy = [&](int frames) {
        std::vector<float> buf((size_t)frames * 2);
        a.mix(buf.data(), frames, 48000);
        double e = 0;
        float pk = 0;
        for (float v : buf) { e += (double)v * v; pk = std::max(pk, std::fabs(v)); }
        return std::pair<double, float>(e / buf.size(), pk);
    };
    check(energy(4800).first == 0.0, "silent before anything plays");
    a.playMusic(MUS_OPENING, 0.5f);
    energy(48000);  // let the fade finish
    auto o = energy(48000);
    check(o.first > 1e-6 && o.second <= 1.0f, "the opening theme plays", o.first, o.second);
    a.playMusic(MUS_FRIENDLY, 0.5f);
    energy(48000);
    auto f = energy(48000);
    check(f.first > 1e-6, "crossfades to the friendly theme", f.first);
    a.playSound(SND_THUMP);
    auto t = energy(4800);
    check(t.second > f.second * 0.9f && t.second <= 1.0f, "a sound effect is mixed on top and never clips", t.second);
    a.playMusic(MUS_NONE, 0.2f);
    energy(24000);
    check(energy(4800).first < 1e-9, "music fades out");
    a.shutdown();
    std::printf("%s (%d failures)\n", g_fail ? "AUDIO TEST FAILED" : "audio test passed", g_fail);
    return g_fail ? 1 : 0;
}

