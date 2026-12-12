#pragma once
// Headless check of the Vulkan/multiview path with no headset: renders both eyes of the
// gray-box scene to a side-by-side PPM. Returns a process exit code.
// thirdPerson: view the player from outside (head visible) instead of through its eyes.
// map: draw the cave map (with the player standing at its spawn point) instead of the gray-box level.
int runRenderTest(const char* outPath, bool thirdPerson = false, bool map = false);
