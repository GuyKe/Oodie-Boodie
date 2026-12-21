#pragma once
#include <glm/glm.hpp>
#include <string>
#include <vector>

#include "render/gltf_model.h"

// Procedural scenery: palette-coloured boxes and flat-quad text, merged into meshes the level pipeline draws.
// Colours come from a tiny palette texture (each vertex's UV points at a swatch), so one mesh needs no vertex colours.
enum DecorColor {
    DC_WOOD_DARK = 0, DC_WOOD, DC_IRON, DC_BOARD, DC_WHITE, DC_AMBER, DC_CYAN, DC_MAGENTA,
    DC_GREEN, DC_RED, DC_VIOLET, DC_YELLOW, DC_GLASS, DC_TAN, DC_STONE, DC_BLACK,
    DC_PINK, DC_ORANGE, DC_BROWN, DC_TEAL, DC_LAVENDER, DC_MINT, DC_CREAM, DC_DEEP_PURPLE,
    DC_GOLD, DC_MOSS, DC_BONE, DC_RUBY, DC_NAVY, DC_BRICK, DC_SKY, DC_EMBER,
    // 32..63: gore, fur, facility
    DC_BLOOD, DC_BLOOD_BRIGHT, DC_FLESH, DC_GUTS, DC_FUR_BROWN, DC_FUR_GREY, DC_FUR_BLACK, DC_FUR_WHITE,
    DC_FUR_GOLD, DC_FUR_RED, DC_FUR_BLUE, DC_FUR_GREEN, DC_CONCRETE, DC_CONCRETE_DK, DC_RUST, DC_METAL,
    DC_METAL_DK, DC_TILE, DC_TILE_DK, DC_HAZARD, DC_WALL_YEL, DC_CARPET, DC_WATER, DC_WATER_DK,
    DC_NEON_RED, DC_NEON_BLUE, DC_SLIME, DC_DIRT, DC_SAND, DC_GLASS_TEAL, DC_ASH, DC_DIAMOND,
    DC_COUNT
};

struct DecorMesh {
    std::vector<StaticVertex> vertices;
    std::vector<uint32_t> solid;  // lit triangles
    std::vector<uint32_t> glow;   // self-lit triangles (text, lamps, screens)
    void clear() { vertices.clear(); solid.clear(); glow.clear(); }
    bool empty() const { return vertices.empty(); }
};

// Adds `src` to `dst` (indices are shifted).
void appendDecor(DecorMesh& dst, const DecorMesh& src);

GltfImage decorPaletteImage();  // 256x256, one 32x32 swatch per DecorColor (8 per row)

class DecorBuilder {
public:
    // collide: also record the box as collision triangles (see collisionPositions/Indices).
    explicit DecorBuilder(DecorMesh* out) : out_(out) {}
    // Everything emitted afterwards (geometry and collision) is moved by this rigid transform.
    void setTransform(const glm::mat4& t) { xf_ = t; }
    // Adds a finished mesh as it is (already in world space).
    void append(const DecorMesh& m) { appendDecor(*out_, m); }

    // Axis-aligned box rotated by `yaw` (radians, about +Y) around its centre.
    void box(const glm::vec3& center, const glm::vec3& half, float yaw, int color, bool glow = false, bool collide = false);
    // Box under an arbitrary rigid transform (half-extents in the box's own frame).
    void boxM(const glm::mat4& m, const glm::vec3& half, int color, bool glow = false, bool collide = false);
    // Collision only (no drawing): a box rotated by yaw around its centre.
    void colliderBox(const glm::vec3& center, const glm::vec3& half, float yaw);
    // Four-sided pyramid: a square base of half-size `halfBase` in the local x/z plane at y = 0, apex at y = height.
    void pyramid(const glm::mat4& m, const glm::vec2& halfBase, float height, int color, bool glow = false);
    // Octahedron ("gem") with radius r (stretched by the transform).
    void gem(const glm::mat4& m, float r, int color, bool glow = false);
    // Upright prism with `segs` sides, radius r, from y = -halfH to +halfH.
    void cylinder(const glm::mat4& m, float r, float halfH, int segs, int color, bool glow = false);
    // A smooth-shaded unit sphere under an arbitrary transform (scale it for an ellipsoid). lat/lon = rings and segments.
    void sphereM(const glm::mat4& m, int color, bool glow = false, int lat = 6, int lon = 10);
    void ellipsoid(const glm::vec3& center, const glm::vec3& radii, int color, float yaw = 0.0f, bool glow = false, int lat = 6, int lon = 10);
    // A smooth-sided cone frustum from a (radius r0) to b (radius r1); caps = flat discs at the ends.
    void taper(const glm::vec3& a, const glm::vec3& b, float r0, float r1, int segs, int color, bool glow = false, bool caps = true);
    // A taper with round ends: limbs, tentacles, bones.
    void capsule(const glm::vec3& a, const glm::vec3& b, float r, int color, int segs = 8, bool glow = false);
    // One triangle with per-vertex normals, counter-clockwise seen from the front.
    void tri(const glm::vec3& a, const glm::vec3& b, const glm::vec3& c, const glm::vec3& na, const glm::vec3& nb, const glm::vec3& nc, int color, bool glow = false);
    // A flat quad with corners a,b,c,d going round once (normal = (b-a) x (d-a)).
    void quad(const glm::vec3& a, const glm::vec3& b, const glm::vec3& c, const glm::vec3& d, int color, bool glow = false);
    // Flat text made of quads (5x7 block font, upper case). origin = lower-left of the first letter; right/up are unit
    // vectors spanning the text plane; pixel = size of one font pixel. Returns the width used.
    float text(const std::string& s, const glm::vec3& origin, const glm::vec3& right, const glm::vec3& up, float pixel, int color, bool glow = true);
    // Same, but centred on `center` (text block middle) in the plane.
    float textCentered(const std::string& s, const glm::vec3& center, const glm::vec3& right, const glm::vec3& up, float pixel, int color, bool glow = true);
    static float textWidth(const std::string& s, float pixel);
    static float textHeight(float pixel) { return 7.0f * pixel; }

    const std::vector<glm::vec3>& collisionPositions() const { return colPos_; }
    const std::vector<uint32_t>& collisionIndices() const { return colIdx_; }

private:
    void addQuad(const glm::vec3 p[4], const glm::vec3& n, int color, bool glow);
    DecorMesh* out_;
    glm::mat4 xf_{1.0f};
    std::vector<glm::vec3> colPos_;
    std::vector<uint32_t> colIdx_;
};

// Returns the 7 rows of a glyph ('#' lit, '.' dark, 5 columns), or nullptr if the character has none.
const char* const* fontGlyph(char c);
