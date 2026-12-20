#pragma once
// Headless check of the Vulkan/multiview path with no headset: renders both eyes of the
// gray-box scene to a side-by-side PPM. Returns a process exit code.
// thirdPerson: view the player from outside (head visible) instead of through its eyes.

int runRenderTest(const char* outPath, bool thirdPerson = false);
int runRenderGame(int argc, char** argv);
