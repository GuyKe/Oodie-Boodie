# Primal Soul (Oodie-Boodie)

A native (no game engine) VR arm-locomotion tag game. C++20, OpenXR, Vulkan. Targets Meta Quest
(Android) and PC OpenXR runtimes (SteamVR, Monado, Oculus) from one codebase.

## Status: N0 (bootstrap) done, N1 (locomotion) in progress

| Item | State |
|---|---|
| OpenXR instance/session, STAGE space, stereo swapchain (2-layer array) | working (tested on Monado) |
| Vulkan created through `XR_KHR_vulkan_enable2`, multiview single-pass stereo | working, validation-clean |
| Controller poses, trigger/squeeze, haptics (Touch + simple-controller bindings) | code written; **untested on real controllers** (simulated HMD has none) |
| Gray-box scene, controller markers, fps/CPU/display-period log every 2 s | working |
| Headless `--render-test` (no headset needed) | working |
| Refresh-rate request (`XR_FB_display_refresh_rate`) | code written; only exercised against Monado |
| Quest/Android build (`android/`, `android_main.cpp`) | **written but never compiled** (no NDK where this was authored) |
| Real-headset 90 Hz soak | **not done** |
| **N1** arm locomotion (port of the supplied reference package) | ported; scripted headless tests pass (`--loco-test`); **not yet felt on a headset** |
| Hand contact haptics (replaces the N0 trigger buzz) | code written, untested on controllers |
| **Spawn hub + props**: update-log and how-to boards, a standing mirror (single-pass planar reflection of the avatar and hats), a poke-to-power computer for setting your name, cosmetic pedestals (miner helmet, top hat, crown, bunny ears), game-mode pads (only Free Play is live), plus lanterns, timber arches, crates and signs scattered through the caves. All text is real depth-tested geometry (5x7 block font), saved in `oodie_profile.txt` | headless renders, tests and a Monado run; **not yet seen on a headset** |
| **Map**: the flower room (`assets/map.glb`, a baked-dark cave dome with a chimney and a patch of flowers and grass). At load we open its dead-end arm, grow a 46 m tunnel from it to a grass court (rim wall, copy of the grass), and cut the chimney's cap open for a sun shaft (additive beam + light pool). The whole map is scaled to half size (`kMapScale`) to fit the player; you spawn in the flowers at the edge of the light. The hub and scattered props are built and tested but switched off (`kEnableHub` in `app.cpp`) | working in headless renders and tests; **not yet seen on a headset** |
| **Dark rock**: the cave's baked atlas is replaced by a generated tiling dark-rock texture mapped triplanar from world space (`level.frag`, flagged by material `DarkRock`); the tunnel and the court cavern use it too. The court is now enclosed by a lumpy dome roof (about 9 m up) with no sky; the clear colour is black everywhere | working in headless renders and tests |
| **Snappy story** (`src/story`): leaving the tunnel makes Snappy (`assets/venus_flytrap.glb`, drawn as a movable level object) rise out of the court floor and start the friendly theme. One dialogue box per sentence (real geometry, typewriter, a flower blip for every letter), then a blackout teleport to a stone-brick room, 14 green pellets to dodge (a hit plays a low thump), "Nice job!" / "Oops, that was probably on accident.", back to the meeting point and "Good job, advance to the next room...". Part two: a very short second tunnel leads to a plain room (no flowers) where Snappy asks "Ready?" and a dummy battle starts in the stone room, with ACT / FIGHT buttons on the wrists, laser pointers (trigger), a timing bar for FIGHT and ACT options (CHECK, TALK, COMPLIMENT, DANCE; three different ones unlock SPARE); then "You're ready!" and Snappy sinks back down. A / X skips dialogue. `--story-test` covers the flow | working in tests and renders; **not yet seen on a headset** |
| **Audio** (`src/audio`): MP3 (minimp3) and WAV decoding of the embedded files, a small mixer with crossfading looped music (opening theme from the start, friendly theme at Snappy) and voices for the sounds, AAudio output on Quest. `--audio-test` | decoding and mixing tested; **output not yet heard on a headset** |
| **Player model**: rigged gorilla (`assets/playermodel.glb`), skinned + textured, arms IK-posed from your hands | working in headless renders and tests; **not yet seen on a headset** |

## Build and run (desktop)

