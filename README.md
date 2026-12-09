# Oodie-Boodie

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

## Build and run (desktop)

Needs: CMake >= 3.22, a C++20 compiler, Ninja (optional), the Vulkan loader + headers, and `glslc` or
`glslangValidator`. OpenXR-SDK and GLM are fetched by CMake (pinned tags).

    sudo apt install cmake ninja-build g++ libvulkan-dev glslang-tools   # Debian/Ubuntu
    cmake -S . -B build -G Ninja
    cmake --build build
    ./build/oodie_boodie                      # needs an active OpenXR runtime
    ./build/oodie_boodie --render-test out.ppm   # no headset: renders both eyes to a PPM

    ./build/oodie_boodie --loco-test             # scripted check of the locomotion maths, no headset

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

## Layout

    src/platform/   xr_runtime (OpenXR), desktop_main, android_main
    src/render/     vk_context (Vulkan via OpenXR), renderer (multiview), shaders/ (GLSL -> embedded SPIR-V)
    src/locomotion/ arm_locomotion (the port), collision_world (box world + exact sphere sweeps)
    src/app/        app (frame loop), scene + level (gray-box level), render_test, loco_test (headless checks)
    android/        Gradle project wrapping the CMake build

## Known N0 shortcuts (deliberate)

- One frame in flight: the renderer waits on the previous frame's fence at the start of the next render.
- Vertex/index/uniform buffers are host-visible; fine for this scene, revisit with real assets.
- No depth layer submitted to the compositor; no foveation yet.
- Collision is a small built-in box world with exact sphere sweeps, not Jolt. It exposes only `sphereCast`,
  `depenetrate` and `distance`, so a physics engine can replace it when levels need more than boxes.
- The reference used a Unity Rigidbody for free flight. Here that is `moveBody()` (head + one body sphere,
  slide on contact, simple horizontal friction) plus a depenetration step. Its feel is unproven.
- Turning (`Turn()` in the reference) is not ported; there is no thumbstick action yet.
- An untracked controller is treated as released and tucked near the chest, so it cannot leave a phantom grip.
- The reference's slip factor is used per box (`LevelBox::slip`); there are no other surface types yet.
