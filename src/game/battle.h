#pragma once
#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>
#include <string>
#include <vector>

#include "app/map_build.h"
#include "decor/decor.h"
#include "game/enemies.h"
#include "story/story.h"  // HandIn, StoryEvent, StoryButton, wrapText

// A fight in the stone arena. You dodge bullets by stepping aside and ducking; between turns you point at your wrist
// buttons with a laser: FIGHT (time the bar), ACT (talk, hum, shield...) or MERCY (spare once the monster is ready, or flee).
// Pure logic, so it is testable headless; the app draws it with buildBattleDecor.
struct Bullet {
    glm::vec3 pos, vel;
    float radius = 0.09f, damage = 3.0f, age = 0, life = 9.0f;
    int kind = BK_ORB, color = DC_GREEN;
    float homing = 0;  // turn rate toward the player (radians/s); 0 = flies straight
    glm::vec3 half{0.1f};
};

struct BattleOptions {
    int playerHp = 20, playerMaxHp = 20;
    float difficulty = 1.0f;   // 0.7 = gentle, 1 = normal
    int attackPower = 8;       // base damage of a perfect FIGHT hit is ~1.6x this
    float textSpeed = 1.0f;
    uint32_t seed = 1;
};

enum BattleResult { BR_NONE, BR_WON_KILL, BR_WON_SPARE, BR_FLED, BR_DIED };

class Battle {
public:
    enum Phase { P_INTRO, P_MENU, P_SKILL, P_ACT_MENU, P_MERCY_MENU, P_TALK, P_ENEMY, P_END_TALK, P_DYING, P_FINISHED };
    enum ButtonId { BTN_FIGHT = 1, BTN_ACT, BTN_MERCY, ACT_BASE = 20, MERCY_SPARE = 40, MERCY_FLEE, MENU_BACK = 50 };

    void start(const EnemyDef* def, const MapLayout& layout, const BattleOptions& opt);
    void setHands(const HandIn hands[2]) { hands_[0] = hands[0]; hands_[1] = hands[1]; }
    // head: world position; floorY: the arena floor
    void update(float dt, const glm::vec3& head, const glm::vec3& headForward, bool skip);
    void activate(int id);  // what a click does (lasers call it; tests call it directly)
    std::vector<StoryEvent> takeEvents() {
        std::vector<StoryEvent> e;
        e.swap(events_);
        return e;
    }

    bool active() const { return def_ != nullptr && phase_ != P_FINISHED; }
    bool finished() const { return phase_ == P_FINISHED; }
    BattleResult result() const { return result_; }
    Phase phase() const { return phase_; }
    const EnemyDef& def() const { return *def_; }
    glm::vec3 enemyPos() const { return enemyPos_; }
    int enemyHp() const { return hp_; }
    int mercy() const { return mercy_; }
    bool spareable() const;
    int playerHp() const { return playerHp_; }
    int playerMaxHp() const { return opt_.playerMaxHp; }
    float invulnerable() const { return invuln_; }
    const std::vector<Bullet>& bullets() const { return bullets_; }
    int turn() const { return turn_; }
    bool playerTurn() const { return phase_ == P_MENU || phase_ == P_SKILL || phase_ == P_ACT_MENU || phase_ == P_MERCY_MENU; }
    bool enemyTurn() const { return phase_ == P_ENEMY; }
    float enemyTurnLeft() const;  // 1 at the start of an attack, 0 when it is over
    int hitsTaken() const { return hitsTaken_; }
    int bulletsSpawned() const { return spawned_; }
    // text box
    bool boxVisible() const { return boxVisible_; }
    const std::vector<std::string>& boxLines() const { return lines_; }
    int shownChars() const { return shown_; }
    const std::string& sentence() const { return sentence_; }
    bool boxIsEnemy() const { return boxEnemy_; }
    glm::vec3 boxAnchor() const;
    // interface
    const std::vector<StoryButton>& buttons() const { return buttons_; }
    bool skillActive() const { return phase_ == P_SKILL; }
    float skillCursor() const { return cursor_; }
    glm::vec3 boardCenter() const { return board_; }
    glm::vec3 boardRight() const { return boardRight_; }
    bool laserOn(int h) const { return h >= 0 && h < 2 && hands_[h].active && laser_; }
    glm::vec3 laserEnd(int h) const { return laserEnd_[h]; }
    const HandIn& hand(int h) const { return hands_[h]; }
    glm::vec3 head() const { return head_; }
    glm::vec3 headFwd() const { return headFwd_; }
    CreatureState creature() const { return cs_; }
    float lastDamage() const { return lastDamage_; }
    float deathAmount() const { return dying_; }  // 0..1 while your soul shatters
    glm::vec3 arenaMin() const { return arenaMin_; }
    glm::vec3 arenaMax() const { return arenaMax_; }
    int actsUsed() const { return actsUsed_; }
    bool fought() const { return damageDealt_ > 0; }
    glm::vec3 arenaStart() const { return arenaStart_; }
    glm::vec3 enemyHome() const { return enemyHome_; }
    float skillAccuracy() const { return lastAccuracy_; }

private:
    void say(const std::string& text, bool enemy, int voiceSound = -1, float pitch = 0);
    void emit(StoryEvent::Type t, int id = 0, glm::vec3 pos = glm::vec3(0), float amount = 0);
    void updateDialogue(float dt, bool skip);
    void layoutButtons();
    void updatePointers();
    void startEnemyTurn();
    void updateEnemyTurn(float dt);
    void spawn(const Emitter& e, int index);
    void updateBullets(float dt);
    void finishSkill();
    void actOn(int index);
    void spareNow();
    void nextTurnOrMenu();
    const std::vector<AttackDef>& currentAttacks() const;
    float rnd() { rng_ = rng_ * 1664525u + 1013904223u; return (rng_ >> 8) / 16777216.0f; }
    bool tooClose(const glm::vec3& p) const;
    void placeBoard();

