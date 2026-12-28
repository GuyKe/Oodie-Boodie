#pragma once
#include "game/types.h"
#include "render/build.h"

struct Map;

// The furniture of the facility. Everything stands on y = 0 and faces +z; place it with `auto s = b.at(pos, yaw);`.
namespace prop {
extern const Mat Steel, Dark, Black, White, Rubber, Wood, Rust, Yellow, Red, Green, Blue, Card, Glass;
void crate(Builder& b, float s, Rng& r);
void boxes(Builder& b, Rng& r);                 // a pile of cardboard boxes
void barrel(Builder& b, const glm::vec3& col, bool hazard = false);
void pallet(Builder& b);
void rack(Builder& b, float w, float h, Rng& r); // warehouse shelving with stock on it
void shelf(Builder& b, float w, float h, Rng& r, int kind);   // 0 books and binders, 1 jars, 2 toys, 3 tools and parts
void desk(Builder& b, Rng& r);
void chair(Builder& b, const glm::vec3& col);
void stool(Builder& b, const glm::vec3& col);
void monitor(Builder& b, const glm::vec3& screen, float w = 0.5f, bool broken = false);
void cabinet(Builder& b, Rng& r);
void lockers(Builder& b, int n, const glm::vec3& col, Rng& r);
void bench(Builder& b, float w);
void table(Builder& b, float w, float d, const Mat& top);
void diner(Builder& b, Rng& r);                 // cafeteria table with benches and trays
void vending(Builder& b, const glm::vec3& col, const std::string& name);
void arcade(Builder& b, const glm::vec3& col, const std::string& name);
void counter(Builder& b, float w, const Mat& front);
void stove(Builder& b);
void fridge(Builder& b);
void sink(Builder& b);
void toilet(Builder& b);
void bin(Builder& b, const glm::vec3& col);
void bags(Builder& b, Rng& r);
void server(Builder& b, Rng& r);
void console(Builder& b, float w, Rng& r);      // sloped control desk with screens
void generator(Builder& b);
void reactor(Builder& b, float h);
void tank(Builder& b, float r, float h, const glm::vec3& liquid, int content);   // 0 empty, 1 a shape floating in it
void labBench(Builder& b, float w, Rng& r);
void surgery(Builder& b);
void bed(Builder& b, bool blood);
void ivStand(Builder& b);
void forklift(Builder& b);
void workbench(Builder& b, Rng& r);
void spool(Builder& b);
void sofa(Builder& b, float w, const glm::vec3& col);
void plant(Builder& b, Rng& r);
void cone(Builder& b);
void barrier(Builder& b);
void sandbags(Builder& b, Rng& r);
void extinguisher(Builder& b);
void fuseBox(Builder& b, Rng& r);
void camera(Builder& b);
void beacon(Builder& b, const glm::vec3& col);
void rubble(Builder& b, float s, Rng& r);
void bones(Builder& b, Rng& r);
void growth(Builder& b, float s, Rng& r);       // flesh on the floor
void crystals(Builder& b, float s, const glm::vec3& col, Rng& r);
void plushie(Builder& b, const glm::vec3& col, float s, Rng& r);
void conveyor(Builder& b, float len, Rng& r);
void clawMachine(Builder& b, Rng& r);
void gear(Builder& b, float r, const Mat& m);
void valvePipe(Builder& b, float h, Rng& r);
void cage(Builder& b, float w, float d, float h, Rng& r);
void cart(Builder& b, Rng& r);
void railing(Builder& b, float w);
void platform(Builder& b, float w, float d, float h, bool legs = true);
void screenWall(Builder& b, int cols, int rows, Rng& r);
void board(Builder& b, float w, float h, const std::string& title, const std::vector<std::string>& lines);
void clock(Builder& b);
void rug(Builder& b, float w, float d, const glm::vec3& a, const glm::vec3& c);
void hatStand(Builder& b);
void spotRig(Builder& b, float w);
void minecart(Builder& b, Rng& r);
void rails(Builder& b, float len);
void web(Builder& b, float s);                  // corner cobweb; origin = the corner under the ceiling
void toolbox(Builder& b);
void lantern(Builder& b);
void bodyBag(Builder& b, Rng& r);
void drain(Builder& b);
void litter(Builder& b, Rng& r);                // one small thing on the floor
void fixture(Builder& b, int kind, Rng& r);     // something screwed to a wall; the origin is its middle
void hooks(Builder& b, float drop, Rng& r);     // origin = ceiling
void altar(Builder& b, Rng& r);                 // where the heart lies
constexpr int kFixtures = 11;
}  // namespace prop
