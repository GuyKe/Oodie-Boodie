# Oodie Boodie — Sector 9

A native (no engine) VR arm-locomotion horror game for Meta Quest 3: C++20, OpenXR, Vulkan multiview.
Swing your arms to move like a gorilla. You are a legless ape.

## The facility
You start in the **safe zone**: the atrium, the **wardrobe** (hats on stands, fur, monsters, a mirror), the **computer room**
(camera map, name, settings, records), the **trade depot** and the **game room**.
Behind the airlock lies the **danger zone**: 18 more rooms, from the cafeteria and the laboratory to the reactor, the vault, the old tunnel and the Nest.

- **Loot**: rocks, bones, gears, batteries, toys, coin bags, specimens, gold, rubies, emeralds, diamonds and the golden ape. Richer things lie deeper.
  Grip picks up, throwing works, and letting go behind your shoulder puts it in the pack (8 places). Sell in the bowl or with SELL EVERYTHING.
- **The Husk** is blind. It hunts by sound: slaps on the floor and things that land. Place your hands softly, or throw a rock to send it elsewhere.
  If it touches you it lifts you up, looks at you, tilts its head and throws you at a wall. You wake up in the safe zone without your pack.
  Your body and your loot stay where you died, so you can go back for them.
- **Alarm clock**: the trigger winds it up. Throw it; it rings and the Husk goes there.
- **The beating heart** in the Nest is worth the most, but its beat makes noise for as long as you carry it.
- **It gets worse**: the lamps fail altogether, something stands at the end of the hall until you look at it, and you hear things behind you.
- **Torn pages**: ten of them lie around the danger zone. Grip one to read it; each pays once.
- **Glow sticks** by the airlock: trigger to crack one, then carry or throw it.
- **Early access pack**: free in the wardrobe. A chest badge, the early access cap and the monster plushie.
- **Needle Monster**: a third monster in Be the Monster. Its right arm is a needle: stab to impale, flick to throw the body off. Bots are picked at random as Plush, Husk or Needle.
- **Sandbox**: the SANDBOX button on the Be the Monster panel. Every monster is free, seven yellow dummies are stood up again after you kill them, and nothing costs or earns coins.
- **Monster rooms**: off the voting lobby, one room each for the Plush, the Husk and the Needle. Grab the statue or use the panel to equip it; inside its room you can try it on.
- **Monster chance**: the lobby shows your chance of being the monster; it rises each round you are not picked.
- **Monster plushie**: 500 coins in the wardrobe, four colours. It hops after you in the facility and you can grab and throw it. It stays home in Be the Monster.
- **Contracts** in the trade depot pay a bonus for selling a certain number of one thing.
- Bodies, blood trails, rats, roaches, flies, dripping pipes, steam and sparking lamps fill the danger zone and the arenas.

## Be the Monster
The Plush statue's PLAY button opens a lobby. Stand on one of three pads to vote (Toy Factory, Cold Ward, Deep Storage); after the countdown one of
eight apes is picked as the monster. The monster grips a victim and pulls: arms and heads come off, and two hands on the body rip it in half.
Slam a held body into a wall or the floor and it bursts; hold it to your mouth and press the trigger to bite its head off. Torn-off parts can be
thrown to knock others down. An ape that loses an arm plays on, but bleeds and leaves a trail. Survivors win when the clock runs out. The REGULAR statue in the lobby leads back to the facility.
There is no online play yet: the other seven places are always filled by bots.

## Controls
Hands move you. Grip: hold. Trigger: press a panel you point at. B/Y: head lamp. The left wrist shows coins, pack and noise.

## Build / test
Desktop: `mkdir build && cd build && cmake .. -G Ninja && ninja`
Headless tests: `./oodie_boodie --game-test [maps|husk|match|misc]`, `./oodie_boodie --loco-test`
Pictures: `--render-map <zone> <out.ppm> ex ey ez ax ay az`, `--render-scene <name> <out.ppm>` (hunt, scare2.9, wardrobe, statue, lobby, rip0, corpse4, own, at:x,y,z,tx,ty,tz, ...)
After changing a map's shape or lamps, bake its light: `./oodie_boodie --bake-light ../assets/light [zone]`, then build again.
Android (Quest): `cd android && ./gradlew assembleDebug`

`tools/make_textures.py` draws the textures in `assets/tex`; `tools/convert_models.py` turns the character models into `assets/models`.
Everything in `assets/{light,models,tex}` is built into the program.
