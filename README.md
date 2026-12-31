# Oodie Boodie — Nexus Station

A native (no engine) VR arm-locomotion game for Meta Quest 3: C++20, OpenXR, Vulkan multiview.
Swing your arms to move like a gorilla. You are a robot citizen on a platform in space; portals lead to the games.

## Nexus Station
The game opens on a large deck floating over a blue planet, with other robots about. Walk through a ring of sparks to go somewhere:
- **INCURSION** (gold ring) and **LAST STAND** (violet ring), below. **OLD GAMES** (green ring): the H.O.B.S. room, with Sector 9 and Monk Games.
- **EVENT HORIZON** (blue ring): run from a black hole, below.
- **SANDBOX** (red ring): start incursions and watch them from outside, below.
- **The cosmetics platform**, over the bridge: six paints, five capes, hats, and three suits of armour for the hero. You see yourself on the turntable.
- Whoever falls off is brought back.
There is no online play yet: robots take every other place.

## Incursion
Two worlds are about to collide. First the stage: a clock counts down to the end of the match before, and everybody votes for the next pair of worlds by
standing on a pad (Twin Earths, Fire and Ice, The Dark Mirror). At zero a portal opens. Then five against five, each team on its own planet, with about four and a half minutes until they touch.
- **You arrive in a city** round the old square. Guns lie on the roofs, under a beam of light: pulse rifles, rail cannons and rocket launchers. Ramps wind up the buildings and green plates throw you up. Grip takes a gun, grip again puts it down.
- **Energy** comes by itself and from the blue cells lying about. **Silos** on the square send missiles (60) or a nova (200) to break the other world. The two big guns on roofs shoot theirs down too: stand at one and hold the trigger. The other world earns and fires as much as yours does, and its guns shoot at your missiles on the way in: they get about three in ten, fewer novas.
- **The hero** costs 1500 spacecoins at the shop, once. After that you may put the armour on in every match, 45 seconds after it starts; broken armour is mended in 40.
- **The shop**, for energy: planet shield (150), generator (120), repair (180).
- **The hero**: A flies and stops, the right hand steers. Right trigger: beam. Both grips, high up and facing the other world: push the planets apart. B or Y: nova burst.
- **Polarity**, a second hero, costs 3000 spacecoins, once. He flies, and has no beam: point the right hand at one of their missiles and pull the trigger, and for 100 energy it turns round and hits where it was launched. Choose his colours in the shop.
- **The bomb**: touch the red button in the middle of your square with 1300 energy. Only Polarity can lift it. Grip it, throw it at the other world, and that world is gone, shield or not. A bad throw brings it back to the button.
- **Regent**, a secret third hero, cannot be bought (see the sandbox). He flies faster, gathers energy twice as fast, moves the worlds with both grips (B swaps between forcing them apart and drawing them together) and once a minute throws a missile at whichever world he points at.
- **The opening**: a portal of orange sparks tears open in the sky and the other planet comes out of it. Then the clock starts.
- It ends with both worlds saved (pushed far enough apart; pays most), one of them broken, or both lost. When they touch, both break: crust plates tear off, then the insides burst. After a lost match you see it again from orbit. The other team buys heroes too.

The music is `assets/music/incursion.mp3`, which is not in this repository; put it there before building. It starts again when it ends. Without it an older piece plays.

