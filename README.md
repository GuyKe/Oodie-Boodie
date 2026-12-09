# Oodie-Boodie

A native (no game engine) VR arm-locomotion tag game. C++20, OpenXR, Vulkan. Targets Meta Quest
(Android) and PC OpenXR runtimes (SteamVR, Monado, Oculus) from one codebase.

## Status: Milestone N0 (bootstrap)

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

## Build and run (desktop)

Needs: CMake >= 3.22, a C++20 compiler, Ninja (optional), the Vulkan loader + headers, and `glslc` or
`glslangValidator`. OpenXR-SDK and GLM are fetched by CMake (pinned tags).

    sudo apt install cmake ninja-build g++ libvulkan-dev glslang-tools   # Debian/Ubuntu
    cmake -S . -B build -G Ninja
    cmake --build build
    ./build/oodie_boodie                      # needs an active OpenXR runtime
    ./build/oodie_boodie --render-test out.ppm   # no headset: renders both eyes to a PPM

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

## Layout

    src/platform/   xr_runtime (OpenXR), desktop_main, android_main
    src/render/     vk_context (Vulkan via OpenXR), renderer (multiview), shaders/ (GLSL -> embedded SPIR-V)
    src/app/        app (frame loop), scene (gray-box level), render_test (headless check)
    android/        Gradle project wrapping the CMake build

## Known N0 shortcuts (deliberate)

- One frame in flight: the renderer waits on the previous frame's fence at the start of the next render.
- Vertex/index/uniform buffers are host-visible; fine for this scene, revisit with real assets.
- No depth layer submitted to the compositor; no foveation yet.
- No physics. N1 adds Jolt and the arm-locomotion code.
