#pragma once

#include "../tools/flag.hpp"

constexpr Flag FLAG_HUD_ALLOWED = Flag(0xD403, 6);

// Shopsanity unique purchases. Spare codes next to Naomi's Item #4 (0x02C4)
// and in the 0x0448 block. New game leaves them clear. PatchShopsanity
// writes FlagOn after the unique sale.
constexpr Flag FLAG_NAOMI_SHOP_1_UNIQUE = Flag(0xD38C, 1); // 0x02C1
constexpr Flag FLAG_NAOMI_SHOP_2_UNIQUE = Flag(0xD38C, 2); // 0x02C2
constexpr Flag FLAG_NAOMI_SHOP_3_UNIQUE = Flag(0xD38C, 3); // 0x02C3
constexpr Flag FLAG_LURVY_SHOP_1_UNIQUE = Flag(0xD3BD, 0); // 0x0448
constexpr Flag FLAG_LURVY_SHOP_2_UNIQUE = Flag(0xD3BD, 1); // 0x0449
constexpr Flag FLAG_LURVY_SHOP_3_UNIQUE = Flag(0xD3BD, 2); // 0x044A
constexpr Flag FLAG_LURVY_SHOP_4_UNIQUE = Flag(0xD3BD, 3); // 0x044B
constexpr Flag FLAG_SEPTIMUS_WAKE_UP_TALKING_ABOUT_RONAN = Flag(0xD358, 0);

constexpr Flag FLAG_SYBILL_HOLY_SWORD_VISION_1 = Flag(0xD3F3, 6);
constexpr Flag FLAG_SYBILL_HOLY_SWORD_VISION_2 = Flag(0xD3F3, 5);

constexpr Flag FLAG_UNDERGROUND_WATERWAY_OPENED = Flag(0xD370, 4);

constexpr Flag FLAG_REMOVED_TREE_TO_CLIFFS_OF_MADNESS = Flag(0xD35F, 5);
constexpr Flag FLAG_CHANGE_SIGN_TO_CLIFFS_OF_MADNESS = Flag(0xD34F, 3);

constexpr Flag FLAG_CAN_ACTIVATE_MEGALITHS = Flag(0xD3E6, 0);

constexpr Flag FLAG_LEARNED_ABOUT_MERRICK_WANTING_FALCONS = Flag(0xD3E6, 6);
constexpr Flag FLAG_TALKED_WITH_MERRICK = Flag(0xD3E6, 7);
constexpr Flag FLAG_TALKED_WITH_MERRICK_ABOUT_FALCONS = Flag(0xD3E7, 0);
constexpr Flag FLAG_ACCEPTED_MERRICK_DEAL_ABOUT_FALCONS = Flag(0xD3E9, 1);

constexpr Flag FLAG_OPENED_LAKE_SHRINE_EXTERIOR_MAIN_GATE = Flag(0xD3B2, 7);
constexpr Flag FLAG_LAKE_SHRINE_EXTERIOR_RIGHT_GARDEN_BUTTON = Flag(0xD3C1, 7);
constexpr Flag FLAG_LAKE_SHRINE_EXTERIOR_LEFT_GARDEN_BUTTON = Flag(0xD3C2, 0);
constexpr Flag FLAG_LAKE_SHRINE_EXTERIOR_GARDEN_MIDDLE_GATE = Flag(0xD3C2, 6);

constexpr Flag FLAG_LAKE_SHRINE_INTERIOR_MELZAS_INTRO_CUTSCENE_1 = Flag(0xD3B3, 2);
constexpr Flag FLAG_LAKE_SHRINE_INTERIOR_MELZAS_INTRO_CUTSCENE_2 = Flag(0xD3B3, 3);
constexpr Flag FLAG_LAKE_SHRINE_NW_SEAL_BROKEN = Flag(0xD3B3, 4);
constexpr Flag FLAG_LAKE_SHRINE_W_SEAL_BROKEN = Flag(0xD3B3, 5);
constexpr Flag FLAG_LAKE_SHRINE_SW_SEAL_BROKEN = Flag(0xD3B3, 6);
constexpr Flag FLAG_LAKE_SHRINE_SE_SEAL_BROKEN = Flag(0xD3B3, 7);
constexpr Flag FLAG_LAKE_SHRINE_E_SEAL_BROKEN = Flag(0xD3B4, 0);
constexpr Flag FLAG_LAKE_SHRINE_NE_SEAL_BROKEN = Flag(0xD3B4, 1);

constexpr Flag FLAG_CAN_ENTER_LARS_CRYPT = Flag(0xD351, 0);
constexpr Flag FLAG_OTHER_FLOWERS_ARE_IN_GRAVEYARD = Flag(0xD34D, 7);
constexpr Flag FLAG_CAN_PUT_FLOWERS_IN_GRAVEYARD = Flag(0xD351, 1);
constexpr Flag FLAG_CAN_EXIT_LARS_CRYPT = Flag(0xD34E, 0);

