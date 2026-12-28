# Vendored single-header libraries

| Library | Version | Licence | Used for |
|---|---|---|---|
| stb_image.h (nothings/stb) | commit 6b5799bae8a1fe3792691ef4b72ae26434c3e799 | public domain / MIT | decoding the built-in textures |
| cgltf.h (jkuhlmann/cgltf) | tag v1.15, commit 360db1a95480fe102ae9c69b27c5d101167ff5ba | MIT | not used by the current game (it parsed the old avatar) |
| minimp3.h (lieff/minimp3) | master as downloaded Dec 2026, sha256 4cad6217a2aacbe0... | CC0 | decoding the MP3 music |

Vendored (not fetched at build time) so Android and Mac builds need no extra downloads.