Needs: CMake >= 3.22, a C++20 compiler, Ninja (optional), the Vulkan loader + headers, and `glslc` or
`glslangValidator`. OpenXR-SDK and GLM are fetched by CMake (pinned tags).

    sudo apt install cmake ninja-build g++ libvulkan-dev glslang-tools   # Debian/Ubuntu
    cmake -S . -B build -G Ninja
    cmake --build build
    ./build/oodie_boodie                      # needs an active OpenXR runtime
    ./build/oodie_boodie --render-test out.ppm   # no headset: renders both eyes to a PPM

    ./build/oodie_boodie --loco-test             # scripted check of the locomotion maths, no headset
    ./build/oodie_boodie --avatar-test           # glTF loading + gorilla IK checks, no headset
    ./build/oodie_boodie --map-test              # cave map: loading, exact triangle collision vs brute force, locomotion on it
    OODIE_CAM="x,y,z,tx,ty,tz" ./build/oodie_boodie --render-map out.ppm   # (OODIE_COSMETIC=n, OODIE_COMPUTER=1 power on + type a name)
    ./build/oodie_boodie --render-map out.ppm    # the cave with the player standing in it (also --render-map-1p)
    ./build/oodie_boodie --render-test-3p out.ppm   # the player seen from outside (OODIE_CAM="x,y,z,tx,ty,tz" moves the camera)

Set `OODIE_VALIDATION=1` to enable the Vulkan validation layer.

### Testing without a headset (Linux)

    sudo apt install monado-service libopenxr1-monado
    (sleep 600 | XRT_COMPOSITOR_NULL=1 SIMULATED_ENABLE=1 monado-service &)
    ./build/oodie_boodie

This gives a simulated HMD at a low refresh rate with no controllers. It checks the session/frame loop,
not comfort or input.

## Build for Quest (unverified)

Needs Android Studio / SDK, NDK r27 (`27.0.12077973`), and a Gradle wrapper (`gradle wrapper` inside `android/`).

    cd android && ./gradlew assembleDebug
    adb install -r app/build/outputs/apk/debug/app-debug.apk

## How it plays (N1)

You move by pushing against the world. Touch a surface with a hand and it stays pinned there; moving your real
hand moves *you* the opposite way. Let go while moving and you are flung with the speed you built up
(x1.1, capped at 6.5 m/s). Your virtual head rests 0.35 m above the ground (`LocoParams::restHeight`), so the floor is always within easy reach: arms are 1.5 m.
Controllers buzz when a hand lands. Gray-box level: a floor, a 1 m cube, two pillars, a raised platform and a
pale-blue slippery "ice" block. Tuning values live in `LocoParams` (`src/locomotion/arm_locomotion.h`) and are
the ones from the reference prefab.

`src/locomotion/arm_locomotion.cpp` is a C++ port of the hand-collision / velocity-history / unstick logic in
the reference `Player.cs` and `Surface.cs` that you supplied. The package carried no licence text, so check
you are entitled to build on it before shipping anything made from it.

## Player model

`assets/playermodel.glb` is embedded in the binary at build time. It is a rig of `assets/source/playermodel1.1_rigged.blend`
(the supplied blockout, re-rigged: 12 identity-rotation bones, shoulders, flat-colour textures, head in its own
`Head_*` primitives so it can be hidden in first person), about 8k triangles. The previous model, `assets/gorilla.glb`, is no longer built in. Loading uses the
vendored `cgltf`/`stb_image` (`third_party/`).

`src/avatar/gorilla_avatar.cpp` poses it every frame: the body hangs under the camera facing the way your head
faces, and each arm is a two-bone IK chain that always reaches your hand. The model is 1.9 m tall (arms 1.1 m, shoulder to fingertip) but you rest
0.35 m off the ground with 1.5 m arms, so it is drawn at `Params::scale` = 0.6 and the arms **stretch along their
length** when you reach beyond their natural length (up to `maxStretch` = 5x). The face patch wears the dog's photo (`assets/dogface.jpg`, applied in `avatar_asset.cpp` to material `Head_Material.006`). The head is hidden in first person
(the camera is inside it). Hands turn with your controllers (the forearm takes half the twist). The loader
reverses any triangle wound against its normals, because this model's fur/face are wound inside-out and back-face
culling would otherwise show the inside of the arms. Not done: the normal map is ignored, no leg/torso animation, no body lean, and other players cannot see you yet (no networking).

## Layout

    src/platform/   xr_runtime (OpenXR), desktop_main, android_main
    src/render/     vk_context (Vulkan via OpenXR), renderer (multiview, skinning), gltf_model (loader), shaders/
    assets/         playermodel.glb, map.glb, dogface.jpg      third_party/   vendored stb_image, cgltf
    src/avatar/     gorilla_avatar (IK posing), avatar_asset (embedded model)
    src/locomotion/ arm_locomotion (the port), collision_world (boxes + a triangle-mesh BVH, exact sphere sweeps)
    src/decor/      palette-coloured box + block-font text mesh builder
    src/world/      spawn hub (boards, mirror, computer, cosmetics, modes), cave prop scatter, saved profile
    src/audio/      mp3/wav decoding, mixer, AAudio output
    src/story/      Snappy's story (dialogue, pellets, teleports) and its box geometry
    src/app/        app (frame loop), scene + level (gray-box level and the cave map), map_build (tunnel, court, lighting layout), map_asset (.incbin), asset_blobs (.incbin of audio and Snappy), render_test (OODIE_STORY=rise|intro|arena|pellets|hit|court), loco/avatar/map/story/audio tests
    android/        Gradle project wrapping the CMake build

