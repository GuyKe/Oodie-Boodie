#pragma once
#include "ape/geo.h"

// The train-truck: a steam engine up front, a coupled open wagon behind (wood floor, railings, roof) and a driver's console with a wheel.
// buildTrain draws it standing on tx along z in the Dustline's own coordinates (engine at z -32, wagon end at z -14).
// The truck frame used while driving: origin at (tx, 0, -23), forward is -z, so the engine is at -9..-1.6, the wagon -0.7..9 and
// the wheel at kWheel.
void buildTrain(Geo& g, float tx, int body, int accent, const char* number, bool staticWheel);
void drawWheel(DecorBuilder& b, const glm::vec3& centre, float angle, bool lit);
constexpr float kTruckOriginZ = -23.0f;
inline glm::vec3 truckWheelLocal() { return {0.0f, 2.15f, 0.75f}; }
