#include "battle.h"

#include <algorithm>
#include <cctype>
#include <cmath>

#include <glm/gtc/matrix_transform.hpp>

#include "audio/audio.h"

namespace {
constexpr float kTypeSeconds = 0.034f;
constexpr float kHoldSeconds = 1.3f;
constexpr int kBoxChars = 26;
constexpr float kSkillPeriod = 1.4f;
constexpr size_t kMaxBullets = 260;
constexpr float kPlayerRadius = 0.17f;

glm::vec3 flat(glm::vec3 v) {
    v.y = 0;
    return glm::length(v) > 1e-4f ? glm::normalize(v) : glm::vec3(0, 0, 1);
}
glm::vec3 safeDir(glm::vec3 d, glm::vec3 fallback) {
    const float l = glm::length(d);
    return l > 1e-4f ? d / l : fallback;
}
float segDist(const glm::vec3& p, const glm::vec3& a, const glm::vec3& b) {
    const glm::vec3 ab = b - a;
    const float l2 = glm::dot(ab, ab);
    const float t = l2 > 1e-8f ? std::clamp(glm::dot(p - a, ab) / l2, 0.0f, 1.0f) : 0.0f;
    return glm::distance(p, a + ab * t);
}
}  // namespace

void Battle::start(const EnemyDef* def, const MapLayout& layout, const BattleOptions& opt) {
    def_ = def;
    L_ = layout;
    opt_ = opt;
    rng_ = opt.seed * 2654435761u + 12345u;
    const glm::vec3 c = def->boss ? L_.bossCenter : L_.arenaCenter, h = def->boss ? L_.bossHalf : L_.arenaHalf;
    arenaMin_ = {c.x - h.x, c.y, c.z - h.z};
    arenaMax_ = {c.x + h.x, c.y + 2 * h.y, c.z + h.z};
    arenaStart_ = c + glm::vec3(-0.72f * h.x, 0, 0);
    enemyHome_ = c + glm::vec3((def->boss ? 0.62f : 0.72f) * h.x, 0, 0);
    enemyPos_ = enemyHome_;
    phase_ = P_INTRO;
    result_ = BR_NONE;
    t_ = clock_ = 0;
    events_.clear();
    hp_ = def->maxHp;
    mercy_ = 0;
    playerHp_ = std::clamp(opt.playerHp, 1, opt.playerMaxHp);
    turn_ = hitsTaken_ = spawned_ = actsUsed_ = damageDealt_ = attackIndex_ = 0;
    actsDoneMask_ = 0;
    angered_ = false;
    invuln_ = dying_ = lastDamage_ = lastAccuracy_ = 0;
    cs_ = CreatureState{};
    queue_.clear();
    next_ = 0;
    boxVisible_ = false;
    dialogueIdle_ = true;
    bullets_.clear();
    buttons_.clear();
    laser_ = false;
    voiceSound_ = def->voiceSound;
    voicePitch_ = def->voicePitch;
    typeSpeed_ = opt.textSpeed;
    pendingAfterTalk_ = 0;
    emit(StoryEvent::Music, def->music);
    emit(StoryEvent::Sfx, SND_ENCOUNTER);
    say(def->intro, false);
}

void Battle::emit(StoryEvent::Type t, int id, glm::vec3 pos, float amount) {
    StoryEvent e;
    e.type = t;
    e.id = id;
    e.pos = pos;
    e.amount = amount;
    events_.push_back(e);
}

void Battle::say(const std::string& text, bool enemy, int voiceSound, float pitch) {
    queue_.push_back({text, enemy, voiceSound >= 0 ? voiceSound : voiceSound_, pitch > 0 ? pitch : voicePitch_});
    dialogueIdle_ = false;
}

glm::vec3 Battle::boxAnchor() const { return enemyPos_ + glm::vec3(0, def_ ? def_->height * def_->scale * 0.5f + 0.2f + (def_->height > 2.5f ? 0.3f : 0.0f) + def_->height * 0.5f * (def_->scale > 0 ? 1.0f : 0.0f) * 0.0f : 1.5f, 0) + glm::vec3(0, def_ ? def_->height * 0.5f * def_->scale : 0.0f, 0) - glm::vec3(0, def_ ? def_->height * 0.5f * def_->scale : 0.0f, 0); }

bool Battle::spareable() const { return mercy_ >= 100 || (!def_->boss && hp_ * 4 <= def_->maxHp); }

void Battle::updateDialogue(float dt, bool skip) {
    cs_.talking = boxVisible_ && boxEnemy_ && shown_ < total_;
    if (!boxVisible_) {
        if (next_ < queue_.size()) {
            sentence_ = queue_[next_].text;
            boxEnemy_ = queue_[next_].enemy;
            voiceSound_ = queue_[next_].voice;
            voicePitch_ = queue_[next_].pitch;
            ++next_;
            lines_ = wrapText(sentence_, kBoxChars);
            total_ = 0;
            for (const std::string& l : lines_) total_ += (int)l.size();
            shown_ = 0;
            typeClock_ = holdClock_ = 0;
            boxVisible_ = true;
        } else {
            dialogueIdle_ = true;
        }
        return;
    }
    if (shown_ < total_) {
        if (skip) {
            shown_ = total_;
            return;
        }
        typeClock_ += dt * typeSpeed_;
        while (typeClock_ >= kTypeSeconds && shown_ < total_) {
            typeClock_ -= kTypeSeconds;
            int idx = shown_, li = 0;
            while (li < (int)lines_.size() && idx >= (int)lines_[li].size()) idx -= (int)lines_[li++].size();
            const char c = li < (int)lines_.size() ? lines_[li][idx] : ' ';
            ++shown_;
            if (boxEnemy_ && std::isalpha((unsigned char)c)) emit(StoryEvent::Blip, voiceSound_, glm::vec3(0), voicePitch_ * (0.94f + 0.12f * rnd()));
        }
        return;
    }
    holdClock_ += dt;
    if (skip || holdClock_ >= kHoldSeconds) boxVisible_ = false;
}

void Battle::placeBoard() {
    const glm::vec3 d = flat(enemyPos_ - head_);
    board_ = head_ + d * 1.5f + glm::vec3(0, -0.15f, 0);
    boardRight_ = glm::vec3(-d.z, 0, d.x);
}

