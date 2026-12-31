#pragma once
#include <cstdint>

// Layers of the environment texture arrays (assets/tex/mat_NN.jpg + nrm_NN.jpg), in the order tools/make_textures.py writes them.
enum MatLayer : uint8_t {
    M_PLAIN, M_CONCRETE, M_FLOOR, M_PANEL, M_METAL, M_TREAD, M_GRATE, M_TILE, M_WALLTILE, M_RUST, M_WOOD, M_HAZARD, M_CORRUGATED, M_CEILING,
    M_CARDBOARD, M_FABRIC, M_BRICK, M_VENT, M_RUBBER, M_ROCK, M_SERVER, M_FLESH, M_CIRCUIT, M_WALLPAPER, M_CHECKER, M_SOIL, M_GOLD,
    // whole worlds, wrapped round a sphere (colour; in nrm: r = water, b = what shines by itself). world.frag knows the first one by number.
    M_P_MOON, M_P_EARTH, M_P_ICE, M_P_LAVA, M_P_GIANT, M_P_GIANT2, M_P_DARK, M_COUNT,
    M_SKY = 250   // the sky itself: the galaxy behind whatever air there is (not a layer of its own)
};
// Decals with alpha (assets/tex/dec_NN.png).
enum DecalLayer : uint8_t {
    D_SOFT, D_CONE, D_GRIME, D_STAIN, D_RUST, D_BLOOD, D_SMEAR, D_HAND, D_CLAW, D_CRACK, D_SCORCH, D_PUDDLE, D_EDGE, D_SHADOW, D_WEB, D_PAPER, D_GLASS, D_MOSS, D_SPARK,
    D_POSTER_HEAR, D_POSTER_QUIET, D_POSTER_PLUSH, D_POSTER_FRUIT, D_POSTER_VOLT, D_POSTER_BIO, D_POSTER_EXIT, D_POSTER_GEMS,
    D_POOL, D_SPRAY, D_DRIP, D_SPECK, D_TRAIL,
    D_THUMB, D_PANE,   // a picture of the facility, and the pane of a hologram
    D_THUMB2,          // a picture of the Monk Games dormitory
    D_CLOUDS, D_HALO, D_NEBULA,   // the weather round a world, its air, gas between the stars
    D_THUMB3, D_THUMB4,           // Incursion and Last Stand
    D_THUMB5,                     // Event Horizon
    D_COUNT,
    D_WEATHER = 254,   // real clouds, from the big pictures of the worlds (repeats)
    D_FONT = 255   // glyphs come from the distance-field font instead
};
