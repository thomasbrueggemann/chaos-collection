#pragma once
// All gameplay tuning constants live here.
namespace cc::tune {
constexpr float SIM_DT = 1.0f / 60.0f;

// Player
constexpr float WALK_SPEED = 5.2f;
constexpr float SPRINT_MULT = 1.55f;
constexpr float PLAYER_ACCEL = 38.f;
constexpr float PLAYER_RADIUS = 0.5f;
constexpr float DIVE_SPEED = 10.5f;
constexpr float DIVE_TIME = 0.42f;
constexpr float DIVE_COOLDOWN = 0.9f;
constexpr float GRAB_REACH = 2.1f;
constexpr float GRAB_REACH_KID = 3.2f;
constexpr float HEAVY_ALONE_SPEED = 0.28f;
constexpr float CARRY_SLOW = 0.86f;
constexpr float THROW_MIN = 6.f;
constexpr float THROW_MAX = 17.f;
constexpr float THROW_CHARGE_TIME = 0.9f;
constexpr float TUMBLE_TIME = 1.7f;
constexpr float TUMBLE_TIME_KID = 1.0f;
constexpr float STUCK_BIN_TIME = 2.4f;
constexpr float STUCK_BIN_TIME_KID = 1.6f;
constexpr float BURN_TIME = 2.8f;
constexpr float BURN_TIME_KID = 1.8f;
constexpr float BONK_RANGE = 1.9f;
constexpr float BONK_COOLDOWN = 0.7f;

// Truck
constexpr float TRUCK_LEN = 7.2f;
constexpr float TRUCK_WID = 2.7f;
constexpr float TRUCK_MAX_SPEED = 11.f;
constexpr float TRUCK_REVERSE_SPEED = 6.f;
constexpr float TRUCK_ACCEL = 8.5f;
constexpr float TRUCK_BRAKE = 16.f;
constexpr float TRUCK_TURN = 1.35f;       // rad/s at full lock
constexpr float AUTO_SPEED = 2.8f;       // about half walking speed, so the crew can work behind it
constexpr float AUTO_LOADING_SPEED = 1.2f; // crawl while someone on foot carries an item towards the truck
constexpr float AUTO_LOADING_DIST = 25.f;
constexpr float AUTO_FOLLOW_NEAR = 10.f; // full cruise when the crew is this close ...
constexpr float AUTO_FOLLOW_FAR = 25.f;  // ... easing down to AUTO_FOLLOW_MIN of it at this distance
constexpr float AUTO_FOLLOW_MIN = 0.45f;
constexpr float HOPPER_LOCAL_Z = -3.55f;
constexpr float HOPPER_LOCAL_Y = 1.5f;
constexpr float HOPPER_RADIUS = 1.9f;
constexpr float HOPPER_CAPACITY = 1.0f;
constexpr float HOPPER_DIGEST = 0.035f;

// Stability
constexpr float STAB_MAX = 100.f;
constexpr float STAB_PANIC_TIME = 5.0f;
constexpr float STAB_PANIC_RESET = 38.f;
constexpr float STAB_REGEN_EASY = 0.9f;    // per second when calm, by difficulty
constexpr float STAB_REGEN_NORMAL = 0.12f;
constexpr float STAB_REGEN_HARD = 0.04f;
constexpr float SHIFT_DAMAGE[3] = {1.8f, 3.2f, 4.2f};   // truck damage multiplier: first, middle and last shift (shiftK spreads it)
constexpr float HUNGER_GRACE = 28.f;       // seconds without feeding before the truck gets hangry
constexpr float HUNGER_DRAIN = 0.22f;      // stability per second once hangry (before multipliers)
constexpr float COLLISION_DAMAGE = 1.9f;   // per m/s of impact
constexpr float TRUCK_FIRE_DAMAGE = 2.6f;  // per second, scaled by fire level
constexpr float ENGINE_WHACK_HEAL = 4.5f;

// Autopilot
constexpr float LEASH_DIST = 44.f;
constexpr float CATCHUP_DIST = 47.f;   // just beyond LEASH_DIST so the truck can never wait forever
constexpr float STOP_LENGTH = 37.f;         // distance between stops
constexpr float ROAD_WIDTH = 9.0f;

// Director
constexpr float DIRECTOR_MIN_GAP = 9.f;
constexpr float COMEDY_MAX_QUIET = 8.5f;   // idle gag trigger
}  // namespace cc::tune