void Battle::layoutButtons() {
    buttons_.clear();
    const bool menu = phase_ == P_MENU, act = phase_ == P_ACT_MENU, mercy = phase_ == P_MERCY_MENU, skill = phase_ == P_SKILL;
    const bool locked = phase_ == P_ENEMY || phase_ == P_TALK;   // during the monster's turn the buttons stay on your wrists, greyed out
    if (!(menu || act || mercy || skill || locked)) return;
    for (int h = 0; h < 2; ++h) {  // ACT on the left wrist, FIGHT on the right
        if (!hands_[h].active) continue;
        const glm::vec3 p = hands_[h].pos + hands_[h].rot * glm::vec3(0.0f, 0.08f, 0.11f);
        const glm::vec3 n = safeDir(head_ - p, glm::vec3(0, 0, 1));
        glm::vec3 right = glm::cross(glm::vec3(0, 1, 0), n);
        right = safeDir(right, glm::vec3(1, 0, 0));
        StoryButton b;
        b.id = h == 0 ? BTN_ACT : BTN_FIGHT;
        b.label = locked ? "LOCKED" : h == 0 ? "ACT" : "FIGHT";
        b.center = p;
        b.right = right;
        b.up = glm::cross(n, right);
        b.halfW = 0.085f;
        b.halfH = 0.04f;
        b.enabled = menu;
        b.hot = false;
        b.color = h == 0 ? DC_AMBER : DC_RED;
        buttons_.push_back(b);
    }
    if (menu) {  // MERCY floats in front of the chest
        const glm::vec3 d = flat(enemyPos_ - head_);
        StoryButton b;
        b.id = BTN_MERCY;
        b.label = "MERCY";
        b.center = head_ + d * 0.8f + glm::vec3(0, -0.45f, 0);
        b.right = glm::vec3(-d.z, 0, d.x);
        b.up = glm::vec3(0, 1, 0);
        b.halfW = 0.2f;
        b.halfH = 0.06f;
        b.enabled = true;
        b.hot = false;
        b.color = spareable() ? DC_YELLOW : DC_WHITE;
        buttons_.push_back(b);
    }
    auto list = [&](const std::vector<std::pair<int, std::string>>& items, int selectedColorId) {
        const float gap = 0.28f;
        for (size_t i = 0; i < items.size(); ++i) {
            StoryButton b;
            b.id = items[i].first;
            b.label = items[i].second;
            b.center = board_ + glm::vec3(0, ((float)(items.size() - 1) * 0.5f - (float)i) * gap, 0);
            b.right = boardRight_;
            b.up = glm::vec3(0, 1, 0);
            b.halfW = 0.6f;
            b.halfH = 0.11f;
            b.enabled = true;
            b.hot = false;
            b.color = items[i].first == selectedColorId ? DC_YELLOW : items[i].first == MENU_BACK ? DC_STONE : DC_WHITE;
            buttons_.push_back(b);
        }
    };
    if (act) {
        std::vector<std::pair<int, std::string>> items = {{ACT_BASE, "CHECK"}};
        for (size_t i = 0; i < def_->acts.size(); ++i) items.push_back({ACT_BASE + 1 + (int)i, def_->acts[i].label});
        items.push_back({MENU_BACK, "BACK"});
        list(items, -1);
    }
    if (mercy) {
        std::vector<std::pair<int, std::string>> items = {{MERCY_SPARE, "SPARE"}};
        if (!def_->boss) items.push_back({MERCY_FLEE, "FLEE"});
        items.push_back({MENU_BACK, "BACK"});
        list(items, spareable() ? MERCY_SPARE : -1);
    }
}

void Battle::updatePointers() {
    laser_ = phase_ == P_MENU || phase_ == P_SKILL || phase_ == P_ACT_MENU || phase_ == P_MERCY_MENU;
    hover_[0] = hover_[1] = -1;
    for (int h = 0; h < 2; ++h) {
        const glm::vec3 o = hands_[h].pos;
        const glm::vec3 d = glm::normalize(hands_[h].rot * glm::vec3(0, 0, -1));
        float best = 4.0f;
        if (hands_[h].active && laser_)
            for (const StoryButton& b : buttons_) {
                if (!b.enabled) continue;
                if ((b.id == BTN_ACT && h == 0) || (b.id == BTN_FIGHT && h == 1)) continue;
                const glm::vec3 n = glm::cross(b.right, b.up);
                const float denom = glm::dot(d, n);
                if (std::fabs(denom) < 1e-4f) continue;
                const float t = glm::dot(b.center - o, n) / denom;
                if (t < 0.03f || t > best) continue;
                const glm::vec3 p = o + d * t - b.center;
                const float grow = b.halfW < 0.2f ? 1.5f : 1.1f;
                if (std::fabs(glm::dot(p, b.right)) <= b.halfW * grow && std::fabs(glm::dot(p, b.up)) <= b.halfH * grow) {
                    best = t;
                    hover_[h] = b.id;
                }
            }
        laserEnd_[h] = o + d * best;
    }
    for (StoryButton& b : buttons_) b.hot = b.id == hover_[0] || b.id == hover_[1];
    for (int h = 0; h < 2; ++h) {
        const bool down = hands_[h].active && hands_[h].trigger > 0.8f;
        const bool click = down && !prevClick_[h];
        prevClick_[h] = down;
        if (click && hover_[h] >= 0 && laser_) {
            activate(hover_[h]);
            emit(StoryEvent::Haptic, h, glm::vec3(0), 0.4f);
        }
    }
}

const std::vector<AttackDef>& Battle::currentAttacks() const {
    // bosses change their attacks by health alone: phase 2 at half, phase 3 at a quarter
    const float frac = (float)hp_ / (float)def_->maxHp;
    if (def_->boss) {
        if (frac <= 0.25f && !def_->attacks3.empty()) return def_->attacks3;
        if (frac <= 0.5f && !def_->attacks2.empty()) return def_->attacks2;
    }
    return def_->attacks;
}

