#include "game/ui.h"

#include "audio/audio.h"

using glm::vec3;
static const vec3 X(1, 0, 0), Y(0, 1, 0), Z(0, 0, 1);

void Ui::frame(const HandIn hands[2], std::vector<GameEvent>* ev) {
    ev_ = ev;
    id_ = 0;
    for (int h = 0; h < 2; ++h) {
        hand_[h] = hands[h];
        const bool d = hands[h].active && hands[h].trigger > 0.6f;
        click_[h] = d && !was_[h];
        was_[h] = d;
        dir_[h] = glm::normalize(hands[h].rot * vec3(0, -0.35f, -1));
        tip_[h] = hands[h].pos + dir_[h] * 0.10f;
        lastHover_[h] = hover_[h];
        hover_[h] = -1;
        wasIn_[h] = in_[h];
        in_[h] = false;
        poke_[h] = false;
        used_[h] = false;
    }
}
void Ui::begin(Builder& b, const vec3& pos, float yaw, float w, float h, const std::string& title, const vec3& accent) {
    b_ = &b;
    pos_ = pos;
    x_ = {std::cos(yaw), 0, -std::sin(yaw)};
    n_ = {std::sin(yaw), 0, std::cos(yaw)};
    hw_ = w / 2;
    hh_ = h / 2;
    accent_ = accent;
    {
        auto s = b.at(pos, yaw);
        b.box({0, 0, -0.035f}, {hw_ + 0.03f, hh_ + 0.03f, 0.03f}, Mat(M_METAL, vec3(0.3f, 0.32f, 0.35f), 0.5f, 1), 0.015f);
        b.box({0, 0, -0.006f}, {hw_, hh_, 0.004f}, Mat(M_PLAIN, vec3(0.025f, 0.035f, 0.045f) + accent * 0.02f, 0, 1, 0.8f), 0);
        for (int i = -1; i <= 1; i += 2) b.box({0, i * (hh_ + 0.004f), 0.0f}, {hw_, 0.005f, 0.005f}, Glow(accent, 2.5f), 0);
    }
    for (int k = 0; k < 2; ++k) {
        const vec3 d = tip_[k] - pos;
        hx_[k] = glm::dot(d, x_);
        hy_[k] = d.y;
        const float dist = glm::dot(d, n_);
        hd_[k] = 1e9f;
        const bool over = std::fabs(hx_[k]) < hw_ + 0.05f && std::fabs(hy_[k]) < hh_ + 0.05f;
        if (hand_[k].active && over && dist < 0.10f && dist > -0.18f) {   // close enough to touch
            hd_[k] = 0;
            in_[k] = dist < 0.025f;
            poke_[k] = in_[k] && !wasIn_[k];
        } else if (hand_[k].active && dist > 0) {
            const float den = glm::dot(dir_[k], n_);
            if (den < -0.12f) {
                const float t = -dist / den;
                const vec3 p = d + dir_[k] * t;
                if (t < 4.5f) { hx_[k] = glm::dot(p, x_); hy_[k] = p.y; hd_[k] = t; }
            }
        }
        if (std::fabs(hx_[k]) > hw_ || std::fabs(hy_[k]) > hh_) hd_[k] = 1e9f;
    }
    if (!title.empty()) text(0, hh_ - 0.075f, 0.06f, title, accent, 0, 1.6f);
}
bool Ui::button(float x, float y, float w, float h, const std::string& label, const vec3& col, bool enabled, bool lit) {
    const int id = ++id_;
    bool over = false, hit = false;
    for (int k = 0; k < 2; ++k) {
        if (hd_[k] > 1e8f || std::fabs(hx_[k] - x) > w / 2 || std::fabs(hy_[k] - y) > h / 2) continue;
        over = true;
        hover_[k] = id;
        if (enabled && lastHover_[k] != id && ev_) ev_->push_back({GameEvent::Haptic, k, {}, 0.15f});
        if ((click_[k] || poke_[k]) && !used_[k]) { used_[k] = true; hit = true; if (ev_) ev_->push_back({GameEvent::Haptic, k, {}, 0.6f}); }
    }
    const vec3 c = pos_ + x_ * x + Y * y;
    const float g = !enabled ? 0.15f : lit ? 1.5f : over ? 1.1f : 0.45f;
    {
        auto s = b_->at(c, std::atan2(n_.x, n_.z));
        b_->box({0, 0, 0.004f}, {w / 2, h / 2, over && enabled ? 0.014f : 0.010f}, Mat(M_PLAIN, enabled ? col * (over ? 0.75f : 0.5f) : vec3(0.12f), 0.1f, 1, g), 0.006f);
    }
    float th = std::min(h * 0.42f, 0.09f);
    const float tw = Builder::textWidth(label, th);
    if (tw > w * 0.9f) th *= w * 0.9f / tw;
    b_->text(label, c + n_ * 0.022f, x_, Y, th, enabled ? vec3(1) : vec3(0.4f), enabled ? 0.8f : 0);
    if (hit && ev_) { GameEvent e{GameEvent::Sfx, enabled ? SND_SELECT : SND_BUZZ, c}; e.positional = true; ev_->push_back(e); }
    return hit && enabled;
}
void Ui::text(float x, float y, float h, const std::string& s, const vec3& col, int align, float glow) { b_->text(s, pos_ + x_ * x + Y * y + n_ * 0.004f, x_, Y, h, col, glow, align); }
void Ui::bar(float x, float y, float w, float h, float v, const vec3& col) {
    auto s = b_->at(pos_ + x_ * x + Y * y, std::atan2(n_.x, n_.z));
    v = std::clamp(v, 0.0f, 1.0f);
    b_->box({0, 0, 0.002f}, {w / 2, h / 2, 0.003f}, Mat(M_PLAIN, vec3(0.08f)), 0);
    if (v > 0) b_->box({-w / 2 + w * v / 2, 0, 0.006f}, {w * v / 2, h / 2, 0.003f}, Glow(col, 1.2f), 0);
}
void Ui::end() {
    for (int k = 0; k < 2; ++k) {
        if (hd_[k] > 1e8f || hd_[k] <= 0) continue;
        const vec3 p = pos_ + x_ * hx_[k] + Y * hy_[k] + n_ * 0.012f;
        b_->cyl(tip_[k], p, 0.0022f, 0.0012f, 5, Glow(glm::mix(accent_, vec3(1), 0.4f), 2.5f), false);
        b_->sphere(p, vec3(0.009f), Glow(accent_, 5), 4, 6);
    }
}