constexpr Flag FLAG_MAGYSCAR_WALL_IS_CRACKED = Flag(0xD357, 5);
// Event code 0x00D7. Set by Uma's victory script on Magyscar map 95.
constexpr Flag FLAG_MAGYSCAR_BOSS_BEATEN = Flag(0xD34E, 7);
// Event code 0x02C8. Set by the post-Magyscar Inoa dialog about Ronan.
// Overworld C2 spawns Septimus only when this AND FLAG_MAGYSCAR_BOSS_BEATEN are on.
constexpr Flag FLAG_POST_MAGYSCAR_STORY = Flag(0xD38D, 0);

constexpr Flag FLAG_COAL_MINE_BOSS_BEATEN = Flag(0xD395, 5);

constexpr Flag FLAG_NIRUDE_IS_BROKEN = Flag(0xD34F, 5);
constexpr Flag FLAG_TORLA_GEYSERS_ACTIVE = Flag(0xD37A, 3);

// Event code 0x04C6. Overworld E1 Moai one-shot wake-up. Do not set at new game.
constexpr Flag FLAG_NIRUDE_STATUES_VULNERABLE = Flag(0xD3CC, 6);
// Event code 0x04E0. Set by the Overworld E1 statue-activation script (B[14]).
constexpr Flag FLAG_SAW_NIRUDE_STATUES_ACTIVATION_CUTSCENE = Flag(0xD3D0, 0);
// Event code 0x04D6. Set by the Overworld E1 top-left Miming script and by map 424.
constexpr Flag FLAG_NIRUDE_SAW_TOP_LEFT_CUTSCENE = Flag(0xD3CE, 6);
constexpr Flag FLAG_NIRUDE_LOWER_BOULDER_REMOVED = Flag(0xD3CE, 7);

constexpr Flag FLAG_PLACED_RUBY_CREST = Flag(0xD3CA, 0);
constexpr Flag FLAG_PLACED_SAPPHIRE_CREST = Flag(0xD3CA, 1);
constexpr Flag FLAG_PLACED_TOPAZ_CREST = Flag(0xD3CA, 2);
constexpr Flag FLAG_PLACED_AGATE_CREST = Flag(0xD3CA, 5);
constexpr Flag FLAG_PLACED_EMERALD_CREST = Flag(0xD3CA, 4);
constexpr Flag FLAG_PLACED_GARNET_CREST = Flag(0xD3CA, 3);
constexpr Flag FLAG_PLACED_DIAMOND_CREST = Flag(0xD3CA, 6);

constexpr Flag FLAG_LARS_CRYPT_SAGES_IN_GOOD_ORDER = Flag(0xD3C8, 6);
constexpr Flag FLAG_LARS_CRYPT_TALKED_WITH_MASTER_SAGE_ONCE = Flag(0xD3C8, 7);
constexpr Flag FLAG_LARS_CRYPT_SAGES_CUTSCENE_ACTIVE = Flag(0xD343, 7);

constexpr Flag FLAG_CASINO_SHOOTING_RANGE_1_WIN =  Flag(0xD3F6, 1);
constexpr Flag FLAG_CASINO_SHOOTING_RANGE_2_WINS = Flag(0xD3F6, 2);
constexpr Flag FLAG_CASINO_SHOOTING_RANGE_3_WINS = Flag(0xD3F6, 3);
constexpr Flag FLAG_CASINO_SHOOTING_RANGE_4_WINS = Flag(0xD3F6, 4);
constexpr Flag FLAG_CASINO_SHOOTING_RANGE_BANNED = Flag(0xD3F6, 6);

constexpr Flag FLAG_CASINO_ROULETTE_1_WIN =  Flag(0xD3F6, 7);
constexpr Flag FLAG_CASINO_ROULETTE_2_WINS = Flag(0xD3F6, 8);
constexpr Flag FLAG_CASINO_ROULETTE_3_WINS = Flag(0xD3F7, 0);
constexpr Flag FLAG_CASINO_ROULETTE_4_WINS = Flag(0xD3F7, 1);
constexpr Flag FLAG_CASINO_ROULETTE_BANNED = Flag(0xD3F7, 3);

constexpr Flag FLAG_CASINO_SLIME_1_WIN =  Flag(0xD3F7, 5);
constexpr Flag FLAG_CASINO_SLIME_2_WINS = Flag(0xD3F7, 6);
constexpr Flag FLAG_CASINO_SLIME_3_WINS = Flag(0xD3F7, 7);
constexpr Flag FLAG_CASINO_SLIME_4_WINS = Flag(0xD3F8, 0);
constexpr Flag FLAG_CASINO_SLIME_BANNED = Flag(0xD3F8, 2);

