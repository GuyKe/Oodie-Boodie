#include "enemies.h"

#include "audio/audio.h"

namespace {
Emitter E(Emitter::Type t, float period, float speed, int kind, int color, float radius = 0.09f, float damage = 3.0f, int count = 1, float spread = 0.0f, float t0 = 0.0f, float t1 = 99.0f) {
    Emitter e;
    e.type = t;
    e.period = period;
    e.speed = speed;
    e.kind = kind;
    e.color = color;
    e.radius = radius;
    e.damage = damage;
    e.count = count;
    e.spread = spread;
    e.t0 = t0;
    e.t1 = t1;
    return e;
}

std::vector<EnemyDef> buildDefs() {
    std::vector<EnemyDef> d(EN_COUNT);

    // ---- MOSSLING: a sleepy patch of moss; easy, kind, drops spores ------------------------------------------------
    {
        EnemyDef& e = d[EN_MOSSLING];
        e.id = EN_MOSSLING; e.name = "MOSSLING"; e.look = LOOK_MOSSLING; e.maxHp = 18; e.atk = 4; e.def = 1; e.height = 1.1f; e.scale = 1.1f;
        e.voiceSound = SND_BLIP1; e.voicePitch = 0.8f; e.music = MUS_BATTLE;
        e.intro = "* A MOSSLING rolls out of the wall, shedding spores.";
        e.check = "* MOSSLING - ATK 4 DEF 1. A sleepy patch of moss that took a wrong turn.";
        e.flavor = {"* The MOSSLING rustles.", "* Spores drift lazily around you.", "* The MOSSLING yawns. A small cloud comes out.", "* Smells like a damp garden."};
        e.acts = {{"HUM", "* You hum a low tune. The MOSSLING's tuft perks up.", "Mmm... mmm?", 50, true, false},
                  {"FLUFF", "* You gently fluff its tuft. It giggles.", "Hehe! That tickles!", 50, true, false},
                  {"POKE", "* You poke it. It puffs a cloud of spores!", "Hey!", -20, false, true}};
        e.attacks = {{6.0f, {E(Emitter::RAIN, 0.55f, 1.6f, BK_SPORE, DC_GREEN, 0.11f, 3, 1, 0)}, ""},
                     {6.0f, {E(Emitter::AIMED, 1.1f, 2.3f, BK_ORB, DC_MOSS, 0.15f, 3), E(Emitter::RAIN, 1.2f, 1.5f, BK_SPORE, DC_MINT, 0.1f, 2)}, ""}};
        e.spareLine = "* The MOSSLING settles into the wall and goes back to sleep.";
        e.killLine = "* The MOSSLING crumbles into dry crumbs.";
        e.fleeLine = "* You tiptoe away from the MOSSLING.";
        e.taunts = {"Mmm... sleepy...", "Rain, rain..."};
        e.reward = 2;
    }
    // ---- WICKLING: a candle spirit; throws sparks, hates drafts --------------------------------------------------------
    {
        EnemyDef& e = d[EN_WICKLING];
        e.id = EN_WICKLING; e.name = "WICKLING"; e.look = LOOK_WICKLING; e.maxHp = 22; e.atk = 5; e.def = 1; e.height = 1.35f; e.scale = 1.1f;
        e.voiceSound = SND_BLIP3; e.voicePitch = 1.4f; e.music = MUS_BATTLE;
        e.intro = "* A WICKLING hops down from a wall sconce, flame flickering.";
        e.check = "* WICKLING - ATK 5 DEF 1. Afraid of the dark. Also afraid of drafts. It is very busy being afraid.";
        e.flavor = {"* The WICKLING flickers nervously.", "* Warm wax drips on the floor.", "* The WICKLING eyes your breath.", "* A single spark pops."};
        e.acts = {{"SHIELD", "* You cup your hand around its flame. It stops flickering.", "Oh... it's so calm in here.", 55, true, false},
                  {"SING", "* You sing a little lullaby. The WICKLING sways.", "La... la... la...", 45, true, false},
                  {"BLOW", "* You blow on it. The WICKLING panics!", "DRAFT! DRAFT!", -30, false, true}};
        e.attacks = {{6.5f, {E(Emitter::FAN, 1.3f, 2.5f, BK_FLAME, DC_ORANGE, 0.1f, 3, 5, 0.9f)}, ""},
                     {6.5f, {E(Emitter::RING, 1.7f, 1.8f, BK_FLAME, DC_EMBER, 0.1f, 3, 14, 1.0f), E(Emitter::AIMED, 1.9f, 2.8f, BK_FLAME, DC_YELLOW, 0.09f, 3, 1, 0, 0.8f)}, ""}};
        e.spareLine = "* The WICKLING's flame glows steady. It skips off down the hall.";
        e.killLine = "* The WICKLING's flame goes out with a tiny sigh.";
        e.fleeLine = "* You slip away from the WICKLING.";
        e.taunts = {"Don't breathe on me!", "Is it windy in here?"};
        e.reward = 3;
    }
    // ---- WARDEN MORTAR: a golem of loose bricks; boss of the ruins --------------------------------------------------------
    {
        EnemyDef& e = d[EN_MORTAR];
        e.id = EN_MORTAR; e.name = "WARDEN MORTAR"; e.look = LOOK_MORTAR; e.maxHp = 90; e.atk = 7; e.def = 6; e.boss = true; e.height = 3.0f; e.scale = 1.0f;
        e.voiceSound = SND_EVIL1; e.voicePitch = 0.62f; e.music = MUS_BOSS;
        e.intro = "* WARDEN MORTAR stands guard. Crumbs fall from its shoulders.";
        e.check = "* WARDEN MORTAR - ATK 7 DEF 6. Has kept these halls tidy for a thousand years. Nobody has ever said thank you.";
        e.flavor = {"* Dust rains from the ceiling.", "* WARDEN MORTAR's eyes glow like two lanterns.", "* A loose brick wobbles on its shoulder.", "* The floor hums with every step it takes."};
        e.acts = {{"MEND", "* You press a loose brick back into place. A deep, rumbling grunt.", "...MUCH OBLIGED.", 25, true, false},
                  {"THANK", "* You say thank you for keeping the ruins tidy.", "...NOBODY HAS SAID THAT. BEFORE.", 25, true, false},
                  {"SALUTE", "* You salute the WARDEN. Dust falls off its helmet.", "AT EASE, SMALL ONE.", 25, true, false},
                  {"SWEEP", "* You mime sweeping the floor. The WARDEN nods slowly.", "THE FLOOR... IS NEVER CLEAN.", 25, true, false},
                  {"TAUNT", "* You call the WARDEN a pile of gravel.", "GRAVEL?!", -30, false, true}};
        e.attacks = {{7.0f, {E(Emitter::WALL, 3.2f, 1.6f, BK_BRICK, DC_BRICK, 0.17f, 4, 1, 1.7f)}, "NONE SHALL PASS."},
                     {7.0f, {E(Emitter::WALL, 3.6f, 1.5f, BK_BRICK, DC_BRICK, 0.17f, 4, 1, 1.6f), E(Emitter::RAIN, 0.8f, 1.8f, BK_BRICK, DC_STONE, 0.15f, 3, 1, 0, 1.0f)}, ""}};
        e.attacks2 = {{7.0f, {E(Emitter::WALL, 2.8f, 1.9f, BK_BRICK, DC_BRICK, 0.17f, 4, 1, 1.4f), E(Emitter::RAIN, 0.55f, 2.0f, BK_BRICK, DC_STONE, 0.15f, 3)}, "THE HALLS MUST BE KEPT."},
                      {7.0f, {E(Emitter::WALL, 2.6f, 1.9f, BK_BRICK, DC_BRICK, 0.17f, 4, 1, 1.4f), E(Emitter::AIMED, 0.9f, 2.6f, BK_BRICK, DC_STONE, 0.14f, 3, 1, 0, 1.0f)}, ""}};
        e.attacks3 = {{7.5f, {E(Emitter::WALL, 2.2f, 2.3f, BK_BRICK, DC_BRICK, 0.17f, 4, 1, 1.25f), E(Emitter::RAIN, 0.4f, 2.2f, BK_BRICK, DC_STONE, 0.15f, 3), E(Emitter::AIMED, 1.0f, 2.8f, BK_BRICK, DC_RUBY, 0.14f, 3)}, "I... WILL... NOT... CRUMBLE!"}};
        e.spareLine = "* WARDEN MORTAR bows its head. A thousand years of dust slides off its shoulders.";
        e.killLine = "* WARDEN MORTAR collapses into a heap of bricks.";
        e.fleeLine = "* WARDEN MORTAR blocks the way!";
        e.taunts = {"NONE SHALL PASS.", "THE HALLS MUST BE KEPT.", "...A MESS. ALWAYS A MESS."};
        e.reward = 10;
    }
    // ---- DRIP: a lonely water spirit ----------------------------------------------------------------------------------
    {
        EnemyDef& e = d[EN_DRIP];
        e.id = EN_DRIP; e.name = "DRIP"; e.look = LOOK_DRIP; e.maxHp = 24; e.atk = 5; e.def = 2; e.height = 1.0f; e.scale = 1.2f;
        e.voiceSound = SND_BLIP2; e.voicePitch = 1.7f; e.music = MUS_BATTLE;
        e.intro = "* A DRIP plops from the ceiling and wobbles upright.";
        e.check = "* DRIP - ATK 5 DEF 2. A drop of cave water that thinks it is a person. It is not wrong.";
        e.flavor = {"* The DRIP burbles.", "* Plip. Plip. Plip.", "* The DRIP reflects your face. Upside down.", "* The air feels cool and damp."};
        e.acts = {{"CATCH", "* You hold your hand under the DRIP. It lands softly and giggles.", "Wheee!", 50, true, false},
                  {"LISTEN", "* You listen to its gurgling. It is telling a very long story.", "...and THEN I fell!", 50, true, false},
                  {"SPLASH", "* You splash it. It does not like that.", "Hey! Rude!", -25, false, true}};
        e.attacks = {{6.0f, {E(Emitter::RAIN, 0.32f, 2.2f, BK_DROP, DC_SKY, 0.08f, 3)}, ""},
                     {6.5f, {E(Emitter::RING, 1.8f, 1.5f, BK_DROP, DC_CYAN, 0.1f, 3, 18, 0.9f), E(Emitter::RAIN, 0.8f, 2.0f, BK_DROP, DC_SKY, 0.08f, 2)}, ""}};
        e.spareLine = "* The DRIP waves a little ripple at you and rolls away.";
        e.killLine = "* The DRIP splashes onto the floor.";
        e.fleeLine = "* You hop away from the DRIP.";
        e.taunts = {"Plip!", "I was a cloud once!"};
        e.reward = 3;
    }
    // ---- LUMOTH: a glowing moth ----------------------------------------------------------------------------------------
    {
        EnemyDef& e = d[EN_LUMOTH];
        e.id = EN_LUMOTH; e.name = "LUMOTH"; e.look = LOOK_LUMOTH; e.maxHp = 28; e.atk = 6; e.def = 2; e.height = 1.8f; e.scale = 1.2f;
        e.voiceSound = SND_BLIP_SWEET; e.voicePitch = 1.2f; e.music = MUS_BATTLE;
        e.intro = "* A LUMOTH flutters in, wings full of tiny stars.";
        e.check = "* LUMOTH - ATK 6 DEF 2. Lives for light. Is very, very bad at deciding which one to follow.";
        e.flavor = {"* The LUMOTH circles your ember.", "* Starlight dust sparkles in the air.", "* The LUMOTH bumps into a wall. Twice.", "* Its wings hum a soft chord."};
        e.acts = {{"GLOW", "* You let your ember shine. The LUMOTH is enchanted.", "So... bright... so warm...", 50, true, false},
                  {"DIM", "* You cover your ember. The LUMOTH calms down.", "Oh. A cozy dark.", 50, true, false},
                  {"SHOO", "* You wave your arms. The LUMOTH swoops in anger.", "Rude!", -30, false, true}};
        e.attacks = {{6.5f, {E(Emitter::SPIRAL, 0.13f, 1.9f, BK_STAR, DC_YELLOW, 0.085f, 2, 1, 0.42f)}, ""},
                     {6.5f, {E(Emitter::SEEK, 1.3f, 1.3f, BK_ORB, DC_LAVENDER, 0.13f, 3), E(Emitter::FAN, 1.8f, 2.4f, BK_STAR, DC_GOLD, 0.085f, 2, 3, 0.7f)}, ""}};
        e.spareLine = "* The LUMOTH dances once around your ember and flutters away.";
        e.killLine = "* The LUMOTH's glow fades.";
        e.fleeLine = "* You duck out of the LUMOTH's dust cloud.";
        e.taunts = {"Shiny!", "Which light is the real one?"};
        e.reward = 4;
    }
    // ---- THE LANTERNMOTHER: lives in the dark at the bottom of the Deep ------------------------------------------------------------
    {
        EnemyDef& e = d[EN_LANTERNMOTHER];
        e.id = EN_LANTERNMOTHER; e.name = "THE LANTERNMOTHER"; e.look = LOOK_LANTERNMOTHER; e.maxHp = 120; e.atk = 8; e.def = 5; e.boss = true; e.height = 4.0f; e.scale = 1.0f;
        e.voiceSound = SND_BLIP_SWEET; e.voicePitch = 0.55f; e.music = MUS_BOSS;
        e.intro = "* THE LANTERNMOTHER unfolds from the dark. Her lantern lights the whole cavern.";
        e.check = "* THE LANTERNMOTHER - ATK 8 DEF 5. Keeper of every lantern in the Deep. Has been alone with her light for a very long time.";
        e.flavor = {"* Her lantern sways. Shadows dance on the walls.", "* Thousands of tiny eyes blink at you.", "* The cavern hums with a low, sad note.", "* The light of the lure is warm. Too warm."};
        e.acts = {{"HUM", "* You hum the tune the cavern is humming. Her eyes soften.", "...that is my song.", 20, true, false},
                  {"SHOW EMBER", "* You hold up your ember. It shines beside her lantern.", "Another light... down here?", 25, true, false},
                  {"DIM LURE", "* You gently cover her lantern with your hand.", "...it is not so lonely in the dark, then.", 25, true, false},
                  {"OFFER HAND", "* You offer your hand. Her many eyes close.", "...may I?", 30, true, false},
                  {"RUN AWAY", "* You back away. The lantern flares!", "DO NOT LEAVE ME.", -30, false, true}};
        e.attacks = {{7.0f, {E(Emitter::BAR, 3.2f, 1.2f, BK_STAR, DC_GOLD, 0.12f, 4, 1, 1.7f)}, "Stay. Stay in the light."},
                     {7.0f, {E(Emitter::SEEK, 1.2f, 1.2f, BK_ORB, DC_AMBER, 0.14f, 3), E(Emitter::FAN, 1.6f, 2.0f, BK_STAR, DC_YELLOW, 0.09f, 3, 5, 1.1f)}, ""}};
        e.attacks2 = {{7.5f, {E(Emitter::SPIRAL, 0.11f, 2.0f, BK_STAR, DC_GOLD, 0.09f, 3, 1, 0.5f), E(Emitter::RING, 2.0f, 1.7f, BK_ORB, DC_AMBER, 0.12f, 3, 16, 1.0f)}, "Do you not like my lantern?"},
                      {7.5f, {E(Emitter::BAR, 2.8f, 1.5f, BK_STAR, DC_GOLD, 0.12f, 4, 1, 1.5f), E(Emitter::RAIN, 0.6f, 1.8f, BK_DROP, DC_SKY, 0.09f, 3)}, ""}};
        e.attacks3 = {{8.0f, {E(Emitter::BAR, 2.4f, 1.8f, BK_STAR, DC_GOLD, 0.12f, 4, 1, 1.35f), E(Emitter::RING, 1.7f, 1.9f, BK_ORB, DC_EMBER, 0.12f, 3, 18, 0.9f), E(Emitter::SEEK, 1.4f, 1.3f, BK_ORB, DC_PINK, 0.14f, 3)}, "I only wanted... company."}};
        e.spareLine = "* THE LANTERNMOTHER dims her lantern. Her light and yours shine together.";
        e.killLine = "* THE LANTERNMOTHER's lantern goes dark. The cavern is silent.";
        e.fleeLine = "* There is nowhere to run. Her lantern lights every wall.";
        e.taunts = {"Stay. Stay in the light.", "Do you not like my lantern?", "I only wanted... company."};
        e.reward = 25;
    }
    // ---- HUSHLING: a shy ghost in a bedsheet who never speaks above a whisper ---------------------------------------------
    {
        EnemyDef& e = d[EN_HUSHLING];
        e.id = EN_HUSHLING; e.name = "HUSHLING"; e.look = LOOK_HUSHLING; e.maxHp = 26; e.atk = 6; e.def = 2; e.height = 1.7f; e.scale = 1.1f;
        e.voiceSound = SND_BLIP3; e.voicePitch = 0.6f; e.music = MUS_BATTLE;
        e.intro = "* A HUSHLING drifts out of the flowers, finger to where its lips would be.";
        e.check = "* HUSHLING - ATK 6 DEF 2. Has not said a word in a hundred years. Is not sorry.";
        e.flavor = {"* The HUSHLING says nothing. Loudly.", "* It is very quiet. You can hear your own ember.", "* The HUSHLING straightens its sheet.", "* ...", "* A single, polite cough. Not from the HUSHLING."};
        e.acts = {{"WAVE", "* You wave. The HUSHLING slowly waves back.", "...", 50, true, false},
                  {"WHISPER", "* You whisper hello. It nods, very slightly.", "...hi.", 50, true, false},
                  {"BOO", "* You shout BOO. The HUSHLING shushes you. With force.", "SHHH!!", -30, false, true}};
        e.attacks = {{6.0f, {E(Emitter::FAN, 1.2f, 2.1f, BK_ORB, DC_LAVENDER, 0.11f, 3, 7, 1.7f)}, ""},
                     {6.5f, {E(Emitter::RING, 1.9f, 1.7f, BK_ORB, DC_WHITE, 0.1f, 3, 16, 1.1f), E(Emitter::AIMED, 1.4f, 2.6f, BK_ORB, DC_LAVENDER, 0.11f, 3, 1, 0, 0.7f)}, ""}};
        e.spareLine = "* The HUSHLING gives you a tiny, silent bow and fades into the flowers.";
        e.killLine = "* The HUSHLING falls quiet. Quieter than before.";
        e.fleeLine = "* You tiptoe away. The HUSHLING approves.";
        e.taunts = {"...", "..."};
        e.reward = 4;
    }
    // ---- THISTLE: a prickly flower in a pot; all spikes, no malice ----------------------------------------------------------
    {
        EnemyDef& e = d[EN_THISTLE];
        e.id = EN_THISTLE; e.name = "THISTLE"; e.look = LOOK_THISTLE; e.maxHp = 30; e.atk = 7; e.def = 3; e.height = 1.5f; e.scale = 1.15f;
        e.voiceSound = SND_BLIP1; e.voicePitch = 1.1f; e.music = MUS_BATTLE;
        e.intro = "* A THISTLE hops out of its pot and bristles at you.";
        e.check = "* THISTLE - ATK 7 DEF 3. Prickly because nobody ever hugged it. Reasonable.";
        e.flavor = {"* The THISTLE bristles.", "* A spike lands near your foot. An accident, probably.", "* The THISTLE sniffs. Pollen, mostly.", "* It looks like it wants a hug and a hundred miles of space."};
        e.acts = {{"WATER", "* You sprinkle some water on its petals. Its spikes droop.", "...ah. Thank you.", 50, true, false},
                  {"ADMIRE", "* You admire its petals. It blushes bright pink.", "I-I'm not THAT pretty!", 50, true, false},
                  {"PLUCK", "* You pluck a petal. The THISTLE gasps in horror.", "HOW RUDE!", -30, false, true}};
        e.attacks = {{6.5f, {E(Emitter::SPIRAL, 0.16f, 2.0f, BK_SPIKE, DC_PINK, 0.09f, 3, 1, 0.5f)}, ""},
                     {7.0f, {E(Emitter::LANES, 1.7f, 2.0f, BK_SPIKE, DC_LAVENDER, 0.1f, 3, 5), E(Emitter::RAIN, 0.7f, 1.8f, BK_SPIKE, DC_PINK, 0.09f, 3)}, ""}};
        e.spareLine = "* The THISTLE hops back into its pot, spikes soft as petals.";
        e.killLine = "* The THISTLE wilts.";
        e.fleeLine = "* You back away from the THISTLE's spikes.";
        e.taunts = {"Don't touch!", "Stay back, I mean it!"};
        e.reward = 5;
    }
    // ---- THE ECHO KING: a hollow ruler who only repeats what he hears -------------------------------------------------------
    {
        EnemyDef& e = d[EN_ECHOKING];
        e.id = EN_ECHOKING; e.name = "THE ECHO KING"; e.look = LOOK_ECHOKING; e.maxHp = 140; e.atk = 9; e.def = 6; e.boss = true; e.height = 3.4f; e.scale = 1.0f;
        e.voiceSound = SND_EVIL1; e.voicePitch = 0.7f; e.music = MUS_BOSS;
        e.intro = "* THE ECHO KING rises from his throne. Every footstep rings twice.";
        e.check = "* THE ECHO KING - ATK 9 DEF 6. Ruled a kingdom of silence. Now the silence repeats him.";
        e.flavor = {"* Your breath echoes. Echoes. Echoes.", "* The crown hums a hollow note.", "* The throne room is very large. And very empty.", "* THE ECHO KING watches you. His eyes repeat."};
        e.acts = {{"LISTEN", "* You listen to the echoes. They are all saying the same thing: hello?", "...hello? ...hello?", 25, true, false},
                  {"ECHO BACK", "* You repeat his words back to him. He pauses. Nobody ever did that.", "...you... heard me?", 25, true, false},
                  {"APPLAUD", "* You applaud. The throne room applauds back. Forever.", "...so many of me. So... loud.", 25, true, false},
                  {"SIT BESIDE", "* You sit on the steps beside his throne. It is quieter there.", "...it is quieter. With two.", 25, true, false},
                  {"LAUGH", "* You laugh at his crown. The laugh comes back at you. Ouch.", "HA. HA. HA. HA.", -30, false, true}};
        e.attacks = {{7.0f, {E(Emitter::WALL, 3.6f, 1.6f, BK_NOTE, DC_GOLD, 0.15f, 4, 1, 1.7f), E(Emitter::WALL, 3.6f, 1.6f, BK_NOTE, DC_SKY, 0.15f, 4, 1, 1.7f, 1.8f)}, "I only repeat what I hear."},
                     {7.0f, {E(Emitter::FAN, 1.6f, 2.1f, BK_NOTE, DC_GOLD, 0.11f, 3, 5, 1.0f), E(Emitter::FAN, 1.6f, 2.1f, BK_NOTE, DC_SKY, 0.11f, 3, 5, 1.0f, 0.8f)}, ""}};
        e.attacks2 = {{7.5f, {E(Emitter::BAR, 3.2f, 1.4f, BK_STAR, DC_GOLD, 0.12f, 4, 1, 1.5f), E(Emitter::RING, 2.6f, 1.6f, BK_NOTE, DC_SKY, 0.11f, 3, 12, 1.0f)}, "Echo. Echo. Echo."},
                      {7.5f, {E(Emitter::SEEK, 1.3f, 1.3f, BK_NOTE, DC_LAVENDER, 0.14f, 3), E(Emitter::RAIN, 0.6f, 1.8f, BK_NOTE, DC_GOLD, 0.1f, 3)}, ""}};
        e.attacks3 = {{8.0f, {E(Emitter::WALL, 3.4f, 1.8f, BK_NOTE, DC_GOLD, 0.15f, 4, 1, 1.3f), E(Emitter::SPIRAL, 0.24f, 1.8f, BK_STAR, DC_WHITE, 0.09f, 2, 1, 0.5f)}, "Please... say something new."}};
        e.spareLine = "* THE ECHO KING's voice stops echoing. For once, only one voice remains: his own.";
        e.killLine = "* THE ECHO KING's crown rings once, falls, and finally goes quiet.";
        e.fleeLine = "* The echoes block the door. There is no leaving.";
        e.taunts = {"I only repeat what I hear.", "Echo. Echo. Echo.", "Please... say something new."};
        e.reward = 30;
    }
    return d;
}
}  // namespace

const EnemyDef& enemyDef(int id) {
    static const std::vector<EnemyDef> defs = buildDefs();
    return defs[(size_t)(id < 0 || id >= EN_COUNT ? 0 : id)];
}
