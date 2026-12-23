
//
//  FILE:  game_defs.as
//  DESC:  Game defines shared by the (main) and (run) script groups
//

namespace NGameDefs
{
    // The world loops at this distance from its center
    const float GAMEPLAY_LOOPING_WRAP_DIST = 5600;

    // The static background layers wrap at this distance
    const float LOOPING_BKG_WRAP_DIST = 1280;

    // The enemies render across the wrap point in a wider band than the
    // buildings (big enemies like the boss sit right up to it)
    const float ENEMY_WRAP_RENDER_DIST = 4500;

    // The player ship
    const float PLAYER_SHIP_SPEED = 12;
    const float PLAYER_SHIP_BOOST_SPEED = 16;
    const float PLAYER_HEALTH_MAX = 100;
    const float PLAYER_BOOST_MAX = 3000;
    const float PLAYER_SHIELD_MAX = 1000;
    const float SHIELD_RECHARGE_SPEED = 0.05;
    const float CAMERA_EASING_OFFSET = 350;

    // Explosion offsets when something rams the ship
    const float RAM_EXPLODE_SHIFT_X = 16;
    const float RAM_EXPLODE_SHIFT_Y = 8;

    // Game events
    const int EGE_BUILDING_DESTROYED = 0x9100;
    const int EGE_RESTART = 0x9101;
    const int EGE_ENEMY_KILLED = 0x9102;
    const int EGE_BUILDING_SAVED = 0x9103;
    const int EGE_HEALTH_SPAWNED = 0x9104;

    // Speeds are in pixels per this unit per second
    const float PIXEL_PER_SEC_100 = 100;

    // Enemy shooting times (ms)
    const float PASSIVE_SHOOTER_TIME = 2000;
    const float AGGRESSIVE_SHOOTER_TIME = 1000;
    const float DESTROY_BUILDING_SHOOTER_TIME = 500;

    // Damage a wreck00 and its shot do to the player ship
    const float WRECK00_SHOT_DAMAGE = 10;
    const float WRECK00_AGGRESSIVE_SHOT_DAMAGE = 20;
    const float WRECK00_RAM_DAMAGE = 15;
    const float WRECK00_RAM_COOLDOWN = 500;

    // Wreck00
    const int MIN_WRECK00 = 6;
    const int MAX_WRECK00 = 30;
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

    // Node user ids, from the strategies' <node id="">
    const int PLAYER_SHIP_ID = 0;
    const int PLAYER_SHOT_ID = 1;
    const int WRECK00_SHIP_ID = -3;
    const int WRECK00_SHOT_ID = -2;
    const int HEALTH_CHARACTER = -50;
    const int HEALTH_HELP = -51;
}