## Sandbox
A deck in space with two worlds in front of it, and a console: pick both worlds, START INCURSION, SEND ONE AT ME (the deck's shield holds), PULL APART, CRASH NOW, BREAK LEFT or RIGHT,
missiles, heroes, meteors, slow or fast time, CLEAR THE SKY. Three pads on the deck let you try the heroes, only there. The blue ring leads home.

**The forge** (sandbox only): as Polarity or Regent, break a world, point at a piece of crust, hold grip and put all eight back round the core. You are set down on the world you made: hold the trigger to pour gold into every crack. Then you are sent to the lobby with Regent, and a Battleworld hat, a Regent 4ever shirt and an iron mask in the wardrobe.

## Event Horizon
A race along 37 pieces of broken worlds, with a black hole eating the road behind you. Three speeds: DRIFT, PULL, SINGULARITY.
- Press RUN on the panel, or just jump onto the road. Five robots race you: the last city, then fire, then ice, then the gate.
- Yellow **sparks**: four of them charge a **dash** (right trigger throws you where you look; you can keep three). Blue plates throw you over the wide gaps, yellow hoops speed you up. Red rings on the ground: a burning stone is about to land there.
- The numbers in front of you: how far behind you the hole is, your place, and the whole road with everybody on it.
- If you fall you are put back on the road, but the hole does not wait. If it reaches you, you go in.
- Spacecoins for reaching the gate, for sparks and for first and second place; your best time on each speed is kept. Escape on SINGULARITY and a tiny black hole follows you around the space platforms (switch it off on the panel).

## Last Stand
The sky over a city has torn open. Keep the beacon alight through five waves, then beat the Hollow King. Trigger: shoot from the palm. Grip: palm shield, which sends shots back.
Every wave gives up one of six star shards, and each makes you stronger. With all six, close both fists.

The worlds' pictures come from `tools/make_planets.py`: Earth is NASA's Blue Marble, night lights and topography, with the cloud map, as packed in the MIT-licensed npm module three-globe; the others are computed.
The maps are `src/game/riftmaps.cpp`, planets, portals and other effects `cosmos.cpp`, lobby and vote `rift.cpp`, the matches `riftwar.cpp` and `riftsiege.cpp`, the breaking of planets `crash.cpp`, the sandbox `riftorbit.cpp`.

## H.O.B.S.
In the old games there is a watch: tap it, on your left wrist, with your right hand and a curved screen of light unfolds: **GAMES** (all four, each with its description and PLAY),
**AVATAR** (hats, fur, monster, plushie, badge), **SETTINGS** and **STATS**. Point and pull the trigger, or push a fingertip through a button.
It works in the H.O.B.S. room (an inventor's workshop over a city at night), in the facility's safe zone and in Monk Games. A game's page has LEAVE TO LOBBY.

## Monk Games
So far this is the lobby: a dormitory of 720 bunks stacked like the stands of a stadium, teal over white tile, with a gate at the far end.
The gate stays shut until the first game is built.
- **Your number**: put a hand on the plate at the teal desk. It is yours for good, and the watch and the big screen show it.
- **Climb** the bunks and the stairs. Twelve golden bananas are hidden in the beds: 3 spacecoins each, 60 for all, and they fly into the great ball.
- **Pillow fight**: grip a pillow, throw it. Whoever you hit looks for one to throw back. Every tenth hit pays 10 spacecoins.
- **Lights out**: pull the lever left of the gate. **Way out**: grip the handle of the little teal door.
- Numbered monkeys wander, sit on the beds and talk; the hooded keepers keep watch. The signs of the house are a banana, a leaf and a paw.

The map is `src/game/monkhall.cpp`, what lives in it `src/game/monk.cpp`.

## The facility
You arrive in the **safe zone**: the atrium, the **wardrobe** (hats on stands, fur, monsters, a mirror), the **computer room**
(camera map, name, settings, records), the **trade depot** and the **game room**.
Behind the airlock lies the **danger zone**: 18 more rooms, from the cafeteria and the laboratory to the reactor, the vault, the old tunnel and the Nest.

- **Loot**: rocks, bones, gears, batteries, toys, coin bags, specimens, gold, rubies, emeralds, diamonds and the golden ape. Richer things lie deeper.
  Grip picks up, throwing works, and letting go behind your shoulder puts it in the pack (8 places). Sell in the bowl or with SELL EVERYTHING.
- **The nights**: the power is out. Find three fuses (they hum and glow, and your wrist names a room), put them in the switchboard in the reactor, pull the
  lever and run: everything in the building hears it. Back in the airlock the night is won. Five nights, then overtime; each one is faster and stranger. The board
  in the atrium shows the steps and lets you replay earlier nights. Dying restarts the night, but fuses that are in stay in. Night five earns the bone mask.
- **The Plush** gets out on night two. It is deaf, and only moves while you are not looking. Keep your eyes and your lamp on it for four seconds and it leaves.
- **Fear**: the dark and the monsters drive up the heart rate on your wrist. The view closes in, you see things that are not there, and in a panic your breathing gives you
  away. Light, a glow stick, the plushie and the safe zone calm you down.
- **Head lamp**: it runs on a battery. Hold a BATTERY and press the trigger to fill it; the safe zone charges it.
- **Gear** in the trade depot: motion tracker, big battery, soft gloves, and lucky charms that break instead of you.
- **The Husk** is blind. It hunts by sound: slaps on the floor and things that land. Place your hands softly, or throw a rock to send it elsewhere.
  If it touches you it lifts you up, looks at you, tilts its head and throws you at a wall. You wake up in the safe zone without your pack.
  Your body and your loot stay where you died, so you can go back for them.
- **Alarm clock**: the trigger winds it up. Throw it; it rings and the Husk goes there.
- **The beating heart** in the Nest is worth the most, but its beat makes noise for as long as you carry it.
- **It gets worse**: the lamps die one after the other towards you, something stands at the end of the hall, runs across it or waits right behind you, words appear on the walls (it knows your name), and there are whispers.
- **Torn pages**: ten of them lie around the danger zone. Grip one to read it; each pays once.
- **Glow sticks** by the airlock: trigger to crack one, then carry or throw it.
- **Early access pack**: free in the wardrobe. A chest badge, the early access cap and the monster plushie.
- **Needle Monster**: a third monster in Be the Monster. Its right arm is a needle: stab to impale, flick to throw the body off. Bots are picked at random as Plush, Husk or Needle.
- **Sandbox**: the SANDBOX button on the Be the Monster panel. Every monster is free, seven yellow dummies are stood up again after you kill them, and nothing costs or earns spacecoins.
- **Monster rooms**: off the voting lobby, one room each for the Plush, the Husk and the Needle. Grab the statue or use the panel to equip it; inside its room you can try it on.
- **Monster chance**: the lobby shows your chance of being the monster; it rises each round you are not picked.
- **Monster plushie**: 500 spacecoins in the wardrobe, four colours. It hops after you in the facility and you can grab and throw it. It stays home in Be the Monster.
- **Contracts** in the trade depot pay a bonus for selling a certain number of one thing.
- Bodies, blood trails, rats, roaches, flies, dripping pipes, steam and sparking lamps fill the danger zone and the arenas.

## Be the Monster
The Plush statue's PLAY button opens a lobby. Stand on one of three pads to vote (Toy Factory, Cold Ward, Deep Storage); after the countdown one of
eight apes is picked as the monster. The monster grips a victim and pulls: arms and heads come off, and two hands on the body rip it in half.
Slam a held body into a wall or the floor and it bursts; hold it to your mouth and press the trigger to bite its head off. Torn-off parts can be
thrown to knock others down. An ape that loses an arm plays on, but bleeds and leaves a trail. Survivors win when the clock runs out. The REGULAR statue in the lobby leads back to the facility.
There is no online play yet: the other seven places are always filled by bots.

## Controls
Hands move you. Grip: hold. Trigger: press a panel you point at. B/Y: head lamp. A: fly, as the hero. The left wrist shows the next step, your heart rate, spacecoins, pack, noise and lamp battery.

## Build / test
Desktop: `mkdir build && cd build && cmake .. -G Ninja && ninja`
Headless tests: `./oodie_boodie --game-test [maps|husk|match|misc|nights|hobs|monk|rift]`, `./oodie_boodie --loco-test`
Pictures: `--render-map <zone> <out.ppm> ex ey ez ax ay az`, `--render-scene <name> <out.ppm>` (riftlobby, riftportal, riftwear, riftstage, war0, warclose, warfly, warpush, warwin, warcity, warroof, warcrash, orbit, orbitcrash3, orbitme, siegewave, siegeboss, siegesnap, hunt, hub, hobsgames, hobsmonk, monk, monkgate, monkcrowd, monkfight, monkdark, hobsgame, hobsavatar, hobswatch, scare2.9, title, stalk3, bite1.0, closing3, behind, words, escape, wardrobe, statue, lobby, rip0, corpse4, own, at:x,y,z,tx,ty,tz, ...)
After changing a map's shape or lamps, bake its light: `./oodie_boodie --bake-light ../assets/light [zone]`, then build again.
Android (Quest): `cd android && ./gradlew assembleDebug`

`tools/make_textures.py` draws the textures in `assets/tex`; `tools/convert_models.py` turns the character models into `assets/models`.
Everything in `assets/{light,models,tex}` is built into the program.
