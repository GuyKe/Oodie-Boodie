#pragma once
#include <memory>

#include "ape/mode.h"

std::unique_ptr<Mode> makeMonsterMode();    // Be the Monster
std::unique_ptr<Mode> makeHuntMode();       // Hunt
std::unique_ptr<Mode> makeBaseMode();       // The Base
std::unique_ptr<Mode> makeSplashMode();     // Don't Splash
std::unique_ptr<Mode> makeGamesMode();      // Ape Games
std::unique_ptr<Mode> makeRivalryMode();    // Action Rivalry
std::unique_ptr<Mode> makeBackroomsMode();  // The Backrooms
std::unique_ptr<Mode> makeRoadMode();       // Road to Area 51
