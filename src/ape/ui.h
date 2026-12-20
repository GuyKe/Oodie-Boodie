#pragma once
#include <string>
#include <vector>

#include "ape/types.h"
#include "decor/decor.h"

// Floating screens you point at with a laser from either hand and click with the trigger. Pure logic + geometry.
struct UiButton {
    int id = 0;
    std::string label;
    float x = 0, y = 0, hw = 0.3f, hh = 0.07f;   // centre and half size in the panel plane (metres)
    int color = DC_WHITE;
    bool enabled = true;
    bool selected = false;
};
struct UiLine {
    std::string text;
    float x = 0, y = 0, pixel = 0.011f;
    int color = DC_WHITE;
    bool centered = true;
};
struct UiPanel {
    int id = 0;
    glm::vec3 center{0}, right{1, 0, 0}, up{0, 1, 0};
    float hw = 0.9f, hh = 0.6f;
    std::string title;
    int accent = DC_CYAN;
    bool visible = true;
    std::vector<UiLine> lines;
    std::vector<UiButton> buttons;
    float maxDistance = 14.0f;   // not drawn / pointable from farther away

    glm::vec3 normal() const { return glm::normalize(glm::cross(right, up)); }
    glm::vec3 at(float x, float y, float z = 0) const { return center + right * x + up * y + normal() * z; }
    void faceYaw(float yaw);                       // turn the panel to look along the horizontal direction (yaw 0 = +Z)
    void faceHead(const glm::vec3& head, const glm::vec3& fwd, float distance, float yOffset = -0.05f);   // float in front of the player
    void clearContent() { lines.clear(); buttons.clear(); }
    UiButton* button(int id) { for (auto& b : buttons) if (b.id == id) return &b; return nullptr; }
    void text(const std::string& s, float x, float y, float pixel = 0.011f, int color = DC_WHITE, bool centered = true) { lines.push_back({s, x, y, pixel, color, centered}); }
    void add(int id, const std::string& label, float x, float y, float hw, float hh, int color = DC_WHITE, bool enabled = true) {
        UiButton b; b.id = id; b.label = label; b.x = x; b.y = y; b.hw = hw; b.hh = hh; b.color = color; b.enabled = enabled; buttons.push_back(b);
    }
};

struct UiClick {
    int panel = 0, button = 0, hand = 0;
};

class Ui {
public:
    UiPanel& panel(int id);                  // creates it when missing
    UiPanel* find(int id);
    void remove(int id);
    void clear() { panels_.clear(); clicks_.clear(); }
    // lasers: both hands. Returns nothing; read takeClicks().
    void update(float dt, const glm::vec3& head, const HandIn hands[2], std::vector<GameEvent>& events);
    std::vector<UiClick> takeClicks() { std::vector<UiClick> c; c.swap(clicks_); return c; }
    void draw(DecorBuilder& b, const glm::vec3& eye, float time) const;
    bool pointing(int hand) const { return aim_[hand].panel != 0; }
    // test helper: a click on a button, as if a laser pulled the trigger
    void click(int panelId, int buttonId) { clicks_.push_back({panelId, buttonId, 0}); }
    const std::vector<UiPanel>& panels() const { return panels_; }
    glm::vec3 buttonWorld(int panelId, int buttonId) const;

private:
    struct Aim { int panel = 0, button = 0; glm::vec3 point{0}; bool hit = false; };
    std::vector<UiPanel> panels_;
    std::vector<UiClick> clicks_;
    Aim aim_[2];
    bool prevTrigger_[2] = {false, false};
    float clock_ = 0;
};
