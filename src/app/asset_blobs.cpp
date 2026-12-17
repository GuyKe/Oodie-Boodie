#include "asset_blobs.h"

// OODIE_ASSET_DIR is the absolute path of assets/, set by CMake.
#define OODIE_EMBED(sym, file)                          \
    __asm__(".section .rodata\n"                        \
            ".balign 16\n"                              \
            ".global oodie_" #sym "_begin\n"            \
            "oodie_" #sym "_begin:\n"                   \
            ".incbin \"" OODIE_ASSET_DIR "/" file "\"\n" \
            ".global oodie_" #sym "_end\n"              \
            "oodie_" #sym "_end:\n"                     \
            ".byte 0\n"                                 \
            ".previous\n");                             \
    extern "C" const uint8_t oodie_##sym##_begin[];     \
    extern "C" const uint8_t oodie_##sym##_end[];

OODIE_EMBED(blip1, "audio/flower_blip_1.wav")
OODIE_EMBED(blip2, "audio/flower_blip_2.wav")
OODIE_EMBED(blip3, "audio/flower_blip_3.wav")
OODIE_EMBED(blip4, "audio/flower_blip_4.wav")
OODIE_EMBED(blipsweet, "audio/flower_blip_sweet.wav")
OODIE_EMBED(evil1, "audio/flower_evil_blip_1.wav")
OODIE_EMBED(evil2, "audio/flower_evil_blip_2.wav")
OODIE_EMBED(opening, "audio/opening_theme.mp3")
OODIE_EMBED(friendly, "audio/friendly_theme.mp3")
OODIE_EMBED(snappy, "venus_flytrap.glb")
OODIE_EMBED(mmenu, "audio/music_menu.wav")
OODIE_EMBED(mruins, "audio/music_ruins.wav")
OODIE_EMBED(mbattle, "audio/music_battle.wav")
OODIE_EMBED(mboss, "audio/music_boss.wav")
OODIE_EMBED(mglow, "audio/music_glow.wav")
OODIE_EMBED(mfinale, "audio/music_finale.wav")

Blob getBlob(BlobId id) {
#define OODIE_BLOB(sym) return {oodie_##sym##_begin, (size_t)(oodie_##sym##_end - oodie_##sym##_begin)};
    switch (id) {
    case BLOB_BLIP1: OODIE_BLOB(blip1)
    case BLOB_BLIP2: OODIE_BLOB(blip2)
    case BLOB_BLIP3: OODIE_BLOB(blip3)
    case BLOB_BLIP4: OODIE_BLOB(blip4)
    case BLOB_BLIP_SWEET: OODIE_BLOB(blipsweet)
    case BLOB_EVIL1: OODIE_BLOB(evil1)
    case BLOB_EVIL2: OODIE_BLOB(evil2)
    case BLOB_MUSIC_OPENING: OODIE_BLOB(opening)
    case BLOB_MUSIC_FRIENDLY: OODIE_BLOB(friendly)
    case BLOB_SNAPPY_GLB: OODIE_BLOB(snappy)
    case BLOB_MUSIC_MENU: OODIE_BLOB(mmenu)
    case BLOB_MUSIC_RUINS: OODIE_BLOB(mruins)
    case BLOB_MUSIC_BATTLE: OODIE_BLOB(mbattle)
    case BLOB_MUSIC_BOSS: OODIE_BLOB(mboss)
    case BLOB_MUSIC_GLOW: OODIE_BLOB(mglow)
    case BLOB_MUSIC_FINALE: OODIE_BLOB(mfinale)
    default: return {nullptr, 0};
    }
}
