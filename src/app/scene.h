#pragma once
#include "platform/xr_runtime.h"
#include "render/renderer.h"

// Gray-box test level + controller markers. Pure function of the frame state so the
// headless --render-test path draws exactly what the headset does.
// mapLevel: draw the uploaded cave map (Renderer::initLevel) instead of the gray-box floor and blocks.
void buildScene(SceneFrame& out, const XrFrame& frame, bool handMarkers = true, bool mapLevel = false);
