// What the presence is made from: read on the game's tick, used on the Discord thread.
#pragma once

#include <cstdint>
#include <string>

namespace nrp {

// What sort of vehicle the player is in, from the game's own model checks (the vehicle type in the
// model's data: 0 car, 1 plane, 2 quad bike, 5 helicopter, 7 motorbike, 8 bicycle, 9-11 boats, 12-13 trains).
enum class VehicleKind : std::uint8_t { unknown, car, plane, helicopter, boat, motorbike, bicycle, quad_bike, train };

struct Snapshot {
    std::uint64_t taken = 0;    // GetTickCount64() when read; 0 = never
    bool player = false;        // there is a player ped
    std::uint32_t character = 0; // VI_GET_PLAYER_CHARACTER_HASH: joaat("player_jason"), ...
    int wanted = 0;
    int max_wanted = 0;
    bool dead = false;
    bool loading = false;       // a loading screen, or a character switch
    bool faded_out = false;
    bool in_vehicle = false;
    bool gaming = false;        // playing the console: a game in the game, its own character and world
    std::string console_game;   // the game picked in the console's menu, "DeZombifier"; empty if not seen
    std::uint64_t model = 0;    // the player ped's model (GET_ENTITY_MODEL), logged with debug = 1
    float fps = 0.0f;           // the game's frames per second (before frame generation), over the last seconds

    bool clock_read = false;    // the game's clock
    int hour = 0, minute = 0;
    bool clock_24h = false;     // the game's own setting for showing it

    bool weather_read = false;  // GET_CURR_WEATHER_STATE: blending from one weather type to another
    std::uint32_t weather_from = 0, weather_to = 0;
    float weather_blend = 0.0f; // 0 = all `from`, 1 = all `to`
    bool temperature_read = false; // _GET_WEATHER_TYPE_TEMPERATURE, for the weather and the time of day
    float temperature = 0.0f;      // °C
    bool metric_temperature = false; // the game shows °C

    bool vehicle_read = false;  // the vehicle the player is using
    std::uint64_t vehicle_model = 0; // GET_ENTITY_MODEL: 64 bits on VI
    VehicleKind vehicle_kind = VehicleKind::unknown;
    float speed = 0.0f;         // its speed, metres per second
    bool metric = false;        // the game's own units setting

    bool radio_read = false;    // GET_PLAYER_RADIO_STATION_INDEX answered
    std::uint32_t radio = 0;    // the station's name hash (joaat("RADIO_FLASH_FM")); 0 = radio off
    // (experimental) What the station plays, as the radio wheel shows it: empty for idents, DJs, adverts.
    bool song_read = false;
    std::string title;          // "Give Me All Your Luvin'", "Episode #402 - Family"
    std::string artist;         // "MADONNA FT. NICKI MINAJ & M.I.A.", "Drunk Kings" (a podcast's show)
    std::uint32_t labels[2] = {}; // their text labels' hashes: joaat("7031S"), joaat("7031A"); 0 for none

    bool position_read = false; // the player's position
    float x = 0.0f, y = 0.0f, z = 0.0f;

    // Engine reads (experimental, build 1.0.2.1).
    bool cash_read = false;
    std::int64_t cash[4] = {};  // engine_table::kCashSlots order: pocket, wallet, bank, safe
    bool progress_read = false;
    float progress = 0.0f;      // completion, percent: the "Total Progress Made" stat the game rounds for its menu
    float progress_base = 0.0f; // the same stat's base permutation (logged with debug = 1, to compare)
    bool mission_read = false;
    std::uint32_t mission = 0;

    // On foot (read with the natives named in game.cpp)
    bool foot_read = false;
    bool swimming = false;
    bool underwater = false;     // swimming under water: diving
    bool free_fall = false;      // skydiving, before the parachute opens
    int parachute = -1;          // GET_PED_PARACHUTE_STATE: -1 none, 0 worn, 1 opening, 2 gliding, 3 landing
    bool phone_camera = false;   // taking a photo with the phone
    bool on_phone = false;       // a phone call or the phone in hand
    bool aiming = false;
    bool climbing = false;       // a wall, a ladder, or vaulting
    bool running = false, sprinting = false;
    bool jumping = false;        // logged only: too short to show
    std::uint32_t weapon = 0;    // the weapon or item in hand: its hash; 0 for none
    std::uint32_t weapon_group = 0; // GET_WEAPONTYPE_GROUP: joaat("GROUP_PISTOL"), ...
    bool binoculars = false;     // the item in hand is binoculars
    bool fishing_rod = false;    // ... a fishing rod
    // Logged with debug = 1 only, to learn what exercise and other pastimes look like.
    std::uint32_t scenario = 0;  // TASK::_GET_SCENARIO_TYPE_OF_POINT_PED_IS_USING: a chair, a sofa
    bool in_scenario = false;    // PED::IS_PED_USING_ANY_SCENARIO, logged only for now
    bool lying = false;          // PED::_IS_PED_LYING_DOWN: going to sleep in bed, as the game showed it
    bool working_out = false;    // the workout task has run for 5 seconds: kettlebell, bench press, deadlifts
    std::uint64_t using_model = 0; // the model of what the player is using (_GET_PED_INTERACTION_ENTITY), logged only
    // Logged only (debug), to find what the game shows while working out:
    std::uint64_t right_hand = 0, left_hand = 0, attached_to = 0; // models of what is in each hand, and what the player is attached to
    std::int32_t item_state = 0;      // TASK::GET_ITEM_INTERACTION_STATE
    bool in_item_interaction = false; // ENTITY::_IS_ENTITY_IN_ITEM_INTERACTION
    bool carrying = false;            // PED::_GET_PED_HAS_ANY_CARRIED_ENTITY
    std::string tasks;                // the task types TASK::GET_IS_TASK_ACTIVE finds running, as "2 35 135"
    std::uint64_t standalone = 0;     // the model of PLAYER::_GET_STANDALONE_INTERACTION_ENTITY
    bool control = true;              // PLAYER::IS_PLAYER_CONTROL_ON
    std::string prompt;          // HUD::_UI_PROMPT_GET_ACTIVE_PROMPT_TEXT: "TV (Megamundo)" at a TV
    std::uint32_t schedule = 0;
    bool sports = false, item_use = false;
    float minigame = 0.0f;
};

} // namespace nrp
