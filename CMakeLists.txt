cmake_minimum_required(VERSION 3.22)
project(OodieBoodie LANGUAGES C CXX ASM)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE RelWithDebInfo)
endif()

include(FetchContent)
set(FETCHCONTENT_QUIET OFF)

# ---- third party (pinned) ----
FetchContent_Declare(OpenXR
  GIT_REPOSITORY https://github.com/KhronosGroup/OpenXR-SDK.git
  GIT_TAG release-1.1.49
  GIT_SHALLOW TRUE)
FetchContent_Declare(glm
  GIT_REPOSITORY https://github.com/g-truc/glm.git
  GIT_TAG 1.0.1
  GIT_SHALLOW TRUE)
set(BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(BUILD_API_LAYERS OFF CACHE BOOL "" FORCE)
set(BUILD_CONFORMANCE_TESTS OFF CACHE BOOL "" FORCE)
set(BUILD_LOADER ON CACHE BOOL "" FORCE)
set(BUILD_ALL_VERSIONS OFF CACHE BOOL "" FORCE)
set(GLM_BUILD_TESTS OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(OpenXR glm)

if(NOT ANDROID)
  find_package(Vulkan REQUIRED)
endif()

# ---- shaders: GLSL -> SPIR-V -> embedded C array ----
find_program(GLSLC glslc HINTS ${ANDROID_NDK}/shader-tools/linux-x86_64 ${ANDROID_NDK}/shader-tools/darwin-x86_64
             ${ANDROID_NDK}/shader-tools/windows-x86_64)
find_program(GLSLANG glslangValidator)
if(NOT GLSLC AND NOT GLSLANG)
  message(FATAL_ERROR "Need glslc (Vulkan SDK / Android NDK) or glslangValidator to compile shaders")
endif()

set(SHADER_GEN_DIR ${CMAKE_CURRENT_BINARY_DIR}/generated)
file(MAKE_DIRECTORY ${SHADER_GEN_DIR})
set(SHADER_HEADERS)
file(GLOB SHADER_INCLUDES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/src/render/shaders/*.glsl)
foreach(entry world.vert world.frag blend.frag skin.vert skin.frag)
  string(REPLACE "." ";" entry_parts ${entry})
  list(GET entry_parts 0 shader)
  list(GET entry_parts 1 stage)
  set(src ${CMAKE_CURRENT_SOURCE_DIR}/src/render/shaders/${shader}.${stage})
  set(spv ${SHADER_GEN_DIR}/${shader}.${stage}.spv)
  set(hdr ${SHADER_GEN_DIR}/${shader}_${stage}_spv.h)
  if(GLSLC)
    set(compile ${GLSLC} --target-env=vulkan1.1 -O -o ${spv} ${src})
  else()
    set(compile ${GLSLANG} -V --target-env vulkan1.1 -o ${spv} ${src})
  endif()
  add_custom_command(OUTPUT ${hdr}
    COMMAND ${compile}
    COMMAND ${CMAKE_COMMAND} -DINPUT=${spv} -DOUTPUT=${hdr} -DNAME=${shader}_${stage}_spv -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/EmbedSpirv.cmake
    DEPENDS ${src} ${SHADER_INCLUDES} ${CMAKE_CURRENT_SOURCE_DIR}/cmake/EmbedSpirv.cmake
    COMMENT "Compiling shader ${shader}.${stage}")
  list(APPEND SHADER_HEADERS ${hdr})
endforeach()
add_custom_target(shaders DEPENDS ${SHADER_HEADERS})

# ---- embedded assets (textures, characters, baked light) ----
file(GLOB ASSET_FILES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/assets/tex/* ${CMAKE_CURRENT_SOURCE_DIR}/assets/models/* ${CMAKE_CURRENT_SOURCE_DIR}/assets/light/*)
set(ASSET_ASM ${SHADER_GEN_DIR}/embedded_assets.S)
add_custom_command(OUTPUT ${ASSET_ASM}
  COMMAND ${CMAKE_COMMAND} -DROOT=${CMAKE_CURRENT_SOURCE_DIR}/assets -DOUTPUT=${ASSET_ASM} -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/EmbedAssets.cmake
  DEPENDS ${ASSET_FILES} ${CMAKE_CURRENT_SOURCE_DIR}/cmake/EmbedAssets.cmake
  COMMENT "Listing embedded assets")
set_source_files_properties(${ASSET_ASM} PROPERTIES OBJECT_DEPENDS "${ASSET_FILES}")

# ---- game core (platform independent) ----
add_library(oodie_core STATIC
  src/render/vk_context.cpp
  src/render/renderer.cpp
  src/render/mesh.cpp
  src/render/build.cpp
  src/platform/xr_runtime.cpp
  src/app/app.cpp
  src/app/game_test.cpp
  src/app/level.cpp
  src/app/loco_test.cpp
  src/app/render_test.cpp
  src/audio/audio.cpp
  src/audio/sfx.cpp
  src/audio/music.cpp
  src/game/map.cpp
  src/game/bake.cpp
  src/game/props.cpp
  src/game/dress.cpp
  src/game/facility.cpp
  src/game/arenas.cpp
  src/game/rig.cpp
  src/game/save.cpp
  src/game/ambient.cpp
  src/game/fright.cpp
  src/game/pet.cpp
  src/game/gore.cpp
  src/game/things.cpp
  src/game/ui.cpp
  src/game/husk.cpp
  src/game/stalker.cpp
  src/game/shift.cpp
  src/game/hobs.cpp
  src/game/hub.cpp
  src/game/hublive.cpp
  src/game/planets.cpp
  src/game/planetsplay.cpp
  src/game/arcade.cpp
  src/game/arcadeglue.cpp
  src/game/tower.cpp
  src/game/heist.cpp
  src/game/jungle.cpp
  src/game/bandit.cpp src/game/scribble.cpp src/game/bongo.cpp src/game/canopy.cpp
  src/game/party.cpp src/game/board.cpp src/game/fights.cpp src/game/battles.cpp src/game/night.cpp src/game/puzzles.cpp src/game/boxes.cpp src/game/oddities.cpp src/game/battery.cpp src/game/underroot.cpp
  src/game/match.cpp
  src/game/game.cpp
  src/locomotion/collision_world.cpp
  src/locomotion/arm_locomotion.cpp
  ${ASSET_ASM})
add_dependencies(oodie_core shaders)
target_include_directories(oodie_core PUBLIC src ${SHADER_GEN_DIR})
target_include_directories(oodie_core SYSTEM PRIVATE third_party)
target_compile_definitions(oodie_core PUBLIC XR_USE_GRAPHICS_API_VULKAN GLM_FORCE_DEPTH_ZERO_TO_ONE GLM_ENABLE_EXPERIMENTAL)
target_link_libraries(oodie_core PUBLIC openxr_loader glm::glm)
if(ANDROID)
  target_compile_options(oodie_core PRIVATE -O2)   # the debug APK would otherwise run the game unoptimised
  target_compile_definitions(oodie_core PUBLIC XR_USE_PLATFORM_ANDROID VK_USE_PLATFORM_ANDROID_KHR)
  target_link_libraries(oodie_core PUBLIC vulkan android log aaudio)
else()
  target_link_libraries(oodie_core PUBLIC Vulkan::Vulkan)
endif()
if(NOT MSVC)
  target_compile_options(oodie_core PRIVATE $<$<COMPILE_LANGUAGE:CXX>:-Wall -Wextra -Wno-unused-parameter -Wno-missing-field-initializers>)
  # no fused multiply-add, so the headset builds the same maps as the machine that bakes their light
  target_compile_options(oodie_core PUBLIC -ffp-contract=off)
endif()

# ---- entry points ----
if(ANDROID)
  set(NATIVE_APP_GLUE ${CMAKE_ANDROID_NDK}/sources/android/native_app_glue)
  add_library(native_app_glue STATIC ${NATIVE_APP_GLUE}/android_native_app_glue.c)
  target_include_directories(native_app_glue PUBLIC ${NATIVE_APP_GLUE})
  add_library(oodie_boodie SHARED src/platform/android_main.cpp)
  target_link_libraries(oodie_boodie PRIVATE oodie_core native_app_glue)
  # keep the glue's ANativeActivity_onCreate when linking the static lib into the .so
  set_property(TARGET oodie_boodie APPEND_STRING PROPERTY LINK_FLAGS " -u ANativeActivity_onCreate")
else()
  add_executable(oodie_boodie src/platform/desktop_main.cpp)
  target_link_libraries(oodie_boodie PRIVATE oodie_core)
endif()
