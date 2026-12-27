#include "game.hpp"

#include <windows.h>

#include <cmath>
#include <cstdio>
#include <cstring>

#include "engine.hpp"
#include "held.hpp"
#include "log.hpp"
#include "natives.hpp"

namespace nrp::game {

namespace {

// Hashes from the GTA VI NativeDB (ScriptHook VI's, CC BY 4.0), each checked against the 1.0.2.1 exe.
constexpr std::uint64_t kGetPlayerIndex = 0x26A8372BB81C7A4F;        // PLAYER::GET_PLAYER_INDEX () -> int
constexpr std::uint64_t kPlayerPedId = 0x6471F11FF69D8A77;           // PLAYER::PLAYER_PED_ID () -> Ped
constexpr std::uint64_t kCharacterHash = 0x6BB683FC651CCE47;         // PLAYER::VI_GET_PLAYER_CHARACTER_HASH (int) -> int
constexpr std::uint64_t kWantedLevel = 0xF6740262543ACD06;           // PLAYER::GET_PLAYER_WANTED_LEVEL (Ped) -> int
constexpr std::uint64_t kMaxWantedLevel = 0x1D4867B52FB3052E;        // PLAYER::GET_MAX_WANTED_LEVEL () -> int
constexpr std::uint64_t kIsPlayerDead = 0x98670C68D163C034;          // PLAYER::IS_PLAYER_DEAD (int) -> BOOL
constexpr std::uint64_t kIsEntityDead = 0x18AFB44582A4E077;          // ENTITY::IS_ENTITY_DEAD (Entity) -> BOOL
constexpr std::uint64_t kLoadingScreen = 0x6F9A64F38E2B40A7;         // DLC::GET_IS_LOADING_SCREEN_ACTIVE () -> BOOL
constexpr std::uint64_t kSwitchInProgress = 0xAD6886E212DF34E0;      // STREAMING::IS_PLAYER_SWITCH_IN_PROGRESS () -> BOOL
constexpr std::uint64_t kScreenFadedOut = 0x20D007B80AB8D37F;        // CAM::IS_SCREEN_FADED_OUT () -> BOOL
constexpr std::uint64_t kInAnyVehicle = 0xE2DA35F466854298;          // PED::IS_PED_IN_ANY_VEHICLE (Ped, BOOL, BOOL, BOOL) -> BOOL
constexpr std::uint64_t kFrameCount = 0x030EFF3E882056A7;            // MISC::GET_FRAME_COUNT () -> int
constexpr std::uint64_t kClockHours = 0x3D4E6E6637D30DF7;            // CLOCK::GET_CLOCK_HOURS () -> int
constexpr std::uint64_t kClockMinutes = 0x47DC2440B1E9DDCE;          // CLOCK::GET_CLOCK_MINUTES () -> int
constexpr std::uint64_t kUse24HourClock = 0xCBA0BB22FE8830DF;        // MISC::_SHOULD_USE_24_HOUR_CLOCK () -> BOOL
constexpr std::uint64_t kCurrWeatherState = 0xCBD0EB0DF539864D;      // MISC::GET_CURR_WEATHER_STATE (Hash*, Hash*, float*)
// MISC::_GET_WEATHER_TYPE_TEMPERATURE (Hash, BOOL in the player's units) -> float: the time-cycle's
// temperature for that weather at the clock's time of day, in °C when the BOOL is false.
constexpr std::uint64_t kWeatherTemperature = 0x5071F60BB354A77E;
constexpr std::uint64_t kMetricTemperature = 0x8A4554B000B550CD;    // MISC::_SHOULD_USE_METRIC_TEMPERATURE () -> BOOL
constexpr std::uint64_t kEntityCoords = 0x6C660BB25792A0F9;          // ENTITY::GET_ENTITY_COORDS (Entity, BOOL) -> Vector3
constexpr std::uint64_t kVehiclePedIsUsing = 0xE5D157829F6B52FE;     // PED::GET_VEHICLE_PED_IS_USING (Ped, BOOL) -> Vehicle
constexpr std::uint64_t kEntityModel = 0x6DEF2C9A2589560C;           // ENTITY::GET_ENTITY_MODEL (Entity) -> 64-bit model hash on VI
constexpr std::uint64_t kEntitySpeed = 0x5ACC207E04945AEF;           // ENTITY::GET_ENTITY_SPEED (Entity) -> float, m/s
constexpr std::uint64_t kUseMetric = 0xFCB571B66B36854D;             // MISC::SHOULD_USE_METRIC_MEASUREMENTS () -> BOOL
// VEHICLE::IS_THIS_MODEL_A_... (64-bit model hash) -> BOOL. The NativeDB names only the boat and train
// ones; the others are named here by the vehicle type their engine function compares (model data +0x1DC).
constexpr std::uint64_t kModelIsHelicopter = 0x6241EB3F464A92E9;     // type 5
constexpr std::uint64_t kModelIsPlane = 0x535078529427C5E3;          // type 1
constexpr std::uint64_t kModelIsBoat = 0xA48BC4EA86630383;           // VEHICLE::IS_THIS_MODEL_A_BOAT: types 9-11 (boats, kayaks, jet skis)
constexpr std::uint64_t kModelIsBicycle = 0xD7CA5AE9D45F5198;        // type 8
constexpr std::uint64_t kModelIsBike = 0xDEDA33888CCE42E0;           // types 7-8 (motorbikes and bicycles)
constexpr std::uint64_t kModelIsQuadBike = 0xEAFCEB0E8164EABF;       // type 2
constexpr std::uint64_t kModelIsTrain = 0x3E120E8B03F73707;          // VEHICLE::IS_THIS_MODEL_A_TRAIN: types 12-13
constexpr std::uint64_t kRadioStationIndex = 0x3F95236C1750883B;     // AUDIO::GET_PLAYER_RADIO_STATION_INDEX () -> int, 255 = off
constexpr std::uint64_t kRadioStationName = 0xFB9357464D7135EA;      // AUDIO::GET_RADIO_STATION_NAME (int) -> Hash on VI
// GET_PLAYER_RADIO_STATION_INDEX gives the headphones' station when they are on, else the vehicle's,
// even with the vehicle's radio switched off: these tell whether each is on.
constexpr std::uint64_t kHeadphonesOn = 0x5B3F2FC4B516FABC;          // AUDIO::_GET_LOCAL_PLAYER_RADIO_IS_ON () -> BOOL
constexpr std::uint64_t kEntityRadioOn = 0x2D6C7D8A73506B74;         // AUDIO::_GET_ENTITY_RADIO_IS_ON (Entity, BOOL) -> BOOL
// On foot. Each argument layout is read from the native's handler on 1.0.2.1 (a Ped takes two cells).
// PED::IS_PED_DUCKING is not used: on 1.0.2.1 it always answers false.
constexpr std::uint64_t kCurrentPedWeapon = 0x465FE2ABC5781BB4;      // WEAPON::GET_CURRENT_PED_WEAPON (Ped, Hash*, int hand, BOOL) -> BOOL
constexpr std::uint64_t kSelectedPedWeapon = 0xA8FED2547BDA3A0F;     // WEAPON::GET_SELECTED_PED_WEAPON (Ped) -> Hash
constexpr std::uint64_t kUnarmedWeapon = 0x12D191DEF700EF66;         // WEAPON::_GET_DEFAULT_UNARMED_WEAPON_HASH (Ped) -> Hash
constexpr std::uint64_t kWeaponGroup = 0xAE6600DA1235EB35;           // WEAPON::GET_WEAPONTYPE_GROUP (Hash) -> Hash
constexpr std::uint64_t kIsBinoculars = 0x895EAD2037ACDCF1;          // WEAPON::_IS_WEAPON_BINOCULARS (Hash) -> BOOL
constexpr std::uint64_t kIsFishingRod = 0x1BBEF7CF5A536B85;          // WEAPON::_IS_WEAPON_A_FISHING_ROD (Hash) -> BOOL
constexpr std::uint64_t kSwimming = 0xED6A4B3D621CD89C;              // PED::IS_PED_SWIMMING (Ped) -> BOOL
constexpr std::uint64_t kUnderwater = 0xAC66D0CB3FDB7965;            // PED::IS_PED_SWIMMING_UNDER_WATER (Ped) -> BOOL
constexpr std::uint64_t kFreeFall = 0xF0E3EDFF82317425;              // PED::IS_PED_IN_PARACHUTE_FREE_FALL (Ped) -> BOOL
constexpr std::uint64_t kParachuteState = 0x833686498630267D;        // PED::GET_PED_PARACHUTE_STATE (Ped) -> int
constexpr std::uint64_t kPhoneCamera = 0xE2EB7E2EB1B8BA6C;           // MOBILE::_IS_CELL_CAM_ACTIVE_FOR_PED (Ped) -> BOOL
constexpr std::uint64_t kPhoneTask = 0x7D0DA88AD501AD08;             // PED::IS_PED_RUNNING_MOBILE_PHONE_TASK (Ped, int) -> BOOL
constexpr std::uint64_t kPlayerFreeAiming = 0xB41E31626C906982;      // PLAYER::IS_PLAYER_FREE_AIMING (Player) -> BOOL
constexpr std::uint64_t kPedAiming = 0x4A3021953243129D;             // PED::_IS_PED_AIMING (Ped) -> BOOL
constexpr std::uint64_t kClimbing = 0xB74019DCAC1734B0;              // PED::IS_PED_CLIMBING (Ped) -> BOOL
constexpr std::uint64_t kClimbingLadder = 0x4972AD4AA69BCBDB;        // PED::_IS_PED_CLIMBING_LADDER (Ped) -> BOOL
constexpr std::uint64_t kVaulting = 0x0A8CF4A1EE838F2E;              // PED::IS_PED_VAULTING (Ped) -> BOOL
constexpr std::uint64_t kJumping = 0xFF5F4068312543A6;               // PED::IS_PED_JUMPING (Ped) -> BOOL
constexpr std::uint64_t kRunning = 0xE890D75D3AD79003;               // TASK::IS_PED_RUNNING (Ped) -> BOOL
constexpr std::uint64_t kSprinting = 0xD3F03E97A81BA832;             // TASK::IS_PED_SPRINTING (Ped) -> BOOL
// Read for the log (debug = 1) only, to learn what exercise and other pastimes look like:
constexpr std::uint64_t kScenarioType = 0xAA78625DD2FA8E44;          // TASK::_GET_SCENARIO_TYPE_OF_POINT_PED_IS_USING (Ped) -> Hash
constexpr std::uint64_t kUsingAnyScenario = 0x7F07AEBCA854B5CF;      // PED::IS_PED_USING_ANY_SCENARIO (Ped, BOOL) -> BOOL
constexpr std::uint64_t kLyingDown = 0xDD4463DDB0170BA1;             // PED::_IS_PED_LYING_DOWN (Ped) -> BOOL
constexpr std::uint64_t kInteractionEntity = 0x277BE279758C4C86;     // PED::_GET_PED_INTERACTION_ENTITY (Ped) -> Entity
constexpr std::uint64_t kRightHand = 0x562E4C2A72A20A2F;             // ENTITY::_GET_ENTITY_ATTACHED_TO_PED_RIGHT_HAND (Ped) -> Entity
constexpr std::uint64_t kLeftHand = 0xECDA45FE2912BC38;              // ENTITY::_GET_ENTITY_ATTACHED_TO_PED_LEFT_HAND (Ped) -> Entity
constexpr std::uint64_t kAttachedTo = 0x75A99B7EA928EC77;            // ENTITY::GET_ENTITY_ATTACHED_TO (Entity) -> Entity
constexpr std::uint64_t kItemInteractionState = 0x390A1492955C235D;  // TASK::GET_ITEM_INTERACTION_STATE (Ped) -> int
constexpr std::uint64_t kInItemInteraction = 0xDEE7A3A2EA5A5AD9;     // ENTITY::_IS_ENTITY_IN_ITEM_INTERACTION (Entity) -> BOOL
constexpr std::uint64_t kHasCarriedEntity = 0x80307B0A1C8EFD21;      // PED::_GET_PED_HAS_ANY_CARRIED_ENTITY (Ped, BOOL) -> BOOL
constexpr std::uint64_t kIsTaskActive = 0x3855BEAA4F89FCCE;          // TASK::GET_IS_TASK_ACTIVE (Ped, int) -> BOOL; any int is safe
// The task type running all through the kettlebell, the bench press and deadlifts ("46 141 163 267",
// half a minute and more without a break). It also runs for a second or two in other animations
// (out and about, as when picking something up), so only a run of 5 seconds counts as working out.
constexpr int kWorkoutTask = 141;
constexpr std::uint64_t kWorkoutHeldMs = 5000;
constexpr std::uint64_t kStandaloneInteraction = 0x5C2CB31B3FF34ADB; // PLAYER::_GET_STANDALONE_INTERACTION_ENTITY () -> Entity
constexpr std::uint64_t kPlayerControlOn = 0xBF3072E0CFFAE89E;       // PLAYER::IS_PLAYER_CONTROL_ON (Player) -> BOOL
constexpr std::uint64_t kActivePromptText = 0x3F87DCBC45A6BB22;      // HUD::_UI_PROMPT_GET_ACTIVE_PROMPT_TEXT () -> const char*
constexpr std::uint64_t kScheduleActivity = 0xCBF4A825090C5505;      // PED::_GET_SCHEDULE_ACTIVITY_OF_PED (Ped) -> Hash
constexpr std::uint64_t kSportsPed = 0x9F0E5AAAC37EC2B4;             // PED::_IS_SPORTS_PED_ACTIVE (Ped, BOOL, BOOL) -> BOOL
constexpr std::uint64_t kMinigameProgress = 0x1B7E4CAC5E23FB0F;      // PLAYER::_GET_MINIGAME_INTERACTION_PROGRESS (Player) -> float
constexpr std::uint64_t kItemUseTask = 0xB5664A396CABC709;           // TASK::_IS_PED_RUNNING_ITEM_USE_TASK (Ped, BOOL) -> BOOL

Options g_options;      // the tick's own copy, taken at the start of each sample
Options g_options_next; // what configure() last set, from any thread
SRWLOCK g_options_lock = SRWLOCK_INIT;
SRWLOCK g_lock = SRWLOCK_INIT;
Snapshot g_latest;
Snapshot g_logged; // what debug logging last wrote

// Frames counted over at least a second.
std::uint32_t g_fps_frames = 0;
std::uint64_t g_fps_since = 0;
std::uint64_t g_fps_sampled = 0; // the last tick that counted
float g_fps = 0.0f;

// The sort of vehicle a model is. Asked once per model: the answer is kept until the model changes.
VehicleKind kind_of(std::uint64_t model)
{
    static std::uint64_t known_model = 0;
    static VehicleKind known = VehicleKind::unknown;
    if (model == known_model)
        return known;
    bool answered = true;
    auto is = [&](std::uint64_t native) {
        natives::Call c;
        if (!c.u64(model).run(native)) {
            answered = false;
            return false;
        }
        return c.b();
    };
    VehicleKind kind = VehicleKind::car;
    if (is(kModelIsHelicopter))
        kind = VehicleKind::helicopter;
    else if (is(kModelIsPlane))
        kind = VehicleKind::plane;
    else if (is(kModelIsBoat))
        kind = VehicleKind::boat;
    else if (is(kModelIsBicycle))
        kind = VehicleKind::bicycle;
    else if (is(kModelIsBike))
        kind = VehicleKind::motorbike;
    else if (is(kModelIsQuadBike))
        kind = VehicleKind::quad_bike;
    else if (is(kModelIsTrain))
        kind = VehicleKind::train;
    if (!answered)
        return VehicleKind::unknown; // ask again next time
    known_model = model;
    known = kind;
    return kind;
}

void count_frames(std::uint64_t now)
{
    natives::Call c;
    if (!c.run(kFrameCount))
        return;
    const std::uint32_t frames = c.u();
    // Ticks come four times a second while the scripts run: a longer gap is a pause or a load, whose
    // few frames must not count (they showed as "4 fps" just after a pause).
    const bool gap = now - g_fps_sampled > 1000;
    g_fps_sampled = now;
    if (!g_fps_since || frames < g_fps_frames || gap) { // first, wrapped, or after a pause
        g_fps_frames = frames;
        g_fps_since = now;
        return;
    }
    if (now - g_fps_since >= 1000) {
        g_fps = static_cast<float>(frames - g_fps_frames) * 1000.0f / static_cast<float>(now - g_fps_since);
        g_fps_frames = frames;
        g_fps_since = now;
    }
}

// Copies text the game handed back, guarded: an empty string if reading it faulted.
void copy_guarded(const char* from, char* to, std::size_t size)
{
    __try {
        std::size_t n = 0;
        while (n + 1 < size && from[n])
            ++n;
        std::memcpy(to, from, n);
        to[n] = 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        to[0] = 0;
    }
}

bool read_guarded(std::uint64_t at, void* to, std::size_t size)
{
    __try {
        std::memcpy(to, reinterpret_cast<const void*>(at), size);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

bool user_address(std::uint64_t a) { return a > 0x10000 && a < 0x7FFFFFFF0000; }

// Text a person would read: two or more characters, none of them control characters.
bool readable(const char* t)
{
    std::size_t n = 0;
    for (; t[n]; ++n)
        if (static_cast<unsigned char>(t[n]) < 0x20 || t[n] == 0x7F)
            return false;
    return n >= 2;
}

// _UI_PROMPT_GET_ACTIVE_PROMPT_TEXT hands back a handle, not the characters: on 1.0.2.1 its fourth field
// points at the prompt's record, which holds the text's address at +0x10 ("TV (Megamundo)", "Console
// (DeZombifier)"). Failing that, the first other likely place that holds readable text wins; with
// debug = 1 the log shows the handle's fields and which place it was.
std::string prompt_text(std::uint64_t handle)
{
    std::uint64_t head[4] = {};
    if (!read_guarded(handle, head, sizeof head))
        return {};
    std::uint64_t record_text = 0;
    if (user_address(head[3]))
        read_guarded(head[3] + 0x10, &record_text, sizeof record_text);
    const std::uint64_t places[] = {record_text, handle, head[0], head[1], head[2], handle + 8, handle + 16};
    char text[128];
    int found = -1;
    for (int i = 0; i < 7 && found < 0; ++i) {
        if (!user_address(places[i]))
            continue;
        copy_guarded(reinterpret_cast<const char*>(places[i]), text, sizeof text);
        if (readable(text))
            found = i;
    }
    if (g_options.debug) {
        static std::uint64_t logged[4] = {};
        if (std::memcmp(logged, head, sizeof head) != 0) {
            std::memcpy(logged, head, sizeof head);
            NRP_LOG("debug: prompt handle %016llX %016llX %016llX %016llX, text at place %d", static_cast<unsigned long long>(head[0]),
                static_cast<unsigned long long>(head[1]), static_cast<unsigned long long>(head[2]), static_cast<unsigned long long>(head[3]), found);
        }
    }
    return found < 0 ? std::string() : std::string(text);
}

// What the player is doing on foot: the weapon or item in hand, swimming, the parachute, the phone.
void read_on_foot(Snapshot& s, const std::uint64_t me[2], int player)
{
    s.foot_read = true;
    alignas(16) std::uint64_t held[4] = {}; // the hash is written to the first cell
    natives::Call current, selected, unarmed;
    std::uint32_t weapon = 0;
    if (current.handle(me).u64(reinterpret_cast<std::uintptr_t>(held)).i32(0).u64(0).run(kCurrentPedWeapon) && current.b())
        weapon = static_cast<std::uint32_t>(held[0]);
    if (!weapon && selected.handle(me).run(kSelectedPedWeapon))
        weapon = selected.u();
    if (weapon && unarmed.handle(me).run(kUnarmedWeapon) && unarmed.u() == weapon)
        weapon = 0;
    s.weapon = weapon;
    if (weapon) {
        natives::Call group, binoculars, rod;
        if (group.u64(weapon).run(kWeaponGroup))
            s.weapon_group = group.u();
        s.binoculars = binoculars.u64(weapon).run(kIsBinoculars) && binoculars.b();
        s.fishing_rod = rod.u64(weapon).run(kIsFishingRod) && rod.b();
    }
    natives::Call swimming, underwater, free_fall, parachute, camera, phone, free_aim, aim;
    s.swimming = swimming.handle(me).run(kSwimming) && swimming.b();
    s.underwater = underwater.handle(me).run(kUnderwater) && underwater.b();
    s.free_fall = free_fall.handle(me).run(kFreeFall) && free_fall.b();
    if (parachute.handle(me).run(kParachuteState))
        s.parachute = parachute.i();
    s.phone_camera = camera.handle(me).run(kPhoneCamera) && camera.b();
    s.on_phone = phone.handle(me).i32(0).run(kPhoneTask) && phone.b();
    s.aiming = (free_aim.i32(player).run(kPlayerFreeAiming) && free_aim.b()) || (aim.handle(me).run(kPedAiming) && aim.b());
    natives::Call climbing, ladder, vaulting, jumping, running, sprinting;
    s.climbing = (climbing.handle(me).run(kClimbing) && climbing.b()) || (ladder.handle(me).run(kClimbingLadder) && ladder.b()) ||
                 (vaulting.handle(me).run(kVaulting) && vaulting.b());
    s.jumping = jumping.handle(me).run(kJumping) && jumping.b();
    s.running = running.handle(me).run(kRunning) && running.b();
    s.sprinting = sprinting.handle(me).run(kSprinting) && sprinting.b();
    natives::Call scenario, any_scenario;
    if (scenario.handle(me).run(kScenarioType))
        s.scenario = scenario.u();
    s.in_scenario = any_scenario.handle(me).i32(0).run(kUsingAnyScenario) && any_scenario.b();
    natives::Call lying, workout;
    s.lying = lying.handle(me).run(kLyingDown) && lying.b();
    static HeldFor workout_held{kWorkoutHeldMs};
    s.working_out = workout_held.update(workout.handle(me).i32(kWorkoutTask).run(kIsTaskActive) && workout.b(), GetTickCount64());
    if (g_options.debug) {
        // The model of the entity a native returns for the player, or 0 for none.
        const auto model_of = [&](std::uint64_t native) -> std::uint64_t {
            natives::Call thing, model;
            if (!thing.handle(me).run(native) || !(thing.ret[0] | thing.ret[1]))
                return 0;
            const std::uint64_t entity[2] = {thing.ret[0], thing.ret[1]};
            return model.handle(entity).run(kEntityModel) ? model.ret[0] : 0;
        };
        s.using_model = model_of(kInteractionEntity);
        s.right_hand = model_of(kRightHand);
        s.left_hand = model_of(kLeftHand);
        s.attached_to = model_of(kAttachedTo);
        natives::Call state, in_item, carrying;
        if (state.handle(me).run(kItemInteractionState))
            s.item_state = state.i();
        s.in_item_interaction = in_item.handle(me).run(kInItemInteraction) && in_item.b();
        s.carrying = carrying.handle(me).i32(0).run(kHasCarriedEntity) && carrying.b();
        natives::Call standalone, standalone_model, control;
        if (standalone.run(kStandaloneInteraction) && (standalone.ret[0] | standalone.ret[1])) {
            const std::uint64_t entity[2] = {standalone.ret[0], standalone.ret[1]};
            if (standalone_model.handle(entity).run(kEntityModel))
                s.standalone = standalone_model.ret[0];
        }
        s.control = !control.i32(player).run(kPlayerControlOn) || control.b();
        // Every task type the player is running, once a second: 1024 cheap calls.
        static std::uint64_t tasks_read = 0;
        static std::string tasks;
        const std::uint64_t now = GetTickCount64();
        if (now - tasks_read >= 1000) {
            tasks_read = now;
            tasks.clear();
            for (int type = 0; type < 1024; ++type) {
                natives::Call active;
                if (active.handle(me).i32(type).run(kIsTaskActive) && active.b())
                    tasks += (tasks.empty() ? "" : " ") + std::to_string(type);
            }
        }
        s.tasks = tasks;
    }
    natives::Call prompt;
    if (prompt.run(kActivePromptText) && user_address(prompt.ret[0]))
        s.prompt = prompt_text(prompt.ret[0]);
    if (g_options.debug) {
        natives::Call schedule, sports, minigame, item_use;
        if (schedule.handle(me).run(kScheduleActivity))
            s.schedule = schedule.u();
        s.sports = sports.handle(me).u64(0).u64(0).run(kSportsPed) && sports.b();
        if (minigame.i32(player).run(kMinigameProgress))
            s.minigame = minigame.f();
        s.item_use = item_use.handle(me).u64(0).run(kItemUseTask) && item_use.b();
    }
}

void log_changes(const Snapshot& s)
{
    Snapshot& was = g_logged;
    if (s.player != was.player || s.character != was.character)
        NRP_LOG("debug: player %s, character hash 0x%08X", s.player ? "present" : "absent", s.character);
    if (s.wanted != was.wanted || s.max_wanted != was.max_wanted)
        NRP_LOG("debug: wanted %d of %d", s.wanted, s.max_wanted);
    if (s.dead != was.dead || s.loading != was.loading || s.faded_out != was.faded_out || s.in_vehicle != was.in_vehicle)
        NRP_LOG("debug: dead %d, loading %d, faded out %d, in a vehicle %d", s.dead, s.loading, s.faded_out, s.in_vehicle);
    if (s.cash_read && (!was.cash_read || std::memcmp(s.cash, was.cash, sizeof s.cash) != 0))
        NRP_LOG("debug: cash slots pocket %lld, wallet %lld, bank %lld, safe %lld", static_cast<long long>(s.cash[0]),
            static_cast<long long>(s.cash[1]), static_cast<long long>(s.cash[2]), static_cast<long long>(s.cash[3]));
    if (s.mission_read && (!was.mission_read || s.mission != was.mission))
        NRP_LOG("debug: active mission hash 0x%08X", s.mission);
    if (s.clock_read && (!was.clock_read || s.hour != was.hour || s.clock_24h != was.clock_24h))
        NRP_LOG("debug: clock %02d:%02d (%s)", s.hour, s.minute, s.clock_24h ? "24-hour" : "12-hour");
    if (s.vehicle_read != was.vehicle_read || s.vehicle_model != was.vehicle_model || s.vehicle_kind != was.vehicle_kind)
        NRP_LOG("debug: vehicle model 0x%016llX%s, kind %d (1 car, 2 plane, 3 helicopter, 4 boat, 5 motorbike, 6 bicycle, 7 quad bike, 8 train)",
            static_cast<unsigned long long>(s.vehicle_model), s.vehicle_read ? "" : " (none)", static_cast<int>(s.vehicle_kind));
    if (s.progress_read && (!was.progress_read || s.progress != was.progress))
        NRP_LOG("debug: total progress %.2f%% (base %.2f)", s.progress, s.progress_base);
    if (s.radio_read && (!was.radio_read || s.radio != was.radio))
        NRP_LOG("debug: radio station hash 0x%08X", s.radio);
    if (s.song_read && (!was.song_read || s.title != was.title || s.artist != was.artist))
        NRP_LOG("debug: radio song \"%s\" by \"%s\"", s.title.c_str(), s.artist.c_str());
    if (s.weather_read && (!was.weather_read || s.weather_from != was.weather_from || s.weather_to != was.weather_to))
        NRP_LOG("debug: weather 0x%08X -> 0x%08X, %.2f of the way", s.weather_from, s.weather_to, s.weather_blend);
    if (s.weapon != was.weapon || s.weapon_group != was.weapon_group || s.binoculars != was.binoculars || s.fishing_rod != was.fishing_rod)
        NRP_LOG("debug: in hand 0x%08X, group 0x%08X, binoculars %d, fishing rod %d", s.weapon, s.weapon_group, s.binoculars, s.fishing_rod);
    if (s.swimming != was.swimming || s.underwater != was.underwater || s.free_fall != was.free_fall ||
        s.parachute != was.parachute || s.phone_camera != was.phone_camera || s.on_phone != was.on_phone || s.aiming != was.aiming)
        NRP_LOG("debug: on foot: swimming %d, under water %d, free fall %d, parachute %d, phone camera %d, phone %d, aiming %d",
            s.swimming, s.underwater, s.free_fall, s.parachute, s.phone_camera, s.on_phone, s.aiming);
    if (s.climbing != was.climbing || s.jumping != was.jumping || s.running != was.running || s.sprinting != was.sprinting)
        NRP_LOG("debug: moving: climbing %d, jumping %d, running %d, sprinting %d", s.climbing, s.jumping, s.running, s.sprinting);
    if (s.model != was.model)
        NRP_LOG("debug: player model 0x%016llX", static_cast<unsigned long long>(s.model));
    if (s.gaming != was.gaming)
        NRP_LOG("debug: %s the console%s%s", s.gaming ? "playing" : "done playing", s.console_game.empty() ? "" : ": ",
            s.console_game.c_str());
    if (s.lying != was.lying || s.using_model != was.using_model)
        NRP_LOG("debug: lying down %d, using a model 0x%016llX", s.lying, static_cast<unsigned long long>(s.using_model));
    if (s.right_hand != was.right_hand || s.left_hand != was.left_hand || s.attached_to != was.attached_to ||
        s.item_state != was.item_state || s.in_item_interaction != was.in_item_interaction || s.carrying != was.carrying)
        NRP_LOG("debug: holding: right hand 0x%016llX, left hand 0x%016llX, attached to 0x%016llX, item state %d, in an item interaction %d, carrying %d",
                static_cast<unsigned long long>(s.right_hand), static_cast<unsigned long long>(s.left_hand),
                static_cast<unsigned long long>(s.attached_to), s.item_state, s.in_item_interaction, s.carrying);
    if (s.standalone != was.standalone || s.control != was.control)
        NRP_LOG("debug: standalone interaction with a model 0x%016llX, player control %d", static_cast<unsigned long long>(s.standalone), s.control);
    if (s.tasks != was.tasks)
        NRP_LOG("debug: tasks: %s", s.tasks.c_str());
    if (s.prompt != was.prompt)
        NRP_LOG("debug: prompt \"%s\"", s.prompt.c_str());
    if (s.scenario != was.scenario || s.in_scenario != was.in_scenario || s.schedule != was.schedule || s.sports != was.sports || s.item_use != was.item_use ||
        (s.minigame > 0.0f) != (was.minigame > 0.0f))
        NRP_LOG("debug: pastime: scenario 0x%08X (in one %d), schedule activity 0x%08X, sports %d, item use %d, minigame %.2f",
            s.scenario, s.in_scenario, s.schedule, s.sports, s.item_use, s.minigame);
    if (s.temperature_read && (!was.temperature_read || std::lround(s.temperature * 10.0f) != std::lround(was.temperature * 10.0f)))
        NRP_LOG("debug: temperature %.1f C (%.1f F), the game shows %s", s.temperature, s.temperature * 1.8f + 32.0f,
            s.metric_temperature ? "C" : "F");
    was = s;
}

} // namespace

void configure(const Options& options)
{
    AcquireSRWLockExclusive(&g_options_lock);
    g_options_next = options;
    ReleaseSRWLockExclusive(&g_options_lock);
}

// The console at home starts a game inside the game: the player becomes its own nameless character
// (character hash 0) in a world with its own clock, weather and money. While it runs, the presence keeps
// the story character and how their world was, and says they are playing.
void hold_story_world(Snapshot& s)
{
    static Snapshot story;
    static bool have = false;
    static std::string console_game; // the last game picked in the console's menu: "Console (DeZombifier)"
    if (!s.player || s.loading)
        return;
    if (s.prompt.rfind("Console (", 0) == 0 && s.prompt.size() > 10 && s.prompt.back() == ')')
        console_game = s.prompt.substr(9, s.prompt.size() - 10);
    if (s.character != 0) {
        story = s;
        have = true;
        return;
    }
    if (!have || s.dead)
        return;
    s.gaming = true;
    s.console_game = console_game;
    s.character = story.character;
    s.wanted = story.wanted, s.max_wanted = story.max_wanted;
    s.clock_read = story.clock_read, s.hour = story.hour, s.minute = story.minute;
    s.weather_read = story.weather_read, s.weather_from = story.weather_from, s.weather_to = story.weather_to;
    s.weather_blend = story.weather_blend;
    s.temperature_read = story.temperature_read, s.temperature = story.temperature;
    s.position_read = story.position_read, s.x = story.x, s.y = story.y, s.z = story.z;
    s.cash_read = story.cash_read;
    std::memcpy(s.cash, story.cash, sizeof s.cash);
}

void sample()
{
    AcquireSRWLockShared(&g_options_lock);
    g_options = g_options_next; // the settings may have changed in the menu
    ReleaseSRWLockShared(&g_options_lock);
    Snapshot s;
    s.taken = GetTickCount64();
    count_frames(s.taken);
    s.fps = g_fps;

    bool car_radio_off = false; // in a vehicle whose radio is switched off
    natives::Call index, ped;
    if (index.run(kGetPlayerIndex) && ped.run(kPlayerPedId) && (ped.ret[0] | ped.ret[1])) {
        s.player = true;
        const std::uint64_t me[2] = {ped.ret[0], ped.ret[1]};
        natives::Call my_model;
        if (my_model.handle(me).run(kEntityModel))
            s.model = my_model.ret[0];
        natives::Call character, wanted, max_wanted, player_dead, ped_dead, vehicle;
        if (character.i32(index.i()).run(kCharacterHash))
            s.character = character.u();
        if (wanted.handle(me).run(kWantedLevel))
            s.wanted = wanted.i();
        if (max_wanted.run(kMaxWantedLevel))
            s.max_wanted = max_wanted.i();
        s.dead = (player_dead.i32(index.i()).run(kIsPlayerDead) && player_dead.b()) || (ped_dead.handle(me).run(kIsEntityDead) && ped_dead.b());
        s.in_vehicle = vehicle.handle(me).u64(0).u64(0).u64(0).run(kInAnyVehicle) && vehicle.b();
        natives::Call using_vehicle;
        if (s.in_vehicle && using_vehicle.handle(me).u64(0).run(kVehiclePedIsUsing) && (using_vehicle.ret[0] | using_vehicle.ret[1])) {
            const std::uint64_t car[2] = {using_vehicle.ret[0], using_vehicle.ret[1]};
            natives::Call model, speed, units;
            if (model.handle(car).run(kEntityModel) && model.ret[0]) {
                s.vehicle_read = true;
                s.vehicle_model = model.ret[0];
                s.vehicle_kind = kind_of(s.vehicle_model);
            }
            if (speed.handle(car).run(kEntitySpeed)) {
                const float v = speed.f();
                s.speed = v >= 0.0f && v < 1000.0f ? v : 0.0f; // also leaves out NaN
            }
            s.metric = units.run(kUseMetric) && units.b();
            // TRUE: the radio's own on/off switch, whether or not it can be heard yet.
            natives::Call radio_on, headphones;
            if (radio_on.handle(car).u64(1).run(kEntityRadioOn) && !radio_on.b())
                car_radio_off = !(headphones.run(kHeadphonesOn) && headphones.b());
        }
        if (!s.in_vehicle)
            read_on_foot(s, me, index.i());
        natives::Call at; // three floats packed into the first two result cells
        if (at.handle(me).u64(1).u64(0).run(kEntityCoords)) {
            float v[3];
            std::memcpy(&v[0], &at.ret[0], 4);
            std::memcpy(&v[1], reinterpret_cast<const char*>(&at.ret[0]) + 4, 4);
            std::memcpy(&v[2], &at.ret[1], 4);
            s.position_read = v[0] == v[0] && v[1] == v[1] && (v[0] != 0.0f || v[1] != 0.0f); // not NaN, not the origin
            s.x = v[0], s.y = v[1], s.z = v[2];
        }
    }
    natives::Call station;
    if (station.run(kRadioStationIndex)) {
        // On VI the name native gives the station's name hash, not text (it writes 32 bits).
        s.radio_read = true;
        const int slot = station.i();
        natives::Call name;
        if (slot >= 0 && slot < 255 && !car_radio_off && name.i32(slot).run(kRadioStationName))
            s.radio = name.u();
        if (s.radio && (g_options.song || g_options.debug))
            s.song_read = engine::song(slot, s.radio, s.title, s.artist, s.labels);
    }
    natives::Call hours, minutes, clock_24h;
    if (hours.run(kClockHours) && minutes.run(kClockMinutes)) {
        s.clock_read = hours.i() >= 0 && hours.i() < 24 && minutes.i() >= 0 && minutes.i() < 60;
        s.hour = hours.i(), s.minute = minutes.i();
        s.clock_24h = clock_24h.run(kUse24HourClock) && clock_24h.b();
    }
    {
        // The native writes a hash to each of the first two and a float to the third.
        alignas(16) std::uint32_t from[4] = {}, to[4] = {};
        alignas(16) float blend[4] = {};
        natives::Call state;
        state.u64(reinterpret_cast<std::uintptr_t>(from)).u64(reinterpret_cast<std::uintptr_t>(to)).u64(reinterpret_cast<std::uintptr_t>(blend));
        if (state.run(kCurrWeatherState) && (from[0] || to[0])) {
            s.weather_read = true;
            s.weather_from = from[0], s.weather_to = to[0];
            s.weather_blend = blend[0] >= 0.0f && blend[0] <= 1.0f ? blend[0] : 0.0f;
        }
    }
    if (s.weather_read) {
        // Blended as the weather is: from one type's temperature to the next one's.
        auto celsius = [](std::uint32_t weather, float* out) {
            natives::Call t;
            if (!weather || !t.u64(weather).i32(0).run(kWeatherTemperature))
                return false;
            const float v = t.f();
            *out = v;
            return v > -80.0f && v < 80.0f; // also leaves out NaN
        };
        float from = 0.0f, to = 0.0f;
        const bool from_ok = celsius(s.weather_from, &from);
        const bool to_ok = s.weather_to == s.weather_from ? (to = from, from_ok) : celsius(s.weather_to, &to);
        if (from_ok || to_ok) {
            s.temperature_read = true;
            s.temperature = !to_ok ? from : !from_ok ? to : from + (to - from) * s.weather_blend;
            natives::Call metric;
            s.metric_temperature = metric.run(kMetricTemperature) && metric.b();
        }
    }
    natives::Call loading, switching, faded;
    s.loading = (loading.run(kLoadingScreen) && loading.b()) || (switching.run(kSwitchInProgress) && switching.b());
    s.faded_out = faded.run(kScreenFadedOut) && faded.b();

    if ((g_options.cash || g_options.debug) && s.player)
        s.cash_read = engine::cash(s.cash);
    if (g_options.mission || g_options.debug)
        s.mission_read = engine::mission(s.mission);
    if (g_options.progress || g_options.debug)
        s.progress_read = engine::progress(s.progress, s.progress_base);

    hold_story_world(s);
    if (g_options.debug)
        log_changes(s);
    AcquireSRWLockExclusive(&g_lock);
    g_latest = s;
    ReleaseSRWLockExclusive(&g_lock);
}

Snapshot latest()
{
    AcquireSRWLockShared(&g_lock);
    Snapshot s = g_latest;
    ReleaseSRWLockShared(&g_lock);
    return s;
}

} // namespace nrp::game
