#pragma once
#include <string>

#include "game/types.h"
#include "render/build.h"

// Panels on walls and stands. Everything is drawn and tested in the same call: point with a hand and pull the trigger,
// or poke a button with a fingertip.
class Ui {
public:
    void frame(const HandIn hands[2], std::vector<GameEvent>* ev);   // once per frame, before any panel
    void begin(Builder& b, const glm::vec3& pos, float yaw, float w, float h, const std::string& title, const glm::vec3& accent);
    bool button(float x, float y, float w, float h, const std::string& label, const glm::vec3& col, bool enabled = true, bool lit = false);   // centre, panel units = metres
    void text(float x, float y, float h, const std::string& s, const glm::vec3& col = glm::vec3(0.9f), int align = 0, float glow = 0.6f);
    void bar(float x, float y, float w, float h, float v, const glm::vec3& col);
    void end();
private:
    HandIn hand_[2];
    bool click_[2] = {}, was_[2] = {}, poke_[2] = {}, used_[2] = {}, wasIn_[2] = {}, in_[2] = {};
    int hover_[2] = {-1, -1}, lastHover_[2] = {-1, -1}, id_ = 0;
    float hx_[2]{}, hy_[2]{}, hd_[2]{};
    float hw_ = 1, hh_ = 1;
    glm::vec3 pos_{0}, x_{1, 0, 0}, n_{0, 0, 1};
    glm::vec3 tip_[2]{}, dir_[2]{};
    glm::vec3 accent_{1};
    Builder* b_ = nullptr;
    std::vector<GameEvent>* ev_ = nullptr;
};
