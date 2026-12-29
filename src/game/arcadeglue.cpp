// What passes between the Game and the monkey games.
#include "audio/audio.h"
#include "game/game.h"

arcade::Ctx Game::arcadeCtx(float dt) {
    arcade::Ctx c;
    c.dt = dt;
    c.time = time_;
    c.head = in_.head;
    c.look = in_.look;
    for (int h = 0; h < 2; ++h) c.hands[h] = in_.hands[h];
    c.rng = &rng_;
    c.save = &save_;
    c.ev = &ev_;
    return c;
}
void Game::arcadeApply(arcade::Ctx& c) {
    if (!c.say.empty()) say(c.say, c.sayFor);
    if (!c.card.empty()) card(c.card, c.cardSub, c.cardFor, c.cardCol);
    saveWanted_ |= c.saveWanted;
}
void Game::arcadeUpdate(float dt) {
    arcade::Ctx c = arcadeCtx(dt);
    for (int h = 0; h < 2; ++h) {
        const bool grip = in_.hands[h].gripping();
        c.grab[h] = grip && !arcadeGrip_[h] && !hobs_.open;
        arcadeGrip_[h] = grip;
    }
    const bool pull = in_.hands[1].shooting();
    c.fire = pull && !arcadeTrigger_ && !hobs_.open;
    arcadeTrigger_ = pull;
    arcade::Mini* g = mini(zone_);
    if (travel_ < 0) g->update(c, maps_[zone_]);
    if (arcadeWalls_ != g->wallsNow) { arcadeWalls_ = g->wallsNow; doorsDirty_ = true; }
    arcadeApply(c);
    const int want = g->band() ? MUS_NONE : g->tense() ? MUS_CHASE : zone_ == Z_JUNGLE ? MUS_BASE : g->tune();
    if (music_ != want) { music_ = want; ev_.push_back({GameEvent::Music, want}); }
}
