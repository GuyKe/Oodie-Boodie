# Oodie Boodie — Hollow Ape

A native (no engine) VR arm-locomotion game for Meta Quest 3: C++20, OpenXR, Vulkan multiview.
Swing your arms to move like a gorilla. You are a legless ape.

## Modes (all single player, with AI apes standing in for other players)
- **Be the Monster** — asymmetric hunt in a warehouse: you are the Ripper, rip apes apart, throw their limbs; sonar ping every 45 s.
- **Hunt** — crank generators, escape the facility while something stalks you.
- **The Base** — PvE extraction: fuses, keycard, ore, recycler, monsters.
- **Don't Splash** — sinking platforms over water.
- **Ape Games** — five elimination rounds: Red Light Green Light, Jump Rope, Glass Bridge, Hide and Seek, Final Fight.
- **Action Rivalry** — wave shooter with guns.
- **The Backrooms** — three maze levels.

**The Dustline outpost** is the new starting area: a huge desert walled in by a tall barrier. You spawn on a plank pad with the
update log and quest board behind you, the workshop (research, loadout, wardrobe mirror) to the left and the class shop and settings to the right.
Ahead stand three train-trucks (steam engine up front, open wood-floored wagon with railings behind) on their tracks, inside a glowing green
zone: step inside, pick 1-4 players (extra slots are AI crew), and after a 15 second countdown you leave on **Road to Area 51**. The seven mode gates stand in an arc beyond them.
**Road to Area 51** (inspired by the Roblox game): you start in the tiny walled town of Dusty Gap, the safe spot, beside the same train-truck.
The town has a general store, a garage (bigger tank, engine, armour, repairs), a sell depot and a fuel pump. To drive, put a hand on the wheel,
hold trigger and grip, and turn; your other hand's grip brakes and trigger reverses. Fuel runs down as you drive, so stop at gas stations and
loot houses, farms, diners and facilities (open crates with grip) for scrap, fuel cans, ammo and medkits, then sell the loot in town. Zombies,
runners, aliens and brutes attack when you get close; shoot them with the pistol/shotgun, punch them, or run them over. Reach Area 51, 2.4 km
north, to win. Debug: `OODIE_ROAD_Z=-150` starts the road run further along.
Classes: **Survivor** (+1 backpack slot, +10% scraps, +5% XP) is the first one.

Progression (levels, scraps, research tech tree, daily quests, gadgets: grapple, stun gun, flares) saved to `hollow_ape.sav`.
Everything (models, sound, music) is procedural; no assets are shipped.

## Build / test
Desktop: `mkdir build && cd build && cmake .. -G Ninja && ninja`
Headless tests: `./oodie_boodie --game-test`, `--loco-test`, `--avatar-test`
Render a mode: `./oodie_boodie --render-game out.ppm <door|-1> <seconds> [camx,camy,camz,tx,ty,tz]`
Android (Quest): `cd android && ./gradlew assembleDebug`
