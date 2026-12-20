#include "ape/enemy.h"

using glm::vec3;

void Enemy::place(int k, const vec3& p, float yaw) {
    kind = k;
    body = BotApe();
    body.place(p, yaw);
    home = target = p;
    state = k == M_CRAWLER ? HANG : (k == M_STILLBORN || k == M_LINGERER ? FROZEN : PATROL);
    hp = 60;
    alive = true;
    if (k == E_INFECTED) {
        body.fig.look.fur = DC_FUR_GREY;
        body.fig.look.helmet = true;
        body.fig.look.glowEyes = true;
        body.fig.look.eye = DC_NEON_RED;
        body.fig.scale = 1.25f;
    }
}

float Enemy::speedOf() const {
    switch (kind) {
    case M_HOLLOW: return state == CHASE ? 4.4f : state == INVESTIGATE ? 3.3f : 1.8f;
    case M_STILLBORN: return 3.6f;
    case M_CRAWLER: return 5.6f;
    case M_LINGERER: return 3.0f;
    case E_INFECTED: return state == CHASE ? 4.2f : 1.6f;
    default: return 3.0f;
    }
}

bool Enemy::hurt(ModeCtx& c, float dmg, const vec3& dir) {
    if (kind != E_INFECTED || !alive) return false;
    hp -= dmg;
    hitFlash = 0.25f;
    c.gore->blood(body.fig.pos, dir, 16, 4.0f, 0.5f);
    c.sfx(SND_HIT, body.fig.pos, 1.0f);
    stun = 0.5f;
    state = CHASE;
    lastSeen = c.head;
    timer = 6;
    if (hp <= 0) {
        alive = false;
        body.fig.hasHead = true;
        c.gore->burst(body.fig, dir * 2.0f);
        c.sfx(SND_SPLAT, body.fig.pos, 1.0f);
        c.sfx(SND_SQUELCH, body.fig.pos, 0.8f);
    }
    return true;
}

bool Enemy::update(ModeCtx& c, const EnemyEnv& env, Rng& rng) {
    if (!alive) return false;
    const float dt = c.dt;
    hitFlash = std::max(0.0f, hitFlash - dt);
    stun = std::max(0.0f, stun - dt);
    if (stun > 0) return false;
    const vec3 p = body.nav.pos;
    const float dist = xzDist(p, c.head);
    const vec3 chest = p + vec3(0, kind == M_CRAWLER ? 0.4f : 1.4f, 0);
    const bool los = dist < 30.0f && canSee(c.world, chest, c.head);
    const vec3 toMe = c.head - chest;
    const bool watched = los && glm::dot(glm::normalize(toMe) * -1.0f, glm::normalize(env.look)) > 0.35f;   // the player faces it
    const vec3 before = p;
    auto randomNode = [&] { return env.nav->size() ? env.nav->at(rng.i((int)env.nav->size())) : p; };
    mouth = approach(mouth, state == CHASE ? 1.0f : 0.0f, dt * 4.0f);

    switch (kind) {
    case M_HOLLOW:
    case E_INFECTED: {
        const bool sees = los && dist < (kind == E_INFECTED ? 13.0f : 11.0f);
        const bool hears = env.noise > 0 && dist < env.noise;
        if (sees) { if (state != CHASE) { c.sfx(kind == M_HOLLOW ? SND_SHRIEK : SND_ROAR, p, 1.0f); c.haptic(-1, 0.5f); } state = CHASE; timer = 5.0f; lastSeen = c.head; }
        else if (state == CHASE) { timer -= dt; if (timer <= 0) { state = INVESTIGATE; target = lastSeen; } }
        if (hears && state != CHASE) { if (state != INVESTIGATE && kind == M_HOLLOW) c.sfx(SND_HUM, p, 0.8f); state = INVESTIGATE; target = c.head; }
        if (state == PATROL) { if (body.arrived(target, 1.0f) || timer <= 0) { target = randomNode(); timer = rng.range(8, 14); } timer -= dt; }
        if (state == CHASE) target = sees ? c.head : lastSeen;
        body.walk(*env.nav, c.world, target, speedOf(), dt, 0);
        if (state == INVESTIGATE && body.arrived(target, 1.2f)) { state = PATROL; timer = 0; }
        if (state == CHASE && dist < 1.1f) {
            if (kind == E_INFECTED) { attack += dt; if (attack > 0.7f) return true; }
            else return true;
        } else attack = 0;
        break;
    }
    case M_STILLBORN:
    case M_LINGERER: {
        // moves only when it is not being looked at
        if (watched) { state = FROZEN; mouth = 0; break; }
        state = CHASE;
        const float sp = speedOf() * (dist > 25 ? 1.6f : 1.0f);
        body.walk(*env.nav, c.world, c.head, sp, dt, 0);
        step -= glm::length(body.nav.pos - before);
        if (step <= 0) { step = 1.6f; c.sfx(SND_CLICK, p, 0.6f, 0.8f + 0.4f * rng.f()); }
        if (dist < 0.9f) return true;
        break;
    }
    case M_CRAWLER: {
        if (state == HANG) {
            if (dist < 4.5f && los) { state = CHASE; timer = 7.0f; c.sfx(SND_SKITTER, p, 1.0f); c.sfx(SND_SHRIEK, p, 0.8f); body.nav.pos.y = 0; }
            break;
        }
        timer -= dt;
        body.walk(*env.nav, c.world, c.head, speedOf(), dt, 0);
        if (dist < 0.8f) return true;
        if (timer <= 0 && dist > 12.0f) { state = HANG; body.place(home, 0); }
        break;
    }
    default: break;
    }
    stride += glm::length(body.nav.pos - before) * 0.4f;
    return false;
}

void Enemy::draw(DecorBuilder& b, float time) const {
    if (!alive) return;
    const vec3 p = body.nav.pos;
    if (kind == E_INFECTED) {
        ApeFigure f = body.fig;
        f.mouth = mouth;
        f.flash = hitFlash * 4.0f;
        drawApe(b, f, p);
        return;
    }
    float a1 = mouth, a2 = stride;
    if (kind == M_STILLBORN) a1 = state == FROZEN ? 0.0f : 1.0f;
    if (kind == M_CRAWLER) { a1 = stride; a2 = state == HANG ? 1.0f : 0.0f; }
    if (kind == M_LINGERER) a1 = state == CHASE ? 1.0f : 0.2f;
    drawMonster(b, kind, p, body.fig.yaw, time, a1, a2);
}
