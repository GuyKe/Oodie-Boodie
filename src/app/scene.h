#pragma once
#include "platform/xr_runtime.h"
#include "render/renderer.h"

// Camera setup and the plain test level. The game fills in the zone, lights and decor afterwards (Game::applyLighting).
// handMarkers: draw a marker where each controller is (used when the ape model is unavailable).
void buildScene(SceneFrame& out, const XrFrame& frame, bool handMarkers = true, bool gameLevel = false);
// A one-triangle level model: the renderer's decor and mirror pipelines need an uploaded level, but the game draws everything as decor.
GltfStaticModel dummyLevelModel();
