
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

    // The buildings are also rendered with the wrap around camera once the
    // view is past these
    const float BUILDINGS_WRAP_RENDER_MIN = -4900;
    const float BUILDINGS_WRAP_RENDER_MAX = 5000;

    // The enemies render across the wrap point in a wider band than the
    // buildings (big enemies like the boss sit right up to it)
    const float ENEMY_WRAP_RENDER_DIST = 4500;

    // Clouds
    const int MAX_CLOUDS = 8;
    const int CLOUD_MIN_Y = -150;
    const int CLOUD_MAX_Y = 300;

    // Radar strip scale
    const float RADAR_SCALE = 0.1;

    // The player ship
    const float PLAYER_SHIP_TOP_SPEED = 12;
    const float PLAYER_SHIP_BOOST_TOP_SPEED = 16;
    const float DEFAULT_SHIP_PROGRESS_BAR_VALUE = 100;
    const float DEFAULT_SHIP_BOOST_BAR_VALUE = 3000;
    const float DEFAULT_SHIP_SHIELD_BAR_VALUE = 1000;
    const float SHIELD_RECHARGE_SPEED = 0.05;
    const float SHIELD_OVERDRIVE_SCALE = 1.5;
    const float CAMERA_EASING_OFFSET = 350;
    const int RAPID_FIRE_INTERVAL = 150;

    // Game over reward choices and default start menu message
    const int GAME_START_MENU_DEFAULT_MSG = 0;
    const int REWARD_FEATURE_UNLIMITED_BOOST = 1;
    const int REWARD_FEATURE_DOUBLE_HEALTH = 2;
    const int REWARD_FEATURE_HEAL_OVER_TIME = 3;
    const int REWARD_FEATURE_RAPID_FIRE = 4;
    const int REWARD_FEATURE_SHIELD_OVERDRIVE = 5;

    // Heals and scores
    const float HEALTH_CHARACTER_HEAL = 30;
    const int HEALTH_CHAR_THRESHOLD = 3;
    const float BUILDING_SAVE_HEAL = 10;
    const int BUILDING_SAVE_BONUS = 2;

    // Explosion offsets when something rams the ship
    const float RAM_EXPLODE_SHIFT_X = 16;
    const float RAM_EXPLODE_SHIFT_Y = 8;

    // Game events
    const int EGE_BUILDING_DESTROYED = 0x9100;
    const int EGE_RESTART = 0x9101;
    const int EGE_BOSS_DEFEATED = 0x9106;

    // Speeds are in pixels per this unit per second
    const float pixel_per_sec_100 = 100;
    const float pixel_per_sec_200 = 200;
    const float pixel_per_sec_300 = 300;

    // Easing speed of the mini-bosses' crossing move
    const float X_EASING_SPEED = 30;

    // Enemy shooting times (ms)
    const float passive_shooter_time = 2000;
    const float aggressive_shooter_time = 1000;
    const float destroy_building_shooter_time = 500;

    // Damage a wreck00 and its shot do to the player ship
    const float WRECK00_SHOT_DAMAGE = 10;
    const float WRECK00_AGGRESSIVE_SHOT_DAMAGE = 20;
    const float WRECK00_RAM_DAMAGE = 15;
    const float WRECK00_RAM_COOLDOWN = 500;

    // Wreck00
    const int WRECK00_SHIP_HIT_COUNT = 3;
    const int WRECK00_SHIP_HIT_VALUE = 1;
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

    // Mini-bosses
    const float MINI_BOSS_RAM_DAMAGE = 15;
    const float MINI_BOSS_RAM_COOLDOWN = 1000;

    const int MINI_BOSS_00_SHIP_HIT_VALUE = 5;
    const int MINI_BOSS_01_SHIP_HIT_VALUE = 3;

    const int MINI_BOSS_00_INITIAL_SHIP_HIT_COUNT = 30;
    const int MINI_BOSS_00_MAX_SHIP_HIT_COUNT = 60;
    const int MINI_BOSS_00_SHIP_HIT_INC = 5;
    const int MINI_BOSS_01_INITIAL_SHIP_HIT_COUNT = 10;
    const int MINI_BOSS_01_MAX_SHIP_HIT_COUNT = 60;
    const int MINI_BOSS_01_SHIP_HIT_INC = 5;

    const int MINI_BOSS_01_RUN_THRESHOLD = 3;
    const int MINI_BOSS_00_RUN_THRESHOLD = 5;
    const int MAX_MINI_BOSS_STREAK = 2;

    // mini_boss_00's mines
    const float MINI_BOSS_00_MINE_DAMAGE = 5;
    const float MINI_BOSS_00_MINE_TRIGGER_DIST = 1100;   // The player is behind it within this (X)
    const float MINI_BOSS_00_MINE_TRIGGER_Y = 250;       // ...and within this (Y)
    const float MINI_BOSS_00_MINE_INTERVAL_MIN = 700;    // ms between mines
    const float MINI_BOSS_00_MINE_INTERVAL_MAX = 1200;
    const float MINI_BOSS_00_MINE_DROP_OFFSET = 50;      // Dropped this far behind its center
    const float MINI_BOSS_00_MINE_LEAD = 0.5;            // Thrown to where the player will be this long ahead (sec)
    const float MINI_BOSS_00_MINE_SCATTER = 30;          // ...give or take this (px)
    const float MINI_BOSS_00_MINE_TOP_Y = 263;           // The player ship's height range
    const float MINI_BOSS_00_MINE_BOTTOM_Y = -331;
    const float MINI_BOSS_00_MINE_DRAG = 3;              // Air drag (1/s)
    const float MINI_BOSS_00_MINE_GRAVITY = 150;         // px/s/s
    const float MINI_BOSS_00_MINE_SPIN_MIN = 540;        // deg/s
    const float MINI_BOSS_00_MINE_SPIN_MAX = 900;
    const float MINI_BOSS_00_MINE_TUMBLE = 120;
    const float MINI_BOSS_00_MINE_LIFETIME = 6000;       // ms

    // mini_boss_00's death bursts
    const float MINI_BOSS_00_DEATH_BURST_INTERVAL_MIN = 100;    // ms
    const float MINI_BOSS_00_DEATH_BURST_INTERVAL_MAX = 220;
    const float MINI_BOSS_00_DEATH_BURST_SCALE_MIN = 1.5;
    const float MINI_BOSS_00_DEATH_BURST_SCALE_MAX = 3;

    // Pests, from the JavaScript game (gamedefs.js and the run state)
    const int MAX_PEST_STREAK = 2;
    const int PEST00_AVOID_ACCEL = 3000;
    const int PEST00_AVOID_DIST = 1100;
    const int PEST00_AVOID_SPEED = 1300;
    const int PEST00_AVOID_TURN_RATE = 300;
    const int PEST00_AVOID_WAVE_AMP = 45;
    const float PEST00_BAND_LOOKAHEAD = 0.25;
    const int PEST00_CATCH_GRACE = 1000;
    const int PEST00_CHARGE_ACCEL = 2500;
    const int PEST00_CHARGE_ARRIVE_DIST = 150;
    const int PEST00_CHARGE_BRAKE = 2500;
    const int PEST00_CHARGE_SCREEN_MARGIN = 120;
    const int PEST00_CHARGE_SPEED = 1300;
    const int PEST00_CHARGE_STOP_DIST = 350;
    const int PEST00_CHARGE_TURN_RATE = 270;
    const int PEST00_CHARGE_VIEW_TIME = 1000;
    const int PEST00_DESCEND_PIXELS_PER_SEC = 300;
    const int PEST00_DODGE_ANGLE = 60;
    const float PEST00_DODGE_CHANCE = 0.5;
    const int PEST00_DODGE_COOLDOWN = 600;
    const int PEST00_DODGE_DIST = 450;
    const int PEST00_DODGE_TIME = 250;
    const int PEST00_DODGE_TURN_RATE = 720;
    const int PEST00_DODGE_Y = 60;
    const int PEST00_FLEE_ACCEL = 3000;
    const int PEST00_FLEE_DIST = 2500;
    const int PEST00_FLEE_SPEED = 800;
    const int PEST00_FLEE_TURN_RATE = 400;
    const int PEST00_FLEE_VOLLEY_DELAY = 2500;
    const int PEST00_LOOP_TIME_MAX = 6000;
    const int PEST00_LOOP_TIME_MIN = 3000;
    const int PEST00_LOOP_TURN_RATE = 200;
    const int PEST00_MAX_Y = 230;
    const int PEST00_MIN_Y = -110;
    const int PEST00_MISSILE_DAMAGE = 5;
    const float PEST00_MISSILE_LAUNCH_SPEED = 0.5;
    const int PEST00_MISSILE_LAUNCH_TIME = 200;
    const int PEST00_MISSILE_LIFETIME = 8000;
    const int PEST00_MISSILE_LOCK_ALIGN = 10;
    const int PEST00_MISSILE_LOCK_DIST = 200;
    const int PEST00_MISSILES_MAX = 5;
    const int PEST00_MISSILE_SPAWN_OFFSET = 25;
    const float PEST00_MISSILE_SPEED = 0.35;
    const int PEST00_MISSILE_TURN_RATE = 220;
    const int PEST00_RAM_COOLDOWN = 500;
    const int PEST00_RAM_DAMAGE = 15;
    const int PEST00_ROAM_ACCEL = 800;
    const int PEST00_ROAM_DIST_MAX = 2400;
    const int PEST00_ROAM_DIST_MIN = 1200;
    const int PEST00_ROAM_KEEP_AWAY = 1000;
    const int PEST00_ROAM_SPEED = 450;
    const int PEST00_ROAM_TURN_RATE = 180;
    const int PEST00_SHIP_CLEAR_DIST = 220;
    const int PEST00_SHIP_HIT_COUNT = 3;
    const int PEST00_SHIP_HIT_VALUE = 2;
    const int PEST00_SHIP_ID = -6;
    const int PEST00_SHOT_ID = -7;
    const int PEST00_SPAWN_DIST_MAX = 3000;
    const int PEST00_SPAWN_DIST_MIN = 1500;
    const int PEST00_SPIN_RATE = 6;
    const float PEST00_SPIN_RATE_MIN = 2.5;
    const float PEST00_SPIN_UP_SEC = 0.3;
    const int PEST00_SPIN_WAIT_MAX = 1500;
    const int PEST00_SWOOP_ANGLE_MAX = 50;
    const int PEST00_SWOOP_ANGLE_MIN = 20;
    const float PEST00_SWOOP_FLIP_CHANCE = 0.8;
    const float PEST00_SWOOP_LONG_CHANCE = 0.5;
    const int PEST00_SWOOP_LONG_MAX = 1800;
    const int PEST00_SWOOP_LONG_MIN = 1000;
    const int PEST00_SWOOP_SHORT_MAX = 600;
    const int PEST00_SWOOP_SHORT_MIN = 350;
    const int PEST00_VIEW_TOP = 295;
    const int PEST00_VOLLEY_INTERVAL = 2000;
    const int PEST00_WAVE_AMP = 35;
    const int PEST00_WAVE_PERIOD = 1600;
    const int PEST01_ARRIVE_RATE = 3;
    const int PEST01_ATTACK_TIME = 60000;
    const int PEST01_AVOID_GRACE = 3000;
    const int PEST01_AVOID_TIME_MAX = 15000;
    const int PEST01_AVOID_TIME_MIN = 8000;
    const int PEST01_BAND_DAMP = 3;
    const int PEST01_BAND_PULL = 20;
    const int PEST01_CATCH_DIST = 700;
    const int PEST01_CHASE_DIST = 1200;
    const int PEST01_CHASE_MIN_SPEED = 300;
    const int PEST01_DESCEND_SPEED = 250;
    const int PEST01_EVADE_TIME_MAX = 3000;
    const int PEST01_EVADE_TIME_MIN = 1500;
    const int PEST01_FAST_FLOCK_MAX_SPEED = 950;
    const int PEST01_FIRE_INTERVAL_MAX = 3000;
    const int PEST01_FIRE_INTERVAL_MIN = 1500;
    const int PEST01_FIRST_SHOT_MAX = 1200;
    const int PEST01_FIRST_SHOT_MIN = 300;
    const int PEST01_FLEE_SPEED = 800;
    const int PEST01_FLEE_TURN_RATE = 220;
    const int PEST01_FLOCK_ACCEL = 1800;
    const float PEST01_FLOCK_ALIGNMENT = 1.5;
    const int PEST01_FLOCK_COHESION = 2;
    const int PEST01_FLOCK_LEADER = 3;
    const float PEST01_FLOCK_LEADER_ALIGN = 2.5;
    const int PEST01_FLOCK_MAX_SPEED = 600;
    const int PEST01_FLOCK_MIN_SPEED = 250;
    const int PEST01_FLOCK_RADIUS = 90;
    const int PEST01_FLOCK_SEPARATION = 2500;
    const int PEST01_FLOCK_SEPARATION_DIST = 65;
    const int PEST01_FLOCK_SHIP_CLEAR = 2000;
    const int PEST01_FLOCK_SHIP_CLEAR_DIST = 200;
    const int PEST01_FLOCK_WIGGLE = 500;
    const int PEST01_FLOCK_WIGGLE_RATE_MAX = 300;
    const int PEST01_FLOCK_WIGGLE_RATE_MIN = 150;
    const float PEST01_HOVER_CHANCE = 0.5;
    const int PEST01_HOVER_TIME_MAX = 20000;
    const int PEST01_HOVER_TIME_MIN = 10000;
    const int PEST01_JINK_ANGLE_MAX = 50;
    const int PEST01_JINK_ANGLE_MIN = 25;
    const int PEST01_JINK_EDGE = 60;
    const float PEST01_JINK_FLIP_CHANCE = 0.7;
    const int PEST01_JINK_TIME_MAX = 1100;
    const int PEST01_JINK_TIME_MIN = 500;
    const int PEST01_MEMBERS = 6;
    const int PEST01_RAM_DAMAGE = 15;
    const int PEST01_REGROUP_ACCEL = 1500;
    const int PEST01_REGROUP_DIST_MAX = 2800;
    const int PEST01_REGROUP_DIST_MIN = 1800;
    const int PEST01_REGROUP_JOIN_DIST = 150;
    const int PEST01_REGROUP_MAX_TIME = 8000;
    const int PEST01_REGROUP_SPEED = 750;
    const int PEST01_ROAM_STEP_MAX = 3500;
    const int PEST01_ROAM_STEP_MIN = 1500;
    const int PEST01_ROAM_TIME_MAX = 25000;
    const int PEST01_ROAM_TIME_MIN = 10000;
    const int PEST01_RUN_MAX_TIME = 12000;
    const int PEST01_RUN_OFFSET_Y = 150;
    const int PEST01_RUN_PAST_DIST = 900;
    const int PEST01_RUN_SPEED = 700;
    const int PEST01_RUN_TURN_RATE = 180;
    const int PEST01_SCATTER_SPEED = 700;
    const int PEST01_SEPARATION_DIST = 90;
    const int PEST01_SEPARATION_SPEED = 400;
    const int PEST01_SHIP_CLEAR_DIST = 160;
    const int PEST01_SHIP_CLEAR_SPEED = 600;
    const int PEST01_SHIP_HIT_VALUE = 1;
    const int PEST01_SHIP_ID = -9;
    const int PEST01_SHOT_DAMAGE = 5;
    const int PEST01_SHOT_ID = -10;
    const int PEST01_SHOT_OFFSET = 19;
    const float PEST01_SHOT_SPEED = 0.55;
    const int PEST01_SPAWN_DIST_MAX = 3000;
    const int PEST01_SPAWN_DIST_MIN = 1500;
    const int PEST01_SWARM_BONUS = 3;
    const int PEST01_TURN_RATE = 540;
    const int PEST01_WANDER_RANGE = 1500;
    const int PEST01_WANDER_SPEED = 450;
    const int PEST01_WANDER_TURN_RATE = 100;
    const int PEST01_WAYPOINT_DIST = 100;
    const int PEST_BATTLE_SPAWN_RUN = 15;
    const int PEST_RUN_THRESHOLD = 2;
    const int PEST_SPAWN_TIME_MAX = 50000;
    const int PEST_SPAWN_TIME_MIN = 20000;


    // Boss00, from the JavaScript game
    const int BOSS00_BEAM_GROW_SEC = 1;
    const float BOSS00_BEAM_RETRACT_SEC = 0.4;
    const int BOSS00_BEAM_WIDTH = 33;
    const int BOSS00_BRAKE_START_DIST = 640;
    const float BOSS00_CAMERA_EASING_RAMP_SEC = 0.5;
    const int BOSS00_CAMERA_EASING_SPEED = 25;
    const float BOSS00_CHARGE_CHANCE = 0.5;
    const int BOSS00_DEATH_BURST_INTERVAL = 100;
    const int BOSS00_DEATH_BURSTS = 10;
    const int BOSS00_DEATH_BURST_SCALE_MAX = 4;
    const int BOSS00_DEATH_BURST_SCALE_MIN = 2;
    const int BOSS00_DEATH_BURST_SPREAD_X = 260;
    const int BOSS00_DEATH_BURST_SPREAD_Y = 150;
    const int BOSS00_DESCEND_PIXELS_PER_SEC = 300;
    const int BOSS00_DESTROY_TIME = 7000;
    const int BOSS00_FIRE_INTERVAL = 2000;
    const int BOSS00_FIRE_INTERVAL_STEP = 250;
    const int BOSS00_HEALTH_MAX = 5;
    const int BOSS00_HIT_BAR_MAX = 20;
    const float BOSS00_LOCK_BRAKE_SEC = 0.4;
    const int BOSS00_MIN_TARGET_DIST = 3000;
    const int BOSS00_MISSILE_ANIM_MS = 80;
    const int BOSS00_MISSILE_DAMAGE = 20;
    const int BOSS00_MISSILE_LAUNCH_TIME = 250;
    const int BOSS00_MISSILE_LIFETIME = 6000;
    const int BOSS00_MISSILE_LOCK_ALIGN = 10;
    const int BOSS00_MISSILE_LOCK_DIST = 200;
    const int BOSS00_MISSILE_LOOP_TURN_RATE = 120;
    const int BOSS00_MISSILE_SPAWN_OFFSET_X = 30;
    const float BOSS00_MISSILE_SPEED = 0.3;
    const int BOSS00_MISSILE_TURN_RATE = 180;
    const int BOSS00_MOVE_PIXELS_PER_SEC = 1300;
    const int BOSS00_RAM_DAMAGE = 15;
    const int BOSS00_RESTING_Y = 55;
    const int BOSS00_SCREEN_LOCK_EDGE = 60;
    const int BOSS00_SCREEN_LOCK_INSET = 260;
    const int BOSS00_SHAKE_AMP_END = 7;
    const int BOSS00_SHAKE_AMP_START = 2;
    const int BOSS00_SHAKE_DELAY = 1000;
    const int BOSS00_SHAKE_INTERVAL_END = 15;
    const int BOSS00_SHAKE_INTERVAL_START = 80;
    const int BOSS00_SHIP_HIT_VALUE = 10;
    const int BOSS00_SHIP_ID = -20;
    const int BOSS00_SHOT_ID = -21;
    const float BOSS00_SPOT_CHANCE = 0.5;
    const int BOSS00_SPOT_CLEAR_DIST = 150;
    const int BOSS00_SPOT_FEW_BUILDINGS = 4;
    const int BOSS00_SPOT_TRIES = 20;
    const int BOSS00_WRECK00_SPAWN_SLOWDOWN = 4;


    // Node user ids, from the strategies' <node id="">
    const int PLAYER_SHIP_ID = 0;
    const int PLAYER_SHOT_ID = 1;
    const int WRECK00_SHIP_ID = -3;
    const int WRECK00_SHOT_ID = -2;
    const int MINI_BOSS_00_SHIP_ID = -4;
    const int MINI_BOSS_01_SHIP_ID = -5;
    const int MINI_BOSS_00_MINE_ID = -8;
    const int HEALTH_CHARACTER = -50;
    const int HEALTH_HELP = -51;
}