## Known N0 shortcuts (deliberate)

- One frame in flight: the renderer waits on the previous frame's fence at the start of the next render.
- Vertex/index/uniform buffers are host-visible and textures are uploaded synchronously at startup; fine for one
  character, revisit when there are many assets. CPU timings from software-rendered desktop runs mean nothing for the Quest.
- No depth layer submitted to the compositor; no foveation yet.
- Collision is a small built-in world (boxes plus a two-sided triangle mesh with a BVH) with exact sphere sweeps,
  not Jolt. It exposes only `sphereCast`, `depenetrate` and `distance`, so a physics engine can replace it.
  The whole map, props and crystals included, is collision; nothing is grabbable-vs-solid yet and surfaces have
  no per-material slipperiness. The 5 MB map is linked with `.incbin` (ELF only: Linux and Android).
- The map is drawn two-sided with one directional light plus ambient and no shadows; crystals just add their
  emissive colour (no bloom). The cave texture is a nearly black baked atlas, so a little constant fill and a few point lights (sun pool, tunnel lanterns, daylight at the tunnel end) are added in the fragment shaders.
- The reference used a Unity Rigidbody for free flight. Here that is `moveBody()` (head + one body sphere,
  slide on contact, simple horizontal friction) plus a depenetration step. Its feel is unproven.
- Turning (`Turn()` in the reference) is not ported; there is no thumbstick action yet.
- An untracked controller is treated as released and tucked near the chest, so it cannot leave a phantom grip.
- The reference's slip factor is used per box (`LevelBox::slip`); there are no other surface types yet.

## The ruins (after the Snappy tutorial)

Past room 2 a short tunnel leads into brick-walled ruins: room 3 (three coloured switches — touch them in the order the wall riddle says: fire, sky, grass), room 4 (touch the violet crystal, watch the gem pattern, repeat it), and room 5 (a save star: "the shimmering light fills you with determination"). Gates in the doorways open when a puzzle is solved. Logic lives in `src/story/ruins.{h,cpp}` and is covered by `--story-test`.

## Primal Soul: the full flow

- **Title menu** (floating panel, laser pointers, trigger to click): PLAY (three save files), AVATAR (name + cosmetic), SETTINGS (music, sound, text speed, gentle/normal), EXTRAS (bestiary, credits). Y pauses in-game.
- **Saves**: touch a save star (ruins, Glowmere, the Overlook, the Throne). It heals you and writes the file (`primal_soul.sav` in the app's data folder). Dying sends you back to the last star.
- **Areas**: caves + Snappy's tutorial -> the ruins (switch riddle, gem pattern, save star) -> Warden's Hall -> Glowmere (glow-cap puzzle, save star) -> the Lanternmother's Lair -> the Overlook (save star) -> the Whisper Garden (two gardeners guard its gate) -> the Throne of Echoes (the Echo King, ending).
- **Monsters** (`src/game/enemies.cpp`): Mossling, Wickling, Warden Mortar (boss), Drip, Lumoth, The Lanternmother (boss), Hushling, Thistle, The Echo King (boss). Each fight happens in the stone arena: dodge bullets by walking (thumbstick) and ducking, then FIGHT (timing bar), ACT (talk, hum, shield...) or MERCY. Sparing and fighting both finish the game.
- **Tests**: `--map-test --story-test --audio-test --loco-test --avatar-test --battle-test --game-test`. `--game-test` plays the whole game with a bot (menus, saves, every puzzle, all six fights, death and respawn).
- Music is generated by `tools/make_music.py`; sound effects are synthesized at startup (`src/audio/sfx.cpp`).

## The Hub and the five horror modes

You spawn in a deliberately janky "two-week indie" hub (typos, an upside-down sign, a missing-texture patch, a hole in the floor that teleports you back, a T-posed NPC, a DO NOT PRESS button). Arm (gorilla) locomotion works everywhere; the old hover feature is gone. The mirror and five hat plinths are on the west wall. Six doors:

- **The Backrooms** – find the EXIT in a yellow maze while the Smiler hunts you.
- **The Woods** – collect six pages; the Tall Man only moves when you are not looking at him.
- **Night Shift** – survive 12 AM to 6 AM in an office: shut doors and lights, watch the power.
- **The Basement** – restore three fuses, start the loud generator and leave; the Keeper hunts by sound.
- **The Chase** – run down a corridor, slipping through barricade gaps, from the Maw.
- **Old game** – the previous Primal Soul story, training, boss rush and rematches.

Win a mode to mark its door beaten; the pause menu has RETURN TO LOBBY. The player model is `assets/playermodel.glb` (fuzzy face avatar). Tests: add `--horror-test`.
