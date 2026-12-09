#pragma once
#include "platform/xr_runtime.h"
#include "render/renderer.h"

// Gray-box test level + controller markers. Pure function of the frame state so the
// headless --render-test path draws exactly what the headset does.
void buildScene(SceneFrame& out, const XrFrame& frame, bool handMarkers = true);