    const EnemyDef* def_ = nullptr;
    MapLayout L_;
    BattleOptions opt_;
    Phase phase_ = P_FINISHED;
    BattleResult result_ = BR_NONE;
    float t_ = 0, clock_ = 0;
    std::vector<StoryEvent> events_;
    glm::vec3 arenaMin_{0}, arenaMax_{0}, arenaStart_{0}, enemyHome_{0}, enemyPos_{0};
    glm::vec3 head_{0}, headFwd_{1, 0, 0};
    // state
    int hp_ = 20, mercy_ = 0, playerHp_ = 20, turn_ = 0, hitsTaken_ = 0, spawned_ = 0, actsUsed_ = 0, damageDealt_ = 0, attackIndex_ = 0;
    unsigned actsDoneMask_ = 0;
    bool angered_ = false;
    float invuln_ = 0, dying_ = 0, lastDamage_ = 0, lastAccuracy_ = 0;
    uint32_t rng_ = 1;
    CreatureState cs_;
    // dialogue
    struct Queued {
        std::string text;
        bool enemy;
        int voice;
        float pitch;
    };
    std::vector<Queued> queue_;
    size_t next_ = 0;
    bool boxVisible_ = false, boxEnemy_ = false, dialogueIdle_ = true;
    std::string sentence_;
    std::vector<std::string> lines_;
    int shown_ = 0, total_ = 0, voiceSound_ = 0;
    float voicePitch_ = 1.0f, typeClock_ = 0, holdClock_ = 0, typeSpeed_ = 1.0f;
    // enemy turn
    float turnT_ = 0;
    std::vector<float> emitClock_;
    std::vector<Bullet> bullets_;
    float spiralAngle_ = 0;
    // interface
    std::vector<StoryButton> buttons_;
    HandIn hands_[2];
    bool prevClick_[2] = {false, false};
    int hover_[2] = {-1, -1};
    bool laser_ = false;
    glm::vec3 laserEnd_[2]{}, board_{0}, boardRight_{1, 0, 0};
    float cursor_ = 0, skillT_ = 0;
    bool skipNow_ = false;
    int pendingAfterTalk_ = 0;  // what to do when the current talk finishes (0 = menu, 1 = enemy turn, 2 = end)
};

// The monster, bullets, hearts (your HP), dialogue box, buttons, timing bar and lasers for the dynamic decor mesh.
void buildBattleDecor(const Battle& battle, const glm::vec3& eye, float time, DecorMesh& out);
