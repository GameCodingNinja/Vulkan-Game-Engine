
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

    // Node user ids, from the strategies' <node id="">
    const int PLAYER_SHIP_ID = 0;
    const int PLAYER_SHOT_ID = 1;
    const int WRECK00_SHIP_ID = -3;
    const int WRECK00_SHOT_ID = -2;
    const int HEALTH_CHARACTER = -50;
}