void Battle::activate(int id) {
    if (phase_ == P_MENU) {
        if (id == BTN_FIGHT) {
            skillT_ = 0;
            cursor_ = -1.0f;
            placeBoard();
            phase_ = P_SKILL;
            t_ = 0;
            emit(StoryEvent::Sfx, SND_CONFIRM);
        } else if (id == BTN_ACT) {
            placeBoard();
            phase_ = P_ACT_MENU;
            t_ = 0;
            emit(StoryEvent::Sfx, SND_CONFIRM);
        } else if (id == BTN_MERCY) {
            placeBoard();
            phase_ = P_MERCY_MENU;
            t_ = 0;
            emit(StoryEvent::Sfx, SND_CONFIRM);
        }
    } else if (phase_ == P_ACT_MENU) {
        if (id == MENU_BACK) {
            phase_ = P_MENU;
            t_ = 0;
            emit(StoryEvent::Sfx, SND_BACK);
        } else if (id >= ACT_BASE && id < MENU_BACK) {
            emit(StoryEvent::Sfx, SND_CONFIRM);
            actOn(id - ACT_BASE);
        }
    } else if (phase_ == P_MERCY_MENU) {
        if (id == MENU_BACK) {
            phase_ = P_MENU;
            t_ = 0;
            emit(StoryEvent::Sfx, SND_BACK);
        } else if (id == MERCY_SPARE) {
            if (spareable()) {
                spareNow();
            } else {
                say("* You offer mercy, but the " + def_->name + " is not ready yet.", false);
                pendingAfterTalk_ = 1;
                phase_ = P_TALK;
                t_ = 0;
                emit(StoryEvent::Sfx, SND_BUZZ);
            }
        } else if (id == MERCY_FLEE && !def_->boss) {
            say(def_->fleeLine, false);
            pendingAfterTalk_ = 3;
            result_ = BR_FLED;
            phase_ = P_END_TALK;
            t_ = 0;
        }
    }
}

void Battle::spareNow() {
    result_ = BR_WON_SPARE;
    say(def_->spareLine, false);
    phase_ = P_END_TALK;
    t_ = 0;
    emit(StoryEvent::Sfx, SND_SPARE);
    emit(StoryEvent::Music, MUS_NONE);
}

void Battle::actOn(int index) {
    ++actsUsed_;
    if (index == 0) {
        say(def_->check, false);
        say("* HP " + std::to_string(hp_) + "/" + std::to_string(def_->maxHp) + "   MERCY " + std::to_string(std::clamp(mercy_, 0, 100)) + "%", false);
    } else {
        const ActDef& a = def_->acts[(size_t)index - 1];
        const unsigned bit = 1u << (index - 1);
        if (a.once && (actsDoneMask_ & bit)) {
            say("* The " + def_->name + " already liked that.", false);
        } else {
            actsDoneMask_ |= bit;
            say(a.text, false);
            if (!a.reply.empty()) say(a.reply, true);
            const int before = mercy_;
            mercy_ = std::clamp(mercy_ + a.mercy, 0, 100);
            if (a.angers) angered_ = true;
            if (a.mercy > 0) emit(StoryEvent::Sfx, SND_HEAL, glm::vec3(0.5f, 0, 0), 1.3f);
            if (mercy_ >= 100 && before < 100) say(def_->boss ? "* " + def_->name + " seems willing to stop. You can SPARE." : "* The " + def_->name + " looks happy. You can SPARE it now.", false);
        }
    }
    pendingAfterTalk_ = 1;
    phase_ = P_TALK;
    t_ = 0;
}

void Battle::finishSkill() {
    const float a = std::fabs(cursor_);
    lastAccuracy_ = 1.0f - a;
    const float factor = a < 0.1f ? 1.8f : a < 0.3f ? 1.3f : a < 0.6f ? 0.9f : a < 0.88f ? 0.5f : 0.0f;
    int dmg = factor > 0 ? std::max(1, (int)std::lround(factor * opt_.attackPower) - def_->def / 3) : 0;
    lastDamage_ = (float)dmg;
    if (dmg > 0) {
        hp_ = std::max(0, hp_ - dmg);
        damageDealt_ += dmg;
        cs_.hurt = 1.0f;
        emit(StoryEvent::Sfx, SND_SLASH);
        emit(StoryEvent::Haptic, -1, glm::vec3(0), 0.6f);
        say(std::string(factor >= 1.8f ? "* PERFECT! " : "* ") + "You hit the " + def_->name + " for " + std::to_string(dmg) + " damage!", false);
        if (hp_ > 0 && !def_->taunts.empty() && rnd() < 0.5f) say("Ow!", true);
    } else {
        say("* You missed!", false);
        emit(StoryEvent::Sfx, SND_BUZZ);
    }
    if (hp_ <= 0) {
        result_ = BR_WON_KILL;
        say(def_->killLine, false);
        phase_ = P_END_TALK;
        emit(StoryEvent::Music, MUS_NONE);
    } else {
        pendingAfterTalk_ = 1;
        phase_ = P_TALK;
    }
    t_ = 0;
}

bool Battle::tooClose(const glm::vec3& p) const { return glm::distance(p, head_) < 1.6f; }

