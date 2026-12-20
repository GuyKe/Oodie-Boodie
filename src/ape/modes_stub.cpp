#include "ape/modes.h"
namespace {
class Stub : public Mode {
public:
    Stub(int z, int d) : z_(z), d_(d) {}
    const char* name() const override { return "stub"; }
    int zone() const override { return z_; }
    int door() const override { return d_; }
    int musicId() const override { return MUS_BASE; }
    void buildMap() override { Geo g(&map_.mesh); g.floorSlab(-10, -10, 10, 10, 0, DC_CONCRETE); g.b.box({0, 1, 0}, {1, 1, 1}, 0, DC_RED); map_.take(g); }
    void begin(ModeCtx& c) override { startRun(c); c.teleport(zoneOrigin(z_)); }
    void update(ModeCtx& c) override { tickBase(c); if (t_ > 5) finish(c, true); }
    void draw(DecorBuilder&, const glm::vec3&, float) const override {}
    std::vector<std::string> hud(const glm::vec3&) const override { return {"STUB"}; }
    int z_, d_;
};
}
std::unique_ptr<Mode> makeHuntMode() { return std::make_unique<Stub>(Z_WAREHOUSE, D_HUNT); }
std::unique_ptr<Mode> makeBaseMode() { return std::make_unique<Stub>(Z_BASE, D_BASE); }
std::unique_ptr<Mode> makeSplashMode() { return std::make_unique<Stub>(Z_SPLASH, D_SPLASH); }
std::unique_ptr<Mode> makeGamesMode() { return std::make_unique<Stub>(Z_GAMES, D_GAMES); }
std::unique_ptr<Mode> makeRivalryMode() { return std::make_unique<Stub>(Z_RIVALRY, D_RIVALRY); }
std::unique_ptr<Mode> makeBackroomsMode() { return std::make_unique<Stub>(Z_BACKROOMS, D_BACKROOMS); }
