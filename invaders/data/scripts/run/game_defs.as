//
//  FILE:  game_defs.as
//  DESC:  Game event and run defines. Game events start at 0x9100.
//         The values match source/state/gamedefs.h and the JavaScript game.
//

const int EGE_BUILDING_DESTROYED = 0x9100;
const int EGE_RESTART = 0x9101;
const int EGE_BOSS_DEFEATED = 0x9106;

// The world loops at this distance from its center
const float GAMEPLAY_LOOPING_WRAP_DIST = 5600;

// Explosion offsets when something rams the player ship
const float RAM_EXPLODE_SHIFT_X = 16;
const float RAM_EXPLODE_SHIFT_Y = 8;

// Node user ids, from the strategies' <node id="">
const int PLAYER_SHIP_ID = 0;
const int PLAYER_SHOT_ID = 1;

const int WRECK00_SHOT_ID = -2;
const int WRECK00_SHIP_ID = -3;
const int MINI_BOSS_00_SHIP_ID = -4;
const int MINI_BOSS_01_SHIP_ID = -5;
const int PEST00_SHIP_ID = -6;
const int PEST00_SHOT_ID = -7;
const int MINI_BOSS_00_MINE_ID = -8;
const int PEST01_SHIP_ID = -9;
const int PEST01_SHOT_ID = -10;
const int BOSS00_SHIP_ID = -20;
const int BOSS00_SHOT_ID = -21;
const int HEALTH_CHARACTER = -50;
const int HEALTH_HELP = -51;