void Battle::spawn(const Emitter& e, int index) {
    if (bullets_.size() >= kMaxBullets) return;
    const float mul = (angered_ ? 1.2f : 1.0f) * (0.75f + 0.25f * opt_.difficulty);
    const float scale = def_->scale;
    const glm::vec3 from = enemyPos_ + glm::vec3(-0.5f * scale, std::min(def_->height * scale * 0.55f, 1.6f), 0);
    const float floorY = arenaMin_.y, ceilY = arenaMax_.y;
    auto push = [&](glm::vec3 pos, glm::vec3 vel, float homing = 0, float life = 9.0f) {
        if (bullets_.size() >= kMaxBullets) return;
        Bullet b;
        b.pos = pos;
        b.vel = vel;
        b.radius = e.radius;
        b.damage = e.damage;
        b.kind = e.kind;
        b.color = e.color;
        b.homing = homing;
        b.life = life;
        b.half = e.kind == BK_BRICK ? glm::vec3(0.13f, 0.09f, 0.18f) : glm::vec3(e.radius);
        bullets_.push_back(b);
        ++spawned_;
    };
    const glm::vec3 aim = head_ - glm::vec3(0, rnd() < 0.5f ? 0.0f : 0.25f, 0);
    const glm::vec3 toPlayer = safeDir(aim - from, glm::vec3(-1, 0, 0));
    const float sp = e.speed * mul;
    switch (e.type) {
    case Emitter::AIMED:
        push(from, toPlayer * sp);
        break;
    case Emitter::FAN: {
        const float base = std::atan2(toPlayer.z, toPlayer.x);
        for (int i = 0; i < e.count; ++i) {
            const float a = base + (e.count > 1 ? (-0.5f + (float)i / (float)(e.count - 1)) * e.spread : 0.0f);
            glm::vec3 d(std::cos(a), toPlayer.y * 0.6f, std::sin(a));
            push(from, safeDir(d, toPlayer) * sp);
        }
        break;
    }
    case Emitter::RING: {
        const float base = std::atan2(toPlayer.z, toPlayer.x);
        const float gapAt = base + (rnd() - 0.5f) * 0.9f;
        const glm::vec3 c(from.x, floorY + 0.5f, from.z);
        for (int i = 0; i < e.count; ++i) {
            const float a = 6.2831853f * (float)i / (float)e.count + 0.05f;
            float dA = std::fmod(std::fabs(a - gapAt), 6.2831853f);
            dA = std::min(dA, 6.2831853f - dA);
            if (e.spread > 0 && dA < e.spread * 0.5f) continue;
            push(c, glm::vec3(std::cos(a), 0, std::sin(a)) * sp);
        }
        break;
    }
    case Emitter::RAIN: {
        const bool aimedDrop = rnd() < 0.4f;  // some drops fall right where you stand now, so standing still never works
        glm::vec3 p(head_.x + (rnd() - 0.5f) * (aimedDrop ? 0.2f : 3.2f), ceilY - 0.2f, head_.z + (rnd() - 0.5f) * (aimedDrop ? 0.2f : 3.2f));
        p.x = std::clamp(p.x, arenaMin_.x + 0.5f, arenaMax_.x - 0.5f);
        p.z = std::clamp(p.z, arenaMin_.z + 0.4f, arenaMax_.z - 0.4f);
        push(p, glm::vec3(0, -sp, 0), 0, 6.0f);
        break;
    }
    case Emitter::WALL: {
        const float gap = e.spread * (1.35f - 0.35f * opt_.difficulty);
        const float lo = arenaMin_.z + 0.25f, hi = arenaMax_.z - 0.25f;
        const float gc = std::clamp(head_.z + (rnd() - 0.5f) * 5.0f, lo + gap * 0.5f, hi - gap * 0.5f);
        const float step = 0.4f;
        for (float z = lo; z <= hi; z += step) {
            if (std::fabs(z - gc) < gap * 0.5f) continue;
            for (float y : {floorY + 0.15f, floorY + 0.55f, floorY + 0.95f, floorY + 1.35f, floorY + 1.75f, floorY + 2.15f}) {
                if (y > ceilY - 0.1f) continue;
                push({enemyHome_.x - 1.2f, y, z}, glm::vec3(-sp, 0, 0), 0, 12.0f);
            }
        }
        break;
    }
    case Emitter::SPIRAL: {
        spiralAngle_ += e.spread;
        const float a = 3.14159265f + 1.15f * std::sin(spiralAngle_);
        const glm::vec3 d(std::cos(a), 0.05f * std::sin(spiralAngle_ * 2.0f), std::sin(a));
        push(from, d * sp);
        break;
    }
    case Emitter::SEEK:
        push(from, toPlayer * sp, 1.15f, 5.5f);
        break;
    case Emitter::BAR: {
        const bool fromLeft = (index & 1) == 0;
        const float x = std::clamp(head_.x + (rnd() < 0.5f ? 1.6f : -1.0f), arenaMin_.x + 1.5f, arenaMax_.x - 3.0f);
        const float z0 = fromLeft ? arenaMin_.z + 0.15f : arenaMax_.z - 0.15f;
        for (float y = floorY + 0.12f; y < ceilY - 0.1f; y += 0.32f) push({x, y, z0}, glm::vec3(0, 0, fromLeft ? sp : -sp), 0, 10.0f);
        break;
    }
    case Emitter::LANES: {
        for (int i = 0; i < e.count; ++i) {
            const float z = arenaMin_.z + 0.5f + (arenaMax_.z - arenaMin_.z - 1.0f) * (e.count > 1 ? (float)i / (float)(e.count - 1) : 0.5f);
            push({enemyHome_.x - 1.0f, floorY + 0.3f, z}, glm::vec3(-sp, 0, 0));
        }
        break;
    }
    }
    emit(StoryEvent::Sfx, SND_SHOOT, glm::vec3(0.25f, 0, 0), 0.8f + 0.5f * rnd());
}

void Battle::startEnemyTurn() {
    const std::vector<AttackDef>& list = currentAttacks();
    const AttackDef& a = list[(size_t)attackIndex_ % list.size()];
    ++attackIndex_;
    ++turn_;
    turnT_ = 0;
    emitClock_.assign(a.emitters.size(), -1.0f);
    for (size_t i = 0; i < a.emitters.size(); ++i) emitClock_[i] = a.emitters[i].t0;  // next shot time of each emitter
    bullets_.clear();
    phase_ = P_ENEMY;
    t_ = 0;
    cs_.attack = 0;
    emit(StoryEvent::Haptic, -1, glm::vec3(0), 0.2f);
    emit(StoryEvent::Sfx, SND_ENCOUNTER, glm::vec3(0.5f, 0, 0), 1.4f);   // your turn is over: dodge!
}

void Battle::nextTurnOrMenu() {
    // after the player's action: the enemy's turn; after its attack: back to the menu
    if (pendingAfterTalk_ == 1) {
        const std::vector<AttackDef>& list = currentAttacks();
        const AttackDef& a = list[(size_t)attackIndex_ % list.size()];
        if (!a.say.empty() && def_->boss) {
            say(a.say, true);
            pendingAfterTalk_ = 4;  // speak first, then attack
            phase_ = P_TALK;
            t_ = 0;
            return;
        }
        startEnemyTurn();
    } else if (pendingAfterTalk_ == 4) {
        startEnemyTurn();
    } else {
        phase_ = P_MENU;
        t_ = 0;
        if (turn_ > 0) emit(StoryEvent::Sfx, SND_CONFIRM, glm::vec3(0.5f, 0, 0), 1.3f);   // your turn again
    }
}

