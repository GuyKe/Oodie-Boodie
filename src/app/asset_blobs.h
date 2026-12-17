#pragma once
#include <cstddef>
#include <cstdint>

// Files from assets/ linked into the binary with the assembler's .incbin (ELF targets: Linux and Android).
struct Blob {
    const uint8_t* data;
    size_t size;
};
enum BlobId {
    BLOB_BLIP1, BLOB_BLIP2, BLOB_BLIP3, BLOB_BLIP4, BLOB_BLIP_SWEET, BLOB_EVIL1, BLOB_EVIL2,
    BLOB_MUSIC_OPENING, BLOB_MUSIC_FRIENDLY, BLOB_SNAPPY_GLB,
    BLOB_MUSIC_MENU, BLOB_MUSIC_RUINS, BLOB_MUSIC_BATTLE, BLOB_MUSIC_BOSS, BLOB_MUSIC_GLOW, BLOB_MUSIC_FINALE, BLOB_COUNT
};
Blob getBlob(BlobId id);