constexpr Flag FLAG_LURVY_WELCOMED_US_ONCE = Flag(0xD3BE, 2);

// Event code 0x0672. Overworld D3 (map 15) B[1] checks it before the manor
// door. When it is on, the script ends and never takes control or spawns the
// three Murggs (entities 0–2, sprite 0x5B). The scene itself FlagOns it once
// those Murggs are gone. Nothing else reads or writes the bit.
constexpr Flag FLAG_OVERWORLD_D3_MURGG_AMBUSH_DONE = Flag(0xD402, 2);

constexpr Flag FLAG_ANCIENT_SHRINE_SYBOLS_PILLAR_ROOM_CLEARED = Flag(0xD3F8, 7);
constexpr Flag FLAG_JESS_TALKED_LEAVING_HOUSE_ON_GAME_START = Flag(0xD334, 7);

// Event code 0x03B8. Fairy Pond map 161 entity 6, the reward chest.
// PatchFairyPond writes it into the collected halfword. New game leaves it clear.
// Map 161 script B[1] sealed the pond with 0x03A3. PatchFairyPond skips that FlagOn.
constexpr Flag FLAG_FAIRY_POND_REWARD_CHEST = Flag(0xD3AB, 0);

// Event code 0x03B9. Tarn's Manor map 117, the table in the final room.
// PatchTarnManor writes it on the entity. The obtain popup FlagOns it, and so
// does the Book of Elna scene when that scene is the path that runs. New game
// leaves it clear. Story flag 0x006C is unchanged and is not this check.
constexpr Flag FLAG_TARNS_MANOR_TABLE = Flag(0xD3AB, 1);

// Event code 0x0703. Olen's Nightmare map 362, the falcon after the four Murggs.
// Retail stores collected halfword 0 at record 0x4F9F570. FlagOn(0) sets
// nothing, so the chest would be full on every later visit. PatchDreamChestFlags
// writes this bit. New game leaves it clear. Bit 6 of this byte is Meia's
// Dream Life Vessel (0x0706) and is not spare.
constexpr Flag FLAG_OLENS_NIGHTMARE_FALCON = Flag(0xD414, 3);

// Spare boss-beaten bits. PatchDreams sets the bit when that
// dream's boss is cleared, then warps to Inoa. A later visit that
// reaches the boss warps out without the fight. New game leaves the
// bits clear. Nothing else reads or writes them.
//
// 0x0667 is Wendell, map 44. 0x0663 is the vanilla completion bit on
// the same byte. The Inoa well (map 475) reads 0x0663 to choose a
// story line, so the dream exit leaves 0x0663 clear.
//
// 0x066A–0x066D are Kline, Bonaire, Giles, and Nestus. 0x0668 and
// 0x0669 are the other live bits on that byte and stay as they are.
// Meia and Elene have no beaten bit: Meia has no boss, and Elene's
// clear is the talk after the four eyes.
constexpr Flag FLAG_WENDELLS_DREAM_BOSS = Flag(0xD400, 7);

// Event code 0x0661. Wendell's Dream (map 44) script B[2] sets it at the
// end of the scene by the first lever, where Wendell calls for help while
// five slimes surround him. B[2] skips that scene once it is on. The
// levers (D[8]) do nothing while it is off, and the five slimes
// (C[18]-C[22]) only reach the spots the boss intro waits on once it is
// on. With Dreamsanity on, PatchDreams sets it at new game, so the scene
// never plays and the levers work from the first visit. It shares a byte
// with FLAG_WENDELLS_DREAM_BOSS (0x0667).
constexpr Flag FLAG_WENDELLS_DREAM_SLIMES_SCENE_SEEN = Flag(0xD400, 1);
constexpr Flag FLAG_KLINES_DREAM_BOSS = Flag(0xD401, 2);
constexpr Flag FLAG_BONAIRES_DREAM_BOSS = Flag(0xD401, 3);
constexpr Flag FLAG_GILES_DREAM_BOSS = Flag(0xD401, 4);
constexpr Flag FLAG_NESTUS_DREAM_BOSS = Flag(0xD401, 5);

// Event codes 0x02A9 and 0x02AA, two scenes in Bonaire's Dream. With
// dreamsanity on, PatchDreams sets both at new game, so the first visit
// takes the path a later visit already takes. Neither scene leaves
// anything behind that needs a fixup.
//
// 0x02A9: map 42 script B[1] plays the scene where Sara leads Bonaire
// through the cave, then sets this flag. B[1] waits for the flag to be
// off, so it never starts once the flag is on. Both actors are gone by
// the end of the scene.
constexpr Flag FLAG_BONAIRES_DREAM_CAVE_SCENE_SEEN = Flag(0xD389, 1);
// 0x02AA: map 41 script B[2] plays the scene on the bridge before the
// boss door, sets this flag, and then spawns three enemies and the
// rolling ball. Once the flag is on, B[2] jumps straight to that spawn.
constexpr Flag FLAG_BONAIRES_DREAM_BRIDGE_SCENE_SEEN = Flag(0xD389, 2);

