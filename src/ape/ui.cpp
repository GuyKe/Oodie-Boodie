#include "ape/ui.h"

#include <glm/gtc/matrix_transform.hpp>

#include "audio/audio.h"

using glm::vec3;

void UiPanel::faceYaw(float yaw) {
    // a panel looking along (sin yaw, 0, cos yaw): its normal points at the viewer, i.e. back along that direction
    const vec3 n(-std::sin(yaw), 0, -std::cos(yaw));
    right = glm::normalize(glm::cross(vec3(0, 1, 0), n));
    up = vec3(0, 1, 0);
    // normal() = right x up must equal n: right x up = (cross(up_world, n)) x up = ... fix the sign
    if (glm::dot(glm::cross(right, up), n) < 0) right = -right;
}

void UiPanel::faceHead(const vec3& head, const vec3& fwd, float distance, float yOffset) {
    vec3 f = flat(fwd);
    f = glm::length(f) > 1e-3f ? glm::normalize(f) : vec3(0, 0, -1);
    center = head + f * distance + vec3(0, yOffset, 0);
    faceYaw(std::atan2(f.x, f.z));
}

UiPanel& Ui::panel(int id) {
    for (UiPanel& p : panels_) if (p.id == id) return p;
    UiPanel p;
    p.id = id;
    panels_.push_back(p);
    return panels_.back();
}
UiPanel* Ui::find(int id) {
    for (UiPanel& p : panels_) if (p.id == id) return &p;
    return nullptr;
}
void Ui::remove(int id) {
    panels_.erase(std::remove_if(panels_.begin(), panels_.end(), [&](const UiPanel& p) { return p.id == id; }), panels_.end());
}

vec3 Ui::buttonWorld(int panelId, int buttonId) const {
    for (const UiPanel& p : panels_)
        if (p.id == panelId)
            for (const UiButton& b : p.buttons) if (b.id == buttonId) return p.at(b.x, b.y, 0.02f);
    return vec3(0);
}

void Ui::update(float dt, const vec3& head, const HandIn hands[2], std::vector<GameEvent>& ev) {
    clock_ += dt;
    for (int h = 0; h < 2; ++h) {
        Aim a;
        const HandIn& hd = hands[h];
        if (hd.active) {
            const vec3 o = hd.pos, d = hd.forward();
            float bestT = 8.0f;
            for (const UiPanel& p : panels_) {
                if (!p.visible || glm::length(p.center - head) > p.maxDistance) continue;
                const vec3 n = p.normal();
                const float den = glm::dot(d, n);
                if (std::fabs(den) < 1e-4f) continue;
                const float t = glm::dot(p.center - o, n) / den;
                if (t < 0.05f || t > bestT) continue;
                const vec3 pt = o + d * t, rel = pt - p.center;
                const float x = glm::dot(rel, p.right), y = glm::dot(rel, p.up);
                if (std::fabs(x) > p.hw || std::fabs(y) > p.hh) continue;
                bestT = t;
                a.panel = p.id;
                a.point = pt;
                a.hit = true;
                a.button = 0;
                for (const UiButton& b : p.buttons)
                    if (b.enabled && std::fabs(x - b.x) <= b.hw && std::fabs(y - b.y) <= b.hh) { a.button = b.id; break; }
            }
        }
        if (a.button && a.button != aim_[h].button) {
            GameEvent e; e.type = GameEvent::Sfx; e.id = SND_SELECT; e.gain = 0.5f; ev.push_back(e);
            GameEvent hp; hp.type = GameEvent::Haptic; hp.id = h; hp.amount = 0.15f; ev.push_back(hp);
        }
        const bool trig = hd.active && hd.trigger > 0.7f;
        if (trig && !prevTrigger_[h] && a.button) {
            clicks_.push_back({a.panel, a.button, h});
            GameEvent e; e.type = GameEvent::Sfx; e.id = SND_CONFIRM; e.gain = 0.6f; ev.push_back(e);
            GameEvent hp; hp.type = GameEvent::Haptic; hp.id = h; hp.amount = 0.5f; ev.push_back(hp);
        }
        prevTrigger_[h] = trig;
        aim_[h] = a;
    }
}

void Ui::draw(DecorBuilder& b, const vec3& eye, float time) const {
    for (const UiPanel& p : panels_) {
        if (!p.visible || glm::length(p.center - eye) > p.maxDistance) continue;
        const vec3 n = p.normal();
        // backing plate with a coloured frame
        const float yaw = std::atan2(-p.right.z, p.right.x);
        b.box(p.center - n * 0.012f, {p.hw + 0.035f, p.hh + 0.035f, 0.006f}, yaw, p.accent, true);
        b.box(p.center, {p.hw, p.hh, 0.01f}, yaw, DC_BOARD);
        for (int s = -1; s <= 1; s += 2) b.box(p.at(0, p.hh * s, 0.008f), {p.hw, 0.004f, 0.002f}, yaw, p.accent, true);
        if (!p.title.empty()) b.textCentered(p.title, p.at(0, p.hh - 0.1f, 0.015f), p.right, p.up, 0.0145f, p.accent, true);
        for (const UiLine& l : p.lines) {
            const vec3 c = p.at(l.x, l.y, 0.015f);
            if (l.centered) b.textCentered(l.text, c, p.right, p.up, l.pixel, l.color, true);
            else b.text(l.text, c - p.up * (DecorBuilder::textHeight(l.pixel) * 0.5f), p.right, p.up, l.pixel, l.color, true);
        }
        for (const UiButton& bt : p.buttons) {
            bool hot = false;
            for (int h = 0; h < 2; ++h) hot |= aim_[h].panel == p.id && aim_[h].button == bt.id;
            const int edge = !bt.enabled ? DC_CONCRETE_DK : (hot ? DC_YELLOW : (bt.selected ? DC_GREEN : bt.color));
            const vec3 c = p.at(bt.x, bt.y, 0.014f);
            b.box(c, {bt.hw, bt.hh, 0.006f}, yaw, edge, hot || bt.selected);
            b.box(c + n * 0.004f, {bt.hw - 0.012f, bt.hh - 0.012f, 0.004f}, yaw, hot ? DC_CONCRETE_DK : DC_BOARD);
            const float px = std::min(0.0135f, (bt.hw * 2 - 0.04f) / std::max(1.0f, DecorBuilder::textWidth(bt.label, 1.0f)));
            b.textCentered(bt.label, c + n * 0.011f, p.right, p.up, std::max(px, 0.005f), bt.enabled ? (hot ? DC_YELLOW : DC_WHITE) : DC_CONCRETE, true);
        }
    }
    // the lasers
    for (int h = 0; h < 2; ++h) {
        if (!aim_[h].hit) continue;
        const vec3 pt = aim_[h].point;
        b.sphereM(glm::translate(glm::mat4(1.0f), pt + (eye - pt) * 0.01f) * glm::scale(glm::mat4(1.0f), vec3(0.012f)), aim_[h].button ? DC_YELLOW : DC_CYAN, true, 3, 6);
    }
    (void)time;
}