void Battle::updateBullets(float dt) {
    const glm::vec3 a(head_.x, arenaMin_.y + 0.1f, head_.z), b(head_.x, head_.y - 0.12f, head_.z);
    for (size_t i = 0; i < bullets_.size();) {
        Bullet& bl = bullets_[i];
        bl.age += dt;
        if (bl.homing > 0) {
            const glm::vec3 want = safeDir(head_ - glm::vec3(0, 0.2f, 0) - bl.pos, glm::vec3(-1, 0, 0));
            const float speed = glm::length(bl.vel);
            glm::vec3 d = safeDir(bl.vel, want);
            const float ang = std::acos(std::clamp(glm::dot(d, want), -1.0f, 1.0f));
            const float step = std::min(ang, bl.homing * dt);
            if (ang > 1e-4f) d = safeDir(glm::mix(d, want, step / ang), d);
            bl.vel = d * speed;
        }
        bl.pos += bl.vel * dt;
        bool gone = bl.age > bl.life || bl.pos.x < arenaMin_.x - 0.5f || bl.pos.x > arenaMax_.x + 0.5f || bl.pos.z < arenaMin_.z - 0.5f || bl.pos.z > arenaMax_.z + 0.5f ||
                    bl.pos.y < arenaMin_.y - 0.1f || bl.pos.y > arenaMax_.y + 0.2f;
        if (!gone && invuln_ <= 0 && playerHp_ > 0 && segDist(bl.pos, a, b) < bl.radius + kPlayerRadius) {
            const int dmg = std::max(1, (int)std::lround(bl.damage * (0.5f + 0.5f * opt_.difficulty)));
            playerHp_ = std::max(0, playerHp_ - dmg);
            ++hitsTaken_;
            invuln_ = 1.2f;
            emit(StoryEvent::Sfx, SND_HURT);
            emit(StoryEvent::Haptic, -1, glm::vec3(0), 1.0f);
            gone = true;
        }
        if (gone) bullets_.erase(bullets_.begin() + i);
        else ++i;
    }
}

float Battle::enemyTurnLeft() const {
    if (phase_ != P_ENEMY || !def_) return 0.0f;
    const std::vector<AttackDef>& list = currentAttacks();
    const AttackDef& a = list[(size_t)(attackIndex_ - 1) % list.size()];
    return std::clamp(1.0f - turnT_ / (a.duration + 1.2f), 0.0f, 1.0f);
}

void Battle::updateEnemyTurn(float dt) {
    const std::vector<AttackDef>& list = currentAttacks();
    const AttackDef& a = list[(size_t)(attackIndex_ - 1) % list.size()];
    turnT_ += dt;
    cs_.attack = std::clamp(1.0f - std::fabs(std::fmod(turnT_, 1.6f) - 0.2f) * 2.0f, 0.0f, 1.0f);
    const float hold = a.duration;
    if (turnT_ < hold) {
        for (size_t i = 0; i < a.emitters.size(); ++i) {
            const Emitter& e = a.emitters[i];
            const float period = std::max(0.05f, e.period / (angered_ ? 1.2f : 1.0f) / (0.8f + 0.2f * opt_.difficulty));
            int guard = 0;
            while (emitClock_[i] <= turnT_ && emitClock_[i] <= std::min(e.t1, hold) && guard++ < 4) {
                spawn(e, (int)(emitClock_[i] / std::max(0.05f, period)));
                emitClock_[i] += period;
            }
        }
    }
    updateBullets(dt);
    if (playerHp_ <= 0) {
        bullets_.clear();
        phase_ = P_DYING;
        t_ = 0;
        dying_ = 0;
        emit(StoryEvent::Sfx, SND_DEATH);
        emit(StoryEvent::Music, MUS_NONE);
        return;
    }
    if (turnT_ >= hold + 1.2f) {  // the last bullets have flown past
        bullets_.clear();
        cs_.attack = 0;
        angered_ = false;
        if (!def_->flavor.empty()) say(def_->flavor[(size_t)((turn_ + (int)(rnd() * 3)) % (int)def_->flavor.size())], false);
        if (def_->boss && !def_->taunts.empty() && turn_ % 2 == 0) say(def_->taunts[(size_t)(turn_ / 2) % def_->taunts.size()], true);
        pendingAfterTalk_ = 0;
        phase_ = P_TALK;
        t_ = 0;
    }
}

void Battle::update(float dt, const glm::vec3& head, const glm::vec3& headForward, bool skip) {
    if (!def_) return;
    clock_ += dt;
    t_ += dt;
    head_ = head;
    headFwd_ = headForward;
    skipNow_ = skip;
    invuln_ = std::max(0.0f, invuln_ - dt);
    cs_.time = clock_;
    cs_.hurt = std::max(0.0f, cs_.hurt - dt * 1.6f);
    cs_.hpFrac = (float)hp_ / (float)def_->maxHp;
    cs_.mood = angered_ ? -1.0f : std::clamp((float)(mercy_ - 40) / 60.0f, -0.2f, 1.0f);
    // the monster turns to face you, and gently sways
    switch (phase_) {
    case P_INTRO:
        updateDialogue(dt, skip);
        if (dialogueIdle_ && !boxVisible_) {
            phase_ = P_MENU;
            t_ = 0;
        }
        break;
    case P_MENU: break;
    case P_ACT_MENU: break;
    case P_MERCY_MENU: break;
    case P_SKILL: {
        skillT_ += dt;
        const float u = std::fmod(skillT_ / kSkillPeriod, 2.0f);
        cursor_ = u < 1.0f ? -1.0f + 2.0f * u : 1.0f - 2.0f * (u - 1.0f);
        bool stop = skip || skillT_ > 8.0f;
        for (int h = 0; h < 2; ++h) {
            const bool down = hands_[h].active && hands_[h].trigger > 0.8f;
            if (down && !prevClick_[h] && skillT_ > 0.3f) stop = true;
        }
        if (stop && skillT_ > 0.3f) finishSkill();
        break;
    }
    case P_TALK:
        updateDialogue(dt, skip);
        if (dialogueIdle_ && !boxVisible_) nextTurnOrMenu();
        break;
    case P_ENEMY: updateEnemyTurn(dt); break;
    case P_END_TALK:
        updateDialogue(dt, skip);
        cs_.spared = result_ == BR_WON_SPARE ? std::min(1.0f, cs_.spared + dt * 0.35f) : cs_.spared;
        cs_.defeated = result_ == BR_WON_KILL ? std::min(1.0f, cs_.defeated + dt * 0.4f) : cs_.defeated;
        if (dialogueIdle_ && !boxVisible_ && t_ > 0.5f) {
            phase_ = P_FINISHED;
            t_ = 0;
        }
        break;
    case P_DYING:
        dying_ = std::min(1.0f, t_ / 1.8f);
        if (t_ > 2.2f) {
            result_ = BR_DIED;
            phase_ = P_FINISHED;
        }
        break;
    case P_FINISHED: break;
    }
    layoutButtons();
    updatePointers();
}

