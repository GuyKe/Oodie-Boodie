# Oodie Boodie — Sector 9

A native (no engine) VR arm-locomotion horror game for Meta Quest 3: C++20, OpenXR, Vulkan multiview.
Swing your arms to move like a gorilla. You are a legless ape.

## H.O.B.S.
The game opens in the **H.O.B.S. room** (Helpful Oodie Boodie Services): an inventor's workshop over a city at night, with turning rings,
holograms, three apes in display bays and a robot arm at the bench. Tap the watch on your left wrist with your right hand and a curved screen
of light unfolds: **GAMES** (25 cards on three pages, turned with the < and > at the sides: Sector 9: the facility, Planets Collide and 23 monkey games, each with its description and PLAY), **AVATAR** (hats, fur, monster, plushie, badge), **SETTINGS** and **STATS**.
Point and pull the trigger, or push a fingertip through a button. The watch also works in the facility's safe zone and on the Planets Collide
rooftop, where the games page has LEAVE TO LOBBY.

## Planets Collide
You are a flying ape hero, and two worlds are falling into each other. You start on the roof of a tower on your own earth.
- **Fly**: click **A** and you go where your right hand points; click A again to stop and hover (you also stop by yourself on reaching a world). Hold the right trigger in open space to warp. Point down at the roof to land and walk again.
- **Missions** board: the tutorial (twin moons), then twin earths, ice, lava, ringed giants and the last two, each farther out and bigger. They start falling once you are on your way.
- **Push**: with a hand on a world, hold both grips; stretching your arms out pushes harder. When the two are going to miss, let go. The dotted lines show where they are heading.
- **Or break one**: punch it until its core gives out.
- They have mass and pull on each other, so bigger worlds are much harder to move.
- **Hero training** board: spend coins on SPEED and STRENGTH. **Borrow a power**: Comet Kid (speed), Titan Tess (might), Nova (beam, B/Y), Warden Frost (freeze, B/Y), each unlocked by saving more worlds.

## The monkey games
Seven original games behind the same screen. Each has its own map; the watch shows how it stands and takes you back.
- **Scribble Beast**: draw a monster on the paper (point, hold the trigger) and press DONE. It climbs out and hunts you through a giant notebook.
  Its colours decide what it is like: red is fast, blue huge, yellow stops to dance, purple teleports. Five hits with a thrown rubber win; three catches lose.
- **Bongo Battle**: a rival gorilla plays a phrase on four drums, then you slap it back on yours as the fruit reaches them. Three rivals, three songs,
  up to three stars. The songs are in `src/audio/songs.h`, which both the band and the notes come from.
- **Canopy Defense**: carry little monkeys (thrower, cannon, drummer, beekeeper) from the stumps to the trail to keep beetles off your bananas.
  Two of a kind join into a stronger one, the basket buys them back, and you can slap the bugs yourself. Ten waves, a king in the fifth and two in the last.
- **Vine Tower**: climb a giant tree round and round (36 platforms, 4 banana-flag checkpoints). Thorns, swinging vines and falling coconuts
  (swat them) send you back. The golden banana at the top pays 300 coins the first time, and your best time is kept.
- **Banana Heist**: GRIP an idol on the belt to buy it and carry it to your blue den, where it earns bananas. MOMO, BIG TONY and PICKLES
  shop and rob too: slap a thief to make them drop it, push LOCK DEN to shut them out for 20 seconds. First to 10000 wins.
- **Jungle Nights**: keep the campfire fed with logs and stay in its light while something walks round in the dark. Fruit heals, two lost
  babies pay and make the fire burn slower. Last five nights.
- **Banana Bandit**: eight monkeys, one secret bandit with a sticky banana and one ranger with a coconut sling. You may be a villager,
  the bandit or the ranger. Sling the wrong monkey and you lose the sling.

### Pages two and three

Sixteen more, each with its own map, characters and record. They are our own takes on kinds of games, not copies.

- **Banana Gambit**: chess with your hands against Professor Kong (easy, medium, hard; castling, en passant, draws).
- **Banana Airways**: open the door, switch gravity off, throw twelve floppy passengers (with parachutes) out before landing.
- **Portal Peel**: two portals and a blaster; send the jellies into the black hole before they eat the banana core.
- **Cursed Knuckles**: duels with three masters. Palms together, then open them, for the great spark.
- **Glitch Ape**: a double copies your hands; switch on the effects the judges ask for and strike the pose.
- **Slice To Fit**: cut the jelly, then fit the pieces into the tray (12 levels).
- **Hush**: five keys in a house with something blind in it that hears your hands.
- **Spirit Apes**: a free-for-all in a canyon; wake a mask and its spirit fights with you.
- **Last Battery**: your own charge runs out while you carry batteries from four lands to the lighthouse.
- **Six Shiny Stones**: beat six guards, fill the glove, use every stone.
- **Underroot**: five creatures under an old tree. Dodge with your heart in your hand; hit them or find out what they need. Three endings.
- **Grandpa Grumble**: four locks, a wardrobe to hide in and a rolling pin after you.
- **Splat Squad**: three against three with paint, first to 25.
- **Fruit Isles**: eat a strange fruit, beat three captains, wake what sleeps under the last island.
- **Porch Light**: a night in a cabin. The phone rings; what you do decides which of three endings you get.
- **Pop And Plop**: pop the red blocks in the right order and keep the green one out of the water (12 levels).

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
Hands move you. Grip: hold. Trigger: press a panel you point at. B/Y: head lamp. The left wrist shows the next step, your heart rate, coins, pack, noise and lamp battery.

## Build / test
Desktop: `mkdir build && cd build && cmake .. -G Ninja && ninja`
Headless tests: `./oodie_boodie --game-test [maps|husk|match|misc|nights|hobs|planets|arcade|party]` (`party0` to `party15`: one game of pages two and three), `./oodie_boodie --loco-test`
Pictures: `--render-map <zone> <out.ppm> ex ey ez ax ay az`, `--render-scene <name> <out.ppm>` (hunt, hub, hobsgames, scribble, bongo2, canopy2, hobsgame, hobsavatar, hobswatch, pchome, pcboard, pcheroes, pcfly, pcpush, pcsky, pcthumb, scare2.9, title, stalk3, bite1.0, closing3, behind, words, escape, wardrobe, statue, lobby, rip0, corpse4, own, at:x,y,z,tx,ty,tz, ...)
After changing a map's shape or lamps, bake its light: `./oodie_boodie --bake-light ../assets/light [zone]`, then build again.
Android (Quest): `cd android && ./gradlew assembleDebug`

`tools/make_textures.py` draws the textures in `assets/tex`; `tools/convert_models.py` turns the character models into `assets/models`.
Everything in `assets/{light,models,tex}` is built into the program.
