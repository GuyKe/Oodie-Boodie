#pragma once
// Headless check of the Vulkan/multiview path with no headset: renders both eyes of the
// gray-box scene to a side-by-side PPM. Returns a process exit code.
int runRenderTest(const char* outPath);
