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

// Speeds are in pixels per this unit per second
const float PIXEL_PER_SEC_100 = 100;
const float PIXEL_PER_SEC_200 = 200;
const float PIXEL_PER_SEC_300 = 300;

// Easing speed of the mini-bosses' crossing move
const float X_EASING_SPEED = 30;

// Enemy shooting times (ms)
const float PASSIVE_SHOOTER_TIME = 2000;
const float AGGRESSIVE_SHOOTER_TIME = 1000;
const float DESTROY_BUILDING_SHOOTER_TIME = 500;

// Wreck00 hover, movement, and building attack tuning
const float WRECK00_HOVER_AMP = 8;
const float WRECK00_HOVER_PERIOD = 1500;
const float WRECK00_HOVER_RAMP = 500;
const float WRECK00_LOCK_CHANCE = 0.55;
const int WRECK00_MAX_LOCKS = 3;
const float WRECK00_LOCK_COOLDOWN = 15000;
const float WRECK00_LEG_SPEED_MIN = 0.7;
const float WRECK00_LEG_SPEED_MAX = 1.4;
const float WRECK00_LOCK_SPEED_MIN = 1.0;
const float WRECK00_LOCK_SPEED_MAX = 1.0;
const float WRECK00_PATH_AMP_MIN = 40;
const float WRECK00_PATH_AMP_MAX = 110;
const float WRECK00_PATH_MIN_Y = -90;
const float WRECK00_PATH_MAX_Y = 240;
const float WRECK00_OVERSHOOT_CHANCE = 0.35;
const float WRECK00_OVERSHOOT_MIN = 30;
const float WRECK00_OVERSHOOT_MAX = 70;
const float WRECK00_OVERSHOOT_MIN_LEG = 250;
const float WRECK00_SETTLE_TIME = 0.6;

// Mini-bosses
const float MINI_BOSS_00_MINE_TRIGGER_DIST = 1100;
const float MINI_BOSS_00_MINE_TRIGGER_Y = 250;
const int MINI_BOSS_00_MINE_INTERVAL_MIN = 700;
const int MINI_BOSS_00_MINE_INTERVAL_MAX = 1200;
const float MINI_BOSS_00_MINE_DROP_OFFSET = 50;
const float MINI_BOSS_00_MINE_LEAD = 0.5;
const int MINI_BOSS_00_MINE_SCATTER = 30;
const float MINI_BOSS_00_MINE_TOP_Y = 263;
const float MINI_BOSS_00_MINE_BOTTOM_Y = -331;
const float MINI_BOSS_00_MINE_DRAG = 3;
const float MINI_BOSS_00_MINE_GRAVITY = 150;
const int MINI_BOSS_00_MINE_SPIN_MIN = 540;
const int MINI_BOSS_00_MINE_SPIN_MAX = 900;
const float MINI_BOSS_00_MINE_TUMBLE = 120;
const float MINI_BOSS_00_MINE_LIFETIME = 6000;

const int MINI_BOSS_00_DEATH_BURST_INTERVAL_MIN = 100;
const int MINI_BOSS_00_DEATH_BURST_INTERVAL_MAX = 220;
const float MINI_BOSS_00_DEATH_BURST_SCALE_MIN = 1.5;
const float MINI_BOSS_00_DEATH_BURST_SCALE_MAX = 3;