// Event code 0x00F8. Olen's Nightmare (map 363) script C[1] sets it in
// the scene where Zane opens the gate and starts the engine. It is the
// only lasting flag that scene sets. Once it is on, A[3] puts Zane by
// the levers, C[4] leaves the gate raised, C[7] starts the engine, and
// C[1] only repeats the lever order when Zane is talked to. With
// dreamsanity on, PatchDreams sets it at new game, so the scene never
// plays. No script edit is needed.
constexpr Flag FLAG_OLENS_NIGHTMARE_ENGINE_STARTED = Flag(0xD353, 0);

// Meia's Dream progress. With dreamsanity and meiaPuzzlesPresolved both
// on, PatchDreams sets all twelve at new game. The Spy the Guy game is
// then waiting on the hub. Its win flag, 0x020A, stays clear.
//
// Each puzzle platform sets one of these. Maps 441 and 442 then load
// that room as solved, and the hub spawns the next Meia.
constexpr Flag FLAG_MEIAS_DREAM_PUZZLE_1_SOLVED = Flag(0xD375, 3); // 0x020B
constexpr Flag FLAG_MEIAS_DREAM_PUZZLE_2_SOLVED = Flag(0xD375, 4); // 0x020C
constexpr Flag FLAG_MEIAS_DREAM_PUZZLE_3_SOLVED = Flag(0xD375, 5); // 0x020D
constexpr Flag FLAG_MEIAS_DREAM_PUZZLE_4_SOLVED = Flag(0xD375, 6); // 0x020E
constexpr Flag FLAG_MEIAS_DREAM_PUZZLE_5_SOLVED = Flag(0xD375, 7); // 0x020F
constexpr Flag FLAG_MEIAS_DREAM_PUZZLE_6_SOLVED = Flag(0xD376, 0); // 0x0210
// Map 440 scripts B[1]-B[6] keep one hub door each shut until its flag
// is on. Meia sets it after the tag scene that opens that door. Door 1
// leads to puzzle 1, door 2 to puzzle 2, and so on.
constexpr Flag FLAG_MEIAS_DREAM_DOOR_1_OPEN = Flag(0xD372, 4);   // 0x01F4
constexpr Flag FLAG_MEIAS_DREAM_DOOR_2_OPEN = Flag(0xD372, 5);   // 0x01F5
constexpr Flag FLAG_MEIAS_DREAM_DOOR_3_OPEN = Flag(0xD372, 7);   // 0x01F7
constexpr Flag FLAG_MEIAS_DREAM_DOOR_4_OPEN = Flag(0xD373, 1);   // 0x01F9
constexpr Flag FLAG_MEIAS_DREAM_DOOR_5_OPEN = Flag(0xD373, 4);   // 0x01FC
constexpr Flag FLAG_MEIAS_DREAM_DOOR_6_OPEN = Flag(0xD375, 1);   // 0x0209

// Speaker lines that had no permanent bit of their own. PatchApplyHintText
// sets each one when that line has been dismissed. New game leaves them clear.
// 0x0058 is the next spare code and is not used: Jess has no safe byte.
constexpr Flag FLAG_SPEAKER_HINT_NIRUDE = Flag(0xD33E, 3);       // 0x0053
constexpr Flag FLAG_SPEAKER_HINT_WILDA = Flag(0xD33E, 4);        // 0x0054
constexpr Flag FLAG_SPEAKER_HINT_COAL_MINE = Flag(0xD33E, 5);    // 0x0055
constexpr Flag FLAG_SPEAKER_HINT_ANCIENT_SHRINE = Flag(0xD33E, 6); // 0x0056
constexpr Flag FLAG_SPEAKER_HINT_STENIA = Flag(0xD33E, 7);       // 0x0057
constexpr Flag FLAG_SPEAKER_HINT_NAVA = Flag(0xD33F, 1);         // 0x0059

// Riverside bar map 394, B[2]. PatchApplyHintText sets one bit when that
// prize sign's text has been dismissed. New game leaves them clear.
// 0x0058, bit 0 of this byte, stays unused.
constexpr Flag FLAG_CASINO_SIGN_SLIME_SMASH = Flag(0xD33F, 2);      // 0x005A
constexpr Flag FLAG_CASINO_SIGN_HIT_YOUR_MARK = Flag(0xD33F, 3);    // 0x005B
constexpr Flag FLAG_CASINO_SIGN_WHEEL_OF_FORTUNE = Flag(0xD33F, 4); // 0x005C
