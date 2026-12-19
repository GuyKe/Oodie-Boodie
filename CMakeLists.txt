cmake_minimum_required(VERSION 3.22)
project(OodieBoodie LANGUAGES C CXX)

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
foreach(entry scene.vert scene.frag skin.vert skin.frag level.vert level.frag mirror.frag beam.frag)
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
    DEPENDS ${src} ${CMAKE_CURRENT_SOURCE_DIR}/cmake/EmbedSpirv.cmake
    COMMENT "Compiling shader ${shader}.${stage}")
  list(APPEND SHADER_HEADERS ${hdr})
endforeach()
add_custom_target(shaders DEPENDS ${SHADER_HEADERS})

# ---- embedded avatar model (assets/playermodel.glb -> byte array) ----
set(GLB_HDR ${SHADER_GEN_DIR}/gorilla_glb.h)
add_custom_command(OUTPUT ${GLB_HDR}
  COMMAND ${CMAKE_COMMAND} -DINPUT=${CMAKE_CURRENT_SOURCE_DIR}/assets/playermodel.glb -DOUTPUT=${GLB_HDR} -DNAME=gorilla_glb
          -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/EmbedSpirv.cmake
  DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/assets/playermodel.glb ${CMAKE_CURRENT_SOURCE_DIR}/cmake/EmbedSpirv.cmake
  COMMENT "Embedding playermodel.glb")
# ---- the dog's face, painted onto the player's face patch (assets/dogface.jpg -> byte array) ----
set(DOG_HDR ${SHADER_GEN_DIR}/dogface_jpg.h)
add_custom_command(OUTPUT ${DOG_HDR}
  COMMAND ${CMAKE_COMMAND} -DINPUT=${CMAKE_CURRENT_SOURCE_DIR}/assets/dogface.jpg -DOUTPUT=${DOG_HDR} -DNAME=dogface_jpg
          -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/EmbedSpirv.cmake
  DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/assets/dogface.jpg ${CMAKE_CURRENT_SOURCE_DIR}/cmake/EmbedSpirv.cmake
  COMMENT "Embedding dogface.jpg")
add_custom_target(embedded_assets DEPENDS ${GLB_HDR} ${DOG_HDR})

# ---- the map is linked with .incbin (see src/app/map_asset.cpp) rather than turned into a C array ----
set_source_files_properties(src/app/map_asset.cpp PROPERTIES
  COMPILE_DEFINITIONS "OODIE_MAP_GLB_PATH=\"${CMAKE_CURRENT_SOURCE_DIR}/assets/map.glb\""
  OBJECT_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/assets/map.glb)

set_source_files_properties(src/app/asset_blobs.cpp PROPERTIES
  COMPILE_DEFINITIONS "OODIE_ASSET_DIR=\"${CMAKE_CURRENT_SOURCE_DIR}/assets\""
  OBJECT_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/assets/venus_flytrap.glb;${CMAKE_CURRENT_SOURCE_DIR}/assets/audio/opening_theme.mp3;${CMAKE_CURRENT_SOURCE_DIR}/assets/audio/friendly_theme.mp3")

# ---- game core (platform independent) ----
add_library(oodie_core STATIC
  src/render/vk_context.cpp
  src/render/renderer.cpp
  src/render/gltf_model.cpp
  src/decor/decor.cpp
  src/world/profile.cpp
  src/world/hub.cpp
  src/world/world_decor.cpp
  src/decor/font5x7.cpp
  src/avatar/gorilla_avatar.cpp
  src/avatar/avatar_asset.cpp
  src/app/avatar_test.cpp
  src/app/story_test.cpp
  src/app/battle_test.cpp
  src/app/game_test.cpp
  src/app/horror_test.cpp
  src/platform/xr_runtime.cpp
  src/app/app.cpp
  src/app/scene.cpp
  src/app/level.cpp
  src/app/map_build.cpp
  src/app/map_asset.cpp
  src/app/asset_blobs.cpp
  src/audio/audio.cpp
  src/audio/sfx.cpp
  src/story/story.cpp
  src/story/ruins.cpp
  src/story/deep.cpp
  src/story/horror.cpp
  src/story/horror_build.cpp
  src/story/lobby.cpp
  src/game/enemies.cpp
  src/game/creatures.cpp
  src/game/battle.cpp
  src/game/menu.cpp
  src/game/game.cpp
  src/game/savefile.cpp
  src/app/map_test.cpp
  src/app/loco_test.cpp
  src/locomotion/collision_world.cpp
  src/locomotion/arm_locomotion.cpp
  src/app/render_test.cpp)
add_dependencies(oodie_core shaders embedded_assets)
target_include_directories(oodie_core PUBLIC src ${SHADER_GEN_DIR})
target_include_directories(oodie_core SYSTEM PRIVATE third_party)
target_compile_definitions(oodie_core PUBLIC XR_USE_GRAPHICS_API_VULKAN GLM_FORCE_DEPTH_ZERO_TO_ONE GLM_ENABLE_EXPERIMENTAL)
target_link_libraries(oodie_core PUBLIC openxr_loader glm::glm)
if(ANDROID)
  target_compile_definitions(oodie_core PUBLIC XR_USE_PLATFORM_ANDROID VK_USE_PLATFORM_ANDROID_KHR)
  target_link_libraries(oodie_core PUBLIC vulkan android log aaudio)
else()
  target_link_libraries(oodie_core PUBLIC Vulkan::Vulkan)
endif()
if(NOT MSVC)
  target_compile_options(oodie_core PRIVATE -Wall -Wextra -Wno-unused-parameter -Wno-missing-field-initializers)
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