// ---------------------------------------------------------------------------------------------
// Geometry
// ---------------------------------------------------------------------------------------------
namespace {
glm::mat4 basis(const glm::vec3& c, const glm::vec3& right, const glm::vec3& up) {
    const glm::vec3 n = glm::cross(right, up);
    return glm::mat4(glm::vec4(right, 0), glm::vec4(up, 0), glm::vec4(n, 0), glm::vec4(c, 1));
}
}  // namespace

void buildBattleDecor(const Battle& s, const glm::vec3& eye, float time, DecorMesh& out) {
    out.clear();
    if (!s.active() && !s.finished()) return;
    DecorBuilder b(&out);
    const EnemyDef& def = s.def();
    // ---- the monster ----
    {
        const glm::vec3 P = s.enemyPos();
        const glm::vec3 d = s.head() - P;
        const float yaw = std::atan2(d.x, d.z);
        CreatureState cs = s.creature();
        glm::mat4 sc = glm::scale(glm::mat4(1.0f), glm::vec3(def.scale));
        // builders place the creature at its own origin with their own transform: apply the scale through the builder transform
        b.setTransform(glm::translate(glm::mat4(1.0f), P) * sc * glm::translate(glm::mat4(1.0f), -P));
        buildCreature(b, def.look, P, yaw, cs);
        b.setTransform(glm::mat4(1.0f));
        // name and health bar over its head
        if (s.phase() != Battle::P_END_TALK && s.phase() != Battle::P_FINISHED) {
            const glm::vec3 c = P + glm::vec3(0, def.height * def.scale + 0.1f, 0);
            const glm::vec3 n = flat(eye - c);
            const glm::vec3 right(n.z, 0, -n.x), up(0, 1, 0);
            const float frac = (float)s.enemyHp() / (float)def.maxHp;
            const float w = def.boss ? 0.8f : 0.45f;
            b.boxM(basis(c, right, up), {w + 0.03f, 0.055f, 0.006f}, DC_WHITE, true);
            b.boxM(basis(c + n * 0.006f, right, up), {w, 0.04f, 0.006f}, DC_RUBY, true);
            if (frac > 0) b.boxM(basis(c + n * 0.012f - right * (w * (1.0f - frac)), right, up), {w * frac, 0.04f, 0.006f}, DC_YELLOW, true);
            if (def.boss)   // the phase marks, and a crown over the name
                for (float m : {0.5f, 0.25f}) b.boxM(basis(c + n * 0.016f + right * (w * (2.0f * m - 1.0f)), right, up), {0.006f, 0.05f, 0.004f}, DC_WHITE, true);
            b.textCentered(def.name, c + up * 0.11f + n * 0.01f, right, up, def.boss ? 0.0075f : 0.0055f, def.boss ? DC_GOLD : DC_WHITE, true);
        }
    }
    // ---- the arena breathes: drifting motes, a pulse of light on the floor when the monster attacks ----
    {
        const glm::vec3 lo = s.arenaMin(), hi = s.arenaMax();
        const int col = def.boss ? (def.look == LOOK_MORTAR ? DC_ORANGE : def.look == LOOK_LANTERNMOTHER ? DC_AMBER : DC_SKY) : DC_LAVENDER;
        for (int i = 0; i < 28; ++i) {
            const float u = std::fmod(time * (0.03f + 0.01f * (i % 5)) + i * 0.0357f, 1.0f);
            const float x = lo.x + (hi.x - lo.x) * std::fmod(i * 0.618f + 0.05f * std::sin(time * 0.4f + i), 1.0f);
            const float z = lo.z + (hi.z - lo.z) * std::fmod(i * 0.382f + 0.2f, 1.0f);
            b.box({x, lo.y + 0.2f + (hi.y - lo.y - 0.3f) * u, z}, glm::vec3(0.012f), time + i, col, true);
        }
    }
    // ---- impact bursts: where the monster is struck, and around you when you are hit ----
    {
        const CreatureState cs = s.creature();
        if (cs.hurt > 0.15f) {
            const glm::vec3 c = s.enemyPos() + glm::vec3(0, def.height * def.scale * 0.55f, 0);
            const float k = 1.0f - cs.hurt;
            for (int i = 0; i < 10; ++i) {
                const float a = i * 0.6283f + 0.3f;
                const glm::vec3 d(std::cos(a), 0.4f * std::sin(a * 2.0f), std::sin(a));
                b.box(c + d * (0.25f + 0.9f * k * def.scale), {0.015f, 0.015f, 0.1f * (1.0f - k)}, -a, i % 2 ? DC_YELLOW : DC_WHITE, true);
            }
        }
        if (s.invulnerable() > 0.7f) {
            const float k = (1.2f - s.invulnerable()) / 0.5f;   // 0..1 over the first half second after a hit
            const glm::vec3 c = s.head() + glm::vec3(0, -0.1f, 0);
            for (int i = 0; i < 12; ++i) {
                const float a = i * 0.5236f;
                b.box(c + glm::vec3(std::cos(a), 0, std::sin(a)) * (0.3f + 0.8f * k) + glm::vec3(0, 0.15f * std::sin(a * 3.0f), 0), glm::vec3(0.02f * (1.0f - k) + 0.006f), a, DC_RED, true);
            }
        }
    }
    // ---- bullets ----
    for (const Bullet& bl : s.bullets()) {
        const float spin = time * 3.0f + bl.age * 2.0f;
        {   // a fading tail behind the bullet and a shadow on the floor
            const float sp = glm::length(bl.vel);
            if (sp > 0.01f) {
                const glm::vec3 dir = bl.vel / sp;
                for (int k = 1; k <= 2; ++k) b.box(bl.pos - dir * (0.07f * k * (1.0f + sp * 0.15f)), glm::vec3(bl.radius * (0.7f - 0.22f * k)), spin, bl.color, true);
            }
            const float gy = s.arenaMin().y + 0.006f, hh = bl.pos.y - gy;
            if (hh > 0.02f && hh < 3.0f) b.box({bl.pos.x, gy, bl.pos.z}, {bl.radius * (0.9f - 0.2f * hh), 0.002f, bl.radius * (0.9f - 0.2f * hh)}, 0.0f, DC_BLACK);
        }
        glm::mat4 m = glm::translate(glm::mat4(1.0f), bl.pos) * glm::rotate(glm::mat4(1.0f), spin, glm::vec3(0, 1, 0));
        switch (bl.kind) {
        case BK_ORB: b.gem(m, bl.radius * 1.15f, bl.color, true); b.gem(m * glm::scale(glm::mat4(1.0f), glm::vec3(0.55f)), bl.radius, DC_WHITE, true); break;
        case BK_SPIKE: b.pyramid(m * glm::rotate(glm::mat4(1.0f), 3.14159f, glm::vec3(1, 0, 0)), {bl.radius * 0.8f, bl.radius * 0.8f}, bl.radius * 2.2f, bl.color, true); break;
        case BK_SPORE: b.gem(m, bl.radius * 1.2f, bl.color, true); b.box(bl.pos + glm::vec3(0.05f, 0.04f, 0), glm::vec3(bl.radius * 0.35f), spin, DC_MINT, true); break;
        case BK_FLAME: b.pyramid(m, {bl.radius * 0.8f, bl.radius * 0.8f}, bl.radius * 2.4f, bl.color, true); b.gem(m, bl.radius * 0.7f, DC_YELLOW, true); break;
        case BK_DROP: b.gem(m * glm::scale(glm::mat4(1.0f), glm::vec3(0.8f, 1.5f, 0.8f)), bl.radius * 1.1f, bl.color, true); break;
        case BK_BRICK: b.boxM(m, bl.half, bl.color, true); b.boxM(m, bl.half * glm::vec3(0.7f, 0.7f, 1.05f), DC_STONE, false); break;
        case BK_NOTE: b.boxM(m, glm::vec3(bl.radius), DC_GOLD, true); break;
        case BK_STAR: b.gem(m, bl.radius * 1.3f, bl.color, true); b.gem(m * glm::rotate(glm::mat4(1.0f), 0.785f, glm::vec3(0, 0, 1)), bl.radius * 1.3f, DC_WHITE, true); break;
        }
    }
    // ---- your health: a heart-and-bar by the left wrist ----
    {
        glm::vec3 c = s.hand(0).active ? s.hand(0).pos + s.hand(0).rot * glm::vec3(0.0f, 0.2f, 0.06f) : s.head() + flat(s.headFwd()) * 0.6f + glm::vec3(-0.3f, -0.4f, 0);
        const glm::vec3 n = safeDir(s.head() - c, glm::vec3(0, 0, 1));
        glm::vec3 right = safeDir(glm::cross(glm::vec3(0, 1, 0), n), glm::vec3(1, 0, 0));
        const glm::vec3 up = glm::cross(n, right);
        const float frac = (float)s.playerHp() / (float)s.playerMaxHp();
        const bool flash = s.invulnerable() > 0 && std::fmod(time * 14.0f, 2.0f) < 1.0f;
        b.boxM(basis(c, right, up), {0.1f, 0.026f, 0.003f}, flash ? DC_RED : DC_WHITE, true);
        b.boxM(basis(c + n * 0.003f, right, up), {0.095f, 0.021f, 0.003f}, DC_BLACK, false);
        if (frac > 0) b.boxM(basis(c + n * 0.006f - right * (0.095f * (1.0f - frac)), right, up), {0.095f * frac, 0.021f, 0.003f}, flash ? DC_RED : DC_EMBER, true);
        b.textCentered("HP " + std::to_string(s.playerHp()) + "/" + std::to_string(s.playerMaxHp()), c + up * 0.05f + n * 0.01f, right, up, 0.005f, DC_WHITE, true);
    }
    // ---- whose turn is it? a banner by your wrist: green YOUR TURN, or a red bar draining as the attack runs out ----
    if (s.playerTurn() || s.enemyTurn()) {
        glm::vec3 c = s.hand(0).active ? s.hand(0).pos + s.hand(0).rot * glm::vec3(0.0f, 0.27f, 0.06f) : s.head() + flat(s.headFwd()) * 0.6f + glm::vec3(-0.3f, -0.3f, 0);
        const glm::vec3 n = safeDir(s.head() - c, glm::vec3(0, 0, 1));
        glm::vec3 right = safeDir(glm::cross(glm::vec3(0, 1, 0), n), glm::vec3(1, 0, 0));
        const glm::vec3 up = glm::cross(n, right);
        const bool mine = s.playerTurn();
        b.boxM(basis(c, right, up), {0.1f, 0.03f, 0.003f}, mine ? DC_GREEN : DC_RED, true);
        b.boxM(basis(c + n * 0.003f, right, up), {0.095f, 0.025f, 0.003f}, DC_BLACK, false);
        if (!mine) b.boxM(basis(c + n * 0.006f - right * (0.09f * (1.0f - s.enemyTurnLeft())), right, up), {0.09f * s.enemyTurnLeft(), 0.008f, 0.003f}, DC_RUBY, true);
        b.textCentered(mine ? "YOUR TURN" : "DODGE!", c + up * (mine ? 0.0f : 0.012f) + n * 0.01f, right, up, 0.0045f, mine ? DC_GREEN : DC_RED, true);
        b.textCentered("TURN " + std::to_string(std::max(1, s.turn() + (mine ? 1 : 0))), c + up * 0.045f + n * 0.01f, right, up, 0.0035f, DC_WHITE, true);
    }
    // ---- your soul shattering ----
    if (s.phase() == Battle::P_DYING) {
        const glm::vec3 c = s.head() + flat(s.headFwd()) * 0.7f + glm::vec3(0, -0.2f, 0);
        for (int i = 0; i < 14; ++i) {
            const float a = i * 0.9f, r = s.deathAmount() * (0.4f + 0.03f * i);
            b.box(c + glm::vec3(std::cos(a) * r, -0.3f * s.deathAmount() * s.deathAmount() + 0.1f * std::sin(a * 3.0f) * s.deathAmount(), std::sin(a) * r), glm::vec3(0.03f), a + time * 4.0f, DC_EMBER, true);
        }
    }
    // ---- wrist buttons, ACT list ----
    for (const StoryButton& bt : s.buttons()) {
        const glm::mat4 M = basis(bt.center, bt.right, bt.up);
        const glm::vec3 n = glm::cross(bt.right, bt.up);
        const int col = !bt.enabled ? DC_STONE : bt.hot ? DC_YELLOW : bt.color;
        b.boxM(M, {bt.halfW + 0.012f, bt.halfH + 0.012f, 0.004f}, col, true);
        b.boxM(basis(bt.center + n * 0.004f, bt.right, bt.up), {bt.halfW, bt.halfH, 0.006f}, DC_BLACK, false);
        const float px = std::min(bt.halfH * 1.2f / 7.0f, bt.halfW * 1.8f / (6.0f * (float)bt.label.size()));
        b.textCentered(bt.label, bt.center + n * 0.014f, bt.right, bt.up, px, col, true);
    }
    // ---- timing bar ----
    if (s.skillActive()) {
        const glm::vec3 c = s.boardCenter(), right = s.boardRight(), up(0, 1, 0);
        const glm::vec3 n = glm::cross(right, up);
        const float hw = 1.2f;
        b.boxM(basis(c, right, up), {hw + 0.03f, 0.25f, 0.004f}, DC_WHITE, true);
        b.boxM(basis(c + n * 0.004f, right, up), {hw, 0.22f, 0.006f}, DC_BLACK, false);
        const float zones[4] = {0.88f, 0.6f, 0.3f, 0.1f};
        const int cols[4] = {DC_RED, DC_AMBER, DC_YELLOW, DC_GREEN};
        for (int i = 0; i < 4; ++i) b.boxM(basis(c + n * (0.012f + 0.003f * i), right, up), {hw * zones[i], 0.16f, 0.002f}, cols[i], true);
        b.boxM(basis(c + n * 0.03f + right * (s.skillCursor() * hw), right, up), {0.025f, 0.2f, 0.01f}, DC_WHITE, true);
        b.textCentered("STOP IT IN THE MIDDLE! TRIGGER OR A", c + up * 0.37f + n * 0.01f, right, up, 0.012f, DC_WHITE, true);
    }
    // ---- lasers ----
    for (int h = 0; h < 2; ++h) {
        if (!s.laserOn(h)) continue;
        const glm::vec3 a = s.hand(h).pos, e = s.laserEnd(h);
        const glm::vec3 dir = safeDir(e - a, glm::vec3(0, 0, -1));
        glm::vec3 u = safeDir(glm::cross(dir, glm::vec3(0, 1, 0)), glm::vec3(1, 0, 0));
        const glm::vec3 v = glm::cross(u, dir);
        const float len = glm::length(e - a);
        glm::mat4 M(glm::vec4(u, 0), glm::vec4(v, 0), glm::vec4(dir, 0), glm::vec4((a + e) * 0.5f, 1));
        b.boxM(M, {0.003f, 0.003f, len * 0.5f}, DC_CYAN, true);
        b.box(e, glm::vec3(0.012f), 0.0f, DC_CYAN, true);
    }
    // ---- dialogue box ----
    if (s.boxVisible()) {
        const glm::vec3 anchor = s.boxAnchor();
        const float dist = glm::length(eye - anchor);
        const float px = std::clamp(0.0042f * dist, 0.013f, 0.034f);
        const std::vector<std::string>& lines = s.boxLines();
        const int n = (int)lines.size();
        const float pad = 8.0f * px, lineH = 10.0f * px;
        const bool label = s.boxIsEnemy();
        const float w = kBoxChars * 6.0f * px + 2 * pad, h = n * lineH + (label ? 9.0f * px : 0.0f) + 2 * pad;
        const glm::vec3 c = anchor + glm::vec3(0, h * 0.5f, 0);
        const glm::vec3 nrm = flat(eye - c);
        const glm::vec3 right(nrm.z, 0, -nrm.x), up(0, 1, 0);
        const float yaw = std::atan2(nrm.x, nrm.z);
        const float edge = 3.0f * px;
        b.box(c, glm::vec3(w * 0.5f + edge, h * 0.5f + edge, 0.012f), yaw, DC_WHITE, true);
        b.box(c + nrm * 0.01f, glm::vec3(w * 0.5f, h * 0.5f, 0.012f), yaw, DC_BLACK, false);
        const glm::vec3 front = c + nrm * 0.026f;
        float top = h * 0.5f - pad;
        if (label) {
            b.text(def.name, front + right * (-w * 0.5f + pad) + up * (top - 7.0f * px * 0.7f), right, up, px * 0.7f, DC_GREEN, true);
            top -= 9.0f * px;
        }
        int remaining = s.shownChars();
        const glm::vec3 origin = front + right * (-w * 0.5f + pad) + up * (top - 7.0f * px);
        for (int i = 0; i < n && remaining > 0; ++i) {
            const std::string part = lines[i].substr(0, (size_t)std::min<int>(remaining, (int)lines[i].size()));
            remaining -= (int)lines[i].size();
            b.text(part, origin - up * (i * lineH), right, up, px, DC_WHITE, true);
        }
    }
}
